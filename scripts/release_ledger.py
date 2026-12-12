#!/usr/bin/env python3
"""Record and re-check the immutable release ledger.

The ledger is the repository-side record of what was published.  It binds the
version/tag/commit to the exact public bytes of every release asset, including
the verification document and its detached signature.  ``record`` refuses to
overwrite an existing ledger; ``verify-public`` only reads downloaded files and
never uses the network.

The ledger records the verification digest and signature ``key_id`` but does
not verify the detached signature.  Signature verification belongs to
``release_verification.py verify``.  ``check-name`` only inspects local git
tags; it never contacts GitHub or the network.

Exit codes:
    0  success
    2  invalid arguments or missing input paths
    3  integrity/conflict failure (published bytes differ, ledger exists, ...)
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import subprocess
import sys
import tempfile
from datetime import datetime
from pathlib import Path
from typing import Any, Callable, Iterable

ROOT = Path(__file__).resolve().parents[1]
LEDGER_SCHEMA = 1
VERIFICATION_ASSET_COUNT = 15
LEDGER_ASSET_COUNT = VERIFICATION_ASSET_COUNT + 2
SHA256_RE = re.compile(r"[0-9a-f]{64}")
COMMIT_RE = re.compile(r"[0-9a-f]{40}")
VERSION_RE = re.compile(r"[0-9]+\.[0-9]+\.[0-9]+")
CHANNELS = {"preview", "qualified"}


def canonical_verification_assets(version: str) -> list[str]:
    """The fifteen non-self-referential release assets for one version."""
    base = "Banapig-" + version
    payloads = [
        base + "-windows-x64-portable.zip",
        base + "-windows-x64-managed.zip",
        base + "-windows-x64-update.zip",
        base + "-windows-x64-installer.exe",
        base + "-source.zip",
        base + "-source-mihomo.zip",
    ]
    return payloads + [name + ".sha256" for name in payloads] + [
        base + "-source.json",
        base + "-update.json",
        base + "-update.json.sig",
    ]


def canonical_verification_name(version: str) -> str:
    """The public verification asset name; version lives inside the JSON."""
    return "package-verification.json"


def canonical_ledger_assets(version: str) -> list[str]:
    """The canonical seventeen assets: fifteen verification assets plus proof."""
    verification = canonical_verification_name(version)
    return canonical_verification_assets(version) + [verification, verification + ".sig"]


class LedgerError(Exception):
    """Base class for failures whose exit code is part of the CLI contract."""

    exit_code = 3


class ParameterError(LedgerError):
    exit_code = 2


class IntegrityError(LedgerError):
    exit_code = 3


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def sha256_file(path: Path) -> str:
    return sha256_bytes(path.read_bytes())


def _read_json(path: Path, label: str) -> tuple[bytes, Any]:
    try:
        raw = Path(path).read_bytes()
    except OSError as error:
        raise ParameterError(f"{label} is not readable: {path}") from error
    try:
        return raw, json.loads(raw.decode("utf-8-sig"))
    except (UnicodeDecodeError, json.JSONDecodeError) as error:
        raise IntegrityError(f"{label} is not valid UTF-8 JSON: {path}") from error


def _safe_name(name: Any) -> str:
    """Release asset names are flat; never allow a path to escape the download root."""
    if not isinstance(name, str) or not name or name in {".", ".."}:
        raise IntegrityError(f"invalid asset name: {name!r}")
    if "/" in name or "\\" in name or ":" in name or "\x00" in name:
        raise IntegrityError(f"invalid asset name: {name!r}")
    if Path(name).name != name:
        raise IntegrityError(f"invalid asset name: {name!r}")
    return name


def _normalise_assets(value: Any) -> list[dict[str, Any]]:
    """Accept the schema-2 list and, defensively, a name-keyed mapping."""
    if isinstance(value, list):
        entries = value
    elif isinstance(value, dict):
        entries = []
        for name, item in value.items():
            if not isinstance(item, dict):
                raise IntegrityError(f"invalid verification asset: {name!r}")
            entries.append({**item, "name": name})
    else:
        raise IntegrityError("verification.assets must be a list")

    normalized: list[dict[str, Any]] = []
    seen: set[str] = set()
    for item in entries:
        if not isinstance(item, dict):
            raise IntegrityError("verification asset entry must be an object")
        name = _safe_name(item.get("name"))
        folded = name.casefold()
        if folded in seen:
            raise IntegrityError(f"duplicate verification asset (case-insensitive): {name}")
        seen.add(folded)
        size = item.get("bytes")
        if type(size) is not int or size < 0:
            raise IntegrityError(f"verification asset bytes invalid: {name}")
        digest = item.get("sha256")
        if not isinstance(digest, str) or not SHA256_RE.fullmatch(digest.lower()):
            raise IntegrityError(f"verification asset sha256 invalid: {name}")
        normalized.append({"name": name, "bytes": size, "sha256": digest.lower()})
    return normalized


def _asset_bytes(assets_dir: Path, entry: dict[str, Any]) -> tuple[bytes, str]:
    name = entry["name"]
    path = assets_dir / name
    if not path.is_file():
        raise IntegrityError(f"asset missing: {name}")
    data = path.read_bytes()
    if len(data) != entry["bytes"]:
        raise IntegrityError(
            f"asset bytes differ: {name} (ledger {entry['bytes']}, actual {len(data)})"
        )
    digest = sha256_bytes(data)
    if digest != entry["sha256"]:
        raise IntegrityError(f"asset sha256 differs: {name}")
    return data, digest


def _signature_key_id(sig_path: Path) -> str:
    """Read the key id from the signature envelope; never accept an override."""
    _, envelope = _read_json(sig_path, "signature")
    if isinstance(envelope, dict):
        key_id = envelope.get("key_id")
        if isinstance(key_id, str) and key_id.strip():
            return key_id.strip()
    raise IntegrityError("signature envelope lacks key_id")


def _verification_matches(verification: dict[str, Any], version: str, tag: str, commit: str) -> None:
    """A ledger may not silently combine a verification from another release."""
    for field, expected in (("version", version), ("tag", tag), ("commit", commit)):
        actual = verification.get(field)
        if actual is None:
            continue
        if not isinstance(actual, str) or actual.lower() != expected.lower():
            raise IntegrityError(
                f"verification {field} mismatch (verification {actual!r}, requested {expected!r})"
            )


def _qualified_state(verification: dict[str, Any], channel: str) -> str:
    nested = verification.get("qualified")
    if isinstance(nested, dict) and nested.get("state") in {"preview", "qualified"}:
        state = nested["state"]
    else:
        qualified = verification.get("release_qualified") is True
        if qualified and channel != "qualified":
            raise IntegrityError("verification is qualified but its channel is not qualified")
        state = "qualified" if qualified else "preview"
    if state == "qualified" and channel != "qualified":
        raise IntegrityError("ledger cannot claim qualified outside the qualified channel")
    if channel == "qualified" and state != "qualified":
        raise IntegrityError("qualified channel requires a qualified verification")
    return state


def _write_json(path: Path, value: Any) -> None:
    if path.exists():
        raise IntegrityError(f"ledger already exists: {path}")
    path.parent.mkdir(parents=True, exist_ok=True)
    descriptor, temporary = tempfile.mkstemp(
        prefix=path.name + ".", suffix=".tmp", dir=path.parent
    )
    try:
        with os.fdopen(descriptor, "w", encoding="utf-8", newline="\n") as handle:
            json.dump(value, handle, ensure_ascii=False, indent=2)
            handle.write("\n")
        os.replace(temporary, path)
    finally:
        if os.path.exists(temporary):
            os.unlink(temporary)


def record_ledger(
    *,
    verification: Path,
    sig: Path,
    assets_dir: Path,
    version: str,
    tag: str,
    commit: str,
    output: Path,
    channel: str | None = None,
    release_id: str | int | None = None,
    published_at: str | None = None,
    immutable: bool | None = None,
) -> dict[str, Any]:
    """Build and write a ledger from the canonical seventeen public assets.

    All bytes are re-read from ``assets_dir``.  ``key_id`` is taken only from
    the detached signature envelope; this function does not verify the ECDSA
    signature (that belongs to ``release_verification.py verify``).
    """
    verification = Path(verification)
    sig = Path(sig)
    assets_dir = Path(assets_dir)
    output = Path(output)

    if not VERSION_RE.fullmatch(version or ""):
        raise ParameterError(f"invalid version: {version!r}")
    if not tag or not isinstance(tag, str):
        raise ParameterError("tag is required")
    if not COMMIT_RE.fullmatch((commit or "").lower()):
        raise ParameterError("commit must be a full 40-hex git commit")
    if not assets_dir.is_dir():
        raise ParameterError(f"assets directory not found: {assets_dir}")
    if channel is not None and channel not in CHANNELS:
        raise ParameterError(f"invalid channel: {channel!r}")
    if output.exists():
        raise IntegrityError(f"ledger already exists: {output}")

    verification_raw, verification_data = _read_json(verification, "verification")
    if not isinstance(verification_data, dict):
        raise IntegrityError("verification must be a JSON object")
    _verification_matches(verification_data, version, tag, commit)

    assets = _normalise_assets(verification_data.get("assets"))
    expected_assets = canonical_verification_assets(version)
    actual_assets = [entry["name"] for entry in assets]
    missing_assets = sorted(set(expected_assets) - set(actual_assets))
    unexpected_assets = sorted(set(actual_assets) - set(expected_assets))
    if len(assets) != VERIFICATION_ASSET_COUNT or missing_assets or unexpected_assets:
        raise IntegrityError(
            "verification asset names do not match the canonical "
            f"{VERIFICATION_ASSET_COUNT} (missing: {missing_assets}; "
            f"unexpected: {unexpected_assets})"
        )

    self_name = _safe_name(verification.name)
    sig_name = _safe_name(sig.name)
    expected_verification = canonical_verification_name(version)
    if self_name != expected_verification:
        raise IntegrityError(
            f"verification must be named {expected_verification} (got {self_name})"
        )
    if sig_name != expected_verification + ".sig":
        raise IntegrityError(
            f"signature must be named {expected_verification}.sig (got {sig_name})"
        )
    names = {entry["name"].casefold() for entry in assets}
    for own in (self_name, sig_name):
        folded = own.casefold()
        if folded in names:
            raise IntegrityError(f"verification assets already include {own}")
        names.add(folded)
    if len(names) != LEDGER_ASSET_COUNT:
        raise IntegrityError(
            f"ledger must contain exactly {LEDGER_ASSET_COUNT} unique assets (found {len(names)})"
        )

    ledger_assets: list[dict[str, Any]] = []
    for entry in assets:
        data, digest = _asset_bytes(assets_dir, entry)
        ledger_assets.append({"name": entry["name"], "bytes": len(data), "sha256": digest})

    # The verification and signature are published assets too.  Requiring the
    # copies under assets-dir keeps the later public re-check unambiguous.
    for own_path, own_name in ((verification, self_name), (sig, sig_name)):
        published = assets_dir / own_name
        if not published.is_file():
            raise IntegrityError(f"asset missing: {own_name}")
        if published.read_bytes() != own_path.read_bytes():
            raise IntegrityError(f"asset bytes differ: {own_name}")
        data = own_path.read_bytes()
        ledger_assets.append({"name": own_name, "bytes": len(data), "sha256": sha256_bytes(data)})

    ledger_assets.sort(key=lambda item: item["name"])

    resolved_channel = channel or verification_data.get("channel") or "preview"
    if resolved_channel not in CHANNELS:
        raise IntegrityError(f"verification channel invalid: {resolved_channel!r}")
    state = _qualified_state(verification_data, resolved_channel)

    release_id_value: str | int | None = release_id
    if isinstance(release_id_value, str):
        release_id_value = release_id_value.strip() or None
        if release_id_value is not None:
            if not release_id_value.isdigit() or int(release_id_value) <= 0:
                raise ParameterError("release-id must be a positive integer")
            release_id_value = int(release_id_value)
    elif release_id_value is not None and (
        type(release_id_value) is not int or release_id_value <= 0
    ):
        raise ParameterError("release-id must be a positive integer")

    if published_at is not None:
        if not isinstance(published_at, str) or not published_at.strip():
            raise ParameterError("published_at must be an ISO timestamp")
        try:
            moment = datetime.fromisoformat(published_at.strip().replace("Z", "+00:00"))
        except ValueError as error:
            raise ParameterError(f"published_at is not ISO 8601: {published_at!r}") from error
        if moment.tzinfo is None:
            raise ParameterError("published_at requires an explicit timezone")
        published_at = published_at.strip()

    ledger = {
        "schema": LEDGER_SCHEMA,
        "version": version,
        "tag": tag,
        "commit": commit.lower(),
        "channel": resolved_channel,
        "release_id": release_id_value,
        "published_at": published_at or None,
        "immutable": immutable,
        "assets": ledger_assets,
        "verification": {
            "sha256": sha256_bytes(verification_raw),
            "key_id": _signature_key_id(sig),
        },
        "qualified": {"state": state},
        "byte_recheck": {"mismatches": []},
    }
    _write_json(output, ledger)
    return ledger


def load_ledger(ledger_path: Path) -> dict[str, Any]:
    ledger_path = Path(ledger_path)
    if not ledger_path.is_file():
        raise ParameterError(f"ledger not found: {ledger_path}")
    _, value = _read_json(ledger_path, "ledger")
    if not isinstance(value, dict) or value.get("schema") != LEDGER_SCHEMA:
        raise IntegrityError("ledger schema is not supported")
    version = value.get("version")
    if not isinstance(version, str) or not VERSION_RE.fullmatch(version):
        raise IntegrityError("ledger version is invalid")
    if not isinstance(value.get("assets"), list) or not value["assets"]:
        raise IntegrityError("ledger has no assets")
    return value


def _validated_ledger_assets(ledger: dict[str, Any]) -> list[dict[str, Any]]:
    """Require the exact canonical seventeen names, without case aliases."""
    version = ledger["version"]
    expected = set(canonical_ledger_assets(version))
    parsed: list[dict[str, Any]] = []
    seen: set[str] = set()
    for item in ledger["assets"]:
        if not isinstance(item, dict):
            raise IntegrityError("ledger asset entry must be an object")
        name = _safe_name(item.get("name"))
        folded = name.casefold()
        if folded in seen:
            raise IntegrityError(f"duplicate ledger asset (case-insensitive): {name}")
        seen.add(folded)
        expected_bytes = item.get("bytes")
        expected_sha = item.get("sha256")
        if type(expected_bytes) is not int or expected_bytes < 0:
            raise IntegrityError(f"ledger asset bytes invalid: {name}")
        if not isinstance(expected_sha, str) or not SHA256_RE.fullmatch(expected_sha.lower()):
            raise IntegrityError(f"ledger asset sha256 invalid: {name}")
        parsed.append({"name": name, "bytes": expected_bytes, "sha256": expected_sha.lower()})

    actual = {item["name"] for item in parsed}
    missing = sorted(expected - actual)
    unexpected = sorted(actual - expected)
    if len(parsed) != LEDGER_ASSET_COUNT or missing or unexpected:
        raise IntegrityError(
            "ledger asset set is incomplete or unexpected "
            f"(missing: {missing}; unexpected: {unexpected})"
        )
    return parsed


def _validated_verification_metadata(ledger: dict[str, Any], assets: list[dict[str, Any]]) -> str:
    metadata = ledger.get("verification")
    if not isinstance(metadata, dict):
        raise IntegrityError("ledger verification metadata is missing")
    digest = metadata.get("sha256")
    if not isinstance(digest, str) or not SHA256_RE.fullmatch(digest.lower()):
        raise IntegrityError("ledger verification.sha256 is invalid")
    key_id = metadata.get("key_id")
    if not isinstance(key_id, str) or not key_id.strip():
        raise IntegrityError("ledger verification.key_id is missing")
    verification_name = canonical_verification_name(ledger["version"])
    recorded = {item["name"]: item for item in assets}
    if recorded[verification_name]["sha256"] != digest.lower():
        raise IntegrityError(
            "ledger verification.sha256 does not match the verification asset"
        )
    return key_id.strip()


def _check_signature_envelope_key_id(
    ledger: dict[str, Any], download_root: Path, key_id: str, mismatches: list[str]
) -> None:
    """If the signature bytes match the ledger, their envelope must confirm key_id."""
    name = canonical_verification_name(ledger["version"]) + ".sig"
    if name in mismatches:
        return
    path = download_root / name
    try:
        envelope = json.loads(path.read_text(encoding="utf-8-sig"))
    except (OSError, UnicodeDecodeError, json.JSONDecodeError) as error:
        raise IntegrityError(f"signature envelope is not readable JSON: {name}") from error
    if not isinstance(envelope, dict) or envelope.get("key_id") != key_id:
        raise IntegrityError(
            "ledger verification.key_id does not match the signature envelope"
        )


def verify_public(ledger_path: Path, download_root: Path) -> tuple[list[str], int]:
    """Recompute the canonical seventeen assets from a local download root.

    Never touches the network.  The ledger must name exactly the canonical
    seventeen assets and its verification digest/key_id must agree with the
    downloaded verification and signature envelope.
    """
    ledger = load_ledger(ledger_path)
    download_root = Path(download_root)
    if not download_root.is_dir():
        raise ParameterError(f"download root not found: {download_root}")

    assets = _validated_ledger_assets(ledger)
    key_id = _validated_verification_metadata(ledger, assets)

    mismatches: list[str] = []
    for item in assets:
        name = item["name"]
        path = download_root / name
        if not path.is_file():
            mismatches.append(name)
            continue
        data = path.read_bytes()
        if len(data) != item["bytes"] or sha256_bytes(data) != item["sha256"]:
            mismatches.append(name)

    _check_signature_envelope_key_id(ledger, download_root, key_id, mismatches)

    recheck = ledger.get("byte_recheck")
    if recheck is None:
        recorded: list[Any] = []
    elif not isinstance(recheck, dict) or not isinstance(recheck.get("mismatches"), list):
        raise IntegrityError("ledger byte_recheck.mismatches is invalid")
    else:
        recorded = recheck["mismatches"]
    for name in recorded:
        if not isinstance(name, str):
            raise IntegrityError("ledger byte_recheck contains a non-string asset name")
        if name not in mismatches:
            mismatches.append(name)
    return mismatches, len(assets)


def resolve_tag_commit(root: Path, tag: str) -> str | None:
    """Return the commit a local tag points to, or None when the tag is absent.

    ``check-name`` intentionally performs no network or GitHub Release lookup.
    """
    root = Path(root)
    if not root.is_dir():
        raise ParameterError(f"repository root not found: {root}")
    if not tag or tag.startswith("-") or ".." in tag or any(char.isspace() for char in tag):
        raise ParameterError(f"invalid tag: {tag!r}")
    try:
        inside = subprocess.run(
            ["git", "-C", str(root), "rev-parse", "--show-toplevel"],
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            timeout=30,
        )
    except (OSError, subprocess.SubprocessError) as error:
        raise ParameterError(
            "check-name only inspects local git tags (no network); git is unavailable"
        ) from error
    if inside.returncode != 0 or Path(inside.stdout.strip()).resolve() != root.resolve():
        raise ParameterError(
            f"check-name only inspects local git tags (no network); not a git repository: {root}"
        )
    try:
        result = subprocess.run(
            ["git", "-C", str(root), "rev-parse", "--verify", "--quiet", f"refs/tags/{tag}^{{commit}}"],
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            timeout=30,
        )
    except (OSError, subprocess.SubprocessError) as error:
        raise ParameterError(
            "check-name only inspects local git tags (no network); git failed to resolve the tag"
        ) from error
    if result.returncode != 0:
        return None
    revision = result.stdout.strip().lower()
    if not COMMIT_RE.fullmatch(revision):
        raise IntegrityError(f"git returned an invalid commit for tag {tag}: {revision!r}")
    return revision


def ledger_path(root: Path, version: str) -> Path:
    return Path(root) / "docs" / "releases" / "ledger" / f"{version}.json"


def check_name(
    root: Path,
    version: str,
    tag: str,
    commit: str,
    resolver: Callable[[Path, str], str | None] | None = None,
) -> str:
    """Fail closed when a ledger exists or an existing tag points elsewhere."""
    if not VERSION_RE.fullmatch(version or ""):
        raise ParameterError(f"invalid version: {version!r}")
    if not tag or not isinstance(tag, str):
        raise ParameterError("tag is required")
    if not COMMIT_RE.fullmatch((commit or "").lower()):
        raise ParameterError("commit must be a full 40-hex git commit")

    existing = ledger_path(root, version)
    if existing.is_file():
        raise IntegrityError(f"ledger already exists: {existing}")

    revision = (resolver or resolve_tag_commit)(Path(root), tag)
    if revision is None:
        return f"tag {tag} is absent from local git (no network check); release name is available"
    if revision.lower() != commit.lower():
        raise IntegrityError(
            f"tag {tag} points to {revision} in local git, expected {commit.lower()}"
        )
    return f"tag {tag} points to the requested commit in local git"


def _add_common_record_arguments(parser: argparse.ArgumentParser) -> None:
    parser.add_argument("--verification", required=True, type=Path)
    parser.add_argument("--sig", required=True, type=Path)
    parser.add_argument("--assets-dir", required=True, type=Path)
    parser.add_argument("--version", required=True)
    parser.add_argument("--tag", required=True)
    parser.add_argument("--commit", required=True)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--channel", choices=sorted(CHANNELS))
    parser.add_argument("--release-id")
    parser.add_argument("--published-at")
    parser.add_argument("--immutable", choices=("true", "false"))


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="Record or verify the immutable release ledger."
    )
    subparsers = parser.add_subparsers(dest="command", required=True)

    record = subparsers.add_parser(
        "record",
        help="write a ledger from published bytes",
        epilog=(
            "The ledger records verification.sha256 and the signature envelope's "
            "key_id but does not verify the detached signature; run "
            "release_verification.py verify for that. key_id cannot be overridden."
        ),
    )
    _add_common_record_arguments(record)

    verify = subparsers.add_parser(
        "verify-public",
        help="recompute the canonical 17-asset ledger from a local download directory",
        epilog=(
            "This only re-hashes bytes and metadata; it does not verify the "
            "ECDSA signature. Run release_verification.py verify for that."
        ),
    )
    verify.add_argument("--ledger", required=True, type=Path)
    verify.add_argument("--download-root", required=True, type=Path)

    name = subparsers.add_parser(
        "check-name",
        help="fail if the ledger or a conflicting local tag already exists",
        epilog=(
            "Only local git tags are inspected; no network, remote fetch or "
            "GitHub Release lookup is performed."
        ),
    )
    name.add_argument("--version", required=True)
    name.add_argument("--tag", required=True)
    name.add_argument("--commit", required=True)
    name.add_argument("--root", type=Path, default=ROOT)
    return parser


def main(argv: Iterable[str] | None = None) -> int:
    parser = build_parser()
    try:
        args = parser.parse_args(list(argv) if argv is not None else None)
        if args.command == "record":
            immutable = None if args.immutable is None else args.immutable == "true"
            ledger = record_ledger(
                verification=args.verification,
                sig=args.sig,
                assets_dir=args.assets_dir,
                version=args.version,
                tag=args.tag,
                commit=args.commit,
                output=args.output,
                channel=args.channel,
                release_id=args.release_id,
                published_at=args.published_at,
                immutable=immutable,
            )
            print(f"ledger recorded: {args.output} ({len(ledger['assets'])} assets)")
            return 0
        if args.command == "verify-public":
            mismatches, total = verify_public(args.ledger, args.download_root)
            if mismatches:
                for name in mismatches:
                    print(f"public bytes differ: {name}", file=sys.stderr)
                return 3
            print(f"public bytes verified: {total} assets")
            return 0
        if args.command == "check-name":
            detail = check_name(args.root, args.version, args.tag, args.commit)
            print(f"check-name ok: {detail}")
            return 0
    except LedgerError as error:
        print(str(error), file=sys.stderr)
        return error.exit_code
    except OSError as error:
        print(f"release ledger I/O failure: {error}", file=sys.stderr)
        return 3
    return 2


if __name__ == "__main__":
    raise SystemExit(main())

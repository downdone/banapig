"""Generate and verify versioned Banapig release verification records.

Schema 2 binds a release to a tag/commit/channel, every staged package file and
the fifteen non-self-referential release assets.  ``generate`` may write a
package-only record before the remaining assets exist; ``finalize`` later adds
those assets and flips ``finalized`` to true.  Signatures are detached and cover
the raw record bytes prefixed with ``Banapig.ReleaseVerification.v1\\0``.
"""
from __future__ import annotations

import argparse
import base64
import hashlib
import json
import lzma
import os
import re
import sys
import tempfile
import zipfile
import zlib
from datetime import datetime, timezone
from pathlib import Path, PurePosixPath

from release_ledger import canonical_ledger_assets, canonical_verification_assets

SCHEMA = 2
DOMAIN = b"Banapig.ReleaseVerification.v1\0"
SIGNATURE_FORMAT = 1
SIGNATURE_ALGORITHM = "ecdsa-p256-sha256-p1363"

_VERSION = re.compile(r"^(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)$")
_COMMIT = re.compile(r"^[0-9a-f]{40}$")
_SHA256 = re.compile(r"^[0-9a-f]{64}$")
_ONE_MIB = 1024 * 1024


class VerificationError(Exception):
    """Base class for stable, machine-readable failures."""

    prefix = "verification mismatch"


class ArgumentError(VerificationError):
    prefix = "verification argument error"


class GenerationError(VerificationError):
    prefix = "verification generation failed"


class ContentMismatch(VerificationError):
    prefix = "verification mismatch"


class ZipMismatch(ContentMismatch):
    """A package zip is unreadable or its deflate/LZMA stream is corrupt."""


class SignatureError(VerificationError):
    prefix = "verification signature invalid"


class MissingSignatureError(SignatureError):
    prefix = "verification signature missing"


def _pairs(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError("duplicate JSON key: " + key)
        result[key] = value
    return result


def _read_bytes(path, error_type, label):
    path = Path(path)
    try:
        return path.read_bytes()
    except FileNotFoundError:
        raise error_type(f"{label} is missing: {path}") from None
    except IsADirectoryError:
        raise error_type(f"{label} is not a file: {path}") from None
    except OSError as error:
        raise error_type(f"cannot read {label}: {path}: {error.strerror or error}") from None


def _parse_json(raw, error_type, label, path):
    if not raw:
        raise error_type(f"{label} is empty: {path}")
    try:
        return json.loads(raw.decode("utf-8-sig"), object_pairs_hook=_pairs)
    except (UnicodeDecodeError, ValueError) as error:
        raise error_type(f"{label} is not valid UTF-8 JSON: {path}: {error}") from None


def _read_json(path, error_type, label):
    return _parse_json(_read_bytes(path, error_type, label), error_type, label, path)


def _digest_file(path, error_type=ContentMismatch, label="file"):
    digest = hashlib.sha256()
    size = 0
    try:
        with Path(path).open("rb") as stream:
            while True:
                chunk = stream.read(_ONE_MIB)
                if not chunk:
                    break
                digest.update(chunk)
                size += len(chunk)
    except FileNotFoundError:
        raise error_type(f"{label} is missing: {path}") from None
    except IsADirectoryError:
        raise error_type(f"{label} is not a file: {path}") from None
    except OSError as error:
        raise error_type(f"cannot read {label}: {path}: {error.strerror or error}") from None
    return digest.hexdigest(), size


def _write_json(path, value):
    path = Path(path)
    data = (json.dumps(value, ensure_ascii=False, indent=2) + "\n").encode("utf-8")
    temporary = None
    try:
        path.parent.mkdir(parents=True, exist_ok=True)
        descriptor, temporary = tempfile.mkstemp(prefix=path.name + ".", suffix=".tmp", dir=str(path.parent))
        with os.fdopen(descriptor, "wb") as stream:
            stream.write(data)
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(temporary, path)
        temporary = None
    except OSError as error:
        raise GenerationError(f"cannot write {path}: {error.strerror or error}") from None
    finally:
        if temporary:
            try:
                os.unlink(temporary)
            except OSError:
                pass


def _require_dict(value, where, *, error_type=ContentMismatch):
    if not isinstance(value, dict):
        raise error_type(f"{where} must be a JSON object")
    return value


def _require_str(value, where, *, error_type=ContentMismatch, allow_empty=False):
    if not isinstance(value, str) or (not allow_empty and not value.strip()):
        raise error_type(f"{where} must be a non-empty string")
    return value


def _require_int(value, where, *, error_type=ContentMismatch, positive=False):
    minimum = 1 if positive else 0
    if type(value) is not int or value < minimum:
        qualifier = "a positive integer" if positive else "a non-negative integer"
        raise error_type(f"{where} must be {qualifier}")
    return value


def _require_sha(value, where, *, error_type=ContentMismatch):
    if not isinstance(value, str) or not _SHA256.fullmatch(value):
        raise error_type(f"{where} must be a lowercase SHA-256")
    return value


def _safe_relative(value, where):
    if not isinstance(value, str) or not value:
        raise ContentMismatch(f"{where} path is missing")
    if "\\" in value or ":" in value or value.startswith("/"):
        raise ContentMismatch(f"{where} path is unsafe: {value!r}")
    parsed = PurePosixPath(value)
    if parsed.is_absolute() or parsed.as_posix() != value or any(part in ("", ".", "..") for part in value.split("/")):
        raise ContentMismatch(f"{where} path is unsafe: {value!r}")
    return value


def _sample(values):
    values = sorted(values)
    if len(values) <= 5:
        return values
    return values[:5] + [f"... ({len(values)} total)"]


def _staging_files(package_dir):
    package_dir = Path(package_dir)
    if not package_dir.is_dir():
        raise ContentMismatch(f"package directory is missing: {package_dir}")
    records = []
    seen = set()
    paths = sorted(package_dir.rglob("*"), key=lambda item: item.as_posix())
    for path in paths:
        if path.is_symlink():
            raise ContentMismatch(f"symbolic links are not package files: {path}")
        if not path.is_file():
            continue
        relative = path.relative_to(package_dir).as_posix()
        key = relative.casefold()
        if key in seen:
            raise ContentMismatch(f"duplicate package path: {relative}")
        seen.add(key)
        digest, size = _digest_file(path, ContentMismatch, "package file")
        records.append({"path": relative, "sha256": digest, "bytes": size})
    if not records:
        raise ContentMismatch(f"package directory is empty: {package_dir}")
    return records


def _read_manifest(package_dir, version):
    manifest = _read_json(Path(package_dir) / "package-manifest.json", ContentMismatch, "package manifest")
    manifest = _require_dict(manifest, "package-manifest.json")
    if manifest.get("version") != version:
        raise ContentMismatch(
            f"package manifest version {manifest.get('version')!r} does not match verification version {version!r}"
        )
    for field in ("executable_sha256", "core_sha256", "runtime_fingerprint"):
        _require_sha(manifest.get(field), "package-manifest." + field)
    return manifest


def _validate_manifest_files(manifest, files):
    raw = manifest.get("files")
    if not isinstance(raw, list):
        raise ContentMismatch("package-manifest.files must be a list")
    expected = {
        record["path"].casefold(): record
        for record in files
        if record["path"] != "package-manifest.json"
    }
    seen = set()
    for index, item in enumerate(raw):
        where = f"package-manifest.files[{index}]"
        item = _require_dict(item, where)
        path = _safe_relative(item.get("path"), where)
        digest = _require_sha(item.get("sha256"), where + ".sha256")
        size = _require_int(item.get("bytes"), where + ".bytes")
        if path == "package-manifest.json":
            raise ContentMismatch("package-manifest.files must not include package-manifest.json")
        key = path.casefold()
        if key in seen:
            raise ContentMismatch(f"package-manifest contains a duplicate entry: {path}")
        seen.add(key)
        if key not in expected:
            raise ContentMismatch(f"package-manifest lists an unknown file: {path}")
        actual = expected[key]
        if digest != actual["sha256"] or size != actual["bytes"]:
            raise ContentMismatch(f"package-manifest integrity differs from staged file: {path}")
    missing = set(expected) - seen
    if missing:
        raise ContentMismatch(
            f"package-manifest is missing file records: {_sample(expected[key]['path'] for key in missing)}"
        )


def _build_package_content(version, package_dir):
    package_dir = Path(package_dir)
    files = _staging_files(package_dir)
    manifest = _read_manifest(package_dir, version)
    if "release_qualified" in manifest and type(manifest["release_qualified"]) is not bool:
        raise ContentMismatch("package-manifest.release_qualified must be a boolean")
    _validate_manifest_files(manifest, files)
    executable_sha256, _ = _digest_file(package_dir / "Banapig.exe", ContentMismatch, "staged executable")
    core_sha256, _ = _digest_file(package_dir / "cores" / "mihomo.exe", ContentMismatch, "staged core")
    if executable_sha256 != manifest["executable_sha256"]:
        raise ContentMismatch("package manifest executable_sha256 does not match staged Banapig.exe")
    if core_sha256 != manifest["core_sha256"]:
        raise ContentMismatch("package manifest core_sha256 does not match staged cores/mihomo.exe")
    return {
        "files": files,
        "release_qualified": manifest.get("release_qualified") is True,
        "executable_sha256": executable_sha256,
        "core_sha256": core_sha256,
        "runtime_fingerprint": manifest["runtime_fingerprint"],
    }


def _asset_records(assets_dir, version):
    assets_dir = Path(assets_dir)
    if not assets_dir.is_dir():
        raise ContentMismatch(f"assets directory is missing: {assets_dir}")
    records = []
    for name in canonical_verification_assets(version):
        path = assets_dir / name
        if path.is_symlink():
            raise ContentMismatch(f"release asset cannot be a symbolic link: {name}")
        if not path.is_file():
            raise ContentMismatch(f"release asset is missing: {name}")
        digest, size = _digest_file(path, ContentMismatch, "release asset")
        if size <= 0:
            raise ContentMismatch(f"release asset is empty: {name}")
        records.append({"name": name, "sha256": digest, "bytes": size})
    return records


def _record_files(record):
    raw = record.get("files")
    if not isinstance(raw, list) or not raw:
        raise ContentMismatch("files must be a non-empty list")
    files = []
    seen = set()
    for index, item in enumerate(raw):
        where = f"files[{index}]"
        item = _require_dict(item, where)
        path = _safe_relative(item.get("path"), where)
        digest = _require_sha(item.get("sha256"), where + ".sha256")
        size = _require_int(item.get("bytes"), where + ".bytes")
        key = path.casefold()
        if key in seen:
            raise ContentMismatch(f"files contains a duplicate path: {path}")
        seen.add(key)
        files.append({"path": path, "sha256": digest, "bytes": size})
    return files


def _record_assets(record):
    raw = record.get("assets")
    if not isinstance(raw, list) or not raw:
        raise ContentMismatch("assets must be a non-empty list")
    assets = []
    seen = set()
    for index, item in enumerate(raw):
        where = f"assets[{index}]"
        item = _require_dict(item, where)
        name = _safe_relative(item.get("name"), where)
        if "/" in name:
            raise ContentMismatch(f"{where}.name must be a flat asset name")
        digest = _require_sha(item.get("sha256"), where + ".sha256")
        size = _require_int(item.get("bytes"), where + ".bytes", positive=True)
        key = name.casefold()
        if key in seen:
            raise ContentMismatch(f"assets contains a duplicate name: {name}")
        seen.add(key)
        assets.append({"name": name, "sha256": digest, "bytes": size})
    return assets


def _record_package(record):
    package = _require_dict(record.get("package"), "package")
    return {
        "zip_sha256": _require_sha(package.get("zip_sha256"), "package.zip_sha256"),
        "bytes": _require_int(package.get("bytes"), "package.bytes", positive=True),
        "file_count": _require_int(package.get("file_count"), "package.file_count", positive=True),
    }


def _record_finalized(record):
    # Records written before the two-phase flag existed are already finalized.
    finalized = record.get("finalized", True)
    if type(finalized) is not bool:
        raise ContentMismatch("finalized must be a boolean")
    return finalized


def _record_version_fields(record):
    version = _require_str(record.get("version"), "version")
    if not _VERSION.fullmatch(version):
        raise ContentMismatch(f"version is not MAJOR.MINOR.PATCH: {version!r}")
    tag = _require_str(record.get("tag"), "tag")
    if tag != "v" + version:
        raise ContentMismatch(f"tag {tag!r} does not match version {version!r}")
    commit = _require_str(record.get("commit"), "commit")
    if not _COMMIT.fullmatch(commit):
        raise ContentMismatch(f"commit is not a lowercase 40-hex revision: {commit!r}")
    channel = _require_str(record.get("channel"), "channel")
    if channel not in ("preview", "qualified"):
        raise ContentMismatch(f"channel must be preview or qualified: {channel!r}")
    qualified = record.get("release_qualified", False)
    if type(qualified) is not bool:
        raise ContentMismatch("release_qualified must be a boolean")
    if channel == "preview" and qualified:
        raise ContentMismatch("preview channel cannot claim release_qualified")
    if channel == "qualified" and not qualified:
        raise ContentMismatch("qualified channel requires release_qualified")
    return version, tag, channel, qualified


def _record_generated_at(record):
    text = _require_str(record.get("generated_at"), "generated_at")
    normalized = text[:-1] + "+00:00" if text.endswith(("Z", "z")) else text
    try:
        moment = datetime.fromisoformat(normalized)
    except ValueError:
        raise ContentMismatch(f"generated_at is not an ISO timestamp: {text!r}") from None
    if moment.tzinfo is None:
        raise ContentMismatch("generated_at must include a UTC offset or Z")
    return text


def _record_generator(record):
    generator = _require_dict(record.get("generator"), "generator")
    _require_str(generator.get("run_id"), "generator.run_id")
    _require_str(generator.get("actor"), "generator.actor")
    event = generator.get("event")
    if event is not None:
        _require_str(event, "generator.event")
    return generator


def _check_asset_names(recorded, expected):
    recorded_names = {asset["name"] for asset in recorded}
    expected_names = set(expected)
    missing = expected_names - recorded_names
    unexpected = recorded_names - expected_names
    if missing or unexpected:
        raise ContentMismatch(
            f"release assets differ: missing={_sample(missing)}, unexpected={_sample(unexpected)}"
        )


def _compare_files(recorded, actual, label="staged files"):
    recorded_map = {item["path"]: item for item in recorded}
    actual_map = {item["path"]: item for item in actual}
    missing = set(actual_map) - set(recorded_map)
    unexpected = set(recorded_map) - set(actual_map)
    if missing or unexpected:
        raise ContentMismatch(
            f"{label} differ from record: missing={_sample(missing)}, unexpected={_sample(unexpected)}"
        )
    for path in sorted(actual_map):
        if recorded_map[path]["sha256"] != actual_map[path]["sha256"]:
            raise ContentMismatch(f"file sha256 differs from record: {path}")
        if recorded_map[path]["bytes"] != actual_map[path]["bytes"]:
            raise ContentMismatch(f"file size differs from record: {path}")


def _compare_assets(recorded, actual):
    recorded_map = {item["name"]: item for item in recorded}
    actual_map = {item["name"]: item for item in actual}
    for name in sorted(actual_map):
        if name not in recorded_map:
            raise ContentMismatch(f"release asset is not recorded: {name}")
        if recorded_map[name]["sha256"] != actual_map[name]["sha256"]:
            raise ContentMismatch(f"release asset sha256 differs: {name}")
        if recorded_map[name]["bytes"] != actual_map[name]["bytes"]:
            raise ContentMismatch(f"release asset size differs: {name}")


def _read_zip_records(path):
    records = {}
    seen = set()
    try:
        with zipfile.ZipFile(path) as archive:
            for info in archive.infolist():
                if info.is_dir() or info.filename.endswith("/"):
                    continue
                name = _safe_relative(info.filename, "zip entry")
                key = name.casefold()
                if key in seen:
                    raise ContentMismatch(f"package zip contains a duplicate entry: {name}")
                seen.add(key)
                digest = hashlib.sha256()
                size = 0
                with archive.open(info) as stream:
                    while True:
                        chunk = stream.read(_ONE_MIB)
                        if not chunk:
                            break
                        digest.update(chunk)
                        size += len(chunk)
                records[name] = {"path": name, "sha256": digest.hexdigest(), "bytes": size}
    except (zipfile.BadZipFile, OSError, RuntimeError, ValueError, NotImplementedError,
            EOFError, zlib.error, lzma.LZMAError) as error:
        raise ZipMismatch(f"package zip is not readable: {path}: {error}") from None
    return records


def _read_zip_manifest(path):
    try:
        with zipfile.ZipFile(path) as archive:
            raw = archive.read("package-manifest.json")
    except KeyError:
        raise ZipMismatch("package zip lacks package-manifest.json") from None
    except (zipfile.BadZipFile, OSError, RuntimeError, ValueError, NotImplementedError,
            EOFError, zlib.error, lzma.LZMAError) as error:
        raise ZipMismatch(f"package zip is not readable: {path}: {error}") from None
    return _parse_json(raw, ContentMismatch, "package zip manifest", path)


def _compare_zip(entries, files):
    staged = {item["path"]: item for item in files}
    missing = set(staged) - set(entries)
    unexpected = set(entries) - set(staged)
    if missing or unexpected:
        raise ContentMismatch(
            f"package zip contents differ from staged files: missing={_sample(missing)}, unexpected={_sample(unexpected)}"
        )
    for path in sorted(staged):
        if entries[path]["sha256"] != staged[path]["sha256"] or entries[path]["bytes"] != staged[path]["bytes"]:
            raise ContentMismatch(f"package zip entry differs from staged file: {path}")


def _argument_version(value):
    if not isinstance(value, str) or not _VERSION.fullmatch(value):
        raise ArgumentError(f"version must be MAJOR.MINOR.PATCH: {value!r}")
    return value


def _argument_tag(value, version):
    if not isinstance(value, str) or value != "v" + version:
        raise ArgumentError(f"tag must be v{version}: {value!r}")
    return value


def _argument_commit(value):
    if not isinstance(value, str) or not re.fullmatch(r"[0-9a-fA-F]{40}", value):
        raise ArgumentError(f"commit must be a 40-hex revision: {value!r}")
    return value.lower()


def _argument_channel(value):
    if value not in ("preview", "qualified"):
        raise ArgumentError(f"channel must be preview or qualified: {value!r}")
    return value


def _normalize_now(value):
    if value is None:
        moment = datetime.now(timezone.utc)
    else:
        if not isinstance(value, str) or not value.strip():
            raise ArgumentError("--now must be an ISO timestamp")
        text = value.strip()
        if text.endswith(("Z", "z")):
            text = text[:-1] + "+00:00"
        try:
            moment = datetime.fromisoformat(text)
        except ValueError:
            raise ArgumentError(f"--now is not an ISO timestamp: {value!r}") from None
        if moment.tzinfo is None:
            raise ArgumentError("--now must include a UTC offset or Z")
    return moment.astimezone(timezone.utc).replace(microsecond=0).strftime("%Y-%m-%dT%H:%M:%SZ")


def _generator_fields(run_id, actor, event):
    if run_id is None:
        run_id = os.environ.get("GITHUB_RUN_ID") or os.environ.get("BANAPIG_RUN_ID") or "local"
    elif not isinstance(run_id, str) or not run_id.strip():
        raise ArgumentError("--run-id must not be empty")
    if actor is None:
        actor = os.environ.get("GITHUB_ACTOR") or os.environ.get("BANAPIG_ACTOR") or "local"
    elif not isinstance(actor, str) or not actor.strip():
        raise ArgumentError("--actor must not be empty")
    generator = {"run_id": run_id.strip(), "actor": actor.strip()}
    if event is None:
        event = os.environ.get("GITHUB_EVENT_NAME") or os.environ.get("BANAPIG_EVENT")
    elif not isinstance(event, str):
        raise ArgumentError("--event must be a string")
    if event is not None and event.strip():
        generator["event"] = event.strip()
    return generator


def generate(version, tag, commit, channel, package_dir, assets_dir=None, output=None, now=None, run_id=None, actor=None, event=None):
    """Create a schema-2 record; omit ``assets_dir`` for a package-only record."""
    version = _argument_version(version)
    tag = _argument_tag(tag, version)
    commit = _argument_commit(commit)
    channel = _argument_channel(channel)
    generated_at = _normalize_now(now)
    generator = _generator_fields(run_id, actor, event)

    package_dir = Path(package_dir)
    assets_root = Path(assets_dir) if assets_dir is not None else package_dir.parent
    output = Path(output)
    resolved_output = output.resolve(strict=False)
    if resolved_output.is_relative_to(package_dir.resolve(strict=False)):
        raise ArgumentError("output cannot be inside the package directory")
    for name in canonical_verification_assets(version):
        if resolved_output == (assets_root / name).resolve(strict=False):
            raise ArgumentError(f"output cannot replace a release asset: {name}")
    if output.exists() and output.is_symlink():
        raise GenerationError(f"refusing to replace a symbolic link: {output}")
    if output.exists() and output.is_dir():
        raise GenerationError(f"output is a directory: {output}")
    signature = Path(str(output) + ".sig")
    if output.exists() and signature.exists():
        raise GenerationError(f"refusing to replace a signed verification; remove or rotate {signature.name} first")

    finalized = True if assets_dir is not None else False
    portable_name = canonical_verification_assets(version)[0]
    try:
        content = _build_package_content(version, package_dir)
        if channel == "preview" and content["release_qualified"]:
            raise GenerationError("preview channel cannot record package-manifest.release_qualified=true")
        if channel == "qualified" and not content["release_qualified"]:
            raise GenerationError("qualified channel requires package-manifest.release_qualified=true")
        zip_path = assets_root / portable_name
        if finalized:
            assets = _asset_records(assets_root, version)
            portable = next(asset for asset in assets if asset["name"] == portable_name)
            zip_entries = _read_zip_records(zip_path)
        else:
            assets = []
            zip_sha256, zip_bytes = _digest_file(zip_path, ContentMismatch, "portable zip")
            portable = {"name": portable_name, "sha256": zip_sha256, "bytes": zip_bytes}
            zip_entries = _read_zip_records(zip_path)
        _compare_zip(zip_entries, content["files"])
        if len(zip_entries) != len(content["files"]):
            raise ContentMismatch("package zip file count differs from staged files")
    except ZipMismatch:
        raise
    except ContentMismatch as error:
        raise GenerationError(str(error)) from error

    record = {
        "schema": SCHEMA,
        "version": version,
        "tag": tag,
        "commit": commit,
        "channel": channel,
        "release_qualified": content["release_qualified"],
        "finalized": finalized,
        "generated_at": generated_at,
        "generator": generator,
        "package": {
            "zip_sha256": portable["sha256"],
            "bytes": portable["bytes"],
            "file_count": len(content["files"]),
        },
        "files": content["files"],
        "assets": assets,
        "executable_sha256": content["executable_sha256"],
        "core_sha256": content["core_sha256"],
        "runtime_fingerprint": content["runtime_fingerprint"],
    }
    _write_json(output, record)
    return record


def finalize(base, assets_dir, output):
    """Add the fifteen assets to a package-only record and mark it finalized."""
    base = Path(base)
    assets_dir = Path(assets_dir)
    output = Path(output)
    record = _read_json(base, ContentMismatch, "base verification")
    record = _require_dict(record, "base verification")
    if type(record.get("schema")) is not int or record["schema"] != SCHEMA:
        raise ContentMismatch(f"unsupported verification schema: {record.get('schema')!r}")
    if _record_finalized(record):
        raise ContentMismatch("verification is already finalized")
    if record.get("assets") != []:
        raise ContentMismatch("base verification must not contain assets")
    version, _, _, qualified = _record_version_fields(record)
    _record_generated_at(record)
    _record_generator(record)
    package = _record_package(record)
    files = _record_files(record)
    executable_sha256 = _require_sha(record.get("executable_sha256"), "executable_sha256")
    core_sha256 = _require_sha(record.get("core_sha256"), "core_sha256")
    runtime_fingerprint = _require_sha(record.get("runtime_fingerprint"), "runtime_fingerprint")
    scalar_snapshot = {field: record[field] for field in ("version", "tag", "commit", "channel")}
    package_snapshot = dict(package)

    resolved_output = output.resolve(strict=False)
    if resolved_output == base.resolve(strict=False):
        raise ContentMismatch("finalized output must be a new file")
    for name in canonical_verification_assets(version):
        if resolved_output == (assets_dir / name).resolve(strict=False):
            raise ContentMismatch(f"finalized output cannot replace a release asset: {name}")
    if output.exists() or Path(str(output) + ".sig").exists():
        raise ContentMismatch(f"finalized output already exists: {output}")

    portable_name = canonical_verification_assets(version)[0]
    zip_path = assets_dir / portable_name
    zip_sha256, zip_bytes = _digest_file(zip_path, ContentMismatch, "portable zip")
    if package["zip_sha256"] != zip_sha256 or package["bytes"] != zip_bytes:
        raise ContentMismatch("base package zip changed before finalization")
    zip_entries = _read_zip_records(zip_path)
    zip_files = [zip_entries[path] for path in sorted(zip_entries)]
    if len(zip_files) != package["file_count"] or len(zip_files) != len(files):
        raise ContentMismatch("base package file count differs from the portable zip")
    _compare_files(files, zip_files, "package zip entries")
    for path, expected in (("Banapig.exe", executable_sha256), ("cores/mihomo.exe", core_sha256)):
        entry = zip_entries.get(path)
        if entry is None or entry["sha256"] != expected:
            raise ContentMismatch(f"base {path} differs from the package zip")

    manifest = _read_zip_manifest(zip_path)
    manifest = _require_dict(manifest, "package zip manifest")
    if manifest.get("version") != version:
        raise ContentMismatch("base verification version differs from the package manifest")
    if "release_qualified" in manifest and type(manifest["release_qualified"]) is not bool:
        raise ContentMismatch("package-manifest.release_qualified must be a boolean")
    _validate_manifest_files(manifest, zip_files)
    for field, expected in (
        ("executable_sha256", executable_sha256),
        ("core_sha256", core_sha256),
        ("runtime_fingerprint", runtime_fingerprint),
    ):
        actual = _require_sha(manifest.get(field), "package-manifest." + field)
        if actual != expected:
            raise ContentMismatch(f"base {field} differs from the package manifest")
    if (manifest.get("release_qualified") is True) != qualified:
        raise ContentMismatch("base release_qualified differs from the package manifest")

    assets = _asset_records(assets_dir, version)
    portable = next(asset for asset in assets if asset["name"] == portable_name)
    if portable["sha256"] != package["zip_sha256"] or portable["bytes"] != package["bytes"]:
        raise ContentMismatch("portable asset differs from the base package")
    record = dict(record)
    record["assets"] = assets
    record["finalized"] = True
    for field, expected in scalar_snapshot.items():
        if record.get(field) != expected:
            raise ContentMismatch(f"finalized {field} differs from base")
    for field, expected in package_snapshot.items():
        if record["package"].get(field) != expected:
            raise ContentMismatch(f"finalized package.{field} differs from base")
    _write_json(output, record)
    return record


def verify_content(file, package_dir, assets_dir):
    """Recompute staging, assets and package identity against a record."""
    record = _read_json(file, ContentMismatch, "verification file")
    record = _require_dict(record, "verification record")
    if type(record.get("schema")) is not int or record["schema"] != SCHEMA:
        raise ContentMismatch(f"unsupported verification schema: {record.get('schema')!r}")
    if not _record_finalized(record):
        raise ContentMismatch("verification not finalized")
    version, _, channel, qualified = _record_version_fields(record)
    _record_generated_at(record)
    _record_generator(record)
    package = _record_package(record)
    recorded_files = _record_files(record)
    recorded_assets = _record_assets(record)
    _check_asset_names(recorded_assets, canonical_verification_assets(version))
    _require_sha(record.get("executable_sha256"), "executable_sha256")
    _require_sha(record.get("core_sha256"), "core_sha256")
    _require_sha(record.get("runtime_fingerprint"), "runtime_fingerprint")

    content = _build_package_content(version, package_dir)
    _compare_files(recorded_files, content["files"])
    if qualified != content["release_qualified"]:
        raise ContentMismatch("release_qualified differs from package-manifest.json")
    if record["executable_sha256"] != content["executable_sha256"]:
        raise ContentMismatch("executable_sha256 differs from staged Banapig.exe")
    if record["core_sha256"] != content["core_sha256"]:
        raise ContentMismatch("core_sha256 differs from staged cores/mihomo.exe")
    if record["runtime_fingerprint"] != content["runtime_fingerprint"]:
        raise ContentMismatch("runtime_fingerprint differs from package-manifest.json")

    expected_assets = canonical_verification_assets(version)
    actual_assets = _asset_records(assets_dir, version)
    _compare_assets(recorded_assets, actual_assets)
    portable_name = expected_assets[0]
    portable = next(asset for asset in actual_assets if asset["name"] == portable_name)
    if package["zip_sha256"] != portable["sha256"]:
        raise ContentMismatch("package.zip_sha256 differs from the portable release asset")
    if package["bytes"] != portable["bytes"]:
        raise ContentMismatch("package.bytes differs from the portable release asset")
    if package["file_count"] != len(content["files"]):
        raise ContentMismatch("package.file_count differs from the staged file count")

    zip_entries = _read_zip_records(Path(assets_dir) / portable_name)
    _compare_zip(zip_entries, content["files"])
    if len(zip_entries) != package["file_count"]:
        raise ContentMismatch("package zip file count differs from package.file_count")
    return {
        "version": version,
        "tag": record["tag"],
        "channel": channel,
        "release_qualified": qualified,
        "files": len(content["files"]),
        "assets": len(actual_assets),
        "zip_sha256": portable["sha256"],
        "executable_sha256": content["executable_sha256"],
        "core_sha256": content["core_sha256"],
    }


def verify_signature(file, sig, trust_root):
    """Verify a detached P-256/P1363 signature over the verification domain."""
    raw = _read_bytes(file, SignatureError, "verification file")
    if not raw:
        raise SignatureError(f"verification file is empty: {file}")
    sig_path = Path(sig)
    if not sig_path.exists():
        raise MissingSignatureError(f"signature file is missing: {sig_path}")
    if not sig_path.is_file():
        raise MissingSignatureError(f"signature is not a file: {sig_path}")
    envelope = _read_json(sig_path, SignatureError, "signature envelope")
    envelope = _require_dict(envelope, "signature envelope", error_type=SignatureError)
    if type(envelope.get("format")) is not int or envelope["format"] != SIGNATURE_FORMAT:
        raise SignatureError(f"unsupported signature format: {envelope.get('format')!r}")
    if envelope.get("algorithm") != SIGNATURE_ALGORITHM:
        raise SignatureError(f"unsupported signature algorithm: {envelope.get('algorithm')!r}")
    key_id = _require_str(envelope.get("key_id"), "signature.key_id", error_type=SignatureError)
    encoded = _require_str(envelope.get("signature"), "signature.signature", error_type=SignatureError)
    try:
        signature = base64.b64decode(encoded, validate=True)
    except ValueError:
        raise SignatureError("signature is not valid base64") from None
    if len(signature) != 64:
        raise SignatureError("signature is not a 64-byte P1363 P-256 signature")

    trust = _read_json(trust_root, SignatureError, "trust root")
    trust = _require_dict(trust, "trust root", error_type=SignatureError)
    keys = trust.get("keys")
    if not isinstance(keys, list):
        raise SignatureError("trust root keys must be a list")
    matches = []
    for index, item in enumerate(keys):
        item = _require_dict(item, f"trust key[{index}]", error_type=SignatureError)
        if item.get("key_id") == key_id:
            matches.append(item)
    if len(matches) != 1:
        raise SignatureError(f"signature key_id is not uniquely trusted: {key_id!r}")
    key = matches[0]
    x = _require_sha(key.get("x"), "trust key x", error_type=SignatureError)
    y = _require_sha(key.get("y"), "trust key y", error_type=SignatureError)

    try:
        from cryptography.exceptions import InvalidSignature
        from cryptography.hazmat.primitives import hashes
        from cryptography.hazmat.primitives.asymmetric import ec
        from cryptography.hazmat.primitives.asymmetric.utils import encode_dss_signature
    except ImportError:
        raise SignatureError("cryptography is required for signature verification") from None
    try:
        public_key = ec.EllipticCurvePublicNumbers(int(x, 16), int(y, 16), ec.SECP256R1()).public_key()
    except ValueError:
        raise SignatureError("trust key is not a valid P-256 public key") from None
    r = int.from_bytes(signature[:32], "big")
    s = int.from_bytes(signature[32:], "big")
    try:
        public_key.verify(encode_dss_signature(r, s), DOMAIN + raw, ec.ECDSA(hashes.SHA256()))
    except (InvalidSignature, ValueError):
        raise SignatureError("signature does not verify for Banapig.ReleaseVerification.v1") from None
    return {"key_id": key_id, "verification_sha256": hashlib.sha256(raw).hexdigest()}


def verify_release(file, sig, trust_root, version, commit, assets_dir=None, github_release=None):
    """Check the entire signed asset set against local bytes or GitHub metadata."""
    signature = verify_signature(file, sig, trust_root)
    record = _read_json(file, ContentMismatch, "verification file")
    record = _require_dict(record, "verification record")
    actual_version, tag, channel, _ = _record_version_fields(record)
    if record.get("schema") != SCHEMA or record.get("finalized") is not True:
        raise ContentMismatch("release verification must be a finalized schema-2 record")
    if actual_version != version or record["commit"] != commit:
        raise ContentMismatch("signed release version or commit differs from the frozen input")
    expected = canonical_ledger_assets(version)
    records = _record_assets(record)
    _check_asset_names(records, canonical_verification_assets(version))
    for name, path in zip(expected[-2:], (file, sig), strict=True):
        digest, size = _digest_file(path)
        records.append({"name": name, "sha256": digest, "bytes": size})

    if github_release is None:
        directory = Path(assets_dir)
        if not directory.is_dir():
            raise ContentMismatch("release staging directory is missing")
        names = [{"name": path.name} for path in directory.iterdir()]
        _check_asset_names(names, expected)
        actual = _asset_records(directory, version)
        for name in expected[-2:]:
            digest, size = _digest_file(directory / name)
            actual.append({"name": name, "sha256": digest, "bytes": size})
    else:
        release = _require_dict(_read_json(github_release, ContentMismatch, "GitHub release"), "GitHub release")
        if release.get("tag_name") != tag or release.get("prerelease") is not (channel == "preview"):
            raise ContentMismatch("GitHub release tag or channel differs from the signed record")
        actual = []
        entries = release.get("assets")
        if not isinstance(entries, list):
            raise ContentMismatch("GitHub release attachments are missing")
        for item in entries:
            asset = _require_dict(item, "GitHub release asset")
            digest = str(asset.get("digest", ""))
            if not re.fullmatch(r"sha256:[a-f0-9]{64}", digest):
                raise ContentMismatch("GitHub release asset lacks a SHA-256 digest")
            name = _require_str(asset.get("name"), "GitHub release asset name")
            size = _require_int(asset.get("size"), "GitHub release asset size", positive=True)
            actual.append({"name": name, "sha256": digest[7:], "bytes": size})
        if len({item["name"] for item in actual}) != len(actual):
            raise ContentMismatch("GitHub release contains duplicate attachment names")
    _check_asset_names(actual, expected)
    _compare_assets(records, actual)
    return {"version": version, "commit": commit, "channel": channel, "assets": len(expected), **signature}


def _parser():
    parser = argparse.ArgumentParser(description=__doc__)
    subcommands = parser.add_subparsers(dest="command", required=True)

    generate_parser = subcommands.add_parser("generate", help="create a schema-2 verification record")
    generate_parser.add_argument("--version", required=True)
    generate_parser.add_argument("--tag", required=True)
    generate_parser.add_argument("--commit", required=True)
    generate_parser.add_argument("--channel", required=True, choices=("preview", "qualified"))
    generate_parser.add_argument("--package-dir", required=True, type=Path)
    generate_parser.add_argument(
        "--assets-dir", type=Path,
        help="release asset directory; omit to write a package-only record before all assets exist")
    generate_parser.add_argument("--output", required=True, type=Path)
    generate_parser.add_argument("--now")
    generate_parser.add_argument("--run-id")
    generate_parser.add_argument("--actor")
    generate_parser.add_argument("--event")

    finalize_parser = subcommands.add_parser("finalize", help="add release assets to a package-only record")
    finalize_parser.add_argument("--base", required=True, type=Path)
    finalize_parser.add_argument("--assets-dir", required=True, type=Path)
    finalize_parser.add_argument("--output", required=True, type=Path)

    verify_parser = subcommands.add_parser("verify", help="verify a detached signature")
    verify_parser.add_argument("--file", required=True, type=Path)
    verify_parser.add_argument("--sig", required=True, type=Path)
    verify_parser.add_argument("--trust-root", required=True, type=Path)

    content_parser = subcommands.add_parser("verify-content", help="recompute package and asset identity")
    content_parser.add_argument("--file", required=True, type=Path)
    content_parser.add_argument("--package-dir", required=True, type=Path)
    content_parser.add_argument("--assets-dir", required=True, type=Path)
    release_parser = subcommands.add_parser("verify-release", help="verify all signed release attachments")
    release_parser.add_argument("--file", required=True, type=Path)
    release_parser.add_argument("--sig", required=True, type=Path)
    release_parser.add_argument("--trust-root", required=True, type=Path)
    release_parser.add_argument("--version", required=True)
    release_parser.add_argument("--commit", required=True)
    source = release_parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--assets-dir", type=Path)
    source.add_argument("--github-release", type=Path)
    subcommands.add_parser("asset-names", help="list the canonical public asset names").add_argument("version")
    return parser


def main(argv=None):
    args = _parser().parse_args(argv)
    try:
        if args.command == "generate":
            record = generate(
                version=args.version,
                tag=args.tag,
                commit=args.commit,
                channel=args.channel,
                package_dir=args.package_dir,
                assets_dir=args.assets_dir,
                output=args.output,
                now=args.now,
                run_id=args.run_id,
                actor=args.actor,
                event=args.event,
            )
            digest, _ = _digest_file(args.output, GenerationError, "verification file")
            print(json.dumps({
                "generated": str(args.output),
                "verification_sha256": digest,
                "version": record["version"],
                "tag": record["tag"],
                "commit": record["commit"],
                "channel": record["channel"],
                "release_qualified": record["release_qualified"],
                "finalized": record["finalized"],
                "files": len(record["files"]),
                "assets": len(record["assets"]),
                "zip_sha256": record["package"]["zip_sha256"],
            }, sort_keys=True))
            return 0
        if args.command == "finalize":
            record = finalize(args.base, args.assets_dir, args.output)
            digest, _ = _digest_file(args.output, GenerationError, "verification file")
            print(json.dumps({
                "finalized": str(args.output),
                "verification_sha256": digest,
                "version": record["version"],
                "tag": record["tag"],
                "channel": record["channel"],
                "release_qualified": record["release_qualified"],
                "files": len(record["files"]),
                "assets": len(record["assets"]),
                "zip_sha256": record["package"]["zip_sha256"],
            }, sort_keys=True))
            return 0
        if args.command == "verify":
            result = verify_signature(args.file, args.sig, args.trust_root)
            print(json.dumps({"valid": True, **result}, sort_keys=True))
            return 0
        if args.command == "verify-release":
            result = verify_release(args.file, args.sig, args.trust_root, args.version, args.commit,
                                    args.assets_dir, args.github_release)
            print(json.dumps({"verified": True, **result}, sort_keys=True))
            return 0
        if args.command == "asset-names":
            print("\n".join(canonical_ledger_assets(_argument_version(args.version))))
            return 0
        result = verify_content(args.file, args.package_dir, args.assets_dir)
        print(json.dumps({"verified": True, **result}, sort_keys=True))
        return 0
    except VerificationError as error:
        print(f"{error.prefix}: {error}", file=sys.stderr)
        return 2 if isinstance(error, ArgumentError) else 3


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Validate a human visual sign-off manifest for one release.

The manifest is intentionally narrow: it binds a human reviewer's conclusion to
the release commit, the portable ZIP, the packaged EXE, and every reviewed
screenshot.  The checker can prove the binding and freshness; it cannot prove
that the reviewer actually looked at the images.  Files ending in
``.template.json`` are not signatures and are skipped.

Exit codes:
    0  signed manifest is valid, or a template was skipped
    2  invalid arguments
    3  missing/expired/mismatched manifest, or a rejected conclusion
"""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import sys
from datetime import date, datetime, timezone
from pathlib import Path
from typing import Any, Iterable

ROOT = Path(__file__).resolve().parents[1]
VISUAL_DIR = Path("docs") / "releases" / "visual"
SHA256_RE = re.compile(r"[0-9a-f]{64}")
COMMIT_RE = re.compile(r"[0-9a-f]{40}")
VERSION_RE = re.compile(r"[0-9]+\.[0-9]+\.[0-9]+")
MAX_VALIDITY_DAYS = 90
ROLE = "visual-reviewer"
CONCLUSIONS = {"accept", "reject"}


class VisualError(Exception):
    exit_code = 3


class VisualParameterError(VisualError):
    exit_code = 2


def _sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def _date(value: Any, field: str) -> date:
    if not isinstance(value, str):
        raise VisualError(f"visual {field} must be an ISO date")
    text = value.strip()
    try:
        if len(text) == 10:
            return date.fromisoformat(text)
        moment = datetime.fromisoformat(text.replace("Z", "+00:00"))
        return moment.date()
    except ValueError as error:
        raise VisualError(f"visual {field} is not an ISO date: {value!r}") from error


def _text(manifest: dict[str, Any], field: str) -> str:
    value = manifest.get(field)
    if not isinstance(value, str) or not value.strip():
        raise VisualError(f"visual manifest lacks {field}")
    return value.strip()


def _hex(manifest: dict[str, Any], field: str) -> str:
    value = _text(manifest, field).lower()
    if not SHA256_RE.fullmatch(value):
        raise VisualError(f"visual {field} must be a 64-hex SHA-256")
    return value


def _safe_relative(value: Any) -> str:
    if not isinstance(value, str) or not value.strip():
        raise VisualError("visual screenshot path is empty")
    text = value.strip().replace("\\", "/")
    path = Path(text)
    if path.is_absolute() or ":" in text or text.startswith("/"):
        raise VisualError(f"visual screenshot path is not relative: {value!r}")
    if ".." in path.parts:
        raise VisualError(f"visual screenshot path escapes its root: {value!r}")
    return text


def _resolve_screenshot(root: Path, relative: str) -> Path:
    target = (Path(root) / relative).resolve()
    try:
        target.relative_to(Path(root).resolve())
    except ValueError as error:
        raise VisualError(f"visual screenshot path escapes its root: {relative}") from error
    return target


def validate_manifest(
    manifest: Any,
    *,
    version: str,
    tag: str,
    commit: str,
    portable_sha256: str,
    exe_sha256: str,
    root: Path,
    screenshots_root: Path | None = None,
    now: date | None = None,
) -> int:
    """Validate one manifest and return its screenshot count."""
    if not isinstance(manifest, dict):
        raise VisualError("visual manifest must be a JSON object")

    if _text(manifest, "version") != version:
        raise VisualError(
            f"visual version mismatch ({manifest.get('version')!r}, expected {version!r})"
        )
    if _text(manifest, "tag") != tag:
        raise VisualError(f"visual tag mismatch ({manifest.get('tag')!r}, expected {tag!r})")
    manifest_commit = _text(manifest, "commit").lower()
    if not COMMIT_RE.fullmatch(manifest_commit) or manifest_commit != commit.lower():
        raise VisualError(
            f"visual commit mismatch ({manifest.get('commit')!r}, expected {commit!r})"
        )
    if _hex(manifest, "portable_sha256") != portable_sha256.lower():
        raise VisualError("visual portable_sha256 mismatch")
    if _hex(manifest, "exe_sha256") != exe_sha256.lower():
        raise VisualError("visual exe_sha256 mismatch")

    generated_by = _text(manifest, "generated_by")
    signed_by = _text(manifest, "signed_by")
    if generated_by.casefold() == signed_by.casefold():
        raise VisualError("visual signer equals producer")

    if _text(manifest, "role") != ROLE:
        raise VisualError(f"visual role must be {ROLE}")
    conclusion = _text(manifest, "conclusion").lower()
    if conclusion not in CONCLUSIONS:
        raise VisualError("visual conclusion must be accept or reject")
    if conclusion == "reject":
        raise VisualError("visual conclusion is reject")

    signed_on = _date(manifest.get("date"), "date")
    expires_on = _date(manifest.get("expires_at"), "expires_at")
    if expires_on <= signed_on:
        raise VisualError("visual expires_at must be after date")
    if (expires_on - signed_on).days > MAX_VALIDITY_DAYS:
        raise VisualError(
            f"visual expires_at exceeds {MAX_VALIDITY_DAYS} days"
        )
    checked_on = now or datetime.now(timezone.utc).date()
    if expires_on < checked_on:
        raise VisualError(f"visual manifest expired on {expires_on.isoformat()}")

    screenshots = manifest.get("screenshots")
    if not isinstance(screenshots, list) or not screenshots:
        raise VisualError("visual manifest has no screenshots")
    screenshot_root = Path(screenshots_root) if screenshots_root is not None else Path(root)
    seen: set[str] = set()
    for screenshot in screenshots:
        if not isinstance(screenshot, dict):
            raise VisualError("visual screenshot entry must be an object")
        relative = _safe_relative(screenshot.get("path"))
        if relative in seen:
            raise VisualError(f"duplicate visual screenshot: {relative}")
        seen.add(relative)
        expected = screenshot.get("sha256")
        if not isinstance(expected, str) or not SHA256_RE.fullmatch(expected.lower()):
            raise VisualError(f"visual screenshot sha256 invalid: {relative}")
        target = _resolve_screenshot(screenshot_root, relative)
        if not target.is_file():
            raise VisualError(f"visual screenshot missing: {relative}")
        if _sha256(target) != expected.lower():
            raise VisualError(f"visual screenshot hash mismatch: {relative}")
    return len(screenshots)


def check_manifest(
    manifest_path: Path,
    *,
    version: str,
    tag: str,
    commit: str,
    portable_sha256: str,
    exe_sha256: str,
    root: Path = ROOT,
    screenshots_root: Path | None = None,
    now: date | None = None,
) -> str:
    """Return ``template`` for a template path, otherwise ``accept``."""
    manifest_path = Path(manifest_path)
    if manifest_path.name.endswith(".template.json"):
        return "template"
    if not manifest_path.is_file():
        raise VisualError(f"visual manifest missing: {manifest_path}")
    try:
        manifest = json.loads(manifest_path.read_text(encoding="utf-8-sig"))
    except (UnicodeDecodeError, json.JSONDecodeError) as error:
        raise VisualError(f"visual manifest is not valid JSON: {manifest_path}") from error
    validate_manifest(
        manifest,
        version=version,
        tag=tag,
        commit=commit,
        portable_sha256=portable_sha256,
        exe_sha256=exe_sha256,
        root=Path(root),
        screenshots_root=screenshots_root,
        now=now,
    )
    return "accept"


def _valid_text(value: str, field: str) -> str:
    if not value or not value.strip():
        raise VisualParameterError(f"{field} is required")
    return value.strip()


def _valid_hash(value: str, field: str) -> str:
    text = _valid_text(value, field).lower()
    if not SHA256_RE.fullmatch(text):
        raise VisualParameterError(f"{field} must be a 64-hex SHA-256")
    return text


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description="Validate a release visual sign-off manifest.")
    parser.add_argument("--version", required=True)
    parser.add_argument("--tag", required=True)
    parser.add_argument("--commit", required=True)
    parser.add_argument("--portable-sha256", required=True)
    parser.add_argument("--exe-sha256", required=True)
    parser.add_argument("--manifest", type=Path)
    parser.add_argument("--root", type=Path, default=ROOT)
    parser.add_argument("--screenshots-root", type=Path)
    parser.add_argument("--now", help="override the current date for expiry checks")
    return parser


def main(argv: Iterable[str] | None = None) -> int:
    parser = build_parser()
    try:
        args = parser.parse_args(list(argv) if argv is not None else None)
        if not VERSION_RE.fullmatch(args.version or ""):
            raise VisualParameterError(f"invalid version: {args.version!r}")
        tag = _valid_text(args.tag, "tag")
        commit = _valid_text(args.commit, "commit").lower()
        if not COMMIT_RE.fullmatch(commit):
            raise VisualParameterError("commit must be a full 40-hex git commit")
        portable = _valid_hash(args.portable_sha256, "portable-sha256")
        executable = _valid_hash(args.exe_sha256, "exe-sha256")
        root = Path(args.root)
        if not root.is_dir():
            raise VisualParameterError(f"root not found: {root}")
        try:
            now = _date(args.now, "now") if args.now else None
        except VisualError as error:
            raise VisualParameterError(str(error)) from error
        manifest = args.manifest or (root / VISUAL_DIR / f"{args.version}.json")
        if manifest.name.endswith(".template.json"):
            print(f"visual manifest template skipped: {manifest}")
            return 0
        result = check_manifest(
            manifest,
            version=args.version,
            tag=tag,
            commit=commit,
            portable_sha256=portable,
            exe_sha256=executable,
            root=root,
            screenshots_root=args.screenshots_root,
            now=now,
        )
        data = json.loads(Path(manifest).read_text(encoding="utf-8-sig"))
        print(f"visual manifest verified: {args.version} ({len(data['screenshots'])} screenshots)")
        return 0
    except VisualError as error:
        print(str(error), file=sys.stderr)
        return error.exit_code
    except OSError as error:
        print(f"visual manifest I/O failure: {error}", file=sys.stderr)
        return 3
    return 2


if __name__ == "__main__":
    raise SystemExit(main())

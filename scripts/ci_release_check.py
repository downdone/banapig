"""Check tag/version, package allowlist, PE provenance and ZIP identity for CI."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import zipfile
from package_payload import load_plan, verify_payload


def version_tag(source, requested=""):
    match = re.search(r"project\(Banapig VERSION ([0-9]+\.[0-9]+\.[0-9]+) LANGUAGES", source)
    if not match:
        raise ValueError("CMake version missing")
    version = match[1]
    if requested and requested != "v"+version:
        raise ValueError("release tag must match current CMake version")
    return version


def release_inputs(root, requested=""):
    version = version_tag((root/"CMakeLists.txt").read_text(encoding="utf-8"), requested)
    notes = root/"resources/releases"/(version+".md")
    if not notes.is_file():
        raise ValueError("release notes missing for CMake version: "+version)
    lines = notes.read_text(encoding="utf-8-sig").strip().splitlines()
    if not lines or lines[0].strip() != "# Banapig "+version or not any(line.strip() for line in lines[1:]):
        raise ValueError("release notes heading/body does not match CMake version")
    return version


def source_revision(root, ref, output_name):
    def git(*args):
        return subprocess.run(["git", "-C", str(root), *args], check=True, capture_output=True, text=True).stdout.strip()
    revision = git("rev-parse", "--verify", ref+"^{commit}")
    if revision != git("rev-parse", "HEAD"):
        raise ValueError("source archive must match checked-out HEAD")
    if git("status", "--porcelain", "--untracked-files=no"):
        raise ValueError("source archive requires a clean tracked working tree")
    inputs = ["src", "resources", "scripts", "tests", "licenses", "cmake", ".github", "CMakeLists.txt", "CMakePresets.json", "dependencies.lock.json"]
    if git("ls-files", "--others", "--exclude-standard", "--", *inputs):
        raise ValueError("untracked production inputs must be committed before source archive")
    version = release_inputs(root)
    if output_name != "Banapig-"+version+"-source":
        raise ValueError("source output name must match CMake version")
    return revision


def verify(root, build, expected):
    sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
    manifest = json.loads((root/"package-manifest.json").read_text(encoding="utf-8-sig"))
    count = verify_payload(root, load_plan("scripts/package-files.json"))
    if manifest["version"] != expected or manifest["release_qualified"]:
        raise ValueError("CI only prepares explicitly unqualified prereleases")
    for name in ("Banapig.exe", "BanapigTunService.exe"):
        if sha(root/name) != sha(build/"bin"/name):
            raise ValueError("packaged EXE differs from build")
    lock = json.loads(Path("dependencies.lock.json").read_text(encoding="utf-8"))["mihomo-release"]
    if manifest["core_sha256"] != lock["executable_sha256"] or sha(root/"cores/mihomo.exe") != lock["executable_sha256"]:
        raise ValueError("package core differs from pinned core")
    archive = Path(str(root)+".zip")
    with zipfile.ZipFile(archive) as payload:
        names = {p for p in payload.namelist() if not p.endswith("/")}
        if names != {p.relative_to(root).as_posix() for p in root.rglob("*") if p.is_file()}:
            raise ValueError("ZIP differs from staged payload")
        for name in names:
            if payload.read(name) != (root/name).read_bytes():
                raise ValueError("ZIP bytes differ from staged payload")
    if sha(archive) != Path(str(archive)+".sha256").read_text(encoding="utf-8-sig").split()[0]:
        raise ValueError("ZIP SHA differs from sidecar")
    return {"passed": True, "files": count, "executable_sha256": manifest["executable_sha256"], "core_sha256": manifest["core_sha256"], "runtime_fingerprint": manifest["runtime_fingerprint"], "zip_sha256": sha(archive)}


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--package", type=Path)
    parser.add_argument("--source-ref")
    parser.add_argument("--source-output")
    parser.add_argument("--build", type=Path, default=Path("build/windows-ci"))
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    version = release_inputs(Path("."), os.environ.get("RELEASE_TAG", ""))
    if args.source_ref is not None:
        print(source_revision(Path("."), args.source_ref, args.source_output))
        raise SystemExit(0)
    if args.package:
        result = verify(args.package, args.build, version)
        if args.output:
            args.output.write_text(json.dumps(result, indent=2)+"\n", encoding="utf-8")
        print(json.dumps(result))
    else:
        if os.environ.get("GITHUB_OUTPUT"):
            with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as output:
                output.write("version="+version+"\n")
        print(version)

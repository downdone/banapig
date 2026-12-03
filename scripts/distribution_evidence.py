"""Content-addressed verification receipts; no build, network or publication side effects."""
import argparse
import hashlib
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
INPUTS = ("src", "resources", "scripts", "tests", "cmake", "licenses", "cores/manifest.json",
          "CMakeLists.txt", "CMakePresets.json", "dependencies.lock.json")

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def identity(root, preset, selection):
    entries = {}
    for name in INPUTS:
        base = root / name
        for path in sorted(base.rglob("*") if base.is_dir() else [base]):
            if path.is_file() and "__pycache__" not in path.parts and path.suffix != ".pyc":
                entries[path.relative_to(root).as_posix()] = digest(path)
    build = root / "build" / preset
    for name in ("CMakeCache.txt", "bin/Banapig.exe", "bin/BanapigTunService.exe", "bin/BanapigWireGuard.exe", "bin/BanapigLauncher.exe", "bin/BanapigUpdater.exe"):
        path = build / name
        if path.is_file(): entries["build/" + preset + "/" + name] = digest(path)
    cache = build / "CMakeCache.txt"
    if cache.is_file():
        for line in cache.read_text(encoding="utf-8", errors="replace").splitlines():
            match = re.match(r"(CMAKE_CXX_COMPILER|CMAKE_MAKE_PROGRAM):[^=]+=(.+)", line)
            if match:
                tool = Path(match[2])
                entries["tool/" + match[1]] = digest(tool) if tool.is_file() else "missing"
            match = re.match(r"Qt6_DIR:[^=]+=(.+)", line)
            if match:
                qt = Path(match[1]).parents[2]
                for runtime in sorted((qt / "bin").glob("*.dll")):
                    entries["qt/" + runtime.name] = digest(runtime)
    for core in sorted((root / "cores").glob("*.exe")):
        entries["cores/" + core.name] = digest(core)
    return hashlib.sha256(json.dumps([preset, selection, entries], sort_keys=True).encode()).hexdigest()

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("action", choices=["query", "record", "identity"])
    parser.add_argument("--preset", required=True)
    parser.add_argument("--selection", required=True)
    parser.add_argument("--expected-identity")
    args = parser.parse_args()
    if not args.preset.replace("-", "").isalnum(): raise ValueError("Invalid build preset")
    key = identity(ROOT, args.preset, args.selection)
    path = ROOT / "build/distribution-evidence" / (key + ".json")
    command = ["scripts/test.ps1", "-Preset", args.preset]
    if args.selection != "default": command += ["-TestRegex", args.selection]
    if args.action == "identity":
        print(key)
        return
    if args.action == "record" and args.expected_identity != key:
        raise ValueError("Inputs changed during verification; no passing receipt recorded")
    if args.action == "query":
        # A damaged or foreign receipt never grants reuse.
        try:
            receipt = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, ValueError):
            receipt = {}
        valid = isinstance(receipt, dict) and receipt.get("schema") == 1 and receipt.get("identity") == key and receipt.get("selection") == args.selection and receipt.get("passed") is True and receipt.get("command") == command
        print("verified" if valid else "missing")
    else:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(json.dumps({"schema": 1, "identity": key, "selection": args.selection, "command": command, "passed": True}), encoding="utf-8")

if __name__ == "__main__": main()

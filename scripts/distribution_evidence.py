"""Content-addressed verification receipts; no build, network or publication side effects."""
import argparse
import hashlib
import json
import re
import shutil
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
INPUTS = ("src", "resources", "scripts", "tests", "cmake", ".github", "licenses", "cores/manifest.json",
          "CMakeLists.txt", "CMakePresets.json", "dependencies.lock.json")

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def selected_test_inputs(root, preset, selection):
    build = root / 'build' / preset
    ctest = shutil.which('ctest')
    if not ctest or not (build / 'CTestTestfile.cmake').is_file():
        return {'tests/discovery': 'unavailable'}, False
    arguments = [ctest, '--test-dir', str(build), '--show-only=json-v1', '--no-tests=error']
    if selection != 'default':
        arguments += ['--tests-regex', selection]
    try:
        result = subprocess.run(arguments, capture_output=True, text=True, encoding='utf-8', timeout=30, check=True)
        tests = json.loads(result.stdout)['tests']
        if not isinstance(tests, list) or not tests:
            raise ValueError('Empty test selection')
        entries = {'tests/tool': digest(Path(ctest))}
        ready = True
        for test in tests:
            command = test['command']
            if not isinstance(command, list) or not command or not all(isinstance(part, str) for part in command):
                raise ValueError('Invalid test command')
            name = test['name']
            # Backtrace indices depend on unrelated tests; actual commands and properties own reuse.
            entries['tests/' + name] = {'command': command, 'properties': test.get('properties', [])}
            executable = Path(command[0])
            if not executable.is_file():
                executable = Path(shutil.which(command[0]) or str(executable))
            entries['tests/program/' + str(executable)] = digest(executable) if executable.is_file() else 'missing'
            ready = ready and executable.is_file()
            for argument in command[1:]:
                script = Path(argument)
                if script.suffix.lower() in {'.py', '.ps1', '.cmake', '.sh', '.bat', '.cmd'} and script.is_file():
                    entries['tests/script/' + str(script)] = digest(script)
        return entries, ready
    except (OSError, ValueError, KeyError, TypeError, subprocess.SubprocessError):
        return {'tests/discovery': 'invalid'}, False


def snapshot(root, preset, selection):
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
                for plugin in sorted((qt / 'plugins').rglob('*.dll')):
                    entries['qt/plugins/' + plugin.relative_to(qt / 'plugins').as_posix()] = digest(plugin)
    for core in sorted((root / "cores").glob("*.exe")):
        entries["cores/" + core.name] = digest(core)
    tests, ready = selected_test_inputs(root, preset, selection)
    entries.update(tests)
    return hashlib.sha256(json.dumps([2, preset, selection, entries], sort_keys=True).encode()).hexdigest(), ready


def identity(root, preset, selection):
    return snapshot(root, preset, selection)[0]

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("action", choices=["query", "record", "identity"])
    parser.add_argument("--preset", required=True)
    parser.add_argument("--selection", required=True)
    parser.add_argument("--expected-identity")
    args = parser.parse_args()
    if not args.preset.replace("-", "").isalnum(): raise ValueError("Invalid build preset")
    key, ready = snapshot(ROOT, args.preset, args.selection)
    path = ROOT / "build/distribution-evidence" / (key + ".json")
    command = ["scripts/test.ps1", "-Preset", args.preset]
    if args.selection != "default": command += ["-TestRegex", args.selection]
    if args.action == "identity":
        print(key)
        return
    if args.action == "record" and args.expected_identity != key:
        raise ValueError("Inputs changed during verification; no passing receipt recorded")
    if args.action == 'record' and not ready:
        raise ValueError('Test discovery or executable inputs unavailable; no passing receipt recorded')
    if args.action == "query":
        # A damaged or foreign receipt never grants reuse.
        try:
            receipt = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, ValueError):
            receipt = {}
        valid = ready and isinstance(receipt, dict) and receipt.get("schema") == 2 and receipt.get("identity") == key and receipt.get("selection") == args.selection and receipt.get("passed") is True and receipt.get("command") == command
        print("verified" if valid else "missing")
    else:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(json.dumps({"schema": 2, "identity": key, "selection": args.selection, "command": command, "passed": True}), encoding="utf-8")

if __name__ == "__main__": main()

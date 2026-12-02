"""Collect only selected tests' Qt XML outputs changed during this CTest run."""
import argparse
import json
import shutil
import sys
import xml.etree.ElementTree as ET
from pathlib import Path


def collect(selection, root, started, destination):
    root = root.resolve()
    destination.mkdir(parents=True, exist_ok=True)
    messages = []
    for test in selection["tests"]:
        command = test.get("command", [])
        for index, argument in enumerate(command[:-1]):
            if argument != "-o" or not command[index + 1].endswith(",xml"):
                continue
            path = Path(command[index + 1][:-4])
            if not path.is_absolute():
                path = root / path
            path = path.resolve()
            if not path.is_relative_to(root) or not path.exists() or path.stat().st_mtime < started:
                continue
            relative = path.relative_to(root)
            target = destination / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(path, target)
            try:
                document = ET.parse(path)
                for case in document.findall(".//TestFunction"):
                    for incident in case.findall("Incident[@type='fail']"):
                        messages.append(f"{test['name']} :: {case.get('name')} :: {incident.findtext('Description', '')}")
            except ET.ParseError as error:
                messages.append(f"{test['name']} :: malformed XML {relative}: {error}")
    return messages


if __name__ == "__main__":
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="backslashreplace")
    parser = argparse.ArgumentParser()
    parser.add_argument("selection", type=Path)
    parser.add_argument("root", type=Path)
    parser.add_argument("started", type=float)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    for message in collect(json.loads(args.selection.read_text(encoding="utf-8-sig")),
                           args.root, args.started, args.destination):
        print(message)

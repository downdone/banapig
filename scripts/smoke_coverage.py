"""Validate packaged screenshots against actual destinations and compatibility units."""
import argparse
import hashlib
import json
from pathlib import Path


def validate(records, manifest, directory):
    if len(records) != len(manifest["units"]):
        raise ValueError("Smoke unit count differs from manifest")
    for index, (record, unit) in enumerate(zip(records, manifest["units"])):
        if record.get("page") != index or record.get("unit") != unit:
            raise ValueError(f"Unexpected smoke unit at {index}: {unit}")
        screenshot = directory / f"page-{index}.png"
        if hashlib.sha256(screenshot.read_bytes()).hexdigest() != record.get("screenshot_sha256"):
            raise ValueError(f"Screenshot hash mismatch: {unit}")
    for destination in manifest["destinations"] + manifest["compatibility"]:
        record = next(r for r in records if r["unit"] == destination["unit"])
        if any(record.get(key) != destination[key] for key in ("view", "area")):
            raise ValueError(f"Wrong destination: {destination['unit']}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--screenshots", type=Path, required=True)
    args = parser.parse_args()
    manifest = json.loads(Path(__file__).with_name("smoke-units.json").read_text(encoding="utf-8"))
    records = json.loads((args.screenshots / "page-routes.json").read_text(encoding="utf-8-sig"))
    validate(records, manifest, args.screenshots)
    print(f"Smoke coverage: {len(manifest['destinations'])} destinations, {len(records)} units")

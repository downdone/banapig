"""Build-time NSIS adapter for the existing Qt-independent design token source."""
from pathlib import Path
import argparse
import math
import re


def installer_tokens(source: str) -> dict[str, int]:
    def aggregate(name):
        match = re.search(r"inline constexpr \w+ " + name + r"\{([^}]+)\}", source)
        if not match:
            raise ValueError("Missing design token aggregate: " + name)
        return [float(value.strip()) for value in match[1].split(",")]

    geometry, typography = aggregate("geometry"), aggregate("typography")
    if len(geometry) != 32 or len(typography) != 8:
        raise ValueError("Design token shape changed; review the native installer adapter")
    # Native dialog resources scale all DLU geometry with their font; round to the nearest whole point.
    return {"UiBodyPoints": round(typography[0]),
            "UiHeadingPoints": math.ceil(typography[4]),
            "UiRow": int(geometry[0]), "UiGap": int(geometry[2]),
            "UiRowU": math.ceil(geometry[0]/2), "UiGapU": math.ceil(geometry[2]/2),
            "UiFieldU": math.ceil(geometry[0]*4/2)}


def write_tokens(source: Path, output: Path):
    tokens = installer_tokens(source.read_text(encoding="utf-8"))
    if any(value <= 0 for value in tokens.values()):
        raise ValueError("Native installer metrics must be positive")
    output.write_text("; Generated from ShadowrocketStyle.h; DLU layout scales with the native font.\n" +
                      "".join(f"!define {name} {value}\n" for name, value in tokens.items()),
                      encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    write_tokens(args.source, args.output)

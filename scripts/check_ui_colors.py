#!/usr/bin/env python3
"""脱离 GUI 的配色对比度审计。

直接解析 `src/ui/design/ShadowrocketStyle.h` 的四套调色板，按 WCAG 2.x 计算对比度，
不启动 Qt、不依赖构建产物。这样配色问题在任何机器上都能被门禁发现。

判据（与 `docs/design/ui-assets-and-color.md` 的分工一致）：
- 正文与语义色对背景 ≥ 4.5:1；
- 交互边界（`track` 承担 outline 角色）≥ 3:1；
- 装饰性分隔线（`border`）不承担 3:1 义务，只要求 ≥ 1.2:1 以免完全不可见。
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
STYLE = ROOT / "src" / "ui" / "design" / "ShadowrocketStyle.h"

FIELDS = [
    "window", "sidebar", "surface", "ink", "secondary", "disabled",
    "border", "separator", "brand", "selection", "primary", "onPrimary",
    "hover", "focus", "control", "pressed", "primaryPressed",
    "success", "warning", "error", "track", "artworkSurface", "switchOn",
]

PALETTE = re.compile(r"inline constexpr Colors (\w+)\{([^}]*)\}")
HEX = re.compile(r'"#([0-9a-fA-F]{6})"')
CONSTANT = re.compile(r'"[^"]*"|\b([A-Za-z]\w*)\b')

# (前景, 背景, 最低对比度, 说明)
PAIRS = [
    ("ink", "surface", 4.5, "正文在内容面"),
    ("ink", "window", 4.5, "正文在窗口底"),
    ("ink", "sidebar", 4.5, "正文在侧栏"),
    ("ink", "hover", 4.5, "正文在悬停行"),
    ("brand", "selection", 4.5, "选中导航文字"),
    ("secondary", "selection", 4.5, "选中行次级文字"),
    ("onPrimary", "primaryPressed", 4.5, "按下的主按钮"),
    ("ink", "pressed", 4.5, "按下的控件文字"),
    ("ink", "selection", 4.5, "正文在选中行"),
    ("secondary", "surface", 4.5, "次级文字"),
    ("secondary", "window", 4.5, "次级文字在窗口底"),
    ("brand", "surface", 4.5, "强调色作文字"),
    ("success", "surface", 4.5, "成功色作文字"),
    ("warning", "surface", 4.5, "警告色作文字"),
    ("error", "surface", 4.5, "错误色作文字"),
    ("onPrimary", "primary", 4.5, "主按钮文字"),
    ("track", "surface", 3.0, "交互边界（outline 角色）"),
    ("track", "control", 3.0, "交互边界在控件面"),
    ("focus", "window", 3.0, "焦点环"),
    ("switchOn", "surface", 3.0, "开关开启态"),
    ("border", "surface", 1.2, "装饰分隔线（不承担 3:1）"),
]


def luminance(hex_value: str) -> float:
    def channel(raw: str) -> float:
        value = int(raw, 16) / 255.0
        return value / 12.92 if value <= 0.04045 else ((value + 0.055) / 1.055) ** 2.4

    r, g, b = (channel(hex_value[i : i + 2]) for i in (0, 2, 4))
    return 0.2126 * r + 0.7152 * g + 0.0722 * b


def contrast(foreground: str, background: str) -> float:
    a, b = luminance(foreground), luminance(background)
    light, dark = max(a, b), min(a, b)
    return (light + 0.05) / (dark + 0.05)


def parse_palettes(text: str) -> dict[str, dict[str, str]]:
    """解析四套调色板。值可以是字面量，也可以引用同文件里的常量。"""
    constants = {}
    for match in re.finditer(r'inline constexpr const char\* (\w+)\s*=\s*"#([0-9a-fA-F]{6})"', text):
        constants[match.group(1)] = match.group(2).lower()

    palettes: dict[str, dict[str, str]] = {}
    for match in PALETTE.finditer(text):
        name, body = match.group(1), match.group(2)
        tokens = CONSTANT.findall(body)
        values: list[str] = []
        for raw in re.finditer(r'"#([0-9a-fA-F]{6})"|([A-Za-z]\w*)', body):
            if raw.group(1):
                values.append(raw.group(1).lower())
            elif raw.group(2) in constants:
                values.append(constants[raw.group(2)])
        if len(values) != len(FIELDS):
            raise ValueError(f"{name} 有 {len(values)} 个颜色，期望 {len(FIELDS)}")
        palettes[name] = dict(zip(FIELDS, values))
    if len(palettes) != 4:
        raise ValueError(f"期望四套调色板，实际 {len(palettes)}")
    return palettes


def audit(palettes: dict[str, dict[str, str]]) -> list[str]:
    problems = []
    for name, palette in palettes.items():
        if name == "light":
            def lightness(role: str) -> float:
                return 116 * luminance(palette[role]) ** (1 / 3) - 16
            for role, minimum_delta in (("hover", 2), ("pressed", 5)):
                if lightness("control") - lightness(role) < minimum_delta:
                    problems.append(f"light: control/{role} 明度差不足 {minimum_delta}")
            if contrast(palette["selection"], palette["window"]) < 1.18:
                problems.append("light: selection/window 对比度不足 1.18")
        if name in ("dark", "highContrastDark") and contrast(palette["selection"], palette["hover"]) < 1.25:
            problems.append(f"{name}: selection/hover 对比度不足 1.25")
        for foreground, background, minimum, note in PAIRS:
            ratio = contrast(palette[foreground], palette[background])
            if ratio + 1e-9 < minimum:
                problems.append(
                    f"{name}: {foreground}/{background} 对比度 {ratio:.2f} < {minimum}（{note}）"
                )
    return problems


def run(root: Path) -> int:
    try:
        palettes = parse_palettes((root / "src/ui/design/ShadowrocketStyle.h").read_text(encoding="utf-8"))
    except (OSError, ValueError) as error:
        print(f"配色审计无法解析：{error}", file=sys.stderr)
        return 1
    problems = audit(palettes)
    for line in problems:
        print(line, file=sys.stderr)
    print(f"UI colours: {len(palettes)} 套外观 × {len(PAIRS)} 对，{len(problems)} findings")
    return 1 if problems else 0


def self_test() -> int:
    import tempfile

    root = Path(tempfile.mkdtemp(prefix="banapig-colour-"))
    (root / "src/ui/design").mkdir(parents=True)
    # 故意用极端配色：文字全黑、背景全白，必然通过；再把 ink 改成白，必然失败。
    good = ["#000000"] * len(FIELDS)
    for index, field in enumerate(FIELDS):
        if field in {"window", "sidebar", "surface", "hover", "selection", "control", "pressed"}:
            good[index] = "#ffffff"
        if field == "border":
            good[index] = "#cccccc"
        if field == "onPrimary":
            good[index] = "#ffffff"
    body = ("#pragma once\n"
            + "".join("inline constexpr Colors p%d{%s};\n" % (i, ", ".join(f'"{c}"' for c in good))
                      for i in range(4)))
    (root / "src/ui/design/ShadowrocketStyle.h").write_text(body, encoding="utf-8")
    if run(root) != 0:
        print("self-test: 合格配色被误报", file=sys.stderr)
        return 1

    bad = list(good)
    bad[FIELDS.index("ink")] = "#ffffff"
    body = ("#pragma once\n"
            + "".join("inline constexpr Colors p%d{%s};\n" % (i, ", ".join(f'"{c}"' for c in bad))
                      for i in range(4)))
    (root / "src/ui/design/ShadowrocketStyle.h").write_text(body, encoding="utf-8")
    if run(root) != 1:
        print("self-test: 低对比度未被发现", file=sys.stderr)
        return 1
    print("UI colours self-test: OK")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--self-test", action="store_true")
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    if args.self_test:
        return self_test()
    return run(args.root)


if __name__ == "__main__":
    raise SystemExit(main())
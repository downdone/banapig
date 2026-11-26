#!/usr/bin/env python3
"""UI 控件与布局规范的现状度量。

用途
----
`docs/design/ui-component-specification.md` 里的"现状偏差"数字必须可复现。本脚本只做度量、
不做判定（退出码恒为 0），作为后续门禁（S4）的判据来源。

度量项
------
1. 间距/边距调用：总数、纯零重置、非零值是否落在 4/8/12/16/24/32 网格；
2. 固定尺寸：`setFixedHeight/Width/Size`、`setMinimum*`、`setMaximumHeight` 的出现次数与取值分布；
3. 字体设置：`setPointSizeF/setPixelSize/setFont` 等直接设置字体的位置；
4. QSS 字面量：`font-size` 是否全部走 token、`px` 数值、`border-radius` 数字；
5. 布局类使用：QVBox/QHBox/QGrid/QForm/QStacked/QSplitter/QScrollArea/QTabWidget 计数。

用法
----
    python scripts/measure_ui_spec.py            # 人读报告
    python scripts/measure_ui_spec.py --json     # 机器读
"""

from __future__ import annotations

import json
import re
import sys
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
UI_DIR = ROOT / "src" / "ui"
QSS_SOURCE = UI_DIR / "design" / "ShadowrocketStyleSheet.cpp"

GRID = {0, 4, 8, 12, 16, 24, 32}
SPACING_CALL = re.compile(
    r"(?:->|\.)(setContentsMargins|setSpacing|setMargin|setHorizontalSpacing|setVerticalSpacing)\(([^)]*)\)"
)
PURE_NUMBER = re.compile(r"^-?\d+$")


def literal_ints(args: str) -> list[int]:
    """只把纯数字实参当字面量；`UiTheme::Spacing3` 这类 token 不算数字。"""
    values = []
    for raw in args.split(","):
        value = raw.strip()
        if PURE_NUMBER.match(value):
            values.append(int(value))
    return values
FIXED_CALL = re.compile(r"->(setFixedHeight|setFixedWidth|setFixedSize|setFixedSize)\(([^)]*)\)")
MIN_CALL = re.compile(r"->(setMinimumHeight|setMinimumWidth|setMaximumHeight)\(([^)]*)\)")
FONT_CALL = re.compile(r"(?:->|\.)(setPointSizeF|setPointSize|setPixelSize|setFont)\(")
LAYOUTS = (
    "QVBoxLayout",
    "QHBoxLayout",
    "QGridLayout",
    "QFormLayout",
    "QStackedWidget",
    "QSplitter",
    "QScrollArea",
    "QTabWidget",
)


def ui_sources() -> dict[Path, str]:
    return {
        path: path.read_text(encoding="utf-8", errors="replace")
        for path in sorted(UI_DIR.rglob("*"))
        if path.suffix in {".cpp", ".h"}
    }


def spacing_report(texts: dict[Path, str]) -> dict:
    calls: list[tuple[str, list[int], str]] = []
    for path, text in texts.items():
        for match in SPACING_CALL.finditer(text):
            values = literal_ints(match.group(2))
            calls.append((match.group(1), values, path.name))
    zero_only = sum(1 for _, values, _ in calls if values and all(value == 0 for value in values))
    counter: Counter[int] = Counter()
    for _, values, _ in calls:
        counter.update(values)
    off_grid = {value: count for value, count in counter.items() if value not in GRID}
    return {
        "calls": len(calls),
        "zero_resets": zero_only,
        "non_zero": len(calls) - zero_only,
        "values": dict(counter.most_common()),
        "off_grid_values": dict(sorted(off_grid.items(), key=lambda item: -item[1])),
        "off_grid_occurrences": sum(off_grid.values()),
    }


def fixed_report(texts: dict[Path, str]) -> dict:
    fixed: Counter[str] = Counter()
    for path, text in texts.items():
        for name, args in FIXED_CALL.findall(text):
            numeric = literal_ints(args)
            label = f"{name}({','.join(str(v) for v in numeric)})" if numeric else f"{name}(token)"
            fixed[label] += 1
    minimum: Counter[str] = Counter()
    for path, text in texts.items():
        for name, args in MIN_CALL.findall(text):
            minimum[f"{name}({args.strip()})"] += 1
    return {"fixed": dict(fixed), "limits": dict(minimum)}


def font_report(texts: dict[Path, str]) -> dict:
    counts: Counter[str] = Counter()
    for path, text in texts.items():
        for match in FONT_CALL.finditer(text):
            counts[match.group(1)] += 1
    return dict(counts)


def qss_report() -> dict:
    text = QSS_SOURCE.read_text(encoding="utf-8", errors="replace")
    font_sizes = re.findall(r"font-size:\s*([^;]+);", text)
    return {
        "font_size_declarations": len(font_sizes),
        "font_size_tokens": sum(1 for value in font_sizes if value.strip().startswith("@")),
        "px_values": len(re.findall(r"\b\d+px\b", text)),
        "numeric_border_radius": len(re.findall(r"border-radius:\s*\d+", text)),
    }


def layout_report(texts: dict[Path, str]) -> dict:
    result = {}
    for name in LAYOUTS:
        pattern = re.compile(rf"\bnew {name}\b")
        result[name] = sum(len(pattern.findall(text)) for text in texts.values())
    return result


def collect() -> dict:
    texts = ui_sources()
    return {
        "sources": len(texts),
        "spacing": spacing_report(texts),
        "sizes": fixed_report(texts),
        "fonts": font_report(texts),
        "qss": qss_report(),
        "layouts": layout_report(texts),
    }


def print_report(data: dict) -> None:
    spacing = data["spacing"]
    print(f"扫描文件: {data['sources']}")
    print()
    print("== 边距/间距 ==")
    print(f"  调用 {spacing['calls']}，纯零重置 {spacing['zero_resets']}，非零/混合 {spacing['non_zero']}")
    print(f"  不在 4/8/12/16/24/32 网格的取值: {spacing['off_grid_values']}")
    print(f"  非网格取值出现次数: {spacing['off_grid_occurrences']}")
    print()
    print("== 固定尺寸 ==")
    print(f"  setFixed* 调用 {sum(data['sizes']['fixed'].values())} 次，取值分布:")
    for key, count in sorted(data["sizes"]["fixed"].items(), key=lambda item: -item[1])[:12]:
        print(f"    {key}: {count}")
    print(f"  setMinimum*/setMaximumHeight 调用 {sum(data['sizes']['limits'].values())} 次")
    print()
    print("== 字体设置 ==")
    for key, count in sorted(data["fonts"].items(), key=lambda item: -item[1]):
        print(f"  {key}: {count}")
    print()
    print("== QSS ==")
    qss = data["qss"]
    print(f"  font-size 声明 {qss['font_size_declarations']}，其中 token {qss['font_size_tokens']}")
    print(f"  px 数值 {qss['px_values']}，border-radius 数字 {qss['numeric_border_radius']}")
    print()
    print("== 布局类 ==")
    for key, count in data["layouts"].items():
        print(f"  {key}: {count}")


def main(argv: list[str]) -> int:
    data = collect()
    if "--json" in argv:
        print(json.dumps(data, ensure_ascii=False, indent=2))
    else:
        print_report(data)
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))

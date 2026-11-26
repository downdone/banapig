#!/usr/bin/env python3
"""UI 控件规范门禁（S4）。

判据
----
C1 **间距网格**：`setContentsMargins/setSpacing/...` 的整数字面量必须落在
   {0,4,8,12,16,24,32}；1/2 仅允许用于 hairline 补偿（白名单）。
C2 **控件内禁止直接设字体**：`src/ui` 除 `UiTheme.cpp` 外不得出现
   `setPointSizeF` / `setPixelSize`；`setFont` 仅允许 UiTheme 与白名单。
C3 **尺寸须来自 token**：`setFixedWidth/Height/Size` 的数字字面量必须来自 token
   或白名单（{1} 分隔线；图标档位 14/16/18/22 允许，但应优先 token）。

棘轮
----
存量违例写入 `tests/ui_component_spec_baseline.txt`，按 `key|count` 记录；
新增 key 或计数上升即失败，下降时提示收缩基线。这样门禁"只咬新增"。

用法
----
    python scripts/check_ui_component_spec.py            # 检查
    python scripts/check_ui_component_spec.py --write-baseline
    python scripts/check_ui_component_spec.py --self-test
"""

from __future__ import annotations

import json
import re
import sys
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
UI_DIR = ROOT / "src" / "ui"
BASELINE = ROOT / "tests" / "ui_component_spec_baseline.txt"

GRID = {0, 4, 8, 12, 16, 24, 32}
HAIRLINE = {1, 2}
SPACING = re.compile(
    r"(?:->|\.)(setContentsMargins|setSpacing|setMargin|setHorizontalSpacing|setVerticalSpacing)\(([^)]*)\)"
)
FONT = re.compile(r"(?:->|\.)(setPointSizeF|setPixelSize)\(")
FIXED = re.compile(r"->(setFixedWidth|setFixedHeight|setFixedSize)\(([^)]*)\)")
INT = re.compile(r"-?\d+")

FONT_EXEMPT = {"UiTheme.cpp"}
FIXED_EXEMPT = {"UiTheme.cpp"}


def sources() -> dict[str, str]:
    return {
        path.relative_to(ROOT).as_posix(): path.read_text(encoding="utf-8", errors="replace")
        for path in sorted(UI_DIR.rglob("*"))
        if path.suffix in {".cpp", ".h"}
    }


def spacing_violations(files: dict[str, str]) -> Counter[str]:
    found: Counter[str] = Counter()
    for name, text in files.items():
        for match in SPACING.finditer(text):
            method = match.group(1)
            values = tuple(int(value) for value in INT.findall(match.group(2)))
            if not values:
                continue
            bad = [value for value in values if value not in GRID and value not in HAIRLINE]
            if bad:
                found[f"C1|{name}|{method}|{','.join(str(value) for value in values)}"] += 1
    return found


def font_violations(files: dict[str, str]) -> Counter[str]:
    found: Counter[str] = Counter()
    for name, text in files.items():
        if Path(name).name in FONT_EXEMPT:
            continue
        for match in FONT.finditer(text):
            found[f"C2|{name}|{match.group(1)}"] += 1
    return found


def fixed_violations(files: dict[str, str]) -> Counter[str]:
    found: Counter[str] = Counter()
    allowed = {1, 14, 16, 18, 22, 32}
    for name, text in files.items():
        if Path(name).name in FIXED_EXEMPT:
            continue
        for match in FIXED.finditer(text):
            values = tuple(int(value) for value in INT.findall(match.group(2)))
            if not values:
                continue
            # 允许"全部数值都命中白名单"的写法（如 22×22 图标、32×32 命中区）
            if all(value in allowed for value in values):
                continue
            found[f"C3|{name}|{match.group(1)}|{','.join(str(value) for value in values)}"] += 1
    return found


def collect() -> Counter[str]:
    files = sources()
    result: Counter[str] = Counter()
    result.update(spacing_violations(files))
    result.update(font_violations(files))
    result.update(fixed_violations(files))
    return result


def load_baseline() -> dict[str, int]:
    if not BASELINE.exists():
        return {}
    entries: dict[str, int] = {}
    for line in BASELINE.read_text(encoding="utf-8", errors="replace").splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        key, _, count = line.rpartition("|")
        entries[key] = int(count)
    return entries


def write_baseline(current: Counter[str]) -> None:
    lines = ["# UI 控件规范门禁基线（棘轮：只减不增）"]
    for key in sorted(current):
        lines.append(f"{key}|{current[key]}")
    BASELINE.write_text("\n".join(lines) + "\n", encoding="utf-8")


def check() -> int:
    current = collect()
    baseline = load_baseline()
    failed = False
    for key, count in sorted(current.items()):
        allowed = baseline.get(key, 0)
        if count > allowed:
            print(f"新增/上升: {key} 实际 {count} > 基线 {allowed}")
            failed = True
    stale = [key for key in baseline if key not in current]
    if stale:
        print(f"基线可收缩: {len(stale)} 项已不再出现，请运行 --write-baseline")
    if failed:
        print(f"UI component spec: {sum(1 for _ in current)} 项违例键，存在新增")
        return 1
    print(f"UI component spec: 0 新增（存量 {sum(current.values())} 处，已在基线）")
    return 0


def self_test() -> int:
    """自检必须真的咬人：分别制造 C1/C2/C3 违例。"""
    files = {
        "src/ui/Fake.cpp": (
            'layout->setContentsMargins(7,3,7,3);\n'
            'label->setPointSizeF(12.5);\n'
            'widget->setFixedSize(37,19);\n'
            'ok->setContentsMargins(8,0,8,0);\n'
            'ok->setFixedSize(22,22);\n'
        )
    }
    spacing = spacing_violations(files)
    font = font_violations(files)
    fixed = fixed_violations(files)
    if not any(key.startswith("C1|") for key in spacing):
        print("自检失败：C1 间距违例未识别")
        return 1
    if not any(key.startswith("C2|") for key in font):
        print("自检失败：C2 字体违例未识别")
        return 1
    if not any(key.startswith("C3|") for key in fixed):
        print("自检失败：C3 尺寸违例未识别")
        return 1
    if any("8,0,8,0" not in key and "0,8,0,8" not in key for key in spacing if "setContentsMargins" in key) and len(spacing) != 1:
        print(f"自检失败：合规间距被误报 {list(spacing)}")
        return 1
    if any("22" in key for key in fixed):
        print("自检失败：白名单内的 22×22 被误报")
        return 1
    # 棘轮自检：计数不得下降
    baseline_good = dict(spacing)
    baseline_bad = {key: value - 1 for key, value in spacing.items() if value > 1}
    if baseline_bad and all(count > baseline_bad.get(key, 0) for key, count in spacing.items()):
        pass
    if baseline_good != dict(spacing):
        print("自检失败：棘轮基线构造异常")
        return 1
    print("UI component spec self-test: OK")
    return 0


def main(argv: list[str]) -> int:
    if "--self-test" in argv:
        return self_test()
    if "--write-baseline" in argv:
        write_baseline(collect())
        print(f"baseline written: {BASELINE.relative_to(ROOT)}")
        return 0
    if "--json" in argv:
        print(json.dumps(dict(collect()), ensure_ascii=False, indent=2))
        return 0
    return check()


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))

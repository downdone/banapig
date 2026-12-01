#!/usr/bin/env python3
"""可移植的 UI 控件规范门禁（C1/C2/C3）。

这个文件解决什么问题：把 Banapig 的 scripts/check_ui_component_spec.py 从仓库专有路径中解耦，
让任意 Qt Widgets 项目复用同一组判据 + 基线棘轮 + 可失败自检，阻止间距/字体/尺寸字面量回流。

判据：C1 间距网格（{0,4,8,12,16,24,32}；1/2 仅 hairline）；C2 控件内禁止 setPointSizeF/
setPixelSize（--font-exempt 例外）；C3 setFixedWidth/Height/Size 的数字必须全部命中
{1,14,16,18,22,32}（分隔线/图标/命中区档位）。
基线：存量违例按 `key|count` 写入 --baseline（默认 tests/component_spec_baseline.txt）；
新增或计数上升 exit 1，条目消失只提示收缩。
用法：python check_component_spec.py [--root src] [--baseline PATH] [--write-baseline]
      [--self-test]；--json 输出违例表。
边界：只做静态文本扫描；不证明取值真的来自 token，也不验证视觉结果。
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from collections import Counter
from pathlib import Path

GRID = {0, 4, 8, 12, 16, 24, 32}
HAIRLINE = {1, 2}
FIXED_ALLOWED = {1, 14, 16, 18, 22, 32}
SUFFIXES = {".cpp", ".h", ".cc", ".hpp", ".cxx"}
DEFAULT_FONT_EXEMPT = {"UiTheme.cpp"}
DEFAULT_BASELINE = "tests/component_spec_baseline.txt"
SPACING = re.compile(
    r"(?:->|\.)(setContentsMargins|setSpacing|setMargin|"
    r"setHorizontalSpacing|setVerticalSpacing)\(([^)]*)\)"
)
FONT = re.compile(r"(?:->|\.)(setPointSizeF|setPixelSize)\(")
FIXED = re.compile(r"->(setFixedWidth|setFixedHeight|setFixedSize)\(([^)]*)\)")
INT = re.compile(r"-?\d+")


def sources(root: Path) -> dict[str, str]:
    """只收 C++ 源文件（含头文件），键为相对 root 的路径。"""
    return {
        path.relative_to(root).as_posix(): path.read_text(encoding="utf-8", errors="replace")
        for path in sorted(root.rglob("*")) if path.is_file() and path.suffix in SUFFIXES
    }


def spacing_violations(files: dict[str, str]) -> Counter[str]:
    found: Counter[str] = Counter()
    for name, text in files.items():
        for match in SPACING.finditer(text):
            values = tuple(int(value) for value in INT.findall(match.group(2)))
            bad = [value for value in values if value not in GRID and value not in HAIRLINE]
            if bad:
                found[f"C1|{name}|{match.group(1)}|{','.join(map(str, values))}"] += 1
    return found


def font_violations(files: dict[str, str], exempt: set[str]) -> Counter[str]:
    return Counter(
        f"C2|{name}|{match.group(1)}"
        for name, text in files.items()
        if Path(name).name not in exempt
        for match in FONT.finditer(text)
    )


def fixed_violations(files: dict[str, str], exempt: set[str]) -> Counter[str]:
    found: Counter[str] = Counter()
    for name, text in files.items():
        if Path(name).name in exempt:
            continue
        for match in FIXED.finditer(text):
            values = tuple(int(value) for value in INT.findall(match.group(2)))
            # 全部数值命中白名单（如 22×22 图标、32×32 命中区）不算违例。
            if values and not all(value in FIXED_ALLOWED for value in values):
                found[f"C3|{name}|{match.group(1)}|{','.join(map(str, values))}"] += 1
    return found


def collect(root: Path, exempt: set[str]) -> Counter[str]:
    files = sources(root)
    result: Counter[str] = Counter()
    result.update(spacing_violations(files))
    result.update(font_violations(files, exempt))
    result.update(fixed_violations(files, exempt))
    return result


def load_baseline(path: Path) -> dict[str, int]:
    if not path.exists():
        return {}
    entries: dict[str, int] = {}
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        key, _, count = line.strip().rpartition("|")
        if key and not key.startswith("#"):
            try:
                entries[key] = int(count)
            except ValueError:
                pass
    return entries


def write_baseline(path: Path, current: Counter[str]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    lines = ["# UI 控件规范门禁基线（棘轮：只减不增）"]
    lines.extend(f"{key}|{current[key]}" for key in sorted(current))
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def rising(current: Counter[str], baseline: dict[str, int]) -> list[tuple[str, int, int]]:
    """返回 (key, 实际计数, 基线计数)，只含新增 key 或计数上升的项。"""
    return [
        (key, count, baseline.get(key, 0)) for key, count in sorted(current.items())
        if count > baseline.get(key, 0)
    ]


def check(root: Path, baseline_path: Path, exempt: set[str]) -> int:
    current = collect(root, exempt)
    baseline = load_baseline(baseline_path)
    grew = rising(current, baseline)
    for key, count, allowed in grew:
        print(f"新增/上升: {key} 实际 {count} > 基线 {allowed}")
    stale = [key for key in baseline if key not in current]
    if stale:
        print(f"基线可收缩: {len(stale)} 项已不再出现，请运行 --write-baseline")
    if grew:
        print(f"check_component_spec: {len(grew)} 项新增/上升（存量 {sum(current.values())} 处）")
        return 1
    print(f"check_component_spec: 0 新增（存量 {sum(current.values())} 处，已在基线）")
    return 0


def self_test() -> int:
    """C1/C2/C3 各造 1 条违例，并验证豁免与棘轮；任何一项没咬住即失败。"""
    def fail(message: str) -> int:
        print(f"自检失败：{message}")
        return 1

    files = {
        "demo/Fake.cpp": (
            "layout->setContentsMargins(7,3,7,3);\nok->setContentsMargins(8,0,8,0);\n"
            "ok->setContentsMargins(1,0,0,0);\nok->setSpacing(12);\n"
            "label->setPointSizeF(12.5);\nwidget->setFixedSize(37,19);\nok->setFixedSize(22,22);\n"
        ),
        "demo/UiTheme.cpp": "theme->setPointSizeF(12.5);\ntheme->setFixedSize(37,19);\n",
    }
    spacing = spacing_violations(files)
    font = font_violations(files, DEFAULT_FONT_EXEMPT)
    fixed = fixed_violations(files, DEFAULT_FONT_EXEMPT)
    if len(spacing) != 1 or "|7,3,7,3" not in next(iter(spacing), ""):
        return fail(f"C1 应只捕获 7,3,7,3，实际 {dict(spacing)}")
    if len(font) != 1 or not next(iter(font), "").startswith("C2|demo/Fake.cpp|"):
        return fail(f"C2 应捕获 Fake.cpp 且豁免 UiTheme.cpp，实际 {dict(font)}")
    if len(fixed) != 1 or not next(iter(fixed), "").endswith("|37,19"):
        return fail(f"C3 应只捕获 37,19 且放过 22,22，实际 {dict(fixed)}")
    if not rising(Counter({"k|1": 2}), {"k|1": 1}) or not rising(Counter({"k|2": 1}), {}):
        return fail("棘轮未检测到计数上升或新增 key")
    if rising(Counter({"k|1": 1}), {"k|1": 1}):
        return fail("棘轮对等值误报")
    print("check_component_spec self-test: OK")
    return 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="可移植 UI 控件规范门禁（C1/C2/C3）")
    parser.add_argument("--root", default="src", help="扫描根目录（默认 src）")
    parser.add_argument("--baseline", default=DEFAULT_BASELINE,
                        help=f"基线（默认 {DEFAULT_BASELINE}）")
    parser.add_argument("--font-exempt", action="append", metavar="FILE",
                        help="允许直接设字体的文件名，可重复（默认 UiTheme.cpp）")
    parser.add_argument("--write-baseline", action="store_true", help="按当前结果重写基线")
    parser.add_argument("--json", action="store_true", help="输出 JSON 违例表，exit 0")
    parser.add_argument("--self-test", action="store_true", help="自检：违例必须被捕获")
    args = parser.parse_args(argv)
    if args.self_test:
        return self_test()
    root = Path(args.root)
    if not root.is_dir():
        print(f"扫描根目录不存在: {root}")
        return 2
    exempt = set(args.font_exempt or DEFAULT_FONT_EXEMPT)
    baseline_path = Path(args.baseline)
    if args.write_baseline:
        write_baseline(baseline_path, collect(root, exempt))
        print(f"baseline written: {baseline_path}")
        return 0
    if args.json:
        print(json.dumps(dict(collect(root, exempt)), ensure_ascii=False, indent=2))
        return 0
    return check(root, baseline_path, exempt)


if __name__ == "__main__":
    sys.exit(main())

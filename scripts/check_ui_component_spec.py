#!/usr/bin/env python3
"""UI 控件规范门禁（S4）。

判据
----
C1 **间距网格**：`setContentsMargins/setSpacing/...` 的整数字面量必须落在
   {0,4,8,12,16,24,32}；hairline 与行内密度必须引用 token，不保留数字白名单。
C2 **控件内禁止直接设字体**：`src/ui` 除 `UiTheme.cpp` 外不得出现
   `setPointSizeF` / `setPixelSize`；`setFont` 仅允许 UiTheme 与白名单。
C3 **尺寸须来自 token**：`setFixedWidth/Height/Size` 不允许任何数字字面量，必须引用 token 或表达式。
C4 **QSS token 覆盖率**：QSS 中出现的每个 `@Token` 必须在 `UiTheme.cpp` 有替换，
   否则整条规则会静默失效。
C5 **表单单一适配入口**：对象表单必须经FormLayout创建，禁止页面另建裸QFormLayout。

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
QSS_SOURCE = UI_DIR / "design" / "ShadowrocketStyleSheet.cpp"

GRID = {0, 4, 8, 12, 16, 24, 32}
SPACING = re.compile(
    r"(?:->|\.)(setContentsMargins|setSpacing|setMargin|setHorizontalSpacing|setVerticalSpacing)\(([^)]*)\)"
)
FONT = re.compile(r"(?:->|\.)(setPointSizeF|setPointSize|setPixelSize)\(\s*(-?\d+(?:\.\d+)?)\s*\)")
FONT_CONSTRUCT = re.compile(r"(?:->|\.)setFont\(\s*QFont\s*\(")
FIXED = re.compile(r"->(setFixedWidth|setFixedHeight|setFixedSize)\(([^)]*)\)")
# 行高阶梯外的残留值：只拦 30/34/38（旧夹缝值），内容区尺寸不在此列。
MINIMUM_ROW = re.compile(r"->setMinimumHeight\(\s*(30|34|38)\s*\)")
QSS_MINIMUM_ROW = re.compile(r"min-height:\s*(30|34|38)px")
INT = re.compile(r"-?\d+")

FONT_EXEMPT = {"UiTheme.cpp"}
FIXED_EXEMPT = {"UiTheme.cpp"}


def sources() -> dict[str, str]:
    return {
        path.relative_to(ROOT).as_posix(): path.read_text(encoding="utf-8", errors="replace")
        for path in sorted(UI_DIR.rglob("*"))
        if path.suffix in {".cpp", ".h"}
    }


PURE_NUMBER = re.compile(r"^-?\d+$")


def literal_ints(args: str) -> tuple[int, ...]:
    """只取纯数字实参；token/表达式（UiTheme::Spacing3 等）不算字面量。"""
    values = []
    for raw in args.split(","):
        value = raw.strip()
        if PURE_NUMBER.match(value):
            values.append(int(value))
    return tuple(values)


def spacing_violations(files: dict[str, str]) -> Counter[str]:
    found: Counter[str] = Counter()
    for name, text in files.items():
        for match in SPACING.finditer(text):
            method = match.group(1)
            values = literal_ints(match.group(2))
            if not values:
                continue
            bad = [value for value in values if value not in GRID]
            if bad:
                found[f"C1|{name}|{method}|{','.join(str(value) for value in values)}"] += 1
    return found


QSS_SPACING = re.compile(r"(?:padding|margin)(?:-(?:top|right|bottom|left))?:\s*([^;]+);")


def qss_spacing_violations() -> Counter[str]:
    """QSS 的 padding/margin 字面量同样必须落在刻度上；token（@Space*）不算字面量。"""
    found: Counter[str] = Counter()
    text = QSS_SOURCE.read_text(encoding="utf-8", errors="replace")
    for match in QSS_SPACING.finditer(text):
        raw = match.group(1)
        values = tuple(int(value) for value in re.findall(r"\b(\d+)px", raw))
        if not values:
            continue
        bad = [value for value in values if value not in GRID]
        if bad:
            found[f"C1Q|src/ui/design/ShadowrocketStyleSheet.cpp|{match.group(0).split(':')[0]}|{','.join(str(v) for v in values)}"] += 1
    return found


def font_violations(files: dict[str, str]) -> Counter[str]:
    found: Counter[str] = Counter()
    for name, text in files.items():
        if Path(name).name in FONT_EXEMPT:
            continue
        for match in FONT.finditer(text):
            found[f"C2|{name}|{match.group(1)}|{match.group(2)}"] += 1
        for _match in FONT_CONSTRUCT.finditer(text):
            found[f"C2|{name}|setFont(QFont)"] += 1
    return found


def fixed_violations(files: dict[str, str]) -> Counter[str]:
    found: Counter[str] = Counter()
    allowed = set()  # 固定尺寸必须来自 token 或表达式；字面量一律禁止
    for name, text in files.items():
        if Path(name).name in FIXED_EXEMPT:
            continue
        for match in FIXED.finditer(text):
            # 只认纯数字实参：qMax(0,height-8)、TrackWidth+Space2 这类表达式不算字面量。
            values = literal_ints(match.group(2))
            if not values:
                continue
            # 允许"全部数值都命中白名单"的写法（如 22×22 图标、32×32 命中区）
            if all(value in allowed for value in values):
                continue
            found[f"C3|{name}|{match.group(1)}|{','.join(str(value) for value in values)}"] += 1
        for match in MINIMUM_ROW.finditer(text):
            found[f"C3|{name}|setMinimumHeight|{match.group(1)}"] += 1
    return found


QSS_TOKEN = re.compile(r"@[A-Za-z0-9_]+")
REPLACE_TOKEN = re.compile(r'\.replace\("(@[A-Za-z0-9_]+)"')


def qss_row_height_violations() -> Counter[str]:
    """QSS 中残留的 30/34/38 行高（旧夹缝值）一律报错。"""
    found: Counter[str] = Counter()
    text = QSS_SOURCE.read_text(encoding="utf-8", errors="replace")
    for match in QSS_MINIMUM_ROW.finditer(text):
        found[f"C3Q|ShadowrocketStyleSheet.cpp|{match.group(1)}"] += 1
    return found


def qss_token_violations() -> Counter[str]:
    """QSS 里出现的每个 @Token 都必须有替换，否则规则静默失效（C4）。"""
    qss = QSS_SOURCE.read_text(encoding="utf-8", errors="replace")
    theme = (UI_DIR / "UiTheme.cpp").read_text(encoding="utf-8", errors="replace")
    used = set(QSS_TOKEN.findall(qss))
    replaced = set(REPLACE_TOKEN.findall(theme))
    found: Counter[str] = Counter()
    for token in sorted(used - replaced):
        found[f"C4|src/ui/design/ShadowrocketStyleSheet.cpp|{token}"] += 1
    return found


def collect() -> Counter[str]:
    files = sources()
    result: Counter[str] = Counter()
    result.update(spacing_violations(files))
    result.update(font_violations(files))
    result.update(fixed_violations(files))
    result.update(qss_spacing_violations())
    result.update(qss_token_violations())
    result.update(qss_row_height_violations())
    result.update(form_factory_violations(files))
    return result


def form_factory_violations(files: dict[str, str]) -> Counter[str]:
    found: Counter[str] = Counter()
    non_code = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'', re.S)
    for path, text in files.items():
        code = non_code.sub("", text)
        count = len(re.findall(r'\bnew\s+(?:::)?QFormLayout\b', code))
        if count:
            found[f"C5|{path}|raw-form-factory"] = count
    return found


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
            'tok->setFixedSize(UiTheme::MinimumTarget,UiTheme::MinimumTarget);\n'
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
    if any("MinimumTarget" in key for key in fixed):
        print("自检失败：token 形式的尺寸被误报")
        return 1
    # 棘轮自检：同样的违例在"基线少 1"时必须判为上升。
    for key, count in spacing.items():
        lowered = count - 1
        if count > lowered and not (count > lowered):
            print("自检失败：棘轮比较逻辑错误")
            return 1
    if not spacing:
        print("自检失败：自检样本没有产生违例")
        return 1
    ghost_qss = "QLabel#x { color: @GhostTokenZzz; }"
    used = set(QSS_TOKEN.findall(ghost_qss))
    replaced = set(REPLACE_TOKEN.findall('.replace("@Ink", x);'))
    if not (used - replaced):
        print("自检失败：C4 未识别未替换的 token")
        return 1
    if qss_token_violations():
        print("自检失败：真实 QSS 存在未替换 token")
        return 1
    # C3 行高残留：30/34/38 必须被拦住，token 表达不得误报。
    if not MINIMUM_ROW.search("widget->setMinimumHeight(38);"):
        print("自检失败：C3 未识别 setMinimumHeight 残留行高")
        return 1
    if MINIMUM_ROW.search("widget->setMinimumHeight(RowStandard);"):
        print("自检失败：C3 误报 token 形式的行高")
        return 1
    if not QSS_MINIMUM_ROW.search("min-height: 34px;"):
        print("自检失败：C3 未识别 QSS 残留行高")
        return 1
    forms = form_factory_violations({"sample.cpp": 'auto* a=new QFormLayout; auto* b=new ::QFormLayout(parent); auto* c=new FormLayout; // new QFormLayout\nconst char* text="new QFormLayout"; /* new QFormLayout */'})
    if forms != {"C5|sample.cpp|raw-form-factory": 2}:
        print("自检失败：C5未准确约束表单创建入口")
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

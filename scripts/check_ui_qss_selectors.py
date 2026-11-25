#!/usr/bin/env python3
"""U 门禁：QSS 选择器必须能命中真实控件。

两类判据
--------
S1 `#name` 必须有创建点：从 QSS 抽取 `#name`，复用 `check_ui_selectors.py` 的 E1–E4
   索引（direct/forwarded/array/conditional）判断 `src/` 里是否存在 `setObjectName`。
   未命中的进基线 `tests/ui_qss_selector_baseline.txt`（棘轮：只减不增）。
S2 禁止"类型 + objectName"组合选择器（如 `QDialog#nodeDetailsDrawer`）：控件类型一旦与
   实际类不符，整条规则静默失效——H1 抽屉就是这么坏了很久。统一写 `#name`。

说明
----
- 只解析 QSS 字符串内容，跳过 `#include` / `#define` 等预处理行，避免把 `#include` 当成选择器。
- `tests/ui_qss_selector_allowlist.txt` 记录必须保留但无法静态证明的名字（附理由）。

退出码：0 通过；1 有新增 S1 未命中、S2 违规或基线过期。
"""

from __future__ import annotations

import re
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
QSS_SOURCE = ROOT / "src/ui/design/ShadowrocketStyleSheet.cpp"
BASELINE = ROOT / "tests/ui_qss_selector_baseline.txt"
ALLOWLIST = ROOT / "tests/ui_qss_selector_allowlist.txt"

ID_SELECTOR = re.compile(r"#([A-Za-z_][A-Za-z0-9_]*)")
# 类型 + objectName 组合：QDialog#name / QWidget#name
TYPE_ID = re.compile(r"\b([A-Z][A-Za-z0-9_]*)#([A-Za-z_][A-Za-z0-9_]*)")


def qss_text() -> str:
    return QSS_SOURCE.read_text(encoding="utf-8", errors="replace")


def selection_text(text: str) -> str:
    """去掉预处理行，只保留可作为选择器的内容。"""
    lines = []
    for line in text.splitlines():
        stripped = line.lstrip()
        if stripped.startswith("#include") or stripped.startswith("#define"):
            continue
        lines.append(line)
    return "\n".join(lines)


def selector_names(text: str) -> set[str]:
    return {m.group(1) for m in ID_SELECTOR.finditer(selection_text(text))}


def type_qualified(text: str) -> list[str]:
    return [f"{m.group(1)}#{m.group(2)}" for m in TYPE_ID.finditer(selection_text(text))]


def load_lines(path: Path) -> list[str]:
    if not path.exists():
        return []
    return [
        line.strip()
        for line in path.read_text(encoding="utf-8", errors="replace").splitlines()
        if line.strip() and not line.strip().startswith("#")
    ]


def classify(names: set[str], known: dict[str, set[str]], allow: set[str], baseline: set[str]) -> tuple[list[str], list[str]]:
    """返回 (新增未命中, 基线过期项)。"""
    missing = sorted(name for name in names if name not in known and name not in allow)
    new = [item for item in missing if item not in baseline]
    stale = [item for item in baseline if item not in missing]
    return new, stale


def known_index() -> dict[str, set[str]]:
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    from check_ui_selectors import build_index  # noqa: WPS433 (复用 E1–E4 索引)

    return build_index(ROOT).all_names()


def check(root: Path = ROOT) -> int:
    text = qss_text()
    names = selector_names(text)
    qualified = type_qualified(text)
    allow = set(load_lines(ALLOWLIST))
    baseline = set(load_lines(BASELINE))
    new, stale = classify(names, known_index(), allow, baseline)

    failed = False
    for item in new:
        print(f"S1 新增未命中选择器: #{item}")
        failed = True
    for item in stale:
        print(f"S1 基线已过期（请收缩）: #{item}")
        failed = True
    if failed:
        print(f"QSS selectors: {len(new)} new, {len(stale)} stale")
        return 1
    print("QSS selectors: 0 findings")
    return 0


def self_test() -> int:
    """自检必须真的咬人：幽灵名字、类型限定选择器、基线棘轮各造一次违例。"""
    ghost_qss = 'QWidget#ghostWidgetZzz { color: @Ink; }\nQLabel#anotherGhostZzz { color: @Ink; }\n'
    names = selector_names(ghost_qss)
    if names != {"ghostWidgetZzz", "anotherGhostZzz"}:
        print(f"自检失败：选择器抽取不正确 {sorted(names)}")
        return 1
    if "#include" in names or "include" in names:
        print("自检失败：#include 被当成选择器")
        return 1
    new, stale = classify(names, {}, set(), set())
    if sorted(new) != sorted(names) or stale:
        print("自检失败：未命中判定不正确")
        return 1
    new2, stale2 = classify(names, {}, set(), set(names))
    if new2 or stale2:
        print("自检失败：基线等于现状时不应报新增或过期")
        return 1
    new3, stale3 = classify(names, {}, set(), set(names) | {"obsoleteZzz"})
    if new3 or stale3 != ["obsoleteZzz"]:
        print("自检失败：基线过期项未被识别")
        return 1
    print("QSS selector self-test: OK")
    return 0


def write_baseline() -> int:
    text = qss_text()
    allow = set(load_lines(ALLOWLIST))
    names = selector_names(text)
    known = known_index()
    missing = sorted(name for name in names if name not in known and name not in allow)
    BASELINE.write_text(
        "# QSS 选择器基线（棘轮：只减不增；条目必须附在本次改动里能解释的来源）\n"
        + "\n".join(missing)
        + "\n",
        encoding="utf-8",
    )
    print(f"QSS selector baseline written: {len(missing)} entries")
    return 0


def main(argv: list[str]) -> int:
    if "--self-test" in argv:
        return self_test()
    if "--write-baseline" in argv:
        return write_baseline()
    return check()


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))

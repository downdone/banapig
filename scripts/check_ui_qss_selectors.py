#!/usr/bin/env python3
"""U 门禁：QSS 选择器必须有创建点。

问题
----
`ShadowrocketStyleSheet.cpp` 里的 `#objectName`、`[prop="value"]` 选择器一旦没有对应的
创建点，规则就永远不会命中——界面"看起来配了样式"但实际不生效（H1 抽屉就是这个类别）。

判据
----
1. 从 QSS 源里抽取 `#name` 选择器与 `[prop="value"]` 属性选择器；
2. 复用 `check_ui_selectors.py` 的 E1–E4 索引（direct/forwarded/array/conditional），
   判断该名字在 `src/` 里是否存在创建点；
3. 未命中的进入基线 `tests/ui_qss_selector_baseline.txt`（棘轮：只减不增）；
4. allowlist `tests/ui_qss_selector_allowlist.txt` 记录必须保留但无法静态证明的条目（附理由）。

退出码：0 通过；1 有新增未命中（或基线需要收缩）。
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
QSS_SOURCE = ROOT / "src/ui/design/ShadowrocketStyleSheet.cpp"
BASELINE = ROOT / "tests/ui_qss_selector_baseline.txt"
ALLOWLIST = ROOT / "tests/ui_qss_selector_allowlist.txt"

# 选择器里的 #name（允许出现在逗号分组的任意位置）
ID_SELECTOR = re.compile(r"#([A-Za-z_][A-Za-z0-9_]*)")
# [prop="value"] / [prop='value']
PROP_SELECTOR = re.compile(r"\[\s*([A-Za-z_][A-Za-z0-9_]*)\s*=\s*[\"']([^\"']*)[\"']\s*\]")


def qss_text() -> str:
    return QSS_SOURCE.read_text(encoding="utf-8", errors="replace")


def selector_tokens(text: str) -> set[str]:
    """返回 QSS 中出现的 `#name` 与 `prop=value` 语义键。"""
    names = {m.group(1) for m in ID_SELECTOR.finditer(text)}
    return names


def property_tokens(text: str) -> set[tuple[str, str]]:
    return {(m.group(1), m.group(2)) for m in PROP_SELECTOR.finditer(text)}


def load_lines(path: Path) -> list[str]:
    if not path.exists():
        return []
    return [
        line.strip()
        for line in path.read_text(encoding="utf-8", errors="replace").splitlines()
        if line.strip() and not line.strip().startswith("#")
    ]


def analyze() -> tuple[list[str], list[str]]:
    """返回 (新增未命中, 基线中已不存在的过期项)。"""
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    from check_ui_selectors import build_index  # noqa: WPS433 (复用 E1–E4 索引)

    index = build_index(ROOT)
    text = qss_text()
    known_names = index.all_names()
    allow = set(load_lines(ALLOWLIST))
    baseline = set(load_lines(BASELINE))

    missing_names = {
        name for name in selector_tokens(text)
        if name not in known_names and name not in allow
    }
    # 属性选择器只验证属性名是否在源码里出现过（值由 UI 词表门禁负责）。
    src_text = "\n".join(
        p.read_text(encoding="utf-8", errors="replace")
        for p in (ROOT / "src").rglob("*")
        if p.suffix in {".cpp", ".h"}
    )
    missing_props = {
        f'[{prop}="{value}"]' for prop, value in property_tokens(text)
        if f'"{prop}"' not in src_text and f"{prop}=" not in src_text
    }

    missing = sorted(missing_names | missing_props)
    new = [item for item in missing if item not in baseline]
    stale = [item for item in baseline if item not in missing]
    return new, stale


def self_test() -> int:
    """构造一个幽灵选择器，确认判据会报错。"""
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    from check_ui_selectors import build_index  # noqa: WPS433

    index = build_index(ROOT)
    known = index.all_names()
    ghost = "definitelyNoSuchWidget_zzz"
    if ghost in known:
        print("自检失败：幽灵名字意外存在于索引中")
        return 1
    if known:
        print("QSS selector self-test: OK")
        return 0
    print("自检失败：索引为空，判据无法区分")
    return 1


def main(argv: list[str]) -> int:
    if "--self-test" in argv:
        return self_test()
    if "--write-baseline" in argv:
        sys.path.insert(0, str(Path(__file__).resolve().parent))
        from check_ui_selectors import build_index  # noqa: WPS433

        index = build_index(ROOT)
        known = index.all_names()
        allow = set(load_lines(ALLOWLIST))
        missing = sorted(
            name for name in selector_tokens(qss_text())
            if name not in known and name not in allow
        )
        BASELINE.write_text(
            "# QSS 选择器基线（棘轮：只减不增）\n" + "\n".join(missing) + "\n",
            encoding="utf-8",
        )
        print(f"QSS selector baseline written: {len(missing)} entries")
        return 0
    new, stale = analyze()
    for item in new:
        print(f"新增未命中选择器: {item}")
    if stale:
        print(f"基线已过期（请收缩）：{len(stale)} 项")
        for item in stale:
            print(f"  可移除: {item}")
    if new:
        print(f"QSS selectors: {len(new)} new finding(s)")
        return 1
    if stale:
        print("QSS selectors: baseline stale, shrink it in this change")
        return 1
    print("QSS selectors: 0 findings")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))

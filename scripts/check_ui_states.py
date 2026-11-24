#!/usr/bin/env python3
"""校验界面状态矩阵的完整性。

判据：
1. 每个可绑定容器在矩阵里恰有一行（容器清单来自 ContainerIds.h 与绑定门禁）。
2. 每行十格齐全，取值只能是 `impl:<选择器>` 或 `N/A:<理由>`。
3. `impl:` 的选择器必须在 `src/ui` 里真实存在（`setObjectName("...")`）。
4. `N/A:待评审` 计入待办并输出计数；待办数只许下降（棘轮）。
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MATRIX = ROOT / "docs" / "design" / "ui-state-matrix.md"
PENDING_BASELINE = ROOT / "tests" / "ui_state_pending.txt"

STATES = [
    "empty-none", "empty-filter", "loading", "content", "failed",
    "cancelled", "unavailable", "stale", "dirty", "disabled",
]
# 只校验可绑定容器；路由状态（工作区 run/members）不在此列。
CONTAINERS = [
    "view:home", "view:overview", "view:profiles", "view:rules", "view:data",
    "view:settings", "view:tunnel",
    "data:traffic", "data:connections", "data:tests", "data:logs",
    "settings:startup", "settings:network", "settings:engine", "settings:tools",
    "settings:backup", "settings:tun", "settings:about", "settings:hotkeys",
    "profile:source", "profile:versions", "profile:nodes", "profile:rules",
    "profile:dns", "profile:chain", "profile:providers", "profile:compatibility",
    "tray:menu",
]
ROW = re.compile(r"^\|\s*`([^`]+)`\s*\|(.*)\|\s*$")
OBJECT_NAME = re.compile(r'setObjectName\(\s*"([^"]+)"')


def known_selectors(root: Path) -> set[str]:
    """收集界面里出现的标识字面量。

    既包括直接 `setObjectName("x")`，也包括经由辅助函数传入的名字
    （例如 `addSummary(..., "overviewProxyStatus")` 在内部 setObjectName），
    后者只按字面量存在性判定——这是有意的宽松，避免把辅助构造误判为不存在。
    """
    names: set[str] = set()
    literal = re.compile(r'"([A-Za-z][\w:-]*)"')
    for path in (root / "src" / "ui").rglob("*.cpp"):
        text = path.read_text(encoding="utf-8", errors="replace")
        names.update(OBJECT_NAME.findall(text))
        names.update(literal.findall(text))
    return names


def parse_matrix(root: Path) -> tuple[dict[str, list[str]], list[str]]:
    rows: dict[str, list[str]] = {}
    problems: list[str] = []
    for line in MATRIX.read_text(encoding="utf-8").splitlines():
        match = ROW.match(line.strip())
        if not match:
            continue
        container = match.group(1)
        if not container.startswith(("view:", "data:", "settings:", "profile:", "tray:")):
            continue
        cells = [cell.strip() for cell in match.group(2).split("|")]
        rows[container] = cells
    return rows, problems


def check(root: Path) -> tuple[list[str], int]:
    rows, problems = parse_matrix(root)
    selectors = known_selectors(root)
    pending = 0
    for container in CONTAINERS:
        if container not in rows:
            problems.append(f"矩阵缺少容器行：{container}")
            continue
        cells = rows[container]
        if len(cells) != len(STATES):
            problems.append(f"{container} 的格子数是 {len(cells)}，应为 {len(STATES)}")
            continue
        for state, cell in zip(STATES, cells):
            if cell.startswith("impl:"):
                selector = cell[len("impl:"):].strip()
                if not selector:
                    problems.append(f"{container}/{state}: impl 后没有选择器")
                elif selector not in selectors:
                    problems.append(f"{container}/{state}: 选择器不存在：{selector}")
            elif cell.startswith("N/A:"):
                reason = cell[len("N/A:"):].strip()
                if not reason:
                    problems.append(f"{container}/{state}: N/A 后没有理由")
                elif reason == "待评审":
                    pending += 1
            else:
                problems.append(f"{container}/{state}: 取值非法：{cell}")
    extra = set(rows) - set(CONTAINERS)
    for container in sorted(extra):
        problems.append(f"矩阵有未登记的容器行：{container}")
    return problems, pending


def run(root: Path) -> int:
    problems, pending = check(root)
    for line in problems:
        print(line, file=sys.stderr)
    baseline = 0
    if PENDING_BASELINE.is_file():
        text = PENDING_BASELINE.read_text(encoding="utf-8").strip()
        baseline = int(text) if text else 0
    if pending > baseline:
        problems.append(f"待评审格从 {baseline} 增到 {pending}，只能减少")
        print(problems[-1], file=sys.stderr)
    print(f"UI state matrix: {len(CONTAINERS)} 容器 × {len(STATES)} 态，"
          f"{pending} 格待评审（基线 {baseline}），{len(problems)} findings")
    return 1 if problems else 0


def write_baseline(root: Path) -> int:
    _, pending = check(root)
    PENDING_BASELINE.write_text(str(pending) + "\n", encoding="utf-8")
    print("pending baseline written:", pending)
    return 0


def self_test() -> int:
    import tempfile

    root = Path(tempfile.mkdtemp(prefix="mlash-states-"))
    (root / "src" / "ui").mkdir(parents=True)
    (root / "src" / "ui" / "Sample.cpp").write_text(
        'w->setObjectName("knownMarker");\n', encoding="utf-8"
    )
    problems = []
    cells = ["impl:knownMarker"] + ["N/A:自检"] * 9
    row = "| `view:home` | " + " | ".join(cells) + " |"
    global MATRIX, PENDING_BASELINE
    matrix = root / "matrix.md"
    matrix.write_text(row + "\n", encoding="utf-8")
    saved = (MATRIX, PENDING_BASELINE)
    MATRIX, PENDING_BASELINE = matrix, root / "pending.txt"
    try:
        problems, pending = check(root)
        if not any("缺少容器行" in p for p in problems):
            print("self-test: 未发现缺失容器", file=sys.stderr)
            return 1
        bad = row.replace("impl:knownMarker", "impl:ghostMarker")
        matrix.write_text(bad + "\n", encoding="utf-8")
        problems, _ = check(root)
        if not any("选择器不存在" in p for p in problems):
            print("self-test: 未发现不存在的选择器", file=sys.stderr)
            return 1
    finally:
        MATRIX, PENDING_BASELINE = saved
    print("UI state matrix self-test: OK")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--self-test", action="store_true")
    parser.add_argument("--write-baseline", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        return self_test()
    if args.write_baseline:
        return write_baseline(ROOT)
    return run(ROOT)


if __name__ == "__main__":
    raise SystemExit(main())
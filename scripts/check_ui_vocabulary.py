#!/usr/bin/env python3
"""界面状态词表的边界检查。

事实不同，词表可以不同；但**同一个事实只能有一个出处**。当前边界：

- 链路/运行状态：`StatusSentence` 的 accent / shortStatus / takeoverText（唯一出处）。
- 反馈提示：`MainWindowFeedback` 的 idle/error（描述"有没有错误"，不是链路状态）。
- 配置卡状态：`ProfileCardWidget::setState`（卡片自身的 success/warning/error/idle）。
- 托盘键：`TrayController::appearance`（键空间另由资源预算看守）。
- 渲染映射：`StatusShape`（把状态名映射成形状/颜色，属于消费侧）。

本检查只拦"新增一处自己拼状态字符串"的写法：`setProperty("state", "字面量")` 与
`StatusShape::pixmap("字面量"` 必须落在上述文件里，否则失败。
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

# 允许直接拼状态字面量的文件及理由。
ALLOWED = {
    "StatusSentence.cpp": "状态词的唯一出处",
    "MainWindowFeedback.cpp": "反馈提示词表（idle/error），与链路状态无关",
    "ProfileCardWidget.cpp": "配置卡自身状态",
    "TrayController.cpp": "托盘键空间",
    "StatusShape.cpp": "状态名到形状/颜色的映射",
    "MainWindowState.cpp": "告警标记沿用了 warning/error 两个名称",
}

PROPERTY = re.compile(r'setProperty\(\s*"state"\s*,\s*("[^"]+"|\?\s*"[^"]+"\s*:\s*"[^"]+")')
SHAPE = re.compile(r'StatusShape::pixmap\(\s*"([^"]+)"')


def scan(root: Path) -> list[tuple[str, int, str]]:
    findings: list[tuple[str, int, str]] = []
    for path in sorted((root / "src" / "ui").rglob("*.cpp")):
        if path.name in ALLOWED:
            continue
        for number, line in enumerate(path.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
            if PROPERTY.search(line) or SHAPE.search(line):
                findings.append((path.name, number, line.strip()))
    return findings


def run(root: Path) -> int:
    findings = scan(root)
    for name, number, line in findings:
        print(f"{name}:{number}: 状态词越界：{line[:90]}", file=sys.stderr)
    print(f"UI state vocabulary: {len(findings)} findings")
    return 1 if findings else 0


def self_test() -> int:
    import tempfile

    root = Path(tempfile.mkdtemp(prefix="banapig-vocab-"))
    (root / "src" / "ui").mkdir(parents=True)
    good = root / "src" / "ui" / "StatusSentence.cpp"
    good.write_text('void f(){ w->setProperty("state", "success"); }\n', encoding="utf-8")
    if scan(root):
        print("self-test: 白名单文件被误报", file=sys.stderr)
        return 1
    bad = root / "src" / "ui" / "Rogue.cpp"
    bad.write_text('void f(){ w->setProperty("state", "success"); }\n', encoding="utf-8")
    if not scan(root):
        print("self-test: 越界写法未被发现", file=sys.stderr)
        return 1
    bad.write_text('void f(){ StatusShape::pixmap("error", 1.0); }\n', encoding="utf-8")
    if not scan(root):
        print("self-test: 字面量传给 StatusShape 未被发现", file=sys.stderr)
        return 1
    print("UI state vocabulary self-test: OK")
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
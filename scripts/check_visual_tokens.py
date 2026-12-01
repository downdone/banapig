#!/usr/bin/env python3
"""校验视觉规范的取值索引与代码里的 token 一致。

`docs/design/u32-banapig-visual-identity.md` 的"取值索引"表把语义角色映射到 token 字段；
本脚本确认每个 `Struct.field` 都真实存在。改名或删除 token 而不同步文档，就会失败。

它只校验**引用完整性**，不判断"这个 token 是否用在该用地方"——那是评审的事。
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DOC = ROOT / "docs" / "design" / "u32-banapig-visual-identity.md"
TOKENS = ROOT / "src" / "ui" / "design" / "UiDesignTokens.h"

STRUCT = re.compile(r"struct (\w+) \{(.*?)\};", re.S)
FIELD = re.compile(r"\b(\w+)\s*[,;]")
TOKEN_REF = re.compile(r"`([A-Z]\w*)\.(\w+)`")


def declared(root: Path) -> dict[str, set[str]]:
    text = (root / "src/ui/design/UiDesignTokens.h").read_text(encoding="utf-8")
    return {name: set(FIELD.findall(body)) for name, body in STRUCT.findall(text)}


def referenced(root: Path) -> list[tuple[str, str]]:
    text = (root / "docs/design/u32-banapig-visual-identity.md").read_text(encoding="utf-8")
    start = text.find("## 取值索引")
    if start < 0:
        return []
    return TOKEN_REF.findall(text[start:])


def check(root: Path) -> list[str]:
    known = declared(root)
    problems: list[str] = []
    refs = referenced(root)
    if not refs:
        problems.append("取值索引表缺失或为空")
        return problems
    for struct, field in refs:
        if struct not in known:
            problems.append(f"取值索引引用了不存在的结构：{struct}.{field}")
        elif field not in known[struct]:
            problems.append(f"取值索引引用了不存在的字段：{struct}.{field}")
    return problems


def run(root: Path) -> int:
    problems = check(root)
    for line in problems:
        print(line, file=sys.stderr)
    print(f"Visual token index: {len(referenced(root))} 项引用，{len(problems)} findings")
    return 1 if problems else 0


def self_test() -> int:
    import tempfile

    root = Path(tempfile.mkdtemp(prefix="banapig-vistoken-"))
    (root / "src/ui/design").mkdir(parents=True)
    (root / "docs/design").mkdir(parents=True)
    (root / "src/ui/design/UiDesignTokens.h").write_text(
        "struct Colors { const char *ink, *surface; };\n"
        "struct Radius { int small, control; };\n",
        encoding="utf-8",
    )
    doc = root / "docs/design/u32-banapig-visual-identity.md"
    doc.write_text("## 取值索引\n\n| 角色 | token |\n|---|---|\n| 正文 | `Colors.ink` |\n"
                   "| 圆角 | `Radius.control` |\n", encoding="utf-8")
    if check(root):
        print("self-test: 合法引用被误报", file=sys.stderr)
        return 1
    doc.write_text(doc.read_text(encoding="utf-8") + "| 幽灵 | `Colors.ghost` |\n", encoding="utf-8")
    if not check(root):
        print("self-test: 不存在的字段未被发现", file=sys.stderr)
        return 1
    print("Visual token index self-test: OK")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        return self_test()
    return run(ROOT)


if __name__ == "__main__":
    raise SystemExit(main())
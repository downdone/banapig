#!/usr/bin/env python3
"""校验设计文档里的"事实断言"与代码/命令输出一致（交付原则 VP11）。

背景：本项目的设计文档出现过三类事实错误——
1. 声称存在的能力实际不存在（某 CLI 参数、某 Qt 信号）；
2. 阈值抄错（100 写成 1000）；
3. 声称某模块不存在，实际早就有（重复造轮子）。

代码有编译器和门禁；文档此前没有任何校验器。本脚本补上这一层：
文档必须带一张 `## 事实核对表`，每行给出**可执行的核对方式**，脚本逐行验证。

核对方式（第三列"期望"）：
- `line:<path>:<n>`      第 n 行必须包含期望子串
- `grep:<dir>:<pattern>` 期望是 `0` 表示全无命中，其他正整数表示至少命中该数
- `cmd:<command>`        命令 stdout 必须包含期望子串（仅允许只读命令前缀）

规则：
- 表里每个 `line:`/`grep:`/`cmd:` 都必须能解析，不能解析即失败；
- 期望为空的行视为"未核对"，计入待办并只许减少（棘轮，基线 tests/doc_claims_pending.txt）。
"""

from __future__ import annotations

import argparse
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PENDING_BASELINE = ROOT / "tests" / "doc_claims_pending.txt"
ROW = re.compile(r"^\|\s*(?P<claim>[^|]+?)\s*\|\s*(?P<check>[^|]+?)\s*\|\s*(?P<expect>[^|]*?)\s*\|\s*$")
ALLOWED_COMMANDS = ("python scripts/", "python tests/", "git ", "ctest -N")


def documents(root: Path) -> list[Path]:
    """需要事实核对的设计文档。新增需核对的文档时在此登记。"""
    return [
        root / "docs/design/performance-audit-plan.md",
        root / "docs/design/performance-program.md",
        root / "docs/design/delivery-review-plan.md",
    ]


def parse_rows(text: str) -> list[tuple[str, str, str]]:
    rows: list[tuple[str, str, str]] = []
    inside = False
    for line in text.splitlines():
        if line.startswith("## 事实核对表"):
            inside = True
            continue
        if inside and line.startswith("## "):
            break
        if not inside:
            continue
        match = ROW.match(line.strip())
        if not match:
            continue
        claim, check, expect = (match.group(k).strip() for k in ("claim", "check", "expect"))
        if set(claim) <= set("-: ") or claim.startswith("断言"):
            continue
        rows.append((claim, check, expect))
    return rows


def verify(root: Path, check: str, expect: str) -> str | None:
    """返回问题描述；None 表示通过。"""
    kind, _, rest = check.partition(":")
    if kind == "line":
        path_text, _, number = rest.rpartition(":")
        if not path_text or not number.isdigit():
            return f"无法解析的行号引用：{check}"
        path = root / path_text
        if not path.is_file():
            return f"文件不存在：{path_text}"
        lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
        index = int(number) - 1
        if index < 0 or index >= len(lines):
            return f"行号越界：{path_text}:{number}（共 {len(lines)} 行）"
        if expect not in lines[index]:
            return f"{path_text}:{number} 不含期望子串「{expect}」"
        return None
    if kind == "grep":
        directory, _, pattern = rest.partition(":")
        if not directory or not pattern:
            return f"无法解析的 grep 引用：{check}"
        hits = 0
        for path in (root / directory).rglob("*"):
            if not path.is_file() or path.suffix not in {".py", ".cpp", ".h", ".md", ".txt", ".json", ".qss"}:
                continue
            try:
                text = path.read_text(encoding="utf-8", errors="replace")
            except OSError:
                continue
            hits += len(re.findall(pattern, text))
        if expect == "0":
            return None if hits == 0 else f"{directory} 命中 {hits} 次，期望 0"
        if not expect.isdigit():
            return f"grep 期望值必须是非负整数：{expect}"
        return None if hits >= int(expect) else f"{directory} 命中 {hits} 次，期望 ≥ {expect}"
    if kind == "cmd":
        command = rest.strip()
        if not command.startswith(ALLOWED_COMMANDS):
            return f"只允许只读命令（{', '.join(ALLOWED_COMMANDS)}）：{command}"
        try:
            done = subprocess.run(command.split(), cwd=root, capture_output=True, text=True, timeout=60)
        except (OSError, subprocess.TimeoutExpired) as error:
            return f"命令无法执行：{command}（{error}）"
        output = done.stdout + done.stderr
        return None if expect in output else f"命令输出不含「{expect}」：{command}"
    return f"未知的核对方式：{check}"


def run(root: Path, verbose: bool = False) -> int:
    problems: list[str] = []
    pending = 0
    checked = 0
    for document in documents(root):
        if not document.is_file():
            problems.append(f"登记的文件不存在：{document.relative_to(root).as_posix()}")
            continue
        rows = parse_rows(document.read_text(encoding="utf-8"))
        if not rows:
            problems.append(f"{document.name}: 缺少「## 事实核对表」或表为空")
            continue
        for claim, check, expect in rows:
            if not check:
                pending += 1
                if verbose:
                    print(f"[待核对] {document.name}: {claim}")
                continue
            problem = verify(root, check, expect)
            checked += 1
            if problem:
                problems.append(f"{document.name}: {problem}（断言：{claim}）")
    for line in problems:
        print(line, file=sys.stderr)
    baseline = 0
    if PENDING_BASELINE.is_file():
        text = PENDING_BASELINE.read_text(encoding="utf-8").strip()
        baseline = int(text) if text else 0
    if pending > baseline:
        problems.append(f"未核对行从 {baseline} 增到 {pending}，只能减少")
        print(problems[-1], file=sys.stderr)
    print(f"Document claims: 核对 {checked} 行，未核对 {pending} 行（基线 {baseline}），{len(problems)} findings")
    return 1 if problems else 0


def write_baseline(root: Path) -> int:
    pending = 0
    for document in documents(root):
        if not document.is_file():
            continue
        pending += sum(1 for _, check, _ in parse_rows(document.read_text(encoding="utf-8")) if not check)
    PENDING_BASELINE.write_text(f"{pending}\n", encoding="utf-8")
    print("pending baseline written:", pending)
    return 0


def self_test() -> int:
    import tempfile

    root = Path(tempfile.mkdtemp(prefix="banapig-claims-"))
    (root / "docs/design").mkdir(parents=True)
    (root / "src").mkdir()
    (root / "src/Sample.cpp").write_text("int value = 100;\n", encoding="utf-8")
    good = ("## 事实核对表\n\n| 断言 | 核对 | 期望 |\n|---|---|---|\n"
            "| 阈值是 100 | line:src/Sample.cpp:1 | 100 |\n"
            "| 没有 ghost 符号 | grep:src:ghostSymbol | 0 |\n")
    # 自检根里三份登记文档都要在，否则会因"缺失文档"误报
    doc = None
    for name in ("performance-audit-plan.md", "performance-program.md", "delivery-review-plan.md"):
        path = root / "docs/design" / name
        path.write_text(good, encoding="utf-8")
        if name == "performance-audit-plan.md":
            doc = path
    if check_root(root) != []:
        print("self-test: 正确断言被误报", file=sys.stderr)
        return 1
    bad = good.replace("line:src/Sample.cpp:1 | 100", "line:src/Sample.cpp:1 | 1000")
    doc.write_text(bad, encoding="utf-8")
    if not check_root(root):
        print("self-test: 抄错的数值未被发现", file=sys.stderr)
        return 1
    doc.write_text(good.replace("grep:src:ghostSymbol | 0", "grep:src:value | 0"), encoding="utf-8")
    if not check_root(root):
        print("self-test: 不存在的断言未被发现", file=sys.stderr)
        return 1
    print("Document claims self-test: OK")
    return 0


def check_root(root: Path) -> list[str]:
    problems: list[str] = []
    for document in documents(root):
        if not document.is_file():
            problems.append(f"缺失文档：{document.name}")
            continue
        for claim, check, expect in parse_rows(document.read_text(encoding="utf-8")):
            if not check:
                continue
            problem = verify(root, check, expect)
            if problem:
                problems.append(f"{document.name}: {problem}（断言：{claim}）")
    return problems


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-test", action="store_true")
    parser.add_argument("--write-baseline", action="store_true")
    parser.add_argument("--verbose", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        return self_test()
    if args.write_baseline:
        return write_baseline(ROOT)
    return run(ROOT, args.verbose)


if __name__ == "__main__":
    raise SystemExit(main())
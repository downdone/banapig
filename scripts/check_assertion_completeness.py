#!/usr/bin/env python3
"""拦截"只比较子字段"的往返断言（交付原则 VP3）。

判据：同一文件里若出现 `QCOMPARE(a.field, b.field)` 形式的两行以上，说明在逐字段
比较一个结构体；此时必须改用整体比较，否则漏掉一个字段就永远发现不了
（本项目曾因此漏掉路由的 `area`）。

豁免：`tests/assertion_field_allowlist.txt` 里逐条写明理由的行。
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ALLOWLIST = ROOT / "tests" / "assertion_field_allowlist.txt"
# 只抓"同一对变量被逐字段比较 ≥2 次"：那是把一次整体比较拆成了字段比较。
# 两个不同来源的单个字段比较（如 restored 与 original）不属于此列。
FIELD_COMPARE = re.compile(
    r"QCOMPARE\(\s*([A-Za-z_]\w*)[\w.\->()]*\.(\w+)\s*,\s*([A-Za-z_]\w*)[\w.\->()]*\.(\w+)\s*\)")


def scan(root: Path) -> list[str]:
    findings: list[str] = []
    for path in sorted((root / "tests").glob("*.cpp")):
        text = path.read_text(encoding="utf-8", errors="replace")
        pairs: dict[tuple[str, str], list[tuple[int, str]]] = {}
        for n, line in enumerate(text.splitlines(), 1):
            # 同一行可能写了两处比较，必须 finditer 而不是 search。
            for match in FIELD_COMPARE.finditer(line):
                left, right = match.group(1), match.group(3)
                pairs.setdefault((left, right), []).append((n, match.group(2)))
        for (left, right), hits in pairs.items():
            # 同一字段比较两次不算"拆字段"；不同字段各一次（含同一行）才是。
            if len({field for _, field in hits}) >= 2:
                findings.append(
                    f"{path.name}: {left} 与 {right} 被逐字段比较 {len(hits)} 次"
                    f"（首见第 {hits[0][0]} 行），应比较整个结构体")
    return findings


def allowed(root: Path) -> set[str]:
    if not ALLOWLIST.is_file():
        return set()
    return {line.split("#", 1)[0].strip()
            for line in ALLOWLIST.read_text(encoding="utf-8").splitlines()
            if line.split("#", 1)[0].strip()}


def run(root: Path) -> int:
    findings = scan(root)
    keep = allowed(root)
    # 豁免按「文件:左变量/右变量」精确匹配，整文件豁免会让新增违例自动通过。
    kept = []
    for finding in findings:
        name = finding.split(":", 1)[0]
        pair = finding.split(": ", 1)[1].split(" 被逐字段比较")[0].replace(" 与 ", "/")
        if f"{name}:{pair}" in keep:
            continue
        kept.append(finding)
    findings = kept
    for line in findings:
        print(line, file=sys.stderr)
    print(f"Assertion completeness: {len(findings)} findings")
    return 1 if findings else 0


def self_test() -> int:
    import tempfile

    root = Path(tempfile.mkdtemp(prefix="banapig-assert-"))
    (root / "tests").mkdir()
    (root / "tests" / "Sample.cpp").write_text(
        "QCOMPARE(back.view, route.view);\nQCOMPARE(back.tab, route.tab);\n", encoding="utf-8")
    if run(root) != 1:
        print("self-test: 未发现逐字段比较", file=sys.stderr)
        return 1
    (root / "tests" / "Sample.cpp").write_text("QCOMPARE(back, route);\n", encoding="utf-8")
    if run(root) != 0:
        print("self-test: 整体比较被误报", file=sys.stderr)
        return 1
    print("Assertion completeness self-test: OK")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    return self_test() if args.self_test else run(ROOT)


if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
"""交互控件的可访问名覆盖检查。

判据：一个交互控件必须能从**可见文本**或 `setAccessibleName` 得到名字，
否则读屏软件只能报"按钮"。图标按钮是主要风险点。

- 构造函数带文本（`new QPushButton("保存")`）→ 视为有名字；
- 构造后 3 行内出现 `setText(<字面量>)`、`setText(translate(...))`、
  `setAccessibleName(...)` 或 `UiText::set(w,"text"/"accessibleName",...)` → 有名字；
- 例外登记在 `tests/a11y_exemptions.txt`（每条写理由）。

历史缺口用 `tests/a11y_baseline.txt` 作棘轮：只许减少。
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

INTERACTIVE = [
    "QPushButton", "QToolButton", "QCheckBox", "QRadioButton",
    "QComboBox", "QLineEdit", "QSpinBox", "QAbstractButton",
]
# 构造可以带参数也可以不带（`new QToolButton;`），因此不要求括号。
CONSTRUCT = re.compile(r"new (" + "|".join(INTERACTIVE) + r")\b")
NAME_WINDOW = 3
HAS_TEXT = re.compile(r'setText\(\s*(?:QStringLiteral\(\s*)?"[^"]+"')
HAS_ACCESSIBLE = re.compile(r"setAccessibleName\(\s*(?:QStringLiteral\(\s*)?(?:\"[^\"]+\"|[A-Za-z_]\w*)")
# UiText 绑定和目录源文本同样是应用层的名字来源；漏掉它们会把已命名控件误判为缺口。
UI_BINDING = re.compile(r'UiText::set\(\s*[^,]+,\s*"(?:text|accessibleName)"')
TRANSLATED_TEXT = re.compile(r'setText\(\s*(?:QCoreApplication::translate|localized)\(')


def load_lines(path: Path) -> list[str]:
    if not path.is_file():
        return []
    out = []
    for line in path.read_text(encoding="utf-8").splitlines():
        line = line.split("#", 1)[0].strip()
        if line:
            out.append(line)
    return out


def scan(root: Path) -> list[tuple[str, int, str]]:
    findings: list[tuple[str, int, str]] = []
    for path in sorted((root / "src" / "ui").rglob("*.cpp")):
        lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
        for index, line in enumerate(lines):
            match = CONSTRUCT.search(line)
            if not match:
                continue
            # 同一行的引号字面量视为构造文本（`new QPushButton("保存")`）。
            if re.search(r'"[^"]+"', line):
                continue
            window = "\n".join(lines[index : index + NAME_WINDOW + 1])
            if HAS_ACCESSIBLE.search(window) or HAS_TEXT.search(window) or UI_BINDING.search(window) or TRANSLATED_TEXT.search(window):
                continue
            findings.append((path.name, index + 1, line.strip()[:100]))
    return findings


def run(root: Path) -> int:
    findings = scan(root)
    exemptions = set(load_lines(root / "tests" / "a11y_exemptions.txt"))
    baseline_path = root / "tests" / "a11y_baseline.txt"
    baseline = set(load_lines(baseline_path))

    remaining = [(name, line, text) for name, line, text in findings
                 if name not in exemptions and f"{name}:{line}" not in exemptions]
    current = {f"{name}:{line}" for name, line, _ in remaining}
    added = sorted(current - baseline)
    fixed = sorted(baseline - current)

    for name, line, text in remaining:
        if f"{name}:{line}" in added:
            print(f"{name}:{line}: 交互控件缺少可访问名：{text}", file=sys.stderr)
    for item in fixed:
        print(f"{item}: 已修复，请从基线删除", file=sys.stderr)
    print(
        f"UI accessibility: {len(remaining)} 无名称控件，{len(added)} 新增，{len(fixed)} 可收紧"
        f"（豁免 {len(exemptions)} 个文件）"
    )
    return 1 if added else 0


def write_baseline(root: Path) -> int:
    findings = scan(root)
    exemptions = set(load_lines(root / "tests" / "a11y_exemptions.txt"))
    rows = sorted({f"{name}:{line}" for name, line, _ in findings
                   if name not in exemptions and f"{name}:{line}" not in exemptions})
    (root / "tests" / "a11y_baseline.txt").write_text("\n".join(rows) + "\n", encoding="utf-8")
    print("a11y baseline written:", len(rows))
    return 0


def self_test() -> int:
    import tempfile

    root = Path(tempfile.mkdtemp(prefix="banapig-a11y-"))
    (root / "src" / "ui").mkdir(parents=True)
    (root / "tests").mkdir()
    sample = root / "src" / "ui" / "Sample.cpp"
    sample.write_text(
        'auto* a=new QPushButton("保存");\n'
        "auto* b=new QToolButton; b->setAccessibleName(\"刷新\");\n"
        "auto* d=new QToolButton; UiText::set(d,\"accessibleName\",localized(\"X\",\"Name\"));\n"
        "auto* e=new QToolButton; e->setText(QCoreApplication::translate(\"X\",\"Name\"));\n"
        "auto* c=new QToolButton;\n",
        encoding="utf-8",
    )
    findings = scan(root)
    if len(findings) != 1 or "Sample.cpp" not in findings[0][0]:
        print("self-test: 未正确识别缺少名称的控件", file=sys.stderr)
        return 1
    (root / "tests" / "a11y_baseline.txt").write_text("Sample.cpp:5\n", encoding="utf-8")
    if run(root) != 0:
        print("self-test: 入基线后仍失败", file=sys.stderr)
        return 1
    (root / "tests" / "a11y_baseline.txt").write_text("", encoding="utf-8")
    if run(root) != 1:
        print("self-test: 空基线应失败", file=sys.stderr)
        return 1
    print("UI accessibility self-test: OK")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--self-test", action="store_true")
    parser.add_argument("--write-baseline", action="store_true")
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    if args.self_test:
        return self_test()
    if args.write_baseline:
        return write_baseline(args.root)
    return run(args.root)


if __name__ == "__main__":
    raise SystemExit(main())
#!/usr/bin/env python3
"""源码翻译键集合与已提交 Qt 目录的同步检查（纯 Python，不调用 lupdate）。

为什么不跑 lupdate：仓库内 Qt 的 ``lupdate.exe`` 依赖 ``Qt6Qml.dll``，本机 Qt 发行不带该
DLL，进程启动即 0xC0000135；``lupdate-pro.exe`` 只吃 ``.pro/.pri``。因此本检查用与
``scripts/check_translations.py`` 完全相同的分词口径（剔除 ``//``、``/* */``、原始字符串与
字符字面量）在源码里找真实调用，再与 ``resources/i18n/banapig_zh_CN.ts`` 比对。

判据：

- **context 感知的调用**（``QCoreApplication::translate``、``localized``、
  ``QT_TRANSLATE_NOOP``）产生键 ``(context, source)``：代码有而目录无 →
  ``SYNC missing from catalog: <ctx>|<src>``。
- **``tr("...")``** 只带源串，但 Qt 的 context 由它所在的类决定：用花括号跟踪命名空间与
  类/结构体，得到 ``namespace::Class``（例如 ``banapig::RuleBuilderPanel``），与目录的
  ``<name>`` 比对；类内方法、类外 ``Class::method`` 定义、嵌套命名空间都支持。静态解析不出
  context 时（匿名命名空间、自由函数、文件级）退回“源串存在”判定，单独计数并逐条打印
  ``SYNC unresolved tr context: <file>:<line>|<src>``，不静默放过；源串本身缺失仍按
  missing 失败。
- **``QT_TR_NOOP``** 仍只记源串引用，不制造 context 键。
- 目录条目的 source 在代码侧完全没有引用 → ``SYNC orphan catalog entry: <ctx>|<src>``。
  目录是用 ``-no-obsolete`` 生成的，因此孤儿只可能来自已提交目录侧的残留。
- 只解析 ``banapig_zh_CN.ts``（不含 ``qt6/`` 与 ``banapig_en.ts``）。

输出：原有 ``SYNC missing from catalog:`` / ``SYNC orphan catalog entry:`` 与
``SYNC N missing, N orphan`` 汇总行格式保持不变；有无法解析的 tr context 时额外打印明细与
``SYNC N unresolved tr context (source-only fallback)``。

只读：不写仓库、不起子进程。退出码 0/1。
"""

from __future__ import annotations

import argparse
import json
import re
import sys
import tempfile
import xml.etree.ElementTree as ET
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CATALOG = Path("resources/i18n/banapig_zh_CN.ts")

# 分词口径与 scripts/check_translations.py 保持一致：注释、原始字符串、字符字面量整体让位，
# 普通字符串保留（取值时再解码）。
RAW_STRING = r'(?:u8|u|U|L)?R"(?P<delimiter>[^\s()\\]{0,16})\([\s\S]*?\)(?P=delimiter)"'
TOKENS = re.compile(
    r'//[^\n]*|/\*.*?\*/|' + RAW_STRING + r'|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\\r\n])+\'', re.S)
CPP_STRING = r'"(?:\\.|[^"\\])*"'
CONTEXT_KEY = re.compile(
    r'\b(?:localized|QCoreApplication::translate|QT_TRANSLATE_NOOP)\s*\(\s*('
    + CPP_STRING + r')\s*,\s*(' + CPP_STRING + r')')
# tr(...) 只有源串；要求 '(' 紧邻，因此不会误吃 translate(；``(?<!::)`` 排除 QObject::tr(。
TR_ONLY = re.compile(r'(?<!::)\btr\s*\(\s*(' + CPP_STRING + r')')
NOOP_ONLY = re.compile(r'\bQT_TR_NOOP\s*\(\s*(' + CPP_STRING + r')')

CONTROL = re.compile(r'^(?:if|for|while|switch|catch|else|do|try|return)\b')
NAMESPACE = re.compile(r'\bnamespace\b\s*([A-Za-z_]\w*(?:::[A-Za-z_]\w*)*)?\s*$')
TYPE_KEYWORD = re.compile(r'\b(class|struct|union)\s+([A-Za-z_]\w*)')
QUALIFIER = re.compile(r'([A-Za-z_]\w*)\s*::\s*(?:~\s*)?([A-Za-z_]\w*)\s*(?:<[^<>]*>)?\s*\(')


def blank(match: re.Match[str]) -> str:
    """等长空格替换（保留换行），使下标与原文一致。"""
    return "".join("\n" if char == "\n" else " " for char in match.group())


def mask_source(source: str) -> str:
    """与 ``code`` 同口径、但长度与原文一致：注释/原始字符串/字符字面量整段让位，
    普通字符串只留引号、内容置空，这样仍能用正则定位 ``tr("...")`` 的实参位置。"""
    def replace(match: re.Match[str]) -> str:
        token = match.group()
        if token.startswith('"'):
            return '"' + " " * (len(token) - 2) + '"' if len(token) >= 2 else " " * len(token)
        return blank(match)

    return TOKENS.sub(replace, source)



def decode_literal(literal: str) -> str:
    """把 C++ 字符串字面量还原成文本；非法转义退回字面内容，绝不因一条坏串中断检查。"""
    try:
        return json.loads(literal)
    except ValueError:
        return literal[1:-1]


class Frame:
    """一个花括号作用域：namespace / class / function / other。"""

    __slots__ = ("kind", "name")

    def __init__(self, kind: str, name: str | None) -> None:
        self.kind = kind
        self.name = name


def classify_header(header: str) -> Frame:
    """由 ``{`` 之前的头部文本判断作用域种类；判断不出时返回 other。"""
    stripped = header.strip()
    if not stripped:
        return Frame("other", None)
    match = NAMESPACE.search(stripped)
    if match:
        return Frame("namespace", match.group(1))
    if "(" not in stripped:
        if not re.search(r'\benum\b', stripped):
            names = TYPE_KEYWORD.findall(stripped)
            if names:
                # template <class T> class Foo 取最后一个类型关键字。
                return Frame("class", names[-1][1])
        return Frame("other", None)
    if CONTROL.match(stripped) or "[" in stripped:
        return Frame("other", None)
    qualifiers = QUALIFIER.findall(stripped)
    return Frame("function", qualifiers[-1][0] if qualifiers else None)


def resolve_context(stack: list[Frame]) -> str | None:
    """由作用域栈得到 Qt context ``namespace::Class``；解析不出时返回 None。"""
    class_name = None
    for frame in reversed(stack):
        if frame.kind == "class":
            class_name = frame.name
            break
    if not class_name:
        for frame in reversed(stack):
            if frame.kind == "function" and frame.name:
                class_name = frame.name
                break
    if not class_name:
        return None
    parts: list[str] = []
    for frame in stack:
        if frame.kind == "namespace":
            if not frame.name:
                return None
            parts.extend(frame.name.split("::"))
    return "::".join(parts + [class_name])


def scope_contexts(masked: str, positions: list[int]) -> dict[int, str | None]:
    """扫描一遍花括号，返回每个待查位置上 tr() 所属的 context（或 None）。"""
    wanted = sorted(positions)
    contexts: dict[int, str | None] = {}
    stack: list[Frame] = []
    boundary = 0
    pointer = 0
    for index, char in enumerate(masked):
        while pointer < len(wanted) and wanted[pointer] == index:
            contexts[wanted[pointer]] = resolve_context(stack)
            pointer += 1
        if char == "{":
            stack.append(classify_header(masked[boundary:index]))
            boundary = index + 1
        elif char == "}":
            if stack:
                stack.pop()
            boundary = index + 1
        elif char == ";":
            boundary = index + 1
    while pointer < len(wanted):
        contexts[wanted[pointer]] = resolve_context(stack)
        pointer += 1
    return contexts


def source_keys(root: Path) -> tuple[set[tuple[str, str]], set[str], list[tuple[str, int, str]]]:
    """返回 (context 感知键集合, 被引用过的源串集合, 无法解析 context 的 tr 列表)。"""
    contextual: set[tuple[str, str]] = set()
    referenced: set[str] = set()
    unresolved: list[tuple[str, int, str]] = []
    for path in sorted((root / "src").rglob("*")):
        if path.suffix not in {".cpp", ".h"}:
            continue
        relative = path.relative_to(root).as_posix()
        source = path.read_text(encoding="utf-8-sig", errors="replace")
        # 注释/原始字符串/字符字面量让位；保留普通字符串供取值。
        code = TOKENS.sub(lambda match: match.group() if match.group().startswith('"') else ' ', source)
        for match in CONTEXT_KEY.finditer(code):
            contextual.add((decode_literal(match.group(1)), decode_literal(match.group(2))))
        # 花括号跟踪要连字符串一起让位，否则字符串里的 { } 会打乱作用域；保留引号以定位 tr 实参。
        masked = mask_source(source)
        tr_matches = list(TR_ONLY.finditer(masked))
        contexts = scope_contexts(masked, [match.start() for match in tr_matches])
        for match in tr_matches:
            literal = source[match.start(1):match.end(1)]
            value = decode_literal(literal)
            referenced.add(value)
            context = contexts.get(match.start())
            if context:
                contextual.add((context, value))
            else:
                unresolved.append((relative, masked.count("\n", 0, match.start()) + 1, value))
        for match in NOOP_ONLY.finditer(masked):
            referenced.add(decode_literal(source[match.start(1):match.end(1)]))
    return contextual, referenced, unresolved


def catalog_keys(root: Path) -> set[tuple[str, str]]:
    path = root / CATALOG
    entries: set[tuple[str, str]] = set()
    for context in ET.parse(path).getroot().findall("context"):
        name = context.findtext("name") or ""
        for message in context.findall("message"):
            entries.add((name, message.findtext("source") or ""))
    return entries


def analyse(root: Path) -> tuple[list[tuple[str, str]], list[tuple[str, str]],
                                 list[tuple[str, int, str]], list[tuple[str, int, str]]]:
    """返回 (missing, orphan, unresolved, missing-unresolved-tr)。

    ``unresolved`` 是解析不出 context、但源串在目录其他 context 里存在的 tr；
    ``missing-unresolved-tr`` 是连源串都缺失的 tr——同样算失败。
    """
    contextual, referenced, unresolved = source_keys(root)
    entries = catalog_keys(root)
    catalog_sources = {source for _, source in entries}
    missing = sorted(contextual - entries)
    # 任意上下文引用过该 source 就不再是孤儿；context 感知调用本身也是引用。
    referenced |= {source for _, source in contextual}
    orphan = sorted((ctx, src) for ctx, src in entries if src not in referenced)
    unresolved = sorted(set(unresolved))
    unresolved_missing = sorted((path, line, src) for path, line, src in unresolved
                                if src not in catalog_sources)
    return missing, orphan, unresolved, unresolved_missing


def report(missing: list[tuple[str, str]], orphan: list[tuple[str, str]],
           unresolved: list[tuple[str, int, str]],
           unresolved_missing: list[tuple[str, int, str]]) -> int:
    for context, source in missing:
        print(f"SYNC missing from catalog: {context}|{source}", file=sys.stderr)
    for context, source in orphan:
        print(f"SYNC orphan catalog entry: {context}|{source}", file=sys.stderr)
    for path, line, source in unresolved:
        print(f"SYNC unresolved tr context: {path}:{line}|{source}", file=sys.stderr)
    for path, line, source in unresolved_missing:
        print(f"SYNC missing from catalog (unresolved tr context): {path}:{line}|{source}",
              file=sys.stderr)
    print(f"SYNC {len(missing)} missing, {len(orphan)} orphan")
    if unresolved:
        print(f"SYNC {len(unresolved)} unresolved tr context (source-only fallback)")
    return 1 if missing or orphan or unresolved_missing else 0


def run(root: Path) -> int:
    if not (root / CATALOG).is_file():
        print(f"SYNC catalog not found: {(root / CATALOG).as_posix()}", file=sys.stderr)
        return 1
    missing, orphan, unresolved, unresolved_missing = analyse(root)
    return report(missing, orphan, unresolved, unresolved_missing)


def self_test() -> int:
    """反例：缺 context、只缺 source、孤儿、注释/原始字符串、tr 正确/错误/无法解析。"""
    with tempfile.TemporaryDirectory(prefix="banapig-sync-") as temporary:
        root = Path(temporary)
        (root / "src").mkdir()
        (root / "resources/i18n").mkdir(parents=True)
        catalog = root / CATALOG
        unit = root / "src/Unit.cpp"
        catalog.write_text(
            '<?xml version="1.0" encoding="utf-8"?>\n<TS version="2.1" language="zh_CN">\n'
            '  <context><name>Ctx</name>\n'
            '    <message><source>Orphan source</source><translation>孤儿</translation></message>\n'
            '  </context>\n'
            '  <context><name>Other</name>\n'
            '    <message><source>Shared source</source><translation>共享源</translation></message>\n'
            '  </context>\n'
            '</TS>\n', encoding="utf-8")

        # ① 代码有 (Ctx, Shared source)，目录只有 (Other, Shared source) → 缺 context。
        unit.write_text('void f(){ localized("Ctx","Shared source"); }\n', encoding="utf-8")
        if analyse(root) != ([("Ctx", "Shared source")], [("Ctx", "Orphan source")], [], []):
            print("self-test: 未识别缺失的 context", file=sys.stderr)
            return 1

        # ② 同一 context 只有别的 source → 只缺 source；此时两条目录条目都无人引用。
        unit.write_text('void f(){ localized("Ctx","Fresh source"); }\n', encoding="utf-8")
        missing, orphan, _, _ = analyse(root)
        if missing != [("Ctx", "Fresh source")] or orphan != sorted(
                [("Ctx", "Orphan source"), ("Other", "Shared source")]):
            print("self-test: 未识别缺失的 source，或孤儿判定错误", file=sys.stderr)
            return 1
        # 退出码与 stderr 前缀同样是契约的一部分。
        captured = StringIO()
        with redirect_stderr(captured), redirect_stdout(StringIO()):
            code = run(root)
        lines = captured.getvalue().splitlines()
        if code != 1 or len(lines) != 3 or not all(line.startswith("SYNC ") for line in lines):
            print("self-test: 差异存在时未按 SYNC 前缀失败", file=sys.stderr)
            return 1

        # ③ 孤儿：目录里 "Orphan source" 没有任何代码引用；"Shared source" 被引用则不算孤儿。
        unit.write_text('void f(){ localized("Other","Shared source"); }\n', encoding="utf-8")
        if analyse(root) != ([], [("Ctx", "Orphan source")], [], []):
            print("self-test: 孤儿条目判定错误", file=sys.stderr)
            return 1

        # ④ 注释与原始字符串里的调用不算真实键；自由函数里的 tr() 解析不出 context，
        #    但源串仍算被引用，故只出现在 unresolved 计数里（不静默放过）。
        unit.write_text(
            '// localized("Ghost","Ghost one");\n'
            '/* localized("Ghost","Ghost two"); */\n'
            'const char* raw=R"x(localized("Ghost","Ghost three"))x";\n'
            'void f(){ tr("Shared source"); }\n', encoding="utf-8")
        if analyse(root) != ([], [("Ctx", "Orphan source")],
                             [("src/Unit.cpp", 4, "Shared source")], []):
            print("self-test: 注释/原始字符串中的调用被误算，或 tr() 的退化判定错误",
                  file=sys.stderr)
            return 1

        # ⑤ 真实调用与 tr() 引用共存时，missing 为空且孤儿消失。
        unit.write_text(
            'void f(){ localized("Other","Shared source"); localized("Ctx","Orphan source");'
            ' tr("Shared source"); }\n', encoding="utf-8")
        with redirect_stderr(StringIO()), redirect_stdout(StringIO()):
            if run(root) != 0:
                print("self-test: false negative——完整覆盖时仍失败", file=sys.stderr)
                return 1

        # ⑥ tr 的 context 校验：目录只有 banapig::Panel，三种写法必须解析到同一 context。
        catalog.write_text(
            '<?xml version="1.0" encoding="utf-8"?>\n<TS version="2.1" language="zh_CN">\n'
            '  <context><name>banapig::Panel</name>\n'
            '    <message><source>Add rule</source><translation>添加规则</translation></message>\n'
            '  </context>\n'
            '</TS>\n', encoding="utf-8")
        unit.write_text(
            'namespace banapig {\n'
            'class Panel : public QWidget {\n'
            '    Q_OBJECT\n'
            'public:\n'
            '    void f(){ tr("Add rule"); }\n'
            '    void g(){ auto action=[this](){ tr("Add rule"); }; (void)action; }\n'
            '};\n'
            'void Panel::h(){ tr("Add rule"); }\n'
            '}\n', encoding="utf-8")
        if analyse(root) != ([], [], [], []):
            print(f"self-test: 正确 context 未通过 {analyse(root)}", file=sys.stderr)
            return 1
        with redirect_stderr(StringIO()), redirect_stdout(StringIO()):
            if run(root) != 0:
                print("self-test: 正确 context 仍失败", file=sys.stderr)
                return 1

        # ⑦ 错误 context：类名不同 → missing 带 namespace::Class；源串被引用，不产生孤儿。
        unit.write_text(
            'namespace banapig { class Other : public QWidget { void f(){ tr("Add rule"); } }; }\n',
            encoding="utf-8")
        if analyse(root) != ([("banapig::Other", "Add rule")], [], [], []):
            print(f"self-test: 错误 context 未识别 {analyse(root)}", file=sys.stderr)
            return 1
        captured = StringIO()
        with redirect_stderr(captured), redirect_stdout(StringIO()):
            if run(root) != 1 or "banapig::Other|Add rule" not in captured.getvalue():
                print("self-test: 错误 context 未按 missing 报出", file=sys.stderr)
                return 1

        # ⑧ 匿名命名空间 / 自由函数：无法解析 context，退回源串存在，单独计数并打印；
        #    源串存在时退出码仍为 0，但绝不能静默。
        unit.write_text(
            'namespace { void f(){ tr("Add rule"); } }\n'
            'void g(){ tr("Add rule"); }\n', encoding="utf-8")
        missing, orphan, unresolved, unresolved_missing = analyse(root)
        if missing or orphan or len(unresolved) != 2 or unresolved_missing:
            print(f"self-test: 匿名/无法解析 context 退化错误 {analyse(root)}", file=sys.stderr)
            return 1
        captured = StringIO()
        with redirect_stderr(captured), redirect_stdout(captured):
            code = run(root)
        text = captured.getvalue()
        if code != 0 or "SYNC unresolved tr context:" not in text \
                or "source-only fallback" not in text:
            print("self-test: 无法解析 context 未单独计数", file=sys.stderr)
            return 1

        # ⑨ 无法解析 context 且源串不在目录：不能因退化而放过，必须失败。
        unit.write_text(
            'namespace banapig { class Panel { void f(){ tr("Add rule"); } }; }\n'
            'void g(){ tr("Unknown source"); }\n', encoding="utf-8")
        missing, orphan, unresolved, unresolved_missing = analyse(root)
        if missing or orphan or not unresolved_missing:
            print(f"self-test: 无法解析 context 的缺串未上报 {analyse(root)}", file=sys.stderr)
            return 1
        captured = StringIO()
        with redirect_stderr(captured), redirect_stdout(StringIO()):
            if run(root) != 1 or "SYNC missing from catalog (unresolved tr context):" \
                    not in captured.getvalue():
                print("self-test: 无法解析 context 的缺串未失败", file=sys.stderr)
                return 1
    print("Translation catalog sync self-test: OK")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", type=Path, default=ROOT)
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        return self_test()
    return run(args.root)


if __name__ == "__main__":
    raise SystemExit(main())

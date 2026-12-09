#!/usr/bin/env python3
"""界面文案与错误码的源码规则检查（纯 Python，无需构建）。

三条规则，作用于 ``src/**/*.{cpp,h}``；扫描前先按 C++ 词法剔除注释、字符字面量，并把
原始字符串的整体内容让位（普通字符串保留，取值时再判断）。

1. ``fail-translate``：``Result::fail(QCoreApplication::translate(`` 或 ``Result::fail(tr(``
   —— 失败结果的文本在失败那一刻就冻结成当前语言，切换语言后不会跟随。
2. ``error-mutation``：``.error +=`` / ``.error =``（不是 ``==``）—— Result 的 error 由
   ``Result::fail`` 拥有，外部再拼写会破坏"错误文本只有一个出处"。
   自身实现（``src/domain/Types.cpp``）例外。
3. ``literal-ui-text``：**不含汉字**的非空字符串字面量（至少含一个 A-Za-z，含产品专用词如
   “Peer”“Banapig”）**直接**作为首个文本参数传给 setText/setToolTip/... / ``new QLabel(`` /
   ``addAction(`` / ``QMessageBox::{question,information,warning,critical}(``。汉字字面量已由
   ``translation-debt.json`` 按文件棘轮守护，这里只补“英文硬编码”盲区。同一行出现
   ``translate(`` / ``localized(`` / ``UiText`` 的不算（已按语言取值）。
   QMessageBox 静态函数的标题是第 2 个实参（有 parent）或第 1 个实参（无 parent），正文紧随
   其后（有 parent 第 3 个、无 parent 第 2 个）；判定口径与 setter 相同，正文违例在片段里以
   ``text`` 标记，避免与同文件同名标题共用 allowlist 键。首个实参是字面量即视为无 parent；
   addAction 有 icon 重载，取前两个实参里第一个字面量。

违规键 = ``path|rule|规范化片段``。未在 ``scripts/i18n-source-rules.json`` 登记的违规失败；
清单里已不再出现的条目打印 ``STALE allowlist entry`` 并失败——棘轮只减不增。
``--update-allowlist`` 按当前违规重写清单（reason 统一为 ``pre-existing; ratchet down``）。
"""

from __future__ import annotations

import argparse
import json
import re
import sys
import tempfile
from contextlib import redirect_stderr
from io import StringIO
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ALLOWLIST = Path("scripts/i18n-source-rules.json")
MUTATION_OWNER = "src/domain/Types.cpp"

RAW_START = re.compile(r'(?:u8|u|U|L)?R"(?P<delimiter>[^\s()\\]{0,16})\(')
IDENT = set("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")

FAIL_TRANSLATE = re.compile(
    r'Result\s*::\s*fail\s*\(\s*(?:QCoreApplication\s*::\s*translate|tr)\s*\(')
ERROR_MUTATION = re.compile(r'\.error\s*(?:\+=|=(?!=))')
UI_CALL = re.compile(
    r'\b(?P<setter>setText|setToolTip|setStatusTip|setWindowTitle|setAccessibleName|'
    r'setAccessibleDescription|setPlaceholderText|addAction|addTab)\s*\('
    r'|new\s+(?P<ctor>QLabel|QPushButton|QToolButton|QCheckBox|QRadioButton)\s*\('
    r'|QMessageBox\s*::\s*(?P<box>question|information|warning|critical)\s*\(')
FAIL_RENDER = re.compile(r'Result\s*::\s*fail\s*\(\s*localized\s*\([^;]{0,200}?\.render\s*\(')
LITERAL = re.compile(r'(?:(?:QStringLiteral|QString)\(\s*)?(?:u8|u|U|L)?"((?:\\.|[^"\\])*)"\s*\)?')
TEXT = re.compile(r'[A-Za-z\u3400-\u9fff]')
HAN = re.compile(r'[\u3400-\u9fff]')


def scan_quoted(text: str, start: int, quote: str) -> int:
    """返回字面量结束后的下标；未闭合时停在本行行尾（避免吞掉后续代码）。"""
    index = start + 1
    while index < len(text):
        char = text[index]
        if char == "\\":
            index += 2
            continue
        if char == quote:
            return index + 1
        if char == "\n":
            return index
        index += 1
    return len(text)


def strip_noncode(source: str) -> tuple[str, str]:
    """返回等长的 (code, clean)：

    - ``code``：注释、字符字面量、原始字符串整体、普通字符串内容全部为空格——用于找调用；
    - ``clean``：只剔除注释与原始字符串，普通字符串保留——用于判断实参是不是字面量。
    两者与原文等长，因此下标可以互换，换行也被保留。
    """
    code: list[str] = []
    clean: list[str] = []
    index = 0
    size = len(source)
    while index < size:
        char = source[index]
        if source.startswith("//", index):
            end = source.find("\n", index)
            end = size if end < 0 else end
            blank = " " * (end - index)
            code.append(blank)
            clean.append(blank)
            index = end
        elif source.startswith("/*", index):
            end = source.find("*/", index + 2)
            end = size if end < 0 else end + 2
            blank = "".join("\n" if item == "\n" else " " for item in source[index:end])
            code.append(blank)
            clean.append(blank)
            index = end
        elif char in "uULR" and (index == 0 or source[index - 1] not in IDENT):
            match = RAW_START.match(source, index)
            if not match:
                code.append(char)
                clean.append(char)
                index += 1
                continue
            end = source.find(")" + match.group("delimiter") + '"', match.end())
            end = size if end < 0 else end + len(match.group("delimiter")) + 2
            blank = "".join("\n" if item == "\n" else " " for item in source[index:end])
            code.append(blank)
            clean.append(blank)
            index = end
        elif char == '"':
            end = scan_quoted(source, index, '"')
            literal = source[index:end]
            code.append('"' + " " * (len(literal) - 2) + '"' if len(literal) >= 2 else " " * len(literal))
            clean.append(literal)
            index = end
        elif char == "'":
            end = scan_quoted(source, index, "'")
            blank = " " * (end - index)
            code.append(blank)
            clean.append(blank)
            index = end
        else:
            code.append(char)
            clean.append(char)
            index += 1
    return "".join(code), "".join(clean)


def arguments(text: str, open_index: int) -> list[tuple[int, int]]:
    """切出调用实参的 [start, end) 区间，尊重括号与字符串。"""
    spans: list[tuple[int, int]] = []
    depth = 0
    start = open_index + 1
    index = start
    while index < len(text):
        char = text[index]
        if char == '"':
            index = scan_quoted(text, index, '"')
            continue
        if char == "'":
            index = scan_quoted(text, index, "'")
            continue
        if char in "([{":
            depth += 1
        elif char in ")]}":
            if depth == 0 and char == ")":
                spans.append((start, index))
                return spans
            depth -= 1
        elif char == "," and depth == 0:
            spans.append((start, index))
            start = index + 1
        index += 1
    spans.append((start, len(text)))
    return spans


def literal_in(clean: str, start: int, end: int) -> tuple[str, int, str] | None:
    """实参**整个**就是一个字符串字面量时返回 (字面量原文, 起始下标, 内容)，否则 None。"""
    segment = clean[start:end]
    body = segment.strip()
    if not body:
        return None
    match = LITERAL.fullmatch(body)
    if not match:
        return None
    return body, start + len(segment) - len(segment.lstrip()), match.group(1)


def call_label(match: re.Match[str]) -> str:
    if match.group("box"):
        return f"QMessageBox::{match.group('box')}"
    if match.group("ctor"):
        return f"new {match.group('ctor')}"
    return match.group("setter") or "new QLabel"


def normalize(snippet: str) -> str:
    return re.sub(r"\s+", " ", snippet).strip()


def mutation_snippet(code: str, match: re.Match[str]) -> str:
    """把操作符左值带上并规范化空格，避免同一处写法在重排后被当成新违规。"""
    chain = re.search(r'([A-Za-z_]\w*(?:\(\))?(?:\s*(?:->|\.)\s*[A-Za-z_]\w*(?:\(\))?)*)\s*$',
                      code[:match.start()])
    left = chain.group(1) if chain else ""
    operator = "+=" if "+=" in match.group() else "="
    right = re.split(r"[;\n]", code[match.end():match.end() + 48], maxsplit=1)[0]
    return normalize(f"{left}.error {operator} {right[:24]}")


def scan_files(root: Path) -> list[tuple[str, str, str, int]]:
    """返回 [(相对路径, 规则, 片段, 行号)]。"""
    findings: list[tuple[str, str, str, int]] = []
    for path in sorted((root / "src").rglob("*")):
        if path.suffix not in {".cpp", ".h"}:
            continue
        relative = path.relative_to(root).as_posix()
        code, clean = strip_noncode(path.read_text(encoding="utf-8-sig", errors="replace"))

        for match in FAIL_TRANSLATE.finditer(code):
            snippet = ("Result::fail(QCoreApplication::translate("
                       if "translate" in match.group() else "Result::fail(tr(")
            findings.append((relative, "fail-translate", snippet,
                             code.count("\n", 0, match.start()) + 1))

        for match in FAIL_RENDER.finditer(code):
            findings.append((relative, "fail-render", "Result::fail(localized(...).render())",
                             code.count("\n", 0, match.start()) + 1))

        if relative != MUTATION_OWNER:
            for match in ERROR_MUTATION.finditer(code):
                findings.append((relative, "error-mutation", mutation_snippet(code, match),
                                 code.count("\n", 0, match.start()) + 1))

        for match in UI_CALL.finditer(code):
            open_index = match.end() - 1
            spans = arguments(code, open_index)
            # 首个文本参数的位置：setter/QLabel 是第 1 个实参；addAction 有 icon 重载，取前两个
            # 实参里第一个字面量；QMessageBox 静态函数有 (parent, title, text) 与 (title, text)
            # 两种重载，标题与正文都要查。
            if match.group("setter") == "addAction":
                candidates = [(0, None), (1, None)]
            elif match.group("setter") == "addTab":
                candidates = [(1, None)]
            elif match.group("box"):
                no_parent = len(spans) < 3 or literal_in(clean, *spans[0]) is not None
                title, body = (0, 1) if no_parent else (1, 2)
                candidates = [(title, None), (body, "text")]
            else:
                candidates = [(0, None)]
            first_only = match.group("setter") == "addAction"
            for index, role in candidates:
                if index >= len(spans):
                    continue
                found = literal_in(clean, *spans[index])
                if not found:
                    continue
                literal, offset, content = found
                # 中文 sink 已由 translation-debt 棘轮按文件守护；本规则只补“英文硬编码”这条盲区，
                # 否则同一个待迁移中文串会在两处各记一次债，迁移时还要同步改清单。
                if HAN.search(content):
                    if first_only:
                        break
                    continue
                if not TEXT.search(re.sub(r"\\.", "", content)):
                    if first_only:
                        break
                    continue
                # 只放行“该实参本身”由 translate/localized/UiText 产生的情况；
                # 不能按整行放行，否则同一调用里的标题/正文会互相掩护。
                argument = clean[spans[index][0]:spans[index][1]]
                if (re.search(r"\btranslate\s*\(", argument) or "localized(" in argument
                        or "UiText" in argument):
                    if first_only:
                        break
                    continue
                label = f"{call_label(match)}({literal})"
                if role:
                    label = f"{call_label(match)}({role} {literal})"
                findings.append((relative, "literal-ui-text", normalize(label),
                                 clean.count("\n", 0, offset) + 1))
                if first_only:
                    break
    return findings


def load_allowlist(path: Path) -> dict[tuple[str, str, str], dict]:
    if not path.is_file():
        return {}
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except ValueError as error:
        raise SystemExit(f"i18n allowlist is not valid JSON: {path.as_posix()} ({error})") from error
    if data.get("schema") != 1:
        raise SystemExit(f"i18n allowlist schema must be 1: {path.as_posix()}")
    entries: dict[tuple[str, str, str], dict] = {}
    for item in data.get("entries", []):
        entries[(item.get("path", ""), item.get("rule", ""), item.get("snippet", ""))] = item
    return entries


def write_allowlist(path: Path, findings: list[tuple[str, str, str, int]]) -> int:
    keys = sorted({(item[0], item[1], item[2]) for item in findings})
    entries = [{"path": p, "rule": r, "snippet": s, "reason": "pre-existing; ratchet down"}
               for p, r, s in keys]
    path.write_text(json.dumps({"schema": 1, "entries": entries}, ensure_ascii=False, indent=2) + "\n",
                    encoding="utf-8")
    print(f"i18n source rules: {len(entries)} allowlist entries written")
    return 0


def run(root: Path, allowlist_path: Path) -> int:
    findings = scan_files(root)
    allowed = load_allowlist(allowlist_path)
    if not allowlist_path.is_file():
        print(f"i18n source rules: allowlist not found ({allowlist_path.as_posix()}); "
              "every finding is unlisted", file=sys.stderr)
    keys = {(path, rule, snippet) for path, rule, snippet, _ in findings}
    unlisted = sorted(keys - set(allowed))
    stale = sorted(set(allowed) - keys)
    for path, rule, snippet in unlisted:
        print(f"{path}|{rule}|{snippet}", file=sys.stderr)
    for path, rule, snippet in stale:
        print(f"STALE allowlist entry: {path}|{rule}|{snippet}", file=sys.stderr)
    print(f"i18n source rules: {len(unlisted)} unlisted, {len(stale)} stale allowlist entries "
          f"({len(findings)} occurrences)")
    return 1 if unlisted or stale else 0


def self_test() -> int:
    with tempfile.TemporaryDirectory(prefix="banapig-rules-") as temporary:
        root = Path(temporary)
        (root / "src/ui").mkdir(parents=True)
        (root / "scripts").mkdir()
        unit = root / "src/ui/Probe.cpp"
        allowlist = root / ALLOWLIST

        def rules() -> set[tuple[str, str]]:
            return {(rule, snippet) for _, rule, snippet, _ in scan_files(root)}

        # ① fail-translate：translate 与 tr 两种包裹都命中。
        unit.write_text(
            'void f(){ return Result::fail(QCoreApplication::translate("Ctx","A")); }\n'
            'void g(){ return Result::fail(tr("B")); }\n', encoding="utf-8")
        if {rule for rule, _ in rules()} != {"fail-translate"} or not any(
                "QCoreApplication::translate(" in snippet for _, snippet in rules()):
            print("self-test: 未识别 fail-translate", file=sys.stderr)
            return 1

        # ② error-mutation：+= 与 = 命中，== 与自身实现不命中。
        unit.write_text(
            'void f(){ result.error += label; other.error="x"; }\n'
            'void g(){ if (result.error == other) {} }\n', encoding="utf-8")
        found = {(rule, snippet) for _, rule, snippet, _ in scan_files(root)}
        if found != {("error-mutation", "result.error += label"), ("error-mutation", 'other.error = " "')}:
            print(f"self-test: error-mutation 判定错误 {sorted(found)}", file=sys.stderr)
            return 1

        # ③ literal-ui-text：多个入口都命中，同一行的 translate 包裹不命中；中文 sink 交给债务棘轮。
        # QMessageBox 标题与正文分别判定：中文正文不报、英文正文报、translate 包裹的正文不报。
        unit.write_text(
            'void f(){ label->setText("Save"); new QLabel("Title"); menu->addAction("View", this); }\n'
            'void g(){ QMessageBox::question(this,"Delete profile","Body"); }\n'
            'void h(){ menu->addAction(QIcon(), "Icon first"); }\n'
            'void i(){ label->setText("保存"); }\n'
            'void j(){ QMessageBox::question(this,"删除配置","确认删除此配置？"); }\n'
            'void k(){ QMessageBox::warning("Banapig","No parent body"); }\n'
            'void l(){ QMessageBox::critical(this,"删除配置",'
            'QCoreApplication::translate("Ctx","Wrapped body")); }\n', encoding="utf-8")
        found = {snippet for _, rule, snippet, _ in scan_files(root)}
        expected = {'setText("Save")', 'new QLabel("Title")', 'addAction("View")',
                    'addAction("Icon first")', 'QMessageBox::question("Delete profile")',
                    'QMessageBox::question(text "Body")',
                    'QMessageBox::warning("Banapig")',
                    'QMessageBox::warning(text "No parent body")'}
        if found != expected:
            print(f"self-test: literal-ui-text 判定错误 {sorted(found)}", file=sys.stderr)
            return 1

        # ④ translate/localized 包裹与注释里的调用不命中。
        unit.write_text(
            'void f(){ label->setText(localized("Ctx","Src").render()); }\n'
            'void g(){ label->setText(QCoreApplication::translate("Ctx","Src")); }\n'
            '// label->setText("注释里的字面量");\n'
            'const char* raw=R"x(label->setText("原始字符串"))x";\n', encoding="utf-8")
        if scan_files(root):
            print(f"self-test: 已按语言取值或注释中的文本被误报 {scan_files(root)}", file=sys.stderr)
            return 1

        # ⑤ 棘轮：清单覆盖时通过，删条目失败，遗留条目打印 STALE 并失败。
        unit.write_text('void f(){ label->setText("Save"); }\n', encoding="utf-8")
        if write_allowlist(allowlist, scan_files(root)) != 0 or run(root, allowlist) != 0:
            print("self-test: 清单覆盖全部违规时仍失败", file=sys.stderr)
            return 1
        data = json.loads(allowlist.read_text(encoding="utf-8"))
        data["entries"] = []
        allowlist.write_text(json.dumps(data, ensure_ascii=False), encoding="utf-8")
        captured = StringIO()
        with redirect_stderr(captured):
            failed = run(root, allowlist)
        if failed != 1 or "setText" not in captured.getvalue():
            print("self-test: 清空清单后未拦下违规", file=sys.stderr)
            return 1
        data["entries"] = [{"path": "src/ui/Probe.cpp", "rule": "literal-ui-text",
                            "snippet": 'setText("gone")', "reason": "stale"}]
        allowlist.write_text(json.dumps(data, ensure_ascii=False), encoding="utf-8")
        captured = StringIO()
        with redirect_stderr(captured):
            if run(root, allowlist) != 1 or "STALE allowlist entry" not in captured.getvalue():
                print("self-test: 未识别遗留清单条目", file=sys.stderr)
                return 1
    print("i18n source rules self-test: OK")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", type=Path, default=ROOT)
    parser.add_argument("--self-test", action="store_true")
    parser.add_argument("--update-allowlist", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        return self_test()
    if args.update_allowlist:
        return write_allowlist(args.root / ALLOWLIST, scan_files(args.root))
    return run(args.root, args.root / ALLOWLIST)


if __name__ == "__main__":
    raise SystemExit(main())
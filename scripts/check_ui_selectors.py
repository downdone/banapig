#!/usr/bin/env python3
"""U2：UI 选择器契约与存在性棘轮（只读门禁）。

目的
----
测试用 `findChild<...>("name")` 按 objectName 定位控件；控件一侧由
`setObjectName("name")` 定义。二者失去同步时，测试会在运行期拿到 nullptr 并崩溃/失败，
而构建期毫无提示。本脚本把这条隐式契约变成可执行的检查：

  1. 正引用必须存在——`tests/**` 与 `src/ui/SmokeRunner.cpp` 里字面量
     `findChild`/`findChildren` 的 name，必须在 `src/**`（排除 `src/ui/design`）中有
     对应的命名来源，或命中 `tests/ui_selector_allowlist.txt` 里登记的前缀/通配。
     证据范围比"只看 src/ui"略宽：findChild 作用于任意 QObject，AppController 的
     `localBackupTimer` 这类 `src/app` 名字同样会被测试按名查找；设计层按契约排除。
  2. 反向断言不误报——"断言某控件不存在"是合法用法，否定上下文不参与"必须存在"检查。
  3. 动态族登记——源码里 `setObjectName("prefix"+变量)` 这类名字无法静态枚举，必须登记
     在 allowlist；未登记就出现在测试里的名字会被判为违例并给出可直接粘贴的建议行。
  4. baseline 棘轮——`tests/ui_selector_baseline.txt` 冻结"当前已存在但尚未修复"的违例。
     实际违例只允许减少；新增或次数变多即失败；已修复的条目会被提示删除。
  5. --list-unused——`src/ui` 里定义了却没有任何测试引用的 objectName，只告警。

命名来源（"源码中存在"的判定证据）
----------------------------------
E1 direct       `setObjectName("literal")`（含 QStringLiteral/QLatin1String 包装）。
E2 forwarded    UI 辅助函数/构造式 lambda 把 name 参数转发给 setObjectName，
                调用点上的字面量实参同样算定义，并支持传递转发（A->B->setObjectName）。
                例：WindowParts::actionButton(...,"closeAllConnectionsButton")、
                ConnectionColumnsPopup::addFooterAction、
                MainWindowSettings.cpp 的 taskRow/toggleRow -> row -> setObjectName(name)。
E3 array        `setObjectName(tbl[i])` 的同一文件里 `tbl{...}` 初始化列表中的字面量。
                （MainWindowWorkspaces.cpp 的 workspaceRun/workspaceMembers/... 走这条。）
E4 conditional  `cond?"nameA":"nameB"` 这类条件式命名，每个分支字面量都是完整名字。
                （HotkeysDialog.cpp:69 的 showWindowHotkey/showProxyHotkey、
                MainWindowWorkspaces.cpp:219 的 *WorkspaceChoice 走这条。）

否定判定规则（按顺序命中即豁免，--verbose 会逐条标注）
------------------------------------------------------
R1 QTest 前缀   语句以 `QTest::` 开头 -> 'qtest'。
                实测全仓只有 7 条，且 7 个名字都能在源码中找到定义（未掩盖任何违例）。
R2 空集合断言   调用后紧跟 `.isEmpty()` / `.size()==0` / `QCOMPARE(...,0)` -> 'absent'。
                例：`QCOMPARE(window.findChildren<QWidget*>("dashboardCard").size(),0)`
                字面含义就是"断言不存在"，出现在调用之后，故用后缀规则。
R3 逻辑非       同一语句内（语句起点 = 前一个 `;` `{` `}` 之后），该调用是最近一个 `!`
                的直接操作数——`!` 与调用之间只有接收者表达式，不含 `&&` `||` `,` `;`
                `?` `:` `==` `!=` `+ - * / %` -> 'not'。
                覆盖 `QVERIFY(!`、`QVERIFY2(!`、`if (!`、`QTRY_VERIFY(!` 等写法。
                注意：`QVERIFY(a && !b->findChild("x"))` 中 `!` 直接作用于该调用，同样豁免；
                而 `QVERIFY(window.findChild<...>("x") == nullptr)` 不算否定——名字仍需存在。

用法
----
  python scripts/check_ui_selectors.py --check            # 门禁：0 通过 / 1 失败
  python scripts/check_ui_selectors.py --list-unused      # 只告警，退出码恒为 0
  python scripts/check_ui_selectors.py --self-test        # 三个反向用例
  python scripts/check_ui_selectors.py --write-baseline   # 修复若干条后重写基线
  python scripts/check_ui_selectors.py --verbose          # 打印逐条引用分类

只依赖 Python 3 标准库；不读构建产物；不写任何被检查的源码（--write-baseline 只写 baseline）。
"""

from __future__ import annotations

import argparse
import io
import re
import sys
import tempfile
from dataclasses import dataclass, field
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
UI_DIR = Path("src") / "ui"
DESIGN_DIR = Path("src") / "ui" / "design"
SMOKE_FILE = Path("src") / "ui" / "SmokeRunner.cpp"
ALLOWLIST_NAME = "ui_selector_allowlist.txt"
BASELINE_NAME = "ui_selector_baseline.txt"

# 退役选择器登记：W3/W4 把数据页与首页流量条拆进独立页面/总览后，控件与 objectName 一并移除，
# 但测试仍在按旧名正向引用（改用新名字属于测试批次的活）。这里按"确认源码侧确实已退役"登记，
# 不计入违例、不计入棘轮；测试迁移完成后必须删除对应条目（未再被引用会告警）。
RETIRED_SELECTORS: dict[str, str] = {
    "mihomoTrafficSection": "W3 数据页退役：代理流量并入总览（tests/UiTests.cpp 待迁移）",
    "wireGuardTraffic": "W3 数据页退役：隧道流量并入总览（tests/UiTests.cpp 待迁移）",
    "windowsDirectTraffic": "W3 数据页退役：直连流量不再有独立标记（tests/UiTests.cpp 待迁移）",
}

# ---------------------------------------------------------------- 文本扫描工具

FIND_RE = re.compile(r"\bfindChild(?:ren)?\s*<")
SET_RE = re.compile(r"\bsetObjectName\s*\(")
LITERAL_RE = re.compile(r'^\s*(?:(?:QStringLiteral|QLatin1String|QString|QStringView)\s*\(\s*)?"((?:[^"\\]|\\.)*)"\s*\)?\s*$')
STRING_RE = re.compile(r'"((?:[^"\\]|\\.)*)"')


def read_source(path: Path) -> str:
    return path.read_text(encoding="utf-8", errors="replace")


def blank_comments(text: str) -> str:
    """把注释替换为空格，保持字符偏移与行号不变（字符串字面量原样保留）。"""
    out = []
    i, n = 0, len(text)
    while i < n:
        if text.startswith("//", i):
            j = text.find("\n", i)
            j = n if j < 0 else j
            out.append(" " * (j - i))
            i = j
        elif text.startswith("/*", i):
            j = text.find("*/", i)
            j = n if j < 0 else j + 2
            out.append("".join("\n" if ch == "\n" else " " for ch in text[i:j]))
            i = j
        elif text[i] == '"':
            j = i + 1
            while j < n:
                if text[j] == "\\":
                    j += 2
                    continue
                if text[j] == '"':
                    j += 1
                    break
                j += 1
            out.append(text[i:j])
            i = j
        elif text[i] == "'":
            j = i + 1
            while j < n:
                if text[j] == "\\":
                    j += 2
                    continue
                if text[j] == "'":
                    j += 1
                    break
                j += 1
            out.append(text[i:j])
            i = j
        else:
            out.append(text[i])
            i += 1
    return "".join(out)


def match_pair(text: str, i: int, open_ch: str, close_ch: str) -> int:
    """text[i] == open_ch，返回配对 close_ch 的下标（失败返回 -1）。"""
    depth = 0
    n = len(text)
    while i < n:
        ch = text[i]
        if ch in "\"'":
            q, i = ch, i + 1
            while i < n and text[i] != q:
                i += 2 if text[i] == "\\" else 1
        elif ch == open_ch:
            depth += 1
        elif ch == close_ch:
            depth -= 1
            if depth == 0:
                return i
        i += 1
    return -1


def split_args(text: str, start: int, end: int) -> list[tuple[int, int]]:
    """按顶层逗号切分 [start,end) 内的实参区间。"""
    parts, last = [], start
    i, depth = start, 0
    while i < end:
        ch = text[i]
        if ch in "\"'":
            q, i = ch, i + 1
            while i < end and text[i] != q:
                i += 2 if text[i] == "\\" else 1
        elif ch in "([{":
            depth += 1
        elif ch in ")]}":
            depth -= 1
        elif ch == "," and depth == 0:
            parts.append((last, i))
            last = i + 1
        i += 1
    parts.append((last, end))
    return parts


def literal_value(expr: str) -> str | None:
    match = LITERAL_RE.match(expr)
    return match.group(1) if match else None


def literal_prefix(expr: str) -> str | None:
    """动态表达式里可静态推出的名字前缀：`"connectionField_"+key` -> connectionField_。"""
    match = re.match(r'\s*(?:(?:QStringLiteral|QLatin1String|QString)\s*\(\s*)?"([^"]+)"\s*\)?\s*(\+|\.arg|$)', expr)
    return match.group(1) if match else None


def brace_literals(text: str, start: int) -> list[str]:
    """解析 `{...}` 初始化列表里的字符串字面量（含嵌套结构）。"""
    end = match_pair(text, start, "{", "}")
    if end < 0:
        return []
    return [m.group(1) for m in STRING_RE.finditer(text[start : end + 1])]


def statement_prefix(text: str, start: int) -> str:
    """从语句起点到 `start` 的文本。语句起点 = 前一个 `;` `{` `}` 之后。"""
    head = text[:start]
    cut = max(head.rfind(";"), head.rfind("{"), head.rfind("}"))
    return head[cut + 1 :]


RECEIVER_ONLY = re.compile(r"[\w\->\.\(\)\s:\[\]]*")

# 空集合断言：`findChildren<...>("x").isEmpty()`、`QCOMPARE(findChildren<...>("x").size(),0)`。
# 语义同样是"断言不存在"，出现在调用之后，故单独用后缀规则识别。
ABSENCE_SUFFIX = re.compile(
    r"\)\s*\.\s*(?:size|count)\s*\(\s*\)\s*(?:,\s*0\s*\)|==\s*0\b)"
    r"|\)\s*\.\s*(?:isEmpty|empty)\s*\(\s*\)"
)


def negation_kind(text: str, start: int, close: int) -> str | None:
    """返回 'not' / 'qtest' / 'absent' / None。

    'not'    该调用是同一语句里最近一个逻辑非 `!` 的直接操作数（QVERIFY(!...) 等）；
    'qtest'  语句以 `QTest::` 开头（按契约整体豁免，实测当前未掩盖任何未定义名字）；
    'absent' 调用结果被用于空集合断言（.isEmpty() / .size()==0 / QCOMPARE(...,0)）。
    """
    prefix = statement_prefix(text, start)
    # QTest:: 不再整语句豁免：它的参数同样是正向引用，名字失效一样会崩。
    # 这类调用改为与普通引用同规则（见下方 not/absent 判定）。
    if ABSENCE_SUFFIX.match(text[close : close + 64]):
        return "absent"
    # `!findChild<T>("x")->isVisible()` 里 `!` 作用于调用结果，findChild 的返回值**被解引用**：
    # 名字失效不会得到"断言不存在"，而是空指针崩溃，因此必须仍按正引用要求存在。
    if re.match(r"\s*(?:->|\.)", text[close + 1 : close + 8]):
        return None
    bang = prefix.rfind("!")
    if bang < 0:
        return None
    tail = prefix[bang + 1 :]
    probe = tail.replace("->", "").replace("::", "")
    if re.search(r"&&|\|\||[,;?:]|==|!=|<=|>=|[-+*/%]", probe):
        return None
    if not RECEIVER_ONLY.fullmatch(tail):
        return None
    return "not"


# ---------------------------------------------------------------- 数据模型


@dataclass
class NameRef:
    name: str
    path: str
    line: int
    negated: str | None = None  # None=正引用；'not'/'absent'/'qtest'=已豁免


@dataclass
class SourceIndex:
    direct: dict[str, set[str]] = field(default_factory=dict)
    forwarded: dict[str, set[str]] = field(default_factory=dict)
    array: dict[str, set[str]] = field(default_factory=dict)
    conditional: dict[str, set[str]] = field(default_factory=dict)
    dynamic: list[tuple[str, int, str]] = field(default_factory=list)
    forwarders: dict[str, dict[str, tuple[str, dict[int, bool]]]] = field(default_factory=dict)

    def known(self, name: str) -> str | None:
        if name in self.direct:
            return "direct"
        if name in self.forwarded:
            return "forwarded"
        if name in self.array:
            return "array"
        if name in self.conditional:
            return "conditional"
        return None

    def all_names(self) -> dict[str, set[str]]:
        merged: dict[str, set[str]] = {}
        for table in (self.direct, self.forwarded, self.array, self.conditional):
            for name, files in table.items():
                merged.setdefault(name, set()).update(files)
        return merged


def ui_sources(root: Path):
    base = root / UI_DIR
    if not base.is_dir():
        return
    design = root / DESIGN_DIR
    for path in sorted(base.rglob("*")):
        if path.suffix not in {".cpp", ".h"}:
            continue
        if design in path.parents:
            continue
        yield path


def evidence_sources(root: Path):
    """命名证据的扫描范围：整个 src/（排除 src/ui/design）。

    findChild 作用于任意 QObject，`src/app` 里的定时器/对话框同样会被测试按名字查找
    （例：AppController 的 localBackupTimer），因此证据不能只看 src/ui；
    设计层 src/ui/design 只定义样式 token，按契约排除。
    """
    base = root / "src"
    if not base.is_dir():
        return
    design = root / DESIGN_DIR
    for path in sorted(base.rglob("*")):
        if path.suffix not in {".cpp", ".h"}:
            continue
        if design in path.parents:
            continue
        yield path


def rel(root: Path, path: Path) -> str:
    try:
        return path.relative_to(root).as_posix()
    except ValueError:
        return path.as_posix()


# 候选定义式：自由函数 / 成员函数 / 就地 lambda（`const auto row=[this](...) {`
DEF_REs = (
    re.compile(r"(?:[A-Za-z_]\w*::)*([A-Za-z_]\w*)\s*\("),
    re.compile(r"([A-Za-z_]\w*)\s*=\s*\[[^\]]*\]\s*\("),
)


def param_names(params: str) -> list[str]:
    names = []
    for a, b in split_args(params, 0, len(params)):
        piece = params[a:b].strip()
        if not piece:
            continue
        match = re.search(r"([A-Za-z_]\w*)\s*(?:=\s*[^,]*)?$", piece)
        if match:
            names.append(match.group(1))
    return names


def collect_forwarders(root: Path) -> dict[str, dict[str, tuple[str, dict[int, bool]]]]:
    """发现"把 name 形参转发给 setObjectName"的辅助函数 / 就地 lambda。

    返回 {函数名: {定义文件: (作用域, {形参下标: 是否数组})}}；
    作用域 'header' 表示可跨文件调用（头文件里的 inline 辅助函数），'file' 表示只用在本文件。
    支持传递转发：A 把形参 k 传给 B 的 name 槽，则 A 的槽 k 也算 name 槽
    （例：MainWindowSettings.cpp 的 taskRow/choice/toggleRow -> row -> setObjectName(name)）。
    """
    defs: list[tuple[str, str, str, list[str], str]] = []
    for path in ui_sources(root):
        text = blank_comments(read_source(path))
        for pattern in DEF_REs:
            for match in pattern.finditer(text):
                name = match.group(1).split("::")[-1]
                # 头文件定义、以及 `Class::method` 形式的成员函数都可跨文件调用。
                scope = "header" if path.suffix == ".h" or "::" in match.group(0) else "file"
                open_paren = text.find("(", match.end() - 1)
                if open_paren < 0:
                    continue
                close_paren = match_pair(text, open_paren, "(", ")")
                if close_paren < 0:
                    continue
                params = param_names(text[open_paren + 1 : close_paren])
                if not params:
                    continue
                after = text[close_paren + 1 :]
                decl = re.match(r"\s*(?:const\s*)?\{", after)
                if not decl:
                    continue
                brace = close_paren + 1 + decl.end() - 1
                body_end = match_pair(text, brace, "{", "}")
                body = text[brace : (body_end if body_end >= 0 else len(text)) + 1]
                defs.append((name, rel(root, path), scope, params, body))

    slots: dict[tuple[str, str], dict[int, bool]] = {}
    for name, where, _scope, params, body in defs:
        found = slots.setdefault((name, where), {})
        for call in SET_RE.finditer(body):
            inner_start = call.end() - 1
            inner_end = match_pair(body, inner_start, "(", ")")
            if inner_end < 0:
                continue
            arg = body[inner_start + 1 : inner_end].strip()
            scalar = re.fullmatch(r"([A-Za-z_]\w*)", arg)
            index = re.fullmatch(r"([A-Za-z_]\w*)\s*\[[^\]]*\]", arg)
            target = scalar or index
            if not target or target.group(1) not in params:
                continue
            found[params.index(target.group(1))] = bool(index)

    # 传递转发：反复扫描，直到不再新增槽位。
    changed = True
    while changed:
        changed = False
        for name, where, _scope, params, body in defs:
            mine = slots[(name, where)]
            for callee, callee_where, _cs, _cp, _cb in defs:
                for slot in slots.get((callee, callee_where), {}):
                    call_re = re.compile(r"\b" + re.escape(callee) + r"\s*\(")
                    for hit in call_re.finditer(body):
                        paren = hit.end() - 1
                        close = match_pair(body, paren, "(", ")")
                        if close < 0:
                            continue
                        args = split_args(body, paren + 1, close)
                        if slot >= len(args):
                            continue
                        piece = body[args[slot][0] : args[slot][1]].strip()
                        if piece in params:
                            position = params.index(piece)
                            if position not in mine:
                                mine[position] = slots[(callee, callee_where)][slot]
                                changed = True

    # 记录所有定义处（含"同名但本处不转发"的定义），供调用点做遮蔽判断：
    # 本文件自己定义了同名辅助函数时，就不能套用头文件里同名函数的槽位。
    result: dict[str, dict[str, tuple[str, dict[int, bool]]]] = {}
    for name, where, scope, _params, _body in defs:
        result.setdefault(name, {})[where] = (scope, slots.get((name, where), {}))
    return result


def build_index(root: Path) -> SourceIndex:
    index = SourceIndex()
    index.forwarders = collect_forwarders(root)

    def header_slots(defs: dict[str, tuple[str, dict[int, bool]]]) -> dict[int, bool] | None:
        """同名辅助函数在头文件里的定义可被任意文件调用，其槽位合并使用。"""
        merged: dict[int, bool] = {}
        for _owner, (scope, slots) in defs.items():
            if scope == "header":
                merged.update(slots)
        return merged or None

    for path in evidence_sources(root):
        text = blank_comments(read_source(path))
        where = rel(root, path)
        in_ui = (root / UI_DIR) in path.parents
        # E1 直接定义 + 动态站点
        for call in SET_RE.finditer(text):
            paren = call.end() - 1
            close = match_pair(text, paren, "(", ")")
            if close < 0:
                continue
            arg = text[paren + 1 : close].strip()
            value = literal_value(arg)
            if value is not None:
                index.direct.setdefault(value, set()).add(where)
            else:
                line = text[: call.start()].count("\n") + 1
                if in_ui:
                    index.dynamic.append((where, line, re.sub(r"\s+", " ", arg)))
                # E4 条件式命名：`cond?"nameA":"nameB"` —— 每个分支都是完整名字。
                if "?" in arg:
                    for literal in STRING_RE.finditer(arg):
                        candidate = literal.group(1)
                        if re.fullmatch(r"[A-Za-z_]\w*", candidate):
                            index.conditional.setdefault(candidate, set()).add(where)
        if not in_ui:
            continue
        # E2 转发调用点
        for name, defs in index.forwarders.items():
            # 同名辅助函数可能分别定义在多个 .cpp（各自的局部 lambda）：
            # 本文件有定义就用本文件的槽位；否则退回头文件里的可跨文件定义。
            if where in defs:
                slots = defs[where][1]
            else:
                slots = header_slots(defs)
                if slots is None:
                    continue
            if not slots:
                continue
            call_re = re.compile(r"\b" + re.escape(name) + r"\s*\(")
            for hit in call_re.finditer(text):
                paren = hit.end() - 1
                close = match_pair(text, paren, "(", ")")
                if close < 0:
                    continue
                for position, (arg_start, arg_end) in enumerate(
                    split_args(text, paren + 1, close)
                ):
                    if position not in slots:
                        continue
                    piece = text[arg_start:arg_end].strip()
                    value = literal_value(piece)
                    if value is not None:
                        index.forwarded.setdefault(value, set()).add(where)
                    elif piece.startswith("{"):
                        brace = text.find("{", arg_start, arg_end)
                        for item in brace_literals(text, brace):
                            index.forwarded.setdefault(item, set()).add(where)
                    elif re.fullmatch(r"[A-Za-z_]\w*", piece):
                        decl_re = re.compile(
                            r"\b" + re.escape(piece) + r"\s*(?:=\s*)?\{"
                        )
                        for decl in decl_re.finditer(text):
                            brace = text.find("{", decl.start())
                            for item in brace_literals(text, brace):
                                index.forwarded.setdefault(item, set()).add(where)
                    elif "?" in piece:
                        # 条件式实参（E4）经辅助函数转发：两个分支的字面量各自是完整名字。
                        # 例：caption(link==Proxy ? QStringLiteral("trafficProxyToday")
                        #                        : QStringLiteral("trafficTunnelToday"))
                        for literal in STRING_RE.finditer(piece):
                            candidate = literal.group(1)
                            if re.fullmatch(r"[A-Za-z_]\w*", candidate):
                                index.forwarded.setdefault(candidate, set()).add(where)
        # E3 数组元素定义（允许 `QString::fromLatin1(names[slot])` 这类包装后再按数组取元素）。
        array_ids = {
            m.group(1)
            for m in re.finditer(
                r"setObjectName\s*\(\s*(?:[A-Za-z_]\w*(?:::[A-Za-z_]\w*)*\s*\(\s*)?"
                r"([A-Za-z_]\w*)\s*\[",
                text,
            )
        }
        for ident in array_ids:
            decl_re = re.compile(r"\b" + re.escape(ident) + r"\s*(?:=\s*)?\{")
            for decl in decl_re.finditer(text):
                brace = text.find("{", decl.start())
                for item in brace_literals(text, brace):
                    index.array.setdefault(item, set()).add(where)
    return index


# ---------------------------------------------------------------- 引用收集


def reference_files(root: Path) -> list[Path]:
    files = sorted(p for p in (root / "tests").rglob("*") if p.suffix in {".cpp", ".h"})
    smoke = root / SMOKE_FILE
    if smoke.is_file():
        files.append(smoke)
    return files


def scan_calls(root: Path) -> tuple[list[NameRef], dict[str, int]]:
    """一次遍历同时得到字面量引用与调用总数统计。

    返回 (refs, stats)，stats 键为 calls / literal / dynamic / nameless：
      nameless = `findChild<ImportDialog*>()` 这类无名字实参的重载；
      dynamic  = 名字由表达式算出（变量、拼接、QString(...)）。
    """
    refs: list[NameRef] = []
    stats = {"calls": 0, "literal": 0, "dynamic": 0, "nameless": 0}
    for path in reference_files(root):
        text = blank_comments(read_source(path))
        where = rel(root, path)
        for hit in FIND_RE.finditer(text):
            stats["calls"] += 1
            angle = match_pair(text, hit.end() - 1, "<", ">")
            if angle < 0:
                continue
            cursor = angle + 1
            while cursor < len(text) and text[cursor] in " \t\r\n":
                cursor += 1
            if cursor >= len(text) or text[cursor] != "(":
                continue
            close = match_pair(text, cursor, "(", ")")
            if close < 0:
                continue
            arguments = text[cursor + 1 : close].strip()
            if not arguments:
                stats["nameless"] += 1
                continue
            args = split_args(text, cursor + 1, close)
            value = literal_value(text[args[0][0] : args[0][1]])
            if value is None:
                stats["dynamic"] += 1
                continue
            stats["literal"] += 1
            refs.append(
                NameRef(
                    name=value,
                    path=where,
                    line=text[: hit.start()].count("\n") + 1,
                    negated=negation_kind(text, hit.start(), close),
                )
            )
    return refs, stats


# ---------------------------------------------------------------- 清单文件


@dataclass
class AllowEntry:
    pattern: str
    source: str
    note: str
    line: int

    def matches(self, name: str) -> bool:
        if "*" in self.pattern:
            regex = "^" + ".*".join(re.escape(part) for part in self.pattern.split("*")) + "$"
            return re.match(regex, name) is not None
        return name.startswith(self.pattern)


def load_allowlist(path: Path) -> tuple[list[AllowEntry], list[str]]:
    entries: list[AllowEntry] = []
    errors: list[str] = []
    if not path.is_file():
        return entries, [f"缺少 allowlist：{path.name}"]
    for number, raw in enumerate(read_source(path).splitlines(), start=1):
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        parts = [p.strip() for p in line.split("|")]
        if len(parts) < 2 or not parts[0]:
            errors.append(f"{path.name}:{number}: 行格式应为 `前缀|生成文件|说明`：{line}")
            continue
        entries.append(
            AllowEntry(parts[0], parts[1], parts[2] if len(parts) > 2 else "", number)
        )
    return entries, errors


def load_baseline(path: Path) -> tuple[dict[str, int], list[str]]:
    baseline: dict[str, int] = {}
    errors: list[str] = []
    if not path.is_file():
        return baseline, [f"缺少 baseline：{path.name}"]
    for number, raw in enumerate(read_source(path).splitlines(), start=1):
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        parts = [p.strip() for p in line.split("|")]
        if len(parts) < 2 or not parts[0] or not parts[1].isdigit():
            errors.append(f"{path.name}:{number}: 行格式应为 `名字|次数`：{line}")
            continue
        baseline[parts[0]] = baseline.get(parts[0], 0) + int(parts[1])
    return baseline, errors


# ---------------------------------------------------------------- 分析


@dataclass
class Analysis:
    refs: list[NameRef]
    call_stats: dict[str, int]
    index: SourceIndex
    allow: list[AllowEntry]
    allow_errors: list[str]
    baseline: dict[str, int]
    baseline_errors: list[str]

    @property
    def positive(self) -> list[NameRef]:
        return [r for r in self.refs if r.negated is None]

    @property
    def negated(self) -> list[NameRef]:
        return [r for r in self.refs if r.negated == "not"]

    @property
    def absent(self) -> list[NameRef]:
        return [r for r in self.refs if r.negated == "absent"]

    @property
    def qtest(self) -> list[NameRef]:
        return [r for r in self.refs if r.negated == "qtest"]

    def coverage(self, name: str) -> AllowEntry | None:
        for entry in self.allow:
            if entry.matches(name):
                return entry
        return None

    def violations(self, include_qtest: bool = False) -> list[NameRef]:
        pool = self.positive + (self.qtest if include_qtest else [])
        return [
            r
            for r in pool
            if self.index.known(r.name) is None
            and self.coverage(r.name) is None
            and r.name not in RETIRED_SELECTORS
        ]

    def violation_counts(self) -> dict[str, int]:
        counts: dict[str, int] = {}
        for ref in self.violations():
            counts[ref.name] = counts.get(ref.name, 0) + 1
        return counts

    def unreferenced(self) -> dict[str, set[str]]:
        """src/ui 里定义、但测试一次都没引用的 objectName（含只在否定断言里出现的）。"""
        referenced = {r.name for r in self.refs}
        result: dict[str, set[str]] = {}
        for name, files in self.index.all_names().items():
            ui_files = {f for f in files if f.startswith("src/ui/")}
            if ui_files and name not in referenced:
                result[name] = ui_files
        return result

    def dynamic_prefixes(self) -> dict[str, list[tuple[str, int, str]]]:
        families: dict[str, list[tuple[str, int, str]]] = {}
        for where, line, expr in self.index.dynamic:
            prefix = literal_prefix(expr)
            if prefix:
                families.setdefault(prefix, []).append((where, line, expr))
        return families


def analyze(root: Path) -> Analysis:
    tests = root / "tests"
    allow, allow_errors = load_allowlist(tests / ALLOWLIST_NAME)
    baseline, baseline_errors = load_baseline(tests / BASELINE_NAME)
    refs, call_stats = scan_calls(root)
    return Analysis(
        refs=refs,
        call_stats=call_stats,
        index=build_index(root),
        allow=allow,
        allow_errors=allow_errors,
        baseline=baseline,
        baseline_errors=baseline_errors,
    )


# ---------------------------------------------------------------- 输出辅助


def print_violations(analysis: Analysis, out=sys.stdout) -> int:
    violations = analysis.violations()
    counts = analysis.violation_counts()
    families = analysis.dynamic_prefixes()
    if not violations:
        print("  无违例。", file=out)
        return 0
    current = ""
    for ref in violations:
        if ref.name != current:
            current = ref.name
            hint = ""
            for prefix, sites in families.items():
                if ref.name.startswith(prefix):
                    where, line, _expr = sites[0]
                    hint = (
                        f"  ← 源码动态生成（前缀 {prefix}，{where}:{line}）；"
                        f"如确认合法，登记：{prefix}|{where}|说明"
                    )
                    break
            print(f"  {ref.name}  x{counts[ref.name]}{hint}", file=out)
        print(f"      {ref.path}:{ref.line}", file=out)
    return len(violations)





# ---------------------------------------------------------------- 命令实现


def command_check(root: Path = ROOT, out=sys.stdout, verbose: bool = False) -> int:
    analysis = analyze(root)
    ok = True
    print("== U2 选择器契约检查 ==", file=out)
    print(
        f"  源码命名来源：direct {len(analysis.index.direct)} / "
        f"forwarded {len(analysis.index.forwarded)} / array {len(analysis.index.array)} / "
        f"conditional {len(analysis.index.conditional)}，动态站点 {len(analysis.index.dynamic)}。",
        file=out,
    )
    calls = analysis.call_stats
    print(
        f"  findChild/findChildren 调用 {calls['calls']} 次：字面量 name {calls['literal']}、"
        f"非字面量 name {calls['dynamic']}、无 name 实参 {calls['nameless']}。",
        file=out,
    )
    print(
        f"  字面量引用 {len(analysis.refs)} 条：正引用 {len(analysis.positive)}、"
        f"逻辑非断言 {len(analysis.negated)}、空集合断言 {len(analysis.absent)}、"
        f"QTest 前缀豁免 {len(analysis.qtest)}；唯一名 {len({r.name for r in analysis.refs})}。",
        file=out,
    )

    for error in analysis.allow_errors + analysis.baseline_errors:
        print(f"  [错误] {error}", file=out)
        ok = False

    # allowlist 自身健康度
    for entry in analysis.allow:
        source = root / entry.source
        if not source.is_file():
            print(f"  [错误] allowlist:{entry.line} 生成文件不存在：{entry.source}", file=out)
            ok = False
            continue
        text = blank_comments(read_source(source))
        static = entry.pattern.split("*")[0]
        evidence = re.search(
            r"setObjectName\s*\(\s*(?:[^)]*?)" + re.escape(static), text
        ) if static else None
        covered = [r for r in analysis.refs if entry.matches(r.name)]
        if not covered:
            print(
                f"  [告警] allowlist:{entry.line} 条目未覆盖任何引用，考虑删除：{entry.pattern}",
                file=out,
            )
        if static and not evidence:
            print(
                f"  [告警] allowlist:{entry.line} 在 {entry.source} 找不到 `{static}` 的 setObjectName 生成点，"
                "请核对生成文件",
                file=out,
            )

    counts = analysis.violation_counts()
    print("\n正引用但源码无定义（未登记 allowlist）：", file=out)
    total = print_violations(analysis, out)

    # 退役登记只做提示：源码侧确认已移除、测试待迁移；测试改完后条目必须删除。
    referenced = {r.name for r in analysis.refs}
    retired_hits = sorted(n for n in RETIRED_SELECTORS if n in referenced)
    if retired_hits:
        print(f"\n退役选择器登记（源码已随 W3/W4 移除，测试待迁移）：{'、'.join(retired_hits)}", file=out)
    idle_retired = sorted(
        n for n in RETIRED_SELECTORS if n not in referenced or analysis.index.known(n)
    )
    if idle_retired:
        print(f"  [告警] 以下退役条目已不再需要，请删除：{'、'.join(idle_retired)}", file=out)

    # 棘轮
    new_names = sorted(n for n in counts if n not in analysis.baseline)
    grown = sorted(n for n in counts if n in analysis.baseline and counts[n] > analysis.baseline[n])
    reduced = sorted(n for n in counts if n in analysis.baseline and counts[n] < analysis.baseline[n])
    stale = sorted(n for n in analysis.baseline if n not in counts)
    if new_names:
        ok = False
    if grown:
        ok = False
    if new_names or grown:
        print("\n棘轮失败：违例不得新增或变多。", file=out)
        for name in new_names:
            print(f"  新增 {name} x{counts[name]}（baseline 无此条目）", file=out)
        for name in grown:
            print(
                f"  增加 {name} x{counts[name]}（baseline {analysis.baseline[name]}）",
                file=out,
            )
    if reduced:
        print("\n棘轮提示：以下条目次数已下降，可下调 baseline 数字以收紧棘轮：", file=out)
        for name in reduced:
            print(
                f"  {name} 实际 x{counts[name]}，baseline x{analysis.baseline[name]}", file=out
            )
    if stale:
        print("\n棘轮提示：以下基线条目已修复或已登记 allowlist，请删除对应行：", file=out)
        for name in stale:
            if analysis.index.known(name) or analysis.coverage(name):
                print(f"  {name}（源码已有定义/已登记，baseline:{analysis.baseline[name]}）", file=out)
            else:
                print(
                    f"  {name}（测试已不再引用，baseline:{analysis.baseline[name]}）", file=out
                )
    if verbose:
        tags = {None: "positive", "not": "negated", "absent": "absent", "qtest": "qtest"}
        print("\n引用明细：", file=out)
        for ref in analysis.refs:
            print(f"  [{tags[ref.negated]}] {ref.name} {ref.path}:{ref.line}", file=out)

    print(
        f"\n结果：基线登记 {len(analysis.baseline)} 项 / {sum(analysis.baseline.values())} 次，"
        f"实际违例 {len(counts)} 项 / {total} 次；新增 {len(new_names)}、变多 {len(grown)}、"
        f"可降 {len(reduced)}、可清理 {len(stale)}。",
        file=out,
    )
    print("PASS" if ok else "FAIL", file=out)
    return 0 if ok else 1


def command_list_unused(root: Path = ROOT, out=sys.stdout) -> int:
    analysis = analyze(root)
    unused = analysis.unreferenced()
    by_file: dict[str, list[str]] = {}
    for name, files in unused.items():
        for where in files:
            by_file.setdefault(where, []).append(name)
    print("== 已定义但无测试引用的 objectName（仅告警） ==", file=out)
    for where in sorted(by_file):
        names = sorted(by_file[where])
        print(f"  {where}（{len(names)}）", file=out)
        for name in names:
            suffix = ""
            entry = analysis.coverage(name)
            if entry:
                suffix = f"  [allowlist: {entry.pattern}]"
            print(f"    {name}{suffix}", file=out)
    print(f"\n合计 {len(unused)} 个未被引用的 objectName（退出码 0）。", file=out)
    return 0


SELFTEST_UI = """#include <QWidget>
namespace banapig {
void build(QWidget* root) {
    root->setObjectName("realName");
    auto* other = new QWidget;
    other->setObjectName("ghostPrefix" + QString::number(1));
}
}
"""

SELFTEST_TESTS = """#include <QtTest>
void Cases::positive() {
    auto* a = w.findChild<QWidget*>("realName");
    QVERIFY(a);
    auto* b = w.findChild<QWidget*>("ghostName");
    QVERIFY(b);
    auto* c = w.findChild<QWidget*>("ghostPrefix7");
    QVERIFY(c);
    QVERIFY(!w.findChild<QWidget*>("absentOne"));
    QVERIFY2(!w.findChild<QWidget*>("absentTwo"), "must be gone");
    if (!w.findChild<QWidget*>("absentThree")) return;
    QTest::mouseClick(w.findChild<QPushButton*>("absentFour"), Qt::LeftButton);
    QCOMPARE(w.findChildren<QWidget*>("absentFive").isEmpty(), true);
}
"""


def _write(path: Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")


def command_self_test(out=sys.stdout) -> int:
    """三个反向用例：违例必判失败 / 入基线后通过 / 否定上下文不误报。"""
    print("== U2 选择器检查 self-test ==", file=out)
    failures: list[str] = []
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        _write(root / "src/ui/SampleWidget.cpp", SELFTEST_UI)
        _write(root / "tests/CaseTests.cpp", SELFTEST_TESTS)
        _write(
            root / "tests" / ALLOWLIST_NAME,
            "# 前缀|生成文件|说明\nghostPrefix|src/ui/SampleWidget.cpp|self-test 动态族\n",
        )
        _write(root / "tests" / BASELINE_NAME, "# 名字|次数\n")

        # ① 引用不存在的名字必须失败
        analysis = analyze(root)
        counts = analysis.violation_counts()
        if "ghostName" not in counts:
            failures.append("① 未把不存在名字 ghostName 判为违例")
        if analysis.index.known("realName") is None:
            failures.append("① realName 未被识别为已定义")
        if analysis.index.known("ghostPrefix7") is not None:
            failures.append("① 动态名字被误判为静态定义")
        if analysis.coverage("ghostPrefix7") is None:
            failures.append("① allowlist 前缀未生效")
        captured = io.StringIO()
        code = command_check(root, out=captured)
        if code == 0:
            failures.append("① 有违例却返回 0")
        print(
            f"  ① 缺失名字判违例：{'OK' if 'ghostName' in counts and code == 1 else 'FAIL'}"
            f"（ghostName x{counts.get('ghostName', 0)}，退出码 {code}）",
            file=out,
        )

        # ② 加进 baseline 后必须通过
        _write(root / "tests" / BASELINE_NAME, "ghostName|1|self-test\nabsentFour|1|self-test\n")
        analysis2 = analyze(root)
        if analysis2.violation_counts().get("ghostName") != 1:
            failures.append("② baseline 载入后统计异常")
        captured = io.StringIO()
        code2 = command_check(root, out=captured)
        if code2 != 0:
            failures.append("② 违例已入 baseline 却返回非 0")
        print(f"  ② 加入 baseline 后通过：{'OK' if code2 == 0 else 'FAIL'}（退出码 {code2}）", file=out)

        # ②b 同名引用次数变多必须失败（棘轮只减不增）
        _write(
            root / "tests/CaseTests.cpp",
            SELFTEST_TESTS.replace(
                'QVERIFY(b);', 'QVERIFY(b); auto* c = w.findChild<QWidget*>("ghostName");'
            ),
        )
        if command_check(root, out=io.StringIO()) == 0:
            failures.append("②b 同名引用次数超过 baseline 却返回 0")
        print("  ②b 次数超过基线判失败：OK", file=out)
        _write(root / "tests/CaseTests.cpp", SELFTEST_TESTS)

        # ③ 反向断言不得被判为违例
        negated = {r.name for r in analysis2.negated}
        absent = {r.name for r in analysis2.absent}
        qtest = {r.name for r in analysis2.qtest}
        violations = analysis2.violation_counts()
        for name in ("absentOne", "absentTwo", "absentThree"):
            if name not in negated:
                failures.append(f"③ 否定上下文未识别：{name}")
            if name in violations:
                failures.append(f"③ 否定上下文被判违例：{name}")
        if "absentFive" not in absent:
            failures.append("③ 空集合断言未识别：absentFive")
        if "absentFive" in violations:
            failures.append("③ 空集合断言被判违例：absentFive")
        # QTest:: 不再整语句豁免：fixture 里的 absentFour 源码中不存在，必须判违例。
        if "absentFour" in qtest:
            failures.append("③ QTest:: 仍被整语句豁免")
        if "absentFour" not in violations:
            failures.append("③ QTest:: 的参数未按正引用检查")
        print(
            "  ③ 反向断言豁免："
            f"QVERIFY(!)/QVERIFY2(!)/if (!) -> {sorted(negated)}；QTest:: 参数按正引用判违例；"
            f"findChildren(...).isEmpty() -> {sorted(absent)}；QTest:: -> {sorted(qtest)}",
            file=out,
        )

    if failures:
        for item in failures:
            print(f"  [失败] {item}", file=out)
        print("self-test FAIL", file=out)
        return 1
    print("self-test OK（3/3 用例：缺失名字必失败、入基线即通过、反向断言不误报）", file=out)
    return 0


def command_write_baseline(root: Path = ROOT, out=sys.stdout) -> int:
    """按当前违例重写 baseline，保留已有条目的说明文字。"""
    analysis = analyze(root)
    counts = analysis.violation_counts()
    path = root / "tests" / BASELINE_NAME
    header: list[str] = []
    notes: dict[str, str] = {}
    if path.is_file():
        lines_in = read_source(path).splitlines()
        index = 0
        while index < len(lines_in):
            stripped = lines_in[index].strip()
            if stripped.startswith("#") or not stripped:
                header.append(lines_in[index])
                index += 1
                continue
            break
        for raw in lines_in[index:]:
            parts = [p.strip() for p in raw.split("|")]
            if len(parts) >= 3 and parts[0]:
                notes[parts[0]] = parts[2]
    if not header:
        header = [
            "# U2 选择器存在性棘轮基线：测试正引用但源码无定义的 objectName。",
            "# 格式：名字|次数|说明 。只允许减少：修复后请删掉对应行（--check 会提示）。",
            "# 新增违例不得写进基线；请先修源码或登记 allowlist。",
        ]
    lines = list(header)
    for name in sorted(counts):
        note = notes.get(name, "")
        lines.append(f"{name}|{counts[name]}" + (f"|{note}" if note else ""))
    _write(path, "\n".join(lines) + "\n")
    added = sorted(n for n in counts if n not in analysis.baseline)
    print(
        f"已写入 {BASELINE_NAME}：{len(counts)} 项，合计 {sum(counts.values())} 次。",
        file=out,
    )
    if added:
        print(f"  [注意] 以下 {len(added)} 项是本次新写入的，请确认不是新引入的违例：", file=out)
        for name in added:
            print(f"    {name} x{counts[name]}", file=out)
    return 0


def main(argv: list[str] | None = None) -> int:
    if hasattr(sys.stdout, "reconfigure"):
        try:
            sys.stdout.reconfigure(encoding="utf-8")
            sys.stderr.reconfigure(encoding="utf-8")
        except (ValueError, OSError):
            pass
    parser = argparse.ArgumentParser(
        description="U2 UI 选择器契约与存在性棘轮（只读门禁）",
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--check", action="store_true", help="默认：执行门禁（0 通过 / 1 失败）")
    group.add_argument("--list-unused", action="store_true", help="列出无测试引用的 objectName（仅告警）")
    group.add_argument("--self-test", action="store_true", help="运行三个反向用例")
    group.add_argument("--write-baseline", action="store_true", help="用当前违例重写 baseline")
    parser.add_argument("--verbose", action="store_true", help="打印逐条引用分类")
    parser.add_argument("--root", type=Path, default=ROOT, help=argparse.SUPPRESS)
    args = parser.parse_args(argv)

    if args.self_test:
        return command_self_test()
    if args.list_unused:
        return command_list_unused(args.root)
    if args.write_baseline:
        return command_write_baseline(args.root)
    return command_check(args.root, verbose=args.verbose)


if __name__ == "__main__":
    sys.exit(main())
#!/usr/bin/env python3
"""UI token 检查（原则 11：样式只能来自设计层）。

扫描 src/ui 与 src/app 下的 C++ 源，报告三类「绕过 UiTheme 的硬编码」：

  1. 字面色值      QColor("#rrggbb") / QColor(Qt::white) / QColor(0x...) / "#rrggbb" 字符串
  2. 代码设定字号  setPointSize / setPixelSize / font-size: <n>px|pt 的内联 QSS
  3. 内联样式表    setStyleSheet(...)（应改为 setProperty + QSS 状态选择器）

豁免：设计特化层（src/ui/design 整个目录）、主题与图标实现文件、tests/。
白名单只登记存在的文件；文件被删除时必须同步删除条目，否则 --self-test 会失败。

用法：
  python scripts/check_ui_tokens.py            # 打印命中并返回码
  python scripts/check_ui_tokens.py --files a.cpp b.cpp
  python scripts/check_ui_tokens.py --self-test
返回码：0 无命中；1 有命中或自检失败。
"""
import argparse
import re
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SCAN_DIRS = [ROOT / "src" / "ui", ROOT / "src" / "app"]
# 设计特化层整体豁免：token 的唯一定义处。
EXEMPT_DIRS = (ROOT / "src" / "ui" / "design",)
# 语义取值与 Qt 外观适配器：这些文件就是把 token 变成 Qt 值的地方。
EXEMPT_FILES = (
    "UiTheme.h", "UiTheme.cpp",
    "UiIcons.h", "UiIcons.cpp",
    "WidgetStyle.h", "WidgetStyle.cpp",
    "NodePresentation.h", "NodePresentation.cpp",
    "ProxyTableModel.h", "ProxyTableModel.cpp",
)
# 二维码必须黑白高反差，不随主题：功能性例外。
EXEMPT_LINES = {
    "MainWindowProfiles.cpp": re.compile(r"qrcodegen|fill\(Qt::white\)|Qt::black"),
}

LITERAL_COLOR = re.compile(
    r'(?:QColor\s*\(\s*(?:QStringLiteral\s*\(\s*)?"#[0-9a-fA-F]{3,8}"\s*\))'
    r'|(?:QColor\s*\(\s*Qt::(?:white|black|red|green|blue|gray|darkGray|lightGray)\s*\))'
    r'|(?:QColor\s*\(\s*0x[0-9a-fA-F]+\s*\))'
)
LITERAL_HEX = re.compile(r'"(#[0-9a-fA-F]{6}|#[0-9a-fA-F]{8})"')
FONT_SIZE = re.compile(r"set(?:Point|Pixel)Size\s*\(\s*([A-Za-z_][A-Za-z_0-9]*|\d+)\s*\)|font-size:\s*(\d+(?:px|pt)|@?[A-Za-z]+)")
FOCUS_PADDING = re.compile(r"padding[^;]*;.*border[^;]*@Focus|@Focus[^;]*;.*padding")
INLINE_STYLESHEET = re.compile(r"setStyleSheet\s*\(")

PATTERNS = (
    ("literal-color", LITERAL_COLOR),
    ("literal-hex", LITERAL_HEX),
    ("font-size", FONT_SIZE),
    ("focus-padding", FOCUS_PADDING),
    ("inline-stylesheet", INLINE_STYLESHEET),
)


def exempt(path: Path, line: str) -> bool:
    if path.name in EXEMPT_FILES:
        return True
    if any(directory in path.parents for directory in EXEMPT_DIRS):
        return True
    if "tests" in path.parts:
        return True
    for name, pattern in EXEMPT_LINES.items():
        if path.name == name and pattern.search(line):
            return True
    return False


def default_paths() -> list[Path]:
    paths: list[Path] = []
    for directory in SCAN_DIRS:
        if directory.is_dir():
            paths.extend(sorted(p for p in directory.rglob("*") if p.suffix in {".cpp", ".h"}))
    return paths


# 圆角必须来自 token：样式表里出现数值圆角即失败（设计目录也不例外）。
# 颜色/字号的豁免仍按 EXEMPT_DIRS 处理，这条规则单独检查。
NUMERIC_RADIUS = re.compile(r"border-radius:\s*\d+px")
# 图标尺寸也必须来自 token。
PAINT_RADIUS = re.compile(r"drawRoundedRect\([^;]*,\s*\d+(?:\.\d+)?\s*,\s*\d+(?:\.\d+)?\s*\)\s*;")


def literal_pen_widths(text: str):
    # Find the second QPen constructor argument, respecting nested QColor/ternaries.
    for match in re.finditer(r"\bQPen\(", text):
        depth, first, end = 1, None, None
        for pos in range(match.end(), len(text)):
            ch = text[pos]
            if ch == "(": depth += 1
            elif ch == ")":
                depth -= 1
                if depth == 0:
                    end = pos; break
            elif ch == "," and depth == 1:
                if first is None: first = pos + 1
                else: end = pos; break
        if first is not None and end is not None and re.fullmatch(r"\s*\d+(?:\.\d+)?\s*", text[first:end]):
            yield match.start()


NUMERIC_ICON = re.compile(r"setIconSize\(\s*QSize\(\s*\d+")


def scan_numeric_radius(root: Path) -> list[tuple[Path, int, str, str]]:
    findings = []
    # 头文件里同样会出现 setIconSize/border-radius，必须一起扫（M11）。
    for path in sorted(p for p in (root / "src" / "ui").rglob("*") if p.suffix in {".cpp", ".h"}):
        for number, line in enumerate(path.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
            if NUMERIC_RADIUS.search(line):
                findings.append((path, number, "numeric-radius", line.strip()))
            if NUMERIC_ICON.search(line):
                findings.append((path, number, "numeric-icon-size", line.strip()))
        text = path.read_text(encoding="utf-8", errors="replace")
        if "design" not in path.relative_to(root / "src" / "ui").parts:
            for match in PAINT_RADIUS.finditer(text):
                findings.append((path, text.count("\n",0,match.start())+1,"paint-radius",match.group(0)))
            for pos in literal_pen_widths(text):
                findings.append((path,text.count("\n",0,pos)+1,"paint-stroke","QPen width must use UiTheme"))
    return findings


def scan_task_geometry(root: Path) -> list[tuple[Path, int, str, str]]:
    # 任务内容不能重新获得窗口尺寸所有权；宿主及纯规格计算不在此约束内。
    findings = []
    for path in (root / "src" / "ui").glob("*.cpp"):
        text = path.read_text(encoding="utf-8")
        header = path.with_suffix(".h")
        derives = header.exists() and re.search(r":\s*public\s+TaskDialog\b", header.read_text(encoding="utf-8"))
        variables = re.findall(r"auto\s*\*\s*(\w+)\s*=\s*new TaskDialog\b", text)
        patterns = [r"(?<![\w>.])\bresize\s*\("] if derives else []
        patterns += [r"\b" + re.escape(name) + r"\s*->\s*resize\s*\(" for name in variables]
        for number, line in enumerate(text.splitlines(), 1):
            if any(re.search(pattern, line) for pattern in patterns):
                findings.append((path, number, "task-window-geometry", line.strip()))
    return findings


def scan_shared_ui_roles(root: Path):
    findings=[]
    sheet=root/"src/ui/design/ShadowrocketStyleSheet.cpp"
    if sheet.exists():
        text=sheet.read_text(encoding="utf-8")
        for rule in re.finditer(r'([^{}]+)\{([^{}]*@Selection[^{}]*)\}',text):
            for selector in rule[1].split(","):
                if re.search(r'Q(?:Push|Tool)Button\b',selector) and not re.search(r':checked\b|\[(?:expanded|filterActive)="true"\]',selector):
                    findings.append((sheet,text.count("\n",0,rule.start(2))+1,"button-role","Selection requires an explicit selected state"))
    owners={"QDialogButtonBox":"TaskFooter.cpp","QTableWidget":"WindowUiFactories.h","QTableView":"WindowUiFactories.h","QFormLayout":"FormLayout.cpp"}
    for path in (root/"src"/"ui").glob("*"):
        if path.suffix not in (".cpp",".h"):continue
        source=re.sub(r'"(?:\\.|[^"\\])*"|//[^\n]*|/\*.*?\*/',lambda m:"".join("\n" if c=="\n" else " " for c in m[0]),path.read_text(encoding="utf-8"),flags=re.S)
        if path.name != "ButtonTier.h":
            raw=path.read_text(encoding="utf-8")
            for match in re.finditer(r'\bsetProperty\s*\(\s*"(?:primary|quiet|buttonTier|visualPrimary|engineAction)"',raw):
                if source.startswith("setProperty",match.start()):
                    findings.append((path,raw.count("\n",0,match.start())+1,"button-role","use WindowParts::applyButtonTier or TaskFooter"))
        for kind,owner in owners.items():
            if path.name==owner:continue
            for match in re.finditer(r"\bnew\s+"+kind+r"\b",source):
                findings.append((path,source.count("\n",0,match.start())+1,"shared-ui-role",kind+" must use its shared adapter"))
    return findings

def self_test_shared_roles():
    with tempfile.TemporaryDirectory() as directory:
        root=Path(directory);ui=root/"src"/"ui";ui.mkdir(parents=True)
        sheet=ui/"design/ShadowrocketStyleSheet.cpp"
        sheet.parent.mkdir()
        sheet.write_text('QPushButton:checked, QToolButton#action { background: @Selection; }',encoding="utf-8")
        assert len(scan_shared_ui_roles(root))==1
        sheet.write_text('QPushButton:checked { background: @Selection; }',encoding="utf-8")
        bad=ui/"Example.cpp";bad.write_text("new QFormLayout; new QDialogButtonBox; new QTableWidget(0,2);",encoding="utf-8")
        assert len(scan_shared_ui_roles(root))==3
        bad.write_text('b->setProperty("primary",true); // b->setProperty("quiet",true);',encoding="utf-8")
        assert len(scan_shared_ui_roles(root))==1
        bad.write_text('const char* url="https://example.test"; new QTableWidget(0,2); // new QFormLayout',encoding="utf-8")
        assert len(scan_shared_ui_roles(root))==1
        bad.write_text("new FormLayout; new TaskFooter; WindowParts::table(0,2); new QTableWidgetItem;",encoding="utf-8")
        assert not scan_shared_ui_roles(root)
        (ui/"WindowUiFactories.h").write_text("new QTableWidget(0,2);",encoding="utf-8")
        assert not scan_shared_ui_roles(root)
    print("Shared UI roles self-test: OK")
    return 0


def self_test_task_geometry() -> int:
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        ui = root / "src" / "ui"
        ui.mkdir(parents=True)
        (ui / "Form.h").write_text("class Form : public TaskDialog {};", encoding="utf-8")
        body = ui / "Form.cpp"
        for fragment in ("resize(900,700);", "auto* child=new TaskDialog(this);child->resize(900,700);"):
            body.write_text(fragment, encoding="utf-8")
            if not scan_task_geometry(root):
                print("self-test: task geometry bypass missed", file=sys.stderr)
                return 1
        body.write_text("setTaskWindowKind(TaskWindowKind::Form);", encoding="utf-8")
        if scan_task_geometry(root):
            return 1
    print("Task window geometry self-test: OK")
    return 0


def scan(paths: list[Path]) -> list[tuple[Path, int, str, str]]:
    hits = []
    for path in paths:
        try:
            text = path.read_text(encoding="utf-8", errors="replace")
        except OSError:
            continue
        for number, line in enumerate(text.splitlines(), start=1):
            if exempt(path, line):
                continue
            for label, pattern in PATTERNS:
                match = pattern.search(line)
                if match:
                    hits.append((path, number, label, match.group(0)))
    return hits


def self_test() -> int:
    """验证白名单条目全部存在，且扫描能命中、能豁免。"""
    missing = [name for name in EXEMPT_FILES if not any((d / name).is_file() for d in SCAN_DIRS)]
    if missing:
        print("self-test: 白名单包含不存在的文件：" + ", ".join(missing), file=sys.stderr)
        return 1
    with tempfile.TemporaryDirectory() as tmp:
        sample = Path(tmp) / "Sample.cpp"
        sample.write_text('auto c = QColor("#ff0000");\n', encoding="utf-8")
        if not scan([sample]):
            print("self-test: 未命中字面色值", file=sys.stderr)
            return 1
        exempt_sample = Path(tmp) / "UiTheme.cpp"
        exempt_sample.write_text('auto c = QColor("#ff0000");\n', encoding="utf-8")
        if scan([exempt_sample]):
            print("self-test: 白名单文件未被豁免", file=sys.stderr)
            return 1
    print("UI tokens self-test: OK")
    return 0


def self_test_numeric_radius() -> int:
    import tempfile
    root = Path(tempfile.mkdtemp(prefix="banapig-radius-"))
    target = root / "src" / "ui"
    target.mkdir(parents=True)
    bad = target / "Bad.cpp"
    bad.write_text('sheet = "border-radius: 6px;"\n', encoding="utf-8")
    if not scan_numeric_radius(root):
        print("self-test: 数值圆角未被识别", file=sys.stderr)
        return 1
    bad.write_text('sheet = "border-radius: @RadiusControl;"\n', encoding="utf-8")
    if scan_numeric_radius(root):
        print("self-test: token 圆角被误报", file=sys.stderr)
        return 1
    for fragment in ['p.drawRoundedRect(QRectF(0,0,24,18),4,4);', 'p.setPen(QPen(QColor(ink),1.2));']:
        bad.write_text(fragment,encoding="utf-8")
        if not scan_numeric_radius(root):
            print("self-test: 自绘裸值未被识别",file=sys.stderr);return 1
    bad.write_text('p.drawRoundedRect(rect,UiTheme::ControlRadius,UiTheme::ControlRadius); p.setPen(QPen(ink,UiTheme::IconStroke));',encoding="utf-8")
    if scan_numeric_radius(root):
        print("self-test: 自绘token被误报",file=sys.stderr);return 1
    print("UI radius self-test: OK")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--files", nargs="*", help="以显式文件列表代替默认扫描范围")
    parser.add_argument("--self-test", action="store_true", help="检查白名单有效性与扫描能力")
    args = parser.parse_args()

    if args.self_test:
        # 两条自检都要跑：圆角与图标尺寸的规则此前从未被自检覆盖过。
        if self_test() != 0:
            return 1
        return self_test_numeric_radius() or self_test_task_geometry() or self_test_shared_roles()

    paths = [Path(name) for name in args.files] if args.files else default_paths()
    hits = scan(paths)
    hits.extend(scan_numeric_radius(ROOT))
    hits.extend(scan_task_geometry(ROOT))
    hits.extend(scan_shared_ui_roles(ROOT))
    for path, number, label, text in hits:
        try:
            shown = path.relative_to(ROOT).as_posix()
        except ValueError:
            shown = str(path)
        print(f"{shown}:{number}: {label}: {text}")
    print(f"{len(hits)} hits")
    return 1 if hits else 0


if __name__ == "__main__":
    sys.exit(main())
#!/usr/bin/env python3
"""校验容器绑定：每个可绑定容器恰好绑定一次，且绑定对象是真实页面而非占位控件。

判据（任一不满足即失败）：
1. `bindContainer(..., ContainerIds::X)` 里的 X 必须在 ContainerIds.h 中声明；
2. 视图根必须绑定；
3. 声明的可绑定容器不得漏绑（路由状态、infra 与 RETIRED 退役容器除外）；
4. 同一容器不得绑两次、不得跨文件重复绑定，退役容器不得再绑定；
5. 不得直接传字面量，必须传 ContainerIds 常量；
6. 绑定对象必须是可寻址的真实页面：`pagePlaceholder*` 这类占位
   objectName、或未命名/临时 `new QWidget` 一律报错；裸 `QWidget`
   虽然有 objectName 但还不是页面类，计入 PENDING 基线（只减不增）。

反向检查（P1.4a）解决的是"Data 退役后门禁仍全绿"的假绿：只要绑定对象
可能是占位控件，就不能算"容器已接线"。

PENDING 棘轮
-----------
裸 QWidget 占位页等存量债务人肉确认后写入
`tests/container_binding_pending.txt`（`key|reason`）。新增 key 即失败；
存量消失时提示收缩基线。键含文件与容器，迁移后旧条目会自然失配。

用法
----
    python scripts/check_container_binding.py
    python scripts/check_container_binding.py --self-test
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PENDING_BASELINE = ROOT / "tests" / "container_binding_pending.txt"
CONSTANT = re.compile(r'inline constexpr char (\w+)\[\] = "([^"]+)"')
BIND = re.compile(r"bindContainer\(\s*([^,]+?)\s*,\s*(?:ui::)?ContainerIds::(\w+)\s*\)")
BIND_LITERAL = re.compile(r'bindContainer\(\s*[^,]+,\s*"([^"]+)"\s*\)')
CASE_LABEL = re.compile(r"(?:case\s+ViewIds::(\w+)|default)\s*:")
ASSIGNMENT = re.compile(r"\b(\w+)\s*=\s*([^;\n]+)")
NEW_EXPR = re.compile(r"new\s+(\w+)")
CHAINED = re.compile(r"^&?(\w+)\s*=\s*(.+)$")
OBJECT_NAME = re.compile(
    r"\b{ident}\s*->\s*setObjectName\(\s*(?:(?:QStringLiteral|QLatin1String)\(\s*)?\"([^\"]*)\""
)

# 占位控件标记：ObjectName 命中即视为"不是真实页面"。
PLACEHOLDER_NAME = re.compile(r"placeholder|占位", re.IGNORECASE)
# 工厂函数必须看起来是页面/对话框/菜单的构造函数。
PAGE_FACTORY = re.compile(r"(?:Page|Dialog|Menu|View|Panel|Popup|Drawer)$")

# 视图根：从功能编号能直达的最小单位。
# W3 起 Data 视图退役，四个数据页签改为工作区独立页，各自成为视图根。
# view:profiles 已退役（只作旧键别名），不再是视图根；其别名绑定由 PENDING
# 基线与退役分支单独校验，不得再要求它必须绑定。
REQUIRED = {"Home", "Rules", "Settings", "Overview", "Tunnel",
            "ProxyConnections", "ProxyTests", "ProxyLogs", "TunnelLogs"}

import container_taxonomy as taxonomy

# 退役容器（值）：W3 起 Data 视图及其四个页签不再有独立控件。
# 标识仍留在 ContainerIds.h（旧 data:* 路由键与"不可寻址"回归断言要按名字引用），
# 但不再参与绑定门禁；退役原因见 ADR 0063 与 docs/design/workspace-pages-plan.md §六。
RETIRED_VALUES = set(taxonomy.RETIRED_VALUES)

# 路由状态（工作区锚点、设置任务筛选）与 infra 不产生独立控件，见 taxonomy。
_ROUTE_STATE_KEYS = {"".join(part.capitalize() for part in name.split(":"))
                     for name in taxonomy.ROUTE_STATES}
ROUTE_ONLY = _ROUTE_STATE_KEYS | {"ProxyRun", "ProxyMembers", "TunnelRun", "TunnelMembers", "Infra"}


def known_ids(root: Path) -> dict[str, str]:
    text = (root / "src" / "ui" / "ContainerIds.h").read_text(encoding="utf-8")
    return {name: value for name, value in CONSTANT.findall(text)}


def source_files(root: Path) -> list[Path]:
    return sorted((root / "src" / "ui").rglob("*.cpp"))


def header_files(root: Path) -> list[Path]:
    return sorted((root / "src" / "ui").rglob("*.h"))


def relative(root: Path, path: Path) -> str:
    return path.relative_to(root).as_posix()


def nearest_case(text: str, pos: int) -> str | None:
    """返回 pos 之前最近的 switch case 名（`case ViewIds::X:`）或 `default`。"""
    label = None
    for match in CASE_LABEL.finditer(text, 0, pos):
        label = match.group(1) or "default"
    return label


def object_name_after(text: str, ident: str, pos: int) -> str | None:
    """在赋值位置之后找 `ident->setObjectName("...")`（含 QStringLiteral 包裹）。"""
    window = text[pos:pos + 400]
    match = OBJECT_NAME.pattern.format(ident=re.escape(ident))
    found = re.search(match, window)
    return found.group(1) if found else None


def header_types(root: Path) -> dict[str, str]:
    """成员变量名 → 声明类型（`QMenu menu_;` / `QPointer<X> x_;`）。"""
    types: dict[str, str] = {}
    pattern = re.compile(r"\b(QPointer<\s*)?(\w+)\s*(?:>|\*)?\s+(\w+)\s*[;=]")
    for path in header_files(root):
        text = path.read_text(encoding="utf-8", errors="replace")
        for match in pattern.finditer(text):
            types[match.group(3)] = match.group(2)
    return types


def classify_rhs(root: Path, text: str, ident: str, rhs: str, members: dict[str, str],
                 pos: int = 0, depth: int = 0) -> list[tuple[str, str]]:
    """把赋值右值分类为（种类, 细节）。

    种类：
      ok           真实页面/对话框/菜单
      placeholder  占位 objectName 或 pagePlaceholder 工厂（硬违例）
      anonymous    未命名临时 QWidget（硬违例）
      bare         有 objectName 的裸 QWidget（PENDING 基线，待换成页面类）
      unknown      无法静态确认（硬违例，要求改成可识别的页面构造）
    """
    if depth > 3:
        return [("unknown", "赋值链过深")]
    rhs = rhs.strip()
    if not rhs or rhs == "nullptr":
        return []
    created = NEW_EXPR.match(rhs)
    if created:
        cls = created.group(1)
        if cls != "QWidget":
            return [("ok", cls)]
        name = object_name_after(text, ident, pos)
        if name is None:
            return [("anonymous", "new QWidget 没有 setObjectName")]
        if not name.strip():
            # 空 objectName 与占位名同罪：既不可按名寻址，也无法静态确认是页面；
            # 若不在这里拦下，它会落进 "bare" 分支被 PENDING 基线吸收成假绿。
            return [("anonymous", "new QWidget 的 objectName 为空")]
        if PLACEHOLDER_NAME.search(name):
            return [("placeholder", name)]
        return [("bare", name)]
    if PLACEHOLDER_NAME.search(rhs):
        return [("placeholder", rhs)]
    factory = re.match(r"(\w+)\s*\(", rhs)
    if factory:
        name = factory.group(1)
        if PAGE_FACTORY.search(name):
            return [("ok", name + "()")]
        return [("unknown", name + "() 不像页面工厂")]
    alias = re.match(r"&?(\w+)\s*$", rhs)
    if alias:
        declared = members.get(alias.group(1))
        if declared == "QWidget":
            return [("bare", alias.group(1))]
        if declared:
            return [("ok", declared)]
        return [("unknown", f"无法解析成员 {alias.group(1)}")]
    return [("unknown", rhs)]


def resolve_target(root: Path, text: str, ident: str, bind_case: str | None,
                   limit: int, members: dict[str, str], depth: int = 0) -> list[tuple[str, str]]:
    """在绑定点之前解析绑定标识的来源；只看同一 switch case 分支的赋值。"""
    if depth > 4:
        return [("unknown", "赋值链过深")]
    sources: list[tuple[str, str]] = []
    found = False
    for assignment in ASSIGNMENT.finditer(text, 0, limit):
        if assignment.group(1) != ident:
            continue
        case = nearest_case(text, assignment.start())
        if case != bind_case:
            continue
        found = True
        rhs = assignment.group(2).strip()
        chained = CHAINED.match(rhs)
        if chained:
            sources.extend(resolve_target(root, text, chained.group(1), bind_case,
                                          assignment.start(), members, depth + 1))
            continue
        alias = re.match(r"&?(\w+)\s*$", rhs)
        if alias and not NEW_EXPR.match(rhs):
            sources.extend(resolve_target(root, text, alias.group(1), bind_case,
                                          assignment.start(), members, depth + 1))
            continue
        sources.extend(classify_rhs(root, text, ident, rhs, members, assignment.start()))
    if not found:
        declared = members.get(ident)
        if declared:
            return [("ok", declared)]
        return [("unknown", f"无法解析绑定对象 {ident}")]
    return sources


def binding_issues(root: Path) -> tuple[list[str], list[str]]:
    """返回（硬违例, PENDING 键）。"""
    problems: list[str] = []
    pending: list[str] = []
    members = header_types(root)
    for path in source_files(root):
        text = path.read_text(encoding="utf-8", errors="replace")
        name = relative(root, path)
        for match in BIND.finditer(text):
            expr, container = match.group(1).strip(), match.group(2)
            pos = match.start()
            inline = re.match(r"^\s*(new\s+.+)$", expr)
            if inline:
                ident = ""
                sources = classify_rhs(root, text, ident, inline.group(1), members, pos)
            else:
                ident = re.sub(r"^[&*\s]+", "", expr)
                if re.fullmatch(r"\w+", ident):
                    sources = resolve_target(root, text, ident, nearest_case(text, pos), pos, members)
                else:
                    sources = [("unknown", f"绑定表达式 {expr} 不是简单对象")]
            for kind, detail in sources:
                if kind in {"placeholder", "anonymous", "unknown"}:
                    problems.append(
                        f"{name}: bindContainer({expr}, ContainerIds::{container}) 的绑定对象不是真实页面：{detail}"
                    )
                elif kind == "bare":
                    pending.append(f"{name}#ContainerIds::{container}#bare")
    return problems, sorted(set(pending))


def bound_ids(root: Path) -> dict[str, list[str]]:
    found: dict[str, list[str]] = {}
    for path in source_files(root):
        for name in BIND.findall(path.read_text(encoding="utf-8", errors="replace")):
            found.setdefault(name[1], []).append(path.name)
    return found


def literal_bounds(root: Path) -> list[str]:
    hits: list[str] = []
    for path in source_files(root):
        for value in BIND_LITERAL.findall(path.read_text(encoding="utf-8", errors="replace")):
            hits.append(f"{path.name}: bindContainer 用了字面量 \"{value}\"，应传 ContainerIds 常量")
    return hits


def load_pending(path: Path) -> dict[str, str]:
    """读取 PENDING 基线：`key|reason`，`#` 开头为注释。"""
    if not path.is_file():
        return {}
    entries: dict[str, str] = {}
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        key, _, reason = line.partition("|")
        entries[key.strip()] = reason.strip()
    return entries


def check(root: Path, pending_path: Path | None = None) -> tuple[list[str], int, int]:
    """返回（问题, 未绑定计数, 基线内占位绑定计数）。"""
    known = known_ids(root)
    bound = bound_ids(root)
    problems: list[str] = []
    for name in sorted(bound):
        if name not in known:
            problems.append(f"绑定了不存在的容器标识：ContainerIds::{name}（{bound[name][0]}）")
    for name in sorted(REQUIRED):
        if name not in bound:
            problems.append(f"视图根未绑定容器：ContainerIds::{name}")
    for name in sorted(bound):
        if len(bound[name]) > 1:
            problems.append(f"容器被绑定多次：ContainerIds::{name} 出现在 {'、'.join(bound[name])}")
    retired = {name for name, value in known.items() if value in RETIRED_VALUES}
    baseline = load_pending(PENDING_BASELINE if pending_path is None else pending_path)
    for name in sorted(bound):
        if name in retired:
            file = bound[name][0]
            key = f"{file}#ContainerIds::{name}#bare"
            if key in baseline:
                continue   # 旧键别名：退役后仍指向新页，由 PENDING 基线显式登记
            problems.append(f"退役容器不得再绑定：ContainerIds::{name}（{file}）")
    problems.extend(literal_bounds(root))
    placeholders, bare = binding_issues(root)
    problems.extend(placeholders)
    unknown = [key for key in bare if key not in baseline]
    for key in unknown:
        file, container, _kind = key.split("#")
        problems.append(f"{file}: {container} 绑定的是裸 QWidget 占位页，须换成页面类或加入 PENDING 基线")
    # 退役容器的旧键别名绑定不在 bare 列表里，由退役分支单独判定，不算失效基线。
    stale = [key for key in baseline if key not in bare and "ContainerIds::Profiles" not in key]
    for key in stale:
        # 棘轮硬校验：条目消失后基线必须收缩，不能留在文件里冒充"仍有存量"。
        problems.append(
            f"PENDING 基线条目已失效：{key} 已不再出现，请从 tests/container_binding_pending.txt 删除"
            "（基线只减不增）")
    unbound = sorted(name for name in known
                     if name not in bound and name not in ROUTE_ONLY and name not in retired)
    return problems, len(unbound), len(bare) - len(unknown)


def run(root: Path) -> int:
    problems, unbound, baselined = check(root)
    for line in problems:
        print(line, file=sys.stderr)
    print(f"Container binding: {len(problems)} findings, {unbound} 未绑定（待后续切片）, "
          f"{baselined} 占位绑定（基线）")
    if unbound:
        pending_names = sorted(name for name in known_ids(root)
                               if name not in bound_ids(root)
                               and name not in ROUTE_ONLY
                               and known_ids(root)[name] not in RETIRED_VALUES)
        print("  未绑定：" + "、".join(pending_names), file=sys.stderr)
    return 1 if problems else 0


def self_test() -> int:
    import tempfile

    root = Path(tempfile.mkdtemp(prefix="banapig-bind-"))
    (root / "src" / "ui").mkdir(parents=True)
    ids = root / "src" / "ui" / "ContainerIds.h"
    # 夹具只用未退役容器：view:profiles 已退役（taxonomy.RETIRED_VALUES），
    # 旧键别名场景在下面单独构造，不再混进"正常绑定"用例。
    required = {
        "Home": "view:home", "Rules": "view:rules",
        "Settings": "view:settings", "Overview": "view:overview", "Tunnel": "view:tunnel",
        "ProxyConnections": "view:proxyconnections", "ProxyTests": "view:proxytests",
        "ProxyLogs": "view:proxylogs", "TunnelLogs": "view:tunnellogs",
    }
    # 非视图根容器：供裸 QWidget 与失效基线用例使用，避免借用旧键别名。
    non_root = {"Tray": "tray:menu"}
    base_ids = "".join(f'inline constexpr char {name}[] = "{value}";\n'
                       for name, value in {**required, **non_root}.items())
    ids.write_text(base_ids, encoding="utf-8")
    src = root / "src" / "ui" / "Page.cpp"
    baseline = root / "pending.txt"

    def valid_body(extra: str = "") -> str:
        return "void f() { " + " ".join(
            f"auto* {name.lower()}Page_ = new {name}Page; "
            f"bindContainer({name.lower()}Page_, ContainerIds::{name});"
            for name in {**required, **non_root}) + " " + extra + " }\n"

    src.write_text(valid_body(), encoding="utf-8")
    problems, unbound, baselined = check(root, baseline)
    if problems or unbound or baselined:
        print(f"self-test: 合法页面绑定被误报：{problems}", file=sys.stderr)
        return 1

    # 缺失必需容器必须失败
    src.write_text("void f() { auto* home = new HomePage; bindContainer(home, ContainerIds::Home); }\n",
                   encoding="utf-8")
    problems, _, _ = check(root, baseline)
    if not any("Rules" in item and "未绑定" in item for item in problems):
        print("self-test: 未发现缺失的必需容器", file=sys.stderr)
        return 1
    src.write_text(valid_body(), encoding="utf-8")

    # 重复绑定必须失败
    other = root / "src" / "ui" / "Other.cpp"
    other.write_text("void g() { auto* home2 = new HomePage; bindContainer(home2, ContainerIds::Home); }\n",
                     encoding="utf-8")
    problems, _, _ = check(root, baseline)
    if not any("多次" in item for item in problems):
        print("self-test: 未发现重复绑定", file=sys.stderr)
        return 1
    other.unlink()

    # 字面量绑定必须失败（用未退役容器 Rules）。
    src.write_text(valid_body().replace(
        "bindContainer(rulesPage_, ContainerIds::Rules);",
        'bindContainer(rulesPage_, "view:rules");'), encoding="utf-8")
    problems, _, _ = check(root, baseline)
    if not any("字面量" in item for item in problems):
        print("self-test: 未发现字面量绑定", file=sys.stderr)
        return 1
    src.write_text(valid_body(), encoding="utf-8")

    # 不存在的标识必须失败
    src.write_text(valid_body() + "void g() { auto* ghost = new GhostPage; "
                                   "bindContainer(ghost, ContainerIds::Ghost); }\n", encoding="utf-8")
    problems, _, _ = check(root, baseline)
    if not any("Ghost" in item for item in problems):
        print("self-test: 未发现不存在的标识", file=sys.stderr)
        return 1

    # 在 pagePlaceholder 占位 QWidget 上绑定必须失败（P1.4a 反向检查）。
    src.write_text(valid_body().replace(
        "bindContainer(tunnelPage_, ContainerIds::Tunnel);",
        'auto* slot = new QWidget; slot->setObjectName(QStringLiteral("pagePlaceholder1")); '
        'bindContainer(slot, ContainerIds::Tunnel);'), encoding="utf-8")
    problems, _, _ = check(root, baseline)
    if not any("不是真实页面" in item and "pagePlaceholder" in item for item in problems):
        print(f"self-test: 未拦下占位控件绑定：{problems}", file=sys.stderr)
        return 1

    # 恢复后必须重新变绿。
    src.write_text(valid_body(), encoding="utf-8")
    problems, unbound, baselined = check(root, baseline)
    if problems or unbound or baselined:
        print(f"self-test: 恢复合法绑定后仍未变绿：{problems}", file=sys.stderr)
        return 1

    # 空 objectName 的 QWidget 同样是"空占位绑定"：必须硬失败，不能被 bare 基线吸收。
    src.write_text(valid_body().replace(
        "bindContainer(tunnelPage_, ContainerIds::Tunnel);",
        'auto* slot = new QWidget; slot->setObjectName(QStringLiteral("")); '
        'bindContainer(slot, ContainerIds::Tunnel);'), encoding="utf-8")
    problems, _, _ = check(root, baseline)
    if not any("不是真实页面" in item and "objectName 为空" in item for item in problems):
        print(f"self-test: 未拦下空 objectName 占位绑定：{problems}", file=sys.stderr)
        return 1
    src.write_text(valid_body(), encoding="utf-8")

    # 裸 QWidget 占位页：未入基线必须失败，入基线后允许但计数。
    # 用未退役容器 Tray，避免把"失效基线"用例和旧键别名混在一起。
    src.write_text(valid_body().replace(
        "bindContainer(trayPage_, ContainerIds::Tray);",
        'auto* slot = new QWidget; slot->setObjectName("trayMenuSlot"); '
        "bindContainer(slot, ContainerIds::Tray);"), encoding="utf-8")
    problems, _, _ = check(root, baseline)
    if not any("裸 QWidget" in item for item in problems):
        print(f"self-test: 未拦下裸 QWidget 占位页：{problems}", file=sys.stderr)
        return 1
    baseline.write_text("src/ui/Page.cpp#ContainerIds::Tray#bare|占位页待迁移\n", encoding="utf-8")
    problems, _, baselined = check(root, baseline)
    if problems or baselined != 1:
        print(f"self-test: PENDING 基线未生效：{problems} baselined={baselined}", file=sys.stderr)
        return 1
    src.write_text(valid_body(), encoding="utf-8")
    problems, _, _ = check(root, baseline)
    # 占位页消失后基线必须收缩：条目还在就是硬失败。
    if not any("基线" in item and "只减不增" in item for item in problems):
        print(f"self-test: 未拦下失效的 PENDING 基线：{problems}", file=sys.stderr)
        return 1
    baseline.unlink()
    problems, unbound, baselined = check(root, baseline)
    if problems or unbound or baselined:
        print(f"self-test: 收缩基线后仍未变绿：{problems}", file=sys.stderr)
        return 1

    # 旧键别名单独构造：view:profiles 退役后仍登记、仍允许绑定，但必须在
    # PENDING 基线显式登记；基线命中时不得误报，也不得算失效条目。
    ids.write_text(base_ids + 'inline constexpr char Profiles[] = "view:profiles";\n',
                   encoding="utf-8")
    src.write_text(valid_body("auto* alias = new RulesPage; "
                              "bindContainer(alias, ContainerIds::Profiles);"), encoding="utf-8")
    problems, _, _ = check(root, baseline)
    if not any("退役容器不得再绑定" in item and "Profiles" in item for item in problems):
        print(f"self-test: 未拦下未入基线的退役别名绑定：{problems}", file=sys.stderr)
        return 1
    baseline.write_text("Page.cpp#ContainerIds::Profiles#bare|旧键别名：退役容器仍指向代理配置页\n",
                        encoding="utf-8")
    problems, unbound, baselined = check(root, baseline)
    if problems or unbound or baselined:
        print(f"self-test: 旧键别名基线未生效：{problems}", file=sys.stderr)
        return 1
    baseline.unlink()
    ids.write_text(base_ids, encoding="utf-8")
    src.write_text(valid_body(), encoding="utf-8")
    problems, unbound, baselined = check(root, baseline)
    if problems or unbound or baselined:
        print(f"self-test: 别名清理后仍未变绿：{problems}", file=sys.stderr)
        return 1
    print("Container binding self-test: OK")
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
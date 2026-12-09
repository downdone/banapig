#!/usr/bin/env python3
"""校验界面状态矩阵的完整性，并核对选择器确实属于该容器。

判据：
1. 每个可绑定容器在矩阵里恰有一行（容器清单来自 ContainerIds.h 与绑定门禁）；
   同一容器出现两行即失败——重复行会让"以哪行为准"退化成解析顺序。
2. 每行十格齐全，取值只能是 `impl:<选择器>` 或 `N/A:<理由>`。
3. `impl:` 的选择器必须在 `src/ui` 里真实存在（`setObjectName("...")` / 辅助函数转发的字面量）。
4. **选择器必须定义在该容器所属页面的文件里**：只在别的页面出现的同名字面量
   不算数——这正是 Data 退役后"矩阵仍写着旧页标记、门禁却全绿"的假绿来源。
5. **永久隐藏的控件不算可见状态**：直接 `setObjectName` 的控件若在所属文件里
   只有 `hide()` 而没有 `show()`/`setVisible(...)`，判为"存在但控件永久隐藏"。
6. `N/A:待评审` 计入待办并输出计数；待办数只许下降（数值棘轮）。
7. 判据 4/5 产生的存量问题登记在 `tests/ui_state_selector_baseline.txt`
   （PENDING 棘轮：新增即失败，迁移后删除条目）。

用法
----
    python scripts/check_ui_states.py
    python scripts/check_ui_states.py --self-test
    python scripts/check_ui_states.py --write-baseline          # 待评审计数
    python scripts/check_ui_states.py --write-selector-baseline # 存量归属/隐藏问题
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MATRIX = ROOT / "docs" / "design" / "ui-state-matrix.md"
PENDING_BASELINE = ROOT / "tests" / "ui_state_pending.txt"
SELECTOR_BASELINE = ROOT / "tests" / "ui_state_selector_baseline.txt"

STATES = [
    "empty-none", "empty-filter", "loading", "content", "failed",
    "cancelled", "unavailable", "stale", "dirty", "disabled",
]
import container_taxonomy as taxonomy

# 矩阵的行 = 可绑定控件 + 设置任务（屏幕上的一屏）；工作区 Run/Members 是同一视图锚点，不单独成行。
CONTAINERS = taxonomy.SCREEN_ROWS
ROW = re.compile(r"^\|\s*`([^`]+)`\s*\|(.*)\|\s*$")
OBJECT_NAME = re.compile(r'setObjectName\(\s*"([^"]+)"')
LITERAL = re.compile(r'"([A-Za-z][\w:-]*)"')
# 直接命名的控件：`var->setObjectName("x")`（含 QStringLiteral/QLatin1String 包裹）。
DIRECT_NAME = re.compile(
    r"\b(\w+)\s*->\s*setObjectName\(\s*(?:(?:QStringLiteral|QLatin1String)\(\s*)?\"([^\"]+)\""
)
# 可见性调用：`x->show()` / `x->setVisible(...)` / `findChild("x")->setVisible(...)`。
VISIBILITY_CALL = re.compile(r"(?:->|\.)(?:show|setVisible|setHidden)\s*\(")

# 容器 → 页面实现文件（selector 归属的唯一判据）。新增容器必须在这里登记归属，
# 否则门禁报"未声明所属页面"，避免又回到"任意字面量都算"的假绿。
PAGE_SOURCES: dict[str, list[str]] = {
    "view:home": ["src/ui/MainWindowHome.cpp", "src/ui/MainWindowProxy.cpp", "src/ui/MainWindow.cpp", "src/ui/MainWindowState.cpp"],
    "view:overview": ["src/ui/MainWindowOverview.cpp", "src/ui/OverviewTrafficPanel.cpp"],
    "view:profiles": ["src/ui/MainWindowProfiles.cpp", "src/ui/MainWindowProfileActions.cpp",
                      "src/ui/MainWindowProfileImport.cpp"],
    "view:rules": ["src/ui/MainWindowData.cpp", "src/ui/MainWindowRulesState.cpp", "src/ui/MainWindowState.cpp",
                   "src/ui/RuleOverlayDialog.cpp"],
    "view:settings": ["src/ui/MainWindowSettings.cpp"],
    "view:tunnel": ["src/ui/MainWindowWireGuard.cpp"],
    "view:proxyprofiles": ["src/ui/ProxyProfilesPage.cpp"],
    "view:proxyconnections": ["src/ui/ProxyConnectionsPage.cpp"],
    "view:proxytests": ["src/ui/ProxyTestsPage.cpp", "src/ui/WebsiteTestsPage.cpp"],
    "view:proxylogs": ["src/ui/ProxyLogsPage.cpp", "src/ui/LogPanel.cpp"],
    "view:tunnelpeers": ["src/ui/MainWindow.cpp"],
    "view:tunnelprofiles": ["src/ui/TunnelProfilesPage.cpp"],
    "view:tunnellogs": ["src/ui/TunnelLogsPage.cpp", "src/ui/LogPanel.cpp"],
    "settings:dns": ["src/ui/SettingsDnsSection.cpp"],
    "settings:startup": ["src/ui/MainWindowSettings.cpp"],
    "settings:network": ["src/ui/MainWindowSettings.cpp"],
    "settings:engine": ["src/ui/MainWindowSettings.cpp"],
    "settings:tools": ["src/ui/MainWindowSettings.cpp"],
    "settings:backup": ["src/ui/MainWindowSettings.cpp", "src/ui/LocalBackupDialog.cpp",
                        "src/ui/RemoteBackupDialog.cpp", "src/ui/BackupDialog.cpp", "src/ui/BackupPlanEditor.cpp", "src/ui/SettingsBackupSection.cpp"],
    "settings:tun": ["src/ui/MainWindowSettings.cpp", "src/ui/TunDialog.cpp", "src/ui/PrivilegeServicePanel.cpp"],
    "settings:network-service": ["src/ui/MainWindowSettings.cpp", "src/ui/PrivilegeServicePanel.cpp"],
    "settings:about": ["src/ui/MainWindowSettings.cpp", "src/ui/SettingsUpdateSection.cpp", "src/ui/AppUpdateDialog.cpp"],
    "settings:hotkeys": ["src/ui/MainWindowSettings.cpp", "src/ui/HotkeysDialog.cpp"],
    "profile:source": ["src/ui/MainWindowProfileActions.cpp"],
    "profile:versions": ["src/ui/MainWindowProfileActions.cpp", "src/ui/ProfileChangesDialog.cpp"],
    "profile:nodes": ["src/ui/MainWindowProfileActions.cpp", "src/ui/ProxyEditorDialog.cpp"],
    "profile:rules": ["src/ui/RuleOverlayDialog.cpp", "src/ui/RuleBuilderPanel.h", "src/ui/RuleResultsToolbar.h"],
    "profile:dns": ["src/ui/DnsDialog.cpp"],
    "profile:chain": ["src/ui/ProxyChainDialog.cpp"],
    "profile:providers": ["src/ui/ProvidersDialog.cpp", "src/ui/ProviderActionsToolbar.h"],
    "profile:compatibility": ["src/ui/MainWindowProfileActions.cpp"],
    "proxy:run": ["src/ui/MainWindowHome.cpp", "src/ui/MainWindow.cpp", "src/ui/MainWindowState.cpp"],
    "proxy:members": ["src/ui/MainWindowWorkspaces.cpp"],
    "tunnel:run": ["src/ui/MainWindowWireGuard.cpp"],
    "tunnel:members": ["src/ui/MainWindowWireGuard.cpp"],
    "tray:menu": ["src/ui/TrayController.cpp"],
}

# 共享 UI 基础设施：这里的选择器被多个页面合法复用（例如 emptyState 工厂）。
SHARED_SOURCES = {
    "src/ui/WindowUiFactories.h",
    "src/ui/EmptyState.cpp",
    "src/ui/PrivilegeServicePanel.cpp",
    "src/ui/TaskSection.cpp",
}

# 唯一窗口回执是跨页面宿主渲染器；只登记这个选择器，不把整个窗口文件放入共享源。
# 状态标记随控件落在被抽取的共享 renderer 文件时，同样只登记该选择器并写明 owner：
#   ruleBuilder / newRuleError —— owner 是 profile:rules 的规则构造面板 RuleBuilderPanel（被 RuleOverlayDialog 组合）；
#   proxyEntryFeedback        —— owner 是 profile:nodes 的定义子对话框 ProxyDefinitionDialog（被 ProxyEditorDialog 组合）。
# 组件文件本身不进 SHARED_SOURCES，自检仍保证同文件的其他选择器不能跨页配对。
SHARED_SELECTORS = {
    "operationMessage": {"src/ui/MainWindow.cpp"},
    "ruleBuilder": {"src/ui/RuleBuilderPanel.cpp"},
    "newRuleError": {"src/ui/RuleBuilderPanel.cpp"},
    "proxyEntryFeedback": {"src/ui/ProxyDefinitionDialog.cpp"},
}


def ui_files(root: Path) -> list[Path]:
    return sorted(path for path in (root / "src" / "ui").rglob("*")
                  if path.suffix in {".cpp", ".h"})


def selector_index(root: Path) -> tuple[dict[str, set[str]], list[tuple[str, str, str]]]:
    """返回（选择器 → 定义文件, 直接命名记录 [(文件, 选择器, 变量)])。"""
    defined: dict[str, set[str]] = {}
    direct: list[tuple[str, str, str]] = []
    for path in ui_files(root):
        name = path.relative_to(root).as_posix()
        text = path.read_text(encoding="utf-8", errors="replace")
        for selector in OBJECT_NAME.findall(text):
            defined.setdefault(selector, set()).add(name)
        for selector in LITERAL.findall(text):
            defined.setdefault(selector, set()).add(name)
        for match in DIRECT_NAME.finditer(text):
            direct.append((name, match.group(2), match.group(1)))
    return defined, direct


def parse_matrix(matrix: Path) -> tuple[dict[str, list[str]], list[str]]:
    """返回（容器 → 十格, 重复出现的容器列表）。

    重复行必须单独报告：旧实现用 dict 直接覆盖，后一行会悄悄遮蔽前一行，
    于是"每容器恰好一行"实际退化为"最后一行恰好十格"。
    """
    rows: dict[str, list[str]] = {}
    duplicates: list[str] = []
    for line in matrix.read_text(encoding="utf-8").splitlines():
        match = ROW.match(line.strip())
        if not match:
            continue
        container = match.group(1)
        if not container.startswith(("view:", "data:", "settings:", "profile:", "tray:", "proxy:", "tunnel:")):
            continue
        if container in rows:
            duplicates.append(container)
            continue
        rows[container] = [cell.strip() for cell in match.group(2).split("|")]
    return rows, duplicates


def load_pending(path: Path) -> dict[str, str]:
    """读取选择器 PENDING 基线：`容器|选择器|种类|理由`。"""
    if not path.is_file():
        return {}
    entries: dict[str, str] = {}
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        parts = [part.strip() for part in line.split("|", 3)]
        if len(parts) < 4:
            continue
        entries[f"{parts[0]}|{parts[1]}|{parts[2]}"] = parts[3]
    return entries


def numeric_baseline(path: Path) -> int:
    """读取待评审计数基线；文件缺失或为空按 0。"""
    if not path.is_file():
        return 0
    text = path.read_text(encoding="utf-8").strip()
    return int(text) if text else 0


def summary(pending: int, baseline_number: int, baselined: int, findings: int) -> str:
    """门禁摘要必须报告真实基线值，不能写死 0（否则基线漂移无法从输出发现）。"""
    return (f"UI state matrix: {len(CONTAINERS)} 容器 × {len(STATES)} 态，"
            f"{pending} 格待评审（基线 {baseline_number} 待评审），"
            f"{baselined} 项选择器归属/隐藏问题（基线），"
            f"{findings} findings")


def hidden_selectors(root: Path) -> set[tuple[str, str, str]]:
    """返回"创建后永久隐藏"的（文件, 选择器, 变量）。

    判据：该变量在定义文件里先 hide，且全 `src/ui` 内都没有 show/setVisible 调用；
    同时选择器名字附近也没有可见性调用（覆盖 `findChild("x")->setVisible(...)` 写法）。
    只有 hide 没有可见路径的控件不能充当矩阵里的可见状态。
    """
    texts: dict[str, str] = {}
    for path in ui_files(root):
        texts[path.relative_to(root).as_posix()] = path.read_text(encoding="utf-8", errors="replace")
    sites: list[tuple[str, str, str]] = []
    for name, text in texts.items():
        for match in DIRECT_NAME.finditer(text):
            sites.append((name, match.group(2), match.group(1)))
    hidden: set[tuple[str, str, str]] = set()
    for name, selector, ident in sites:
        escaped = re.escape(ident)
        if not re.search(r"\b" + escaped + r"\s*->\s*hide\s*\(", texts[name]):
            continue
        if any(re.search(r"\b" + escaped + r"\s*->\s*(?:show|setVisible|setHidden)\s*\(", text)
               for text in texts.values()):
            continue
        shown = False
        quoted = "\"" + selector + "\""
        for text in texts.values():
            for match in re.finditer(re.escape(quoted), text):
                # 只看向后的可见性调用：`findChild("x")->setVisible(...)` 这类写法。
                if VISIBILITY_CALL.search(text[match.end():match.end() + 300]):
                    shown = True
                    break
            if shown:
                break
        if not shown:
            hidden.add((name, selector, ident))
    return hidden


def check(root: Path, matrix: Path | None = None, pending_path: Path | None = None,
          selector_baseline: Path | None = None,
          page_sources: dict[str, list[str]] | None = None,
          shared: set[str] | None = None,
          shared_selectors: dict[str, set[str]] | None = None) -> tuple[list[str], int, int]:
    """返回（问题, 待评审计数, 基线内归属/隐藏问题计数）。"""
    matrix = MATRIX if matrix is None else matrix
    pending_path = PENDING_BASELINE if pending_path is None else pending_path
    selector_baseline = SELECTOR_BASELINE if selector_baseline is None else selector_baseline
    page_sources = PAGE_SOURCES if page_sources is None else page_sources
    shared = SHARED_SOURCES if shared is None else shared
    shared_selectors = SHARED_SELECTORS if shared_selectors is None else shared_selectors
    rows, duplicates = parse_matrix(matrix)
    defined, _direct = selector_index(root)
    hidden = hidden_selectors(root)
    baseline = load_pending(selector_baseline)
    problems: list[str] = []
    legacy: list[str] = []
    pending = 0

    for container in duplicates:
        problems.append(f"矩阵容器重复：{container} 出现了不止一行（每个容器恰好一行）")

    missing_sources = [container for container in CONTAINERS if container not in page_sources]
    for container in missing_sources:
        problems.append(f"矩阵容器未声明所属页面：{container}（在 PAGE_SOURCES 登记实现文件）")
    for container, files in sorted(page_sources.items()):
        for name in files:
            if not (root / name).is_file():
                problems.append(f"PAGE_SOURCES 指向不存在的文件：{container} → {name}")

    for container in CONTAINERS:
        if container not in rows:
            problems.append(f"矩阵缺少容器行：{container}")
            continue
        cells = rows[container]
        if len(cells) != len(STATES):
            problems.append(f"{container} 的格子数是 {len(cells)}，应为 {len(STATES)}")
            continue
        owners = page_sources.get(container, [])
        allowed = set(owners) | shared
        for state, cell in zip(STATES, cells):
            if cell.startswith("impl:"):
                selector = cell[len("impl:"):].strip()
                if not selector:
                    problems.append(f"{container}/{state}: impl 后没有选择器")
                    continue
                files = defined.get(selector)
                if not files:
                    problems.append(f"{container}/{state}: 选择器不存在：{selector}")
                    continue
                if owners and not (files & (allowed | shared_selectors.get(selector, set()))):
                    key = f"{container}|{selector}|ownership"
                    if key in baseline:
                        legacy.append(key)
                    else:
                        where = "、".join(sorted(files))
                        problems.append(
                            f"{container}/{state}: 选择器 {selector} 只在 {where} 定义，"
                            f"不在该容器页面（{'、'.join(owners) or '未声明'}）")
                hidden_hits = [(name, ident) for name, hit_selector, ident in hidden
                               if hit_selector == selector and name in owners]
                for name, ident in hidden_hits:
                    key = f"{container}|{selector}|hidden"
                    if key in baseline:
                        legacy.append(key)
                    else:
                        problems.append(
                            f"{container}/{state}: 选择器 {selector} 在 {name} 创建后永久隐藏"
                            f"（{ident} 只有 hide 没有 show），不能当作可见状态")
            elif cell.startswith("N/A:"):
                reason = cell[len("N/A:"):].strip()
                if not reason:
                    problems.append(f"{container}/{state}: N/A 后没有理由")
                elif reason == "待评审":
                    pending += 1
            else:
                problems.append(f"{container}/{state}: 取值非法：{cell}")
    extra = set(rows) - set(CONTAINERS)
    for container in sorted(extra):
        problems.append(f"矩阵有未登记的容器行：{container}")

    baseline_number = numeric_baseline(pending_path)
    if pending > baseline_number:
        problems.append(f"待评审格从 {baseline_number} 增到 {pending}，只能减少")
    elif pending < baseline_number:
        # 棘轮硬校验：计数下降后基线必须收缩，运行 --write-baseline 落盘。
        problems.append(f"待评审格从 {baseline_number} 降到 {pending}，基线可收缩；"
                        f"请运行 python scripts/check_ui_states.py --write-baseline")

    if selector_baseline is not None and selector_baseline.is_file():
        stale = [key for key in baseline if key not in legacy]
        for key in stale:
            # 条目已失效却留在基线里，会让"仍有存量"变成假事实：必须删除。
            problems.append(f"PENDING 基线条目已失效：{key} 已不再出现，"
                            f"请从 tests/ui_state_selector_baseline.txt 删除（基线只减不增）")
    return problems, pending, len(legacy)


def run(root: Path) -> int:
    problems, pending, baselined = check(root)
    for line in problems:
        print(line, file=sys.stderr)
    print(summary(pending, numeric_baseline(PENDING_BASELINE), baselined, len(problems)))
    return 1 if problems else 0


def write_baseline(root: Path) -> int:
    _, pending, _ = check(root)
    PENDING_BASELINE.write_text(str(pending) + "\n", encoding="utf-8")
    print("pending baseline written:", pending)
    return 0


def write_selector_baseline(root: Path) -> int:
    """把当前存量归属/隐藏问题写成 PENDING 基线（迁移用，只允许存量）。"""
    problems, _, _ = check(root, selector_baseline=Path("/nonexistent"))
    lines = [
        "# UI 状态矩阵选择器归属/隐藏 PENDING 基线（棘轮：只减不增）",
        "# 格式：容器|选择器|种类(ownership/hidden)|理由",
        "# 只登记存量：新问题必须修代码或改矩阵，不能加基线。",
    ]
    for problem in problems:
        match = re.match(r"(\S+)/\S+: 选择器 (\S+) 只在", problem)
        if match:
            lines.append(f"{match.group(1)}|{match.group(2)}|ownership|待迁移到正确页面/矩阵")
            continue
        match = re.match(r"(\S+)/\S+: 选择器 (\S+) 在 ", problem)
        if match:
            lines.append(f"{match.group(1)}|{match.group(2)}|hidden|控件永久隐藏，待补可见入口或改矩阵")
    SELECTOR_BASELINE.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"selector baseline written: {len(lines) - 3}")
    return 0


def self_test() -> int:
    import tempfile

    root = Path(tempfile.mkdtemp(prefix="banapig-states-"))
    sources = root / "src" / "ui"
    sources.mkdir(parents=True)
    home_source = (
        'void f() { auto* shown = new QLabel; shown->setObjectName("homeVisible"); '
        'shown->show(); auto* hidden = new QLabel; hidden->setObjectName("homeHidden"); '
        'hidden->hide(); }\n')
    (sources / "FakeHome.cpp").write_text(home_source, encoding="utf-8")
    (sources / "OtherPage.cpp").write_text(
        'void g() { auto* w = new QLabel; w->setObjectName("foreignMarker"); w->show(); }\n',
        encoding="utf-8")
    matrix = root / "matrix.md"
    page_sources = {container: ["src/ui/FakeHome.cpp"] for container in CONTAINERS}
    cells = ["impl:homeVisible"] + ["N/A:自检"] * 9
    lines = ["| 容器 | " + " | ".join(STATES) + " |", "|---|---|---|---|---|---|---|---|---|---|---|"]
    for container in CONTAINERS:
        row_cells = cells if container == "view:home" else ["N/A:自检"] * 10
        lines.append(f"| `{container}` | " + " | ".join(row_cells) + " |")
    row = f"| `view:home` | " + " | ".join(cells) + " |"
    matrix.write_text("\n".join(lines) + "\n", encoding="utf-8")
    numeric = root / "pending.txt"
    numeric.write_text("0\n", encoding="utf-8")
    selector_base = root / "selector_base.txt"

    def run_check() -> tuple[list[str], int, int]:
        return check(root, matrix, numeric, selector_base, page_sources, set())

    problems, pending, baselined = run_check()
    if problems or pending or baselined:
        print(f"self-test: 合法矩阵被误判：{problems}", file=sys.stderr)
        return 1

    # 缺行必须失败
    matrix.write_text("\n".join(lines[:-1]) + "\n", encoding="utf-8")
    problems, _, _ = run_check()
    if not any("缺少容器行" in item for item in problems):
        print("self-test: 未发现缺失容器", file=sys.stderr)
        return 1

    # 同一容器出现两行必须失败（旧实现被 dict 覆盖后无声通过）。
    duplicate_lines = lines + [row]
    matrix.write_text("\n".join(duplicate_lines) + "\n", encoding="utf-8")
    problems, _, _ = run_check()
    if not any("矩阵容器重复" in item and "view:home" in item for item in problems):
        print(f"self-test: 未发现重复的容器行：{problems}", file=sys.stderr)
        return 1
    matrix.write_text("\n".join(lines) + "\n", encoding="utf-8")

    # 退役容器（data:*）不得再作为矩阵行；旧页签行必须由新页的行承载。
    retired_row = "| `data:logs` | " + " | ".join(["N/A:已迁到 view:proxylogs"] * 10) + " |"
    matrix.write_text("\n".join(lines + [retired_row]) + "\n", encoding="utf-8")
    problems, _, _ = run_check()
    if not any("未登记的容器行" in item and "data:logs" in item for item in problems):
        print(f"self-test: 未拦下退役容器的矩阵行：{problems}", file=sys.stderr)
        return 1
    matrix.write_text("\n".join(lines) + "\n", encoding="utf-8")

    # 不存在选择器必须失败
    matrix.write_text("\n".join(lines).replace("homeVisible", "ghostMarker", 1) + "\n", encoding="utf-8")
    problems, _, _ = run_check()
    if not any("选择器不存在" in item for item in problems):
        print(f"self-test: 未发现不存在的选择器：{problems}", file=sys.stderr)
        return 1

    # 选择器只在别的页面存在 → 归属违例（旧实现只查字面量，会假绿）。
    matrix.write_text("\n".join(lines).replace("homeVisible", "foreignMarker", 1) + "\n", encoding="utf-8")
    problems, _, _ = run_check()
    if not any("不在该容器页面" in item for item in problems):
        print(f"self-test: 未发现跨页面选择器：{problems}", file=sys.stderr)
        return 1
    exact_shared = {"foreignMarker": {"src/ui/OtherPage.cpp"}}
    exact_problems, _, _ = check(root, matrix, numeric, selector_base, page_sources, set(), exact_shared)
    if exact_problems:
        print(f"self-test: 显式共享选择器被拒绝：{exact_problems}", file=sys.stderr)
        return 1
    wrong_shared = {"anotherMarker": {"src/ui/OtherPage.cpp"}}
    wrong_problems, _, _ = check(root, matrix, numeric, selector_base, page_sources, set(), wrong_shared)
    if not any("不在该容器页面" in item for item in wrong_problems):
        print("self-test: 共享一个选择器意外放开整个文件", file=sys.stderr)
        return 1
    selector_base.write_text("view:home|foreignMarker|ownership|自检基线\n", encoding="utf-8")
    problems, _, baselined = run_check()
    if problems or baselined != 1:
        print(f"self-test: 选择器归属基线未生效：{problems}", file=sys.stderr)
        return 1
    selector_base.unlink()

    # 选择器存在但控件永久隐藏 → 隐藏违例。
    matrix.write_text("\n".join(lines).replace("homeVisible", "homeHidden", 1) + "\n", encoding="utf-8")
    problems, _, _ = run_check()
    if not any("永久隐藏" in item for item in problems):
        print(f"self-test: 未发现永久隐藏控件：{problems}", file=sys.stderr)
        return 1

    # 有可见路径就不算永久隐藏：`findChild("x")->setVisible(true)` 必须被识别，
    # 否则会把正常控件误判成隐藏（旧实现只看变量名调用）。
    (sources / "FakeHome.cpp").write_text(
        home_source.rstrip()[:-2].rstrip() + ' findChild<QLabel*>("homeHidden")->setVisible(true); }\n',
        encoding="utf-8")
    problems, _, _ = run_check()
    if any("永久隐藏" in item for item in problems):
        print(f"self-test: 有可见路径仍误判为永久隐藏：{problems}", file=sys.stderr)
        return 1
    (sources / "FakeHome.cpp").write_text(home_source, encoding="utf-8")

    # 恢复后必须重新变绿。
    matrix.write_text("\n".join(lines) + "\n", encoding="utf-8")
    problems, _, _ = run_check()
    if problems:
        print(f"self-test: 恢复后仍有问题：{problems}", file=sys.stderr)
        return 1

    # 未声明所属页面的新容器必须失败。
    problems, _, _ = check(root, matrix, numeric, selector_base,
                           {k: v for k, v in page_sources.items() if k != "tray:menu"}, set())
    if not any("未声明所属页面" in item for item in problems):
        print(f"self-test: 未发现未声明所属页面的容器：{problems}", file=sys.stderr)
        return 1

    # 待评审计数棘轮：增长必须失败；下降后基线必须收缩（硬校验）。
    numeric.write_text("0\n", encoding="utf-8")
    matrix.write_text("\n".join(lines).replace("| N/A:自检 |", "| N/A:待评审 |", 1) + "\n",
                      encoding="utf-8")
    problems, pending, _ = run_check()
    if pending != 1 or not any("只能减少" in item for item in problems):
        print(f"self-test: 未拦下待评审计数增长：{problems} pending={pending}", file=sys.stderr)
        return 1
    numeric.write_text("2\n", encoding="utf-8")
    matrix.write_text("\n".join(lines) + "\n", encoding="utf-8")
    problems, pending, _ = run_check()
    if pending or not any("基线可收缩" in item for item in problems):
        print(f"self-test: 未要求收缩计数基线：{problems}", file=sys.stderr)
        return 1
    numeric.write_text("0\n", encoding="utf-8")
    # 摘要必须输出真实基线值，而不是写死 0。
    if "基线 3 待评审" not in summary(0, 3, 0, 0):
        print("self-test: 摘要未报告真实基线", file=sys.stderr)
        return 1
    # 选择器基线里的失效条目必须硬失败，而不是只打印提示。
    selector_base.write_text("view:home|homeVisible|ownership|已迁移\n", encoding="utf-8")
    problems, _, _ = run_check()
    if not any("已失效" in item and "只减不增" in item for item in problems):
        print(f"self-test: 未拦下失效的选择器基线：{problems}", file=sys.stderr)
        return 1
    selector_base.unlink()
    problems, _, _ = run_check()
    if problems:
        print(f"self-test: 清理基线后仍未变绿：{problems}", file=sys.stderr)
        return 1
    print("UI state matrix self-test: OK")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--self-test", action="store_true")
    parser.add_argument("--write-baseline", action="store_true")
    parser.add_argument("--write-selector-baseline", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        return self_test()
    if args.write_baseline:
        return write_baseline(ROOT)
    if args.write_selector_baseline:
        return write_selector_baseline(ROOT)
    return run(ROOT)


if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
"""UI 资源预算度量（UI 改进项 U10 / 门禁 UG8）。

把"少开销"变成可结算的数字：只读扫描 `src/`，输出常驻 QTimer 的构造点与间隔、
每条链路的采样器数量、缓存上限与进程/服务数量，并与 `tests/ui_resource_baseline.json`
做棘轮比较（只许下降或持平）。

口径（与 docs/design/ui-improvement-program.md §U10 一致）：

  1. 常驻 QTimer 总数只减不增——新增必须替换已有的，不能叠加；
  2. 每条链路的采样器数量只减不增；
  3. 各缓存上限只减不增（WebsiteTests 暂存 ≤ 8、NodePresentation 位置 ≤ 1024、
     字形 ≤ 16、托盘图标键空间）；
  4. 进程/服务数量只减不增。

棘轮语义与 scripts/measure-architecture.py 的债务表一致：
  - 新增项（基线里没有）→ 失败；
  - 基线里已消失的项 → 提示删除（不判失败，避免"为了过关而保留死条目"）；
  - 数值变大 → 失败；数值变小 → 通过，并提示可收紧基线。

扫描口径都是**静态**的：不读构建产物、不需要编译、新克隆可直接运行。
运行期才成立的事实（进程内真实 timer 数、缓存占用、工作集、子进程树）没有实现探针，
清单会把它们单独列在"运行时探针边界"里，不用静态数字冒充实测。

用法：
  python scripts/measure_ui_resources.py             # 中文清单
  python scripts/measure_ui_resources.py --json      # 机器可读输出
  python scripts/measure_ui_resources.py --check     # 棘轮比较，漂移即失败
  python scripts/measure_ui_resources.py --write     # 用当前值重写基线
  python scripts/measure_ui_resources.py --self-test # 反向用例自检
返回码：0 正常；1 --check 发现漂移、扫描归类失败或 --self-test 失败。
"""
from __future__ import annotations

import argparse
import contextlib
import datetime as _datetime
import io
import json
import re
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_BASELINE = ROOT / "tests" / "ui_resource_baseline.json"
SCHEMA_VERSION = 1
SOURCE_SUFFIXES = {".cpp", ".h"}

# 常驻 timer 的链路归属。每个 timer 必须恰好属于一条链路；未归类即扫描失败，
# 这样"新增一个没人管的 timer"不会悄悄混进基数。链路名是英文标识，供 --json 与门禁使用。
CHAIN_MEMBERS: dict[str, list[str]] = {
    # 首页运行指标：2s 采样一次连接/流量/内存。
    "home-metrics": ["HomeMetrics::timer_"],
    # 首页节点延迟：单发 timer 按 0/60/300s（×unit）重新装填。
    "home-probe": ["HomeNodeProbe::timer_"],
    # 连接列表：2s 刷新。
    "connections": ["AppController::connectionsTimer_"],
    # 内核健康检查：15s。
    "core-health": ["AppController::health_"],
    # 三条维护链路：本地备份 / 远端备份 / 提供者，各 60s。
    "local-maintenance": ["AppController::localBackupTimer_"],
    "remote-maintenance": ["AppController::remoteTimer_"],
    "provider-maintenance": ["AppController::providerTimer_"],
    # 两条特权服务通信链路：心跳采样 + 应答超时看门狗。
    "wireguard-session": ["WireGuardSession::heartbeat_", "WireGuardSession::deadline_"],
    "tun-session": ["TunSession::heartbeat_", "TunSession::deadline_"],
    # 订阅自动更新：60s 轮询 + 1s 文件变更去抖。
    "profile-maintenance": ["ProfileMaintenance::tick_", "ProfileMaintenance::debounce_"],
    # 窗口可见时的后台刷新：8s。
    "window-refresh": ["MainWindow::refreshTimer_"],
    # 界面去抖与短暂提示：都由用户操作触发，不是周期采样。
    "ui-debounce": [
        "MainWindow::feedbackTimer_",
        "ConnectionOptions::debounce_",
        "SettingsSearch::markTimer_",
        "YamlFormEditor::timer_",
    ],
    # 托盘交互的点击/悬停判定。
    "tray-interaction": ["TrayController::clickTimer_", "TrayController::groupDwell_"],
    # 启停、下载、WebDAV 的超时看门狗：只在操作期间计时。
    "lifecycle-watchdog": [
        "CoreManager::deadline_",
        "CoreManager::stopDeadline_",
        "WebDavClient::deadline_",
    ],
    # 诊断测量夹具（QualificationRun），随测量过程启停。
    "qualification": [
        "QualificationRun::timer_",
        "QualificationRun::watchdog_",
        "QualificationRun::deadline_",
    ],
}

# 单发 timer 在这些成员函数里被"重新装填"，等价于周期采样（目前只有 HomeNodeProbe::schedule）。
REARM_FUNCTIONS = {"schedule", "arm", "rearm", "scheduleNext", "scheduleRefresh"}

TIMER_DECL = re.compile(r"\bQTimer\s+([A-Za-z_]\w*(?:\s*,\s*[A-Za-z_]\w*)*)\s*;")
QCACHE_CAP = re.compile(r"\bQCache\s*<[^<>]*>\s*([A-Za-z_]\w*)\s*\(\s*(\d+)\s*\)")
WEBSITE_LRU = re.compile(r"cacheOrder_\.size\(\)\s*>\s*(\d+)")
TRAY_MODE_LIST = re.compile(r"QStringList\s*\{([^}]*)\}")
TRAY_PLAIN_KEY = re.compile(r'return\s*"([A-Za-z][\w-]*)"\s*;')
TRAY_BARE_MODE = re.compile(r"return\s+state\.mode\s*;")
TRAY_PREFIX_KEY = re.compile(r'return\s*"([\w+\-]+-)"\s*\+\s*state\.mode\s*;')
CMAKE_EXECUTABLE = re.compile(r"add_executable\(\s*(\w+)")
WINDOWS_SERVICE_NAME = re.compile(
    r'(?:RegisterServiceCtrlHandlerExW|CreateServiceW|OpenServiceW)\([^)]*?L"([A-Za-z0-9_.-]+)"'
)
SPAWN_APIS = (
    ("QProcess::startDetached", re.compile(r"\bQProcess::startDetached\(")),
    ("QProcess", re.compile(r"\bnew QProcess\(")),
    ("CreateProcessW", re.compile(r"\bCreateProcessW\(")),
    ("ShellExecuteExW", re.compile(r"\bShellExecuteExW\(")),
)
INTEGER_LITERAL = re.compile(r"^\d+$")
INTEGER_PRODUCT = re.compile(r"^(\d+)\s*\*\s*(\d+)$")
INT_LIST = re.compile(r"QList<int>\s*\{([^}]*)\}")

# 预算项（totals 里只许下降或持平的键）。
BUDGET_KEYS = (
    "resident_timers",
    "sampler_timers",
    "capped_caches",
    "processes",
    "services",
    "spawn_files",
)

# 运行期才能确认的事实。静态脚本不实现这些探针，避免用扫描结果冒充实测。
RUNTIME_PROBES = (
    ("live_resident_timer_count", "进程内真实存在的常驻 QTimer 数量；静态扫描只给构造点，不能证明运行期是否 start。"),
    ("sampler_active_count", "两条链路同时运行时实际活跃的采样器数量；需要在 GUI 冒烟里注入探针。"),
    ("cache_entries", "NodePresentation 位置/字形缓存与托盘图标缓存的运行期条目数；静态只给上限。"),
    ("working_set_bytes", "首页、托盘、连接页可见时的工作集与 CPU 时间；需要 Windows 性能计数器采样。"),
    ("process_tree", "运行期真实子进程树（内核、BanapigWireGuard 辅助进程是否在跑）；静态只能数启动点。"),
)


class ScanError(RuntimeError):
    """扫描结果无法归类（例如新增了没有登记链路的 timer）。"""


def read_text(path: Path) -> str:
    try:
        return path.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return ""


def relative(root: Path, path: Path) -> str:
    try:
        return path.relative_to(root).as_posix()
    except ValueError:
        return path.as_posix()


def source_files(root: Path) -> list[Path]:
    source = root / "src"
    if not source.is_dir():
        raise ScanError(f"缺少源码目录：{source}")
    return sorted(p for p in source.rglob("*") if p.suffix in SOURCE_SUFFIXES and p.is_file())


def extract_call_arguments(code: str, token: str) -> list[str]:
    """返回 `token` 之后括号内的实参文本，括号按嵌套配对（QApplication::doubleClickInterval() 也能取全）。"""
    arguments: list[str] = []
    start = 0
    while True:
        index = code.find(token, start)
        if index < 0:
            return arguments
        cursor = index + len(token)
        depth = 1
        while cursor < len(code) and depth:
            if code[cursor] == "(":
                depth += 1
            elif code[cursor] == ")":
                depth -= 1
            cursor += 1
        if depth:
            return arguments
        arguments.append(code[index + len(token):cursor - 1].strip())
        start = cursor


def enclosing_function(lines: list[str], index: int, lookback: int = 60) -> str:
    """从第 index 行向上找最近的 `Class::name(`，用于判断 start() 发生在哪个成员函数里。"""
    for position in range(index, max(-1, index - lookback), -1):
        match = re.search(r"\b[A-Za-z_]\w*::([A-Za-z_]\w*)\s*\(", lines[position])
        if match:
            return match.group(1)
    return ""


def parse_milliseconds(expression: str) -> int | None:
    text = expression.strip()
    if not text:
        return None
    if text.startswith("(") and text.endswith(")"):
        return parse_milliseconds(text[1:-1])
    if INTEGER_LITERAL.match(text):
        return int(text)
    product = INTEGER_PRODUCT.match(text)
    if product:
        return int(product.group(1)) * int(product.group(2))
    return None


def timer_declarations(root: Path, files: list[Path]) -> dict[str, dict]:
    """头文件里的 `QTimer a_, b_;` 声明 = 常驻 timer 对象（QPointer<QTimer> 是临时所有权，不计）。"""
    declarations: dict[str, dict] = {}
    for path in files:
        if path.suffix != ".h":
            continue
        owner = path.stem
        for number, line in enumerate(read_text(path).splitlines(), start=1):
            code = line.split("//")[0]
            match = TIMER_DECL.search(code)
            if not match:
                continue
            for member in (part.strip() for part in match.group(1).split(",")):
                declarations[f"{owner}::{member}"] = {
                    "owner": owner,
                    "member": member,
                    "decl": f"{relative(root, path)}:{number}",
                }
    return declarations


def owner_sources(root: Path, files: list[Path], owner: str) -> list[Path]:
    """类 owner 的实现文件：AppController.cpp、AppControllerProfiles.cpp、MainWindowNavigation.cpp 等。"""
    return [path for path in files if path.stem == owner or path.stem.startswith(owner)]


def timer_usage(root: Path, files: list[Path], owner: str, member: str) -> dict:
    token_set_interval = f"{member}.setInterval("
    token_start = f"{member}.start("
    token_single_shot = f"{member}.setSingleShot(true)"
    intervals: list[tuple[str, Path, int]] = []
    starts: list[tuple[str, Path, int, str]] = []
    single_shot = False
    for path in owner_sources(root, files, owner):
        lines = read_text(path).splitlines()
        for index, line in enumerate(lines):
            code = line.split("//")[0]
            if token_single_shot in code:
                single_shot = True
            for argument in extract_call_arguments(code, token_set_interval):
                intervals.append((argument, path, index + 1))
            for argument in extract_call_arguments(code, token_start):
                starts.append((argument, path, index + 1, enclosing_function(lines, index)))
    rearmed = any(function in REARM_FUNCTIONS for (_, _, _, function) in starts)
    interval_literals = sorted({value for value in (parse_milliseconds(a) for a, _, _ in intervals) if value})
    start_literals = sorted({value for value in (parse_milliseconds(a) for a, _, _, _ in starts) if value})
    dynamic = [a for a, _, _ in intervals if a and parse_milliseconds(a) is None]
    dynamic += [a for a, _, _, _ in starts if a and parse_milliseconds(a) is None]

    # setInterval(N) 是声明式周期；start(N) 是启动时给的周期。单发 timer 两者都可能出现
    # （例如去抖 400ms：setInterval(400) + start()），所以要一起看。
    candidates = interval_literals or start_literals
    period_ms = candidates[0] if len(candidates) == 1 else None

    choices: list[int] = []
    if single_shot and rearmed and period_ms is None:
        for path in owner_sources(root, files, owner):
            for group in INT_LIST.findall(read_text(path)):
                choices = [int(value) for value in re.findall(r"\d+", group)]
                if choices:
                    break
            if choices:
                break

    if period_ms is not None:
        period_text = f"{period_ms} ms"
    elif choices:
        period_text = "/".join(str(value) for value in choices) + " s ×unit"
    elif len(candidates) > 1:
        period_text = "/".join(str(value) for value in candidates) + " ms"
    elif dynamic:
        period_text = "dynamic(" + dynamic[0] + ")"
    else:
        period_text = "未设置"

    kind = "single-shot" if single_shot else "periodic"
    evidence = None
    if intervals:
        _, path, number = intervals[0]
        evidence = f"{relative(root, path)}:{number}"
    elif starts:
        _, path, number, _ = starts[0]
        evidence = f"{relative(root, path)}:{number}"

    return {
        "kind": kind,
        "rearmed": rearmed,
        "sampler": kind == "periodic" or rearmed,
        "period_ms": period_ms,
        "period_text": period_text,
        "interval_at": evidence,
    }


def tray_icon_key_space(text: str) -> tuple[int, str]:
    """托盘图标缓存键数：由 TrayController::appearance() 的返回值形状推导（不是字面常量）。

    字面状态（idle/working/…）+ 裸模式（rule/global/direct）+ 前缀模式（ready-/external-）
    共同构成键空间；分支增加或模式增加都会让键数上升，棘轮会立刻发现。
    """
    start = text.find("QString TrayController::appearance(")
    if start < 0:
        return 0, "未找到 appearance()"
    body_lines: list[str] = []
    for line in text[start:].splitlines():
        body_lines.append(line)
        if len(body_lines) > 1 and line.strip() == "}":
            break
    body = "\n".join(body_lines)
    modes = TRAY_MODE_LIST.search(body)
    mode_count = len(re.findall(r'"([^"]*)"', modes.group(1))) if modes else 1
    plain = len(TRAY_PLAIN_KEY.findall(body))
    bare = len(TRAY_BARE_MODE.findall(body))
    prefixes = TRAY_PREFIX_KEY.findall(body)
    total = plain + bare * mode_count + len(prefixes) * mode_count
    note = (
        f"字面键 {plain} + 裸模式 {bare}×{mode_count} + "
        f"前缀 {','.join(prefixes) or '无'}×{mode_count}"
    )
    return total, note


def cache_caps(root: Path, files: list[Path]) -> tuple[dict[str, int], dict[str, str]]:
    """缓存上限清单：QCache 容量 + 具名 LRU 上限 + 推导出的键空间。"""
    caps: dict[str, int] = {}
    notes: dict[str, str] = {}
    for path in files:
        text = read_text(path)
        for match in QCACHE_CAP.finditer(text):
            key = f"{relative(root, path)}::{match.group(1)}"
            caps[key] = int(match.group(2))
            notes[key] = "QCache 构造容量"
    website = root / "src" / "app" / "WebsiteTests.cpp"
    if website.is_file():
        match = WEBSITE_LRU.search(read_text(website))
        if match:
            key = f"{relative(root, website)}::cachedResults_"
            caps[key] = int(match.group(1))
            notes[key] = "cacheOrder_ LRU 上限（while cacheOrder_.size() > N）"
    tray = root / "src" / "ui" / "TrayController.cpp"
    if tray.is_file():
        keys, note = tray_icon_key_space(read_text(tray))
        key = f"{relative(root, tray)}::statusIconKeys"
        caps[key] = keys
        notes[key] = f"appearance() 键空间推导：{note}"
    return caps, notes


def unbounded_icon_caches(root: Path, files: list[Path]) -> list[str]:
    """没有容量上限的图标缓存（QHash/QMap 无淘汰）。只登记为已知缺口，不参与棘轮。

    设计里 U10 的预算是"显式上限只减不增"；这些映射没有显式上限，静态无法证明其
    条目数有界，因此单独列出，等 U1/U4 决定是否加界后再纳入棘轮。
    """
    pattern = re.compile(r"\b(?:QHash|QMap)\s*<\s*QString\s*,\s*QIcon\s*>\s+([A-Za-z_]\w*)")
    found: list[str] = []
    for path in files:
        for match in pattern.finditer(read_text(path)):
            found.append(f"{relative(root, path)}::{match.group(1)}")
    return sorted(found)


def process_surface(root: Path, files: list[Path]) -> tuple[list[str], list[str], dict[str, int]]:
    """进程/服务数：CMake 产物进程 + Windows 服务注册名 + 能启动子进程的生产文件。"""
    cmake = read_text(root / "CMakeLists.txt")
    targets = [
        name
        for name in CMAKE_EXECUTABLE.findall(cmake)
        if not (name.endswith("_tests") or name.startswith("fake_"))
    ]
    services: set[str] = set()
    spawn: dict[str, int] = {}
    for path in files:
        shown = relative(root, path)
        text = read_text(path)
        if "src/platform/windows" in shown:
            for match in WINDOWS_SERVICE_NAME.finditer(text):
                services.add(match.group(1))
        if path.suffix == ".cpp":
            hits = sum(len(pattern.findall(text)) for _, pattern in SPAWN_APIS)
            if hits:
                spawn[shown] = hits
    return sorted(targets), sorted(services), spawn


def build_report(root: Path) -> dict:
    """扫描 root，返回可比较的报告（纯静态，不执行任何构建产物）。"""
    files = source_files(root)
    declarations = timer_declarations(root, files)
    timers: dict[str, dict] = {}
    for key, declaration in declarations.items():
        timers[key] = {**declaration, **timer_usage(root, files, declaration["owner"], declaration["member"])}

    member_chain: dict[str, str] = {}
    for chain, members in CHAIN_MEMBERS.items():
        for key in members:
            if key in member_chain:
                raise ScanError(f"脚本配置错误：timer 重复归类 {key}（{member_chain[key]} 与 {chain}）")
            member_chain[key] = chain
    # 未归类的 timer 不静默丢弃：归入 unclassified 链路，--check 必然把它当新增项判失败。
    unfiled = sorted(set(timers) - set(member_chain))
    for key in unfiled:
        member_chain[key] = "unclassified"
    for key, info in timers.items():
        info["chain"] = member_chain[key]
    # 反向：CHAIN_MEMBERS 登记了、但源码里已经不存在的 timer（需要在脚本里清理条目）。
    absent = sorted(key for key in member_chain if key not in timers and member_chain[key] != "unclassified")

    chains: dict[str, dict] = {}
    for chain, members in CHAIN_MEMBERS.items():
        present = [key for key in members if key in timers]
        entries = [timers[key] for key in present]
        chains[chain] = {
            "samplers": sum(1 for entry in entries if entry["sampler"]),
            "timers": present,
            "periods": [entry["period_text"] for entry in entries],
            "absent": [key for key in members if key not in timers],
        }
    if unfiled:
        entries = [timers[key] for key in unfiled]
        chains["unclassified"] = {
            "samplers": sum(1 for entry in entries if entry["sampler"]),
            "timers": unfiled,
            "periods": [entry["period_text"] for entry in entries],
            "absent": [],
        }

    caps, cache_notes = cache_caps(root, files)
    processes, services, spawn = process_surface(root, files)
    return {
        "schema_version": SCHEMA_VERSION,
        "timers": timers,
        "chains": chains,
        "unclassified": unfiled,
        "absent_chain_timers": absent,
        "caches": caps,
        "cache_notes": cache_notes,
        "unbounded_icon_caches": unbounded_icon_caches(root, files),
        "processes": processes,
        "services": services,
        "spawn_files": spawn,
        "totals": {
            "resident_timers": len(timers),
            "sampler_timers": sum(1 for entry in timers.values() if entry["sampler"]),
            "capped_caches": len(caps),
            "processes": len(processes),
            "services": len(services),
            "spawn_files": len(spawn),
        },
    }


def payload(report: dict) -> dict:
    """--json / --write 的载荷：扫描结果 + 未实现的运行时探针声明。"""
    data = dict(report)
    data["runtime_probes"] = {
        "implemented": False,
        "items": [{"id": name, "reason": reason} for name, reason in RUNTIME_PROBES],
    }
    return data


def compare(baseline: dict, actual: dict) -> tuple[list[str], list[str]]:
    """返回 (失败项, 提示项)。空失败列表表示预算未被突破。"""
    drift: list[str] = []
    hints: list[str] = []

    expected_totals = baseline.get("totals", {})
    actual_totals = actual["totals"]
    for key in BUDGET_KEYS:
        expected = expected_totals.get(key)
        found = actual_totals.get(key)
        if expected is None:
            hints.append(f"totals.{key}: 基线未登记该预算项，请运行 --write")
            continue
        if not isinstance(expected, int) or not isinstance(found, int):
            continue
        if found > expected:
            drift.append(f"totals.{key}: 预算只许下降或持平 baseline={expected} actual={found}")
        elif found < expected:
            hints.append(f"totals.{key}: 已收紧 baseline={expected} actual={found}，可运行 --write 固化")

    expected_timers = baseline.get("timers", {})
    actual_timers = actual["timers"]
    for key in sorted(set(actual_timers) - set(expected_timers)):
        drift.append(f"timers.{key}: 新增常驻 timer 未登记基线（新增必须替换旧 timer，不能叠加）")
    for key in sorted(set(expected_timers) - set(actual_timers)):
        hints.append(f"timers.{key}: 基线中的 timer 已消失，请运行 --write 并删除该条")
    for key in actual.get("unclassified", []):
        drift.append(f"timers.{key}: 未归类常驻 timer（在 CHAIN_MEMBERS 登记链路后重新 --write）")
    for key in actual.get("absent_chain_timers", []):
        hints.append(f"chains: 登记的 timer 在源码中已不存在 {key}（请清理脚本 CHAIN_MEMBERS）")
    for key in sorted(set(expected_timers) & set(actual_timers)):
        expected = expected_timers[key]
        found = actual_timers[key]
        if expected.get("chain") != found.get("chain"):
            if found.get("chain") == "unclassified":
                drift.append(f"timers.{key}: 链路归属 {expected.get('chain')}→unclassified，请重新归类")
            elif expected.get("chain") == "unclassified":
                hints.append(f"timers.{key}: 已归类到 {found.get('chain')}，可运行 --write 固化")
            else:
                drift.append(
                    f"timers.{key}: 链路归属 {expected.get('chain')}→{found.get('chain')}，请复核采样预算"
                )
        if expected.get("kind") != found.get("kind"):
            drift.append(f"timers.{key}: 计时方式 {expected.get('kind')}→{found.get('kind')}")
        if expected.get("sampler") != found.get("sampler"):
            if found.get("sampler"):
                drift.append(f"timers.{key}: 非采样改为采样，采样预算只许下降")
            else:
                hints.append(f"timers.{key}: 采样改为非采样，可运行 --write 收紧基线")
        expected_ms = expected.get("period_ms")
        found_ms = found.get("period_ms")
        if isinstance(expected_ms, int) and isinstance(found_ms, int) and expected.get("kind") == "periodic":
            if found_ms < expected_ms:
                drift.append(
                    f"timers.{key}: 周期 {expected_ms}→{found_ms} ms，轮询频率只许下降不允许加密"
                )
            elif found_ms > expected_ms:
                hints.append(f"timers.{key}: 周期 {expected_ms}→{found_ms} ms（更省），可运行 --write")

    expected_chains = baseline.get("chains", {})
    actual_chains = actual["chains"]
    # unclassified 是"未归类"的汇总槽，由上面的 timer 行判失败，这里不重复计数。
    for chain in sorted(set(actual_chains) - set(expected_chains)):
        if chain == "unclassified":
            continue
        drift.append(f"chains.{chain}: 新增链路未登记基线")
    for chain in sorted(set(expected_chains) - set(actual_chains)):
        hints.append(f"chains.{chain}: 基线中的链路已消失，请运行 --write 并删除该条")
    for chain in sorted(set(expected_chains) & set(actual_chains)):
        if chain == "unclassified":
            continue
        expected_samplers = expected_chains[chain].get("samplers")
        found_samplers = actual_chains[chain].get("samplers")
        if not isinstance(expected_samplers, int) or not isinstance(found_samplers, int):
            continue
        if found_samplers > expected_samplers:
            drift.append(
                f"chains.{chain}: 采样器只许下降 baseline={expected_samplers} actual={found_samplers}"
            )
        elif found_samplers < expected_samplers:
            hints.append(f"chains.{chain}: 采样器已减少 {expected_samplers}→{found_samplers}，可运行 --write")

    expected_caches = baseline.get("caches", {})
    actual_caches = actual["caches"]
    for key in sorted(set(actual_caches) - set(expected_caches)):
        drift.append(f"caches.{key}: 新增缓存上限未登记基线")
    for key in sorted(set(expected_caches) - set(actual_caches)):
        hints.append(f"caches.{key}: 基线中的缓存上限已消失，请运行 --write 并删除该条")
    for key in sorted(set(expected_caches) & set(actual_caches)):
        expected_cap = expected_caches[key]
        found_cap = actual_caches[key]
        if not isinstance(expected_cap, int) or not isinstance(found_cap, int):
            continue
        if found_cap > expected_cap:
            drift.append(f"caches.{key}: 缓存上限只许下降 baseline={expected_cap} actual={found_cap}")
        elif found_cap < expected_cap:
            hints.append(f"caches.{key}: 缓存上限已收紧 {expected_cap}→{found_cap}，可运行 --write")

    for key in ("processes", "services"):
        expected_entries = set(baseline.get(key, []))
        actual_entries = set(actual[key])
        for entry in sorted(actual_entries - expected_entries):
            drift.append(f"{key}.{entry}: 新增项未登记基线（进程/服务数只许下降）")
        for entry in sorted(expected_entries - actual_entries):
            hints.append(f"{key}.{entry}: 基线中的项已消失，请运行 --write 并删除该条")

    expected_spawn = baseline.get("spawn_files", {})
    actual_spawn = actual["spawn_files"]
    for path in sorted(set(actual_spawn) - set(expected_spawn)):
        drift.append(f"spawn_files.{path}: 新增子进程启动点，未登记基线")
    for path in sorted(set(expected_spawn) - set(actual_spawn)):
        hints.append(f"spawn_files.{path}: 子进程启动点已消失，请运行 --write 并删除该条")
    for path in sorted(set(expected_spawn) & set(actual_spawn)):
        expected_hits = expected_spawn[path]
        found_hits = actual_spawn[path]
        if not isinstance(expected_hits, int) or not isinstance(found_hits, int):
            continue
        if found_hits > expected_hits:
            drift.append(f"spawn_files.{path}: 启动点 {expected_hits}→{found_hits}")
        elif found_hits < expected_hits:
            hints.append(f"spawn_files.{path}: 启动点已减少 {expected_hits}→{found_hits}，可运行 --write")

    return drift, hints


def printable(report: dict) -> None:
    totals = report["totals"]
    print("UI 资源预算（U10 / UG8）：静态清单")
    print(f"源根：{ROOT / 'src'}（只读扫描；不需要构建产物）")
    print()

    def short(text: str, limit: int = 32) -> str:
        return text if len(text) <= limit else text[: limit - 1] + "…"

    rows = []
    for key, info in sorted(report["timers"].items()):
        rows.append((info["chain"], key, short(info["period_text"]), info["interval_at"] or info["decl"]))
    width_chain = max((len(row[0]) for row in rows), default=8)
    width_key = max((len(row[1]) for row in rows), default=10)
    width_period = max((len(row[2]) for row in rows), default=6)
    print(f"== 常驻 QTimer：{totals['resident_timers']} 个（其中采样器 {totals['sampler_timers']} 个）==")
    print(f"{'链路/chain'.ljust(width_chain)}  {'timer'.ljust(width_key)}  {'间隔'.ljust(width_period)}  构造/装填位置")
    for chain, key, period, location in rows:
        print(f"{chain.ljust(width_chain)}  {key.ljust(width_key)}  {period.ljust(width_period)}  {location}")
    print()

    print(f"== 每条链路的采样器：{len(report['chains'])} 条 ==")
    width_name = max((len(name) for name in report["chains"]), default=8)
    for chain, info in sorted(report["chains"].items(), key=lambda item: (-item[1]["samplers"], item[0])):
        print(
            f"{chain.ljust(width_name)}  samplers={info['samplers']}  "
            f"timers={len(info['timers'])}  [{', '.join(info['timers'])}]"
        )
    over_budget = [name for name, info in report["chains"].items() if info["samplers"] > 1]
    if over_budget:
        print("注意：以下链路采样器 > 1（U1 采样合并的输入）：" + ", ".join(sorted(over_budget)))
    if report["unclassified"]:
        print("注意：未归类的常驻 timer：" + ", ".join(report["unclassified"]) + "（请在 CHAIN_MEMBERS 登记链路）")
    if report["absent_chain_timers"]:
        print("注意：CHAIN_MEMBERS 登记但源码中已不存在的 timer：" + ", ".join(report["absent_chain_timers"]))
    print()

    print(f"== 缓存上限：{totals['capped_caches']} 项 ==")
    for key, cap in sorted(report["caches"].items()):
        print(f"{str(cap).rjust(6)}  {key}  ← {report['cache_notes'].get(key, '')}")
    unbounded = report.get("unbounded_icon_caches", [])
    print(f"无上限图标缓存（登记为已知缺口，不参与棘轮）：{len(unbounded)} 处")
    for key in unbounded:
        print(f"       {key}")
    print()

    print("== 进程 / 服务 ==")
    print(f"进程（CMake 产物，排除测试夹具）：{', '.join(report['processes']) or '无'} → {totals['processes']}")
    print(f"服务（Windows 注册名）：{', '.join(report['services']) or '无'} → {totals['services']}")
    print(f"可启动子进程的生产文件：{totals['spawn_files']}")
    for path, hits in sorted(report["spawn_files"].items()):
        print(f"  {path}: {hits} 处")
    print()

    print("== 运行时探针边界（未实现，不用静态数字冒充实测）==")
    for name, reason in RUNTIME_PROBES:
        print(f"- {name}：{reason}")
    print()
    print("棘轮：python scripts/measure_ui_resources.py --check；重写基线：--write；自检：--self-test")


def write_baseline(path: Path, report: dict) -> int:
    if report["unclassified"]:
        # 未归类的 timer 写进基线只会造出"写了也过不了"的假基线；先归类再写。
        print(
            "measure_ui_resources: 存在未归类的常驻 timer，拒绝写入基线："
            + ", ".join(report["unclassified"])
            + "（先在 CHAIN_MEMBERS 登记链路）",
            file=sys.stderr,
        )
        return 1
    data = payload(report)
    data["generated_utc"] = _datetime.datetime.now(_datetime.timezone.utc).replace(microsecond=0).isoformat()
    data["note"] = (
        "由 scripts/measure_ui_resources.py --write 生成。只有 totals 与具名条目参与棘轮比较；"
        "file:line 与 cache_notes 仅作定位，不参与比较。"
    )
    try:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(json.dumps(data, ensure_ascii=False, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    except OSError as error:
        print(f"measure_ui_resources: 无法写入基线 {path}：{error}", file=sys.stderr)
        return 1
    totals = report["totals"]
    print(
        f"已写入基线：{path}\n"
        f"常驻 timer {totals['resident_timers']}（采样器 {totals['sampler_timers']}）"
        f"，链路 {len(report['chains'])}，缓存上限 {totals['capped_caches']}"
        f"，进程 {totals['processes']}，服务 {totals['services']}，子进程启动文件 {totals['spawn_files']}"
    )
    return 0


def check(path: Path, report: dict) -> int:
    if not path.is_file():
        print(f"measure_ui_resources: 基线不存在：{path}（先运行 --write）", file=sys.stderr)
        return 1
    try:
        baseline = json.loads(read_text(path))
    except json.JSONDecodeError as error:
        print(f"measure_ui_resources: 基线 JSON 无法解析：{error}", file=sys.stderr)
        return 1
    drift, hints = compare(baseline, report)
    for line in drift:
        print(f"FAIL {line}", file=sys.stderr)
    for line in hints:
        print(f"HINT {line}", file=sys.stderr)
    print(f"UI resource budget: {len(drift)} drift, {len(hints)} hint")
    return 1 if drift else 0


def self_test() -> int:
    """三个反向用例 + 一个正向对照，全部在临时目录构造，不碰工作树。"""
    timer_header = "    QTimer timer_;\n"
    cache_line = "namespace { QCache<QString, NodeLocation> locations({cap}); }\n"

    def make_tree(root: Path, timers: int, cap: int) -> None:
        app = root / "src" / "app"
        ui = root / "src" / "ui"
        app.mkdir(parents=True, exist_ok=True)
        ui.mkdir(parents=True, exist_ok=True)
        header = "class HomeMetrics {\n" + timer_header * max(timers, 0)
        if timers > 1:
            header += "    QTimer extraTimer_;\n"
        header += "};\n"
        (app / "HomeMetrics.h").write_text(header, encoding="utf-8")
        source = "HomeMetrics::HomeMetrics() {\n" + "    timer_.setInterval(2000);\n"
        if timers > 1:
            source += "    extraTimer_.setInterval(3000);\n"
        source += "}\n"
        (app / "HomeMetrics.cpp").write_text(source, encoding="utf-8")
        (ui / "NodePresentation.cpp").write_text(cache_line.replace("{cap}", str(cap)), encoding="utf-8")

    with tempfile.TemporaryDirectory() as temporary:
        base = Path(temporary) / "base"
        make_tree(base, timers=1, cap=1024)
        baseline = payload(build_report(base))

        # 正向对照：同一棵树与自己的基线比较必须零漂移。
        drift, hints = compare(baseline, build_report(base))
        if drift:
            print(f"self-test: 一致值被误判为漂移：{drift}", file=sys.stderr)
            return 1

        # 反向用例 1：多一个 timer 必须失败。
        more = Path(temporary) / "more"
        make_tree(more, timers=2, cap=1024)
        drift, _ = compare(baseline, build_report(more))
        if not any("HomeMetrics::extraTimer_" in line for line in drift):
            print(f"self-test: 多一个 timer 未被发现：{drift}", file=sys.stderr)
            return 1

        # 反向用例 2：少一个 timer 必须提示删除。
        fewer = Path(temporary) / "fewer"
        make_tree(fewer, timers=0, cap=1024)
        drift, hints = compare(baseline, build_report(fewer))
        if not any("HomeMetrics::timer_" in line for line in hints):
            print(f"self-test: 少一个 timer 未被提示：{hints}", file=sys.stderr)
            return 1

        # 反向用例 3：缓存上限增加必须失败。
        bigger = Path(temporary) / "bigger"
        make_tree(bigger, timers=1, cap=2048)
        drift, _ = compare(baseline, build_report(bigger))
        if not any("locations" in line and "1024" in line for line in drift):
            print(f"self-test: 缓存上限增加未被发现：{drift}", file=sys.stderr)
            return 1

        # 守卫：未归类的 timer 必须拒绝写基线（否则会写出"写了也过不了"的假基线）。
        refused = Path(temporary) / "refused.json"
        with contextlib.redirect_stderr(io.StringIO()):
            code = write_baseline(refused, build_report(more))
        if code == 0 or refused.exists():
            print("self-test: 存在未归类 timer 时仍写入了基线", file=sys.stderr)
            return 1

    # 工作树自检：当前 src/ 必须能完整归类（新增 timer 忘记登记链路会在这里失败）。
    try:
        live = build_report(ROOT)
    except ScanError as error:
        print(f"self-test: 当前工作树扫描失败：{error}", file=sys.stderr)
        return 1
    if live["totals"]["resident_timers"] == 0:
        print("self-test: 当前工作树没有扫描到任何常驻 timer", file=sys.stderr)
        return 1
    if live["unclassified"]:
        print(f"self-test: 当前工作树有未归类的 timer：{live['unclassified']}", file=sys.stderr)
        return 1
    if live["absent_chain_timers"]:
        print(f"self-test: CHAIN_MEMBERS 含已不存在的 timer：{live['absent_chain_timers']}", file=sys.stderr)
        return 1
    print(
        "UI resource budget self-test: OK"
        f"（工作树 resident_timers={live['totals']['resident_timers']},"
        f" samplers={live['totals']['sampler_timers']}, chains={len(live['chains'])}）"
    )
    return 0


def _configure_output() -> None:
    """被管道捕获时按 UTF-8 输出，避免中文被控制台代码页截成乱码；交互终端保持原编码。"""
    for stream in (sys.stdout, sys.stderr):
        try:
            if not stream.isatty():
                stream.reconfigure(encoding="utf-8")
        except (AttributeError, ValueError, OSError):
            pass


def main(argv: list[str] | None = None) -> int:
    _configure_output()
    parser = argparse.ArgumentParser(
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    parser.add_argument("--json", action="store_true", help="输出机器可读 JSON")
    parser.add_argument("--check", action="store_true", help="与基线比较，漂移即失败")
    parser.add_argument("--write", action="store_true", help="把当前值写入基线文件")
    parser.add_argument("--self-test", action="store_true", help="反向用例自检")
    parser.add_argument("--baseline", default=str(DEFAULT_BASELINE), help="基线文件路径（默认 tests/ui_resource_baseline.json）")
    args = parser.parse_args(argv)

    if args.self_test:
        return self_test()

    try:
        report = build_report(ROOT)
    except ScanError as error:
        print(f"measure_ui_resources: {error}", file=sys.stderr)
        return 1

    baseline = Path(args.baseline).resolve()
    if args.write:
        return write_baseline(baseline, report)
    if args.check:
        return check(baseline, report)
    if args.json:
        print(json.dumps(payload(report), ensure_ascii=False, indent=2, sort_keys=True))
        return 0
    printable(report)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
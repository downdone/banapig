#!/usr/bin/env python3
"""功能大纲与界面容器双向映射检查（原则 12，优化项 G）。

规则：
  1. `docs/requirements-traceability.md` 的「主容器映射」表每行必须给出一个主容器标识；
     可选的「次要入口」列只登记同一功能的次要容器（不重复主容器）。
  2. 容器标识必须来自 `src/ui/ContainerIds.h` 的登记值，或显式写 `infra`（非界面能力）。
  3. 每个登记容器要么被至少一个功能引用（主容器或次要入口），要么列入 RESERVED
     并写明原因。两侧都不占的容器视为孤儿。
  4. RESERVED 中的容器一旦被功能引用，必须从 RESERVED 删除。
  5. 功能不得映射到 RETIRED 容器（view:data / data:*，以及只作旧键别名的
     view:profiles）——主容器和次要入口都算；也不得新映射到待迁移旧容器。
     存量旧映射登记在 `tests/feature_outline_pending.txt`（PENDING 棘轮：只减不增）。

用法：
  python scripts/check_feature_outline.py
  python scripts/check_feature_outline.py --self-test
返回码：0 通过；1 有违例。
"""
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REGISTRY = ROOT / "src" / "ui" / "ContainerIds.h"
VIEW_IDS = ROOT / "src" / "ui" / "ViewIds.h"
OUTLINE = ROOT / "docs" / "requirements-traceability.md"
PENDING_BASELINE = ROOT / "tests" / "feature_outline_pending.txt"

CONSTANT = re.compile(r'inline\s+constexpr\s+char\s+(\w+)\[\]\s*=\s*"([^"]+)"\s*;')
ROW = re.compile(r"^\|\s*(F-[A-Z0-9-]+)\s*\|\s*`?([a-z:_-]+)`?\s*\|(.*)$", re.MULTILINE)
FEATURE_ROW = re.compile(r"^\|\s*(F-[A-Z0-9-]+)\s*\|", re.MULTILINE)
VIEW = re.compile(r"^inline\s+constexpr\s+int\s+(\w+)\s*=\s*(-?\d+)\s*;", re.MULTILINE)
DATA_TAB = re.compile(r"enum\s+class\s+DataTab\s*\{([^}]*)\}")
# 次要入口列里的反引号容器；`—` 等占位不计。
SECONDARY = re.compile(r"`([a-z:_-]+)`")

import container_taxonomy as taxonomy

# 退役容器的标识值：W3 起 Data 视图与四个页签不再有独立控件（ADR 0063）。
RETIRED_VALUES = set(taxonomy.RETIRED_VALUES)
# 待迁移旧容器：尚未退役，但映射须在 P2.4 迁走；迁移前新映射同样报错。
PENDING_MIGRATION_VALUES = set(taxonomy.PENDING_MIGRATION_VALUES)


def load_pending(path: Path) -> dict[str, str]:
    """读取旧映射 PENDING 基线：`功能号|容器|原因`。"""
    if not path.is_file():
        return {}
    entries: dict[str, str] = {}
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        parts = [part.strip() for part in line.split("|", 2)]
        if len(parts) < 3:
            continue
        entries[f"{parts[0]}|{parts[1]}"] = parts[2]
    return entries


def retired_row_findings(rows: list[tuple[str, str]],
                         pending: dict[str, str]) -> tuple[list[str], list[str]]:
    """返回（未入基线的映射问题, 命中基线的 PENDING 键）。"""
    problems: list[str] = []
    hits: list[str] = []
    for code, container in rows:
        if container in RETIRED_VALUES:
            kind = f"退役容器 {container}（W3 已退役，主容器须迁到对应独立页）"
        elif container in PENDING_MIGRATION_VALUES:
            kind = f"待迁移旧容器 {container}（P2.4 后只作旧键别名）"
        else:
            continue
        key = f"{code}|{container}"
        if key in pending:
            hits.append(key)
            continue
        problems.append(f"{code}: 功能映射到{kind}")
    return problems, hits


def stale_baseline(pending: dict[str, str], hits: list[str]) -> list[str]:
    """基线只减不增：映射已消失的条目必须从基线删除。

    保留失效条目会让基线看起来"仍有存量"，棘轮从此形同虚设；因此这是硬失败，
    不是提示。迁移完成后由实施者删除条目，脚本不允许悄悄放行。
    """
    return [f"PENDING 基线条目已失效：{key} 已不再映射到旧容器，"
            f"请从 tests/feature_outline_pending.txt 删除（基线只减不增）"
            for key in pending if key not in hits]

# 已登记但尚未被功能引用（主容器或次要入口）的容器。每条必须说明去向。
# G1 已把 U40 的 32 条任务并入主容器映射，对应条目在合并时逐条删除。
# P6：data:* 六个旧映射迁到独立页后，view:proxylogs / view:proxyconnections /
# view:proxytests 已是主容器；view:tunnellogs 已由日志功能的次要入口引用。条目均删除。
RESERVED: dict[str, str] = {
    "view:home": "结构性父容器：首页视图由 proxy:run 与 proxy:members 承载，功能引用这两个工作区页",
    "view:data": "结构性父容器：W3 已退役，旧 data:* 键由 RouteKey 归一化到独立页",
    "view:tunnel": "结构性父容器：隧道视图由 tunnel:run 与 tunnel:members 承载",
    "view:proxynodes": "占位视图：内容复用运行页成员锚点，ADR 0063 后续批次迁移后再登记功能映射",
    "view:tunnelpeers": "占位视图：内容复用运行页成员锚点，ADR 0063 后续批次迁移后再登记功能映射",
    "view:profiles": "旧键别名：影子配置页已退役，归一化到 view:proxyprofiles / view:tunnelprofiles",
    "view:tunnelprofiles": "结构性容器：隧道配置页，由 view:profiles@tunnel 归一化进入，功能映射主容器暂为 view:proxyprofiles",
}


def registry_values(text: str) -> dict[str, str]:
    """返回（标识 → 常量名）。"""
    return {value: name for name, value in CONSTANT.findall(text)}


def outline_rows(text: str) -> list[tuple[str, str, list[str]]]:
    """返回（功能号, 主容器, 次要入口列表）。"""
    section = text.split("## 主容器映射", 1)
    if len(section) < 2:
        return []
    rows: list[tuple[str, str, list[str]]] = []
    for code, container, rest in ROW.findall(section[1]):
        secondary = [value for value in SECONDARY.findall(rest)
                     if value != container]
        rows.append((code, container.strip("`"), secondary))
    return rows


def declared_features(text: str) -> list[str]:
    """需求主表里的全部功能编号（位于「主容器映射」之前）。"""
    head = text.split("## 主容器映射", 1)[0]
    return FEATURE_ROW.findall(head)


def view_ids(text: str) -> tuple[list[str], list[str]]:
    """返回（视图常量名，数据页签成员名）。"""
    names = [name for name, _ in VIEW.findall(text) if name not in {"DataTabCount", "Count"}]
    tabs: list[str] = []
    match = DATA_TAB.search(text)
    if match:
        for item in match.group(1).split(","):
            member = item.split("=", 1)[0].strip()
            if member:
                tabs.append(member)
    return names, tabs


def check(registry_text: str, outline_text: str, view_text: str,
          reserved: dict[str, str] | None = None,
          pending: dict[str, str] | None = None) -> tuple[list[str], list[str]]:
    reserved = RESERVED if reserved is None else reserved
    problems: list[str] = []
    pending = {} if pending is None else pending
    values = registry_values(registry_text)
    if not values:
        return ["ContainerIds.h 未解析到任何登记标识"], []
    rows = outline_rows(outline_text)
    if not rows:
        return ["需求映射缺少「主容器映射」表或表为空"], []

    # 双向：主表每个功能恰好一行映射，映射不得出现主表之外的功能。
    declared = declared_features(outline_text)
    if not declared:
        return ["需求主表未解析到任何功能编号"], []
    mapped = [code for code, _, _ in rows]
    for code in declared:
        if code not in mapped:
            problems.append(f"{code}: 需求主表有该功能，但「主容器映射」缺行")
        elif mapped.count(code) > 1:
            problems.append(f"{code}: 主容器映射重复")
    for code in mapped:
        if code not in declared:
            problems.append(f"{code}: 映射出现在主表之外，请先登记功能")

    # 注册表与代码绑定：视图常量与数据页签必须各自有对应标识。
    views, tabs = view_ids(view_text)
    if not views:
        problems.append("ViewIds.h 未解析到视图常量")
    for name in views:
        expected = f"view:{name.lower()}"
        if expected not in values:
            problems.append(f"{expected}: ViewIds.h 有 {name} 视图，但注册表缺对应标识")
    for value in values:
        if value.startswith("view:") and f"view:{value[5:]}" in {f"view:{n.lower()}" for n in views}:
            continue
        if value.startswith("view:") and views:
            problems.append(f"{value}: 注册表声明了该视图，但 ViewIds.h 中没有对应常量")
    for name in tabs:
        expected = f"data:{name.lower()}"
        if expected not in values:
            problems.append(f"{expected}: ViewIds.h 有 {name} 页签，但注册表缺对应标识")

    references: list[tuple[str, str]] = []
    for code, container, secondary in rows:
        for entry in [container, *secondary]:
            if entry == "infra":
                continue
            if entry not in values:
                problems.append(f"{code}: 未登记的容器标识 {entry}")
            if entry in reserved:
                problems.append(f"{code}: 引用了仍标记为预留的容器 {entry}，请从 RESERVED 删除登记")
            references.append((code, entry))

    referenced = {container for _, container in references}
    for value in sorted(values):
        if value == "infra" or value in referenced or value in RETIRED_VALUES:
            continue
        if value not in reserved:
            problems.append(f"{value}: 孤儿容器，既无功能引用也未登记原因")

    for value, reason in sorted(reserved.items()):
        if value not in values:
            problems.append(f"{value}: RESERVED 中的容器未在 ContainerIds.h 登记")
        if value in referenced:
            problems.append(f"{value}: 已被功能引用，必须从 RESERVED 删除")
        if len(reason.strip()) < 8:
            problems.append(f"{value}: RESERVED 理由过于空泛（需写明 U40 编号或去向）")

    # 退役检查覆盖主容器与次要入口，并按（功能, 容器）去重，避免同一行重复报错。
    retired_rows = list(dict.fromkeys(references))
    retired_problems, pending_hits = retired_row_findings(retired_rows, pending)
    problems.extend(retired_problems)
    return problems, pending_hits


def self_test() -> int:
    registry = ('inline constexpr char A[] = "view:a";\n'
                'inline constexpr char I[] = "infra";\n')
    retired_registry = registry + 'inline constexpr char D[] = "data:logs";\n'
    views = "inline constexpr int A = 0;\ninline constexpr int Count = 1;\n"
    good = "| F-1 | x |\n\n## 主容器映射\n\n| 功能 | 主容器 |\n|---|---|\n| F-1 | `view:a` |\n"
    problems, hits = check(registry, good, views, reserved={})
    if problems or hits:
        print(f"self-test: 合法映射被误判：{problems}", file=sys.stderr)
        return 1

    unknown = "| F-1 | x |\n\n## 主容器映射\n\n| 功能 | 主容器 |\n|---|---|\n| F-1 | `view:missing` |\n"
    problems, _ = check(registry, unknown, views, reserved={})
    if not problems:
        print("self-test: 未拦下未登记容器", file=sys.stderr)
        return 1

    # 主表有功能但映射缺行 —— 这是上一版漏掉的方向。
    missing_row = "| F-1 | x |\n| F-2 | y |\n\n## 主容器映射\n\n| 功能 | 主容器 |\n|---|---|\n| F-1 | `view:a` |\n"
    problems, _ = check(registry, missing_row, views, reserved={})
    if not problems:
        print("self-test: 未发现缺失映射行", file=sys.stderr)
        return 1

    # 注册表与 ViewIds 不一致。
    problems, _ = check(registry, good, "inline constexpr int B = 0;\ninline constexpr int Count = 1;\n", reserved={})
    if not problems:
        print("self-test: 未发现注册表与 ViewIds 不一致", file=sys.stderr)
        return 1

    # 功能映射到退役容器必须报错（P1.4a 反向检查）。
    retired = ("| F-1 | x |\n| F-2 | y |\n\n## 主容器映射\n\n| 功能 | 主容器 |\n|---|---|\n"
               "| F-1 | `data:logs` |\n| F-2 | `view:a` |\n")
    problems, hits = check(retired_registry, retired, views, reserved={})
    if not any("F-1" in item and "退役容器" in item for item in problems):
        print(f"self-test: 未拦下退役容器映射：{problems}", file=sys.stderr)
        return 1
    if hits:
        print("self-test: 无基线时仍判 PENDING", file=sys.stderr)
        return 1

    # 基线内的旧映射不得误报，且记为 PENDING。
    problems, hits = check(retired_registry, retired, views, reserved={},
                           pending={"F-1|data:logs": "W3 退役待迁移"})
    if problems or hits != ["F-1|data:logs"]:
        print(f"self-test: PENDING 基线未生效：{problems} hits={hits}", file=sys.stderr)
        return 1

    # 基线只覆盖旧行：新映射到退役容器仍必须报错。
    two_rows = ("| F-1 | x |\n| F-2 | y |\n| F-3 | z |\n\n## 主容器映射\n\n| 功能 | 主容器 |\n|---|---|\n"
                "| F-1 | `data:logs` |\n| F-2 | `data:logs` |\n| F-3 | `view:a` |\n")
    problems, hits = check(retired_registry, two_rows, views, reserved={},
                           pending={"F-1|data:logs": "W3 退役待迁移"})
    if not any("F-2" in item for item in problems) or hits != ["F-1|data:logs"]:
        print(f"self-test: 基线外的退役映射未被拦下：{problems}", file=sys.stderr)
        return 1

    # 基线按（功能, 容器）精确匹配：另一容器（data:logs）的存量条目不得豁免
    # data:traffic 的新映射。
    other_container = ("| F-1 | x |\n| F-2 | y |\n\n## 主容器映射\n\n| 功能 | 主容器 |\n|---|---|\n"
                       "| F-1 | `data:traffic` |\n| F-2 | `view:a` |\n")
    problems, hits = check(retired_registry, other_container, views, reserved={},
                           pending={"F-1|data:logs": "W3 退役待迁移"})
    if not any("F-1" in item and "退役容器 data:traffic" in item for item in problems):
        print(f"self-test: 基线条目跨容器误放行：{problems}", file=sys.stderr)
        return 1

    # 旧键别名（view:profiles）已随影子配置页退役：新映射按退役容器报错，
    # 文案以 taxonomy 的当前分类为准；存量映射入基线后放行并记为 PENDING。
    alias_registry = registry + 'inline constexpr char P[] = "view:profiles";\n'
    alias_views = views + "inline constexpr int Profiles = 1;\n"
    alias = ("| F-1 | x |\n| F-2 | y |\n\n## 主容器映射\n\n| 功能 | 主容器 |\n|---|---|\n"
             "| F-1 | `view:profiles` |\n| F-2 | `view:a` |\n")
    problems, hits = check(alias_registry, alias, alias_views, reserved={})
    if not any("F-1" in item and "退役容器 view:profiles" in item for item in problems):
        print(f"self-test: 未拦下退役别名容器映射：{problems}", file=sys.stderr)
        return 1
    if hits:
        print("self-test: 无基线时仍判 PENDING", file=sys.stderr)
        return 1
    problems, hits = check(alias_registry, alias, alias_views, reserved={},
                           pending={"F-1|view:profiles": "旧键别名待迁移"})
    if problems or hits != ["F-1|view:profiles"]:
        print(f"self-test: 退役别名基线未生效：{problems} hits={hits}", file=sys.stderr)
        return 1

    # 基线只减不增：映射消失后条目必须删除；无基线时不得误报。
    stale = stale_baseline({"F-1|data:logs": "W3 退役待迁移", "F-9|data:logs": "已迁移"},
                           ["F-1|data:logs"])
    if len(stale) != 1 or "F-9" not in stale[0] or "只减不增" not in stale[0]:
        print(f"self-test: 未拦下失效的 PENDING 基线：{stale}", file=sys.stderr)
        return 1
    if stale_baseline({}, ["F-2|data:logs"]):
        print("self-test: 无基线时误判失效条目", file=sys.stderr)
        return 1

    # 次要入口列：view:b 只作次要入口也算被引用（不报孤儿），且不重复主容器。
    registry_b = registry + 'inline constexpr char B[] = "view:b";\n'
    views_b = views + "inline constexpr int B = 1;\n"
    good_secondary = ("| F-1 | x |\n\n## 主容器映射\n\n| 功能 | 主容器 | 次要入口 |\n|---|---|---|\n"
                      "| F-1 | `view:a` | `view:b` |\n")
    problems, _ = check(registry_b, good_secondary, views_b, reserved={})
    if problems:
        print(f"self-test: 次要入口被误判：{problems}", file=sys.stderr)
        return 1
    problems, _ = check(registry_b, good.replace("| F-1 | `view:a` |", "| F-1 | `view:a` | — |"),
                        views_b, reserved={})
    if not any("view:b" in item and "孤儿" in item for item in problems):
        print(f"self-test: 未发现只登记在注册表的孤儿容器：{problems}", file=sys.stderr)
        return 1
    problems, _ = check(registry_b, good_secondary, views_b,
                        reserved={"view:b": "仍标记预留，但已被功能引用"})
    if not any("view:b" in item and "已被功能引用" in item for item in problems):
        print(f"self-test: 次要入口未触发 RESERVED 收缩：{problems}", file=sys.stderr)
        return 1

    # 次要入口同样不得指向退役容器（主容器与次要入口一体检查）。
    retired_secondary = ("| F-1 | x |\n| F-2 | y |\n\n## 主容器映射\n\n| 功能 | 主容器 | 次要入口 |\n|---|---|---|\n"
                         "| F-1 | `view:a` | `data:logs` |\n| F-2 | `view:a` | — |\n")
    problems, hits = check(retired_registry, retired_secondary, views, reserved={})
    if not any("F-1" in item and "退役容器" in item for item in problems):
        print(f"self-test: 未拦下次要入口映射到退役容器：{problems}", file=sys.stderr)
        return 1
    if hits:
        print("self-test: 退役次要入口无基线时仍判 PENDING", file=sys.stderr)
        return 1

    print("Feature outline self-test: OK")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        return self_test()

    pending = load_pending(PENDING_BASELINE)
    problems, pending_hits = check(
        REGISTRY.read_text(encoding="utf-8", errors="replace"),
        OUTLINE.read_text(encoding="utf-8", errors="replace"),
        VIEW_IDS.read_text(encoding="utf-8", errors="replace"),
        pending=pending,
    )
    problems.extend(stale_baseline(pending, pending_hits))
    for problem in problems:
        print(problem, file=sys.stderr)
    print(f"Feature outline: {'OK' if not problems else f'{len(problems)} problems'}"
          f"（{len(pending_hits)} 行旧映射在 PENDING 基线）")
    return 1 if problems else 0


if __name__ == "__main__":
    raise SystemExit(main())
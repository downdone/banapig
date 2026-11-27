#!/usr/bin/env python3
"""校验容器绑定：每个可绑定容器恰好绑定一次，且只经常量绑定。

判据（任一不满足即失败）：
1. `bindContainer(..., ContainerIds::X)` 里的 X 必须在 ContainerIds.h 中声明；
2. 视图根必须绑定；
3. 声明的可绑定容器不得漏绑（路由状态、infra 与 RETIRED 退役容器除外）；
4. 同一容器不得绑两次、不得跨文件重复绑定，退役容器不得再绑定；
5. 不得直接传字面量，必须传 ContainerIds 常量。
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CONSTANT = re.compile(r'inline constexpr char (\w+)\[\] = "([^"]+)"')
BIND = re.compile(r"bindContainer\(\s*[^,]+,\s*ContainerIds::(\w+)\s*\)")
BIND_LITERAL = re.compile(r'bindContainer\(\s*[^,]+,\s*"([^"]+)"\s*\)')
# 直接传字面量：绕过了常量，改常量时不会同步。

# 视图根：从功能编号能直达的最小单位。
# W3 起 Data 视图退役，四个数据页签改为工作区独立页，各自成为视图根。
REQUIRED = {"Home", "Profiles", "Rules", "Settings", "Overview", "Tunnel",
            "ProxyConnections", "ProxyTests", "ProxyLogs", "TunnelLogs"}

# 退役容器：W3 起 Data 视图及其四个页签不再有独立控件。
# 标识仍留在 ContainerIds.h（旧 data:* 路由键与"不可寻址"回归断言要按名字引用），
# 但不再参与绑定门禁；退役原因见 ADR 0063 与 docs/design/workspace-pages-plan.md §六。
RETIRED = {"Data", "DataTraffic", "DataConnections", "DataTests", "DataLogs"}

import container_taxonomy as taxonomy

# 路由状态（工作区锚点、设置任务筛选）与 infra 不产生独立控件，见 taxonomy。
_ROUTE_STATE_KEYS = {"".join(part.capitalize() for part in name.split(":"))
                     for name in taxonomy.ROUTE_STATES}
ROUTE_ONLY = _ROUTE_STATE_KEYS | {"ProxyRun", "ProxyMembers", "TunnelRun", "TunnelMembers", "Infra"}


def known_ids(root: Path) -> dict[str, str]:
    text = (root / "src" / "ui" / "ContainerIds.h").read_text(encoding="utf-8")
    return {name: value for name, value in CONSTANT.findall(text)}


def bound_ids(root: Path) -> dict[str, list[str]]:
    found: dict[str, list[str]] = {}
    for path in sorted((root / "src" / "ui").rglob("*.cpp")):
        for name in BIND.findall(path.read_text(encoding="utf-8", errors="replace")):
            found.setdefault(name, []).append(path.name)
    return found


def literal_bounds(root: Path) -> list[str]:
    hits: list[str] = []
    for path in sorted((root / "src" / "ui").rglob("*.cpp")):
        for value in BIND_LITERAL.findall(path.read_text(encoding="utf-8", errors="replace")):
            hits.append(f"{path.name}: bindContainer 用了字面量 \"{value}\"，应传 ContainerIds 常量")
    return hits


def check(root: Path) -> tuple[list[str], list[str]]:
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
        if name in RETIRED:
            problems.append(f"退役容器不得再绑定：ContainerIds::{name}（{bound[name][0]}）")
    problems.extend(literal_bounds(root))
    pending = sorted(name for name in known
                     if name not in bound and name not in ROUTE_ONLY and name not in RETIRED)
    problems.extend(f"容器未绑定：ContainerIds::{name}" for name in pending)
    return problems, pending


def run(root: Path) -> int:
    problems, pending = check(root)
    for line in problems:
        print(line, file=sys.stderr)
    print(f"Container binding: {len(problems)} findings, {len(pending)} 未绑定（待后续切片）")
    if pending:
        print("  未绑定：" + "、".join(pending), file=sys.stderr)
    return 1 if problems else 0


def self_test() -> int:
    import tempfile

    root = Path(tempfile.mkdtemp(prefix="mlash-bind-"))
    (root / "src" / "ui").mkdir(parents=True)
    ids = root / "src" / "ui" / "ContainerIds.h"
    ids.write_text(
        'inline constexpr char Home[] = "view:home";\n'
        'inline constexpr char Profiles[] = "view:profiles";\n',
        encoding="utf-8",
    )
    src = root / "src" / "ui" / "Page.cpp"
    body = "void f() { bindContainer(home, ContainerIds::Home); }\n"
    src.write_text(body, encoding="utf-8")

    problems, _ = check(root)
    if not any("Profiles" in p for p in problems):
        print("self-test: 未发现缺失的必需容器", file=sys.stderr)
        return 1

    # 重复绑定必须失败
    other = root / "src" / "ui" / "Other.cpp"
    other.write_text("void g() { bindContainer(home2, ContainerIds::Home); }\n", encoding="utf-8")
    problems, _ = check(root)
    if not any("多次" in item for item in problems):
        print("self-test: 未发现重复绑定", file=sys.stderr)
        return 1
    other.unlink()

    # 字面量绑定必须失败
    src.write_text(
        'void f() { bindContainer(home, ContainerIds::Home); '
        'bindContainer(profiles, "view:profiles"); }\n',
        encoding="utf-8",
    )
    problems, _ = check(root)
    if not any("字面量" in item for item in problems):
        print("self-test: 未发现字面量绑定", file=sys.stderr)
        return 1
    src.write_text(body, encoding="utf-8")
    src.write_text(body + "void g() { bindContainer(x, ContainerIds::Ghost); }\n", encoding="utf-8")
    problems, _ = check(root)
    if not any("Ghost" in p for p in problems):
        print("self-test: 未发现不存在的标识", file=sys.stderr)
        return 1

    src.write_text(
        body
        + "void g() { bindContainer(x, ContainerIds::Ghost); }\n"
        + "void h() { bindContainer(y, ContainerIds::Profiles); }\n",
        encoding="utf-8",
    )
    problems, _ = check(root)
    if not any("Ghost" in p for p in problems):
        print("self-test: 不存在的标识未被判违例", file=sys.stderr)
        return 1
    if any("Profiles" in p for p in problems):
        print("self-test: 合法绑定被误报", file=sys.stderr)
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
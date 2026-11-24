#!/usr/bin/env python3
"""断言界面容器绑定是真实且受控的。

两条判据：
1. 代码里出现的 `bindContainer(..., ContainerIds::X)` 必须对应 ContainerIds.h 里真实存在的常量
   （防止拼错名字后"看起来绑定了"）。
2. 七个视图根必须绑定——它们是"从功能定位到代码"的入口，缺一个就断链。

其余容器当前未绑定，只报告不失败（U3a 的后续切片逐个补齐）。
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CONSTANT = re.compile(r'inline constexpr char (\w+)\[\] = "([^"]+)"')
BIND = re.compile(r"bindContainer\(\s*[^,]+,\s*ContainerIds::(\w+)\s*\)")

# 视图根：从功能编号能直达的最小单位。
REQUIRED = {"Home", "Profiles", "Rules", "Data", "Settings", "Overview", "Tunnel"}

# 这些标识是"路由状态"而不是独立控件：Run/Members 是同一视图的不同锚点，
# 绑定它们会制造一个控件对应两个容器的假模型，因此不要求绑定。
ROUTE_ONLY = {
    "ProxyRun", "ProxyMembers", "TunnelRun", "TunnelMembers", "Infra",
    # 设置任务不是独立控件：openSettingsTask 复用设置页、只按字段集过滤行，
    # 绑定它们会把"同一页的不同筛选状态"当成不同容器。
    "SettingsStartup", "SettingsNetwork", "SettingsEngine", "SettingsTools",
    "SettingsBackup", "SettingsTun", "SettingsAbout", "SettingsHotkeys",
}


def known_ids(root: Path) -> dict[str, str]:
    text = (root / "src" / "ui" / "ContainerIds.h").read_text(encoding="utf-8")
    return {name: value for name, value in CONSTANT.findall(text)}


def bound_ids(root: Path) -> dict[str, list[str]]:
    found: dict[str, list[str]] = {}
    for path in sorted((root / "src" / "ui").rglob("*.cpp")):
        for name in BIND.findall(path.read_text(encoding="utf-8", errors="replace")):
            found.setdefault(name, []).append(path.name)
    return found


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
    pending = sorted(name for name in known if name not in bound and name not in ROUTE_ONLY)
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
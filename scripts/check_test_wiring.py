#!/usr/bin/env python3
"""断言每个 UI 用例槽都被某个 add_test 引用，且没有用例被两个目标重复引用。

只读解析，不依赖构建产物：新克隆即可运行。
未接线的用例必须登记在 tests/unwired_ui_cases.txt（棘轮，只删不加）。
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SLOT = re.compile(r"(?m)^\s{4}void (\w+)\(\)")

# 由 QTest 提供、不需要接线的方法。
QT_METHODS = {"initTestCase", "cleanupTestCase", "init", "cleanup"}


def strip_comments(text: str) -> str:
    """去掉行内注释（尊重字符串字面量），避免注释里的内容被当成真实参数。

    CMake 会把 `... readOnlyAlarmKeepsFailureDetails # 注释` 的注释部分忽略，
    若这里只删整行注释，行尾注释会被误算成一个用例名，从而掩盖未接线。
    """
    out = []
    for line in text.splitlines():
        quoted = False
        cut = len(line)
        for index, char in enumerate(line):
            if char == '"':
                quoted = not quoted
            elif char == "#" and not quoted:
                cut = index
                break
        out.append(line[:cut])
    return "\n".join(out)


def add_test_cases(cmake_text: str, executable: str) -> list[tuple[str, list[str]]]:
    """返回 [(测试名, 用例名列表)]，只包含引用了目标可执行文件的 add_test。

    用例名在 CMakeLists 里是裸词（不引号），因此按空白切分后再过滤；
    `-o <path>` 之后的内容不属于用例名。
    """
    text = strip_comments(cmake_text)
    results: list[tuple[str, list[str]]] = []
    index = 0
    while True:
        start = text.find("add_test(", index)
        if start < 0:
            break
        depth = 0
        end = start + len("add_test(")
        while end < len(text):
            if text[end] == "(":
                depth += 1
            elif text[end] == ")":
                if depth == 0:
                    break
                depth -= 1
            end += 1
        body = text[start:end]
        index = end
        if executable not in body:
            continue
        name = re.search(r"NAME\s+(\w+)", body)
        tail = body.split(executable, 1)[1]
        tail = tail.split("-o", 1)[0]
        cases = [token for token in tail.split() if re.fullmatch(r"[A-Za-z]\w+", token)]
        results.append((name.group(1) if name else "?", cases))
    return results


DEREF = re.compile(r"findChild<[^>]+>\([^)]*\)->")


def deref_count(root: Path) -> int:
    total = 0
    for path in sorted((root / "tests").glob("*.cpp")):
        total += len(DEREF.findall(path.read_text(encoding="utf-8", errors="replace")))
    return total


def check_deref(root: Path, baseline_path: Path) -> list[str]:
    """棘轮：findChild(...)-> 的写法只许减少。

    取不到子控件时直接解引用会让测试进程崩溃；新代码应用 requireChild。
    """
    problems: list[str] = []
    actual = deref_count(root)
    if not baseline_path.is_file():
        return [f"缺少棘轮文件：{baseline_path.name}（用 --write-deref-baseline 生成）"]
    baseline = int(baseline_path.read_text(encoding="utf-8").strip() or 0)
    if actual > baseline:
        problems.append(f"未校验的 findChild(...)-> 从 {baseline} 增到 {actual}，请改用 requireChild")
    elif actual < baseline:
        print(f"提示：findChild(...)-> 已降到 {actual}，可用 --write-deref-baseline 收紧棘轮", file=sys.stderr)
    return problems

def load_ratchet(path: Path) -> set[str]:
    if not path.is_file():
        return set()
    allowed = set()
    for line in path.read_text(encoding="utf-8").splitlines():
        line = line.split("#", 1)[0].strip()
        if line:
            allowed.add(line)
    return allowed


def analyse(root: Path, source: str = "UiTests.cpp", executable: str = "banapig_ui_tests") -> tuple[list[str], list[str], list[str]]:
    slots = SLOT.findall((root / "tests" / source).read_text(encoding="utf-8"))
    slots = [name for name in dict.fromkeys(slots) if name not in QT_METHODS]
    cmake = (root / "CMakeLists.txt").read_text(encoding="utf-8")
    blocks = add_test_cases(cmake, executable)
    referenced: dict[str, list[str]] = {}
    for test_name, cases in blocks:
        for case in cases:
            if re.fullmatch(r"[A-Za-z]\w+", case):
                referenced.setdefault(case, []).append(test_name)
    unwired = [slot for slot in slots if slot not in referenced]
    duplicated = [case for case, owners in referenced.items() if len(set(owners)) > 1]
    unknown = [case for case in referenced if case not in slots]
    return unwired, duplicated, unknown


def run(root: Path, ratchet_path: Path) -> int:
    unwired, duplicated, unknown = analyse(root)
    allowed = load_ratchet(ratchet_path)
    problems: list[str] = []
    for case in unwired:
        if case not in allowed:
            problems.append(f"未接线用例：{case}（接到某个 add_test，或登记到 {ratchet_path.name}）")
    for case in sorted(allowed):
        if case not in unwired:
            problems.append(f"已接线但仍在棘轮清单，请删除：{case}")
    for case in duplicated:
        problems.append(f"被多个 add_test 重复引用：{case}")
    for case in unknown:
        problems.append(f"add_test 引用了不存在的用例：{case}")
    # Split suites must enumerate every slot once; no debt exemptions apply to their partitions.
    for source, executable in (("WorkflowDepthTests.cpp", "banapig_workflow_depth_tests"), ("CoreUpdateTests.cpp", "banapig_core_update_tests")):
        if not (root / "tests" / source).exists():
            continue
        missing, repeated, invalid = analyse(root, source, executable)
        problems.extend(f"{source}: {kind}: {case}" for kind, cases in (("unwired", missing), ("duplicated", repeated), ("unknown", invalid)) for case in cases)
    problems.extend(check_deref(root, root / "tests" / "findchild_deref_baseline.txt"))
    for line in problems:
        print(line, file=sys.stderr)
    print(
        f"UI test wiring: {len(unwired)} unwired, {len(duplicated)} duplicated, "
        f"{len(unknown)} unknown, {len(problems)} findings"
    )
    return 1 if problems else 0


def self_test() -> int:
    import tempfile

    root = Path(tempfile.mkdtemp(prefix="banapig-wiring-"))
    (root / "tests").mkdir(parents=True)
    (root / "tests" / "UiTests.cpp").write_text(
        "class UiTests : public QObject {\n"
        "    void wiredCase() {}\n"
        "    void orphanCase() {}\n"
        "    void sharedCase() {}\n"
        "};\n",
        encoding="utf-8",
    )
    (root / "tests" / "findchild_deref_baseline.txt").write_text("0\n", encoding="utf-8")
    cmake = root / "CMakeLists.txt"
    ratchet = root / "unwired.txt"

    def write(body: str) -> None:
        cmake.write_text(body, encoding="utf-8")

    # ① 全部接线、无重复
    write(
        'add_test(NAME a COMMAND banapig_ui_tests wiredCase sharedCase -o "x.xml,xml")\n'
        'add_test(NAME b COMMAND banapig_ui_tests orphanCase -o "x.xml,xml")\n'
    )
    if analyse(root)[:2] != ([], []):
        print("self-test: 全部接线时不应有未接线或重复", file=sys.stderr)
        return 1

    # ② 出现未接线 → 必须识别
    write('add_test(NAME a COMMAND banapig_ui_tests wiredCase sharedCase -o "x.xml,xml")\n')
    if analyse(root)[0] != ["orphanCase"]:
        print("self-test: 未识别未接线用例", file=sys.stderr)
        return 1
    ratchet.write_text("orphanCase\n", encoding="utf-8")
    if run(root, ratchet) != 0:
        print("self-test: 登记棘轮后仍失败", file=sys.stderr)
        return 1
    ratchet.write_text("", encoding="utf-8")
    if run(root, ratchet) != 1:
        print("self-test: 清空棘轮后应当失败", file=sys.stderr)
        return 1

    # ③ 重复接线 → 必须识别
    write(
        'add_test(NAME a COMMAND banapig_ui_tests wiredCase sharedCase -o "x.xml,xml")\n'
        'add_test(NAME b COMMAND banapig_ui_tests orphanCase sharedCase -o "x.xml,xml")\n'
    )
    if analyse(root)[1] != ["sharedCase"]:
        print("self-test: 未识别重复接线", file=sys.stderr)
        return 1

    # ④ 行尾注释里的名字不得被当作接线
    write(
        'add_test(NAME a COMMAND banapig_ui_tests wiredCase sharedCase # ghostFromComment\n'
        '    -o "x.xml,xml")\n'
    )
    if analyse(root)[0] != ["orphanCase"]:
        print("self-test: 行尾注释中的名字被误算为接线", file=sys.stderr)
        return 1
    if "ghostFromComment" in analyse(root)[1]:
        print("self-test: 行尾注释中的名字被误算为重复", file=sys.stderr)
        return 1

    if run(root, root / "missing.txt") != 1:
        print("self-test: 缺失棘轮文件应当失败", file=sys.stderr)
        return 1

    # findChild 棘轮必须咬人：新增一处未校验解引用即失败，收紧到实际值才通过。
    (root / "tests" / "deref_case.cpp").write_text(
        'void h() { findChild<QWidget*>("x")->show(); }\n', encoding="utf-8")
    ratchet_baseline = root / "tests" / "findchild_deref_baseline.txt"
    ratchet_baseline.write_text("0\n", encoding="utf-8")
    if not check_deref(root, ratchet_baseline):
        print("self-test: 未拦下新增的 findChild(...)->", file=sys.stderr)
        return 1
    ratchet_baseline.write_text("1\n", encoding="utf-8")
    if check_deref(root, ratchet_baseline):
        print("self-test: 棘轮与实际值一致时仍报错", file=sys.stderr)
        return 1
    if not check_deref(root, root / "missing_baseline.txt"):
        print("self-test: 缺失 findChild 棘轮文件应当失败", file=sys.stderr)
        return 1

    # The same parser guards explicitly partitioned executables, including duplicate/unknown slots.
    write('add_test(NAME partition COMMAND fixture_tests wiredCase sharedCase orphanCase -o "x.xml,xml")')
    assert analyse(root, "UiTests.cpp", "fixture_tests") == ([], [], [])
    write('add_test(NAME a COMMAND fixture_tests wiredCase sharedCase -o "a.xml,xml")\n'
          'add_test(NAME b COMMAND fixture_tests sharedCase unknownCase -o "b.xml,xml")')
    assert analyse(root, "UiTests.cpp", "fixture_tests") == (["orphanCase"], ["sharedCase"], ["unknownCase"])
    print("UI test wiring self-test: OK")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--self-test", action="store_true")
    parser.add_argument("--write-deref-baseline", action="store_true")
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    if args.write_deref_baseline:
        (args.root / "tests" / "findchild_deref_baseline.txt").write_text(
            str(deref_count(args.root)) + "\n", encoding="utf-8")
        print("findChild deref baseline updated:", deref_count(args.root))
        return 0
    if args.self_test:
        return self_test()
    return run(args.root, args.root / "tests" / "unwired_ui_cases.txt")


if __name__ == "__main__":
    raise SystemExit(main())
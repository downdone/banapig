# 移植指南（ADAPTING）

这个文件解决什么问题：把套件接到新项目时，明确只需替换哪 8 个变量、每个变量如何确定，避免把 Mlash 的路径、阈值与字体假设整包搬过去。

> 用法：逐节替换并把"新项目取值"填进项目自己的规范文档；8 项全部有值才允许启用门禁。
> 默认值来自 Mlash（Qt 6 Widgets 案例），仅作参考，不是推荐值。

## 1. token 来源文件

- **默认值**：`src/ui/design/UiDesignTokens.h` 与 `UiTheme`（`docs/design/ui-component-specification.md` §1）。
- **如何确定**：全局搜颜色/字号/间距/圆角/图标的唯一定义处；必须恰好一处，且所有消费点只引用它。
- **不换会怎样**：模板与门禁指向不存在的文件，"值来自 token"的结论无法核对，C3 白名单失去依据。

## 2. 扫描目录

- **默认值**：脚本参数 `--root` 默认 `src`；Mlash 实际传 `src/ui`，且必须含 `*.h`（`scripts/check_ui_component_spec.py`）。
- **如何确定**：选 UI 层根目录，排除生成代码、第三方与 `build/`；头文件必须在内。
- **不换会怎样**：漏头文件会让规则形同虚设——Mlash 的 `numeric-icon` 曾只扫 `*.cpp`，改 `rglob` 后立刻报出 `GroupPickerPopup.h:41`（方法正文 §5）。

## 3. 基线路径

- **默认值**：脚本参数 `--baseline` 默认 `tests/component_spec_baseline.txt`；Mlash 原名 `tests/ui_component_spec_baseline.txt`。
- **如何确定**：放在入库的测试目录，CI 只读、刷新需人工执行并写理由；不要放 `build/`。
- **不换会怎样**：找不到基线会把全部存量当新增（门禁首日全红），或基线被清理导致棘轮静默失效。

## 4. 门禁注册方式

- **默认值**：CMake `add_test` 两条——`<name>` 与 `<name>_self_test`，并进统一测试脚本与门禁清单；Mlash 注册为 `ui_component_spec` / `ui_component_spec_self_test`（`docs/design/ui-component-specification.md` §9 S4）。
- **如何确定**：找到项目唯一测试入口，先注册正例再加自检，确认 CI 日志里能看到两者。
- **不换会怎样**：脚本存在但无人执行；Mlash 的 `ci_smoke.ps1` 因残留 `throw` 恒失败却无人发现，因为没有门禁读取它（`docs/verification-report.md`）。

## 5. 阈值来源

- **默认值**：间距网格 `{0,4,8,12,16,24,32}`、独立图标按钮 ≥32 DIP、正文 ≥4.5:1、交互边界/焦点 ≥3:1（`docs/design/ui-component-specification.md` §1.1、方法正文 §2.6/§2.8）。
- **如何确定**：从产品规格、无障碍标准或设计系统取唯一来源，写进规范；脚本常量与之一一对应。
- **不换会怎样**：阈值散落在文档、脚本与截图里，门禁与规范对不上，审计无法判定"是否达标"。

## 6. 语言/字体栈

- **默认值**：C++20 + Qt 6 Widgets + QSS；字号单位 pt，五级 9/10.5/11.5/13/15（`docs/design/ui-component-specification.md` §1.2）。
- **如何确定**：先固定 toolkit 与字号单位（pt / px / dp / dip），再据实际写法调整 C2 正则与豁免文件。
- **不换会怎样**：正则匹配不到新写法（如 SwiftUI 的 `.font(.system(size:))`），C2 恒绿，门禁变成装饰。

## 7. 例外与白名单

- **默认值**：字体豁免 `UiTheme.cpp`；C3 白名单 `{1,14,16,18,22,32}`；C1 hairline `{1,2}`（`scripts/check_ui_component_spec.py`）。
- **如何确定**：每个例外写明对象、理由、到期条件，并由脚本参数传入；删除文件时同步删条目。
- **不换会怎样**：主题实现被误报，或白名单退化为无理由永久豁免（方法正文 §5"白名单"条）。

## 8. 状态矩阵容器清单

- **默认值**：每页/每抽屉/每弹窗一行，共 32 个容器 × 10 态（Mlash：`docs/design/ui-state-matrix.md`，引自已 `ui-method.md` §2.4）。
- **如何确定**：枚举可独立寻址、可独立验证的容器；每行必须有 owner 与状态标记选择器。
- **不换会怎样**：沿用旧项目清单会让覆盖率虚高，新容器从未被覆盖却显示"已达标"。

## 接完后的最小验证

1. `python <gate_script> --self-test` 必须 exit 0 且真的能咬住注入违例。
2. 在扫描目录注入 1 条违例 → 门禁 exit 1；移除 → exit 0。
3. 基线缺失/为空时首跑必须失败或明确提示先 `--write-baseline`，不能静默通过。

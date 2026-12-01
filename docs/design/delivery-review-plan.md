# 本次交付复核方案

对象：`feature/showroom-overhaul` 分支上 U0–U10 整改的最终结果。
依据：`docs/engineering/delivery-principles.md`（VP1–VP10）。

方案的目标不是"再确认一遍结论"，而是**主动尝试推翻结论**。凡推翻不了、且证据可复跑的，才允许写"达成"。

## 事实核对表

本表把方案里**引用既有代码的每一条事实**绑定到可执行核对。`scripts/check_doc_claims.py` 逐行验证；
数值抄错、接口不存在、能力判断错误都会在此失败。**新增断言必须进表，否则等于没被核对。**

| 断言 | 核对 | 期望 |
|---|---|---|
| 资格模式禁止写系统代理 | line:src/diagnostics/QualificationRun.cpp:27 | writeProxy |
| 资格模式看门狗 45 秒 | line:src/diagnostics/QualificationRun.cpp:58 | 45000 |
| 默认平台不支持 TUN 服务 | line:src/platform/PlatformServices.h:31 | tunServiceInfo |
| processMetrics 用 QUERY_INFORMATION 取句柄 | line:src/platform/windows/ProcessMetrics.cpp:15 | PROCESS_QUERY_INFORMATION |
| 托盘交互阈值 ≤ 100 ms | line:scripts/release_gate.py:224 | > 100 |
| 客户端私有内存上限 55 MiB | line:scripts/release_gate.py:184 | > 55 |
| 托盘空闲 CPU 上限 0.5% | line:scripts/release_gate.py:184 | .5 |
| 内核就绪上限 5000 ms | line:scripts/release_gate.py:184 | 5000 |
| CPU 百分比按逻辑核数归一 | line:scripts/qualification_summary.py:71 | logical |
| 十分钟证据门槛 ≥600 秒 | line:scripts/qualification_summary.py:75 | >= 600 |
| 增长判据含"首末四分位差 ≤8 MiB" | line:scripts/qualification_summary.py:79 | last_vs_first_quarter_mib |
| 源码中没有 frameSwapped 信号 | grep:src:frameSwapped | 0 |
| 源码中没有显式 timeBeginPeriod | grep:src:timeBeginPeriod | 0 |
| 现有 CLI 是 --qualification-seconds | line:src/main.cpp:63 | qualification-seconds |
| 资格运行要求 data-dir 与报告路径 | line:src/main.cpp:70 | qualification-report |

## 一、组织方式

三路并行、互不重叠，各自只读；每路必须**交叉核验另一路的一个结论**，防止三路共同遗漏。

| 路 | 覆盖 | 必做 |
|---|---|---|
| A 门禁路 | 14 条 UI/结构门禁 + 4 条架构/文档校验 | 逐个跑 `--self-test`；对至少 4 条做临时根反向注入 |
| B 代码路 | 投影/路由/容器/页面四处核心改动 | 对 6 条关键用例做"回退推演"；扫 VP2/VP3/VP7 三类缝隙 |
| C 声明路 | 交付结论、未验登记、文档一致性 | 把交付表每一行映射到命令并复跑；核对未验项是否被写成完成 |

**对抗性要求**：评审者必须主动构造能让结论不成立的反例；推演不出来时，明确写"无法证伪，原因 X"，不得默认通过。

**禁止事项**：改仓库文件（临时实验放 `%TEMP%`）；构建；跑完整 ctest；引用他人转述代替自己复跑。

## 二、阶段

### 阶段 0：基线冻结（5 分钟）

```powershell
git rev-parse --short HEAD          # 记录 HEAD
git status --porcelain | measure    # 必须为 0
```

- 确认 `build/windows-mingw/bin/*.exe` 的修改时间**晚于全部编译输入**（`src/**`、`tests/**` 的 `.cpp/.h`）。
  脚本（`scripts/*.py`）不参与编译，不得计入比较，否则改一次脚本就永远"必须重建"。
  `CMakeLists.txt` 的变更通过 `ctest -N` 的登记条数验证；否则判定"二进制不代表 HEAD"，停止复核。
- 记录到报告首行：`HEAD=<sha> 工作树=干净 二进制=<时间>`。

**通过标准**：工作树干净且二进制新于源码。

### 阶段 1：证据复跑（15 分钟）

| 检查 | 命令 | 通过标准 |
|---|---|---|
| 全量回归 | `ctest`（由执行人跑，评审者读 `LastTest.log`） | 0 failed；记录"登记 N 条 / 执行 M 条 / 禁用 K 条"三个数 |
| 门禁 | 逐个跑 18 条 | 全部 exit 0 |
| 冒烟 | `Banapig.exe --smoke-test --screenshots-dir <tmp>` | exit 0；`page-routes.json` 条数 = `scripts/smoke-units.json` |
| 出包冒烟 | `scripts/package.ps1` → `scripts/ci_smoke.ps1` | exit 0；`runtime.json` `tls_available=true`；产物文件数一致 |

**通过标准**：四项全部满足，且数字之间自洽（例如报告写"96 执行"就必须与 ctest 输出一致）。

### 阶段 2：门禁咬人性（20 分钟，A 路）

对每条判据构造违例，确认 exit≠0。至少覆盖四类：

| 构造 | 期望 |
|---|---|
| 状态矩阵写一个不存在的选择器 | `check_ui_states.py` exit 1 |
| 同一容器绑两次 / 传字面量 / 漏绑 | `check_container_binding.py` exit 1（三种各一次） |
| 加一个未接线测试槽 | `check_test_wiring.py` exit 1 |
| 样式表写 `border-radius: 8px` | `check_ui_tokens.py` exit 1 |
| 去掉某控件 `setAccessibleName` | `check_a11y_names.py` exit 1 |

另需确认：**每条门禁的 `--self-test` 都存在、都被 CI 调用、且自检里至少有一个"构造违例→期望非 0"**。没有 `--self-test` 的门禁按缺陷记录（VP4）。

### 阶段 3：缝隙专项扫描（25 分钟，B 路）

针对本项目实际发生过的三类失败模式，做定向扫描。

**3.1 VP2：测试替生产赋值**

```powershell
# 值对象的字段列表 → 生产侧赋值点 → 是否每个字段都有
Select-String -Path src/domain/LinkProjection.h -Pattern '^\s+\w+ \w+;'
Select-String -Path src/app -Pattern 'inputs\.\w+ ='
```

判定：`LinkInputs`（以及同类值对象）的每个字段，生产侧都必须有赋值点；只有测试赋值的字段即为缺陷。

**3.2 VP3：子字段比较**

这条已经有门禁：

```powershell
python scripts/check_assertion_completeness.py
```

判据：同一对变量被逐字段比较 ≥2 次即报（那是把一次整体比较拆成了字段比较）。
豁免写在 `tests/assertion_field_allowlist.txt`，每条要写理由。
已有反例：路由键用例曾把 `back` 与 `route` 拆成四个字段比较，漏掉 `area`。

**3.3 VP7：测试缝短路**

```powershell
Select-String -Path src/app -Pattern 'ForTests' -Context 0,6
```

判定：seam 若在函数入口 `return` 注入值，则被跳过的主干逻辑等于未测；应改为替换更下游输入。

**输出**：每个命中项给出"是缺陷 / 不是缺陷 + 理由"，不接受"看起来没问题"。

### 阶段 4：声明核验（20 分钟，C 路）

把 `docs/verification-report.md` 最新"交付结论"一节拆成逐条陈述，每条填：

| 陈述 | 复跑命令 | 实际输出 | 成立? |
|---|---|---|---|

规则：
- 没有命令的陈述，一律记"不成立（无证据）"。
- 与 `ui-improvement-program.md` 的未验登记冲突的（如 U8/U10 写"达成"而 V1/V2 未验），记不成立（VP5）。
- 核对 `docs/project-status.md` 的数字是否与当前一致（历史遗留过 78/78、8 条路由）。

### 阶段 5：判定与登记（10 分钟）

结论只能是三种之一：

| 结论 | 条件 |
|---|---|
| **可交付** | 阶段 0–4 全过；未验项全部登记且未写成完成 |
| **需修订** | 存在任一 P0/P1，或任一声明不成立 |
| **不可交付** | 存在无法定位的回归，或二进制不代表 HEAD |

无论哪种结论，都必须附带：
1. 本轮**未能验证**的项（含原因）；
2. 上一轮问题清单的**逐条复验结果**（VP6：不复验不算通过）；
3. 新增偏离登记（若有）。

## 三、通过标准（Definition of Passed）

一次复核算"通过"，必须同时满足：

1. 阶段 0 的四个数字齐备且自洽；
2. 阶段 1 四项复跑全部符合预期；
3. 阶段 2 至少 4 条反向注入全部按预期失败；
4. 阶段 3 三类扫描均有明确结论（不是"没发现问题"，而是"扫了 N 处、逐一判定"）；
5. 阶段 4 交付表每一行都有命令支撑；
6. 上一轮问题清单全部复验通过。

任一条不满足，结论不得为"可交付"。

## 四、失败处理

- 发现 P0：立即停止复核，交回修复；修复后从头跑阶段 0。
- 发现 P1：记入问题清单，本轮结论为"需修订"；修复后只需重跑受影响阶段 + 阶段 1。
- 声明不成立：先修文档再复跑阶段 4，不得"下次注意"。
- 门禁无 `--self-test` 或自检不可能失败：按 P1 处理（VP4 是硬约束）。

## 五、输出模板

```text
HEAD=<sha>  工作树=干净  二进制=<时间戳>
[阶段1] ctest: 登记 97 / 执行 96 / 禁用 1 / failed 0
[阶段1] 门禁 18/18 exit 0；冒烟 15 路由；出包冒烟 exit 0
[阶段2] 反向注入 5/5 按预期失败；无 self-test 的门禁：<列表或"无">
[阶段3] LinkInputs 字段 8 个，生产赋值 8 个；子字段比较 N 处，应改 M 处；seam 短路 1 处，判定=<...>
[阶段4] 交付表 12 行，成立 12 / 不成立 0
[上轮复验] 4 条，通过 4
[未验] V1 目检、V2 双链路、V4 发布资格
结论：可交付 / 需修订 / 不可交付
```

## 六、执行说明

- 阶段 0 与阶段 1 由**执行人**先跑好，评审从阶段 2 开始，避免评审者花时间等构建。
- 三路可并行；每路结束前必须交叉核验另一路至少一个结论。
- 复核期间仓库冻结：不接受任何提交，否则从阶段 0 重来。
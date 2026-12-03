# Banapig DPI 行为审计报告（字体 / 缩放 / 组件 DPI）

> 状态：reference；背景/专项材料，不单独新增当前约束。当前任务与主题归属见[文档入口](../README.md)。

| 项 | 值 |
| --- | --- |
| 仓库 / 分支 | `$BANAPIG_ROOT`，`feature/showroom-overhaul` |
| 审计基线 | HEAD `a82445d`（`fix: apply the review of the debt cleanup`，2026-11-26 14:07） |
| 审计时间 | 2026-11-26 14:14–14:40（Asia/Shanghai） |
| 方法 | 只读代码 + 运行已构建二进制 + `%TEMP%` 独立 Qt 探针；未改仓库文件、未构建仓库 |
| 唯一新增文件 | 本文件 |

> **三个必须知道的前提**
>
> 1. **审计期间工作树被其他协作者并发修改。** `git status` 显示 6 个改动文件（`CMakeLists.txt`、`src/ui/BrandSignature.h`、`src/ui/UiTheme.cpp`、`src/ui/UiTheme.h`、`src/ui/design/ShadowrocketStyleSheet.cpp`、`tests/UiTests.cpp`）。本报告所有 `file:line` 一律以 `git show HEAD:` 的内容为准；工作树行号会漂移，请勿按工作树核对。
> 2. **二进制比 HEAD 新**：`build/windows-mingw/bin/banapig_ui_tests.exe` 时间戳 14:23、`Banapig.exe` 14:20，由协作者在 HEAD 之后重建，因此运行证据对应「HEAD + 并行排版改动」。被测的 DPI 语义（Qt 层）不受影响，结论可复核。
> 3. 本文件加入后 `documentation_links` 门禁会报「not reachable from documentation navigation」——需要在 `docs/README.md` 增一行链接。本任务只允许新建报告文件，未越权修改导航；请由落地人补链接。

---

## 1 结论摘要

- 覆盖 18 个检查项：**通过 11 项**（A1、A2、A3、B1、B3、C2、C3、C4、D2、D4、E3）、**带缺陷/需关注 6 项**（B2、B4、C1、D1、D3、E2）、**测试覆盖缺口 1 项**（E1）。缺陷按代码路径归并为 **7 条**（1 高、2 中、4 低）。
- 一句话结论：**字号与布局的 DPI 模型是对的**（全部 pt/DIP，屏幕缩放与文字比例各乘一次，实测无二次放大）；**真正的问题集中在「位图/图标缓存的生命周期」和「1px 描边的设备像素对齐」**，而不是缩放算术。

### 最严重 3 条

1. **DEF-1（高）图标 DPR 档位在首次调用时冻结，且全仓库没有任何屏幕/DPR 变化响应。**
   `src/ui/UiIcons.cpp:27-34` 的 `static const QList<qreal> scales` 只统计首次调用时存在的屏幕。之后最高 DPR 上升（换显示器、改 Windows 缩放、RDP 重连）时 QIcon 缺档，探针模拟（构造缺档）下 22 DIP 图标在 200% 下用 30 像素位图覆盖 44 设备像素（**1.47× 上采样**）。125%↔150% 稳态拖动在本机不会触发（启动时两屏都在集合里，实测已验证），属于**潜伏缺陷**，不是「一拖就坏」。
2. **DEF-2（中）22 处 `QLabel::setPixmap` 位图在 DPR 变化后不会重取。**
   `UiIcons::icon(...).pixmap(...)` 返回值被烘焙进 QLabel（首页/节点/订阅/WireGuard/侧栏品牌/网站测试等）。稳态安全（`qApp->devicePixelRatio()` 是屏幕最大 DPR，只过采样不过采样），但最高 DPR 上升后旧位图会被拉伸（1.5→2.0 时 1.33×）。
3. **DEF-3（低-中）35 条 QSS `1px` 描边声明是 DIP 而非设备像素；125% 下出现 1.00/1.25 px 交替。**（*：源码中 `1px` 出现 36 次，其中 1 次是注释，实际声明 35 条）
   逐行实测像素覆盖：100% → 全 1.00；125% → `1.00, 1.25, 1.25, 1.25, 1.00, 1.25, 1.25, 1.25`（**相邻分隔线深浅差 25%，正是 `UiHairline` 想消除的现象**）；150% → 全 1.50；200% → 全 2.00。`UiHairline` 自身在全部 DPR 下恒为 1.00 px（8/8 行），实现正确。

---

## 2 环境与实测基线

### 2.1 屏幕（探针 `env`，`QT_QPA_PLATFORM=windows` 原生读取）

| 屏幕 | DPR | 逻辑几何 | 物理像素 | Qt logicalDpi |
| --- | --- | --- | --- | --- |
| `\\.\DISPLAY1`（主） | **1.5** | 1707×1067+0+0 | 2561×1601（=1707×1067×1.5 取整） | 96 |
| `DELL U2520D` | **1.25** | 2048×1152−2560+0 | 2560×1440 | 96 |

- `qApp->devicePixelRatio()` = **1.5**（= 所有屏幕最大 DPR，实测在「主屏 1.25 / 副屏 1.5」的覆盖场景下仍返回 1.5，确认是最大值而非主屏值）。
- `QGuiApplication::highDpiScaleFactorRoundingPolicy()` = **PassThrough**（应用 `src/main.cpp:37-45` 未设置，Qt 6.10.2 Windows 默认即此）。
- **两条轴的分离**：`logicalDotsPerInch()` 在所有场景恒为 **96**。因此 pt→逻辑像素只做一次（1pt = 96/72 逻辑 px），屏幕缩放只作为最终合成变换乘一次 → **不存在二次放大**。
- 文字比例域：`src/domain/Validation.cpp:19` 限定 `{90,100,110,120}`。

### 2.2 工具链

Qt 6.10.2（`$BANAPIG_QT`），MinGW GCC 13.1（`$BANAPIG_MINGW`），CMake 构建目录 `build/windows-mingw`。
字体：应用通过 `src/ui/UiTheme.cpp:14-34` 从 `fonts/NotoSansSC-Regular.ttf` 加载；系统族 `Microsoft YaHei UI`。**offline 探针与 native 探针的字体族解析不同**，故字体「绝对」高度只在同一平台内横比有意义（本报告比较的都是同一平台内的比例）。

### 2.3 探针与命令（可复现）

源码：`%TEMP%\dpi_probe\probe.cpp`（约 430 行，仅依赖 Qt，唯一仓库头文件引用是 `src/ui/UiHairline.h`，用于对照测量）。

```powershell
# 编译（不触碰仓库）
& "$env:BANAPIG_MINGW\bin\g++.exe" -std=c++20 -O1 -o probe.exe probe.cpp `
  -I"$env:BANAPIG_ROOT\src\ui" -I"$env:BANAPIG_QT\include" `
  -I"$env:BANAPIG_QT\include\QtCore' -I"$env:BANAPIG_QT\include\QtGui' `
  -I"$env:BANAPIG_QT\include\QtWidgets' `
  -L"$env:BANAPIG_QT\lib" -lQt6Widgets -lQt6Gui -lQt6Core

# 4 档缩放（离屏，字体族一致，用于比例测量）
$env:QT_QPA_PLATFORM='offscreen'
foreach ($s in '1','1.25','1.5','2') { $env:QT_SCALE_FACTOR=$s; .\probe.exe measure > "out-$s.json" }

# 原生双屏（真实 DPR / 真实字体 / 真实 QMenu 换屏）
Remove-Item Env:QT_SCALE_FACTOR; $env:QT_QPA_PLATFORM='windows'; .\probe.exe measure > out-native.json
.\probe.exe menus > out-menus.json

# 现有 UI 用例在 DPR≠1 下跑（离屏夹具会读 QT_SCALE_FACTOR）
$env:QT_QPA_PLATFORM='offscreen'; $env:QT_SCALE_FACTOR='1.5'
$env:BANAPIG_UI_SCREENSHOTS="$env:TEMP\dpi_shots\s1.5"
.\banapig_ui_tests.exe responsivePageGeometry
.\banapig_ui_tests.exe fixedHeightsFollowTextScale
.\banapig_ui_tests.exe interactiveTargetsMeetMinimum
.\banapig_ui_tests.exe settingsRowsFitAtNarrowWidthAndLargeText
.\banapig_ui_tests.exe refinedContextFitsAutomaticGroupsAndLargeText
.\banapig_ui_tests.exe prototypeSystemPagesAndResponsiveInspector
.\banapig_ui_tests.exe refinedTaskGeometryAndSemantics
```

---

## 3 逐项检查表（A1–E3）

### A1 字号来源是否全部为 pt / token

**结论：通过。** QSS `font-size` 共 **28 处，全部是 token**，无 px 字号残留；代码内设置字号仅 3 处且都有归属。

**证据**
- `src/ui/design/ShadowrocketStyleSheet.cpp`：`font-size:` 28 匹配 = `@CaptionPoints`×10、`@SectionPoints`×6、`@BodyPoints`×6、`@ValuePoints`×3、`@TitlePoints`×2、`@DialogPoints`×1；`font-size:\s*[0-9]` 匹配 **0**。
- 单位注入在 `src/ui/UiTheme.cpp:122-128`：`QString::number(value*percent/100.0,'f',2)+"pt"` → 一律 **pt**，随文字比例缩放一次。
- 代码设字号只在 2 个文件：`src/ui/UiTheme.cpp`（`:51` `bodyFont()` pt ×percent、`:57` `badgeFont()` 的 `setPixelSize(9)`，仅用于固定 24×18、4× 画布）与 `src/ui/BrandSignature.h:24`（品牌字 `brandPoints * textScale()/100`，token 派生、随文字比例一次）。**实测 `setPixelSize(9)` 的 `QFontMetrics::height()` 在 dpr 1/1.25/1.5/2（离屏）与 native dpr 1.5/1.875/2.25 下恒为 9，即 Qt 6 不会按 DPR 放大像素字号**，4× 画布内文字与徽标比例恒定，不溢出。
- 生产代码无内联 `font-size`：`src` 内仅 2 处 `setStyleSheet`（`UiTheme.cpp:84` 模板注入、`WidgetStyle.cpp:122` 下拉弹层滚动条，均无 font-size）。

**建议**：`scripts/check_ui_tokens.py` 当前只拦 px 字面量，建议再加一条「QSS `font-size` 的 RHS 必须以 `@` 开头」，把 29/29 这个事实变成门禁，避免回归。

---

### A2 QT_SCALE_FACTOR 1.25 / 1.5 / 2 下实际像素高度

**结论：通过。** 逻辑字号恒定的同时，物理墨迹高度按 DPR 近似线性增长（1.5× / 2.0×），即「字号 → 物理像素」只经 DPR 一次。

**证据**（离屏，同字体族；`逻辑高度 / 物理墨迹高度`，单位 px）

| 字号(pt) | 100% | 125% | 150% | 200% |
| --- | --- | --- | --- | --- |
| 9（caption） | 12 / 8 | 12 / 10 | 12 / 12 | 12 / 16 |
| 10.5（body） | 14 / 10 | 14 / 12 | 14 / 15 | 14 / 20 |
| 11.5（section） | 15 / 11 | 15 / 13 | 15 / 17 | 15 / 22 |
| 13（title/dialog） | 17 / 13 | 17 / 16 | 17 / 20 | 17 / 26 |
| 15（value） | 20 / 16 | 20 / 20 | 20 / 24 | 20 / 32 |

- `QFontMetrics::horizontalAdvance("Banapig 字体探针 Ag 123")` 在 4 档 DPR 下**完全相同**：9/10.5/11.5/13/15 pt = 204/238/255/289/340 逻辑 px。
- 原生复核（真实 150% 屏、真实字体）：10.5pt `logicalH=18, advance=152` 在 dpr 1.5、1.875、1.5(覆盖) 三种情形恒定；`inkH` 23 → 29（×1.26 ≈ 1.875/1.5）。
- 125% 的 `inkH` 有一处 1.0→1.2 的跳变（9pt 的 8→10），是字形 hinting 的整像素取整，不是缩放假象（同一字号在 150%/200% 均回到 1.5×/2.0×）。

**建议**：把上表固化成测试（见 §5.2 断言 1），阈值 `inkH(dpr)/inkH(1.0) ∈ [dpr-0.25, dpr+0.25]`。

---

### A3 90/100/110/120% 文本缩放 × 150% 屏幕缩放是否二次放大或截断

**结论：通过（无二次放大、无截断证据）。** 乘法顺序正确：`percent` 先乘到 pt（`UiTheme.cpp:51`、`:122`），Qt 用 96 逻辑 DPI 把 pt 转逻辑 px，DPR 最后在合成层乘一次。

**证据**
- `logicalDotsPerInch()` 在 dpr 1/1.25/1.5/2 与 native 全部为 **96** → 屏幕缩放没有进入 pt→px 换算，不存在「DPR 进字号再进布局」的双乘。
- 组合实测：120% 文字（body 10.5→12.6pt）在 150% 屏下 `logicalH=17 / inkH=20`；100%×100% 为 `14 / 10`。物理比 2.0（理论 1.2×1.5=1.8，差值为 hinting 取整），量级正确。
- 截断：`tests/UiTests.cpp:1444 settingsRowsFitAtNarrowWidthAndLargeText`（内部 `setPreferences("system",120)`）+ 840×560 窗口，在 `QT_SCALE_FACTOR=1.25/1.5/2` 下均通过（断言：设置页横向滚动条 max=0、每个 `settingValue` 右缘不越界）。`tests/UiTests.cpp:1485 fixedHeightsFollowTextScale` 断言 120% 下四行高度增长 ≥15%，三档 DPR 下通过。`refinedContextFitsAutomaticGroupsAndLargeText` 在 1.5 下通过。
- 固定 DIP 高度（`ControlHeight=30`、`TableRow=28`、`SidebarItemHeight=38`）在 120% 文字下仍余量足够：10.5pt×1.2 的逻辑行高 17 + 上下 padding 6 + 描边 2 = 25 < 30。

**建议**：当前矩阵只测 100/120；补 90 与 110 各一条同一用例（不同参数），覆盖文字缩小侧（90% 下 14→13 逻辑行高，可能存在 1px 视觉空档，不是缺陷）。

---

### B1 组件尺寸是否 DIP、token 在 150%/200% 下是否保持逻辑尺寸

**结论：通过。**

**证据**
- 设计层明确定义 DIP：`src/ui/design/UiDesignTokens.h:15-16`（"Physical dimensions are in device-independent pixels"）；`src/ui/design/ShadowrocketStyle.h:7-12` 全部是整数 token。
- 实测：`setFixedSize(200,40)` 的 QWidget 在 dpr 1.5 下 `width()==200`（逻辑不变），`grab()` 物理尺寸 **300×60** —— Qt 的布局与控件几何以逻辑像素计，合成时才乘 DPR。
- 68 处 `setFixed*`（`src/ui`）全部走 token：`<local-path> scripts\check_ui_component_spec.py` → **0 违规/0 例外，exit 0**；`check_ui_tokens.py` → **0 命中，exit 0**。运行期守卫 `tests/UiTests.cpp:1512-1537` 还额外禁止了 15 个历史字面量表达式。
- 逻辑尺寸断言在 DPR≠1 下仍成立：`prototypeSystemPagesAndResponsiveInspector` 在 1.5 下通过（侧栏 `width()==200`、导航项高 38），`responsivePageGeometry` 在 1.25/1.5/2 下通过。

**建议**：无需改动。若要更强，把 `grab().size()==QSize(width()*dpr, height()*dpr)` 作为断言（§5.2 断言 4）。

---

### B2 图标 DPR（重点）

**结论：部分成立 —— `QIcon::pixmap(w,h)` 本身不是缺陷，缺陷是「档位集合在首次调用时冻结」。**

**证据（Qt 语义，实测）**
- Qt 6.10 `qicon.h` 中 `pixmap(int w,int h)` 内联转发到 `pixmap(QSize(w,h), Mode, State)`；实测该 3 参重载在 app dpr=1.5 时返回 **33×33、dpr=1.5**（22 DIP），与显式 `pixmap(QSize(22,22), 1.5)` 完全一致。**它不是 dpr=1**，所以 src 内 23 处 `.pixmap(` 调用（其中 22 处直接 `setPixmap` 进 QLabel，另 1 处是托盘绘制）在稳态下取的都是 **app 最大 DPR**。
- `app_dpr = max(screen dpr)`（实测：覆盖后主屏 1.25 / 副屏 1.5 → app 1.5）。因此在 125% 副屏上图标是 **33 px 覆盖 27.5 设备像素（下采样）**，清晰度安全，只是多占内存。
- 真正的缺陷：`src/ui/UiIcons.cpp:20` 的 `cache` 与 `:27-34` 的 `static scales`。首次调用后永不更新；`QIcon` 缺档时的行为实测：
  - 档位只有 {1.0}、请求 1.5：22 DIP → `24×24 @ dpr1.09`，覆盖 33 设备像素 → **1.375× 上采样**；
  - 档位 {1.0,1.25}、请求 2.0：14/16/18/22 DIP → `28 / 30@1.88 / 30@1.67 / 30@1.36`，22 DIP 覆盖 44 设备像素 → **1.47× 上采样**；
  - 档位齐全（{1,1.25,1.5,2}）：14/16/18/22 DIP → 14/18/21/28（分别对应 100/125/150/200%）**完全精确**。
- 受影响控件（凡消费 `UiIcons::icon()`/`service()` 的图标）：侧栏导航（`MainWindow.cpp:107` 自绘）、所有 `QToolButton/QPushButton::setIcon`（Qt 样式路径同样走 app dpr + 同一档位集）、首页 4 个 QLabel 图标、节点/订阅/连接/规则页图标、`NodePresentation::icon` 的 fallback 徽标、托盘菜单项图标。
- 另外：`UiIcons::icon()` 里 24 DIP 画布在 125% 下 `qRound(24*1.25)=30`（精确），描边 1.7 DIP 会被缩小重采样到各档位——这是正常缩放。

**建议**：见 DEF-1（在 `screenAdded/screenRemoved/devicePixelRatioChanged` 上清缓存并重算档位；或改为在 `icon()` 内按需生成缺失档位）。

---

### B3 品牌 / PNG 资源是否多尺寸 / devicePixelRatio

**结论：通过（单分辨率但过采样足够）。**

**证据**（实测文件）

| 资源 | 文件 | 像素 | 使用尺寸 | 源/目标比 @200% |
| --- | --- | --- | --- | --- |
| 品牌应用图标 | `docs/design/banapig-assets/banapig-icon-256.png`（`brand.qrc`） | 256×256 | 16–64 px、侧栏 28 DIP | 256/56 ≈ 4.6× |
| 服务图标 | `resources/services/*.png`（12 个，`services.qrc`） | 96×96 | 24 DIP（`WebsiteTestsPage.cpp:98`） | 96/48 = 2.0× |
| 国旗 | `resources/flags/*.png`（54 个，`flags.qrc`） | 72×72 | 24×18 DIP（`NodePresentation.cpp:96-103`） | 72/36 = 2.0× |
| 托盘徽标底图 | `resources/tray/*.png` | 64×64 | 物理 16–64 | 1:1 |
| 可执行文件图标 | `docs/design/banapig-assets/banapig-app-icon.ico` | **7 档：16/24/32/48/64/128/256** | Windows 自取 | 覆盖 100–250% |

- 这些 PNG 都没有设置 `devicePixelRatio`、也没有 `@2x` 变体；但 `QIcon(QPixmap)` 的逻辑尺寸 = 像素尺寸，而应用只请求 ≤32 DIP，因此 150% 下是**下采样**（96→36、72→36、256→56），不会插值放大；**200% 下仍为 2.0×/4.6× 过采样**。
- `NodePresentation.cpp:105-113` 的非国旗 fallback 用 96×72（=24×18 的 4×）单张位图，等效 4× 过采样，200% 下仍安全。
- 托盘 `makeTrayBadge`（`TrayController.cpp:38-70`）用 `{16,24,32,48,64}` 物理档位（`QPixmap tile(size,size)`，未设 dpr）。Windows shell 按物理像素选图：150% 取 24（精确）、125% 取 24 再缩到 20（下采样）、200% 取 32（精确）→ 正确。

**建议**：现状够用。若将来出现 300% 屏或把服务图标画到 36 DIP 以上，需补 `@2x/@3x` 或按 `UiIcons` 的方式按 DPR 生成变体；可在 `NodePresentation::icon` 的 4× 画布上按 dpr 生成多档 QIcon，顺带解决 DEF-1 的同类问题。

---

### B4 图标档位在 150% 的物理像素与 125% 取整策略

**结论：通过（150%/200% 全整数；125% 有 0.5px 重采样，但不裁切）。**

**证据**（`Qt` 返回值，档位 14/16/18/22 DIP；括号内为请求 DPR）

| 目标 | 14 | 16 | 18 | 22 |
| --- | --- | --- | --- | --- |
| 100% | 14 | 16 | 18 | 22 |
| 125% | 18 | 20 | 23 | 28 |
| 150% | **21** | **24** | **27** | **33** |
| 200% | **28** | **32** | **36** | **44** |

- 14×1.5=21、16×1.5=24、18×1.5=27、22×1.5=33 —— **150% 全部整数**，与用户给出的 21/24/27/33 一致。
- 125%：17.5 / 20 / 22.5 / 27.5 → QIcon **向上取整**到 18 / 20 / 23 / 28 物理像素，并把 `devicePixelRatio` 记为请求值，逻辑尺寸变成 14.4/16/18.4/22.4；最终由 painter 压回 14/16/18/22 逻辑矩形，即 **0.5 物理像素的重采样**。没有裁切、没有崩溃，仅边缘略软。
- 档位缺失时（DEF-1）取整策略退化为「用最近档位上采样并改写 dpr」（见 B2 实测），此时 22 DIP 在 200% 只有 30 像素源。

**建议**：如追求 125% 的整数物理像素，可把档位改为 4 的倍数（如 16/20/24），但会改动设计值（`ShadowrocketStyle::icons` 有 `static_assert` 递增约束），建议只在 ADR 中记录取舍，不做修改。

---

### C1 1px 描边 / hairline

**结论：缺陷（中）。QSS 的 36 处 `1px` 是 DIP 描边；125% 下相邻分隔线厚度交替（1.00 vs 1.25），150%/200% 下分别是 1.5/2.0 设备像素。`UiHairline` 实现正确（恒 1.00 设备像素）。**

**证据**
- QSS 中 `1px` 出现 **36** 次（`src/ui/design/ShadowrocketStyleSheet.cpp`，含 `border: 1px solid @Border`、`border-bottom: 1px solid @Separator`、`:focus` 描边等）。
- 同一份「8 行、每行 13 DIP、底部分隔线」的堆叠，逐行测量一条纵向像素的**覆盖率**（`Σ(255-亮度)/255`，单位=设备像素）：
  - `QT_SCALE_FACTOR=1`：QSS `[1.00 ×8]`，UiHairline `[1.00 ×8]`
  - `=1.25`：QSS `[1.00, 1.25, 1.25, 1.25, 1.00, 1.25, 1.25, 1.25]`，UiHairline `[1.00 ×8]`
  - `=1.5`：QSS `[1.50 ×8]`，UiHairline `[1.00 ×8]`
  - `=2`：QSS `[2.00 ×8]`，UiHairline `[1.00 ×8]`
- 代码注释（`src/ui/UiHairline.h:10-11`）写的是「150% 下 1.5 设备像素导致相邻行深浅交替」；**实测交替发生在 125%，150% 是均匀的 1.5 px**。结论方向正确、具体档位需要修正注释。
- `UiHairline::bottom`（`UiHairline.h:12-18`）用 `painter->device()->devicePixelRatioF()` 对齐：`qRound(逻辑坐标*dpr)/dpr`，再填充 `1/dpr` 逻辑高度 → 恒 1 设备像素。**实现无缺陷。**
- `WidgetStyle.cpp:96`、`:188` 与 `NodeFilterPopup.h:82` 均按 `0.5/devicePixelRatioF()` 处理描边内缩，方向正确。

**建议**：见 DEF-3。

---

### C2 布局边距 / 间距 token 的缩放不变性

**结论：通过。**

**证据**
- `UiTheme.h:26-41` 的间距/光学补偿全部 `constexpr int`（DIP），QSS 注入为 `Npx`（`UiTheme.cpp:138-157`），即逻辑 px。
- `tests/UiTests.cpp:1866 responsivePageGeometry` 在 `QT_SCALE_FACTOR=1.25/1.5/2` 下全部通过：5 种窗口尺寸（840×560 → 1440×900）× 8 个页面，断言连接表首列 ≥150、无横向滚动、设置页无横向滚动。
- 截图物理尺寸 = 逻辑 × DPR：`size-1000x680-page-0.png` = **1250×850**（1.25 档）——证明绘制按 DPR 放大而布局值未变。
- 代表页面（首页/设置）的物理 margin 在 150% 下 = token × 1.5，无累积误差（DIP 是整数，Qt 在合成层统一变换）。

**建议**：无需改动；可用 §5.2 断言 4 把「逻辑不变/物理×DPR」固化为回归。

---

### C3 文本省略 / 换行

**结论：通过。省略判定完全使用逻辑宽度，与 DPR 无关。**

**证据**
- `ElidedLabel`（`src/ui/ElidedLabel.h:17`）用 `contentsRect().width()`（逻辑）与 `fontMetrics().elidedText(...)`；`sizeHint/minimumSizeHint` 用 `fontMetrics().height()`（`:12-13`）。
- 委托侧 `UsageDelegate.cpp:33`、`WidgetStyle.cpp:140/205`、`SettingsSearch.cpp:26`、`ProxyEditorDialog.cpp:56`、`MainWindowProxy.cpp:383` 均以 `option.rect`/控件逻辑宽度调用 `elidedText`。
- 实测同一字符串的 `QFontMetrics::horizontalAdvance` 在 100/125/150/200% 下**逐字节相等**（204/238/255/289/340），因此「在同一逻辑宽度下是否省略」不随 DPR 改变；不存在高 DPI 下提前省略。
- 逐字形的墨迹宽度在 125% 有 ±1 物理像素 hinting 差，但 `horizontalAdvance` 返回整数逻辑值，不受影响。

**建议**：无需改动。

---

### C4 窗口最小尺寸与侧栏宽度

**结论：通过（本机双屏）；存在「小屏 125%」的未覆盖风险（见 §6）。**

**证据**
- 最小窗口 `setMinimumSize(840,560)`（`src/ui/MainWindow.cpp:184`），初始 `resize(1040,720)`（`:183`）。逻辑可用区：150% 屏 1707×1067、125% 屏 2048×1152 —— 均满足，且 1040×720 不越界。
- 侧栏：`collapsedSidebarWidth=60`、`narrowSidebarWidth=144`、`SidebarWidth=200`（`ShadowrocketStyle.h:8-11`、`:7`），`updateSidebar()`（`MainWindow.cpp:124-173`）全部用整数逻辑宽度；150% 下物理为 90/216/300，`prototypeSystemPagesAndResponsiveInspector` 在 1.5 下仍断言 `sidebar->width()==200`、导航项高 38。
- 840×560 在 150% 下：`responsivePageGeometry` 断言无横向滚动、内容不越界（通过）。
- **风险（非本机）**：若在 1366×768 @125%（逻辑 1093×614）上启动，默认 1040×720 高度 720 > 614，Windows 会压缩窗口或内容需滚动；最小高 560 仍可容纳。这属于「小屏 + 高缩放」布局问题，不是 DPI 计算错误。

**建议**：把「初始尺寸夹取到可用逻辑区域」写入设计（`resize(min(1040, available.width()), min(720, available.height()))`），可消除小屏风险。

---

### D1 跨屏拖动 / DPR 变化后是否有重生成逻辑

**结论：缺陷（高，与 DEF-1/DEF-2 同源）。全仓库没有 `screenChanged` / `devicePixelRatioChanged` / `screenAdded` / `screenRemoved` 响应；只有 Qt 自身的重绘会「自愈」样式表，图标与位图不会。**

**证据**
- `grep -r "screenChanged|devicePixelRatioChanged|screenAdded|screenRemoved|handleScreenChange"` → **0 命中**（仅测试里读 `logicalDotsInch`）。
- Qt 行为：窗口跨屏时 `QWindow::devicePixelRatio()` 变化，Qt 发送 `QEvent::DevicePixelRatioChange` 并重绘；QSS 由 `QStyleSheetStyle` 在 polish/paint 时求值 → 自动跟随；`QIcon::paint` 在 painter 上按当前 dpr 取图 → 自动跟随（前提是档位存在）。
- 不会跟随的：`UiIcons` 的档位集合（`UiIcons.cpp:27-34`，进程级 static）与 22 处烘焙进 QLabel 的位图（`setPixmap(...pixmap(...))`）。
- 量化（用探针模拟档位集合）：
  - 档位 {1.0} → 窗口进入 150% 屏：22 DIP 图标源 24 px 覆盖 33 设备像素 = **1.375×**；
  - 档位 {1.0,1.25} → 进入 200% 屏：22 DIP 源 30 px 覆盖 44 设备像素 = **1.47×**；
  - 已烘焙 QLabel 位图同理：1.5→2.0 时 **1.33×** 拉伸。
- **本机 125%↔150% 拖动不会出问题**：两屏在启动时都已被 `QGuiApplication::screens()` 枚举，档位集合包含 1.25 与 1.5；且烘焙位图用的是 max DPR（1.5），到 125% 屏是下采样。

**建议**：见 DEF-1 / DEF-2。最小实现：在 `MainWindow` 上层装一个 `QWindow` 事件过滤器，`QEvent::DevicePixelRatioChange` 时发出 `UiTheme::notifier()->changed()`（现有各处 `AppearanceNotifier::changed` 重绘 lambda 会自动重取位图），并让 `UiIcons` 在收到该信号时清缓存。

---

### D2 `saveGeometry/restoreGeometry` 跨 DPR 是否安全

**结论：通过（不会二次缩放；会夹取到目标屏可见区）。**

**证据**
- 代码只在进程内使用：`src/ui/GuiHost.cpp:55` `window_->restoreGeometry(geometry_)`、`:61` `geometry_=window_->saveGeometry()`，**不落盘**。
- 实测（离屏、跨进程模拟换屏）：1.5 档保存「客户端 400×300、帧 402×302、位置 (9,9)」→ 1.25 档恢复得到「帧 404×304、位置 (8,8)」；1.25 保存 → 1.5 恢复得到「402×302、位置 (9,24)」。**尺寸按逻辑像素保持，未乘/除 DPR**；±2 是窗口边框装饰差。
- 当目标屏逻辑区域比保存位置更小时，Qt 把窗口夹到可见区（实测 2.0→1.5 时位置变为 (0,0)，尺寸不变）。
- 结论：跨 DPR 恢复安全；唯一副作用是「保存位置落在新屏逻辑范围外时被夹取」，这是 Qt 的既定语义。

**建议**：若未来把窗口几何持久化到设置，保存时同时记录当时 DPR 仅作诊断；**不要**按 DPR 比例换算已保存的逻辑坐标。

---

### D3 托盘、菜单、弹层在副屏打开时的 DPR 来源

**结论：通过（1 处低危不一致：`GroupPickerPopup` 的半像素内距用 DIP）。**

**证据**
- `QMenu` 实测（原生双屏）：在 `DISPLAY1`（dpr 1.5）弹出同一份 123×78 逻辑菜单 → `grab` 185×117、`grab().devicePixelRatio()=1.5`；在 `DELL`（dpr 1.25）→ 154×98、dpr 1.25。**DPR 取自弹层落点所在屏，正确。** 菜单字体继承应用字体（pt），随屏正确缩放。
- 托盘图标：`TrayController.cpp:26-72` 生成 `{16,24,32,48,64}` 物理档位；Windows shell 按物理像素请求，150%/200% 命中整数档，125% 取 24 档下采样到 20 —— 可接受。托盘菜单项图标走 `QIcon`（app dpr），在 125% 屏上是下采样，无放大。
- 弹层定位：`GroupPickerPopup.h:91-110` 与 `NodeFilterPopup.h:33-59` 都用 `QGuiApplication::screenAt(global)` 选屏并按 `availableGeometry()` 夹取，逻辑坐标 → 正确。
- **不一致点**：`GroupPickerPopup.h:118` 用 `.adjusted(.5,.5,-.5,-.5)`（DIP 半像素）+ `QPen(...,1)`（1 DIP）；`NodeFilterPopup.h:82` 用 `0.5/devicePixelRatioF()`。150% 下前者描边中心落在 0.75 设备像素、笔宽 1.5 px，非像素对齐（略软/略深）；后者正确。→ DEF-4。

**建议**：统一为 `0.5/devicePixelRatioF()` + `QPen(color, 0)` 的 1 设备像素描边（与 `WidgetStyle.cpp:188` 一致）。

---

### D4 环境变量与 Windows 每屏 DPI 的交互

**结论：通过（PassThrough 确认；但测试时不能把 QT_SCALE_FACTOR 当「屏幕缩放」用）。**

**证据**（原生 Windows 平台实测）

| 环境 | DISPLAY1 dpr | DELL dpr | 说明 |
| --- | --- | --- | --- |
| 不设 | 1.5 | 1.25 | 基线 |
| `QT_SCALE_FACTOR=1.25` | **1.875** | **1.5625** | 乘在每屏原生 DPR 上（不是替换），等效 187.5%/156.25% |
| `QT_SCALE_FACTOR=1.5` | 2.25 | 1.875 | 同上 |
| `QT_SCREEN_SCALE_FACTORS="1.25;1.5"` | 1.25 | 1.5 | **覆盖**每屏 DPR（顺序对应屏幕顺序） |
| `QT_SCREEN_SCALE_FACTORS="1"` | 1.5 | 1.25 | **被忽略**（Windows PMv2 下无效果） |

- 舍入策略 PassThrough 实测成立，1.25 不会被舍成 1.0/1.5；没有「字体整体半像素模糊」——文字在设备像素网格上栅格化，`inkH` 为整数（见 A2）。
- 125% 的真实表现是：**1 DIP = 1.25 设备像素**，因此 1 px 描边/1 px 圆点会落在 1.25 px 边界上（C1 的交替来源）。这是 PassThrough 的固有代价，不是缺陷。
- 测试含义：在本机设 `QT_SCALE_FACTOR=1.5` 得到的是 **225%**，不是 150%；要在 Windows 上测真实 150% 只能（a）用离屏 + `QT_SCALE_FACTOR`（逻辑 DPI 仍 96，语义等价），或（b）在真实 150% 屏上直接跑（此时 dpr 天然 1.5，`QT_QPA_PLATFORM=windows`）。

**建议**：测试脚本里二者只设其一，并始终把 `devicePixelRatioF()` 记录到 `render-context.json`（现有 `tests/UiTests.cpp:1869` 已做，建议把 `scale_factor` 字段也补上——`:2972` 的版本已有）。

---

### E1 现有 CTest 是否有 DPR≠1 用例

**结论：缺口。0 个。**

**证据**
- HEAD `CMakeLists.txt` 中 UI 相关测试共 54 处 `ENVIRONMENT "QT_QPA_PLATFORM=offscreen"`；`grep QT_SCALE_FACTOR|QT_SCREEN_SCALE_FACTORS` → **0 命中**。
- `scripts/test.ps1` 只设置 `QT_QPA_FONTDIR`，不设缩放。
- `tests/UiTests.cpp` 只在截图上下文里**记录** `QT_SCALE_FACTOR`（`:2972`），从未设置它。
- 因此当前门禁对 DPI 只能证明「逻辑值不变」，从未在 dpr≠1 下执行过任何断言。

**建议**：见 §5.1（新增 3 条 CTest 环境矩阵，成本约 30 秒）。

---

### E2 离屏夹具 DPR 恒为 1 是否意味着高 DPI 未验证

**结论：部分成立，但**夹具不是障碍** —— offscreen 会读取 `QT_SCALE_FACTOR`，只是门禁没接线。**

**证据**
- 实测：`QT_QPA_PLATFORM=offscreen` + `QT_SCALE_FACTOR=1.25/1.5/2` 运行时，`render-context.json` 依次记录 `device_pixel_ratio = 1.25 / 1.5 / 2`，`logical_dpi` 恒 96；`responsivePageGeometry` 等 7 个用例在 1.25/1.5/2 下全部通过（`Totals: 3 passed, 0 failed` ×3 档）。
- 局限：离屏字体解析与 Windows 不同（`QFontDatabase: Cannot find font directory .../lib/fonts`，族回退），所以「字体族/字形」相关断言不能只靠离屏；几何与像素覆盖类断言可以用离屏。
- 另外：`QTest` 的 `grab()` 在离屏下仍按 dpr 输出物理像素（实测 1000×680 → 1250×850），像素级断言可行。

**建议**：几何/像素断言用离屏 × 3 档 DPR；字体族相关用 `QT_QPA_PLATFORM=windows` 在真实 150% 屏跑一次（CI 上标记为 platform-gated）。

---

### E3 建议的最小可执行 DPI 测试方案

见 §5。

---

## 4 缺陷清单

> 影响列的「125% / 150% / 200%」指该缺陷在对应屏幕缩放下的表现。本机稳态（双屏 125%+150%）中，DEF-1/DEF-2 不触发；它们由「运行时新 DPR」触发。

### DEF-1（高）图标 DPR 档位集合在首次调用时冻结，且无运行时重算

| 项 | 内容 |
| --- | --- |
| 位置 | `src/ui/UiIcons.cpp:20`（`static QHash cache`）、`:27-34`（`static const QList<qreal> scales`）、`:79`（`addPixmap`） |
| 机制 | `scales` 只统计 `UiIcons::icon()` 首次调用时 `QGuiApplication::screens()` 的 DPR；之后不更新，也没有清缓存入口。 |
| 复现 | 1) 仅在 100% 屏启动；2) 插入/启用 150% 屏并把窗口拖过去。或单进程内用探针构造 `{1.0}` 档位后请求 dpr 1.5。 |
| 影响 | 125%：无（若启动时已有 125% 屏）。150%：启动时无该屏 → 22 DIP 图标 24 px 覆盖 33 设备像素（1.375×）；200%：启动时最高仅 125% → 22 DIP 30 px 覆盖 44 设备像素（1.47×），图标边缘发虚/细节丢失。 |
| 修法 | 方案 A（最小）：在 `UiIcons.cpp` 内提供 `void invalidate()`，由 `MainWindow`/`GuiHost` 监听 `QWindow::screenChanged` + `QScreen::devicePixelRatioChanged`（或 `QEvent::DevicePixelRatioChange`）后清空 `cache` 与 `scales`；方案 B（更好）：把档位改成「按需生成」——`icon()` 收到 dpr 时若集合不含该档，就地渲染并插入，避免全局失效。两者都需要线程安全（图标可能被委托在绘制线程调用，建议 `QMutex` 保护静态集合）。 |
| 验证 | 新增用例：构造只有 {1.0} 的档位 → 请求 `pixmap(QSize(22,22), 1.5)` → 断言 `size()==33 && devicePixelRatio()==1.5`；再用像素差断言与原生 1.5 渲染一致。 |

### DEF-2（中）QLabel 位图在 DPR 变化后不重取

| 项 | 内容 |
| --- | --- |
| 位置 | 22 处 `setPixmap(UiIcons::...pixmap(...))`：`BrandSignature.h:16`、`MainWindowData.cpp:155`、`MainWindowHome.cpp:67/78/104/106/136/137/179`、`MainWindowProfiles.cpp:133`、`MainWindowWireGuard.cpp:210/253`、`MainWindowWorkspaces.cpp:360`、`ProfileCardWidget.cpp:324`、`PrototypeUi.h:23/30/33/34`、`SettingRow.h:43/45`、`WebsiteTestsPage.cpp:98/182` |
| 机制 | 位图在构造/主题变化时取一次，`QLabel` 只持有 QPixmap；屏幕 DPR 变化不会触发这些 lambda。 |
| 复现 | 同 DEF-1：窗口从 max=1.5 的会话迁移到 200% 屏。 |
| 影响 | 125%：无（app dpr=max=1.5 → 下采样）。150%：无。200%：1.5 烘焙的 33 px 位图覆盖 44 设备像素（1.33×），首页 4 个、设置行、目录行、网站卡图标均变软。 |
| 修法 | 把「DPR 变化」并入 `UiTheme::AppearanceNotifier::changed`（现有 lambda 已重取位图）：在 `MainWindow` 的 `QWindow` 事件里监听 `QEvent::DevicePixelRatioChange`/`screenChanged` 并 emit；或把这些 QLabel 换成 `QIcon` + 自绘控件（paint 时按 painter dpr 取图）。 |
| 验证 | 用例断言：`label->pixmap().devicePixelRatio() == label->devicePixelRatioF()`；并在模拟 dpr 变化后再次断言。 |

### DEF-3（中）36 处 QSS 1px 描边未按设备像素对齐；125% 出现厚度交替

| 项 | 内容 |
| --- | --- |
| 位置 | `src/ui/design/ShadowrocketStyleSheet.cpp`（36 处 `1px`，代表：`:25` 顶栏下边线、`:44` 设置列表行分隔、`:68` 侧栏右边线、`:131` 按钮描边、`:162` 输入框描边、`:168` 表头下边线、`:172` 单元格下边线、`:198` 设置行） |
| 机制 | QSS 的 `1px` 是逻辑像素，由 `QStyleSheetStyle` 以整数逻辑矩形绘制；125% 时映射到 1.25 设备像素，覆盖率随行位置在 1.00/1.25 间跳变。 |
| 复现 | 8 行 13 DIP 高的行堆叠 + `border-bottom: 1px`；dpr 1.25 时逐行测覆盖率。 |
| 影响 | 125%：相邻行分隔线深浅差 25%（1.00 vs 1.25）——正是 `UiHairline` 注释想消除的现象，但只作用于自绘委托，QSS 行不受益。150%：均匀 1.50 设备像素（描边偏粗、边缘半像素软）。200%：均匀 2.00 设备像素（视觉上是 2px 线，不是 hairline）。 |
| 修法 | 二选一：(a) 把「行分隔线」这类必须 1 设备像素的线从 QSS 改为自绘（委托/`paintEvent` 里 `UiHairline::bottom`，`PrototypeUi.h:53` 已是范例）；(b) 保留 QSS 但在 ADR 明确「1 DIP 描边在 125/150/200% 分别 1.25/1.5/2 设备像素」并接受，同时修正 `UiHairline.h:10-11` 的注释（交替发生在 125%，不是 150%）。 |
| 验证 | 把「覆盖率分布」写成测试：dpr 1.25 下 QSS 行覆盖率方差 > 0，而 `UiHairline` 恒 == 1.0；修复后 QSS 路径也应恒 1.0。 |

### DEF-4（低）`GroupPickerPopup` 半像素内距用 DIP，与 `NodeFilterPopup` 策略不一致

| 项 | 内容 |
| --- | --- |
| 位置 | `src/ui/GroupPickerPopup.h:118`（`.adjusted(.5,.5,-.5,-.5)` + `QPen(color,1)`）；对照 `src/ui/NodeFilterPopup.h:82`（`0.5/devicePixelRatioF()`） |
| 影响 | 125%：描边中心偏移 0.4 设备像素，1.25 px 笔宽跨两行，边缘发灰。150%：0.75 偏移 + 1.5 px 笔宽，描边偏软/偏深。200%：偏移 1 设备像素、笔宽 2 px（可接受）。 |
| 修法 | 改为 `const qreal inset=0.5/devicePixelRatioF();` + `QPen(color,0)`（1 设备像素），与 `WidgetStyle.cpp:188`、`NodeFilterPopup.h:82` 统一。 |
| 验证 | 断言弹层四边描边覆盖率 == 1.0（各 DPR）。 |

### DEF-5（低）`WebsiteTestsPage` 状态点硬编码 `setDevicePixelRatio(2)`

| 项 | 内容 |
| --- | --- |
| 位置 | `src/ui/WebsiteTestsPage.cpp:174`（`QPixmap dotImage(16,16); dotImage.setDevicePixelRatio(2);` 画 8 DIP 圆点） |
| 影响 | 125%/150%：16 px 源覆盖 10/12 设备像素 → 下采样（清晰，仅浪费）；200%：精确。>200%（如 225%）：1.125× 上采样。 |
| 修法 | 改为 `const qreal dpr=devicePixelRatioF(); QPixmap(size*dpr,size*dpr); setDevicePixelRatio(dpr);`（同 `StatusShape.cpp:15-23`）。 |
| 验证 | 断言 `dot->pixmap().devicePixelRatio()==devicePixelRatioF()`。 |

### DEF-6（低）`StatusShape::pixmap` 默认参数 `devicePixelRatio = 2.0`

| 项 | 内容 |
| --- | --- |
| 位置 | `src/ui/StatusShape.h:16`；生产调用点均已显式传 dpr（`MainWindowState.cpp:82`、`ProfileCardWidget.cpp:325-326`），仅测试走默认值。 |
| 影响 | 生产无影响；测试在 150% 下拿到 2.0 的位图 → 断言若涉及像素会与实际渲染不一致（本次审计运行未受影响）。 |
| 修法 | 删除默认值（强制显式传参），或默认 `-1` 表示 `qApp->devicePixelRatio()`。 |
| 验证 | 编译期：删除默认值后检查调用点。 |

### DEF-7（低/信息）125% 下图标档位落在半物理像素

| 项 | 内容 |
| --- | --- |
| 位置 | `src/ui/design/ShadowrocketStyle.h:16`（`icons{14,16,18,22}`） |
| 影响 | 125%：17.5/20/22.5/27.5 设备像素；QIcon 取整到 18/20/23/28 后 painter 再压回 14/16/18/22 逻辑矩形 → 约 0.5 设备像素重采样（边缘略软，无裁切）。150%/200% 无此问题。 |
| 修法 | 接受（推荐，改动设计值风险更大）；若要消除，把档位改为 4 的倍数（16/20/24）并同步 QSS 的 `@TrailingGlyphInset` 推导与 `static_assert`。 |
| 验证 | 现有 B4 表即为断言：断言 `pixmap(QSize(14,14),1.25).size()==QSize(18,18)` 等。 |

---

## 5 建议的门禁 / 测试（可直接落地）

### 5.1 CTest DPR 矩阵（最小成本）

在 `CMakeLists.txt` 为 UI 用例增加 3 个缩放变体（离屏夹具会读取 `QT_SCALE_FACTOR`，实测有效）：

```cmake
foreach(scale IN ITEMS 1.25 1.5 2)
  set_tests_properties(ui_components PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_SCALE_FACTOR=${scale}" ...)
  add_test(NAME dpi_geometry_${scale}
           COMMAND banapig_ui_tests.exe responsivePageGeometry)
  set_tests_properties(dpi_geometry_${scale} PROPERTIES TIMEOUT 120
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_SCALE_FACTOR=${scale};BANAPIG_UI_SCREENSHOTS=${CMAKE_BINARY_DIR}/dpi-${scale}")
endforeach()
```

建议纳入的最小集合（每个 < 6 s，合计约 30 s）：

| 用例 | 断言的 DPI 事实 |
| --- | --- |
| `responsivePageGeometry` | 逻辑布局在 125/150/200% 不变（无横向滚动、首列 ≥150） |
| `fixedHeightsFollowTextScale` | 120% 文字高度增长 ≥15% |
| `settingsRowsFitAtNarrowWidthAndLargeText` | 120% 文字 × 高 DPR 不截断 |
| `interactiveTargetsMeetMinimum` | 命中区 ≥32 DIP 不随 DPR 变化 |
| `prototypeSystemPagesAndResponsiveInspector` | 侧栏 200 / 导航 38 逻辑常量 |
| `statusStatesUseDistinctShapes` | `StatusShape` 位图 dpr 与实际一致 |

Windows 上的真实 150% 屏（platform-gated，不进默认 CI）：

```powershell
$env:QT_QPA_PLATFORM='windows'   # 本机 DISPLAY1=150%，无需 QT_SCALE_FACTOR
$env:BANAPIG_UI_SCREENSHOTS="$env:TEMP\dpi-native-150"
.\banapig_ui_tests.exe responsivePageGeometry
```

### 5.2 新增断言（4 条，直接可写进 `tests/UiTests.cpp`）

```cpp
// 1) 逻辑值不变，物理像素 = 逻辑 × dpr（自校准，不依赖具体字体族）
const qreal dpr = qApp->devicePixelRatio();
QFont f = qApp->font(); f.setPointSizeF(10.5);
QLabel label; label.setFont(f); label.setText(QStringLiteral("Banapig 字体探针 Ag 123"));
label.resize(400, 60);
const QImage shot = label.grab().toImage();
QCOMPARE(shot.devicePixelRatio(), dpr);
QCOMPARE(shot.width(), qRound(label.width() * dpr));
// 逻辑度量与 DPR 无关：同一进程内 advance/height 只由 pt 决定（跨 DPR 的“高度 ∝ dpr”
// 由 CTest 矩阵在 3 个进程间比较各自的 inkH 记录，而不是单进程内自比）。
QVERIFY(QFontMetrics(f).horizontalAdvance(label.text()) > 0);

// 2) 图标档位必须随请求 DPR 变化（暴露 DEF-1）
const QPixmap p150 = UiIcons::icon(UiIcons::Glyph::Play).pixmap(QSize(22,22), 1.5);
QCOMPARE(p150.size(), QSize(33,33));
QCOMPARE(p150.devicePixelRatio(), 1.5);
QCOMPARE(UiIcons::icon(UiIcons::Glyph::Play).pixmap(QSize(22,22), 2.0).size(), QSize(44,44));

// 3) UiHairline 恒为 1 设备像素（自绘路径）
//    在 QImage 上按 dpr 画一条 hairline，统计覆盖率 == 1.0（±0.02）

// 4) 布局逻辑值不变、物理像素 = 逻辑 × dpr
QWidget w; w.setFixedSize(200,40); w.show();
QCOMPARE(w.width(), 200);
const QImage grab = w.grab().toImage();
QCOMPARE(grab.width(), qRound(200 * dpr));
```

### 5.3 静态门禁扩展（`scripts/check_ui_tokens.py`）

1. 新增规则：`font-siz<local-path>)` 一律失败 → 固定「29/29 token」现状。
2. 新增规则：`setDevicePixelRatio\(\s*\d` 一律失败（只允许 `devicePixelRatioF()`/变量）→ 拦住 DEF-5 类回归。
3. 新增规则：`UiIcons::icon\([^)]*\)\.pixmap\(` 后不得出现 `pixmap(<字面量>, <字面量>, <dpr 字面量>)` 的 3 参形式。

### 5.4 一键复核命令（不改仓库）

```powershell
# 1) 4 档 DPR 下的几何/大字号用例
$env:QT_QPA_PLATFORM='offscreen'
foreach ($s in '1.25','1.5','2') {
  $env:QT_SCALE_FACTOR=$s
  foreach ($c in 'responsivePageGeometry','fixedHeightsFollowTextScale',
                 'interactiveTargetsMeetMinimum','settingsRowsFitAtNarrowWidthAndLargeText') {
    & .\banapig_ui_tests.exe $c -o "$env:TEMP\dpi-$s-$c.xml,xml"
  }
}

# 2) 真实 150% 屏（无 QT_SCALE_FACTOR，dpr 天然 1.5）
$env:QT_QPA_PLATFORM='windows'
Remove-Item En<local-path>
& .\banapig_ui_tests.exe responsivePageGeometry

# 3) 探针复核（图标档位 / 描边覆盖率 / 字体比例）
& "$env:TEMP\dpi_probe\probe.exe" measure
```

---

## 6 未验证项（无法在无视觉/单机条件下证明）

1. **主观视觉项**：未使用任何视觉模型，也未做人工目检以外的截图对比；「发虚/发软」类判断全部替换为可数指标（dpr、覆盖率、位图物理尺寸、重复列数）。真实用户感知（如 1.5 px 描边是否「看起来粗」）未验证。
2. **真实 200%/250%/300% 显示器**：本机只有 125%/150%。200% 结论来自 `QT_SCALE_FACTOR=2`（离屏，逻辑 DPI 仍 96）与原生 `QT_SCALE_FACTOR=1.25`（等效 187.5%）。真实 Windows 200% 的窗口布局、边框与非客户区未验证。
3. **真实拖屏时序**：Qt 在 `QWindow::screenChanged` / `QEvent::DevicePixelRatioChange` 时的重绘顺序未在交互式会话中录到；DEF-1/DEF-2 的影响是按 Qt 语义 + 探针模拟档位量化的，不是真机拖动日志。
4. **Qt 内部重绘路径**：未逆向 `QStyleSheetStyle`/`QCommonStyle`，`QIcon::pixmap(w,h)` 使用 `qApp->devicePixelRatio()` 的结论来自 Qt 头文件内联 + 实测行为，而非逐行读 Qt 源码。
5. **系统托盘实际取图**：`QSystemTrayIcon` 在 Windows 任务栏（不同 DPI 缩放的任务栏）上取哪个档位未真机验证；只能证明档位表覆盖 16–64 物理像素。
6. **多显示器热插拔**：需要物理插拔显示器或改 Windows 缩放，本机条件不允许；未验证 `screenAdded` 时序与窗口迁移后的首帧。
7. **RDP / 远程会话**：DPI 变化语义不同，完全未验证。
8. **捆绑字体 Noto Sans SC 在 150% 的字形 hinting**：离屏探针无法加载仓库字体（`QFontDatabase` 回退），字体「绝对」墨迹高度未在原生 150% 上逐字号核对；只验证了「逻辑度量恒定 + 物理高度 ∝ DPR」。
9. **Windows 10 / 干净机器 / 非 Windows**：未验证；Windows 10 的 per-monitor DPI 行为与 11 有差异。
10. **DPI 感知清单（manifest）**：`src/main.cpp` 未显式设置 `Qt::AA_EnableHighDpiScaling`/舍入策略（Qt 6 默认即可），但未检查生成的可执行文件 manifest 是否声明 PerMonitorV2；若打包工具改写 manifest，可能影响系统级 DPI 行为。建议在发布包上复核。
11. **性能影响**：图标/位图在 DPR 变化后的重建成本、`QIcon` 档位增多的内存（`verification-report.md` 曾记录 200% 下图标缓存从 0.50→2.34 MiB）未在本轮重测。
12. **`docs/design/u21-windows-font-rasterization.md` 的彩色子像素边缘结论**：本轮未复测（与 DPI 几何无关）。

---

## 附录 A：关键原始输出（节选）

```
# 原生双屏基线（probe measure, QT_QPA_PLATFORM=windows）
app_dpr=1.5 rounding=PassThrough
DISPLAY1 dpr=1.5 logicalDpi=96 logical=1707x1067 physical=2561x1601
DELL U2520D dpr=1.25 logicalDpi=96 logical=2048x1152 physical=2560x1440

# 描边覆盖率（8 行，单位=设备像素）
dpr 1.00 qss=[1,1,1,1,1,1,1,1]      hairline=[1,1,1,1,1,1,1,1]
dpr 1.25 qss=[1,1.25,1.25,1.25,1,1.25,1.25,1.25] hairline=[1,1,1,1,1,1,1,1]
dpr 1.50 qss=[1.5,1.5,1.5,1.5,1.5,1.5,1.5,1.5] hairline=[1,1,1,1,1,1,1,1]
dpr 2.00 qss=[2,2,2,2,2,2,2,2]      hairline=[1,1,1,1,1,1,1,1]

# 图标档位（返回物理像素 / 请求 dpr）
档位齐全: 14->14@1  16->16@1  18->18@1  22->22@1
          14->18@1.25 16->20@1.25 18->23@1.25 22->28@1.25
          14->21@1.5 16->24@1.5 18->27@1.5 22->33@1.5
          14->28@2   16->32@2   18->36@2   22->44@2
缺 1.5 档: 22->24@1.09（覆盖 33 设备像素 → 1.375× 上采样）
缺 2.0 档: 22->30@1.36（覆盖 44 设备像素 → 1.47× 上采样）

# QMenu 跨屏 DPR（同一 123x78 逻辑菜单）
DISPLAY1(150%) grab=185x117 dpr=1.5
DELL    (125%) grab=154x98  dpr=1.25

# 现有用例在 QT_SCALE_FACTOR 下（离屏）
QT_SCALE_FACTOR=1.25/1.5/2:
  responsivePageGeometry            Totals: 3 passed, 0 failed   (render-context dpr=1.25/1.5/2)
  fixedHeightsFollowTextScale       Totals: 3 passed, 0 failed
  interactiveTargetsMeetMinimum     Totals: 3 passed, 0 failed
  settingsRowsFitAtNarrowWidthAndLargeText  Totals: 3 passed, 0 failed   (1.5)
  refinedContextFitsAutomaticGroupsAndLargeText Totals: 3 passed, 0 failed (1.5)
  prototypeSystemPagesAndResponsiveInspector   Totals: 3 passed, 0 failed (1.5)
```

## 附录：探针源码

`docs/design/dpi-probe.cpp`（与本报告同提交）。运行方式：按 §2.1 的编译命令编译后，`probe.exe measure` 输出 JSON；`QT_SCALE_FACTOR`/`QT_SCREEN_SCALE_FACTORS` 的环境变量含义见 §2.1。

## 处置与修订（2026-11-26）

- **DEF-1 已修**：`UiIcons` 档位按屏幕集合重算、缓存按有效 DPR 分桶、`invalidate()` + `DpiWatcher` 驱动刷新（commit `e4d1276`）。
- **DEF-2 前提修订**：Qt 6.10 的 `QLabel::setPixmap` 内部存 `QIcon` + 逻辑尺寸，绘制时按**控件自身 devicePixelRatio()** 向 QIcon 取图（app DPR 只在 `QLabel::pixmap()` 走）；依据 qtbase v6.10.2 `qlabel.cpp` 的 `setPixmap`/`paintEvent`——
  22 处 label 位图在**窗口所在屏的 DPR 变化**时会由 `paintEvent` 重新取图（`QLabel::pixmap()` 访问器才用 app DPR），因此无需迁移；清晰度依赖 `changed` 后重设。真正需要重设的是持久 `QIcon` 副本（5 处已补，`e4d1276`）。
- **DEF-4 已修**：弹层边框改 `0.5/devicePixelRatioF()`，覆盖率测试从 1.5 降到 1.0（`ec03f73`）。
- **DEF-5 已修**：网站测试状态点按 `devicePixelRatioF()` 生成（`f6eb2f1`）。
- **DEF-6 已修**：`StatusShape` 删除默认 `dpr=2.0`，强制显式传参（`f6eb2f1`）。
- **DEF-3 / DEF-7 接受并登记**（见规范 §10bis）：纯装饰/固有重采样，收益低于风险。
- **未验证仍保留**：真实换屏/热插拔时序、RDP、Windows 10、200%+ 真机；离屏用 test-only 覆盖点模拟。

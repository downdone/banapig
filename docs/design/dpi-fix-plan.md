# DPI 缺陷针对性修复方案（DEF-1 … DEF-7）

> 状态：reference；背景/专项材料，不单独新增当前约束。当前任务与主题归属见[文档入口](../README.md)。

| 项 | 值 |
| --- | --- |
| 基线 | 分支 `feature/showroom-overhaul`，HEAD `2054eba`，工作树干净（2026-11-26 复核） |
| 输入 | `docs/design/dpi-audit-report.md`（复核版）、`docs/design/ui-component-specification.md` |
| 行号口径 | 全部在本 HEAD 上用 `grep`/`read` 重新核对；**不沿用审计报告的行号**（报告基线是 `a82445d`） |
| 交付物 | 本文件（唯一新增）。代码、测试、文档改动由实施 agent 按 §1 的批次执行 |
| 验收口径 | 只用程序化断言与门禁；"目检"仅作补充，任何 DoD 都不依赖视觉判断 |
| 评审状态 | **已复核并修订（2026-11-26）**：① 删除"QIcon 消费者 paint 自动取新档"的错误论断 → 新增 §3.2 重设覆盖表 + 5 处补齐（另 1 处登记为无残留）；② 批次 1 DoD 改为 test-only DPR 过渡 + 位图 dpr 断言（稳态断言作废）；③ 回滚依赖、`MainWindow.cpp:456` 位置、`websiteMark` 24 DIP、弹层 Surface 底色、信号依据 全部修订 |

## 0. 结论先行

| DEF | 级别 | 结论 | 批次 |
| --- | --- | --- | --- |
| DEF-1 图标 DPR 档位首次调用后冻结 | 高 | **修**：缓存按「effective app DPR」分桶 + 档位每次重建；**补齐 5 处持久 QIcon 消费者的重设**（另 1 处登记为无残留） | 1 |
| DEF-2 22 处 QLabel 位图不随 DPR 重取 | 中 | **修**：统一入口 `UiIcons::pixmap(...)`（显式 effective dpr）+ 复用 `AppearanceNotifier::changed` 刷新；22 处机械迁移，刷新接线 22 处中 20 处已有、补 2 处 | 1 |
| DEF-3 QSS 1px 在 125% 呈 1.00/1.25 交替 | 低-中 | **不修，登记为已接受限制**；只修错误注释，并把 `UiHairline` 的恒 1 设备像素写成测试 | 2 |
| DEF-4 `GroupPickerPopup` 半像素内距用 DIP | 低 | **修**：2 行，改成 `0.5/devicePixelRatioF()` + `QPen(...,0)` | 2 |
| DEF-5 网站状态点硬编码 `setDevicePixelRatio(2)` | 低 | **修**：按控件实际 DPR 生成；**与 `check_ui_tokens` 新规则同一 commit** | 3 |
| DEF-6 `StatusShape::pixmap` 默认 dpr=2.0 | 低 | **修**：删除默认参数，编译期强制显式传值 | 3 |
| DEF-7 125% 图标档位落半物理像素 | 低/信息 | **不修，登记**；改档位会改设计值（`ShadowrocketStyle.h:19` 有 `static_assert`） | 3（仅文档） |

一句话：**真正需要事件驱动的是"位图/图标的生成 DPR"（DEF-1/2）与两处描边的设备像素对齐（DEF-4/5）；1px QSS 与图标档位的半像素是 PassThrough 的固有代价，登记而不是自绘重写。**

## 1. 批次划分、依赖、DoD 与构建命令

**顺序固定为 1 → 2 → 3，不可乱序、不可只做后批。**

- 批次 2、3 的新用例要追加进批次 1 创建的 `dpi_components` 测试；**回滚批次 2/3 必须同时删掉对应用例名**，否则 `check_test_wiring.py` 报"add_test 引用了不存在的用例"。
- 批次 3 的 DEF-5 与 `check_ui_tokens.py` 的 `setDevicePixelRatio(<字面量>)` 新规则**同一 commit**：新规则会在旧 `WebsiteTestsPage.cpp:174` 上判红，单独回滚 DEF-5 会留下红门禁。
- 可单独回滚的只有：批次 1 的 `A1`（UiIcons API/缓存）、批次 3 的 DEF-6 commit；`A2` 依赖 `A1`，批次 2 与批次 3 的 DEF-5 commit 按批整体回滚。

### 批次 1：位图/图标生成 DPR 的生命周期（DEF-1 + DEF-2）

**写范围**：`src/ui/UiIcons.h`、`src/ui/UiIcons.cpp`、`src/ui/UiDpi.h`（新增，header-only）、`src/ui/MainWindow.cpp`、`src/ui/BrandSignature.h`、`src/ui/WebsiteTestsPage.cpp`、`src/ui/DetailsDrawer.cpp`、`src/ui/ConnectionOptions.cpp`、`src/ui/OutboundDialog.cpp`、22 处位图调用点所在文件（`MainWindowData.cpp`、`MainWindowHome.cpp`、`MainWindowProfiles.cpp`、`MainWindowWireGuard.cpp`、`MainWindowWorkspaces.cpp`、`ProfileCardWidget.cpp`、`PrototypeUi.h`、`SettingRow.h`）、`CMakeLists.txt`、`tests/UiTests.cpp`、`docs/README.md`。

**改动清单**

1. `UiIcons`：删除 `src/ui/UiIcons.cpp:27-34` 的 `static const QList<qreal> scales`，改为「每次建缓存时枚举屏幕」；`icon()` 缓存 key 追加 effective app DPR（§2.1 代码骨架）。新增 `iconForScales()`、`pixmap()`、`servicePixmap()`、`currentDevicePixelRatio()`、`invalidate()`、`cacheGeneration()`，以及 test-only 覆盖点 `UiIcons::Testing::{setDprOverride,setScreenScalesOverride,clear}`（§2.1.2）。
2. 新增 `src/ui/UiDpi.h`：`Snapshot` + `DpiWatcher` + `applyDpiRefresh()`（§2.2）。
3. `MainWindow`：在**页面注册循环 `src/ui/MainWindow.cpp:452-455` 之后、构造函数闭括号 `:456` 之前**创建并 `start()` `DpiWatcher`（对象名 `dpiWatcher`，父对象 `this`）。`:455` 是循环闭括号，不能建在那里。
4. **22 处位图迁移**（§2.1.1）：`UiIcons::icon(g,c).pixmap(n,n)` → `UiIcons::pixmap(g,c,n)`；`UiIcons::service(id).pixmap(24,24)` → `UiIcons::servicePixmap(id,24)`；`BrandSignature.h:16` → `TrayController::icon().pixmap(QSize(iconSize,iconSize), UiIcons::currentDevicePixelRatio())`。刷新 lambda 全部保持原样。
5. `WebsiteTestsPage.cpp:98`：在 `updateResults()` 卡片循环里重设 `servicePixmap`，**绘制尺寸保持 24 DIP**（理由见 §10）。
6. **QIcon 消费者补齐**（§3.2 表）：`MainWindow::applyAppearance()` 增 `toolbarAdd`、`nodeSearchToggle` 两处；`DetailsDrawer.cpp:41`、`ConnectionOptions.cpp:33`、`OutboundDialog.cpp:44` 各挂 `changed` 刷新。
7. `CMakeLists.txt:259` 之后新增 `dpi_components` 测试（§11）；`check_ui_tokens.py` 增「禁止 `UiIcons::icon(...).pixmap(` / `UiIcons::service(...).pixmap(`」规则（强制统一入口，批次 1 内完成，与批次 3 的 DPR 规则互不重叠）。

**DoD**

- `cmake --build` 绿。
- `build/windows-mingw/bin/banapig_ui_tests.exe dpiIconCacheFollowsDpr dpiWatcherNotifiesOnSnapshotChange dpiWatcherDrivesPixmapRefresh dpiIconConsumersFollowDpr`（`QT_QPA_PLATFORM=offscreen;QT_SCALE_FACTOR=1.5`）全绿。**区分度只能来自 test-only DPR 过渡**（离屏进程不能真实换屏/改缩放；1.5 稳态下旧代码本来就返回 33×33@1.5，禁止再用稳态断言冒充修复验证）：
  - `dpiIconCacheFollowsDpr`：① `Testing` 覆盖 `dpr=1.5`、档位 `{1,1.5}` → `UiIcons::pixmap(Play,"",22)` 为 33×33@1.5；② **不调用 `invalidate()`**，覆盖切到 `dpr=2.0`、档位 `{1,2}` → 再取必须为 **44×44@2.0**。缓存未按 dpr 分桶时这里会拿到 1.5 的旧 QIcon（≈30@1.36）→ 失败；无 `pixmap()/Testing` API 的旧实现编译失败。③ `invalidate()` 后 `cacheGeneration()` +1，且清空后仍为 44@2.0。④ 源守卫：`UiIcons.cpp` 必须含 `devicePixelRatio`、不得再含 `static const QList<qreal> scales`。
  - `dpiWatcherNotifiesOnSnapshotChange`：handler 用 `applyDpiRefresh`；`observe(基线)` 不触发；`observe(合成快照)` 触发 1 次 `changed` 且 generation +1；重复同一快照不再触发。
  - `dpiWatcherDrivesPixmapRefresh`：构造 `MainWindow` → 断言存在 `findChild<QObject*>("dpiWatcher")`、`isStarted()` 为真、`triggerSourceCount() >= 2`（证明 watcher 创建并接线，防止整条链路没接也绿）；取 `settingIcon` 位图 dpr=1.5，覆盖切 2.0 后 `watcher->observe({200,{100,200}})`，断言同一 label 的位图 **dpr==2.0、尺寸 `icons.nav*2`**（旧实现无 watcher；接线断了则保持 1.5）。
  - `dpiIconConsumersFollowDpr`：refresh 后断言 `toolbarAdd`/`nodeSearchToggle`/`connectionColumns` 的**已存 QIcon** 在显式 dpr 2.0 下可取出 2.0 位图（`button->icon().pixmap(QSize(16,16), 2.0).devicePixelRatio()==2.0`），以及 `brandMark`/`websiteMark`/直接构造的 `drawerClose` 位图 dpr==2.0。旧实现/未补站点保持 1.5。`OutboundDialog.cpp:44` 的服务行图标依赖异步结果，改用同测试内的**接线守卫**（源码必须含 `AppearanceNotifier::changed`→`updateView`）。
- 全量 `powershell -File scripts/test.ps1` 绿（含 `ui_components`、`status_shape_tests`、`prototype_ui_tests`）。
- `python scripts/check_test_wiring.py`、`python scripts/check_ui_tokens.py`、`python scripts/check_docs.py` 绿（本文件已在 `docs/README.md` 补链接）。
- 每个新用例用 RAII guard 复位 `UiIcons::Testing` 覆盖（`QVERIFY` 失败返回时也要复位，避免污染后续用例）。

**回滚粒度**：`A1` = UiIcons API/缓存（可单独回滚）；`A2` = UiDpi + 22 处迁移 + QIcon/QLabel 接线 + 测试（依赖 A1，回滚时 A1/A2 一起退）。

### 批次 2：描边设备像素对齐（DEF-3 登记 + DEF-4）

**写范围**：`src/ui/UiHairline.h`（只改注释）、`src/ui/GroupPickerPopup.h`、`docs/design/ui-component-specification.md`、`docs/verification-report.md`、`CMakeLists.txt`、`tests/UiTests.cpp`。

**DoD**

- `ctest --preset windows-mingw -R dpi_components` 中新增 `hairlineStaysOneDevicePixel`、`popupBorderStaysOneDevicePixel` 全绿；后者在 1.5 缩放下对旧代码测得的边线覆盖率 ≈1.5（失败），新代码 ≈1.0（通过）。采样必须**先用 `UiTheme::Surface` 填满画布再 `render()` 弹层**（`WA_TranslucentBackground` 下白底/透明混合会让覆盖率公式失真）。
- 规范 §11 出现「DEF-3 已接受限制」条目且带审计实测数字；`UiHairline.h:10-11` 注释改为「125% 对 QSS 1px 交替；150% 是均匀 1.5 设备像素」。
- 全量 ctest 绿 + `check_docs` 绿；新用例名追加进 `dpi_components`（不新建 add_test 名）。

**回滚粒度**：单 commit（注释 + 弹层 + 文档 + 测试一起退）。

### 批次 3：剩余低危（DEF-5 + DEF-6 + DEF-7 登记）

**写范围**：`src/ui/WebsiteTestsPage.cpp`、`src/ui/StatusShape.h`、`scripts/check_ui_tokens.py`、`docs/design/ui-component-specification.md`、`docs/verification-report.md`、`CMakeLists.txt`、`tests/UiTests.cpp`。

**DoD**

- `ctest --preset windows-mingw -R dpi_components` 中新增 `websiteStatusDotsFollowDevicePixelRatio`、`statusShapePixmapsMatchRequestedDpr` 全绿；前者在旧代码（硬编码 2）于 `QT_SCALE_FACTOR=1.5` 下失败。
- 删除 `StatusShape.h:16` 默认参数后全仓编译绿（生产 3 处调用均已显式传 dpr：`MainWindowState.cpp:82`、`ProfileCardWidget.cpp:325-326`；测试已显式）。
- **同一 commit**：`check_ui_tokens.py` 新规则 + 其 `--self-test`；`python scripts/check_ui_tokens.py` 与 `--self-test` 均 exit 0（规则在旧 `:174` 上会命中 → 修复前 RED 证据）。
- 规范 §1.6 登记 DEF-7；全量 ctest 绿。

**回滚粒度**：DEF-5+规则一个 commit（捆绑）；DEF-6 单独一个 commit。

### 构建/测试环境（本机已核对 `build/windows-mingw/CMakeCache.txt`）

```powershell
$env:BANAPIG_MINGW='<local-path>'
$env:BANAPIG_QT='<local-path>'
powershell -NoProfile -File scripts/build.ps1 -Preset windows-mingw
# 定向（批次 1）
$env:QT_QPA_PLATFORM='offscreen'; $env:QT_SCALE_FACTOR='1.5'
build\windows-mingw\bin\banapig_ui_tests.exe dpiIconCacheFollowsDpr dpiWatcherNotifiesOnSnapshotChange dpiWatcherDrivesPixmapRefresh dpiIconConsumersFollowDpr
# 全量（每批收尾）
powershell -NoProfile -File scripts/test.ps1 -Preset windows-mingw
```

## 2. 两个关键设计决策

### 2.1 DEF-1 与 DEF-2 **合并**为「按 effective DPR 生成」生命周期

**结论：合并。** 两者是同一根因的两层表现：位图/图标只在「采集那一刻」按当时的 DPR 生成一次，缺少「DPR 变化后重建」的契约。合并成一套契约：**一个 effective DPR 来源 + 两个渲染入口 + 一个刷新入口**。

- **effective DPR 来源**：`UiIcons::currentDevicePixelRatio()`。生产 = `qApp->devicePixelRatio()`（= 所有屏幕 DPR 的最大值，审计实测主屏 1.25/副屏 1.5 时为 1.5）；测试可被 `Testing::setDprOverride()` 覆盖。**不在控件构造时读 `label->devicePixelRatioF()`**（未 show 的控件该值不可靠）；用 app 最大值是安全的：任意窗口 dpr ≤ app dpr，只会过采样（下采样），不会放大。
- **QIcon 入口**：`UiIcons::icon(glyph,color)`，给 `setIcon/addAction/QIcon::paint` 用；缓存按 effective DPR 分桶，档位每次重建。
- **QLabel 入口**：`UiIcons::pixmap(glyph,color,logicalSize,dpr=0)`（`0` = `currentDevicePixelRatio()`）与 `UiIcons::servicePixmap(id,logicalSize,dpr=0)`。**22 处 QLabel 一律走它**：生产行为与原 `.pixmap(n,n)` 逐位一致（原 2 参重载内部也取 app dpr），但把请求 dpr 变成显式、可测试的契约。不用这种入口的话，"DPR 变化后 label 位图 dpr 正确"在离屏环境无法被程序化断言（见 §1 DoD）。
- **刷新入口**：`UiDpi::applyDpiRefresh()`（唯一实现 = `UiIcons::invalidate(); UiTheme::notifier()->changed();`），由 `DpiWatcher` 在 DPR/屏幕集合变化时调用一次。`changed` 已经是既有刷新总线：22 处 label 里 20 处已挂它的 lambda，重取即用新 effective DPR 重建；补 2 处漏挂。
- **QIcon 副本（本轮评审补齐）**：`QToolButton/QAction::setIcon` 保存 `QIcon` **值副本**，`QIcon::paint` 只在该副本已有档位里按 painter dpr 选图，**不会回查 `UiIcons` 缓存**。因此 `invalidate()` 只清 `QHash` 不够；持久控件图标必须在 `changed`（= `applyAppearance`/控件自己的 lambda）里重新 `setIcon`。逐站点处置见 §3.2。

**统一入口骨架**（实施时按此落地）

```cpp
// src/ui/UiIcons.h 追加（含 <QList>、<QPixmap>）
QIcon icon(Glyph glyph, const QString& color={});                  // QIcon 消费者；缓存按 effective dpr 分桶
QIcon iconForScales(Glyph glyph, const QString& color, const QList<qreal>& scales); // 纯渲染，不读全局
QPixmap pixmap(Glyph glyph, const QString& color, int logicalSize, qreal dpr=0);    // 0 = effective
QPixmap servicePixmap(const QString& id, int logicalSize, qreal dpr=0);            // 同上（服务 PNG）
qreal currentDevicePixelRatio();   // 生产 = qApp->devicePixelRatio()；测试可覆盖
void invalidate();                 // 清缓存：屏幕集合 / effective DPR 变化时调用
quint64 cacheGeneration();         // 每次 invalidate() +1（诊断与测试）
namespace Testing {                // 仅测试使用，生产零调用；见 2.1.2
void setDprOverride(qreal dpr);                        // 0 = 关闭
void setScreenScalesOverride(const QList<qreal>& scales); // 空 = 关闭
void clear();                      // 复位覆盖并 invalidate()
}

// src/ui/UiIcons.cpp
namespace { QHash<QString,QIcon> cache; quint64 generation=0; qreal testDpr=0; QList<qreal> testScales; }
qreal currentDevicePixelRatio() { return testDpr>0 ? testDpr : qApp->devicePixelRatio(); }
static QList<qreal> screenScales() {       // 原 :27-34 的逻辑，但每次建缓存时重算
    if (!testScales.isEmpty()) return testScales;
    QSet<int> percent{100};
    for (const auto* screen : QGuiApplication::screens())
        percent.insert(qRound(screen->devicePixelRatio()*100.0));
    QList<qreal> values; for (int v : percent) values.append(v/100.0);
    std::sort(values.begin(), values.end()); return values;
}
QIcon icon(Glyph glyph, const QString& color) {
    const int percent = qRound(currentDevicePixelRatio()*100.0);   // 按 (glyph,color,effective DPR) 分桶
    const QString key = /* 原 :21-22 的键 */ + QChar::Null + QString::number(percent);
    if (const auto it=cache.constFind(key); it!=cache.cend()) return *it;
    QIcon result = iconForScales(glyph,color,screenScales());      // 建缓存时才枚举屏幕
    cache.insert(key,result); return result;
}
QPixmap pixmap(Glyph glyph, const QString& color, int logicalSize, qreal dpr) {
    return icon(glyph,color).pixmap(QSize(logicalSize,logicalSize), dpr>0?dpr:currentDevicePixelRatio());
}
QPixmap servicePixmap(const QString& id, int logicalSize, qreal dpr) {
    return service(id).pixmap(QSize(logicalSize,logicalSize), dpr>0?dpr:currentDevicePixelRatio());
}
void invalidate() { cache.clear(); ++generation; }
```

`iconForScales` 的实现 = 现有 `UiIcons.cpp:24-80` 的函数体，把 `scales` 换成参数；`addPixmap` 位置不变。`Testing::` 覆盖点只改「effective DPR / 档位集合」，不复制渲染逻辑；生产路径不引用。

#### 2.1.1 22 处位图迁移顺序（机械替换，行为逐位不变）

统一规则：`UiIcons::icon(g,c).pixmap(n,n)` → `UiIcons::pixmap(g,c,n)`；`WebsiteTestsPage.cpp:98` → `UiIcons::servicePixmap(id,24)`；`BrandSignature.h:16` 用 `TrayController::icon().pixmap(QSize(n,n), UiIcons::currentDevicePixelRatio())`。**刷新 lambda 不动**（20 处已接线，`BrandSignature.h:16` 与 `WebsiteTestsPage.cpp:98` 另补）。

| 顺序 | 文件（行） | 处数 | 先做/后做理由 |
| --- | --- | --- | --- |
| 1 | `SettingRow.h:43,45`；`PrototypeUi.h:23,30,33,34` | 6 | 共享组件，影响设置页/所有目录行；先做可让后续页面的既有用例覆盖它 |
| 2 | `MainWindowHome.cpp:67,78,104,106,136,137,179` | 7 | 首页曝光最高；7 处都在 `changed` lambda 内（`:78/:106/:137/:181`） |
| 3 | `MainWindowData.cpp:155`；`MainWindowProfiles.cpp:133`；`MainWindowWireGuard.cpp:210,253`；`MainWindowWorkspaces.cpp:360` | 5 | 页面级单点，既有测试覆盖（wireguard/subscription/data） |
| 4 | `ProfileCardWidget.cpp:324`；`WebsiteTestsPage.cpp:98,182`；`BrandSignature.h:16` | 4 | 卡片/工具窗/品牌位图，尺寸来源不同（23/24/iconSize），最后做并逐个核对尺寸语义 |
| — | **合计 6+7+5+4 = 22 处** | 22 | 迁移后用静态规则「禁止 `UiIcons::icon(...).pixmap(` / `UiIcons::service(...).pixmap(`」保证无漏网；`BrandSignature.h` 需补 `#include "UiIcons.h"`（`:16` 与新增刷新 lambda 都调用 `currentDevicePixelRatio()`） |

迁移后 22 处仍由 `changed` 重取，只是入口从 QIcon 的 2 参 `pixmap(n,n)` 改为显式 effective dpr 的 `UiIcons::pixmap(...)`；生产渲染路径相同（QIcon 内部同样取 app dpr），无视觉变化。

**方案 B（不采用）**：逐控件 `bindGlyph(QLabel*,…)` 由 helper 统一管理连接。收益是把 22 处刷新接线收口，但需要删掉 19 个既有 lambda、把 `UiIcons.h` 反向依赖 `QLabel`，且与本次 DoD 无关（DoD 要的是显式 dpr 入口）；留作以后若刷新接线再漂移时再做。

#### 2.1.2 test-only DPR 过渡（DoD 的必要条件）

离屏测试进程内无法真实换屏/改缩放，因此：
- `Testing::setDprOverride(qreal)` 改变 `currentDevicePixelRatio()`；`Testing::setScreenScalesOverride(QList<qreal>)` 改变 `screenScales()`；`Testing::clear()` 复位并 `invalidate()`。
- 用例里用 RAII guard（析构时 `clear()`），保证断言失败提前返回也不污染后续用例。
- **生产代码不得调用 `Testing::`**；静态门禁（`check_ui_tokens.py`）可加一条：`Testing::` 只允许出现在 `UiIcons.cpp` 与 `tests/`（未在本次范围则写进 verification-report 作为人工复核项）。

### 2.2 屏幕变化信号：快照比较 + 触发源（含 QScreen 的真实能力）

`QScreen` 在 Qt 6.10.2 **没有** `devicePixelRatioChanged` 信号（`qscreen.h:123-131` 无该信号；`devicePixelRatio` 属性的 NOTIFY 是 `physicalDotsPerInchChanged`）。而审计实测 **logicalDpi 恒为 96**，Windows 改缩放的表现是**逻辑几何变化**（如 2560×1440 屏 125%→150% 时逻辑尺寸 2048×1152→1707×960），因此：

| 来源 | 作为依据？ | 说明 |
| --- | --- | --- |
| `QGuiApplication::screenAdded/screenRemoved` | **是（主）** | 屏幕集合变化 → app DPR 最大值变化；新屏加入时立即 `watch(newScreen)` 接上该屏信号 |
| `QScreen::geometryChanged` / `availableGeometryChanged` | **是（主）** | Windows 缩放变化的可靠代理（逻辑几何必变） |
| `QScreen::physicalDotsPerInchChanged` / `logicalDotsPerInchChanged` | 冗余，非依据 | 是面板物理 DPI / 96 逻辑 DPI，不代表缩放档位（审计 A2：logicalDpi 恒 96）；接上无害但不写进依据 |
| `QEvent::DevicePixelRatioChange`（`qcoreevent.h:291`）经 qApp 事件过滤器 | **是（提前量）** | 窗口 dpr 变化时立即触发；Qt 对 QWidget 的投递时序未在仓库验证，故只作提前量，正确性由快照比较兜底 |
| `QWindow::screenChanged` | **不采用** | 需要 windowHandle、逐窗口接线；app DPR 是最大值，跨到低 dpr 屏本就不需重建 |
| 周期性校验 | **不采用** | 延迟 + 常驻 wakeup；测试不可控 |

**信号重连/生命周期**：`start()` 先记录基线并 `watch()` 当前所有屏幕；`screenAdded` 时对新屏补 `watch()` 再 `schedule()`；`screenRemoved` 时不手工断开（`QScreen` 销毁后 Qt 自动断开），只 `schedule()`；`DpiWatcher` 父对象是 `MainWindow`，窗口销毁时事件过滤器与屏幕连接随之解除，`GuiHost` 重建窗口会新建 watcher。

**最小实现**（`src/ui/UiDpi.h`，header-only，无 `Q_OBJECT`，不需要改 CMake 源码表）：

```cpp
namespace banapig::UiDpi {
struct Snapshot { int appPercent=0; QList<int> screenPercents;
                  bool operator==(const Snapshot&) const = default; };
inline Snapshot currentSnapshot();                    // currentDevicePixelRatio()/每屏 percent，排序去重
inline void applyDpiRefresh() {                       // 唯一刷新入口，也是测试注入的 handler
    UiIcons::invalidate(); UiTheme::notifier()->changed();
}
class DpiWatcher final : public QObject {
public:
    using Handler = std::function<void()>;
    explicit DpiWatcher(Handler h, QObject* parent=nullptr);   // 设 objectName("dpiWatcher")
    void start();                 // 记录基线 + 接 app/每屏信号 + qApp 事件过滤器
    void observe(const Snapshot&); // 与基线不同才调 handler（幂等；测试用合成快照）
    void refresh() { observe(currentSnapshot()); }
    bool isStarted() const;       // 测试断言"确实接线了"
    int triggerSourceCount() const; // 已连接的应用级+每屏信号数（诊断/测试）
private:
    void schedule();              // pending_ + QTimer::singleShot(0,...) 合并连续信号
    bool eventFilter(QObject*, QEvent*) override;  // DevicePixelRatioChange → schedule()
};
}
```

`MainWindow` 构造函数末尾：`auto* watcher = new DpiWatcher(&applyDpiRefresh, this); watcher->start();`（无成员变量，父对象自动析构，`MainWindow.h` 不动）。托盘独立模式没有 QLabel/QToolButton，不需要 watcher。

## 3. DEF-1 图标 DPR 档位冻结

**根因**：`src/ui/UiIcons.cpp:27-34` 的 `static const QList<qreal> scales` 在首次 `icon()` 调用时枚举一次屏幕，之后永不更新；`src/ui/UiIcons.cpp:20` 的 `cache` 也没有失效入口。全仓 `screenChanged|devicePixelRatioChanged|screenAdded|screenRemoved` **0 命中**（本次复核仍然如此）。QIcon 缺档时 `QIcon::pixmap(QSize, dpr)` 用最近档位并改写 `devicePixelRatio`（审计实测：22 DIP 在 200% 只有 30px 源，1.47× 上采样）。

### 3.1 方案

- **A（推荐，已选）**：`icon()` 缓存 key 追加 effective dpr、缺缓存时用 `screenScales()` 重建；`invalidate()` 清空。**QIcon 存储型消费者不自动跟随**，必须在 `changed` 时重设（§3.2）；绘制型消费者（`MainWindow.cpp:107` 侧栏委托、`QIcon::paint`）每次 paint 重新调 `icon()`，缓存重建后自然拿新档位。
- **B（不采用）**：固定生成 7 档 `{1,1.25,1.5,1.75,2,2.25,3}`。实现最简单、无需信号，但审计已记录图标缓存 0.50→2.34 MiB 的代价，且"启动后再换屏"仍要靠缓存失效释放旧内存。仅在 A 的信号接线被否决时退回 B。

### 3.2 QIcon 存储型消费者：重设覆盖表（本轮评审补齐）

`setIcon()` 保存 QIcon 副本；`invalidate()` 不会影响它。已知全部 `setIcon(UiIcons::…)`/`addAction(UiIcons::…)` 站点（逐文件核对）：

| 站点 | 现状 | 处置 |
| --- | --- | --- |
| `MainWindow.cpp:460-472`（statusAlarmDetails/statusResolve/toggleSidebar/settingsNav/locateAction/browseGroup/nodeToolsButton/nodeSortButton/addSubscription/updateProfile/clearLogViewButton/followLatestLogs/saveCustomRules/搜索框 QAction） | 都在 `applyAppearance()` 内，`changed` 时重设 | 无需改（`applyDpiRefresh` 发 `changed` 即覆盖） |
| `MainWindow.cpp:303 toolbarAdd` | 仅构造时 setIcon；`MainWindowNavigation.cpp:289` 只 setVisible | **补**：在 `applyAppearance()` 里重设（`G::Plus, Brand`） |
| `MainWindowProxy.cpp:46 nodeSearchToggle` | 仅构造时 setIcon | **补**：在 `applyAppearance()` 里重设（`G::Search, Secondary`） |
| `MainWindowProxy.cpp:37/60/67/158/160` | browseGroup/sort/tools 已在 `:468`；locateAction_ 在 `:467`，`:160` 的按钮走 `setDefaultAction` 跟随 action | 无需改 |
| `MainWindowProfiles.cpp:134-135` | `updateIcons` 已连 `changed`（`:138`） | 无需改 |
| `MainWindowHome.cpp:396` | 在 `updateHome()`；`applyAppearance→updateState` 会调用 | 无需改 |
| `MainWindowNavigation.cpp:88` settingsNav | 也在 `applyAppearance`（`MainWindow.cpp:465`） | 无需改 |
| `MainWindowWorkspaces.cpp:277` | `updateWorkspaceNavigation()`；`applyAppearance→updateState` 每次都调 | 无需改（评审列表提到，实测已覆盖） |
| `ConnectionDetailsDialog.cpp:56/72` | `changed` lambda 重设全部 copy 图标 | 无需改 |
| `ProfileCardWidget.cpp:337-338` | `updateAppearance()` 连 `changed`（`:250`） | 无需改 |
| `WebsiteTestsPage.cpp:90/100/149/164` | `:90/:149` 经 `changed`；`:100` 的详情按钮图标在 `updateResults`（`:164`）重设 | 无需改 |
| `DetailsDrawer.cpp:41 drawerClose` | 按需创建后长期存在，无刷新 | **补**：`changed` lambda |
| `ConnectionOptions.cpp:33 connectionColumns` | 数据页构造时创建、长期存在，无刷新 | **补**：`changed` lambda |
| `OutboundDialog.cpp:44 服务行图标` | 工具窗按需打开、可长期停留；行图标由 `updateView()` 从异步结果重建 | **补**：`changed`→`updateView`（图标实例需异步结果，测试用接线守卫） |
| `GroupPickerPopup.h:86 item 图标` | **每次点击新建 popup**（`MainWindowProxy.cpp:38-44`），图标按当时 DPR 生成，popup 关闭即弃 | **不修，登记为无残留**：不存在跨 DPR 变化的存活实例 |

**风险**：① `QHash` 静态缓存在 UI 线程独占（`UiIcons::` 共 121 处引用，全部在 `src/ui`，无 worker）；本批不加锁，在 `.cpp` 注释声明线程约束。② 缓存 key 多一个 dpr 桶，换屏后旧桶由 `invalidate()` 清掉，内存有界。③ 重设 5 处消费者的成本是 5 行，视觉无变化。④ 每次 DPR 变化会多发一次 `changed`，`MainWindow::applyAppearance()` 多跑一遍（幂等，事件频率极低）。

**验证**：见批次 1 DoD 的 4 个用例；核心是 test-only DPR 过渡下"切换 effective dpr 后不 invalidate 也拿到精确新档位"和"消费者图标/位图 dpr 变为 2.0"。真实换屏只有人工补充（审计 §6.6），不作 DoD。

**回滚 / 批次**：commit A1，批次 1。

## 4. DEF-2 22 处 QLabel 位图不重取

**根因**：`QLabel::setPixmap` 把位图烘焙进控件；`AppearanceNotifier::changed` 只在 `UiTheme::applyAppearance`（`src/ui/UiTheme.cpp:85`）内发射，触发条件是配色/对比度/文字比例，**没有 DPR 来源**。逐点复核：22 处里 20 处已挂 `changed` lambda（接线行号见 §2.1.1），漏挂的只有 `BrandSignature.h:16` 与 `WebsiteTestsPage.cpp:98`。

**方案**

- **A（推荐，已选）**：§2.1 的统一入口——22 处机械迁移到 `UiIcons::pixmap(...)`/`servicePixmap(...)`（刷新 lambda 不动），`DpiWatcher` 变化时 `invalidate()` + 发 `changed`；补 2 处接线。
- **B（不采用）**：`AppearanceNotifier` 新增专用 `bitmapsChanged()` 并把 22 处 connect 全部改成该信号。语义更干净，但要改 22 处连接、颜色/字体 lambda 与位图 lambda 混杂，回归面大；A 只需把 `changed` 的语义注释扩为「配色/对比度/文字比例/**DPR** 任一变化」。

**风险**：① 22 处机械替换是低风险但面广的改动：靠"调用形态统一后再迁移 + 静态规则 + 既有页面用例"兜底；生产渲染路径逐位不变。② DPR 变化时多发一次 `changed` → `MainWindow::applyAppearance()`（`MainWindow.cpp:445,457-476`）多跑一遍（幂等、频率极低）；若日后实测卡顿再拆 `bitmapsChanged()`（方案 B 的局部版）。

**验证**：`dpiWatcherDrivesPixmapRefresh`（label 位图 dpr 1.5→2.0，经 `applyDpiRefresh` 链路）与 `dpiIconConsumersFollowDpr`（`brandMark`/`websiteMark` 位图 dpr 2.0）。**断言的是位图 dpr（以及尺寸），不是 cacheKey 变化**（评审要求）。

**回滚 / 批次**：commit A2，批次 1（依赖 A1）。

## 5. DEF-3 QSS 1px 在 125% 的厚度交替

**根因**：QSS 的 `1px` 是逻辑像素，由 `QStyleSheetStyle` 按整数逻辑矩形绘制；125% 下 1 逻辑 px = 1.25 设备 px，覆盖率随行位置在 1.00/1.25 间跳变。`src/ui/design/ShadowrocketStyleSheet.cpp` 共 **35 条声明**（`1px` 字面出现 36 次，其中 `:132` 是注释）。`UiHairline` 本身实现正确（`src/ui/UiHairline.h:12-18`），但注释 `:10-11` 把交替档位写成了 150%（实测 150% 均匀 1.50，交替发生在 125%）。

**方案对比**

| | (a) 迁到自绘 `UiHairline` | (b) 接受 + 登记（推荐） |
| --- | --- | --- |
| 范围 | 9 条分隔线（`:25/:30/:44/:68/:167/:171/:201/:210/:278`）要落成 6 个控件类 `paintEvent`/3 个委托；结构描边（`:13/16/23/43/60/116/120/130/140/161/162/172-176/183/209/218/220/235/253/264/273`）无法用 QSS 表达为 1 设备像素，只能连输入/按钮一起自绘 | 不改代码，只登记 |
| 成本 | ≈8 文件 + 自定义绘制 + 焦点/圆角回归；且只能做到"部分线 1.0、部分 1.25"，混排比统一 1.25 更扎眼 | 1 行注释修正 + 1 条规范决策 |
| 收益 | 仅 125% 下装饰线深浅一致；150%/200% 本来均匀 | 记录事实，阻止重复调查 |
| 风险 | 高（结构描边/焦点环不可全部迁移，验收依赖目检，违反本任务约束） | 无 |

**结论：选 (b)，不修。** 理由：① 能程序化验收的 "hairline 恒 1 设备像素" 只对自绘路径成立，QSS 内部无法解决；② 1.25px 装饰线不承担信息载体（`separator` 的对比度语义已在规范 §1.1 约束）；③ 迁移会产生"部分 1.0/部分 1.25"混排；④ 成本/收益不成立。

**回归/补充**：`hairlineStaysOneDevicePixel`（dpr∈{1,1.25,1.5,2}，在设了 dpr 的 `QImage` 上画 8 行，逐行覆盖率 ∈ [0.98,1.02]）；QSS 交替**不写成"必须失败"的断言**（Qt 升级会误报），只在规范登记实测分布。

**登记位置**：`docs/design/ui-component-specification.md` §11「已决策」新增一条（125% 覆盖率 `1.00/1.25`、150%/200% `1.50/2.00`，指向审计 §C1/DEF-3）；`UiHairline.h:10-11` 注释改为"125% 交替"。不新增 ADR：这是本规范域内的已接受限制，不是产品基线偏差。

**回滚 / 批次**：批次 2，单 commit。

## 6. DEF-4 `GroupPickerPopup` 半像素内距

**根因**：`src/ui/GroupPickerPopup.h:116-118` 用 `.adjusted(.5,.5,-.5,-.5)`（0.5 DIP）+ `QPen(...,1)`（1 DIP）；对照 `src/ui/NodeFilterPopup.h:80-83` 用 `0.5/devicePixelRatioF()` + `QPen(...,0)`，`WidgetStyle.cpp:188` 同口径。

**方案**

- **A（推荐，已选）**：改为
  ```cpp
  const qreal inset = 0.5/devicePixelRatioF();
  painter.setPen(QPen(QColor(UiTheme::Border), 0));
  painter.drawRoundedRect(QRectF(rect()).adjusted(inset,inset,-inset,-inset), 8, 8);
  ```
- **B（不采用）**：抽 `UiBorder::deviceInset(qreal dpr)` 并让两个弹层/`WidgetStyle` 共用。口径更统一，但本批只 1 处偏差，抽公共函数会把 3 个文件拉进回归面；等出现第 4 个弹层再抽。

**风险**：125% 下描边 1.25→1.0（更锐）、150% 下 1.5→1.0（细一档，预期内，弹层风格与 `NodeFilterPopup` 统一）；圆角与内距不变，无布局影响。

**验证**：`popupBorderStaysOneDevicePixel`（`QT_SCALE_FACTOR=1.5`）：`QWidget anchor; GroupPickerPopup picker(&anchor); …openBelow(&anchor);` 先建以 `UiTheme::Surface` 填满的 `QImage` 画布，再 `picker.render(&painter)`（`WA_TranslucentBackground` 下必须这样合成，否则白底/透明混合会让覆盖率失真）；在高度中点沿水平扫描左右边缘，按 `(lum_surface-lum_pixel)/(lum_surface-lum_border)` 求覆盖率，断言两条竖边 ∈ [0.95,1.05]；旧代码 ≈1.5 → 失败。

**回滚 / 批次**：批次 2，与 DEF-3 同 commit。

## 7. DEF-5 `WebsiteTestsPage` 状态点硬编码 dpr

**根因**：`src/ui/WebsiteTestsPage.cpp:174` `QPixmap dotImage(16,16); dotImage.setDevicePixelRatio(2);` 画 8 DIP 圆点；16px 源在 125%/150% 覆盖 10/12 设备像素（下采样，浪费），>200% 时 1.125× 上采样。

**方案**

- **A（推荐，已选）**：按控件实际 DPR 生成，≈4 行：
  ```cpp
  const qreal dpr = devicePixelRatioF();
  const int dot = design::ShadowrocketStyle::statusMark.dot;      // =8，token
  QPixmap dotImage(qRound(dot*dpr), qRound(dot*dpr));
  dotImage.setDevicePixelRatio(dpr);
  // 绘制仍用逻辑坐标 QRectF(0,0,dot,dot)
  ```
- **B（不采用）**：把 QLabel 换成固定尺寸的小 `QWidget`，`paintEvent` 直接画圆（无位图，天然随 painter dpr）。最稳，但要改 `WebsiteTestsPage.h` 的卡片结构体与测试断言，超出"低危修复"的成本预算；留作将来状态点要动画时的方案。

**风险**：无布局变化（`dot` 控件尺寸仍为 token）；位图 dpr 正确后逻辑尺寸与像素尺寸一致。

**验证**：`websiteStatusDotsFollowDevicePixelRatio`（`QT_SCALE_FACTOR=1.5`）：构造 `WebsiteTestsPage` 后发一次 `changed`（触发 `updateResults`），遍历 `websiteStatusDot` 标签，断言 `pixmap().devicePixelRatio()==qApp->devicePixelRatio()` 且 `pixmap().deviceIndependentSize()==QSizeF(dot,dot)`；旧代码在 1.5 下 dpr=2≠1.5 → 失败。

**回滚 / 批次**：批次 3，与 `check_ui_tokens` 新规则同一 commit。

## 8. DEF-6 `StatusShape::pixmap` 默认 dpr

**根因**：`src/ui/StatusShape.h:16` `static QPixmap pixmap(const QString& state, qreal devicePixelRatio = 2.0);`。生产 3 处调用都显式传 dpr，默认值只服务测试，且在 150% 下与真实渲染不一致。

**方案**

- **A（推荐，已选）**：删除默认参数，强制显式传 dpr（编译期抓住漏传）。
- **B（不采用）**：默认改为 `qApp->devicePixelRatio()`：仍会在"忘记传"时静默取全局值，且头文件要引入 `QGuiApplication`；与生产调用点已显式传参的事实不符。

**风险**：0（无默认值调用点；`tests/UiTests.cpp:3393/3403/3404` 已显式传 `1.0`）。

**验证**：`cmake --build` 绿即证明全部调用点显式；`statusShapePixmapsMatchRequestedDpr`（dpr∈{1,1.25,1.5,2} 断言 `size()==QSize(qRound(12*dpr),…)`、`devicePixelRatio()==dpr`）作回归网。

**回滚 / 批次**：批次 3，独立 commit。

## 9. DEF-7 125% 图标档位半物理像素

**根因**：`src/ui/design/ShadowrocketStyle.h:16` `icons{14,16,18,22}` × 1.25 = 17.5/20/22.5/27.5，QIcon 取整到 18/20/23/28 后再压回逻辑矩形，≈0.5 设备像素重采样。

**结论：不修，登记。** 若要消除需把档位改成 4 的倍数（16/20/24），会改设计值并触发 `ShadowrocketStyle.h:19` 的 `static_assert` 递增约束与 `@TrailingGlyphInset` 推导（`UiTheme.cpp:164-165`），属设计决策而非缺陷修复；0.5 设备像素边缘软化在 125% 是 PassThrough 的固有代价（审计 D4），没有信息损失。登记到规范 §1.6。

**验证**：不需要（无代码改动）；审计 B4 表即事实记录，写入规范条目即可。

**回滚 / 批次**：批次 3（仅文档）。

## 10. 明确不做（与非目标）

| 不做项 | 理由 |
| --- | --- |
| QSS 35 条 1px 迁移到自绘 | §5 的成本/收益；结构描边无法统一，混排更差 |
| 图标档位改为 16/20/24 | 改设计值 + `static_assert` + QSS 推导，属独立设计变更（DEF-7） |
| 逐控件 `bindGlyph` 刷新 helper | §2.1 方案 B：要删 19 个既有 lambda、`UiIcons.h` 反向依赖 QLabel；DoD 已由显式 dpr 入口满足 |
| `websiteMark` 改用 `summaryCard.markSize`（=32，`UiDesignTokens.h:57-60`） | 该 token 是 32 DIP **容器**尺寸；服务图标按 96px 源在 24 DIP 绘制是既有视觉，改成 32 是未登记的视觉变化 → **保持 24 DIP** |
| `ProfileCardWidget.cpp:324` 的 `.pixmap(23,23)` 字面量改 token | 不是 DPI 缺陷；`markSize=40` 的标签里放 23 DIP 是既有视觉，改 22 会改变图标大小，需设计确认 |
| `GroupPickerPopup.h:86` item 图标加刷新 | 每次点击新建 popup（`MainWindowProxy.cpp:38-44`），无跨 DPR 存活的实例（§3.2 登记） |
| `QWindow::screenChanged` 逐窗口接线 | app DPR 是屏幕最大值，跨低 dpr 屏本就不需重建（§2.2） |
| 周期性 DPI 轮询 | 延迟 + 常驻 wakeup，事件源已足够 |
| 多显示器热插拔 / RDP / 真实 200% 真机验收 | 本机无条件（审计 §6.6）；CI 用 test-only 覆盖点 + 离屏矩阵 + 探针补充，不作 DoD |
| 打包 manifest 的 PerMonitorV2 复核 | 属发布检查（审计 §6.10），不在本 7 条内 |
| 托盘档位 / 服务图标 / 国旗 PNG 的 @2x | 审计 B3 判定过采样足够 |
| 窗口几何 `saveGeometry` 行为 | 审计 D2 判定安全 |

## 11. 测试与门禁注册

**新增 CTest（`CMakeLists.txt:259` 之后，`banapig_ui_tests`）**

```cmake
add_test(NAME dpi_components COMMAND banapig_ui_tests
  dpiIconCacheFollowsDpr dpiWatcherNotifiesOnSnapshotChange
  dpiWatcherDrivesPixmapRefresh dpiIconConsumersFollowDpr
  hairlineStaysOneDevicePixel popupBorderStaysOneDevicePixel
  websiteStatusDotsFollowDevicePixelRatio statusShapePixmapsMatchRequestedDpr
  -o "${CMAKE_BINARY_DIR}/dpi-components.xml,xml")
set_tests_properties(dpi_components PROPERTIES TIMEOUT 90
  ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_SCALE_FACTOR=1.5")
```

说明：上面是**批次 3 结束后的最终形态**；批次 1 先创建 `dpi_components` 并只列本批 4 个用例，批次 2、3 各把新用例名追加进同一个 `add_test`（不能拆成新 add_test 名复用同一用例）。**一个 add_test 承载全部 DPI 用例**——`scripts/check_test_wiring.py` 禁止同一用例被多个 add_test 引用（重复接线即失败）。进程级只取 1.5（暴露 DEF-4 的 1.5 覆盖率、DEF-5 的硬编码 2）；1.25/2.0 由用例内部显式 dpr / test-only 覆盖点覆盖，不依赖进程环境。

**test-only DPR 过渡（离屏无法真实换屏，必须用它）**：`UiIcons::Testing::{setDprOverride,setScreenScalesOverride,clear}` 只影响 `currentDevicePixelRatio()` / `screenScales()`；用例里用 RAII guard 在退出（含断言失败）时 `clear()`。不得在生产代码调用。

**静态规则**（`scripts/check_ui_tokens.py`，在 `:42-58` 的正则/PATTERNS 区增加）：

```python
# 批次 1：位图必须走显式 effective dpr 的统一入口（2 参 pixmap 形即失败）
DPR_PIXMAP = re.compile(r"UiIcons::(?:icon|service)\([^)]*\)\s*\.pixmap\(")
# 批次 3：禁止把设备像素比写成字面量
LITERAL_DPR = re.compile(r"setDevicePixelRatio\s*\(\s*\d")   # 只允许 devicePixelRatioF()/变量
```
两条各配 `--self-test`（命中注入样例、不误报正确写法）。`DPR_PIXMAP` 在旧 22 处上命中 → 迁移前 RED；`LITERAL_DPR` 在旧 `WebsiteTestsPage.cpp:174` 上命中 → DEF-5 修复前 RED，因此二者各自与对应 commit 同批。

**其他门禁**：`python scripts/check_test_wiring.py`（新用例必须接线且不重复）、`python scripts/check_ui_component_spec.py`、`python scripts/check_contract_headers.py`、`python scripts/check_docs.py`。新测试取子控件用 `banapig::test::requireChild`（`tests/UiTestHelpers.h:11`），不用 `findChild(...)->`（deref 棘轮）。

**探针（仅补充，不作 DoD）**：`docs/design/dpi-probe.cpp` 按审计 §2.3 编译后 `probe.exe measure`，人工复核图标档位/覆盖率。

## 12. 文档更新

| 文件 | 内容 | 批次 |
| --- | --- | --- |
| `docs/README.md:10` | 在「全审计域方法」同一行补 `[DPI 修复方案](design/dpi-fix-plan.md)`；否则 `check_docs.py` 报 "not reachable from documentation navigation" | 1 |
| `docs/design/ui-component-specification.md` | §11 增「已接受限制（DPI）」：DEF-3 覆盖率分布、DEF-7 的 0.5 设备像素重采样；§1.6 图标条目引用 DEF-7 | 2/3 |
| `docs/verification-report.md` | 每批追加一节：commit、测试名、ctest 通过数、静态门禁结果；区分"离屏 × 1.5 已自动测（test-only 过渡）"/"真实换屏未测" | 1/2/3 |
| `src/ui/UiHairline.h:10-11` | 注释改为「125% 交替；150% 均匀 1.5」 | 2 |

## 13. 需要拍板的点

1. **DEF-3 是否按本文"接受并登记"**（推荐）。若要求修，需追加第 4 批（≈8 文件自绘 + 视觉验收），会突破 3 批上限与"不依赖目检"约束。
2. **22 处 QLabel 迁到 `UiIcons::pixmap(...,dpr=0)` 统一入口**：这是本轮 DoD（位图 dpr 可断言）的必要条件，生产行为逐位不变；请确认接受"22 文件次机械替换 + `UiIcons::Testing` 覆盖点进入生产源码"。若要求零新增生产 API，则 DEF-2 的验收只能退回"刷新接线 + 源守卫"，区分度下降。
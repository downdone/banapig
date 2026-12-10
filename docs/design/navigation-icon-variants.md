# 导航图标候选（V1–V4）

状态：仅设计，未改代码。基线由代码实读：菜单 `UiIcons::icon()` 24 网格×1.7 排版到 18（`WidgetStyle.cpp:201` 的 `PM_SmallIconSize`）→ 有效 **1.275**；导航 `UiIcons::navigation()` 22 画布、`navigationIconStroke=1.65` 直接作设备笔画（`UiIcons.cpp:155`）→ 有效 **1.65**，重量比 **1.29**，另加六组功能色与选中强调。下文有效笔画=100% 缩放下的逻辑像素；24 网格等比时 有效=1.7×显示/24。

## 1 参数与观感

| 候选 | 显示/网格 | 笔画来源 | 有效 | 对菜单 | 槽位/gap | 色板 | 观感 |
|---|---|---|---|---|---|---|---|
| 现状 | 22/24 | 设备 1.65 | 1.65 | 1.29 | 28/10 | NS31 | 大、粗、彩 |
| V1 | 18/24 | IconStroke 等比 | 1.275 | 1.00 | 24/8 | 中性 | 与菜单同重同灰，侧栏安静，靠文字辨位置 |
| V2 | 20/24 | 设备 1.5（覆盖） | 1.500 | 1.18 | 26/9 | 现行 | 比现在细、比菜单略重，颜色原样保留 |
| V3 | 20/24 | IconStroke 等比 | 1.417 | 1.11 | 26/9 | −12% | 笔画与菜单同源，色退到背景，像菜单图标放大一档 |
| V4 | 22/24 | IconStroke 等比 | 1.558 | 1.22 | 28/10 | −12% | 最接近现状，只把粗和艳各降一档 |

## 2 共同落点

- `UiIcons::navigation()`（`UiIcons.cpp:144`）：`navigationIconStroke` 改为「0=沿用共享 `IconStroke`」的哨兵，末参传 token；V2 传 1.5。缓存键补 `size`（现键 `:149` 不含 size，改尺寸后新旧无法并存）。
- tokens（`ShadowrocketStyle.h:27-28`）：`navigationIconSize` 22→18/20/22，`navigationIconSlot` 28→24/26/28，`navigationIconGap` 10→8/9/10，`navigationIconStroke` 1.65→0 或 1.5；`navigationInkLight/Dark` 按 §5 替换。
- 槽位消费全读 token，自动跟随：`NavigationItem.cpp:15-16,22`（居中、文字起点）、`MainWindowWorkspaces.cpp:123`（labelBudget）、`MainWindow.cpp:180` 与 `MainWindowWorkspaces.cpp:232`（setIconSize）。
- 选中态：`QIcon::On` 仍取 selected ink，行底/细边/Ink 字重（`NavigationItem.cpp`）不变；QSS 无导航图标规则，`@TrailingGlyphInset` 绑 `icons.large`，V1–V3 不动。26/9 非 4 网格，须同 `opticalSpacing` 具名说明。

## 3 菜单、托盘、工具条

三者不读 `navigation*`：菜单 `icon()`+18、托盘 `trayOutlineStroke`、工具条 `icons.*` → 零影响。唯一联动是 `WorkspaceSwitcher.cpp:26` 以 18 画导航图标，改等比后由 1.35 自动降到 1.275，与菜单一致。V1 的 18 与 `icons.body`、V4 的 22 与 `icons.large` 同值但各用各 token，不互相引用。

## 4 风险

- **V1**：18 下 Dashboard/GlobePulse/齿轮需目检；分区色归零与已发布 NS31 身份冲突，`AppearanceTests:509` 的 tone 差异断言必改；备选 V1b=分区色与 Secondary 各 50% 混合，测试零改。
- **V2**：唯一覆盖网格的候选，与 VI §14.3（共享 1.7、单一 paint 入口）不一致，按原则 13 须就地声明；色未降，「彩」的反馈仍在。
- **V3**：20 不在 icons 四档（14/16/18/22），只能留独立 token；新尺寸需重出 100/120/短屏/折叠图。
- **V4**：粗只降到 1.22、尺寸差未解，「更大」的问题仍在。
- 公共：明暗两套值均已给出，光栅按 `screenScales` 分档、无需改；降饱和最弱项为浅色 Orange 3.65→3.76，仍过 ≥3:1 断言（`AppearanceTests:518`）；中性 Secondary 5.87/8.43、Ink 14.1。选中可辨靠深同色系 + Ink 字重，不靠底色，故 V1 也成立。

## 5 色板（V3/V4；保 H/L，S×0.88）

| tone | 浅 normal | 浅 selected | 深 normal | 深 selected |
|---|---|---|---|---|
| Indigo | #6c67ad | #554d9f | #a99fdb | #c3b8f1 |
| Blue | #4a799f | #2b6696 | #84aed2 | #a0c9ee |
| Violet | #8966a0 | #73468a | #b99bcf | #d1b5e5 |
| Teal | #488377 | #2a6f62 | #80b5a7 | #a5d4c6 |
| Orange | #a17949 | #8e612f | #ccac7e | #e2c192 |
| Slate | #6e8191 | #506c82 | #9daebb | #c1d0dd |

V1 中性：normal=Secondary，selected=Ink，disabled=Disabled。V2 沿用现行 24 值。

## 6 推荐与待决

先做 **V3**，**V4** 作兜底：两者同管线同色板，只差 size/槽位，回退成本=改三个 token，可先出 V3 对照图，若 20 在 120% 或 840 短屏下偏弱直接切 V4。V2 仅在必须保留设备笔画语义时选；V1 属身份变更，须先拍板。

待拍板：**导航是否继续承担六组分区功能色（NS31，0.1.17 已发布）？** 保留→V3/V4；可放弃→V1，并同步改 tone 差异断言、重出 ns31 色板图。

## 7 菜单不改、导航适配（N1–N3，2026-12-10 用户裁决）

约束：设置分类方块、卡片菜单圆块、下拉菜单全部保持原样，只改导航。对比图：`docs/design/previews/nav-adaptation-{light,dark}.png`（上行是未改动的设置分类与下拉动作，后三行是 N1/N2/N3）。

| 方案 | 形态 | 尺寸/笔画 | 槽位/gap | 与菜单的关系 | 观感 |
|---|---|---|---|---|---|
| N1 色彩适配 | 无底 | 20px，24 网格 1.7（有效 1.417） | 26/9 | 只把饱和度提到菜单色带（S 60–70），不加容器 | 导航变有颜色但更轻，侧栏仍安静 |
| N2 形态+色彩 | 实色圆角方块 | 24px tile，radius 6，inset 4，白字 16px/1.5 | 32/8 | 直接复用设置分类徽标的配方与饱和度 | 与菜单最一致，侧栏出现 5–6 个色块 |
| N3 折中 | 空心圆角方块 | 24px tile，1px 边框（浅色用 fill、深色用浅变体），中性 16px 图形 | 32/8 | 保留“方框”语言，但不用实色填充 | 有结构呼应，重量介于 N1/N2 |

**N2 的六色 fill（白字对比 ≥4.5）**：Indigo `#5450b8`、Blue `#0a6cc4`、Violet `#7a45c0`、Teal `#0b7a6b`、Orange `#a3661a`、Slate `#5a6a79`；深色描边变体 `#a39ee4/#7fb4e4/#b79ce0/#79c7b9/#d6a76a/#9fb0bf`。菜单原色板不参与这套值，避免改动菜单。

**N3 的边线**：浅色用上述 fill，深色用浅变体；图形用 Secondary/Ink，1.5 网格笔画。

**推荐**：如果要的就是“和菜单一样的方框感”，选 **N2**——它与设置徽标同配方（24/6/4/白字 1.5），只是色板独立、六档覆盖全部导航分区；选中态仍用整行 pill + Ink 字重，不做第二层高亮。若觉得侧栏色块过重，选 **N3**（结构呼应、重量低）；只想解决“寡淡”而不加方框，选 **N1**。

**风险与验证**：N2 折叠宽度 60 正好放下 24 tile（左右各 18）；高对比模式建议退化为 N3 的空心或直接 N1 线稿；导航截图（明暗/120%/折叠/Switcher）需重出；`AppearanceTests` 的 tone 差异断言保留（色相不变，只提饱和）；菜单/托盘/下拉零改动。

### 7.1 实施状态（2026-12-10，选择 N2）

已按 N2 落地：`navigationIconSize 22→24`、`navigationIconSlot 28→32`、`navigationIconGap 10→8`；`UiIcons::navigation()` 改为 24px 实色圆角方块（radius 6、inset 4、白色 16px 图形、1.5 笔画），六色填充取 `navigationBadge`；选中态方块加深 10%，整行 pill 与 Ink 字重继续作为主选中语义；高对比回退为中性线稿（不实色填充）；菜单/下拉/设置徽标未改。`AppearanceTests` 的导航断言改为：六色白字对比 ≥4.5、色相/选中/禁用差异保留、高对比下各色相同。
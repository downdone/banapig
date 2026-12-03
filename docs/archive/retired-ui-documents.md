# 已撤销的UI迭代稿与原型

状态：history；只说明演变，不构成当前约束。原文保留在Git提交 `7c2bd90a95d1532e8239ddd6c14d3f3554fbde9c`，可用 `git show <commit>:<path>` 查阅；不是丢失的未提交资料。当前行为见[交互合同](../ui-interactions.md)，视觉品牌见[VI](../design/banapig-vi.md)，DS3提案见[组件规范](../design/ui-component-specification.md)。

早期R/U09–U29阶段先后探索导航、卡片、密度、页面内任务与配色；相关选择后经ADR0060/0068/0071/0074/0085/0086和现行合同接替。旧原型不运行生产控件，不能作为当前效果证明。阶段成功/失败证据仍完整保留在验证历史，不能据设计稿推导已实现。

## 撤销清单

| 原路径 | 内容 | 当前归属 |
|---|---|---|
| `docs/archive/ui-ux-changelog.md` | UI/UX 优化记录 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/archive/ui-ux-refinement-plan.md` | Banapig 1.15.1 UI/UX 精修方案 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u09-final-spec.md` | Banapig 最终 UI 优化稿 · U09-F | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u09-final.html` | 废弃交互原型 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u09-preview.html` | 废弃交互原型 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u09-system-design.md` | U09 系统设计：从任务到接口 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u09-technology-review.md` | U09 技术选型：Widgets / QML | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u09-verge-review.md` | U09 补充评审：吸收 Clash Verge 的操作与模型优点 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u10-implementation.md` | U10 紧凑版原生实现 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u11-ui-system.md` | U11：按最终原型落实的 UI 系统设计 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u12-flat-workspaces.md` | U12：页面内工作区与层级收敛 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u13-compact-density.md` | U13：紧凑密度对齐 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u14-all-pages.html` | 废弃交互原型 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u14-shadowrocket-all-pages.md` | U14：Shadowrocket 原则驱动的全页精修设计 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u15-precision-root-causes.md` | U15：界面精细度根因与施工设计 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u16-modular-architecture.md` | U16 模块化架构与界面边界 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u16-shadowrocket-design-system.md` | U16：独立 UI 设计系统与 Shadowrocket 风格特化 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u17-visual-system-rebuild.md` | U17：全界面视觉系统重建 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u18-fast-tests-window-chrome-update.md` | U18：并发测速、窗口顶栏与应用在线更新 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u19-daymark-ui-alignment.md` | U19：参照 Daymark 的界面精修 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u20-contextual-menus-and-surfaces.md` | U20：菜单与就近操作体系 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u22-config-rethink.html` | 废弃交互原型 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u22-config-rethink.md` | U22 配置工作台重设计：先脱离现状，再核对约束 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u22-daymark-page-reaudit.md` | U22：按 Daymark 方法重审全页 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u22-page-operation-flows.md` | U22：逐页操作链与返回上下文 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u22-subscription-first.html` | 废弃交互原型 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u23-daymark-navigation.md` | U23：参考 Daymark 的 Banapig 导航重设 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u24-daymark-color-and-profile-composition.md` | U24：Daymark 配色体系与配置页重组 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u25-brighter-macos-semantic-palette.md` | U25：更明亮的 macOS 式语义配色 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u26-theme-buttons-green-switches.md` | U26：品牌蓝主按钮与绿色胶囊开关 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u27-shadowrocket-mobile-lessons.md` | U27：Shadowrocket 移动端截图的桌面交互启示 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u28-shadowrocket-task-first-delivery.md` | U28：按任务优先原则逐页实施与复核 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u29-shadowrocket-reference-audit.md` | U29：Shadowrocket 截图的设计提炼与桌面转译 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u29-task-surface-redesign.md` | U29：以任务表面重做四处界面 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u32-banapig-vi.html` | 废弃交互原型 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/design/u32-palette-comparison.html` | 废弃交互原型 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/prototypes/Banapig_Shadowrocket_Style_Interactive_Prototype_from_chatgpt.html` | 废弃交互原型 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/prototypes/ui-prototype.html` | 废弃交互原型 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/ui-apple-review.md` | U01 界面精修审视 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/ui-benchmark-research.md` | U07 对标调研：Clash Verge 与 Shadowrocket | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/ui-r10-feedback-routing.md` | R10 施工记录：反馈路由 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/ui-r2-5-sidebar-status.md` | R2.5 施工记录：侧栏状态条与共用状态句 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/ui-r2-title-slot.md` | R2 施工记录：标题槽统一与图标收敛 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/ui-r3-home-merge.md` | R3 施工记录：首页合并与代理总开关 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/ui-r3b-connectivity.md` | R3b 施工记录：首页控制区「连通性」行 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/ui-r4-subscription-nodes.md` | R4 施工记录：订阅菜单重排与首页单击即生效 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/ui-r5-states.md` | R5 施工记录：连接 / 日志 / 规则的十态 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/ui-r6-tool-windows.md` | R6 施工记录：工具窗口生命周期 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/ui-r7-empty-state.md` | R7 施工记录：空态组件（图标 + 原因 + 可聚焦动作） | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/ui-r8-tray.md` | R8 施工记录：托盘六组重排 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/ui-r9-tokens.md` | R9 施工记录：Token 检查与硬编码清零 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/ui-system-review.md` | U05 界面系统重构方案 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/ui-u07-plan.md` | U07 工作计划：原型补全与视觉结构对齐 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/ui-u08-plan.md` | U08 工作计划：对齐 Shadowrocket 风格原型 | 现行交互/组件合同；历史原文按上述提交追溯 |
| `docs/ui-u09-shadowrocket.md` | U09：Banapig 桌面体验重新设计 | 现行交互/组件合同；历史原文按上述提交追溯 |

## VI与组件规范的旧正文

上述Git提交也保留VI第1–13节及旧控件规范的完整原文。本次删除相互冲突的旧视觉值、已完成施工计划和重复验收描述；F2品牌身份/现行颜色语言仍在VI，后续组件系统设计只在DS3。原始规格和ADR没有删除或改写。

旧u32视觉识别正文也按上述Git提交追溯；原路径现只保留check_visual_tokens.py使用的字段索引，不再作为另一份VI。

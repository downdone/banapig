# F2：蕉小猪品牌收敛稿

> 状态：reference；背景/专项材料，不单独新增当前约束。当前任务与主题归属见[文档入口](../../../README.md)。

用户已确认为最终设计，已集成生产资源；软件验证与交付状态见项目状态。依据[VI13.13](../../banapig-vi.md)。

- [品牌预览](brand-preview.png) · [矢量组合](lockup-main.svg)
- [完整评审板](review-board.png) · [侧栏与深底样板](context-study.png)
- [彩色主符号](symbol-main.svg) · [单色纸白底样板](symbol-mono.svg) · [深底反白样板](symbol-white.svg)
- 实际尺寸：[16px](icon-16.png)、[20px](icon-20.png)、[24px](icon-24.png)、[32px](icon-32.png)、[48px](icon-48.png)、[64px](icon-64.png)

## 自评与优化结果

保留圆胖幼猪及抱大香蕉的品牌记忆；修正蕉尖、果柄和微笑间距，收紧组合间隔。主色为杏粉猪、暖金蕉与石墨字标，不把功能界面改成粉色。小图独立减少耳内/嘴/果腹细节并放大有效图形，16px只要求整体识别，不承诺完整表情可读。

白底、纸白底、深底和侧栏比例已目视审视；侧栏示意图形约40px、组合约180px，不是软件截图。单色资产带指定底色的面部和负形，属于屏幕样板，不能当任意叠底的专色印刷母版。

运行 `python scripts/draw-banapig-hug-refined.py` 生成36份SVG/PNG与manifest。所有SVG/XML、PNG尺寸、6档精确图标尺寸和SHA256校验通过，重复生成摘要一致。未替换qrc/ICO、托盘或安装器，没有重新发布应用。

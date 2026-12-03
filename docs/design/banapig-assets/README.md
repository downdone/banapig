# Banapig / 蕉小猪 · 正式 VI 2.0

> 状态：reference；背景/专项材料，不单独新增当前约束。当前任务与主题归属见[文档入口](../../README.md)。

用户已确认F2：圆胖幼猪抱大香蕉。规范以[VI第14节](../banapig-vi.md#14-正式-vi-20--胖猪抱大香蕉2026-12-01)为准。

![VI总览](banapig-brand-board.png)

- 主标：杏粉猪#F2C4C3、暖金蕉#EFC34A、石墨五官/字标#26282C。
- symbol、lockup、stacked：独立符号、横组合、竖组合；白字用于深底。
- wordmark：原创路径字标，比例318:92，不能拉伸或用系统字体代替。
- app-icon、icon-16至1024、ICO：包含真正的小尺寸简化；16/20/24/32px无底板，48px以上纸白圆角底。
- mono/white：指定纸白/炭黑底的屏幕样板，不是任意底色专色印刷母版。
- mascot与expression-family现在统一保持已确认微笑，不因连接状态变脸。
- pattern、release-cover、download-card、business-card：同一批准造型；不再出现香蕉身体叠猪头的旧形。

母版为scripts/banapig_brand_art.py，generate-banapig-brand.py导出SVG/PNG/ICO及manifest；Qt仅读取PNG，Windows PE与NSIS使用同源ICO。粉色只用于品牌角色，不覆盖功能界面的状态语义。功能图标由UiIcons共享24网格绘制，不把吉祥物当按钮图标。

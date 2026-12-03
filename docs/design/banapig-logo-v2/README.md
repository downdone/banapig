# Banapig VI 2.0 / 主标评审稿

状态：本目录保留历史探索稿；用户已确认F2为最终主标，正式资源见[VI资产](../banapig-assets/README.md)。设计先行依据：[VI第13节](../../archive/retired-ui-documents.md#vi与组件规范的旧正文)及[造型说明](../banapig-logo-v2-design.md)。

- [主评审板](review-board.png) · [SVG](review-board.svg)
- [软件使用样板](context-study.png) · [SVG](context-study.svg)（示意，不是已实现界面截图）
- [黑色主标](symbol-black.svg) · [暖金主标](symbol-gold.svg) · [反白主标](symbol-white.svg)
- [原创字标](wordmark.svg) · [黑色组合](lockup-black.svg) · [暖金组合](lockup-gold.svg) · [反白组合](lockup-white.svg)
- [应用方标](app-icon.svg) · [16px](icon-16.png) · [24px](icon-24.png) · [32px](icon-32.png) · [48px](icon-48.png)

生成：`python scripts/draw-banapig-logo-v2.py`，使用现有build/render-brand-svg.exe（authoring-only QtSvg）。SVG是母版，PNG为同源输出，manifest.json记录34个资产摘要。无需图像生成API；没有图片生成提示词，也没有替换当前qrc/ICO或打包。

评审判断：外轮廓从头端到香蕉内外弧连续，鼻端负形是同一路径中的孔，不存在圆猪头叠层；黑白可保留同一结构。16/20px以整体轮廓识别为主，不能宣称鼻孔细节与64px相同；小尺寸光学校正仍待最终选定后完成。侧栏样板验证图形与字标关系，不代表这版已达到所有生产场景的最终资格。

色值：石墨#26282C、暖金#EFC34A、纸白#F6F5F1、反白#FFFFFF。当前评审板组合图形约字高1.0倍，横向间距约字高0.4倍，软件窄侧栏可只留图形；真实产品字号/DPI验收留待选定后整体集成。粉色仅保留为后续辅助插画资源，不进入这一版主标。

用户反馈后的[饱满正面B稿](front-study/README.md)包含更胖的主体、正面猪耳/眼/鼻及A/B对照。

[香蕉身体动态变体C/D](banana-motion/README.md)：保留正面猪脸，比较弹力腹弧与内卷蕉尖。

最新用户转向：[E稿胖猪抱香蕉](hug-study/README.md)，以自然抱持姿态取代香蕉形身体。

最新修订：[F稿柔软幼猪抱香蕉](hug-cute-study/README.md)。

当前收敛交付：[F2蕉小猪品牌稿](hug-refined/README.md)，含独立小图光学校正与侧栏比例样板。

# fdSnap · 图标候选 01

[当前应用图标与小尺寸预览](graphite.md)。此处存档已弃用的首版图标。请查看[新图标对比](compare.html)和[设计记录](concepts.md)。

[离线查看深浅背景和小尺寸](index.html)　·　[透明 PNG 原稿](fdSnap.png)

黑色圆角底板上，三只白色框角界定区域，鼠标指针补上第四角。图形独立于文字，切换应用主题时保持轮廓一致。预览使用浏览器缩放，正式发布前仍需校准托盘像素并导出多尺寸 ICO。

## 设计参考

- [Microsoft 应用图标设计](https://github.com/MicrosoftDocs/windows-dev-docs/blob/docs/hub/apps/design/iconography/app-icon-design.md)　集中表达框选动作，以轮廓和留白保证可读性。
- [Microsoft Win32 图标尺寸](https://github.com/MicrosoftDocs/windows-dev-docs/blob/docs/hub/apps/design/iconography/app-icon-construction.md)　分别查看托盘与开始菜单使用的小尺寸，发布版需包含 16、24、32、48、256 等尺寸。
- 前后层次用细小边缘高光表现，主符号保持实白。

## 生成记录

内置 ImageGen 生成，透明背景，原始尺寸 1254 × 1254 px。以下保留视觉要求，省略外部品牌描述。

~~~text
Use case: logo-brand. Create ONE highly polished, original, immediately recognizable Windows desktop app icon for a precise screenshot and region-capture utility named fdSnap. Output a single standalone square 1:1 transparent PNG asset, straight-on, centered and filling 94% of the canvas. No lettering or type anywhere. Transparent outside the tile.
Design direction: Japanese industrial minimalism, restrained optical glass finish, a bold black-and-white professional tool. One solid near-black graphite rounded square tile with continuous smooth corners. Its top surface is satin obsidian, a subtle smooth black to charcoal lighting shift, with a very narrow colorless glass rim catching a soft silver glint from the upper left, refined optical depth, no metallic frame. Inside is an extremely crisp white geometric region-select symbol. Exactly THREE separate L-shaped pure ivory white thick strokes forming the upper left, upper right and lower left corners of an implied square capture frame. Consistent thick stroke about 7.5 percent of the tile width, gently radiused bends and round ends. Generous dark negative space between all strokes. The missing bottom right corner is replaced by a bold solid white classic mouse cursor arrow, its sharp tip aimed up and left near the center of the tile and its short diagonal stem pointing down-right. Make cursor and frame visually balanced, with generous inset, avoid touching. The arrow must be an unmistakable standard mouse pointer silhouette, not a paper plane. This should read very clearly at 16px. White shapes have the subtlest milky glass raised edge, faces solid white for contrast. Flat front-on elevation, exact geometric craftsmanship. Strictly neutral grayscale only. No blue tints, no gradients on symbol, no extra lines, no camera, no dots, no sparkles, no lens flare, no thick bevels or chrome, no watermark, no floor, no ambient shadow outside tile, no mockup, no presentation board, no grid.
~~~

# fdSnap 截图图标

![石墨底、暖白取景框与蓝色画面](fdSnap-finalist.png)

暖白取景框围住一块蓝色画面，波纹与宣传片中的潮汐呼应。24 像素及以下加粗框角，略微收小中心，去掉细波纹和高光线，保留四周空隙。应用内切换颜色风格时，桌面与托盘图标保持一致。

![浅色与深色底的图标](scissors-sizes.png)

- [矢量母版](fdSnap.svg) 由路径绘制，Windows [多尺寸图标](../../assets/fdSnap.ico) 包含 16 至 256 像素的十个尺寸。
- [工具栏](fdSnap-glass.png) 和 [马赛克面板](fdSnap-options.png) 是原生绘制结果。
- [Microsoft 应用图标设计](https://github.com/MicrosoftDocs/windows-dev-docs/blob/docs/hub/apps/design/iconography/app-icon-design.md) 用于检查小尺寸轮廓和颜色层次。

## 复现图标

在已配置 Node.js 18+ 和 [@napi-rs/canvas](https://github.com/Brooooooklyn/canvas) 1.2.1 的开发环境中运行 `node tools/build-icon.cjs`，同时生成托盘图标、设置图标与两张预览。应用编译使用已提交的图标，运行时不需要 Node.js。工具按 [MIT 许可](../../tools/canvas-LICENSE.txt) 分发，未打进安装包。校验环境为 Windows x64，canvas-win32-x64-msvc 原生模块的 SHA-256 是 `6a158c616aa57a0fcd3b60e9e7b883ef0e67af1265947d37040e9e170a6951ea`。

## 早期生成试稿存档

以下为 ImageGen 试稿和对应输入，均未用作应用图标。

[绿色试稿](fdSnap-jade.png)

~~~text
Design ONE original polished minimalist mac-quality desktop app icon for an instantaneous region screenshot utility called fdSnap, absolutely no text. A square transparent 1:1 PNG. A single centered warm porcelain-white rounded square (continuous squircle, 92% of canvas width, tiny even margin of transparent space on all sides). Straight-on orthographic, symmetrical stable silhouette. Refined very slight edge shading only to separate porcelain from white. No outline, no chunky gloss, no pedestal.
The visual idea is one very decisive, precise click. On that soft porcelain tile, place exactly THREE clean slightly rounded 90 degree L-shaped crop viewfinder brackets, each like a smoothly bent short ribbon of solid enamel, same thickness and equal length, one in upper left, one in upper right and one in bottom left, equally inset suggesting a perfect open square. Small rounded stroke ends, generous negative space between them. The three brackets are a wonderfully restrained gradient from cool seafoam jade teal at top to deep peacock teal at the bottom, luminous while retaining clear contrast on the white. The open lower right corner is completed by ONE distinct dark midnight ink slim, crisp classic desktop arrow cursor with a cut-out notch and a short diagonal stem. Its sharply pointed nose is exactly near the center of the tile, pointing up and left, its tail near the lower right margin. Tiny soft contact shadow under this arrow. Keep strong readability at 24 pixels. Keep the overall silhouette bold. The graphic spans approximately 68 percent of the tile. A signature detail: the three bracket outer bends are broader and rounder than the inner bends.
Feel: calm, lightning quick, precise, highly legible, minimal, extremely deliberate, mature professional app. Impeccable optical alignment, silk matte materials and weightless negative space. No extra shape. No red, no hot colors, no saturated background. No camera, sparkle, lens, text, letters, watermark, paper plane, bird, speed lines, lightning, badges, multiple icons, shadows outside the tile, strong bevels or metal. Transparent canvas outside white squircle.
~~~

[浅钛色试稿](fdSnap-titanium.png)

~~~text
Use case: logo-brand. A SINGLE polished, understated premium desktop app icon, the kind of precise, quietly elegant native system utility designed for an ultra-fast screenshot app. Square, 1:1 view, orthographic, no perspective. Transparent outside the icon.
One perfectly clean WARM WHITE porcelain squircle app tile with generous continuous rounded corners, centered, filling 92 percent of the canvas. Base face is silky smooth solid bone white, subtly luminous, satin edge. Precisely inset into the tile are THREE equal rounded L-shaped screenshot viewfinder corners, aligned to the top left, top right, and bottom left of an implied centered square. Each L bracket is made of solid satin TITANIUM SILVER, moderately dark warm titanium gray, with a very narrow highlight on one edge and just a little dimensionality. The small curve at each bend and rounded terminals are exact and consistent, 7 percent stroke thickness relative to tile. The open bottom right is occupied by a singular beautiful sharp, slim, quick dark graphite arrow cursor, with its tip at center pointing diagonally upward left and a short clean mouse cursor stem ending near the lower right. A subtle beveled plane on the cursor catches silver light. Make that arrow feel swift, elegant and effortlessly confident. Clear, simple geometric icon legible at 24 px. The graphic elements occupy 66 percent of the tile, with generous white breathing space. Mild contact shadows only beneath the raised symbols, no exterior cast shadow. Studio product lighting from upper left. An icon, not a photo of a physical object. A timeless tool, delicately crafted, almost flat. No chrome, no shiny glare, no lens flare, no extra strokes, no double outlines, no letters or text. NO colored accents, no green, no red, no blue, no purple. Only warm white, neutral titanium silver and dark warm graphite. No watermarks, no surroundings, no loose particles, no bubbles, no visible surface outside the solid white rounded tile, no mockup, no grid, no other icons.
~~~

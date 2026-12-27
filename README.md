# fdSnap 0.3.9 · Windows 预览版

fdSnap 是一款面向 Windows 10 和 11 的本地截屏与区域录屏工具。按 `Alt+A` 即可框选或吸附窗口、控件和段落，直接选字复制、书写标注、遮盖敏感内容，也可以把截图钉在屏幕上，滚动拼成长图，或将选区录成 MP4 和 GIF。

[单文件版](https://github.com/yitianchisidun/fdSnap/releases/download/v0.3.9/fdSnap-0.3.9-standalone-x64.exe) · [安装包](https://github.com/yitianchisidun/fdSnap/releases/download/v0.3.9/fdSnap-0.3.9-setup-x64.exe) · [离线更新包与校验值](https://github.com/yitianchisidun/fdSnap/releases/tag/v0.3.9)

**从旧版升级**　0.3.8 可在「设置 → 版本与更新」检查更新，也可等待自动提醒。0.3.7 及更早版本需先手动更新一次。下载与安装由你确认。

当前为预览版。EXE 暂无 Windows Authenticode 签名，离线更新包由客户端验证发布签名。早期 Windows 10 和多屏混合 DPI 尚未完成实机验证。

## 0.3.9 修复

- 按 `Alt+A` 后，鼠标不动也会自动预选指针下的窗口、控件或文字。单击确认，直接拖动自由框选。松开启动快捷键后，再按住 Alt 可临时绕过吸附。
- 没有可用窗口边界时，尝试在当前显示器的冻结画面里查找控件和文字。多屏之间的空隙不参与预选。
- 设置搜索中的“截屏”和“截图”支持相同的多词查找。调整帧率、清晰度、颜色和步进按钮后，最近使用会记录对应设置。移动高亮时保持文字清晰，鼠标掠过结果时只重绘侧栏。
- 修复高精度滚轮在搜索结果、快捷键分页和右键菜单中跳行的问题。

## 0.3.8 新功能

- 在设置中按 `Ctrl+F` 搜索功能、常用词或快捷键。方向键选结果，回车定位。按 Esc 先清空，再退出。[搜索动效演示](design/fdSnap/v0.3.8/fdSnap-search.mp4) · [按组合键查找](design/fdSnap/v0.3.8/fdSnap-search-keys.png)
- 在「版本与更新」中关闭或开启自动检查，或手动检查。运行时默认启动约 12 秒后首次检查，此后每小时一次，包含使用三段数字标签的公开预览版。点击系统通知或从托盘进入，可查看发布记录、跳过该版或下载。只有确认后才会启动安装程序。
- 在「截图」中选择 1–60 秒，默认 3 秒。按 `Alt+Shift+D` 开始，再按取消。也能从托盘操作。截图时按 `Ctrl+R` 预选上次导出的区域，单击确认。
- 在截图或贴图中选中文字，按 `Ctrl+Shift+C` 或右键选「复制为单行」。普通复制保留换行。这些快捷键均可在设置里更改。
- 改进控件和文字吸附，滚轮选定层级后允许指针小幅移动。首次打开设置时加入启动动效。[使用和验证记录](docs/交互试验.md)

![原生工具栏在三种合成背景上的效果](design/fdSnap/v0.3.2/fdSnap-glass.png)

[查看原生交互演示](design/fdSnap/v0.3.8/fdSnap-motion.mp4) · [拖过文字](design/fdSnap/v0.3.7/fdSnap-surfaces.mp4) · [二级菜单慢放](design/fdSnap/v0.3.2/fdSnap-submenu.gif) · [六组二级工具](design/fdSnap/v0.3.7/fdSnap-menus.png)

## 常用操作与外观

- [托盘菜单](design/fdSnap/v0.3.7/fdSnap-tray-window.jpg)在支持的系统上使用实时背景柔化。[局部反射](design/fdSnap/v0.3.7/fdSnap-local-color.png)限制高饱和背景的颜色扩散。菜单、调色盘、提示与设置采用中性底色，悬停时细微的亮度变化跟随指针。液态玻璃仍默认关闭。
- [帧率和清晰度切换](design/fdSnap/v0.3.7/fdSnap-segments.mp4)与快捷键分类支持连续反向点击、拖选和键盘操作。Tab 聚焦后按左右键逐档切换，Home / End 直达两端。
- 贴图可用 `Ctrl+=` 放大、`Ctrl+-` 缩小、`Ctrl+0` 重置大小与透明度。托盘菜单或「设置 → 保存」可打开默认目录。
- [调色盘](design/fdSnap/v0.3.7/fdSnap-color.mp4)滑过色位只预览，松手确认。优化大图涂抹、混排吸附与多张贴图的内存占用。

## 截图与菜单

- 鼠标停在成段文字上时，优先预选[整个段落](design/fdSnap/v0.3.7/fdSnap-paragraph.png)。滚轮向下切换到[单行](design/fdSnap/v0.3.7/fdSnap-text-line.png)，向上扩大。预选只分析画面，单击才确认。遇到复杂底图或竖排文字，可按住 Alt 自由框选。
- 拖动工具栏或展开选项时，[尺寸标签会让开](design/fdSnap/v0.3.7/fdSnap-badge-cross.png)，移开后恢复。没有空间时临时隐藏。
- 贴图、标注、托盘、录制的右键菜单共用一套排版。默认使用[实色](design/fdSnap/v0.3.7/fdSnap-menu-solid.png)。在「设置 → 通用」开启液态玻璃后，菜单跟随应用配色，深色截图和贴图上的菜单自动适应[深色背景](design/fdSnap/v0.3.7/fdSnap-menu-dark.png)。系统高对比度或读屏模式下优先使用原生菜单。

![同一缩放和颜色风格下的贴图、遮盖、托盘和录制菜单](design/fdSnap/v0.3.8/fdSnap-menu-glass.png)

## 试用

单独转发 `fdSnap-0.3.9-standalone-x64.exe` 即可使用截图和贴图。工具图标直接从程序读取。缺少配套文件时，字体、文字识别和录屏模块会在首次使用时写入当前用户本地缓存。公式扩展仍需另配。如果旧版正在托盘运行，先正常退出，避免重复启动时打开旧窗口。

已安装 0.2.4、0.3.0、0.3.1、0.3.2、0.3.3、0.3.4、0.3.5、0.3.6、0.3.7 或 0.3.8 时，可在「设置 → 版本与更新」中选择 fdSnap-0.3.9-x64.fdsnap。也可以直接运行 fdSnap-0.3.9-setup-x64.exe。全新安装默认创建桌面快捷方式，登录启动默认关闭。升级会识别原目录和快捷方式。首次从 MSI 迁移时按提示确认，勿手动删除程序文件。请先保存截图、停止录制。设置窗口顶部空白区可拖动，关闭后驻留托盘，彻底退出使用“退出程序”。卸载请使用 Windows 的“已安装的应用”。

在「设置 → 通用 → 颜色风格」点选或横向拖动色点，松手确认。左侧第一颗恢复石墨色。点「自定…」可修改其余六个色位，支持 HEX 输入和实时预览。选「完成」保存，Esc 放弃修改。界面颜色与标注、遮盖分别保存。

[海蓝与玻璃](design/fdSnap/v0.3.7/fdSnap-theme-blue.png) · [藤紫与实色](design/fdSnap/v0.3.7/fdSnap-theme-violet.png) · [工具栏与菜单](design/fdSnap/v0.3.7/fdSnap-theme-tools.png)

![设置页](design/fdSnap/v0.3.8/fdSnap-page-0.png)

- [搜索与性能检查](docs/0.3.8发布后检查.md) · [交互试验](docs/交互试验.md) · [截图设置](design/fdSnap/v0.3.8/fdSnap-page-1.png) · [标注](design/fdSnap/v0.3.8/fdSnap-page-2.png) · [录屏](design/fdSnap/v0.3.8/fdSnap-page-3.png) · [保存](design/fdSnap/v0.3.8/fdSnap-page-4.png) · [快捷键](design/fdSnap/v0.3.8/fdSnap-page-5.png)
- [版本与更新](design/fdSnap/v0.3.8/fdSnap-page-6.png) 支持选择发布方签名的 .fdsnap 包，仅接受更高版本。也可直接运行新版 EXE。0.3.7 及更早版本需手动选择更新包。
- 按住开关横向拖动，松手确认。左右拖动调整录屏帧率和清晰度。按住左栏沿分类上下拖动，松手切页。Esc 取消本次拖动。方向键 ↑ ↓ 可直接切页。
- 设置即时生效。默认关闭玻璃，开启选区外围调暗和直接选字。通用页的液态玻璃开关同步控制设置、截图工具栏、二级菜单、调色盘、长截图控制条、应用右键菜单和[确认窗口](design/fdSnap/v0.3.7/fdSnap-confirm.png)。识别自动选择本机可用引擎，不再需要配置语言代码。

### 自定义按键

在「设置 → 快捷键」选择全局、截图、标注、贴图、长截图或录屏。滚轮或右下角按钮翻页。共 81 个命令和 10 个鼠标配合键。点右侧键位再按组合键，或先点修饰键再按主键。按 Esc 取消录入，点屏幕上的 Esc 可绑定该键。按 Delete 清除，点「还原」恢复单项默认值。[冲突提示](design/fdSnap/v0.3.2/fdSnap-key-conflict.png)会指出重复的动作。全局注册失败时保留原绑定。鼠标配合键可选择 Ctrl、Alt、Shift 或空格，见[滚轮设置](design/fdSnap/v0.3.2/fdSnap-mouse-keys.png)。

### 常用操作与默认键位

| 需要做什么 | 操作 |
|---|---|
| 截图 | Alt+A 或单击托盘图标。先调暗全屏，自动预选窗口、控件、段落或文字行。滚轮向上扩大一级、向下缩小一级，Tab 切换整窗和控件。单击确认，拖动自由框选，按住 Alt 临时绕开吸附 |
| 全屏和扩展屏 | Ctrl+A 预选鼠标所在屏，再按预选全部屏幕。单击确认，也可直接拖动重新框选 |
| 调整选区 | 标注前按 V，拖四角或边缘、在框内滚轮缩放。拖动空白处移动，按空格可避开文字 |
| 图片调整 | 按 I 设置圆角、左转或右转 90°、水平或垂直翻转。支持重置。透明圆角推荐保存为 PNG |
| [只复制几个字](design/fdSnap/v0.3.2/fdSnap-letters.png) | 选区用 V，贴图退出绘画后，直接在文字上拖选，Ctrl+C 复制。支持词内、反向、跨行选择。按住 Shift 单击可改终点，Shift+左或右逐字调整。Shift+C 复制已识别的全部文字。Esc 取消选择。无选字时 Ctrl+C 复制图片 |
| [移动工具条](design/fdSnap/v0.3.2/fdSnap-pan.gif) | 拖动右端六点手柄、从按钮向上或下拉出工具条，或按住 Shift 拖动。按 Esc 回到拖动前的位置。二级菜单跟随移动。设置中开启液态玻璃后可观察内容穿过边缘时的折射 |
| 写字或画线 | T 后点选区输入。拖动细框移动文字，拖选字词后可替换。输入中用面板改字号和颜色，Enter 或 Shift+Enter 换行，Ctrl+Enter 提交，Esc 取消。B 画线。画笔、文字和图形工具各自可选颜色，共用上次选择。Ctrl+Z 撤销，Ctrl+Y 重做 |
| [调色盘](design/fdSnap/v0.3.7/fdSnap-color.png) | 文字、画笔、图形和实色涂抹的色位行最右侧有色环。也可以在截图选区或贴图按 K。横向调饱和度、纵向调明度，色相条独立拖动。可输入或粘贴三位、六位 HEX。点击「还原」重置当前色位，「完成」保存，Esc 取消。标注和遮盖各记住六个色位 |
| [截图取色](design/fdSnap/v0.3.2/fdSnap-eyedropper.png) | 截图时按 C，或点色盘里的「从截图取色」。方向键逐像素微调，单击或 Enter 回填色盘，Esc 返回。直接按 Ctrl+C 复制 HEX，Shift+C 复制 RGB，Ctrl+P 复制坐标。确认选区后以选区左上角为原点，之前用屏幕坐标。输入文字时使用色环，字母键保留给输入法 |
| [图形与重点](design/fdSnap/v0.3.2/fdSnap-shapes.png) | G 打开图形，选择矩形、椭圆、箭头、直线、序号、三角形、菱形、荧光、聚光或放大。按住 Shift 可约束部分形状 |
| 长截图 | 框住单屏内的滚动区，按 L。第一次滚动前点方向或按 Tab 切换下、右、上、左。手动滚动或按 A 自动滚动，空格暂停或继续，Ctrl+Z 撤回最后一段。可复制、保存或贴图 |
| 贴图 | 选区 Ctrl+T 置顶，也可从托盘贴出剪贴板的图片、短文字或 #RRGGBB。拖动移位，靠近工作区边缘轻吸附。滚轮以鼠标为中心缩放，Alt 精调，Ctrl 调透明度。中键或 Ctrl+0 重置，Ctrl+= / Ctrl+- 放大或缩小，R 收起，P 穿透，托盘可以找回 |
| 编辑贴图 | 拖选文字后按 Ctrl+C。B 画线，M 实色遮盖，K 调整当前工具颜色，Esc 结束工具，Ctrl+Z 和 Ctrl+Y 撤销或重做最后一笔。E 旋转，Shift+E 反向，H / V 翻转。Ctrl+S 保存，双击关闭 |
| 涂抹 | 按 M。选中工具可展开、收起参数。右击或 Shift+F10 打开操作菜单。敏感信息请用[不透明实色](design/fdSnap/v0.3.2/fdSnap-mask-color.png)覆盖完整，检查四周。像素化和模糊用于视觉效果，点这两种模式的色环并确认颜色会切换到实色遮盖 |
| 保存 | Ctrl+S 默认每次询问。设置里可选目录，关闭询问后保存到该目录，默认是“图片”下的 fdSnap。失败时保留选区 |
| 区域录屏 | 在未标注选区按 R，选择 15、24、30 或 60 fps 和 720p、1080p 或原尺寸。点击开始，Alt+Shift+R 暂停或继续，Alt+R 或单击托盘图标停止。[选择 MP4 或 GIF](design/fdSnap/v0.3.2/fdSnap-video.png)，均无声，GIF 最高 30 fps |
| 公式 | 本机开发目录可在标注前框单个公式，按 F。看到 LaTeX 预览后核对，按 Ctrl+C。发布包未附带可选公式组件 |
| 退出 | Esc 先关闭面板，再取消截图。关闭设置后仍驻留，彻底退出请使用设置或托盘菜单 |

## 从源代码构建

使用 Windows x64、PowerShell 7、Zig 0.13.0 和系统 .NET Framework 4.x 编译器。在项目根目录执行下列命令。运行时保留 assets 目录和同目录的文字识别、录屏模块。

```powershell
.\native\build.ps1 -Zig zig.exe
.\tests\verify.ps1
.\tests\verify-motion.ps1 -Zig zig.exe
```

本地性能回归可在构建后运行 `.\tests\measure.ps1 -Zig zig.exe`。合成场景、计时范围和优化前后的测量记录见[性能回归](docs/性能回归.md)。

完整录屏回归使用 `.\tests\verify.ps1 -Video`，需安装 FFmpeg 和 ffprobe。自行生成安装包请使用 [installer/build-exe.ps1](installer/build-exe.ps1)，参数与工具版本见[构建说明](docs/预览版0.2.3.md)。正式更新包需要发行签名，私钥不随仓库分发。

## 当前边界

- [验证记录与构建](docs/验证版.md) 包含实际测试、兼容边界、离线文字识别与可选公式组件说明。
- [打开交互样稿](preview.html) 可在浏览器试用八种图形、手绘、文字、遮盖、选区吸附、贴图缩放及快捷键配置。长截图、录制仅演示流程。样稿中预置的是示例文字，设置仅保存在当前浏览器，不会更改 Windows。
- 预览版仍在进行长图实机、声音采集、可移动图形和复杂文档识别的开发或验证。详细限制见[功能与验收记录](docs/预览版0.3.2.md)。
- [项目路线](ROADMAP.md) · [开发规范](AGENTS.md) · [产品技术方案](docs/方案.md) · [设计调研](docs/调研.md) · [图标](design/fdSnap/graphite.md) · [第三方声明](THIRD_PARTY_NOTICES.txt)

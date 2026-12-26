# fdSnap 0.2.4 · Windows x64 预览版

fdSnap 是一款面向 Windows 10 和 11 的本地截屏与区域录屏工具。按 `Alt+A` 即可框选或吸附窗口，直接选字复制、书写标注、遮盖敏感内容，也可以把选区录成无声 MP4。

**[下载 x64 安装包](https://github.com/yitianchisidun/fdSnap/releases/download/v0.2.4/fdSnap-0.2.4-setup-x64.exe)** · [离线更新包](https://github.com/yitianchisidun/fdSnap/releases/download/v0.2.4/fdSnap-0.2.4-x64.fdsnap) · [版本说明与 SHA-256](https://github.com/yitianchisidun/fdSnap/releases/tag/v0.2.4)

当前为预览版。EXE 暂无 Windows Authenticode 签名，离线更新包由客户端验证发布签名。早期 Windows 10 和多屏混合 DPI 尚未完成实机验证。

![原生工具栏在三种合成背景上的效果](design/fdSnap/fdSnap-glass.png)

[查看原生交互演示](design/fdSnap/fdSnap-motion.mp4) · [按住并拖动开关](design/fdSnap/fdSnap-switch.gif) · [展开截图工具](design/fdSnap/fdSnap-slider.png)

## 试用

已安装 0.2.3 时，可在「设置 → 版本与更新」中选择 fdSnap-0.2.4-x64.fdsnap。也可以直接运行 fdSnap-0.2.4-setup-x64.exe。全新安装默认创建桌面快捷方式，登录启动默认关闭。升级会识别原目录和快捷方式。首次从 MSI 迁移时按提示确认，勿手动删除程序文件。请先保存截图、停止录制。设置窗口顶部空白区可拖动，关闭后驻留托盘，彻底退出使用“退出程序”。卸载请使用 Windows 的“已安装的应用”。

![设置页](design/fdSnap/fdSnap-settings-0.png)

- [本次更新与实测](docs/预览版0.2.4.md) · [截图设置](design/fdSnap/fdSnap-settings-1.png) · [标注](design/fdSnap/fdSnap-settings-2.png) · [录屏](design/fdSnap/fdSnap-settings-3.png) · [保存](design/fdSnap/fdSnap-settings-4.png) · [快捷键](design/fdSnap/fdSnap-settings-5.png)
- [版本与更新](design/fdSnap/fdSnap-settings-6.png) 支持选择发布方签名的 .fdsnap 包，仅接受更高版本。也可直接运行新版 EXE。尚未配置在线更新源。
- 按住开关横向拖动，松手确认。左右拖动调整录屏帧率和清晰度。按住左栏沿分类上下拖动，松手切页。Esc 取消本次拖动。方向键 ↑ ↓ 可直接切页。
- 设置即时生效。默认关闭玻璃，开启选区外围调暗和直接选字。通用页的液态玻璃开关同步控制设置、截图工具栏与二级菜单。识别自动选择本机可用引擎，不再需要配置语言代码。

| 需要做什么 | 操作 |
|---|---|
| 截图 | Alt+A 或单击托盘图标。进入时全屏调暗。移动预选控件或窗口，Tab 切换为仅窗口，再按恢复。单击确认，拖动自由框选，Alt 可绕开吸附 |
| 全屏和扩展屏 | Ctrl+A 预选鼠标所在屏，再按预选全部屏幕。单击确认，也可直接拖动重新框选 |
| 调整选区 | 标注前按 V，拖四角或边缘、在框内滚轮缩放。拖动空白处移动，按空格可避开文字 |
| 图片调整 | 按 I 设置圆角、左转或右转 90°、水平或垂直翻转。支持重置。透明圆角推荐保存为 PNG |
| 复制一段文字 | 框住文字后稍等片刻，在移动工具 V 下直接从文字上拖选，按 Ctrl+C。空格加拖动可移动选区。无文字选中时 Ctrl+C / Enter 复制图片 |
| 写字或画线 | T 后点画面输入，Shift+Enter 换行，Enter 提交，Esc 取消输入。B 画线。Ctrl+Z 撤销最近一次编辑 |
| 涂抹 | 按 M。选中工具可展开、收起参数。右击或 Shift+F10 使用系统菜单。敏感信息请完整涂上深色或浅色遮盖，检查四周，不要使用像素化或模糊 |
| 保存 | Ctrl+S 默认每次询问。设置里可选目录，关闭询问后保存到该目录，默认是“图片”下的 fdSnap。失败时保留选区 |
| 区域录屏 | 在未标注选区按 R，选择 15、24、30 或 60 fps 和 720p、1080p 或原尺寸。点击开始，Alt+Shift+R 暂停或继续，Alt+R 或单击托盘图标停止。输出无声 MP4 |
| 公式 | 本机开发目录可在标注前框单个公式，按 F。看到 LaTeX 预览后核对，按 Ctrl+C。发布包未附带可选公式组件 |
| 退出 | Esc 先关闭面板，再取消截图。关闭设置后仍驻留，彻底退出请使用设置或托盘菜单 |

## 从源代码构建

使用 Windows x64、PowerShell 7、Zig 0.13.0 和系统 .NET Framework 4.x 编译器。在项目根目录执行下列命令。运行时保留 assets 目录和同目录的文字识别、录屏模块。

```powershell
.\native\build.ps1 -Zig zig.exe
.\tests\verify.ps1
.\tests\verify-motion.ps1 -Zig zig.exe
```

完整录屏回归使用 `.\tests\verify.ps1 -Video`，需安装 FFmpeg 和 ffprobe。自行生成安装包请使用 [installer/build-exe.ps1](installer/build-exe.ps1)，参数与工具版本见[构建说明](docs/预览版0.2.3.md)。正式更新包需要发行签名，私钥不随仓库分发。

## 当前边界

- [验证记录与构建](docs/验证版.md) 包含实际测试、兼容边界、离线文字识别与可选公式组件说明。
- [打开交互样稿](preview.html) 可在浏览器试用八种图形、手绘、文字、遮盖、选区吸附、贴图缩放及快捷键配置。长截图、录制仅演示流程。样稿中预置的是示例文字，设置仅保存在当前浏览器，不会更改 Windows。
- 原生验证版已接入窗口吸附、截屏、文字及画笔、涂抹、PNG、复制、设置和自动识别。支持无声区域录屏与截图全局改键。完整图形工具、系统贴图、滚动拼接、录音和其他快捷键自定义仍在路线中。
- [项目路线](ROADMAP.md) · [开发规范](AGENTS.md) · [产品技术方案](docs/方案.md) · [设计调研](docs/调研.md) · [图标](design/fdSnap/graphite.md) · [第三方声明](THIRD_PARTY_NOTICES.txt)

# Windows x64 独立版

## 直接使用

在 [v0.1.0 发布页](https://github.com/ExpGiftia/GiftiaToolbox/releases/tag/v0.1.0) 下载 Windows ZIP。完整解压到一个全新的可写目录，双击其中的 `GiftiaToolbox.exe`。请保留目录结构。可把整个文件夹移动到另一台 Windows x64 电脑。请勿与旧包合并或覆盖原有工具。

首次启动使用本地工具、默认参数和空白队列。默认不自动检查更新。工具路径以程序文件夹为准，不读取上级小丸目录。已有配置可以手动导入，使用自定义脚本前请确认来源。

| 位置 | 内容 |
| --- | --- |
| 程序根目录 | 主程序、Qt 6.8.3、MSVC 运行库、FFmpeg 与 FFprobe 9.1、AviSynth+ 3.7.6 和 FFMS2 5.0 |
| `tools/` | Patman x264 0.165.3223+44、x265 4.3+22+73，均提供 8-bit、10-bit 入口。相同多位深二进制由启动参数区分。另有更新解压工具 7za |
| `tools/x64/` | MediaInfo 26.12 |
| `NVEnc/` | 可选安装位置。公开版不含 rigaya NVEncC 及配套 DLL。实际编码需要受支持的 NVIDIA 显卡与驱动。部分 VPP 功能另需模型或运行库 |
| `filters/xy/` | 稳定版与开发版 x64 VSFilter，保留独立路径，通过 AVS 加载 |
| `config/` | 内置 x264 参数包与本地 settings.ini。运行偏好、用户预设、任务日志和更新缓存不会随构建打包 |
| `licenses/`、`SHA256SUMS.txt` | 第三方说明、下载地址、上游包摘要与本包逐文件校验值 |

使用 CPU 模式无需 NVIDIA 驱动。音频默认使用 FFmpeg AAC。历史 32 位插件、Nero AAC、QTGMC、Premiere Pro、DebugMode FrameServer 和可选 AI 模型均不随包分发。如有本地兼容需求，旧工具仅从本目录的 `tools/` 读取，旧版 XML 仅从 `config/` 读取。没有可用组件时，相应选项会隐藏或不可用。

## NVEnc

1. 点击“视频 → NVEnc / 显卡 → 官方下载”，或直接打开 [rigaya 官方发布页](https://github.com/rigaya/NVEnc/releases/tag/9.45)。在 Assets 中选择 [NVEncC_9.45_x64.7z](https://github.com/rigaya/NVEnc/releases/download/9.45/NVEncC_9.45_x64.7z)。请保留原始文件，不要改用 AviUtl 插件包、源码包或单个 EXE。
2. 在同一页选择“安装 NVEncC → 安装本地 7z”。程序在本地校验原包并完整解压，建议保留 1.3 GB 可用空间。安装完成后即可查询当前版本支持的选项。已有 NVEnc 目录不会被覆盖。
3. 手动安装时点“打开程序目录”，将原包内容完整解压到主程序旁的 `NVEnc` 子目录。请确认 `NVEnc/NVEncC64.exe` 和各个 DLL 在同一层。保留 `licenses` 内的上游说明与许可，点击“重新检测”。如果多套了一层文件夹请先调整路径。
4. 若需升级或修复，请先关闭所有相关任务和程序，把原 NVEnc 目录移到其他位置作为备份。内置校验仅接受指定版本，其他版本需自行核实后手动安装。没有 NVIDIA 硬件时使用 x264 或 x265 即可。

9.45 x64 上游原包 SHA-256 为 `f4eb5f73492685a628219e90ef01e58154319203ca338d191534b865512ea2a7`。公开构建只保留两份上游说明。CI 将显卡组件装在临时测试副本中，归档目录保持独立。详见[第三方许可与再分发说明](licensing.md)。

## Vmoe

安装包独立提供 [VSFilterMod r5.3.1-vmod](https://github.com/computerfan/VSFilterMod/releases/tag/r5.3.1-vmod) 的 x64 插件。路径为 `filters/vmoe/VSFilterMod.dll`，与 xy-VSFilter 的 TextSubMod 分开。无需注册系统滤镜。原包摘要为 `01aeb5b9e493a0785fe1c18386212391a04425c4544b4adba68fa42d752546c9`，声明在 `licenses/vmoe/`。

在设置中使用 AviSynth+ x64，在字幕页选择要烧录的 ASS。只打开可信脚本。该插件支持[自定义公式和 WebAssembly 标签](https://github.com/computerfan/VSFilterMod/blob/r5.3.1-vmod/docs/made-tags.md)，复杂特效可能大量占用处理器与内存。

| 选项 | 适用范围 |
| --- | --- |
| Vmoe 扩展特效 | 使用上游 TextSubMod 处理[扩展标签](https://github.com/computerfan/VSFilterMod/blob/r5.3.1-vmod/docs/tags.md)，包括 3D、曲线和[压缩行](https://github.com/computerfan/VSFilterMod/blob/r5.3.1-vmod/docs/packed-lines.md)。已有 AVS 请避免重复加载其他同名插件。 |
| Vmoe 玻璃与光效 | SDR Rec.709 视频转换为 RGB32，打开 blend_video，让玻璃、泛光、光线和混合模式可以使用背景画面。此路径为 8-bit。 |
| Vmoe HDR 字幕 | 实验模式。选择普通 SDR Rec.709 素材、ASS 和 x265 10-bit。通过两次字幕绘制合成基础画面与高光，按 203 尼特白、1000 尼特峰值输出 BT.2020 PQ 10-bit。详见[上游 HDR 原理](https://github.com/computerfan/VSFilterMod/blob/r5.3.1-vmod/docs/hdr.md)。不处理原生 PQ 或 HLG 视频的高光重建，不生成动态元数据。 |

以上入口执行字幕渲染。编写自定义标签、编译 WebAssembly、压缩脚本等工作请使用上游工具。本版本未独立验证所有标签组合或外部贴图引用。

## 从空目录构建

GitHub Actions 的 [Windows 工作流](../.github/workflows/windows.yml) 在全新的 Windows Server 2022 环境构建主程序和测试，在空目录收集运行文件，再拷贝到源码树以外测试。归档的是未经运行的原始目录。安装包不含测试文件、缓存、日志和个人设置。

手动构建需要 Visual Studio 2022 C++ 桌面工具、Windows SDK、CMake、PowerShell 7、Qt 6.8.3 MSVC 2022 x64（qtbase 与 qtsvg）、Python 3.11+、7-Zip 命令行、curl 和已登录的 GitHub CLI。开发版 VSFilter 来自 GitHub Actions 产物，下载可能因上游过期而失效。校验不匹配时构建会中止。发布 ZIP 内已包含经过校验的插件。

以下命令从新检出的仓库根目录开始执行。

```powershell
./build.ps1 -Qt "C:\Qt\6.8.3\msvc2022_64" -Tests
python windows/package.py
Set-Location build
7z a -tzip -mx=5 GiftiaToolbox-0.1.0-Windows-x64.zip GiftiaToolbox
```

脚本仅向新的 `build/GiftiaToolbox` 目录打包。若上次产物仍在，请换用新的构建目录或先备份移动原目录。依赖的下载地址和 SHA-256 在 [windows/package.py](../windows/package.py)。仓库只保存源码和构建描述。

## 自检

完整步骤见工作流。测试在发行目录的临时副本上运行，将 GiftiaSmoke.exe 和 tests 复制到副本内，创建空的 build 目录，依次运行下列命令。

```powershell
./GiftiaSmoke.exe
python tests/media.py --portable
python tests/xyfilter.py --portable
python tests/regression.py --portable
python tests/integration.py --portable
python tests/portable.py --portable
```

有合适 NVIDIA 硬件和驱动时可在 integration.py 与 xyfilter.py 命令后追加 `--gpu`。模拟 AVI 不能替代真实 PR 时间线验收。

## 本地数据

GUI 参数保存在 preferences.json，预设在 presets.json，语言、主题、兼容模式和更新偏好在 config/settings.ini。设置中切换语言会立即刷新界面，无需重启。可选每周更新从 Gyan 下载 FFmpeg，核对 SHA-256、版本、编码能力和 AVS 试读，验证成功才切换，重启生效。程序日志在 `log/压制日志/YYYY-MM-DD/`，更新日志在 `log/ffmpeg-update.txt`。

## AVS 字幕滤镜

默认的 FFmpeg 字幕功能无需额外 DLL。独立包已包含以下两版插件，无需运行注册脚本。使用 xy-VSFilter 时，在设置中选择 AviSynth+ x64。手动构建时请核对插件路径、哈希并保留随附许可。

|版本|相对程序目录的路径|DLL 的 SHA-256|
|---|---|---|
|[稳定版 20261216](https://github.com/Masaiki/xy-VSFilter/releases/tag/20261216)|`filters/xy/stable/VSFilter.dll`|223a6f0806a779454296a238da6b9d3cb9927926f840fa5af0a392386a1c7b54|
|[开发版 bbedd97](https://github.com/Masaiki/xy-VSFilter/actions/runs/52246909112)|`filters/xy/bbedd97/VSFilter.dll`|08ebb494cb46322f6f03bb062e75f8e58e331cac3f89e5112c03e00e8dc3d526|

开发版构建产物可能过期。可按[对应提交的说明](https://github.com/Masaiki/xy-VSFilter/tree/bbedd976397ed0c6e1357961f5cc9a94f82129f3)自行构建，重编译的哈希可能不同。新渲染器尚待完整回归。用文本字幕时，普通视频自动通过 FFMS2 搭桥，AVS 字幕在输出缩放前渲染。已有脚本中如已加载其他版本的 VSFilter，请避免再选 GUI 的 AVS 字幕渲染器。

要单独生成字幕蒙版，在 AVS 页选择粘贴完整脚本，关闭 GUI 字幕烧录，按实际路径、宽高、帧率、帧数修改下面的示例。开发版还可将函数名改为 MaskSub 或 MaskSubMod。常规 H.264 输出不保留透明通道。

```avs
LoadPlugin("C:\GiftiaToolbox\filters\xy\bbedd97\VSFilter.dll")
MaskSubLibass("C:\subs\demo.ass", 1920, 1080, 30, 360)
```

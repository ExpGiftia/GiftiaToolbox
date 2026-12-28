# Windows x64 构建与运行

## 构建

使用带 C++ 桌面工作负载、CMake 与 Windows SDK 的 Visual Studio 2022，安装 Qt 6.8.3 MSVC 2022 x64 的 qtbase（含 Qt Network）与 qtsvg 组件。使用 PowerShell 7，在仓库根目录运行下列命令，Qt 路径请换成本机路径。

```powershell
./build.ps1 -Qt "C:\Qt\6.8.3\msvc2022_64" -Tests
```

默认 Qt 路径是仓库内的 `build/Qt`。构建工具将 `assets/logo.svg` 渲染成多分辨率 Gt 图标并嵌入 exe。构建脚本将 Qt 动态库和平台、图像插件复制到仓库内，保留 assets 目录即可运行 GUI。运行时需要可用的 Microsoft Visual C++ x64 运行库。推荐安装思源黑体 CN。字体缺失时依次尝试其他思源黑体、Noto Sans SC 和微软雅黑 UI。

## 运行目录

推荐将本项目放在已有的小丸工具箱目录下，与原程序并存。根目录可使用以下结构。

```text
小丸工具箱/
  xiaowan.exe.Config
  app.config
  preset.xml
  tools/
    x264_64-8bit.exe
    x264_64-10bit.exe
    x265_64-8bit[gcc].exe
    neroAacEnc.exe
    x64/MediaInfo.dll
    ffmpeg.exe
    avs4x26x.exe
    AviSynth.dll
    avs/plugins/...
  GiftiaToolbox/
    GiftiaToolbox.exe
    assets/
    ffmpeg.exe
    ffprobe.exe
    AviSynth.dll
    ffms2.dll
    NVEnc/NVEncC64.exe
    encoders/Patman/x264.exe
```

- 父目录中的 `tools` 供原版编码器、MediaInfo、Nero AAC 与 32 位 AVS 使用。x264 / x265 按文件名枚举。保留原文件名，避免覆盖已有工具。配置和 preset.xml 只读。
- [FFmpeg Windows 构建](https://ffmpeg.org/download.html) 使用 [Gyan 完整静态版](https://www.gyan.dev/ffmpeg/builds/)，把 bin 下的 ffmpeg.exe 和 ffprobe.exe 放在程序旁。可在设置中启用每周更新。更新器使用 Windows curl 和 Program Files 下的 7-Zip，校验发布方提供的 SHA-256、程序版本和编码能力，并用空白 AVS 试读。通过后将版本写入 runtime/active.txt，下次启动使用。恢复基线会切回程序旁的工具。旧版 32 位工具不参与更新。已在 FFmpeg 9.1 验证转码及 AVS 试读，读取 AVS 时显式指定 `-f avisynth`。
- [AviSynth+](https://github.com/AviSynth/AviSynthPlus/releases) 选 filesonly 的 x64 AviSynth.dll。[FFMS2](https://github.com/FFMS/ffms2/releases) 选 x64 ffms2.dll。开发环境使用 AviSynth+ 3.7.6 和 FFMS2 5.0。
- [rigaya NVEncC](https://github.com/rigaya/NVEnc/releases) 下载 x64 压缩包，全部解到 NVEnc 目录。使用支持目标格式的 NVIDIA 显卡和驱动。已测试 9.45，选项会随已安装版本更新。
- [Patman x264 改进版](https://github.com/Patman86/x264-Mod-by-Patman/releases/tag/0.165.3223%2B44) 使用 x64 GCC 16.1.0 构建，解到 encoders/Patman。一个程序同时支持 8-bit 和 10-bit。在测试机上同版本 Clang 构建直接输出 MP4 时异常退出，因此使用 GCC 构建。
- PR 实时输入还需要 [DebugMode FrameServer](https://www.debugmode.com/frameserver.html)。安装后检查 Adobe 共用 MediaCore 目录下的 dfscPremiereOut.prm 和系统视频编解码器。实际版本兼容性需要用目标 PR 和时间线确认。

## 自检

完整测试依赖上述运行时，并且需要 Python 3。测试在 build 下生成合成媒体和临时报告。无需用户素材。

```powershell
./GiftiaSmoke.exe
python tests/regression.py
python tests/media.py
python tests/integration.py --gpu
```

没有 NVIDIA 设备时，集成测试可去掉 `--gpu`。原生冒烟测试覆盖主题切换、开始前负载警告、独立窗口与内嵌管理、子进程暂停和恢复、异常退出清理、控制台终止与回滚、日志时间戳、失败弹窗、主页面预设、文件命名与覆盖确认、已有文件保护、队列单项与全局设置、超时、取消、预设交换和选项枚举。媒体测试检查 VFR、扫描方式、场序和 10-bit。集成测试用普通 RGB32 AVI 模拟帧服务器的输入格式，不替代 PR 实际时间线验收。

## 本地数据

GUI 参数保存到 preferences.json，用户预设保存在 presets.json。应用设置由 Qt QSettings 保存。GUI 压制日志按日期写入本机 `log/压制日志/YYYY-MM-DD/`，更新日志为 `log/ffmpeg-update.txt`。命令行测试报告保留在测试文件旁。测试、运行库、编码工具、媒体、配置和日志均不纳入 Git。

## AVS 字幕滤镜

默认的 FFmpeg 字幕功能无需额外 DLL。使用 xy-VSFilter 时，在设置中选择 AviSynth+ x64，按下表把上游 x64 目录里的 VSFilter.dll 放到程序旁对应的子目录，保留随附许可。无需运行注册脚本。两版独立安装，可只装需要的版本。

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

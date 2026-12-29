# Giftia 工具箱 · macOS 0.1.0

适用于 macOS 14 及以上。Apple 芯片版为 arm64 原生应用，包含独立的 FFmpeg、FFprobe。无需配置 Homebrew、Compressor 或 NVIDIA 驱动。

## 从 DMG 安装

1. 在 [Windows 与 Mac 共用的 v0.1.0 发布页](https://github.com/ExpGiftia/GiftiaToolbox/releases/tag/v0.1.0) 下载 `GiftiaToolbox-0.1.0-macOS-arm64.dmg` 与 `SHA256SUMS.txt`。在同一目录执行 `grep 'macOS-arm64.dmg$' SHA256SUMS.txt | shasum -a 256 -c -`。
2. 双击 DMG，将 GiftiaToolbox 拖到右侧的“应用程序”文件夹。拷贝完成后弹出磁盘映像，从“应用程序”中打开。
3. 此版本采用临时签名，未经 Apple 公证。若首次启动提示无法验证开发者，仅在确认下载来源和完整性后，参照 [Apple 的安全打开说明](https://support.apple.com/zh-cn/102445) 处理。如果系统提示有恶意软件或文件已损坏，请停止安装。

## 界面语言

点击左下角齿轮，或按 ⌘, 打开设置。可切换简体中文、繁體中文、English 和日本語。四种语言都随应用安装。选择语言后，主界面和应用顶部菜单立即切换，设置自动保存，不弹出重启提示，也不会中断压制或清空队列。部分 macOS 系统对话框和命令会在下次打开应用时切换。最左侧的  菜单和系统全局语言保持不变。

## 第一次压制

1. 打开 GiftiaToolbox.app，拖入一个或多个视频，或按 ⌘O 选择文件。
2. 默认使用 x264、CRF 17.9、slower、8-bit、MP4。想先快速检查内容可以选择 fast。需要 HEVC 时选择 x265，或套用 10-bit 预设。MP4 的 HEVC 流使用 hvc1 标记。
3. 选择首条音轨的处理方式。默认转为 AAC 128 kbps，也可复制或移除。复制失败时可换用 MKV 或改为 AAC。需要硬字幕时为每个视频单独选择 UTF-8 的 ASS、SSA 或 SRT。
4. 默认保留源尺寸与帧率，奇数边长补齐至偶数。分辨率上限按画面高度计算。1080p 预设使用单遍 6000 kbps，平均帧率超过 60 fps 时才转换成 60 fps。
5. 点击文件夹按钮可另选输出目录。默认在源文件旁生成 `片名_x264.mp4` 或 `片名_x265.mp4` 等文件。遇到同名文件时会停止并提示。选中某一行可以调整单项设置，“应用到全部”保留其他任务各自的字幕。
6. 点击“开始压制”依次处理未完成任务。停止队列会清理当前未完成的输出，已完成结果保留。点击“在访达中显示成片”定位输出。失败时选中对应行查看原因。

## 硬件加速

- 编码器下拉菜单保留 x264 和 x265。选择 **H.264 · 硬件加速** 可输出 8-bit，选择 **HEVC · 硬件加速** 可输出 8-bit 或 Main 10。硬编使用单遍目标码率。两个硬件预设分别为 1080p 上限、60 fps 上限、6 Mbps 的 H.264，以及原尺寸、20 Mbps 的 HEVC 10-bit。
- 选择硬件编码时明确禁用软件编码替代。硬件不支持所选配置时，请改用 CPU 编码器。输出后缀分别为 `_VT-H264` 与 `_VT-HEVC`。
- 解码单独控制。自动模式查询 [VTIsHardwareDecodeSupported](https://developer.apple.com/documentation/videotoolbox/vtishardwaredecodesupported(_:))，对兼容输入请求 VideoToolbox 解码。失败后重试一次 CPU 解码。macOS 决定使用哪个媒体引擎，未验证 Intel 或 AMD 硬件。

## AviSynth+ 与扩展字幕

使用“文件 → 打开 AVS 脚本…”或 ⇧⌘O，确认信任后加入队列。仅在开始压制时运行脚本。外部代码可能读写本机文件，只运行可信脚本。内置原生 AviSynth+ 3.7.6，脚本须返回逐行 YV12 8-bit 画面，暂不读取脚本音频。需要的外部插件应提供原生 arm64 版本。视频先写入临时 Y4M，所需空间约为宽 × 高 × 帧数 × 1.5 字节，任务结束后清理。建议先用短片测试。

```avs
BlankClip(width=640, height=360, length=30, fps=30, pixel_type="YV12")
```

[原生 AVS 插件](../macos/avs/)移植了 Vmoe r5.3.1-vmod 的 Packed Lines 解包代码，可将 zlib、xz 和 zstd 压缩的 ASS 事件交给 libass 烧录。请使用未单独移动压缩行时间的原包。不能直接运行 Windows DLL。遇到已识别的玻璃、3D、HDR、曲线等未支持标签时会提示使用 Windows 版。未识别的私有标签仍可能被 libass 忽略，复杂字幕请先检查片段。

## 授权

[Giftia 许可与第三方说明](licensing.md)。独立 GPL 辅助程序、AviSynth+、Vmoe 解包插件的源码和构建材料在应用内的 `Contents/Resources/AVS-Sources`。应用界面与辅助程序通过独立进程交换文件。

## 构建

需要 Xcode、macOS SDK、Git、CMake 3.31、Ninja。首次构建会下载并编译指定提交的 AviSynth+ 与 Vmoe 解包组件。在仓库根目录执行以下命令。

```sh
./macos/build.sh
open macos/build/GiftiaToolbox.app
```

Apple 芯片默认下载 [aagedal 的 FFmpeg 9.0.2 arm64 构建](https://github.com/aagedal/ffmpeg-apple-silicon/releases/tag/v9.0.2-1)，核验 ZIP 的 SHA-256 和工具签名。打包时在 Contents/Resources 保留上游 LICENSE 与 README.md。第三方程序仅进入本地构建目录。可查阅[上游源码与构建脚本](https://github.com/aagedal/ffmpeg-apple-silicon/tree/v9.0.2-1)。

Intel Mac 需要自行提供 x86_64 的 ffmpeg 和 ffprobe，默认读取 PATH。也可在任一平台指定两个工具所在的绝对目录，例如 `FFMPEG_DIR=/usr/local/bin ./macos/build.sh`。建议使用仅依赖系统库的独立构建，包含 libx264、libx265、AAC、libass、h264_videotoolbox 和 hevc_videotoolbox。构建脚本不会复制 Homebrew 的动态库。主程序按构建机架构编译。Windows 的 CMake 入口和工程依赖保持不变。

## 制作 DMG

在应用构建完成后执行以下命令。打包依赖只需安装在构建机的虚拟环境中。

```sh
python3 -m venv macos/build/venv
source macos/build/venv/bin/activate
python3 -m pip install dmgbuild==1.6.5
./macos/package.sh
```

脚本读取应用版本与架构，在 `macos/build/` 生成 DMG 和 SHA-256 校验文件。它会校验磁盘映像、只读挂载并检查应用签名、文件内容和“应用程序”快捷方式。发布时仅将 DMG 和校验文件附在 GitHub Release 中。

## 验证

```sh
./tests/macos.sh
./tests/macos-videotoolbox.sh
./tests/macos-avs.sh
./tests/macos-menus.sh
```

A18 Pro MacBook Neo、macOS 27 的短片回归覆盖了 x264、x265、H.264 硬编、HEVC 8/10-bit 硬编、硬解码、字幕时序、中文和空格路径、缩放、120 转 60 fps、音轨、同名保护及取消清理。AVS 检查用上游工具生成的三个压缩字幕样本，逐字节比对解包内容，再用 AVS 画面验证字幕出现、消失与不支持标签提示。

未验证长片、动态 HDR 元数据或跨设备色彩一致性。当前输出为 4:2:0，识别到 PQ 或 HLG 时要求 10-bit，没有 HDR 转 SDR 色调映射。

# Giftia 工具箱 · macOS 0.1.0

适用于 macOS 14 及以上。Apple 芯片版为 arm64 原生应用，包含独立的 FFmpeg、FFprobe。无需配置 Homebrew、Compressor 或 NVIDIA 驱动。

## 从 DMG 安装

1. 在 [macOS 0.1.0 预发布页](https://github.com/ExpGiftia/GiftiaToolbox/releases/tag/macos-v0.1.0) 下载 `GiftiaToolbox-0.1.0-macOS-arm64.dmg`。同名的 `.sha256` 是校验文件。两者下载到同一目录后，可在该目录运行 `shasum -a 256 -c GiftiaToolbox-0.1.0-macOS-arm64.dmg.sha256`。
2. 双击 DMG，将 GiftiaToolbox 拖到右侧的“应用程序”文件夹。拷贝完成后弹出磁盘映像，从“应用程序”中打开。
3. 此预发布版采用临时签名，未经 Apple 公证。若首次启动提示无法验证开发者，仅在确认下载来源和完整性后，参照 [Apple 的安全打开说明](https://support.apple.com/zh-cn/102445) 处理。如果系统提示有恶意软件或文件已损坏，请停止安装。

## 第一次压制

1. 打开 GiftiaToolbox.app，拖入一个或多个视频，或按 ⌘O 选择文件。
2. 默认使用 x264、CRF 17.9、slower、8-bit、MP4。想先快速检查内容可以选择 fast。需要 HEVC 时选择 x265，或套用 10-bit 预设。MP4 的 HEVC 流使用 hvc1 标记。
3. 选择首条音轨的处理方式。默认转为 AAC 128 kbps，也可复制或移除。复制失败时可换用 MKV 或改为 AAC。需要硬字幕时为每个视频单独选择 UTF-8 的 ASS、SSA 或 SRT。
4. 默认保留源尺寸与帧率，奇数边长补齐至偶数。分辨率上限按画面高度计算。1080p 预设使用单遍 6000 kbps，平均帧率超过 60 fps 时才转换成 60 fps。
5. 点击文件夹按钮可另选输出目录。默认在源文件旁生成 `片名_x264.mp4` 或 `片名_x265.mp4` 等文件。遇到同名文件时会停止并提示。选中某一行可以调整单项设置，“应用到全部”保留其他任务各自的字幕。
6. 点击“开始压制”依次处理未完成任务。停止队列会清理当前未完成的输出，已完成结果保留。点击“在访达中显示成片”定位输出。失败时选中对应行查看原因。

## 为什么只列出两种编码器

x264 和 x265 分别是 H.264 和 HEVC 的 CPU 编码实现。Mac 版使用 FFmpeg 的 libx264 和 libx265，slower 预设沿用 Windows 版的主要调优参数。未包含 NVEncC、AviSynth、Premiere 桥接或 Windows 工具页。硬件直出可继续用 Compressor。

[MacBook Neo 的 A18 Pro 媒体引擎](https://support.apple.com/en-mt/126322)支持 H.264 和 HEVC。自动模式通过 [VTIsHardwareDecodeSupported](https://developer.apple.com/documentation/videotoolbox/vtishardwaredecodesupported(_:)) 查询本机能力，针对兼容的 H.264、HEVC 4:2:0 视频请求 VideoToolbox 解码。压制进程失败后会用 CPU 解码重试一次。可选“仅 CPU”排查兼容性问题。

Intel Mac 配备 AMD 独显时也使用系统 VideoToolbox，由 macOS 选择媒体硬件。软件不指定 AMD GPU，不保证某个配置会使用独显。[Apple 的硬件编码要求](https://developer.apple.com/documentation/videotoolbox/kvtvideoencoderspecification_requirehardwareacceleratedvideoencoder)也取决于编码格式和参数。独立诊断脚本要求硬件编码，结果与应用的 CPU 编码路径分开报告。

## 构建

需要 Xcode 及 macOS SDK。在仓库根目录执行以下命令。

```sh
./macos/build.sh
open macos/build/GiftiaToolbox.app
```

Apple 芯片默认下载 [aagedal 的 FFmpeg 9.0.2 arm64 构建](https://github.com/aagedal/ffmpeg-apple-silicon/releases/tag/v9.0.2-1)，核验 ZIP 的 SHA-256 和工具签名。打包时在 Contents/Resources 保留上游 LICENSE 与 README.md。第三方程序仅进入本地构建目录。可查阅[上游源码与构建脚本](https://github.com/aagedal/ffmpeg-apple-silicon/tree/v9.0.2-1)。

Intel Mac 需要自行提供 x86_64 的 ffmpeg 和 ffprobe，默认读取 PATH。也可在任一平台指定两个工具所在的绝对目录，例如 `FFMPEG_DIR=/usr/local/bin ./macos/build.sh`。建议使用仅依赖系统库的独立构建，包含 libx264、libx265、AAC、libass 及 VideoToolbox。构建脚本不会复制 Homebrew 的动态库。主程序按构建机架构编译。Windows 的 CMake 入口和工程依赖保持不变。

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
```

第一项用合成片段检查中英文混合路径、字幕时序像素、x264/x265、10-bit、缩放、帧率、音轨、同名保护和取消清理，需要 Python 3。第二项是可选硬件自检，分别对 H.264 和 HEVC 执行 1280×720、30 帧的硬件编码和 VideoToolbox 解码。某项硬件不支持时脚本会返回失败，应用仍可用 CPU。

本次在 A18 Pro MacBook Neo、macOS 27 上通过以上测试，并通过界面完成 HEVC 转 x264 的短片压制。Intel 主程序已交叉编译，未在 Intel 或 AMD 机器上运行。未做长时间负载、HDR 色彩一致性和动态元数据验证。当前以 4:2:0 输出，识别到 PQ 或 HLG 时要求 10-bit，未提供 HDR 到 SDR 的色调映射。

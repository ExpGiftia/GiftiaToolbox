# GiftiaToolbox 授权与第三方说明

## 原创文档

除非另有标注，ExpGiftia / GiftiaToolbox 的原创文档默认使用 [知识共享署名—相同方式共享 4.0 国际许可协议](https://creativecommons.org/licenses/by-sa/4.0/deed.zh-hans)（`CC-BY-SA-4.0`）。适用于根目录 README、`docs/` 内的原创说明、`windows/README.txt` 以及项目发布说明。仓库中的 [docs/LICENSE](https://github.com/ExpGiftia/GiftiaToolbox/blob/main/docs/LICENSE) 提供[官方许可全文](https://creativecommons.org/licenses/by-sa/4.0/legalcode.zh-hans)。

- 允许复制、分发、翻译和改编这些文档，包括用于商业目的。
- 分享时请保留作者及相关声明，注明来源，附上许可链接，标明所做修改并保留此前的修改说明。不得暗示作者为使用者背书。
- 分享改编作品时，须按 CC BY-SA 4.0 或该协议允许的兼容许可授权改编部分。不得施加限制接收者行使许可权利的额外条款或技术措施。
- 本许可不涵盖软件及代码片段、商标、图标、第三方内容、许可证原文和已单独授权的材料。文档的商用许可不授予主程序的商业使用权。

署名示例（请按实际情况修改）

> 改编自 ExpGiftia 的 [GiftiaToolbox 使用文档](https://github.com/ExpGiftia/GiftiaToolbox)，按 [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/) 提供。本版本调整了章节顺序并补充了操作示例。

## 自有代码

本仓库的 GiftiaToolbox 原创代码（Windows 和 macOS 界面、任务调度及构建脚本等）按 [PolyForm Noncommercial License 1.0.0](https://polyformproject.org/licenses/noncommercial/1.0.0) 提供。SPDX 标识为 `PolyForm-Noncommercial-1.0.0`，完整英文条款见[仓库 LICENSE](../LICENSE)。本说明便于阅读，授权范围以英文条款为准。

- 允许为非商业目的使用和修改。再分发原版或修改版时，请附带许可全文或上述许可网址，并保留许可要求的所有 `Required Notice:` 声明。
- 将 Giftia 用于商业代压、收费服务或商业产品前，请先向权利人申请单独授权，除非适用许可中的例外或法律另有规定。可通过 [ExpGiftia](https://github.com/ExpGiftia) 联系项目维护者。公开源码不代表可自由商用。
- 许可明确列出了教育机构、慈善机构、公共研究机构、公共安全或卫生机构、环保组织、政府机构等允许使用的情形，不因资金来源或附带义务而改变。
- 软件按现状提供。用户素材和压制成品不会仅因使用本工具而适用本项目的许可证。

## 单独授权的 AVS 组件

Mac 版的 `macos/avs/` 是单独的 GPL-3.0-only 辅助程序和适配插件，不适用 Giftia 的非商业限制。AviSynth+ 核心和上游解包代码保留原许可。对应源码、构建脚本和声明随应用放在 `Contents/Resources/AVS-Sources/`，主界面通过外部进程调用。FFmpeg 的许可另存为 `Contents/Resources/LICENSE`，Giftia 的许可为 `Giftia-LICENSE.txt`。

## 组件边界

上述非商业条款仅适用于按 PolyForm 授权的 Giftia 自有代码。第三方程序、库、图标、字体、预设和文档保留原有授权。第三方自由软件允许的使用、修改、替换与再分发权利不受本项目条款限制。分发修改包时须分别满足各组件的条款。

| 组件 | 使用方式与许可资料 |
| --- | --- |
| Qt 6.8.3 | Windows 版动态链接 Qt Core、Gui、Widgets、Network、Svg。采用 LGPLv3，附 LGPLv3、GPLv3。可替换兼容 DLL、重新链接、为调试库的修改进行逆向工程并运行修改版。关闭程序后替换相应 DLL 或插件即可，无需签名检查。[qtbase 源码](https://download.qt.io/archive/qt/6.8/6.8.3/submodules/qtbase-everywhere-src-6.8.3.tar.xz) · [qtsvg 源码](https://download.qt.io/archive/qt/6.8/6.8.3/submodules/qtsvg-everywhere-src-6.8.3.tar.xz) |
| x264、x265 | Windows 版通过独立进程调用 Patman 多位深版本。保留各自 COPYING。[x264 源码](https://github.com/Patman86/x264-Mod-by-Patman/tree/0.165.3223%2B44) · [x265 源码](https://github.com/Patman86/x265-Mod-by-Patman/tree/4.3%2B22%2B73) |
| FFmpeg、FFprobe | 独立进程。[Windows 构建](https://www.gyan.dev/ffmpeg/builds/) · [FFmpeg 9.1 源码](https://ffmpeg.org/releases/ffmpeg-9.1.tar.xz) · [macOS 构建与脚本](https://github.com/aagedal/ffmpeg-apple-silicon/tree/v9.0.2-1)。Mac 应用包中的 Contents/Resources/LICENSE 和 README.md 属于所附工具。 |
| AviSynth+、FFMS2、xy-VSFilter | 通过脚本和外部媒体工具加载。[AviSynth+](https://github.com/AviSynth/AviSynthPlus/tree/v3.7.6) · [FFMS2](https://github.com/FFMS/ffms2/tree/5.0) · [稳定版 VSFilter](https://github.com/Masaiki/xy-VSFilter/tree/20261216) · [开发版 VSFilter](https://github.com/Masaiki/xy-VSFilter/tree/bbedd97) |
| Vmoe VSFilterMod | 独立的 x64 AVS 字幕插件，GPLv3。Windows 包附原版许可和依赖声明。[r5.3.1-vmod 对应源码](https://github.com/computerfan/VSFilterMod/tree/r5.3.1-vmod) |
| 其他依赖 | [MediaInfoLib](https://github.com/MediaArea/MediaInfoLib/tree/v26.12) · [7-Zip](https://www.7-zip.org/download.html) · [Lucide 图标](../assets/LICENSE-lucide) · [Microsoft Visual C++ 运行库](https://learn.microsoft.com/cpp/windows/redistributing-visual-cpp-files) |

Windows 包内的 `licenses/` 保存第三方许可及来源清单，`assets/LICENSE-lucide` 保存图标声明。各平台的下载及构建说明见 [Windows](https://github.com/ExpGiftia/GiftiaToolbox/blob/v0.1.0/docs/build.md) 和 [macOS](https://github.com/ExpGiftia/GiftiaToolbox/blob/v0.1.0/docs/macos.md)。

## rigaya NVEncC 9.45

[上游说明第 29–31 行](https://github.com/rigaya/NVEnc/blob/9.45/NVEnc/NVEnc_readme.txt#L29-L31) 要求再次分发时附带原版 `NVEnc_readme.txt`，并建议尽量分发完整归档。[上游源码声明](https://github.com/rigaya/NVEnc/blob/9.45/Readme.cn.md) 对 rigaya 的代码采用 MIT 许可，需保留版权与许可声明。另见 [NVEnc_license.txt](https://github.com/rigaya/NVEnc/blob/9.45/NVEnc_license.txt)。

该版本 Windows x64 原始 7z 包包含可执行文件和多种 DLL，未包含上述两个文本文件。NVIDIA CUDA、NGX、视频效果、光流等组件另有各自条款。例如 [CUDA 11.8 EULA](https://docs.nvidia.com/cuda/archive/11.8.0/eula/index.html) 第 1.1.2 节及附录对可分发组件及分发方式有单独要求。未逐项确认完整组合的再分发条件，因此 GitHub 公开包不包含 NVEncC 和该归档内的配套库。使用者可按[安装说明](https://github.com/ExpGiftia/GiftiaToolbox/blob/v0.1.0/docs/build.md#nvenc)自行从 rigaya 获取。带有本地安装组件的目录请勿直接作为公开安装包转发。

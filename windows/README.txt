Giftia 工具箱 0.1.0 · Windows x64
将整个目录解压到可写位置，双击 GiftiaToolbox.exe。请保留所有子目录。
默认使用 x264 + FFmpeg AAC，可切换 x265。NVEncC 需要受支持的 NVIDIA 显卡和驱动。
内置 AviSynth+ x64、FFMS2、xy-VSFilter 和 MediaInfo，无需安装小丸工具箱。
不提供旧的 32 位兼容包、Nero AAC、Adobe Premiere 或 FrameServer。请仅加载可信的 AVS 脚本。

设置 → 界面语言 / Settings → Language / 設定 → 表示言語 / 設定 → 介面語言
简体中文、繁體中文、English、日本語均已内置。切换语言立即生效，无需重启。
Vmoe 扩展 ASS 字幕使用独立的 x64 VSFilterMod.dll。仅加载可信脚本。
GPLv3 与组件声明见 licenses/vmoe，源代码 https://github.com/computerfan/VSFilterMod/tree/r5.3.1-vmod

NVEncC 可选安装
GitHub 公开版不附带 NVEncC 二进制。已安装时可直接使用显卡功能。
在“视频”选择“NVEnc / 显卡”，点击“官方下载”获取 NVEncC_9.45_x64.7z。
https://github.com/rigaya/NVEnc/releases/tag/9.45
选择“安装 NVEncC”→“安装本地 7z”，选择未修改的原始压缩包，程序会核对 SHA-256。
也可将上游原包完整解压到程序旁的 NVEnc 文件夹，确保 NVEnc/NVEncC64.exe 和配套 DLL 在同一层。
保留上游说明和许可。请勿将安装后的个人目录作为公开发布包再次上传。

第三方组件的许可与下载地址见 licenses 目录。
Qt 6.8.3 (LGPLv3, dynamic linking) https://download.qt.io/archive/qt/6.8/6.8.3/submodules/
FFmpeg 9.1 https://ffmpeg.org/releases/ffmpeg-9.1.tar.xz https://www.gyan.dev/ffmpeg/builds/
x264 / x265 · GPL https://github.com/Patman86/x264-Mod-by-Patman/tree/0.165.3223%2B44
https://github.com/Patman86/x265-Mod-by-Patman/tree/4.3%2B22%2B73
NVEncC https://github.com/rigaya/NVEnc/tree/9.45
FFMS2 https://github.com/FFMS/ffms2/tree/5.0
AviSynth+ https://github.com/AviSynth/AviSynthPlus/tree/v3.7.6
VSFilter https://github.com/Masaiki/xy-VSFilter/tree/20261216 https://github.com/Masaiki/xy-VSFilter/tree/bbedd97
MediaInfo https://github.com/MediaArea/MediaInfoLib/tree/v26.12
7-Zip https://www.7-zip.org/ Igor Pavlov

ExpGiftia / GiftiaToolbox 原创文档默认按 CC BY-SA 4.0 授权，允许商用。
分享须署名、附许可链接并标明修改，改编版本须按相同或兼容许可共享。
https://creativecommons.org/licenses/by-sa/4.0/  全文见 licenses/CC-BY-SA-4.0.txt。
GiftiaToolbox 自有代码适用 PolyForm Noncommercial 1.0.0，商业用途通常需另获授权。
许可全文见 LICENSE，例外、再分发条件和各组件边界见 licenses/Giftia.md。
第三方组件保留各自的许可。可替换兼容的 Qt DLL、重新链接、逆向调试对库的修改及运行修改版。
https://github.com/ExpGiftia/GiftiaToolbox/blob/main/docs/licensing.md

# Native AviSynth+ host and Vmoe Packed Lines adapter

This directory is a separate GPL-3.0-only component. AviSynth+ and the Vmoe code retain their upstream licences. The adapter replaces the Windows precompiled header with standard C++ headers. It implements Packed Lines decoding and does not include the Windows renderer. The helper imports trusted scripts only in explicit y4m mode. It accepts progressive YV12 clips without audio.

Build with Xcode, Git, CMake 3.31 and Ninja using ./build.sh. The output is in ../build/mac-avs/bundle. To build from the supplied sources offline, extract both tar.gz files into a new AVS_WORK directory. In build.sh skip the two checkout calls and the two git archive commands when using those extracted trees. Set AVS_WORK to the absolute path of that directory.

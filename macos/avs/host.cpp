// SPDX-License-Identifier: GPL-3.0-only
// Standalone AviSynth+ host. File paths are passed as values, never script text.
#include <avisynth.h>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <memory>
const AVS_Linkage *AVS_linkage = nullptr;

int main(int argc, char **argv) {
    if (argc != 4) return 2;
    auto close = [](IScriptEnvironment *p) { p->DeleteScriptEnvironment(); };
    std::unique_ptr<IScriptEnvironment, decltype(close)> env(CreateScriptEnvironment(), close);
    if (!env) return 3;
    AVS_linkage = env->GetAVSLinkage();
    try {
        env->Invoke("LoadPlugin", AVSValue(argv[1]));
        if (!strcmp(argv[2], "unpack")) {
            auto text = env->Invoke("VmoeUnpack", AVSValue(argv[3]));
            std::cout << text.AsString();
            return std::cout.good() ? 0 : 4;
        }
        if (strcmp(argv[2], "y4m")) return 2;
        auto value = env->Invoke("Import", AVSValue(argv[3]));
        if (!value.IsClip()) env->ThrowError("AVS must return a video clip.");
        PClip clip = value.AsClip();
        const auto &vi = clip->GetVideoInfo();
        if (!vi.IsYV12() || !vi.HasVideo() || !vi.fps_denominator || !vi.fps_numerator)
            env->ThrowError("Use ConvertToYV12() to return 8-bit YUV420 video.");
        printf("YUV4MPEG2 W%d H%d F%u:%u Ip A1:1 C420jpeg\n", vi.width, vi.height, vi.fps_numerator, vi.fps_denominator);
        for (int n = 0; n < vi.num_frames; ++n) {
            auto frame = clip->GetFrame(n, env.get());
            fputs("FRAME\n", stdout);
            for (int plane : {PLANAR_Y, PLANAR_U, PLANAR_V}) {
                auto row = frame->GetReadPtr(plane);
                for (int y = 0; y < frame->GetHeight(plane); ++y, row += frame->GetPitch(plane))
                    if (!fwrite(row, frame->GetRowSize(plane), 1, stdout)) return 4;
            }
        }
        return fflush(stdout) == 0 ? 0 : 4;
    } catch (const AvisynthError &e) {
        std::cerr << e.msg << '\n';
    } catch (...) {
        std::cerr << "AviSynth+ error\n";
    }
    return 1;
}

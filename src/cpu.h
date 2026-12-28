#pragma once
#include "engine.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
struct CpuInfo {
    QString model;
    int cores = 0, logical = qMax(1, QThread::idealThreadCount()), big = 0;
    CpuInfo() {
        QSettings reg("HKEY_LOCAL_MACHINE\\HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",
                      QSettings::NativeFormat);
        model = reg.value("ProcessorNameString").toString().simplified();
        DWORD bytes = 0;
        GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &bytes);
        QByteArray data(bytes, 0);
        QList<int> classes;
        if (bytes && GetLogicalProcessorInformationEx(
                         RelationProcessorCore,
                         reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(data.data()), &bytes)) {
            for (DWORD offset = 0; offset < bytes;) {
                auto item = reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(data.data() + offset);
                if (!item->Size)
                    break;
                classes << item->Processor.EfficiencyClass;
                offset += item->Size;
            }
        }
        cores = classes.isEmpty() ? qMax(1, logical / 2) : int(classes.size());
        big = classes.isEmpty() ? cores : int(classes.count(*std::max_element(classes.begin(), classes.end())));
    }
    int recommend(bool uhd, bool hevc = false) const {
        MEMORYSTATUSEX memory{};
        memory.dwLength = sizeof(memory);
        int budget = GlobalMemoryStatusEx(&memory) ? qMax(1, int(memory.ullAvailPhys >> 20) - 2048) : 4096;
        double equivalent = big + 0.55 * (cores - big);
        // Older and newer microarchitectures need different numbers of cores per stream.
        double perStream =
            model.contains(QRegularExpression("Ryzen.* [79]\\d{3}|Core.*Ultra|Threadripper.* [79]\\d{3}")) ? 3.5
            : model.contains("Xeon") && !model.contains("Gold")                                            ? 5.
                                                                                                           : 4.;
        if (hevc)
            perStream *= 1.5;
        if (uhd)
            perStream *= 1.7;
        int byCpu = qMax(1, int(equivalent / perStream + 0.25));
        return qBound(1, qMin(byCpu, budget / (uhd ? 4096 : 1536)), 16);
    }
};

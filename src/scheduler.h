#pragma once
#include "cpu.h"
#include <optional>

struct Dispatch {
    std::function<void(int, int)> begin;
    std::function<void(int, QString, int, QString)> progress;
    std::function<void(int, QString, bool, QString)> end;
};
inline Json rowOptions(const Json &cfg, int i) {
    auto rows = cfg["items"].toArray();
    if (i >= rows.size())
        return cfg;
    Json option = cfg;
    option.remove("items");
    auto own = rows[i].toObject();
    for (auto it = own.begin(); it != own.end(); ++it)
        option[it.key()] = it.value();
    return option;
}
// Jobs use private working directories. Only the service's live AVI must be exclusive.
inline void schedule(const Args &files, Json cfg, Control &ctl, const QString &log, const Dispatch &events) {
    struct Work {
        int row;
        Job job;
    };
    QList<Work> jobs;
    bool cpu = false, uhd = false, hevc = false, live = false;
    CpuInfo info;
    int requested = cfg["parallel"].toInt();
    for (int i = 0; i < files.size(); ++i) {
        if (ctl.stop)
            break;
        auto option = rowOptions(cfg, i);
        bool isCpu = option["op"] == "encode" && !option["mode"].toString().startsWith("nv");
        cpu |= isCpu;
        uhd |= option["mode"] == "uhd";
        hevc |= option["mode"] == "x265";
        live |= option["avs"] == "pr";
        if (isCpu && !requested && !uhd && !live && !isScript(files[i]) &&
            (files.size() > 1 || !option["also"].toArray().isEmpty())) {
            try {
                auto m = inspect(files[i], ctl);
                uhd = qMax(m.width, m.height) >= 3840 || qMin(m.width, m.height) >= 2160;
            } catch (const QString &) {
            }
        }
        for (const Job &j : expand(files[i], option))
            jobs.append({i, j});
    }
    int capacity = cpu && !live ? (requested ? qBound(1, requested, 32) : info.recommend(uhd, hevc)) : 1;
    capacity = qMax(1, qMin(capacity, int(jobs.size())));
    events.begin(capacity, int(jobs.size()));
    QThreadPool pool;
    pool.setMaxThreadCount(capacity);
    QMutex logMutex;
    QSemaphore gpuGate(1);
    for (int k = 0; k < jobs.size(); ++k) {
        pool.start([&, k] {
            while (ctl.hold && !ctl.stop)
                QThread::msleep(80);
            if (ctl.stop)
                return;
            auto [row, j] = jobs[k];
            std::optional<QSemaphoreReleaser> permit;
            if (j.encoder == "NVEncC64.exe") {
                while (!gpuGate.tryAcquire(1, 100))
                    if (ctl.stop)
                        return;
                permit.emplace(gpuGate);
                if (ctl.stop)
                    return;
            }
            if (capacity > 1 && j.encoder.startsWith("x264") && j.opt["threads"].toInt() == 0)
                j.opt["threads"] = qMax(1, info.logical / capacity);
            QString part = log + "." + num(k + 1) + ".txt", result;
            if (ctl.stop)
                return;
            ++ctl.running;
            bool ok = false;
            try {
                result = perform(
                    j, ctl,
                    [&](QString stage, QString detail, int percent) {
                        events.progress(row, stage, percent, detail);
                    },
                    part);
                ok = true;
            } catch (QString e) {
                result = e;
            }
            if (ctl.monitor) {
                ctl.monitor("[" + num(k + 1) + "] " + j.encoder + "  " + native(j.input) + "\n" + result);
            } else {
                QMutexLocker lock(&logMutex);
                QFile target(log), src(part);
                if (target.open(QFile::Append | QFile::WriteOnly)) {
                    target.write(
                        ("\n[" + num(k + 1) + "] " + j.encoder + "  " + native(j.input) + "\n").toUtf8());
                    if (src.open(QFile::ReadOnly)) {
                        while (!src.atEnd())
                            target.write(src.read(65536));
                        src.close();
                    }
                    target.write(("\n" + result + "\n").toUtf8());
                    if (target.flush())
                        QFile::remove(part);
                }
            }
            --ctl.running;
            events.end(row, j.encoder, ok, result);
        });
    }
    pool.waitForDone();
}

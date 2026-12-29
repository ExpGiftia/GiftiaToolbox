#pragma once
#include "engine.h"
#include <windows.h>

inline bool interlaced(const Json &d) {
    return d["ScanType"].toString().contains("Interlaced", Qt::CaseInsensitive) || d["ScanType"] == "MBAFF" ||
           Args{"tt", "tb", "bt", "bb"}.contains(d["field_order"].toString());
}
inline bool bottomFirst(const Json &d) {
    return d["ScanOrder"].toString().startsWith("BFF") || d["field_order"] == "bb" || d["field_order"] == "tb";
}
inline int sourceDepth(const Json &d) {
    int depth = d["BitDepth"].toString().toInt();
    if (!depth)
        depth = d["bits_per_raw_sample"].toString().toInt();
    if (!depth && d["pix_fmt"].toString().contains("10"))
        depth = 10;
    return depth;
}
inline double readFps(const Json &report, QString key) {
    return report[key].toString().toDouble();
}
inline bool syncRisk(const Json &r) {
    double lo = readFps(r, "FrameRate_Minimum"), hi = readFps(r, "FrameRate_Maximum");
    return lo > 0 && hi - lo > 1.00000001;
}
inline QString riskMessage(const Json &r) {
    return uiText("可变帧率 ") + r["FrameRate_Minimum"].toString() + "–" + r["FrameRate_Maximum"].toString() +
           uiText(" fps，差值超过 1 fps，存在音画不同步风险。推荐先转 CFR。");
}
// Keep the original MediaInfo parser outside of the GUI process. Never evaluate AVS on import.
inline Json mediaReport(QString path) {
    Json data;
    if (isScript(path))
        return {{"note", uiText("仅执行任务时加载 AVS，导入时不会运行脚本。")}};
    QLibrary lib(tool("x64/MediaInfo.dll"));
    using NewFn = void *(__stdcall *)();
    using DeleteFn = void(__stdcall *)(void *);
    using OpenFn = size_t(__stdcall *)(void *, const wchar_t *);
    using ReadFn = const wchar_t *(__stdcall *)(void *, size_t);
    using GetFn = const wchar_t *(__stdcall *)(void *, size_t, size_t, const wchar_t *, size_t, size_t);
    auto create = reinterpret_cast<NewFn>(lib.resolve("MediaInfo_New"));
    auto destroy = reinterpret_cast<DeleteFn>(lib.resolve("MediaInfo_Delete"));
    auto open = reinterpret_cast<OpenFn>(lib.resolve("MediaInfo_Open"));
    auto read = reinterpret_cast<ReadFn>(lib.resolve("MediaInfo_Inform"));
    auto get = reinterpret_cast<GetFn>(lib.resolve("MediaInfo_Get"));
    if (create && destroy && open && read && get) {
        auto handle = create();
        if (handle && open(handle, native(path).toStdWString().c_str())) {
            data["raw"] = QString::fromWCharArray(read(handle, 0));
            auto readFields = [&](int kind, Args keys) {
                for (auto k : keys) {
                    QString v = QString::fromWCharArray(get(handle, kind, 0, k.toStdWString().c_str(), 1, 0));
                    if (!v.isEmpty())
                        data[k] = v;
                }
            };
            readFields(0, {"Format", "FileSize/String", "Duration/String", "OverallBitRate/String",
                           "AudioCount", "VideoCount", "TextCount"});
            readFields(1, {"FrameRate_Mode", "FrameRate", "FrameRate_Minimum", "FrameRate_Maximum",
                           "FrameCount", "ColorSpace", "BitDepth", "ChromaSubsampling", "Width", "Height",
                           "DisplayAspectRatio/String", "ScanType", "ScanOrder", "colour_primaries",
                           "matrix_coefficients", "colour_range", "transfer_characteristics", "Format_Profile",
                           "BitRate/String"});
        }
        if (handle)
            destroy(handle);
    }
    if (suffix(path) == "avi") {
        QFile f(path);
        if (f.open(QFile::ReadOnly) && f.read(16384).toUpper().contains("DFSC")) {
            data["note"] = uiText("实时标记文件。实际帧信息以 Premiere 序列和 AVS 读取结果为准。");
            return data;
        }
    }
    QProcess ffprobe;
    ffprobe.start(probe(), probeArgs(path));
    if (!ffprobe.waitForFinished(16000)) {
        ffprobe.kill();
        ffprobe.waitForFinished();
        return data;
    }
    auto o = QJsonDocument::fromJson(ffprobe.readAllStandardOutput()).object();
    QJsonArray tracks;
    bool video = false;
    for (auto stream : o["streams"].toArray()) {
        auto v = stream.toObject();
        if (v["codec_type"] == "audio" || v["codec_type"] == "subtitle") {
            QString language = v["tags"].toObject()["language"].toString();
            QStringList parts = {v["codec_name"].toString().toUpper()};
            if (v["sample_rate"].isString())
                parts << v["sample_rate"].toString() + " Hz";
            if (v["channels"].isDouble())
                parts << num(v["channels"].toInt()) + uiText(" 声道");
            if (language != "und" && !language.isEmpty())
                parts << language;
            tracks.append((v["codec_type"] == "audio" ? QString(uiText("音频  ")) : QString(uiText("字幕  "))) +
                          parts.join("  ·  "));
        }
        if (video || v["codec_type"] != "video" || v["disposition"].toObject()["attached_pic"].toInt())
            continue;
        video = true;
        for (auto key : {"codec_name", "profile", "pix_fmt", "color_range", "color_space", "color_primaries",
                         "color_transfer", "r_frame_rate", "avg_frame_rate", "width", "height", "field_order",
                         "bits_per_raw_sample"})
            if (!v[key].isUndefined())
                data[key] = v[key].toVariant().toString();
    }
    data["tracks"] = tracks;
    if (data["Format"].toString().isEmpty())
        data["Format"] = o["format"].toObject()["format_long_name"];
    if (video && (data["FrameRate_Mode"] == "VFR" || !data.contains("FrameRate_Mode")) &&
        (!data.contains("FrameRate_Minimum") || !data.contains("FrameRate_Maximum"))) {
        // Use presentation order, not packet order, with B frames.
        QProcess stamps;
        stamps.start(probe(),
                     {"-v", "error", "-select_streams", "v:0", "-read_intervals", "%+90", "-show_packets",
                      "-show_entries", "packet=pts_time", "-of", "csv=p=0", native(path)});
        if (stamps.waitForFinished(4500)) {
            QList<double> pts;
            for (auto line : stamps.readAllStandardOutput().split('\n')) {
                bool ok = false;
                double t = line.split(',').first().trimmed().toDouble(&ok);
                if (ok)
                    pts.append(t);
            }
            std::sort(pts.begin(), pts.end());
            double low = 1e9, high = 0;
            for (int i = 1; i < pts.size(); i++) {
                double dt = pts[i] - pts[i - 1];
                if (dt < .001)
                    continue;
                low = qMin(low, 1. / dt);
                high = qMax(high, 1. / dt);
            }
            if (high > 0) {
                data["FrameRate_Minimum"] = QString::number(low, 'f', 3);
                data["FrameRate_Maximum"] = QString::number(high, 'f', 3);
                data["sampled"] = true;
                if (high - low > 1)
                    data["FrameRate_Mode"] = "VFR";
            }
        } else {
            stamps.kill();
            stamps.waitForFinished();
        }
    }
    const auto &fields = std::as_const(data);
    QString transfer = fields["color_transfer"].toString();
    if (transfer == "smpte2084" || transfer == "arib-std-b67" || fields["color_primaries"] == "bt2020")
        data["note"] =
            uiText("检测到 HDR 或广色域。默认 AVS 链路面向 SDR Rec.709，请先完成色调映射或使用匹配的原生参数。");
    if (interlaced(data))
        data["note"] =
            data["note"].toString() + uiText("隔行素材在逐行屏幕可能出现梳齿或撕裂感。建议转逐行，CRT 可保留场序。");
    if (syncRisk(data))
        data["note"] = data["note"].toString() + riskMessage(data);
    if (data["sampled"].toBool())
        data["note"] = data["note"].toString() + uiText(" 帧率范围来自前 90 秒采样。");
    return data;
}
inline int emitReport(QString path) {
    auto bytes = QJsonDocument(mediaReport(path)).toJson(QJsonDocument::Compact);
    DWORD written = 0;
    return WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), bytes.constData(), DWORD(bytes.size()), &written,
                     nullptr) &&
                   written == bytes.size()
               ? 0
               : 1;
}
class Inspector : public QObject {
    QQueue<QString> pending;
    QSet<QString> scheduled;
    QHash<QString, QDateTime> timestamps;
    int active = 0;
    void pump() {
        while (active < 2 && !pending.isEmpty()) {
            ++active;
            auto path = pending.dequeue();
            auto p = new QProcess(this);
            auto finish = [this, p, path] {
                if (p->property("handled").toBool())
                    return;
                p->setProperty("handled", true);
                auto data = QJsonDocument::fromJson(p->readAllStandardOutput()).object();
                if (data.isEmpty())
                    data["note"] = uiText("无法读取媒体信息，解析失败或超时。");
                reports[path] = data;
                scheduled.remove(path);
                --active;
                p->deleteLater();
                if (ready)
                    ready(path);
                pump();
            };
            connect(p, &QProcess::finished, this, finish);
            connect(p, &QProcess::errorOccurred, this, [finish](QProcess::ProcessError e) {
                if (e == QProcess::FailedToStart)
                    finish();
            });
            p->start(QCoreApplication::applicationFilePath(), {"--media-info", path});
            QTimer::singleShot(22000, p, [p] {
                if (p->state() != QProcess::NotRunning)
                    p->kill();
            });
        }
    }

  public:
    QHash<QString, Json> reports;
    std::function<void(QString)> ready;
    void enqueue(QString f) {
        if (f.isEmpty() || scheduled.contains(f))
            return;
        auto time = QFileInfo(f).lastModified();
        if (reports.contains(f) && timestamps.value(f) == time)
            return;
        timestamps[f] = time;
        reports.remove(f);
        scheduled.insert(f);
        pending.enqueue(f);
        pump();
    }
    ~Inspector() {
        ready = {};
        pending.clear();
        for (auto p : findChildren<QProcess *>()) {
            p->disconnect(this);
            if (p->state() != QProcess::NotRunning) {
                p->kill();
                p->waitForFinished(1500);
            }
        }
    }
};

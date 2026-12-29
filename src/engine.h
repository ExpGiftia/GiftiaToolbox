#pragma once
#include "language.h"
#include <QtCore>
#include <atomic>
#include <functional>

using Json = QJsonObject;
using Args = QStringList;
inline QString home() {
    return QCoreApplication::applicationDirPath();
}
inline QString tool(QString file) {
    return QDir::cleanPath(home() + "/tools/" + file);
}
inline QString native(QString s) {
    return QDir::toNativeSeparators(s);
}
inline bool validVersion(QString v) {
    return QRegularExpression(R"(^[0-9]+(?:\.[0-9]+){1,3}$)").match(v).hasMatch();
}
inline QString activeVersion() {
    QFile f(home() + "/runtime/active.txt");
    if (f.open(QFile::ReadOnly)) {
        auto v = QString::fromUtf8(f.read(64)).trimmed();
        auto dir = home() + "/runtime/" + v;
        if (validVersion(v) && QFileInfo::exists(dir + "/ffmpeg.exe") &&
            QFileInfo::exists(dir + "/ffprobe.exe"))
            return v;
    }
    return {};
}
inline QString ffBase() {
    static const QString base = []() {
        auto v = activeVersion();
        return v.isEmpty() ? home() : home() + "/runtime/" + v;
    }();
    return base;
}
inline QString ff() {
    return ffBase() + "/ffmpeg.exe";
}
inline QString probe() {
    return ffBase() + "/ffprobe.exe";
}
inline QString nvRelease() {
    return "https://github.com/rigaya/NVEnc/releases/tag/9.45";
}
inline QString nv() {
    return home() + "/NVEnc/NVEncC64.exe";
}
inline QString legacy() {
    return tool("ffmpeg.exe");
}
inline QString suffix(QString f) {
    return QFileInfo(f).suffix().toLower();
}
inline QString num(int i) {
    return QString::number(i);
}
inline bool isScript(QString f) {
    return suffix(f) == "avs";
}
inline QString userScript() {
    return home() + "/粘贴脚本.avs";
}
struct Media {
    int width = 0, height = 0;
    double fps = 0, seconds = 0;
    bool audio = false;
    QString codec, audioCodec, transfer;
    QString summary() const;
};
struct Cmd {
    QString exe;
    Args args;
    QString display() const;
};
struct Stage {
    QString title;
    QList<Cmd> pipe;
};
struct Plan {
    QList<Stage> stages;
    QString script, userCode, scriptFile, sub, subFile, tempOut, output, cwd;
    bool video = true, audio = false, utf8Script = false;
    QString display() const;
};
struct Job {
    QString input, encoder;
    Json opt;
};
struct OutputDecision {
    QString path;
    QByteArray approvedVersion;
};
using JobKey = QPair<QString, QString>;
QString namedOutput(const Job &j);
QByteArray outputVersion(QString path);
struct Control {
    // Populated only by the interactive preflight. Never accept approval from JSON.
    QHash<JobKey, OutputDecision> outputs;
    std::atomic_bool stop = false, hold = false;
    std::atomic_int running = 0, paused = 0;
    std::function<void(QString)> monitor;
};
using Notify = std::function<void(QString, QString, int)>;
Args encoders(QString prefix);
QMap<QString, QString> presetMap();
Json defaults(bool factory = false);
Media parseProbe(const QByteArray &json);
Args probeArgs(QString input);
Media inspect(QString path, Control &control);
QList<Job> expand(QString input, Json cfg);
Plan prepare(Job job, Media media, QString temp);
QString perform(Job job, Control &control, Notify notify, QString logPath, bool preview = false);

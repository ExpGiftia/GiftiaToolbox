#include "update.h"
#include "media.h"
#include "scheduler.h"
#include <QtWidgets>
int showStudio(QApplication &app);
int main(int argc, char **argv) {
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
    QApplication app(argc, argv);
    app.setOrganizationName("Giftia");
    app.setApplicationName("GiftiaToolbox");
    app.setStyle("Fusion");
    QFont font;
    font.setFamilies({"Source Han Sans CN", "思源黑体 CN", "Source Han Sans SC", "思源黑体", "Noto Sans SC",
                      "Microsoft YaHei UI"});
    font.setStyleStrategy(QFont::StyleStrategy(QFont::PreferAntialias | QFont::NoSubpixelAntialias));
    font.setHintingPreference(QFont::PreferVerticalHinting);
    font.setPixelSize(14);
    app.setFont(font);
    auto args = app.arguments();
    ffBase();
    if (args.size() == 2 && args[1] == "--update-ffmpeg")
        return FFUpdate::update();
    if (args.size() == 3 && args[1] == "--media-info")
        return emitReport(args[2]);
    if (args.size() == 3 && args[1] == "--queue") {
        QFile f(args[2]);
        if (!f.open(QFile::ReadOnly))
            return 3;
        Json cfg = defaults(), o = QJsonDocument::fromJson(f.readAll()).object();
        for (auto it = o.begin(); it != o.end(); ++it)
            cfg[it.key()] = it.value();
        Args files;
        for (auto v : cfg["files"].toArray()) {
            auto file = QDir::fromNativeSeparators(v.toString());
            if (!files.contains(file, Qt::CaseInsensitive))
                files << file;
        }
        if (files.isEmpty())
            return 4;
        QFile report(args[2] + ".log");
        if (!report.open(QFile::WriteOnly))
            return 5;
        QMutex mutex;
        Control control;
        int result = 0;
        Dispatch hooks;
        hooks.begin = [&](int n, int jobs) {
            report.write(("workers=" + num(n) + " jobs=" + num(jobs) + "\n").toUtf8());
        };
        hooks.progress = [](int, QString, int, QString) {};
        hooks.end = [&](int, QString, bool ok, QString detail) {
            QMutexLocker lock(&mutex);
            if (!ok)
                result = 1;
            report.write(((ok ? "OK " : "ERROR ") + detail + "\n").toUtf8());
            report.flush();
        };
        schedule(files, cfg, control, args[2] + ".detail.log", hooks);
        return result;
    }
    if (args.size() == 3 && args[1] == "--batch") {
        QFile f(args[2]);
        if (!f.open(QFile::ReadOnly))
            return 3;
        auto list = QJsonDocument::fromJson(f.readAll()).array();
        if (list.isEmpty())
            return 4;
        QFile report(args[2] + ".log");
        report.open(QFile::WriteOnly);
        Control control;
        int result = 0;
        for (auto v : list) {
            Json cfg = defaults(), item = v.toObject();
            for (auto it = item.begin(); it != item.end(); ++it)
                cfg[it.key()] = it.value();
            if (!item.contains("size") && (cfg["mode"] == "bili" || cfg["mode"] == "nvBili"))
                cfg["size"] = "1080";
            for (auto j : expand(QDir::fromNativeSeparators(cfg["input"].toString()), cfg)) {
                try {
                    auto path = perform(
                        j, control, [](QString, QString, int) {}, args[2] + ".detail.log",
                        cfg["preview"].toBool());
                    report.write(("OK " + path + "\n").toUtf8());
                } catch (QString e) {
                    result = 1;
                    report.write(("ERROR " + e + "\n").toUtf8());
                }
                report.flush();
            }
        }
        return result;
    }
    return showStudio(app);
}

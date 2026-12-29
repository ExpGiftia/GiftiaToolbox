#pragma once
#include "engine.h"
#include <windows.h>

namespace FFUpdate {
inline QString run(QString exe, Args args, int limit) {
    QProcess p;
    p.setProcessChannelMode(QProcess::MergedChannels);
    p.start(exe, args);
    if (!p.waitForStarted(5000))
        throw uiText("无法启动 ") + QFileInfo(exe).fileName();
    if (!p.waitForFinished(limit)) {
        p.kill();
        p.waitForFinished();
        throw QString(uiText("操作超时"));
    }
    auto result = QString::fromUtf8(p.readAll());
    if (p.exitCode() != 0 || p.exitStatus() != QProcess::NormalExit)
        throw QFileInfo(exe).fileName() + uiText(" 失败 ") + result.right(200);
    return result.trimmed();
}
inline QString download(QString name, QString output = {}) {
    Args a = {"--fail",
              "--silent",
              "--show-error",
              "--location",
              "--proto",
              "=https",
              "--proto-redir",
              "=https",
              "--connect-timeout",
              "12",
              "--max-time",
              output.isEmpty() ? "25" : "3600",
              "--retry",
              "2",
              "--retry-all-errors",
              "--speed-time",
              "120",
              "--speed-limit",
              "1024"};
    if (!output.isEmpty())
        a << "--output" << native(output);
    a << ("https://www.gyan.dev/ffmpeg/builds/" + name);
    return run(qEnvironmentVariable("SystemRoot") + "/System32/curl.exe", a,
               output.isEmpty() ? 85000 : 11000000);
}
inline void activate(QString version) {
    QSaveFile f(home() + "/runtime/active.txt");
    if (!f.open(QFile::WriteOnly) || f.write(version.toUtf8()) != version.size() || !f.commit())
        throw QString(uiText("无法保存版本设置"));
}
inline QString refresh() {
    QString root = home() + "/runtime";
    if (!QDir().mkpath(root))
        throw QString(uiText("无法创建运行库目录"));
    QLockFile lock(root + "/update.lock");
    lock.setStaleLockTime(0);
    if (!lock.tryLock())
        throw QString(uiText("另一个窗口正在更新"));
    QString v = download("release-version");
    if (!validVersion(v))
        throw QString(uiText("无法识别发行版本"));
    if (activeVersion() == v)
        return uiText("已是最新稳定版 ") + v;
    QString package = "ffmpeg-release-full.7z";
    QString hash = download(package + ".sha256").toLower().left(64);
    if (!QRegularExpression("^[a-f0-9]{64}$").match(hash).hasMatch())
        throw QString(uiText("校验信息无效"));
    QTemporaryDir stage(root + "/fetch-XXXXXX");
    if (!stage.isValid())
        throw QString(uiText("暂存目录不可用"));
    QString archive = stage.filePath(package);
    QString cached = root + "/ffmpeg-" + v + "-full_build.7z";
    if (QFileInfo::exists(cached))
        archive = cached;
    else
        download(package, archive);
    QFile f(archive);
    QCryptographicHash h(QCryptographicHash::Sha256);
    if (!f.open(QFile::ReadOnly) || !h.addData(&f) || h.result().toHex() != hash.toLatin1())
        throw QString(uiText("SHA-256 校验失败，已保留当前版本"));
    f.close();
    auto seven = tool("7za.exe");
    if (!QFileInfo::exists(seven))
        seven = qEnvironmentVariable("ProgramFiles") + "/7-Zip/7z.exe";
    QString dest = stage.filePath("bin");
    run(seven, {"e", native(archive), "-o" + native(dest), "-r", "-y", "ffmpeg.exe", "ffprobe.exe"}, 90000);
    if (QFileInfo::exists(home() + "/AviSynth.dll") &&
        !QFile::copy(home() + "/AviSynth.dll", dest + "/AviSynth.dll"))
        throw QString(uiText("AVS 组件复制失败"));
    auto check = [&](QString bin) {
        for (auto file : Args{"ffmpeg", "ffprobe"}) {
            auto s = run(bin + "/" + file + ".exe", {"-version"}, 10000);
            if (!s.startsWith(file + " version " + v))
                throw QString(uiText("版本验证失败"));
            if (file == "ffmpeg")
                for (auto dep : Args{"--enable-libx264", "--enable-libass", "--enable-avisynth"})
                    if (!s.contains(dep))
                        throw QString(uiText("缺少必要功能 ")) + dep;
        }
        run(bin + "/ffmpeg.exe",
            {"-v", "error", "-f", "lavfi", "-i", "color=s=64x64", "-frames:v", "1", "-c:v", "libx264", "-f",
             "null", "-"},
            12000);
        if (QFileInfo::exists(bin + "/AviSynth.dll")) {
            QFile avs(stage.filePath("verify.avs"));
            if (!avs.open(QFile::WriteOnly))
                throw QString(uiText("无法验证 AVS"));
            avs.write("BlankClip(length=1,width=64,height=64,pixel_type=\"YV12\")\n");
            avs.close();
            run(bin + "/ffmpeg.exe",
                {"-v", "error", "-f", "avisynth", "-i", native(avs.fileName()), "-frames:v", "1", "-f", "null",
                 "-"},
                12000);
        }
    };
    check(dest);
    if (QFileInfo::exists(root + "/" + v))
        check(root + "/" + v);
    else if (!QDir().rename(dest, root + "/" + v))
        throw QString(uiText("无法保存更新文件"));
    activate(v);
    return "FFmpeg " + v + uiText(" 已校验，重新启动后生效");
}
inline int update() {
    QString msg;
    int code = 0;
    try {
        msg = refresh();
    } catch (QString error) {
        msg = uiText("更新未完成，保留原版本。") + error;
        code = 1;
    }
    QDir().mkpath(home() + "/log");
    QFile log(home() + "/log/ffmpeg-update.txt");
    if (log.open(QFile::Append))
        log.write((QDateTime::currentDateTime().toString(Qt::ISODate) + "  " + msg + "\n").toUtf8());
    DWORD n = 0;
    auto b = msg.toUtf8();
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), b.constData(), DWORD(b.size()), &n, nullptr);
    return code;
}
} // namespace FFUpdate

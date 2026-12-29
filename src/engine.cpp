#include "engine.h"
#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>
#include <vector>
#include <memory>
#include <cmath>

static QString readXml(QString file, QString key, QMap<QString, QString> &dst) {
    QFile f(home() + "/config/" + file);
    if (!f.open(QFile::ReadOnly))
        return {};
    QXmlStreamReader xml(&f);
    bool x = false;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isEndElement() && xml.name() == u"x264")
            x = false;
        if (!xml.isStartElement())
            continue;
        if (xml.name() == u"x264")
            x = true;
        auto attr = xml.attributes();
        if (xml.name() == u"add")
            dst[attr.value("key").toString()] = attr.value("value").toString();
        if (xml.name() == u"Parameter" && x) {
            QString k = attr.value("Name").toString();
            dst[k] = xml.readElementText();
        }
    }
    return dst.value(key);
}
QMap<QString, QString> presetMap() {
    QMap<QString, QString> p;
    readXml("preset.xml", "", p);
    return p;
}
Json defaults(bool factory) {
    QMap<QString, QString> p;
    readXml(factory ? "app.config" : "xiaowan.exe.Config", "", p);
    QString priority = Args{"idle", "below", "normal", "above", "high", "realtime"}.value(
        p.value("x264Priority", "2").toInt(), "normal");
    return {{"priority", priority},
            {"timeout", 600},
            {"mode", "crf"},
            {"cpu", "x264_64-8bit.exe"},
            {"hevc", "x265_64-8bit[gcc].exe"},
            {"crf", p.value("x264CRF", "17.9").toDouble()},
            {"rate", p.value("x264Bitrate", "2400").toInt()},
            {"audio", QFileInfo::exists(tool("neroAacEnc.exe")) ? "nero" : "aac"},
            {"abr", p.value("AudioParameter", "128").toInt()},
            {"container", "mp4"},
            {"threads", p["x264Threads"].toInt()},
            {"extra", p["x264ExtraParameter"]},
            {"custom",
             p.value("x264CustomParameter").isEmpty() ? presetMap()["default"] : p["x264CustomParameter"]},
            {"w", qMax(0, p["x264Width"].toInt())},
            {"h", qMax(0, p["x264Height"].toInt())},
            {"source", "auto"},
            {"avs", "off"},
            {"filter", ""},
            {"script", ""},
            {"fps", "source"},
            {"size", "source"},
            {"nvRate", 0},
            {"subMode", "off"},
            {"subRenderer", "ffmpeg"},
            {"quality", "slower"},
            {"op", "encode"},
            {"nvDecode", "auto"}};
}
Args encoders(QString prefix) {
    auto files = QDir(tool("")).entryList({prefix + "*.exe"}, QDir::Files, QDir::Name);
    if (prefix == "x264" && QFileInfo::exists(home() + "/encoders/Patman/x264.exe"))
        files << "x264_Patman64-8bit.exe" << "x264_Patman64-10bit.exe";
    return files;
}
QString Media::summary() const {
    if (!width)
        return audio ? audioCodec.toUpper() + uiText("  ·  音频") : "";
    return QString("%1 × %2    ·    %3 fps    ·    %4    ·    %5")
        .arg(width)
        .arg(height)
        .arg(fps, 0, 'g', 6)
        .arg(codec.toUpper(), audio ? audioCodec.toUpper() : uiText("无音轨"));
}
QString Cmd::display() const {
    Args parts = {native(exe)};
    parts += args;
    for (auto &s : parts)
        if (s.contains(' ') || s.contains('&') || s.isEmpty())
            s = "\"" + s + "\"";
    return parts.join(" ");
}
QString Plan::display() const {
    QString s;
    if (!script.isEmpty())
        s += "[AviSynth]\n" + script + "\n";
    for (const auto &st : stages) {
        Args lines;
        for (auto &c : st.pipe)
            lines << c.display();
        s += "\n[" + st.title + "]\n" + lines.join("  |\n") + "\n";
    }
    return s + "\n→ " + native(output);
}
static double ratio(QString s) {
    auto a = s.split('/');
    return a.value(0).toDouble() / qMax(1., a.value(1, "1").toDouble());
}
Args probeArgs(QString f) {
    Args args = {"-v", "error", "-show_streams", "-show_format", "-of", "json"};
    if (isScript(f))
        args << "-f" << "avisynth";
    return args << native(f);
}
Media parseProbe(const QByteArray &json) {
    Media m;
    auto o = QJsonDocument::fromJson(json).object();
    m.seconds = o["format"].toObject()["duration"].toString().toDouble();
    for (auto v : o["streams"].toArray()) {
        auto s = v.toObject();
        auto t = s["codec_type"].toString();
        if (t == "audio" && !m.audio) {
            m.audio = true;
            m.audioCodec = s["codec_name"].toString();
        }
        if (t != "video" || m.width || s["disposition"].toObject()["attached_pic"].toInt())
            continue;
        m.width = s["width"].toInt();
        m.height = s["height"].toInt();
        for (auto side : s["side_data_list"].toArray())
            if (qAbs(side.toObject()["rotation"].toInt()) % 180 == 90)
                qSwap(m.width, m.height);
        m.fps = ratio(s["avg_frame_rate"].toString());
        if (m.fps <= 0)
            m.fps = ratio(s["r_frame_rate"].toString());
        m.codec = s["codec_name"].toString();
        m.transfer = s["color_transfer"].toString();
    }
    return m;
}
static void require(bool ok, const QString &msg) {
    if (!ok)
        throw msg;
}
Media inspect(QString file, Control &ctl) {

    QProcess p;
    p.start(probe(), probeArgs(file));
    require(p.waitForStarted(), p.errorString());
    QElapsedTimer timer;
    timer.start();
    while (!p.waitForFinished(100) && p.state() != QProcess::NotRunning) {
        if (ctl.stop || timer.elapsed() > 60000) {
            p.kill();
            p.waitForFinished();
            throw QString(ctl.stop ? uiText("已取消") : uiText("媒体分析超时"));
        }
    }
    auto m = parseProbe(p.readAllStandardOutput());
    require(!p.exitCode() && (m.width || m.audio),
            uiText("无法读取媒体 ") + file + "\n" + QString::fromUtf8(p.readAllStandardError()));
    return m;
}
QList<Job> expand(QString input, Json o) {
    QString mode = o["mode"].toString();
    QList<Job> jobs;
    if (o["op"].toString("encode") != "encode")
        return {{input, "ffmpeg", o}};
    if (mode.startsWith("nv"))
        return {{input, "NVEncC64.exe", o}};
    QString cpu = o["cpu"].toString();
    if (mode == "x265")
        return {{input, o["hevc"].toString("x265_64-8bit[gcc].exe"), o}};
    jobs.append({input, cpu, o});
    QSet<QString> seen{cpu.toCaseFolded()};
    for (auto v : o["also"].toArray()) {
        if (!seen.contains(v.toString().toCaseFolded()))
            jobs.append({input, v.toString(), o});
        seen.insert(v.toString().toCaseFolded());
    }
    if (jobs.size() > 1 && !o["doneVariants"].toArray().isEmpty()) {
        QList<Job> retry;
        for (const auto &j : jobs)
            if (!o["doneVariants"].toArray().contains(j.encoder))
                retry << j;
        if (!retry.isEmpty())
            return retry;
    }
    return jobs;
}
static QString outputPath(QString folder, QString base, QString ext) {
    QString path = folder + "/" + base + "." + ext;
    for (int i = 2; QFileInfo::exists(path); ++i)
        path = folder + "/" + base + " (" + num(i) + ")." + ext;
    return path;
}
static QString biliParams(bool uhd, double fps) {
    QString s = uhd ? "--tune film --qcomp 0.6 --keyint auto --min-keyint 1 --profile high --level 5.1 "
                      "--preset 8 --scenecut 60 --aq-mode 2 --aq-strength 0.8"
                    : "--tune film --qcomp 0.65 --keyint auto --min-keyint 1 --profile high --level 5.1 "
                      "--preset 8 --scenecut 60 --aq-mode 2 --aq-strength 0.8 --ref 12";
    if (uhd && fps > 30.01)
        s.replace("--level 5.1", "--level 5.2");
    if (uhd && fps > 60.01)
        s.replace("--level 5.2", "--level 6.0");
    return s;
}
static Args splitParams(QString s) {
    Args a = QProcess::splitCommand(s);
    for (auto arg : a)
        require(!arg.startsWith("--output=") && arg != "--output" && arg != "-o" && arg != "-i-" &&
                    arg != "--input",
                uiText("输入和输出由工具箱管理，请删除手填的路径选项。"));
    return a;
}
static Cmd convert(Args a, QString exe = {}) {
    for (int i = a.size() - 2; i >= 0; --i)
        if (a[i] == "-i" && isScript(a[i + 1])) {
            a.insert(i, "avisynth");
            a.insert(i, "-f");
        }
    return {exe.isEmpty() ? ff() : exe, Args{"-hide_banner", "-nostdin", "-y", "-v", "warning", "-stats"} + a};
}
static QString readSetting(Json o, QString k) {
    return QDir::fromNativeSeparators(o[k].toString().trimmed());
}
QString namedOutput(const Job &j) {
    const Json &o = j.opt;
    auto str = [&](QString k) { return o[k].toString(); };
    QString input = j.input, mode = str("mode"), op = o["op"].toString("encode");
    bool gpu = mode.startsWith("nv"), hevc = mode == "x265", bili = mode == "bili" || mode == "nvBili",
         uhd = mode == "uhd";
    QString dir = readSetting(o, "out");
    if (dir.isEmpty())
        dir = QFileInfo(input).absolutePath();
    QString base = QFileInfo(input).completeBaseName();
    QString ext = str("container") == "mkv" ? "mkv" : "mp4";
    QString tag = op == "encode" ? (gpu ? "NVEnc" : hevc ? "x265" : "x264") : op;
    if (!gpu && !hevc && op == "encode" && !o["also"].toArray().isEmpty())
        tag = QFileInfo(j.encoder).completeBaseName();
    const QString encoder = tag;
    if (op == "encode" && bili)
        tag += "_Bili_6000";
    if (op == "encode" && uhd)
        tag += "_4K_CRF18";
    if (op == "encode" && gpu && !bili)
        tag += "_" + (mode == "nvFast" ? QString("Fast") : mode.mid(2));

    if (op == "audio")
        ext = "m4a";
    if (op == "wav")
        ext = "wav";
    if (op == "mp3")
        ext = "mp3";
    if (op == "gif")
        ext = "gif";
    if (op == "frame")
        ext = "png";
    QString customName = str("name").trimmed();
    require(!customName.contains(QRegularExpression(R"([\\/:*?"<>|])")), "输出文件名包含不支持的字符。");

    if (!customName.isEmpty()) {
        base = customName;
        if (base.endsWith("." + ext, Qt::CaseInsensitive))
            base.chop(ext.size() + 1);
    }
    require(!base.isEmpty() && !base.endsWith('.') && !base.endsWith(' '), uiText("请输入有效文件名。"));
    auto style = o["naming"].toString("detail");
    if (style == "classic")
        tag = encoder;
    if (style == "plain" && o["also"].toArray().isEmpty())
        tag.clear();
    if (!tag.isEmpty()) {
        auto ending = style == "elegant" ? " [" + tag.replace('_', ' ') + "]" : "_" + tag;
        if (!base.endsWith(ending, Qt::CaseInsensitive))
            base += ending;
    }
    return QDir(dir).absoluteFilePath(base + "." + ext);
}
QByteArray outputVersion(QString path) {
    HANDLE h = CreateFileW(reinterpret_cast<LPCWSTR>(native(path).utf16()), FILE_READ_ATTRIBUTES,
                           FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                           FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return {};
    BY_HANDLE_FILE_INFORMATION f{};
    bool ok = GetFileInformationByHandle(h, &f);
    CloseHandle(h);
    if (!ok || f.nNumberOfLinks != 1 ||
        (f.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
        return {};
    QByteArray version;
    QDataStream stream(&version, QIODevice::WriteOnly);
    stream << quint32(f.dwVolumeSerialNumber) << quint32(f.nFileIndexHigh) << quint32(f.nFileIndexLow)
           << quint32(f.ftLastWriteTime.dwHighDateTime) << quint32(f.ftLastWriteTime.dwLowDateTime)
           << quint32(f.nFileSizeHigh) << quint32(f.nFileSizeLow);
    return version;
}
Plan prepare(Job j, Media m, QString temp) {
    Plan p;
    p.cwd = temp;
    const Json o = j.opt;
    auto str = [&](QString k) { return o[k].toString(); };
    auto integer = [&](QString k) { return o[k].toInt(); };
    QString op = o["op"].toString("encode"), mode = str("mode"), input = j.input, in = native(input);
    bool gpu = mode.startsWith("nv"), hevc = mode == "x265", bili = mode == "bili" || mode == "nvBili",
         uhd = mode == "uhd";
    const bool explicitPatman = j.encoder.startsWith("x264_Patman");
    const bool patman = explicitPatman || j.encoder.startsWith("x264_64-");
    QString audio = str("audio"), external = readSetting(o, "external");
    QString audioSrc = external.isEmpty() ? in : native(external);
    bool avsInput = isScript(input), paste = str("avs") == "paste" || input == userScript();
    bool pr = str("avs") == "pr", modern = pr || str("avsSource") == "plus" || str("avsSource").isEmpty();
    bool avs = avsInput || paste || pr || str("avs") == "bridge";
    QString server = modern ? ff() : legacy();
    p.output = namedOutput(j);
    QString ext = suffix(p.output);
    if (!o.contains("naming")) {
        QFileInfo fi(p.output);
        p.output = outputPath(fi.absolutePath(), fi.completeBaseName(), ext);
    }
    p.tempOut = temp + "/result." + ext;
    QString result = native(p.tempOut);
    auto add = [&](QString title, Cmd cmd) { p.stages.append({title, {cmd}}); };
    if (op != "encode") {
        require(!pr, uiText("PR 帧服务器需要使用视频压制。"));
        require(!avsInput, uiText("AVS 文件请使用视频压制模式。"));
        int abr = qMax(8, integer("abr"));
        Args a = {"-i", in};
        if (op == "mux" || op == "remux" || op == "trim" || op == "video") {
            if (op == "trim") {
                require(o["end"].toDouble() > o["start"].toDouble(), uiText("结束时间必须大于开始时间。"));
                a = {"-ss", QString::number(o["start"].toDouble()),
                     "-i",  in,
                     "-t",  QString::number(o["end"].toDouble() - o["start"].toDouble())};
            }
            if (op == "mux") {
                require(QFileInfo::exists(external), uiText("请选择外部音轨。"));
                a << "-i" << audioSrc;
            }
            a << "-map" << "0:v:0";
            if (op != "video")
                a << "-map" << (op == "mux" ? "1:a:0" : "0:a?");
            a << "-c" << "copy";
        } else if (op == "audio" || op == "mp3" || op == "wav") {
            p.video = false;
            p.audio = true;
            a << "-map" << "0:a:0" << "-vn" << "-c:a"
              << (op == "wav"   ? "pcm_s16le"
                  : op == "mp3" ? "libmp3lame"
                                : "aac");
            if (op != "wav")
                a << "-b:a" << num(abr) + "k";
        } else if (op == "gif")
            a << "-vf" << "fps=15,scale=640:-2:flags=lanczos,split[a][b];[a]palettegen[p];[b][p]paletteuse"
              << "-loop" << "0";
        else if (op == "frame")
            a << "-ss" << QString::number(o["start"].toDouble()) << "-frames:v" << "1" << "-update" << "1";
        else if (op == "poster" || op == "black") {
            require(m.audio, uiText("请选择音频或含音轨的媒体。"));
            if (op == "poster") {
                auto image = readSetting(o, "poster");
                require(QFileInfo::exists(image), uiText("请选择封面图。"));
                a = {"-loop", "1", "-framerate", "1", "-i", native(image)};
            } else
                a = {"-f", "lavfi", "-i", "color=black:s=1280x720:r=1"};
            a << "-i" << in << "-map" << "0:v:0" << "-map" << "1:a:0" << "-vf"
              << "pad=ceil(iw/2)*2:ceil(ih/2)*2"
              << "-pix_fmt" << "yuv420p" << "-c:v" << "libx264" << "-crf" << (op == "poster" ? "24" : "51")
              << "-c:a" << "aac" << "-b:a" << num(abr) + "k" << "-shortest";
        } else
            throw QString(uiText("未知工具"));
        add("FFmpeg", convert(a << result));
        return p;
    }
    require(m.width || avs, uiText("素材缺少视频流。"));
    require(gpu || encoders(hevc ? "x265" : "x264").contains(j.encoder), uiText("找不到编码器 ") + j.encoder);
    if (!external.isEmpty())
        require(QFileInfo::exists(external), uiText("外部音轨不存在。"));
    bool keep = str("scan") == "keep" && o["interlaced"].toBool();
    bool deint = str("scan") == "deint" && o["interlaced"].toBool();
    QString order = o["bottom"].toBool() ? "bff" : "tff";
    require(!keep || (!gpu && !hevc), uiText("保留隔行场序请使用 x264，或选择转为逐行。"));
    bool preCfr = o["preCfr"].toBool();
    QString cfrTarget;
    if (preCfr) {
        require(!keep, uiText("保留隔行场序时请关闭 CFR 预转换。"));
        require(!pr && !avsInput && !paste,
                uiText("固定帧率预转换适用于普通视频与自动搭桥。实时 PR 或完整脚本请用输出帧率设置。"));
        QString target = str("cfrRate");
        if (target.isEmpty() || target == "auto") {
            double fps = o["peakFps"].toDouble();
            if (fps <= 0 || fps > 240)
                fps = m.fps;
            target = "30";
            double delta = 1e6;
            for (auto r : Args{"15", "24000/1001", "24", "25", "30000/1001", "30", "48", "50", "60000/1001",
                               "60", "90", "100", "120000/1001", "120", "144", "165", "240"}) {
                double diff = qAbs(ratio(r) - fps);
                if (diff < delta) {
                    target = r;
                    delta = diff;
                }
            }
        }
        require(ratio(target) > 0 && ratio(target) <= 1000, uiText("无效的 CFR 帧率"));
        auto cfr = native(temp + "/cfr.mkv");
        add(uiText("CFR 无损预转换"),
            convert({"-i",
                     in,
                     "-map",
                     "0:v:0",
                     "-map",
                     "0:a?",
                     "-vf",
                     (deint ? "bwdif=mode=send_frame:parity=" + order + ":deint=all," : QString()) +
                         "fps=" + target,
                     "-fps_mode",
                     "cfr",
                     "-c:v",
                     "libx264",
                     "-crf",
                     "0",
                     "-preset",
                     "placebo",
                     "-c:a",
                     "copy",
                     "-map_chapters",
                     "-1",
                     cfr}));
        in = cfr;
        if (external.isEmpty())
            audioSrc = cfr;
        m.fps = ratio(target);
        cfrTarget = target;
    }
    QString renderer = o["subRenderer"].toString("ffmpeg");
    bool dvd = renderer == "vob";
    QString sub = readSetting(o, "sub");
    if (str("subMode") == "auto") {
        sub.clear();
        QString stem = QFileInfo(input).absolutePath() + "/" + QFileInfo(input).completeBaseName();
        for (QString lang : Args{"", ".sc", ".chs", ".tc", ".cht", ".en", ".jp"}) {
            for (QString type : (dvd ? Args{".idx"} : Args{".ass", ".srt", ".ssa"}))
                if (QFileInfo::exists(stem + lang + type)) {
                    sub = stem + lang + type;
                    break;
                }
            if (!sub.isEmpty())
                break;
        }
    } else if (str("subMode") != "manual")
        sub.clear();
    else
        require(QFileInfo::exists(sub), uiText("请选择存在的字幕文件。"));

    bool xy = !sub.isEmpty() && renderer != "ffmpeg";
    if (!sub.isEmpty()) {
        require(!keep, uiText("保留隔行时请关闭字幕烧录。"));
        require(dvd ? suffix(sub) == "idx" : Args{"ass", "ssa", "srt"}.contains(suffix(sub)),
                dvd ? uiText("VobSub 请选择 DVD 字幕索引 .idx，并将同名 .sub 放在旁边。")
                    : uiText("文本字幕请使用 ASS、SSA、SRT。DVD 字幕请选择 VobSub。"));
        p.sub = sub;
        p.subFile = temp + "/captions." + suffix(sub);
        if (dvd)
            require(QFileInfo::exists(sub.chopped(3) + "sub"), uiText("缺少与 .idx 同名的 .sub 字幕文件。"));
    }
    if (xy) {
        require(modern,
                uiText("xy-VSFilter 需要在设置中选择 AviSynth+ x64。原版 32 位环境请使用 FFmpeg 或自定义 AVS。"));
        avs = true;
    }
    const bool vmoeHDR = xy && renderer == "vmoeHDR";
    if (vmoeHDR)
        require(hevc && j.encoder.contains("10bit") && !pr && !paste && !avsInput &&
                m.transfer != "smpte2084" && m.transfer != "arib-std-b67" && suffix(sub) == "ass",
                uiText("请选择 x265 10-bit、普通 SDR 视频及 ASS 字幕。"));
    bool tenBridge = modern && j.encoder.contains("10bit") && avs && !pr && !paste && !avsInput &&
                     o["depth"].toInt() == 10 && !preCfr;
    if (avs) {
        p.utf8Script = modern;
        if (paste || !avsInput) {
            auto plugin = native(tool("avs/plugins"));
            if (pr) {
                require(suffix(input) == "avi", uiText("请添加 Premiere 的 FrameServer 标记文件（.avi）。"));
                p.script =
                    "AVISource(\"{input}\", audio=" + QString(o["prAudio"].toBool(true) ? "true" : "false") +
                    ", pixel_type=\"RGB32\", utf8=true)\nConvertToYV12(matrix=\"Rec709\", interlaced=false)\n" +
                    str("filter");
            } else if (paste) {
                p.script = str("script").trimmed();
                require(!p.script.isEmpty(), uiText("请填写完整的 AVS 脚本。"));
            } else {
                bool ffms = modern || str("avsSource") == "ffms";
                if (modern)
                    plugin = native(home());
                p.script = "LoadPlugin(\"{plugins}\\" + QString(ffms ? "ffms2" : "LSMASHSource") + (modern ? ".dll\", utf8=true)\n" : ".dll\")\n") +
                           QString(ffms ? "FFVideoSource" : "LWLibavVideoSource") +
                           "(\"{input}\", cache=false)\nConvertToYV12(matrix=\"Rec709\")\n" +
                           (str("avs") == "bridge" ? str("filter") : QString());
            }
            if (tenBridge)
                p.script.replace("ConvertToYV12(matrix=\"Rec709\")",
                                 "ConvertToYUV420(matrix=\"Rec709\")\nConvertBits(10)");
            p.script.replace("{plugins}", plugin)
                .replace("{input}", in)
                .replace("{0}", in)
                .replace("{1}", native(readSetting(o, "sub")));
            p.scriptFile = temp + "/input.avs";
        } else
            p.scriptFile = input;
    }
    if (xy) {
        const QMap<QString, QString> names = {{"stable", "TextSub"},
                                              {"classic", "TextSub"},
                                              {"libass", "TextSubLibass"},
                                              {"mod", "TextSubMod"},
                                              {"vmoe", "TextSubMod"},
                                              {"vmoeRGB", "TextSubMod"},
                                              {"vmoeHDR", "TextSubMod"},
                                              {"vob", "VobSub"}};
        require(names.contains(renderer), uiText("无法识别字幕渲染器，请重新选择。"));
        const bool vmoe = renderer.startsWith("vmoe");
        const auto dll = vmoe ? home() + "/filters/vmoe/VSFilterMod.dll" :
            home() + "/filters/xy/" + (renderer == "stable" ? "stable" : "bbedd97") + "/VSFilter.dll";
        require(QFileInfo::exists(dll), uiText("找不到字幕滤镜 ") + dll + uiText("，请按构建说明安装或改用 FFmpeg。"));
        // Import isolates explicit Return statements in the source script.
        if (paste || avsInput) {
            if (paste)
                p.userCode = p.script;
            p.script = "Import(\"" + native(paste ? temp + "/user.avs" : input) + "\", utf8=true)\n";
            p.scriptFile = temp + "/input.avs";
        }
        p.script += "\nLoadPlugin(\"" + native(dll) + "\", utf8=true)\n";
        if (vmoeHDR) {
            // Two Vmoe passes, with SDR white at 203 nits and a 1000-nit highlight ceiling.
            p.script += "subs = \"" + native(p.subFile) + "\"\n"
                "base = ConvertBits(8).ConvertToRGB32(matrix=\"Rec709\")\n"
                "sdr = base.TextSubMod(subs, utf8=true, blend_video=true).ConvertToPlanarRGB().ConvertBits(32)\n"
                "glow = base.BlankClip().TextSubMod(subs, utf8=true, blend_video=true, hdr=1000.0).ConvertToPlanarRGB().ConvertBits(32)\n"
                "Expr(sdr, glow, \"x 2.4 ^ 0.203 * y 2.4 ^ 0.797 * +\")\n";
            tenBridge = true;
        } else {
            if (renderer == "vmoeRGB")
                p.script += "ConvertBits(8)\nConvertToRGB32(matrix=\"Rec709\")\n";
            p.script += names.value(renderer) + "(last, file=\"" + native(p.subFile) + "\"";
            if (vmoe)
                p.script += ", utf8=true, accurate=true";
            if (renderer == "vmoeRGB")
                p.script += ", blend_video=true)\nConvertToYV12(matrix=\"Rec709\")\n";
            else
                p.script += ")\n";
        }
    }
    QString source = avs ? native(p.scriptFile) : in;
    Args filters;
    if (deint && !preCfr)
        filters << "bwdif=mode=send_frame:parity=" + order + ":deint=all";
    bool cap = bili && o["cap"].toBool(true) && (m.fps > 60.001 || !m.fps);
    QString fps = bili ? (cap ? "60" : "source") : str("fps");
    if (fps != "source" && !fps.isEmpty())
        filters << "fps=" + fps;
    else if (preCfr)
        filters << "fps=" + cfrTarget;
    double outFps = fps == "source" ? m.fps : ratio(fps);
    QString size = o["size"].toString("source");
    bool fit = size == "720" || size == "1080" || size == "2160";
    if (fit) {
        bool portrait = m.height > m.width;
        int h = size.toInt(), w = h * 16 / 9;
        if (portrait)
            qSwap(w, h);
        QString dim = num(w) + ":" + num(h);
        if (avs || m.width != w || m.height != h)
            filters << "scale=" + dim +
                           ":force_original_aspect_ratio=decrease:force_divisible_by=2:flags=lanczos,pad=" +
                           dim + ":(ow-iw)/2:(oh-ih)/2,setsar=1";
    } else if (size == "custom") {
        int w = integer("w"), h = integer("h");
        require(w > 0 && h > 0 && !(w % 2) && !(h % 2), uiText("请填写有效的偶数宽高。"));
        QString dim = num(w) + ":" + num(h);
        filters << "scale=" + dim +
                       ":force_original_aspect_ratio=decrease:force_divisible_by=2:flags=lanczos,pad=" + dim +
                       ":(ow-iw)/2:(oh-ih)/2,setsar=1";
    }
    if (!sub.isEmpty() && !xy)
        filters << "subtitles=captions." + suffix(sub);
    require(!keep || filters.isEmpty(), uiText("保留隔行时请关闭缩放、烧录字幕和帧率更改，避免破坏场序。"));
    bool directAVS =
        !patman && avs && !modern && !gpu && !hevc && filters.isEmpty() && o["classic"].toBool(true);
    bool pipe = !directAVS && (avs || patman || hevc || !filters.isEmpty() || str("source") == "pipe");
    QList<Cmd> feed;
    if (pipe) {
        if (vmoeHDR)
            feed << convert({"-i", source, "-map", "0:v:0", "-an", "-vf",
                             "zscale=matrixin=gbr:transferin=linear:primariesin=709:rangein=full:"
                             "matrix=2020_ncl:primaries=2020:transfer=smpte2084:range=limited:npl=1000:dither=error_diffusion",
                             "-pix_fmt", "yuv420p10le", "-strict", "-1", "-f", "yuv4mpegpipe", "pipe:1"}, server);
        else if (avs)
            feed << convert({"-i", source, "-map", "0:v:0", "-an", "-pix_fmt",
                             tenBridge ? "yuv420p10le" : "yuv420p", "-strict", "-1", "-f", "yuv4mpegpipe",
                             "pipe:1"},
                            server);
        if (!avs || !filters.isEmpty()) {
            Args a = {"-i", avs ? "pipe:0" : in, "-map", "0:v:0", "-an", "-sn"};
            if (!filters.isEmpty())
                a << "-vf" << filters.join(",");
            bool ten = j.encoder.contains("10bit") && (!avs || tenBridge);
            a << "-pix_fmt" << (ten ? "yuv420p10le" : "yuv420p") << "-strict" << "-1" << "-f" << "yuv4mpegpipe"
              << "pipe:1";
            feed << convert(a);
        }
    }
    if (gpu && o["rawNv"].toBool()) {
        Args params = splitParams(str("gpuExtra"));
        if (pipe)
            params << "--y4m";
        if (avs)
            params << "--colormatrix" << "bt709" << "--colorprim" << "bt709" << "--transfer" << "bt709"
                   << "--colorrange" << "limited";
        params << "-i" << (pipe ? "-" : in) << "-o" << result;
        feed.append({nv(), params});
        p.stages.append({"NVEncC", feed});
        return p;
    }
    QString video = native(temp + (hevc ? "/video.hevc" : "/video.mp4"));
    bool two = mode == "abr" || mode == "bili";
    int rate = integer("rate");
    if (bili)
        rate = 6000;
    if (mode == "nv7000")
        rate = 7000;
    if (mode == "nv10000")
        rate = 10000;
    if (mode == "nvFast")
        rate = integer("nvRate") ? integer("nvRate") : (outFps > 30.01 ? 80000 : 50000);
    for (int pass = 1; pass <= (two ? 2 : 1); pass++) {
        Args a;
        QString exe = gpu ? nv() : explicitPatman ? home() + "/encoders/Patman/x264.exe" : tool(j.encoder);
        QString target = two && pass == 1 ? "NUL" : video;
        if (gpu) {
            if (avs)
                a << "--colormatrix" << "bt709" << "--colorprim" << "bt709" << "--transfer" << "bt709"
                  << "--colorrange" << "limited";
            bool fast = mode == "nvFast";
            a += Args{"--codec", "h264", "--preset", fast ? "P1" : "P7", "--vbr", num(rate)};
            if (!fast)
                a << "--tune" << "hq" << "--multipass" << "2pass-full" << "--lookahead" << "32" << "--bframes"
                  << "4" << "--bref-mode" << "middle" << "--aq" << "--aq-temporal";
            if (pipe)
                a << "--y4m";
            else if (preCfr)
                a << "--avsw";
            else if (str("nvDecode") == "hw" || (str("nvDecode") == "auto" && fast))
                a << "--avhw";
            else if (str("nvDecode") == "sw")
                a << "--avsw";
            if (!pipe)
                a << "--avsync" << "vfr";
            a += splitParams(str("gpuExtra"));
            a << "-i" << (pipe ? "-" : in) << "-o" << target;
        } else {
            if (directAVS) {
                a << "-L" << native(exe);
                exe = tool("avs4x26x.exe");
            }
            if (mode == "custom") {
                require(!str("custom").trimmed().isEmpty(), uiText("自定义参数为空。"));
                a += splitParams(str("custom"));
            } else {
                if (two)
                    a << "--pass" << num(pass) << "--bitrate" << num(rate) << "--stats"
                      << native(temp + "/video.stats");
                else
                    a << "--crf" << (uhd ? "18" : QString::number(o["crf"].toDouble()));
                if (hevc)
                    a += QProcess::splitCommand(
                        u"--preset slower --tu-intra-depth 3 --tu-inter-depth 3 --rdpenalty 2 --me 3 --subme 5 "
                        u"--merange 44 --b-intra --no-rect --no-amp --ref 5 --weightb --bframes 8 --aq-mode 1 "
                        u"--aq-strength 1.0 --rd 5 --psy-rd 0.7 --psy-rdoq 5.0 --rdoq-level 1 --no-sao "
                        u"--no-open-gop --rc-lookahead 80 --scenecut 40 --max-merge 4 --qcomp 0.7 "
                        u"--no-strong-intra-smoothing --deblock -1:-1 --qg-size 16");
                else if (bili || uhd)
                    a += QProcess::splitCommand(biliParams(uhd, outFps));
                else {
                    QString interval =
                        (!outFps || avs && fps == "source") ? "auto" : num(qMax(1, qRound(outFps) * 10));
                    a << "--preset" << (str("quality") == "slower" ? "8" : str("quality")) << "-I" << interval;
                    a += QProcess::splitCommand(u"-r 4 -b 3 --me umh -i 1 --scenecut 60 -f 1:1 --qcomp 0.5 "
                                                u"--psy-rd 0.3:0 --aq-mode 2 --aq-strength 0.8");
                }
            }
            if (vmoeHDR)
                a << "--colormatrix" << "bt2020nc" << "--colorprim" << "bt2020" << "--transfer" << "smpte2084"
                  << "--range" << "limited";
            else if (avs)
                a << "--colormatrix" << "bt709" << "--colorprim" << "bt709" << "--transfer" << "bt709"
                  << "--range" << (hevc ? "limited" : "tv");
            if (j.encoder.contains("10bit") && (bili || uhd)) {
                int n = a.indexOf("--profile");
                if (n >= 0)
                    a[n + 1] = "high10";
            }
            if (patman) {
                bool ten = j.encoder.contains("10bit");
                for (int i = 1; i < a.size(); ++i) {
                    if (a[i - 1] == "--preset" && a[i] == "8")
                        a[i] = "slower";
                    if ((a[i - 1] == "-I" || a[i - 1] == "--keyint") && a[i] == "auto")
                        a[i] = num(outFps ? qRound(outFps) * 10 : 250);
                    if (ten && a[i - 1] == "--profile" && a[i] == "high")
                        a[i] = "high10";
                }
                a << "--output-depth" << (ten ? "10" : "8");
            }
            if (hevc && j.encoder == "x265_64-10bit[gcc].exe")
                a << "--output-depth" << "10";
            if (keep)
                a << "--" + order;
            if (!hevc && integer("threads") > 0)
                a << "--threads" << num(integer("threads"));
            a += splitParams(str(hevc ? "hevcExtra" : "extra"));
            if (pipe) {
                if (hevc)
                    a << "--y4m";
                else
                    a << "--demuxer" << "y4m";
            } else if (!avs && Args{"ffms", "lavf"}.contains(str("source")))
                a << "--demuxer" << str("source");
            a << "-o" << target << (pipe ? "-" : source);
        }
        auto commands = feed;
        commands.append({exe, a});
        p.stages.append({(gpu    ? QString("NVEnc")
                          : hevc ? QString("x265")
                                 : QString("x264")) +
                             (two ? "  ·  " + num(pass) + " / 2" : ""),
                         commands});
    }
    Args mux;
    if (hevc)
        mux << "-r" << QString::number(outFps > 0 ? outFps : 25, 'g', 9);
    mux << "-i" << video;
    bool scriptSound = external.isEmpty() && ((pr && o["prAudio"].toBool(true) && m.audio) ||
                                              ((avsInput || paste) && o["scriptSound"].toBool()));
    if ((pr || avsInput || paste) && external.isEmpty() && !scriptSound)
        m.audio = false;
    if (audio != "none" && (m.audio || !external.isEmpty() || scriptSound)) {
        p.audio = true;
        if (scriptSound)
            audioSrc = source;
        QString audioFile = native(temp + "/audio.m4a");
        int br = qBound(16, integer("abr"), 512);
        if (audio == "copy") {
            require(!scriptSound, uiText("脚本音轨请使用 AAC 编码。"));
            audioFile = audioSrc;
        } else if (audio == "nero") {
            Cmd pcm = convert(
                {"-i", audioSrc, "-map", "0:a:0", "-vn", "-sn", "-c:a", "pcm_s16le", "-f", "wav", "pipe:1"},
                scriptSound ? server : ff());
            Cmd nero = {tool("neroAacEnc.exe"),
                        {"-ignorelength", "-lc", "-br", num(br * 1000), "-if", "-", "-of", audioFile}};
            p.stages.append({"Nero AAC", {pcm, nero}});
        } else {
            add("FFmpeg AAC", convert({"-i", audioSrc, "-map", "0:a:0", "-vn", "-c:a", "aac", "-b:a",
                                       num(br) + "k", audioFile},
                                      scriptSound ? server : ff()));
        }
        mux << "-i" << audioFile << "-map" << "0:v:0" << "-map" << "1:a:0";
    } else
        mux << "-map" << "0:v:0";
    mux << "-c" << "copy";
    if (hevc && ext == "mp4")
        mux << "-tag:v" << "hvc1";
    mux << "-map_chapters" << "-1";
    if (ext == "mp4")
        mux << "-movflags" << "+faststart";
    add(uiText("封装 ") + ext.toUpper(), convert(mux << result));
    return p;
}

// Pause only threads owned by this stage's child processes. Handles stay open
// until resume to avoid touching any reused thread IDs.
static void pauseChildren(const std::vector<std::unique_ptr<QProcess>> &procs, Control &ctl) {
    QSet<DWORD> pids;
    for (auto &p : procs)
        if (p->state() != QProcess::NotRunning && p->processId())
            pids.insert(DWORD(p->processId()));
    QList<HANDLE> suspended;
    auto resume = qScopeGuard([&] {
        for (auto h : suspended) {
            ResumeThread(h);
            CloseHandle(h);
        }
    });
    auto snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        ctl.hold = false;
        return;
    }
    THREADENTRY32 entry{};
    entry.dwSize = sizeof(entry);
    if (Thread32First(snapshot, &entry))
        do {
            if (!pids.contains(entry.th32OwnerProcessID))
                continue;
            auto h =
                OpenThread(THREAD_SUSPEND_RESUME | THREAD_QUERY_LIMITED_INFORMATION, FALSE, entry.th32ThreadID);
            if (!h)
                continue;
            if (GetProcessIdOfThread(h) == entry.th32OwnerProcessID && SuspendThread(h) != DWORD(-1))
                suspended.append(h);
            else
                CloseHandle(h);
        } while (Thread32Next(snapshot, &entry));
    CloseHandle(snapshot);
    if (suspended.isEmpty()) {
        ctl.hold = false;
        return;
    }
    ++ctl.paused;
    while (ctl.hold && !ctl.stop)
        QThread::msleep(50);
    --ctl.paused;
}
static void runStage(const Stage &st, QString cwd, Control &ctl, int timeout, std::function<void(QString)> read,
                     QString priority = "normal") {
    // The parent owns the only job handle. Windows terminates the pipeline
    // if the parent disappears while the encoders are paused or running.
    HANDLE group = CreateJobObjectW(nullptr, nullptr);
    auto closeGroup = qScopeGuard([&] {
        if (group)
            CloseHandle(group);
    });
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    require(group && SetInformationJobObject(group, JobObjectExtendedLimitInformation, &limits, sizeof(limits)),
            uiText("无法建立编码进程组。"));
    std::vector<std::unique_ptr<QProcess>> procs;
    for (auto &c : st.pipe) {
        require(QFileInfo::exists(c.exe), uiText("缺少程序 ") + native(c.exe));
        auto p = std::make_unique<QProcess>();
        p->setWorkingDirectory(cwd);
        DWORD cls = priority == "idle"       ? IDLE_PRIORITY_CLASS
                    : priority == "below"    ? BELOW_NORMAL_PRIORITY_CLASS
                    : priority == "above"    ? ABOVE_NORMAL_PRIORITY_CLASS
                    : priority == "high"     ? HIGH_PRIORITY_CLASS
                    : priority == "realtime" ? REALTIME_PRIORITY_CLASS
                                             : NORMAL_PRIORITY_CLASS;
        p->setCreateProcessArgumentsModifier(
            [cls](QProcess::CreateProcessArguments *start) { start->flags |= cls; });
        p->setProgram(c.exe);
        p->setArguments(c.args);
        p->setReadChannel(QProcess::StandardError);
        if (!procs.empty())
            procs.back()->setStandardOutputProcess(p.get());
        procs.push_back(std::move(p));
    }
    procs.front()->setStandardInputFile(QProcess::nullDevice());
    try {
        for (auto it = procs.begin(); it != procs.end(); ++it) {
            auto &p = *it;
            p->start();
            require(p->waitForStarted(10000), p->errorString());
            HANDLE child = OpenProcess(PROCESS_SET_QUOTA | PROCESS_TERMINATE, FALSE, DWORD(p->processId()));
            const bool joined = child && AssignProcessToJobObject(group, child);
            if (child)
                CloseHandle(child);
            require(joined || p->waitForFinished(25), uiText("无法跟踪编码进程，已停止本阶段。"));
        }
        bool running = true;
        QString error;
        QElapsedTimer idle;
        idle.start();
        QMap<QString, qint64> sizes;
        while (running) {
            running = false;
            if (ctl.stop)
                throw QString(uiText("已取消"));
            if (ctl.hold) {
                pauseChildren(procs, ctl);
                idle.restart();
                if (ctl.stop)
                    throw QString(uiText("已取消"));
            }
            if (idle.elapsed() > timeout * 1000LL)
                throw QString(uiText("编码无响应，已超时退出。"));
            if (idle.elapsed() > 3000) {
                for (auto &file : QDir(cwd).entryInfoList(QDir::Files)) {
                    if (file.size() != sizes.value(file.fileName()))
                        idle.restart();
                    sizes[file.fileName()] = file.size();
                }
            }
            for (auto &p : procs) {
                if (p->state() != QProcess::NotRunning)
                    p->waitForFinished(25);
                auto bytes = p->readAllStandardError();
                if (!bytes.isEmpty()) {
                    idle.restart();
                    auto s = QString::fromUtf8(bytes);
                    if (s.contains(QChar::ReplacementCharacter))
                        s = QString::fromLocal8Bit(bytes);
                    read(s.replace("\r", "\n"));
                }
                if (p->state() != QProcess::NotRunning)
                    running = true;
                else if (p->exitStatus() != QProcess::NormalExit || p->exitCode() != 0)
                    error = QFileInfo(p->program()).fileName() + uiText(" 退出码 ") + num(p->exitCode());
            }
            if (!error.isEmpty())
                throw error;
        }
    } catch (...) {
        for (auto &p : procs)
            if (p->state() != QProcess::NotRunning)
                p->kill();
        for (auto &p : procs)
            if (p->state() != QProcess::NotRunning)
                p->waitForFinished();
        throw;
    }
}
QString perform(Job j, Control &ctl, Notify notify, QString logPath, bool preview) {
    if (!preview && j.encoder == "NVEncC64.exe" && !QFileInfo(nv()).isFile())
        throw QString(uiText("请下载并完整解压 NVEncC_9.45_x64.7z，或在视频页选择 NVEnc 后安装。\n")) +
            nvRelease() + "\n" + native(nv());
    QString src = QFileInfo(j.input).canonicalFilePath();
    if (src.isEmpty())
        src = QFileInfo(j.input).absoluteFilePath();
    auto id = QCryptographicHash::hash(
                  (src.toCaseFolded() + "|" + (j.opt["avs"] == "pr" ? "live" : j.encoder.toLower())).toUtf8(),
                  QCryptographicHash::Sha256)
                  .toHex();
    QLockFile active(QDir::tempPath() + "/giftia-" + QString::fromLatin1(id) + ".lock");
    active.setStaleLockTime(0);
    require(preview || active.tryLock(), uiText("该素材已在其他窗口压制，已取消重复操作。"));
    QFile log(logPath);
    if (!preview && !ctl.monitor)
        require(log.open(QFile::WriteOnly | QFile::Append), uiText("无法写入日志目录。"));
    const auto prefix = "[" + QFileInfo(j.input).fileName() + " / " + j.encoder + "] ";
    auto write = [&](QString s) {
        if (ctl.monitor && !s.trimmed().isEmpty())
            ctl.monitor(prefix + s.trimmed());
        if (log.isOpen()) {
            log.write(s.toUtf8());
            log.flush();
        }
    };
    QString dir = readSetting(j.opt, "out");
    if (dir.isEmpty())
        dir = QFileInfo(j.input).absolutePath();
    require(preview || QDir().mkpath(dir), uiText("无法创建输出目录 ") + dir);
    QTemporaryDir temp(preview ? QDir::tempPath() + "/xw-XXXXXX" : dir + "/.xw-XXXXXX");
    require(temp.isValid(), uiText("无法创建临时目录 ") + dir);
    notify(uiText("读取素材"), "", 0);
    bool pr = j.opt["avs"] == "pr";
    bool virtualInput = isScript(j.input) || j.opt["avs"] == "paste";
    Media m;
    if ((pr || virtualInput && j.opt["avsSource"].toString("plus") == "plus") && !preview) {
        auto probeJob = j;
        probeJob.opt["subMode"] = "off"; // Probe the source without loading subtitle plugins twice.
        auto initial = prepare(probeJob, {}, temp.path());
        if (!initial.script.isEmpty()) {
            QFile f(initial.scriptFile);
            require(f.open(QFile::WriteOnly), uiText("无法创建 AVS。"));
            const auto raw = initial.utf8Script ? initial.script.toUtf8() : initial.script.toLocal8Bit();
            require(f.write(raw) == raw.size(), uiText("无法写入探测脚本。"));
            f.close();
        }
        m = inspect(initial.scriptFile, ctl);
    } else if (!virtualInput && !pr)
        m = inspect(j.input, ctl);
    auto plan = prepare(j, m, temp.path());
    if (preview)
        return plan.display();
    const auto decision = ctl.outputs.value({j.input, j.encoder});
    if (!decision.path.isEmpty())
        plan.output = decision.path;
    write("\n" + QDateTime::currentDateTime().toString(Qt::ISODate) + "\n" + plan.display() + "\n");
    if (!plan.userCode.isEmpty()) {
        QFile script(temp.path() + "/user.avs");
        auto raw = plan.utf8Script ? plan.userCode.toUtf8() : plan.userCode.toLocal8Bit();
        require((plan.utf8Script || QString::fromLocal8Bit(raw) == plan.userCode) && script.open(QFile::WriteOnly) &&
                    script.write(raw) == raw.size(),
                uiText("无法写入用户 AVS 脚本，请检查字符集或路径。"));
    }
    if (!plan.script.isEmpty()) {
        QFile f(plan.scriptFile);
        bool utf8 = plan.utf8Script;
        QByteArray bytes = utf8 ? plan.script.toUtf8() : plan.script.toLocal8Bit();
        require(utf8 || QString::fromLocal8Bit(bytes) == plan.script,
                uiText("旧版 AVS 无法表示部分字符，请更换路径或脚本文字。"));
        require(f.open(QFile::WriteOnly) && f.write(bytes) == bytes.size(), uiText("无法写入临时 AVS。"));
    }
    if (!plan.sub.isEmpty())
        require(QFile::copy(plan.sub, plan.subFile), uiText("无法读取字幕。"));
    if (suffix(plan.sub) == "idx")
        require(QFile::copy(plan.sub.chopped(3) + "sub", plan.subFile.chopped(3) + "sub"),
                uiText("无法复制 VobSub 的 .sub 文件。"));
    int done = 0, total = 0;
    auto weight = [](const Stage &s) {
        return s.title.contains("AAC") ? 5 : s.title.startsWith(uiText("封装")) ? 3 : 100;
    };
    for (auto &st : plan.stages)
        total += weight(st);
    for (auto &st : plan.stages) {
        if (ctl.stop)
            throw QString(uiText("已取消"));
        if (ctl.hold) {
            ++ctl.paused;
            while (ctl.hold && !ctl.stop)
                QThread::msleep(50);
            --ctl.paused;
            if (ctl.stop)
                throw QString(uiText("已取消"));
        }
        write("\n── " + st.title + " ──\n");
        notify(st.title, "", done * 100 / total);
        QString tail;
        QElapsedTimer clock;
        clock.start();
        static const QRegularExpression percent(R"((\d+(?:\.\d+)?)%)"), time(R"(time=\s*(\d+):(\d+):([\d.]+))"),
            frame(R"(frame=\s*(\d+))");
        double fraction = 0;
        try {
            runStage(
                st, temp.path(), ctl, qBound(1, j.opt["timeout"].toInt(600), 86400),
                [&](QString chunk) {
                    write(chunk);
                    tail = (tail + chunk).right(3000);
                    for (auto match : percent.globalMatch(chunk))
                        fraction = match.captured(1).toDouble() / 100;
                    if (m.seconds > 0 && (st.title == "FFmpeg" || st.title.startsWith("CFR")))
                        for (auto t : time.globalMatch(chunk))
                            fraction = (t.captured(1).toInt() * 3600 + t.captured(2).toInt() * 60 +
                                        t.captured(3).toDouble()) /
                                       m.seconds;
                    if (clock.elapsed() >= 200) {
                        QString detail = tail.trimmed().section('\n', -1).simplified().left(120);
                        notify(st.title, detail,
                               int((done + qBound(0., fraction, 1.) * weight(st)) * 100 / total));
                        clock.restart();
                    }
                },
                j.opt["priority"].toString("normal"));
        } catch (QString e) {
            write("\n" + e + "\n");
            if (ctl.stop)
                throw QString(uiText("已取消"));
            throw st.title + "  ·  " + e + "\n" + tail.trimmed().right(1400);
        }
        done += weight(st);
    }
    require(QFileInfo(plan.tempOut).size() > 0, uiText("输出为空。"));
    Media out = inspect(plan.tempOut, ctl);
    require((!plan.video || out.width > 0) && (!plan.audio || out.audio), uiText("校验失败，输出缺少预期音视频流。"));
    require(!ctl.stop, uiText("已取消"));
    // Same-volume atomic publication. Never replace a concurrent writer's file.
    QString target = plan.output;
    if (!decision.approvedVersion.isEmpty()) {
        const auto id = QCryptographicHash::hash(QFileInfo(target).canonicalFilePath().toCaseFolded().toUtf8(),
                                                 QCryptographicHash::Sha256);
        QLockFile publish(QDir::tempPath() + "/giftia-publish-" + QString::fromLatin1(id.toHex()) + ".lock");
        require(publish.tryLock(), uiText("该成品正在被其他窗口发布，已取消覆盖。"));
        require(outputVersion(target) == decision.approvedVersion, uiText("同名文件在确认后已变化，已取消覆盖。"));
        require(!ctl.stop, uiText("已取消"));
        require(MoveFileExW(reinterpret_cast<LPCWSTR>(native(plan.tempOut).utf16()),
                            reinterpret_cast<LPCWSTR>(native(target).utf16()),
                            MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH),
                uiText("无法覆盖同名文件，请检查权限或文件占用。"));
    } else
        for (int n = 2;; ++n) {
            require(!ctl.stop, uiText("已取消"));
            if (MoveFileW(reinterpret_cast<LPCWSTR>(native(plan.tempOut).utf16()),
                          reinterpret_cast<LPCWSTR>(native(target).utf16())))
                break;
            auto code = GetLastError();
            require(decision.path.isEmpty() || (code != ERROR_ALREADY_EXISTS && code != ERROR_FILE_EXISTS),
                    uiText("目标位置新出现同名文件，已停止发布，请重试并确认。"));
            require((code == ERROR_ALREADY_EXISTS || code == ERROR_FILE_EXISTS) && n < 10000,
                    uiText("无法发布成品，请检查文件权限和磁盘空间。"));
            auto fi = QFileInfo(plan.output);
            auto base = fi.completeBaseName();
            base.remove(QRegularExpression(R"( \(\d+\)$)"));
            target = fi.absolutePath() + "/" + base + " (" + num(n) + ")." + fi.suffix();
        }
    plan.output = target;
    write(uiText("\n完成 ") + native(plan.output) + "\n" + out.summary() + "\n");
    notify(uiText("完成"), out.summary(), 100);
    return plan.output;
}

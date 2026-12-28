#include "presets.h"
#include "update.h"
#include "media.h"
#include "scheduler.h"
#include "nvpanel.h"
#include "engine.h"
#include <QtWidgets>
#include <QtSvg/QSvgRenderer>
#include <functional>

namespace {
using Action = std::function<void()>;
using Options = QList<QPair<QString, QString>>;
QByteArray asset(QString name) {
    QFile f(home() + "/assets/" + name);
    f.open(QFile::ReadOnly);
    return f.readAll();
}
QPixmap picture(QString name, QSize size, QString color = "#65748e") {
    QSvgRenderer svg(asset(name + ".svg").replace("currentColor", color.toUtf8()));
    QPixmap pix(size * 2);
    pix.setDevicePixelRatio(2);
    pix.fill(Qt::transparent);
    QPainter painter(&pix);
    svg.render(&painter, QRectF(QPointF(), QSizeF(size)));
    return pix;
}
QIcon icon(QString name, QString color = "#65748e") {
    return QIcon(picture(name, {20, 20}, color));
}
QLabel *label(QString text, QString role = "") {
    auto w = new QLabel;
    w->setTextFormat(Qt::PlainText);
    w->setText(text);
    w->setObjectName(role);
    if (role == "tip")
        w->setWordWrap(true);
    return w;
}
QFrame *panel(QString role = "") {
    auto w = new QFrame;
    w->setObjectName(role);
    return w;
}
template <class T> T *layout(QWidget *w, int margin, int gap) {
    auto l = new T(w);
    l->setContentsMargins(margin, margin, margin, margin);
    l->setSpacing(gap);
    return l;
}
QVBoxLayout *col(QWidget *w, int m = 0, int gap = 12) {
    return layout<QVBoxLayout>(w, m, gap);
}
QHBoxLayout *row(QWidget *w = nullptr, int m = 0, int gap = 10) {
    return layout<QHBoxLayout>(w, m, gap);
}
QPushButton *button(QString text, QString glyph, QString role, Action act) {
    auto b = new QPushButton(text);
    b->setObjectName(role);
    b->setCursor(Qt::PointingHandCursor);
    if (!glyph.isEmpty())
        b->setIcon(icon(glyph, role == "primary" ? "#ffffff" : role == "soft" ? "#435ce1" : "#687996"));
    b->setIconSize({17, 17});
    if (text.isEmpty()) {
        b->setFixedWidth(36);
        b->setStyleSheet("padding:0;");
    }
    QObject::connect(b, &QPushButton::clicked, b, [act] { act(); });
    return b;
}
QFrame *rule() {
    auto r = panel("rule");
    r->setFixedHeight(1);
    return r;
}
QWidget *field(QString title, QWidget *widget) {
    auto w = panel();
    auto l = col(w, 0, 6);
    if (!title.isEmpty())
        l->addWidget(label(title, "label"));
    l->addWidget(widget);
    return w;
}
QWidget *pairOf(QWidget *a, QWidget *b, int x = 1, int y = 1) {
    auto w = panel();
    auto l = row(w, 0, 14);
    l->addWidget(a, x);
    l->addWidget(b, y);
    return w;
}
void openPath(QString path) {
    QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}
QString fileSize(QString f) {
    return QLocale(QLocale::English).formattedDataSize(QFileInfo(f).size(), 1);
}
QString settingsPath() {
    return home() + "/preferences.json";
}
class DropArea : public QFrame {
  public:
    Action pick;
    explicit DropArea(Action a) : pick(a) { setCursor(Qt::PointingHandCursor); }
    void mouseReleaseEvent(QMouseEvent *e) override {
        if (e->button() == Qt::LeftButton)
            pick();
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setBrush(underMouse() ? QColor("#edf3ff") : QColor("#f8faff"));
        QPen line(underMouse() ? QColor("#7188ff") : QColor("#bdcaea"), 1.4);
        line.setDashPattern({5, 4});
        p.setPen(line);
        p.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 13, 13);
    }
    void enterEvent(QEnterEvent *) override { update(); }
    void leaveEvent(QEvent *) override { update(); }
};
class Studio final : public QWidget {
    Json opt = defaults();
    bool queue = false, busy = false, detached = false;
    CpuInfo processor;
    int current = 0, generation = 0;
    QString single, lastOutput, logPath, logText;
    Media meta;
    Control control;
    QFrame *body = nullptr, *left = nullptr, *right = nullptr, *tabs = nullptr;
    QVBoxLayout *mediaBox = nullptr;
    QScrollArea *scroll = nullptr;
    QListWidget *list = nullptr;
    QProgressBar *progress = nullptr;
    QPushButton *one = nullptr, *many = nullptr, *start = nullptr, *stop = nullptr, *hold = nullptr,
                *add = nullptr, *reset = nullptr;
    QLabel *status = nullptr, *phase = nullptr, *count = nullptr, *mediaTitle = nullptr, *summary = nullptr;
    QLineEdit *out = nullptr;
    QComboBox *format = nullptr;
    QList<QPushButton *> nav;
    QString value(QString k, QString fallback = {}) const { return opt.value(k).toString(fallback); }
    QString selected() const {
        return queue ? (list->currentItem() ? list->currentItem()->data(Qt::UserRole).toString() : QString())
                     : single;
    }
    void save() {
        if (detached)
            return;
        Json safe = opt;
        for (auto k : {"name", "sub", "external", "poster", "script", "filter", "op", "avs", "subMode",
                       "preCfr", "scan", "depth", "peakFps", "interlaced", "bottom"})
            safe.remove(k);
        QSaveFile f(settingsPath());
        if (f.open(QFile::WriteOnly)) {
            f.write(QJsonDocument(safe).toJson());
            f.commit();
        }
    }
    void message(QString text) { QMessageBox::information(this, "Giftia 工具箱", text); }
    void dialog(QString title, QString text) {
        QDialog d(this);
        d.setWindowTitle(title);
        d.resize(800, 520);
        auto l = col(&d, 20);
        auto area = new QPlainTextEdit(text);
        area->setReadOnly(true);
        l->addWidget(area, 1);
        auto r = row();
        l->addLayout(r);
        r->addWidget(button("复制", "copy", "", [text] { QApplication::clipboard()->setText(text); }));
        r->addStretch();
        r->addWidget(button("关闭", "check", "primary", [&] { d.accept(); }));
        d.exec();
    }
    QComboBox *choice(QString key, Options items, bool refresh = false) {
        auto c = new QComboBox;
        c->setView(new QListView);
        c->setMinimumContentsLength(4);
        c->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        c->setMaxVisibleItems(14);
        for (auto &item : items)
            c->addItem(item.second, item.first);
        c->setCurrentIndex(qMax(0, c->findData(value(key))));
        if (c->count())
            opt[key] = c->currentData().toString();
        connect(c, &QComboBox::activated, this, [=, this](int) {
            opt[key] = c->currentData().toString();
            if (key == "cpu")
                opt["followDepth"] = false;
            if (key == "mode") {
                opt["op"] = "encode";
                if (value("mode") == "bili" || value("mode") == "nvBili")
                    opt["size"] = "1080";
                else if (value("mode") == "uhd" || value("mode") == "nvFast" || value("size") == "1080")
                    opt["size"] = "source";
            }
            if (refresh)
                redraw();
            else
                updateFooter();
        });
        return c;
    }
    QSpinBox *integer(QString k, int lo, int hi, QString unit = "") {
        auto c = new QSpinBox;
        c->setRange(lo, hi);
        c->setValue(opt[k].toInt());
        c->setSuffix(unit);
        c->setButtonSymbols(QAbstractSpinBox::NoButtons);
        connect(c, &QSpinBox::valueChanged, this, [=, this](int v) {
            opt[k] = v;
            updateFooter();
        });
        return c;
    }
    QDoubleSpinBox *decimal(QString k, double max, int decimals) {
        auto c = new QDoubleSpinBox;
        c->setDecimals(decimals);
        c->setRange(0, max);
        c->setSingleStep(0.1);
        c->setButtonSymbols(QAbstractSpinBox::NoButtons);
        c->setValue(opt[k].toDouble());
        connect(c, &QDoubleSpinBox::valueChanged, this, [=, this](double v) {
            opt[k] = v;
            updateFooter();
        });
        return c;
    }
    QLineEdit *line(QString k, QString placeholder) {
        auto c = new QLineEdit(value(k));
        c->setPlaceholderText(placeholder);
        c->setClearButtonEnabled(true);
        connect(c, &QLineEdit::textChanged, this, [=, this](QString v) { opt[k] = v; });
        return c;
    }
    QWidget *browse(QString key, QString placeholder, QString extensions = "") {
        auto box = panel();
        auto l = row(box, 0, 6);
        auto edit = line(key, placeholder);
        l->addWidget(edit, 1);
        if (key == "out")
            out = edit;
        l->addWidget(button("", "folder-open", "", [=, this] {
            auto s = extensions.isEmpty()
                         ? QFileDialog::getExistingDirectory(this, "输出目录", edit->text())
                         : QFileDialog::getOpenFileName(this, "选择文件", edit->text(), extensions);
            if (!s.isEmpty())
                edit->setText(native(s));
        }));
        return box;
    }
    QPlainTextEdit *multi(QString key, QString hint, int h) {
        auto e = new QPlainTextEdit(value(key));
        e->setPlaceholderText(hint);
        e->setFixedHeight(h);
        connect(e, &QPlainTextEdit::textChanged, this, [=, this] { opt[key] = e->toPlainText(); });
        return e;
    }
    QCheckBox *check(QString k, QString text, bool fallback = false) {
        auto c = new QCheckBox(text);
        c->setChecked(opt[k].toBool(fallback));
        connect(c, &QCheckBox::toggled, this, [=, this](bool b) { opt[k] = b; });
        return c;
    }
    void changeMode(QString mode) {
        opt["op"] = "encode";
        opt["mode"] = mode;
        if (mode == "bili" || mode == "nvBili")
            opt["size"] = "1080";
        if (mode == "uhd" || mode == "nvFast") {
            opt["fps"] = "source";
            opt["size"] = "source";
        }
        showPage(0);
    }
    void showPage(int page) {
        current = page;
        if (page == 0)
            opt["op"] = "encode";
        for (int i = 0; i < nav.size(); i++)
            nav[i]->setChecked(i == page);
        redraw();
    }
    void video(QVBoxLayout *l) {
        QString mode = value("mode");
        bool gpu = mode.startsWith("nv"), hevc = mode == "x265", bili = mode == "bili" || mode == "nvBili";
        auto h = row();
        h->addWidget(label("编码引擎", "h2"));
        h->addStretch();
        h->addWidget(label(gpu ? "NVIDIA  ·  H.264" : hevc ? "CPU  ·  HEVC" : "CPU  ·  H.264", "badge"));
        l->addLayout(h);
        auto cpu = button("  x264  /  CPU", "cpu", "frame",
                          [this] { changeMode(value("mode") == "nvBili" ? "bili" : "crf"); });
        auto nvbtn = button("  NVEnc  /  显卡", "monitor", "frame",
                            [this] { changeMode(value("mode") == "bili" ? "nvBili" : "nv7000"); });
        cpu->setCheckable(true);
        cpu->setChecked(!gpu);
        nvbtn->setCheckable(true);
        nvbtn->setChecked(gpu);
        if (hevc)
            cpu->setText("  x265  /  CPU");
        l->addWidget(pairOf(cpu, nvbtn));
        Options modes =
            gpu ? Options{{"nv7000", "最高质量  ·  7,000 kbps"},
                          {"nv10000", "最高质量  ·  10,000 kbps"},
                          {"nvBili", "B 站大会员  ·  1080p / 6,000"},
                          {"nvFast", "4K 极速  ·  高码率直转"}}
                : Options{{"crf", "原版默认  ·  CRF 恒定质量"},     {"abr", "目标码率  ·  两遍压制"},
                          {"bili", "B 站大会员  ·  1080p / 6,000"}, {"uhd", "4K 高画质  ·  CRF 18"},
                          {"custom", "自定义  ·  小丸参数包"},      {"x265", "x265  ·  HEVC / CRF"}};
        auto presets = field("压制预设", choice("mode", modes, true));
        if (gpu) {
            auto dec = choice("nvDecode", {{"auto", "自动选择"}, {"hw", "NVDEC 硬解"}, {"sw", "软件解码"}});
            dec->setEnabled(value("avs") == "off" && value("source") != "pipe" && !isScript(selected()));
            l->addWidget(pairOf(presets, field("输入解码", dec), 3, 2));
        } else {
            Options binaries;
            for (QString file : binariesFor(hevc ? "x265" : "x264")) {
                QString name = QFileInfo(file).completeBaseName();
                name.remove("[gcc]")
                    .remove("x264_")
                    .remove("x265_")
                    .replace("bit", " bit")
                    .replace("-", "  /  ");
                if (file == "x264_64-8bit.exe")
                    name += "  ·  推荐";
                if (file.startsWith("x265-"))
                    name = "32  /  8 bit";
                binaries.append(
                    {file, file.startsWith("x264_Patman")
                               ? "Patman x64  ·  " + QString(file.contains("10bit") ? "10-bit" : "8-bit")
                               : "x" + name});
            }
            auto exe = choice(hevc ? "hevc" : "cpu", binaries, true);
            exe->setToolTip(exe->currentData().toString());
            l->addWidget(pairOf(presets, field("编码器版本", exe), 3, 2));
        }
        if (gpu) {
            auto options =
                button("  NVEncC 全部功能  ·  滤镜、编码、硬件查询", "sliders-horizontal", "soft", [this] {
                    if (nvPanel(this, opt))
                        redraw();
                });
            l->addWidget(options);
            if (opt["rawNv"].toBool()) {
                l->addWidget(label("已启用原生模式。预设、音频和外部封装交由 NVEncC 参数控制。", "tip"));
                l->addWidget(
                    field("NVEncC 参数",
                          multi("gpuExtra", "例如 --codec hevc --preset P7 --vbr 12000 --audio-copy", 130)));
                return;
            }
        }
        if (mode == "crf" || hevc) {
            auto q = decimal("crf", 51, 1);
            q->setFixedWidth(73);
            auto s = new QSlider(Qt::Horizontal);
            s->setRange(0, 510);
            s->setValue(qRound(q->value() * 10));
            connect(s, &QSlider::valueChanged, q, [q](int n) { q->setValue(n / 10.); });
            connect(q, &QDoubleSpinBox::valueChanged, s, [s](double n) { s->setValue(qRound(n * 10)); });
            auto box = panel();
            auto r = row(box, 0, 14);
            r->addWidget(label("高画质", "muted"));
            r->addWidget(s, 1);
            r->addWidget(label("小体积", "muted"));
            r->addWidget(q);
            l->addWidget(field("质量系数  CRF", box));
        } else if (mode == "abr")
            l->addWidget(field("目标视频码率", integer("rate", 10, 500000, " kbps")));
        else if (mode == "custom") {
            auto editor = multi("custom", "完整 x264 参数", 100);
            auto presets = presetMap();
            auto names = new QComboBox;
            names->addItem("选择原版参数包…");
            names->addItems(presets.keys());
            connect(names, &QComboBox::activated, editor, [=](int i) {
                if (i)
                    editor->setPlainText(presets[names->currentText()]);
            });
            l->addWidget(names);
            l->addWidget(editor);
        } else if (mode == "nvFast") {
            auto rate = integer("nvRate", 0, 600000, " kbps");
            rate->setSpecialValueText("自动  ·  ≤ 30 fps 用 50 Mbps，其余 80 Mbps");
            l->addWidget(field("高速直转  ·  P1 / VBR", rate));
            l->addWidget(label("直读时优先 NVDEC。启用 AVS、缩放或字幕后改走帧管道。", "tip"));
        } else if (mode == "uhd")
            l->addWidget(label("4K 参数  ·  CRF 18  ·  Film  ·  qcomp 0.6  ·  AQ 2 / 0.8", "tip"));
        if (bili) {
            l->addWidget(
                label("6,000 kbps  ·  默认 1080p，≤ 60 fps 跟随源帧率。横竖屏自动适配，等比缩放补边。", "tip"));
            l->addWidget(check("cap", "高于 60 fps 时转为 60 fps（推荐）", true));
        } else if (gpu && mode != "nvFast")
            l->addWidget(label("P7  ·  HQ  ·  全分辨率双遍  ·  前瞻 32 帧  ·  空间与时间 AQ", "tip"));
        {
            auto size = choice("size",
                               {{"source", "保持源分辨率"},
                                {"720", "720p  ·  等比补边"},
                                {"1080", "1080p  ·  等比补边"},
                                {"2160", "4K  ·  等比补边"},
                                {"custom", "自定义宽高"}},
                               true);

            auto fps = choice("fps", {{"source", "跟随源帧率"},
                                      {"24000/1001", "23.976 fps"},
                                      {"24", "24 fps"},
                                      {"25", "25 fps"},
                                      {"30000/1001", "29.97 fps"},
                                      {"30", "30 fps"},
                                      {"50", "50 fps"},
                                      {"60000/1001", "59.94 fps"},
                                      {"60", "60 fps"}});
            if (bili) {
                fps->setCurrentIndex(0);
                fps->setEnabled(false);
            }
            l->addWidget(pairOf(field("分辨率  ·  推荐保留原尺寸", size), field("输出帧率", fps)));
            if (value("size") == "custom")
                l->addWidget(pairOf(field("宽度", integer("w", 0, 16384, " px")),
                                    field("高度", integer("h", 0, 16384, " px"))));
        }
        l->addWidget(rule());
        if (!gpu && !hevc) {
            auto follow = check("followDepth", "跟随源位深  ·  10-bit 自动切换 x64 10-bit", true);
            l->addWidget(follow);
            connect(follow, &QCheckBox::clicked, this, [this] {
                resolveInput(opt, selected());
                redraw();
            });
            if (opt["depth"].toInt() == 10 && value("avs") != "off" && value("avsSource", "plus") != "plus")
                l->addWidget(label("原版 32 位 AVS 链路只输出 8-bit 画面。", "tip"));
        }
        inputOptions(l);
        if (!gpu) {
            auto controls = row();
            l->addLayout(controls);
            auto c = new QComboBox;
            c->setMinimumWidth(116);
            c->setView(new QListView);
            c->addItem("自动推荐");
            for (int n = 1; n <= 32; n++)
                c->addItem(num(n) + " 个任务");
            c->setCurrentIndex(opt["parallel"].toInt());
            connect(c, &QComboBox::activated, this, [this](int n) { opt["parallel"] = n; });
            controls->addWidget(label("CPU 并行", "label"));
            controls->addWidget(c, 1);
            controls->addWidget(button(" 分离窗口", "external-link", "", [this] { detach(); }));
            auto model = processor.model.section(" Processor", 0, 0).section(" CPU", 0, 0);
            auto modelLabel = label(fontMetrics().elidedText(model, Qt::ElideRight, 235) + "   ·   " +
                                        num(processor.cores) + " 核 / " + num(processor.logical) + " 线程",
                                    "muted");
            modelLabel->setToolTip(processor.model);
            l->addWidget(modelLabel);
            l->addWidget(label(value("avs") == "pr"
                                   ? "PR 实时帧服务  ·  每次运行一个任务"
                                   : "推荐  1080p × " + num(processor.recommend(false, hevc)) + "   /   4K × " +
                                         num(processor.recommend(true, hevc)) + "     ·     自动按可用内存调整",
                               "accent"));
        }
        auto adv =
            button(opt["advanced"].toBool() ? "收起高级设置" : "高级设置",
                   opt["advanced"].toBool() ? "chevron-up" : "chevron-down", "flat", [this] {
                       opt["advanced"] = !opt["advanced"].toBool();
                       redraw();
                       if (opt["advanced"].toBool())
                           QTimer::singleShot(20, this, [this] { scroll->verticalScrollBar()->setValue(300); });
                   });
        auto line = row();
        line->addWidget(adv);
        line->addStretch();
        line->addWidget(label(value("avs") == "off" ? "直接输入" : "AVS 已启用", "muted"));
        l->addLayout(line);
        if (opt["advanced"].toBool()) {
            if (gpu) {
                auto quick = choice("nvQuick", {{"", "选择常用滤镜…"},
                                                {"--vpp-unsharp", "锐化  ·  Unsharp"},
                                                {"--vpp-deband", "去色带  ·  Deband"},
                                                {"--vpp-denoise-dct", "DCT 降噪"},
                                                {"--vpp-nvvfx-denoise", "NVIDIA 视频降噪"},
                                                {"--vpp-fruc", "NVIDIA 光流补帧"},
                                                {"--vpp-ngx-truehdr", "NVIDIA TrueHDR"},
                                                {"--vmaf", "VMAF 画质评估"}});
                auto q = panel();
                auto r = row(q);
                r->addWidget(quick, 1);
                r->addWidget(button("加入", "plus", "soft", [this] {
                    auto k = value("nvQuick");
                    if (!k.isEmpty() && !value("gpuExtra").contains(k))
                        opt["gpuExtra"] = (value("gpuExtra") + " " + k).trimmed();
                    redraw();
                    QTimer::singleShot(30, this, [this] {
                        scroll->verticalScrollBar()->setValue(scroll->verticalScrollBar()->maximum());
                    });
                }));
                l->addWidget(q);
            }
            l->addWidget(field("输入方式", choice("source", {{"auto", "自动"},
                                                             {"pipe", "FFmpeg  ·  Y4M 管道"},
                                                             {"lavf", "x264  ·  lavf"},
                                                             {"ffms", "x264  ·  FFMS"}})));
            if (!gpu && !hevc) {
                if (mode == "crf" || mode == "abr")
                    l->addWidget(field("速度预设", choice("quality", {{"slower", "原版 preset 8  ·  slower"},
                                                                      {"medium", "medium"},
                                                                      {"fast", "fast"},
                                                                      {"slow", "slow"},
                                                                      {"veryslow", "veryslow"},
                                                                      {"placebo", "placebo"}})));
                l->addWidget(field("线程数  ·  0 为自动", integer("threads", 0, 256)));
                l->addWidget(label("同时生成其他 x264 版本  ·  独立输出", "label"));
                for (auto name : binariesFor("x264"))
                    if (name != value("cpu")) {
                        auto c = new QCheckBox(name);
                        c->setChecked(opt["also"].toArray().contains(name));
                        connect(c, &QCheckBox::toggled, this, [=, this](bool on) {
                            auto list = opt["also"].toArray().toVariantList();
                            list.removeAll(name);
                            if (on)
                                list << name;
                            opt["also"] = QJsonArray::fromVariantList(list);
                        });
                        l->addWidget(c);
                    }
            }
            l->addWidget(field("进程优先级", choice("priority", {{"idle", "低"},
                                                                 {"below", "低于标准"},
                                                                 {"normal", "普通（推荐）"},
                                                                 {"above", "高于标准"},
                                                                 {"high", "高"},
                                                                 {"realtime", "实时（谨慎使用）"}})));
            l->addWidget(field("无进度超时（秒）", integer("timeout", 10, 86400, " 秒")));
            l->addWidget(field("附加编码参数", multi(gpu    ? "gpuExtra"
                                                     : hevc ? "hevcExtra"
                                                            : "extra",
                                                     "按所选编码器的参数格式输入", 74)));
        }
    }

    QComboBox *profiles = nullptr;
    void reloadProfiles(QString name = {}) {
        profiles->clear();
        profiles->addItem("我的预设");
        profiles->addItems(Presets::read().keys());
        if (!name.isEmpty())
            profiles->setCurrentText(name);
    }
    void loadProfile(QString name) {
        auto bank = Presets::read();
        if (!bank.contains(name))
            return;
        auto fields = Presets::filter(bank[name].toObject());
        if (!Presets::valid(Json{{name, fields}})) {
            message("预设格式无效。");
            return;
        }
        auto cfg = defaults();
        for (auto key : {"out", "name", "parallel", "external", "sub"})
            cfg[key] = opt[key];
        for (auto it = fields.begin(); it != fields.end(); ++it)
            cfg[it.key()] = it.value();
        opt = cfg;
        resolveInput(opt, selected());
        current = 0;
        syncFields();
        updateFooter();
        status->setText("已加载预设  ·  " + name.left(24));
    }
    void saveProfile() {
        auto name = QInputDialog::getText(this, "保存编码预设", "预设名称", QLineEdit::Normal,
                                          profiles->currentIndex() > 0 ? profiles->currentText() : QString())
                        .trimmed();
        if (name.isEmpty())
            return;
        if (name.size() > 80) {
            message("预设名称请控制在 80 个字符以内。");
            return;
        }
        auto bank = Presets::read();
        if (bank.contains(name) &&
            QMessageBox::question(this, "同名预设", "覆盖现有预设「" + name + "」？",
                                  QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return;
        bank[name] = Presets::filter(opt);
        if (!Presets::write(Presets::path(), bank)) {
            message("无法写入预设，原文件未改变。");
            return;
        }
        reloadProfiles(name);
        status->setText("已保存预设");
    }
    void exchange(bool importing, bool clipboard = false) {
        auto bank = Presets::read();
        Json incoming;
        if (importing) {
            auto files = QFileDialog::getOpenFileNames(this, "批量导入预设", {}, "Giftia 预设 (*.json)");
            if (files.isEmpty())
                return;
            for (auto path : files) {
                QFile f(path);
                if (!f.open(QFile::ReadOnly) || f.size() > 4 * 1024 * 1024) {
                    message("无法读取预设，已取消本次操作。");
                    return;
                }
                auto root = QJsonDocument::fromJson(f.readAll()).object();
                auto records = root["presets"].toObject();
                if (root["format"] != "GiftiaToolbox" || root["version"] != 1 || !Presets::valid(records)) {
                    message("格式或版本无效，未导入任何预设。");
                    return;
                }
                for (auto k : records.keys()) {
                    QString name = k;
                    int i = 2;
                    while (incoming.contains(name))
                        name = k.left(70) + " (" + num(i++) + ")";
                    incoming[name] = Presets::filter(records[k].toObject());
                }
            }
        } else
            incoming = bank;
        if (incoming.isEmpty()) {
            message("请先保存预设。");
            return;
        }
        auto selectedNames =
            Presets::choose(this, incoming, importing ? "选择要导入的预设" : "选择要分享的预设");
        if (selectedNames.isEmpty())
            return;
        Json exportData;
        for (auto name : selectedNames)
            exportData[name] = Presets::filter(incoming[name].toObject());
        if (importing) {
            int count = 0;
            for (auto name : selectedNames) {
                auto old = name;
                int i = 2;
                while (bank.contains(name))
                    name = old.left(70) + " (" + num(i++) + ")";
                if (name != old)
                    ++count;
                bank[name] = exportData[old];
            }
            QString note = "将导入 " + num(selectedNames.size()) + " 项。" +
                           (count ? "同名项自动编号，保留原预设。" : "") +
                           "预设可包含自定义编码参数，请仅使用可信文件并在运行前预览命令。";
            if (QMessageBox::question(this, "导入预设", note, QMessageBox::Yes | QMessageBox::No,
                                      QMessageBox::No) != QMessageBox::Yes)
                return;
            if (!Presets::valid(bank) || !Presets::write(Presets::path(), bank)) {
                message("导入失败，原预设未改变。");
                return;
            }
            reloadProfiles();
            status->setText("已导入 " + num(selectedNames.size()) + " 项预设");
        } else if (clipboard) {
            QApplication::clipboard()->setText(QString::fromUtf8(Presets::encode(exportData)));
            status->setText("分享内容已复制");
        } else {
            auto path =
                QFileDialog::getSaveFileName(this, "导出分享文件", "Giftia-presets.json", "JSON (*.json)");
            if (!path.isEmpty() && !Presets::write(path, exportData))
                message("导出失败。");
        }
    }
    void profileMenu() {
        QMenu menu(this);
        menu.addAction("保存当前编码预设…", this, [this] { saveProfile(); });
        menu.addAction("批量导入…", this, [this] { exchange(true); });
        menu.addAction("批量导出…", this, [this] { exchange(false); });
        menu.addAction("分享  ·  复制 JSON", this, [this] { exchange(false, true); });
        menu.addSeparator();
        menu.addAction("刷新预设列表", this, [this] { reloadProfiles(); });
        menu.exec(QCursor::pos());
    }
    bool compat = false, autoUpdate = true, updating = false;
    QString updaterText;
    QPointer<QLabel> updaterLabel;
    Args binariesFor(QString codec) {
        Args found;
        for (auto file : encoders(codec))
            if (compat ||
                file.contains("64") && !file.contains("_32") && (codec != "x265" || file.contains("_64")))
                found << file;
        return found;
    }
    void resolveInput(Json &settings, const QString &file) {
        auto r = inspector.reports.value(file);
        int depth = sourceDepth(r);
        settings["peakFps"] = readFps(r, "FrameRate_Maximum");
        settings["interlaced"] = interlaced(r);
        settings["bottom"] = bottomFirst(r);
        settings["depth"] = depth;
        if (settings["followDepth"].toBool(true))
            settings["cpu"] = depth == 10 ? "x264_64-10bit.exe" : "x264_64-8bit.exe";
        if (!settings["interlaced"].toBool())
            settings.remove("scan");
        settings["avsSource"] = QSettings().value("avsSource", "plus").toString();
        settings["classic"] = QSettings().value("classic", true).toBool();
        if (!compat) {
            if (settings["cpu"].toString().contains("_32"))
                settings["cpu"] = "x264_64-8bit.exe";
            if (settings["hevc"].toString().startsWith("x265-"))
                settings["hevc"] = "x265_64-8bit[gcc].exe";
            QJsonArray a;
            for (auto i : settings["also"].toArray())
                if (!i.toString().contains("_32"))
                    a.append(i);
            settings["also"] = a;
        }
    }
    void checkUpdate(bool manual) {
        if (updating)
            return;
        updating = true;
        updaterText = "正在检查、下载并校验…";
        if (updaterLabel)
            updaterLabel->setText(updaterText);
        auto task = new QProcess(this);
        connect(task, &QProcess::finished, this, [=, this](int code) {
            updating = false;
            updaterText = QString::fromUtf8(task->readAllStandardOutput()).trimmed();
            if (updaterText.isEmpty())
                updaterText = "更新中断，已保留当前版本。";
            if (!code)
                QSettings().setValue("ffChecked", QDateTime::currentDateTime());
            if (updaterLabel)
                updaterLabel->setText(updaterText);
            else if (manual)
                message(updaterText);
            task->deleteLater();
        });
        task->start(QCoreApplication::applicationFilePath(), {"--update-ffmpeg"});
    }
    void settingsPage(QVBoxLayout *l) {
        l->addWidget(label("编码器与兼容性", "h2"));
        auto legacy = new QCheckBox("兼容模式（32 位编码器）");
        legacy->setChecked(compat);
        l->addWidget(legacy);
        connect(legacy, &QCheckBox::clicked, this, [legacy, this](bool on) {
            if (!on) {
                compat = false;
                QSettings().setValue("compat", false);
                resolveInput(opt, selected());
                return;
            }
            QMessageBox prompt(this);
            prompt.setIcon(QMessageBox::Warning);
            prompt.setWindowTitle("启用 32 位兼容模式？");
            prompt.setText("不推荐使用 32 位编码器。此选项仅为兼容历史工作流保留。建议优先使用 64 "
                           "位编码器，默认推荐 x264 64 位 8-bit。");
            auto cancel = prompt.addButton("保持 64 位", QMessageBox::RejectRole);
            auto enable = prompt.addButton("仍然开启", QMessageBox::AcceptRole);
            prompt.setDefaultButton(cancel);
            prompt.setEscapeButton(cancel);
            prompt.exec();
            if (prompt.clickedButton() != enable) {
                legacy->setChecked(false);
                return;
            }
            compat = true;
            QSettings().setValue("compat", true);
        });
        l->addWidget(label("推荐 x264 64 位 8-bit。旧版 32 位 AVS 桥接独立可用。", "muted"));
        auto avsEnv = new QComboBox;
        avsEnv->addItems({"AviSynth+ x64（推荐）", "原版 32 位 · L-SMASH", "原版 32 位 · FFMS2"});
        avsEnv->setCurrentIndex(qMax(0, int(Args{"plus", "lw", "ffms"}.indexOf(value("avsSource")))));
        auto classic = check("classic", "旧版 x264 使用 avs4x26x", true);
        classic->setEnabled(avsEnv->currentIndex() > 0);
        connect(avsEnv, &QComboBox::activated, this, [this, classic](int i) {
            opt["avsSource"] = Args{"plus", "lw", "ffms"}[i];
            classic->setEnabled(i > 0);
            QSettings().setValue("avsSource", opt["avsSource"].toString());
        });
        connect(classic, &QCheckBox::clicked, this, [](bool v) { QSettings().setValue("classic", v); });
        l->addWidget(pairOf(field("AVS 兼容环境", avsEnv), field("原版桥接", classic)));
        l->addWidget(rule());
        l->addWidget(label("预设与默认参数", "h2"));
        auto presets = row();
        l->addLayout(presets);
        presets->addWidget(button("保存当前", "save", "soft", [this] { saveProfile(); }));
        presets->addWidget(button("导入", "file-input", "", [this] { exchange(true); }));
        presets->addWidget(button("导出", "folder-output", "", [this] { exchange(false); }));
        presets->addWidget(button("分享", "copy", "", [this] { exchange(false, true); }));
        l->addWidget(button("恢复小丸默认压制参数", "rotate-ccw", "flat", [this] { reset->click(); }), 0,
                     Qt::AlignLeft);
        l->addWidget(rule());
        l->addWidget(label("FFmpeg 自动更新", "h2"));
        auto automatic = new QCheckBox("每周检查并安装 Gyan 最新稳定完整版");
        automatic->setChecked(autoUpdate);
        l->addWidget(automatic);
        connect(automatic, &QCheckBox::clicked, this, [this](bool on) {
            autoUpdate = on;
            QSettings().setValue("autoUpdate", on);
        });
        auto currentVersion = QFileInfo(ff()).absolutePath() == home() ? QString("本地基线版本")
                                                                       : QFileInfo(ff()).dir().dirName();
        l->addWidget(label("当前运行  ·  " + currentVersion + "    /    更新在下次启动时生效", "muted"));
        updaterLabel = label(updaterText.isEmpty() ? "仅更新 Giftia 的 FFmpeg 和 FFprobe。保留原版 AVS 工具。"
                                                   : updaterText,
                             "tip");
        l->addWidget(updaterLabel);
        auto r = row();
        l->addLayout(r);
        r->addWidget(button("立即更新", "refresh-cw", "", [this] { checkUpdate(true); }));
        r->addWidget(button("恢复基线", "rotate-ccw", "", [this, automatic] {
            if (updating) {
                message("更新进行中，请等待完成。");
                return;
            }
            try {
                QDir().mkpath(home() + "/runtime");
                FFUpdate::activate("");
                automatic->setChecked(false);
                autoUpdate = false;
                QSettings().setValue("autoUpdate", false);
                updaterText = "下次启动使用本地基线版本，已关闭自动更新。";
                updaterLabel->setText(updaterText);
            } catch (QString e) {
                message(e);
            }
        }));
        r->addStretch();
    }
    void inputOptions(QVBoxLayout *l) {
        auto r = inspector.reports.value(selected());
        if (interlaced(r) || syncRisk(r) || r["note"].toString().contains("HDR"))
            l->addWidget(label(r["note"].toString(), "tip"));
        if (interlaced(r)) {
            l->addWidget(field(
                "隔行扫描  ·  " + QString(bottomFirst(r) ? "下场优先 BFF" : "上场优先 TFF"),
                choice("scan", {{"deint", "转为逐行（推荐） ·  BWDIF"}, {"keep", "保留隔行  ·  CRT / x264"}})));
        }
        if (value("avs") == "pr" || isScript(selected()) || value("avs") == "paste")
            return;
        auto c = check("preCfr", "先用 FFmpeg 转为恒定帧率（CFR）");
        l->addWidget(c);
        connect(c, &QCheckBox::clicked, this, [this] { redraw(); });
        if (opt["preCfr"].toBool()) {
            l->addWidget(
                field("CFR 中间文件  ·  CRF 0 / placebo", choice("cfrRate", {{"auto", "自动匹配常用帧率"},
                                                                             {"24000/1001", "23.976"},
                                                                             {"24", "24"},
                                                                             {"25", "25"},
                                                                             {"30000/1001", "29.97"},
                                                                             {"30", "30"},
                                                                             {"50", "50"},
                                                                             {"60000/1001", "59.94"},
                                                                             {"60", "60"},
                                                                             {"120", "120"}})));
            l->addWidget(label("先生成无损临时文件，占用较多磁盘和时间。", "muted"));
        }
    }
    Inspector inspector;
    bool rawInfo = false;
    QPointer<QLabel> mediaHint;
    QString mediaSummary(QString file) {
        auto d = inspector.reports.value(file);
        if (d.isEmpty())
            return "正在分析色彩与帧率…";
        auto mode = d["FrameRate_Mode"].toString();
        auto color = d["color_space"].toString(d["matrix_coefficients"].toString("矩阵未标记"));
        auto tr = d["color_transfer"].toString();
        if (tr == "smpte2084" || tr == "arib-std-b67")
            color += " · HDR";
        auto space = d["ColorSpace"].toString();
        return (space.isEmpty() ? QString() : space + " " + num(sourceDepth(d)) + "-bit  ·  ") + color +
               (interlaced(d) ? " · 隔行" : "") + (syncRisk(d) ? " · 同步风险" : "") + "  ·  " +
               (mode == "CFR"   ? "恒定帧率 CFR"
                : mode == "VFR" ? "可变帧率 VFR"
                                : "帧率模式未知");
    }
    void infoPage(QVBoxLayout *l) {
        auto file = selected();
        auto header = row();
        l->addLayout(header);
        header->addWidget(label("MediaInfo", "h2"));
        header->addStretch();
        auto group = panel("segment");
        auto modes = row(group, 3, 2);
        header->addWidget(group);
        for (bool raw : {false, true}) {
            auto b = button(raw ? "原始模式" : "整理视图", "", "seg", [this, raw] {
                rawInfo = raw;
                redraw();
            });
            b->setCheckable(true);
            b->setChecked(raw == rawInfo);
            modes->addWidget(b);
        }
        if (file.isEmpty()) {
            l->addWidget(label("添加素材后，在这里查看视频、音轨与色彩信息。", "tip"));
            return;
        }
        inspector.enqueue(file);
        if (!inspector.reports.contains(file)) {
            l->addWidget(label("正在读取媒体信息…", "muted"));
            return;
        }
        auto d = inspector.reports.value(file);
        if (rawInfo) {
            QString raw = d["raw"].toString();
            auto box = new QPlainTextEdit;
            box->setReadOnly(true);
            box->setLineWrapMode(QPlainTextEdit::NoWrap);
            box->setPlainText(
                raw.isEmpty() ? "没有原始报告。请检查小丸工具目录下的 x64/MediaInfo.dll 和素材格式。" : raw);
            box->setMinimumHeight(355);
            l->addWidget(box, 1);
            auto b = button("复制原始报告", "copy", "", [raw] { QApplication::clipboard()->setText(raw); });
            b->setEnabled(!raw.isEmpty());
            l->addWidget(b, 0, Qt::AlignRight);
            return;
        }
        if (!d["note"].toString().isEmpty())
            l->addWidget(label(d["note"].toString(), "tip"));
        auto text = [&](QString k, QString alt = "") {
            auto t = d.value(k).toString();
            if (t.isEmpty())
                t = d.value(alt).toString();
            return t.isEmpty() ? QString("未标记") : t;
        };
        auto groupTitle = [&](QString name) {
            auto h = row();
            l->addLayout(h);
            h->addWidget(label(name, "accent"));
            h->addWidget(rule(), 1);
        };
        auto cell = [](QString title, QString value) {
            auto box = panel();
            auto r = col(box, 0, 3);
            r->addWidget(label(title, "muted"));
            auto result = label(value);
            result->setWordWrap(true);
            result->setTextInteractionFlags(Qt::TextSelectableByMouse);
            r->addWidget(result);
            return box;
        };
        auto pair = [&](QString k, QString v, QString k2, QString v2) {
            l->addWidget(pairOf(cell(k, v), cell(k2, v2)));
        };
        groupTitle("文件与封装");
        auto filename = label(fontMetrics().elidedText(QFileInfo(file).fileName(), Qt::ElideMiddle, 390));
        filename->setToolTip(native(file));
        l->addWidget(filename);
        pair("封装 / 大小", text("Format") + "  ·  " + fileSize(file), "时长 / 总码率",
             text("Duration/String") + "  ·  " + text("OverallBitRate/String"));
        if (d.contains("Width") || d.contains("width")) {
            groupTitle("视频");
            pair("画面尺寸", text("Width", "width") + " × " + text("Height", "height"), "编码 / 档次",
                 text("codec_name").toUpper() + "  ·  " + text("profile", "Format_Profile"));
            auto fm = d["FrameRate_Mode"].toString();
            pair("帧率模式",
                 fm == "CFR"   ? "CFR  ·  恒定"
                 : fm == "VFR" ? "VFR  ·  可变"
                               : "未知",
                 "平均帧率", text("FrameRate", "avg_frame_rate") + " fps");
            if (fm == "VFR")
                pair("最低帧率", text("FrameRate_Minimum"), "最高帧率", text("FrameRate_Maximum"));
            pair("视频码率", text("BitRate/String"), "扫描方式", text("ScanType", "field_order"));
            groupTitle("色彩");
            pair("色彩空间 / 采样", text("ColorSpace") + "  ·  " + text("ChromaSubsampling"), "像素格式 / 位深",
                 text("pix_fmt") + "  ·  " + text("BitDepth") + " bit");
            pair("色彩原色", text("color_primaries", "colour_primaries"), "转换特性",
                 text("color_transfer", "transfer_characteristics"));
            auto range = text("color_range", "colour_range");
            pair("矩阵系数", text("color_space", "matrix_coefficients"), "量化范围",
                 range == "tv"   ? "有限范围  ·  TV"
                 : range == "pc" ? "完整范围  ·  PC"
                                 : range);
        }
        auto tracks = d["tracks"].toArray();
        if (!tracks.isEmpty())
            groupTitle("音频与字幕");
        for (auto track : tracks)
            l->addWidget(label(track.toString()));
    }
    void redraw() {
        if (auto prev = scroll->takeWidget())
            prev->deleteLater();
        auto page = panel("sheet");
        auto l = col(page, 0, 11);
        l->setContentsMargins(23, 18, 23, 16);
        auto title = [&](QString s) { l->addWidget(label(s, "h2")); };
        auto hint = [&](QString s) { l->addWidget(label(s, "tip")); };
        if (current == 0)
            video(l);
        if (current == 5)
            infoPage(l);
        if (current == 6)
            settingsPage(l);
        if (current == 1) {
            title("音轨设置");
            auto audio = choice("audio",
                                {{"nero", "Nero AAC  ·  原版 LC"},
                                 {"aac", "FFmpeg  ·  AAC"},
                                 {"copy", "复制原音轨"},
                                 {"none", "移除音轨"}},
                                true);
            auto rate = integer("abr", 16, 512, " kbps");
            rate->setEnabled(value("audio") != "none" && value("audio") != "copy");
            l->addWidget(pairOf(field("音频处理", audio), field("音频码率", rate), 3, 2));
            l->addWidget(field("替换音轨", browse("external", "使用源文件音轨", "音频或视频 (*.*)")));
            hint("单独导入 AVS 时，默认只压视频。脚本带声音可在 AVS 栏启用脚本音频，或在此指定外部音轨。");
            l->addWidget(rule());
            title("常用音频码率");
            auto r = row();
            l->addLayout(r);
            for (auto n : {128, 192, 256, 320})
                r->addWidget(button(num(n) + "k", "", "", [=, this] {
                    opt["abr"] = n;
                    redraw();
                }));
        }
        if (current == 2) {
            title("字幕合成");
            l->addWidget(field(
                "烧录到画面",
                choice("subMode", {{"off", "关闭"}, {"manual", "指定字幕文件"}, {"auto", "自动匹配同名字幕"}},
                       true)));
            if (value("subMode") == "manual")
                l->addWidget(
                    field("字幕文件", browse("sub", "选择 ASS、SSA 或 SRT", "字幕 (*.ass *.srt *.ssa)")));
            hint("可直接拖入字幕文件。队列按文件名依次匹配同名、.sc、.chs、.tc、.cht、.en、.jp "
                 "后缀。未匹配时跳过字幕。");
            l->addWidget(label("FFmpeg / libass  ·  支持 CPU、显卡与 AVS 输入", "muted"));
        }
        if (current == 3) {
            title("AviSynth 帧服务器");
            l->addWidget(field("输入方式", choice("avs",
                                                  {{"off", "自动  ·  直接输入 / 打开 .avs"},
                                                   {"pr", "Premiere Pro  ·  DebugMode FrameServer"},
                                                   {"bridge", "视频自动搭桥  ·  追加滤镜"},
                                                   {"paste", "原版模式  ·  粘贴完整 AVS"}},
                                                  true)));
            if (value("avs") == "pr") {
                bool found = QFileInfo::exists("C:/Windows/System32/dfsc.dll") &&
                             QFileInfo::exists(
                                 "C:/Program Files/Adobe/Common/Plug-ins/7.0/MediaCore/dfscPremiereOut.prm");
                l->addWidget(label(found ? "已检测到 DebugMode 和 Premiere 导出插件"
                                         : "尚未检测到完整的 FrameServer 安装",
                                   "accent"));
                hint("在 PR 的 SDR Rec.709 序列中导出 DebugMode FrameServer，选择 "
                     "RGB32。保持服务开启，把生成的标记 AVI 拖到左侧，全部任务结束后再停止服务。");
                l->addWidget(check("prAudio", "读取标记 AVI 中的音频（无声序列请关闭）", true));
                l->addWidget(field("附加 AVS 滤镜", multi("filter", "例如  Sharpen(0.2)", 72)));
            } else {
                l->addWidget(label(value("avsSource", "plus") == "plus" ? "AviSynth+ x64  ·  FFMS2"
                                                                        : "原版 32 位环境  ·  可在设置中更改",
                                   "muted"));
                if (value("avs") == "paste") {
                    l->addWidget(field("完整脚本  ·  {input} 为源文件，{plugins} 为旧版插件目录",
                                       multi("script", "在这里粘贴可信的 AVS 脚本", 150)));
                    l->addWidget(button("以独立脚本作为素材", "file-code", "soft", [this] {
                        setQueue(false);
                        single = userScript();
                        refreshMedia();
                    }));
                }
                if (value("avs") == "bridge") {
                    l->addWidget(field("在源滤镜和 ConvertToYV12 后追加",
                                       multi("filter", "Crop(0,0,0,0)\n# LanczosResize(1280,720)", 100)));
                    l->addWidget(button("插入原版 QTGMC 模板", "plus", "", [this] {
                        opt["filter"] = value("filter") + "\nImport(\"" +
                                        native(tool("avs/plugins/QTGMC-3.32.avsi")) +
                                        "\")\nQTGMC(preset=\"Medium\",fpsdivisor=2)";
                        redraw();
                    }));
                }
                l->addWidget(check("scriptSound", "独立 AVS 带音频时，读取脚本音轨"));
                hint("自动桥接面向 SDR Rec.709。旧插件请选择 32 位环境。外部脚本需自行返回 Rec.709 "
                     "有限范围画面，请仅使用可信脚本。");
            }
            l->addWidget(label("RGB32 → YV12  ·  BT.709  ·  Limited  ·  Y4M", "accent"));
        }
        if (current == 4) {
            title("FFmpeg 工具");
            l->addWidget(field("输出任务", choice("op",
                                                  {{"encode", "常规视频压制"},
                                                   {"remux", "无损转封装"},
                                                   {"mux", "合并视频与外部音轨"},
                                                   {"video", "仅提取视频流"},
                                                   {"audio", "音频转 AAC / M4A"},
                                                   {"mp3", "音频转 MP3"},
                                                   {"wav", "提取无损 PCM / WAV"},
                                                   {"trim", "按时间快速剪切"},
                                                   {"poster", "一图流  ·  图片配音频"},
                                                   {"black", "黑屏音频视频"},
                                                   {"gif", "生成 GIF 动图"},
                                                   {"frame", "提取 PNG 截图"}},
                                                  true)));
            auto op = value("op");
            if (op == "mux")
                l->addWidget(field("外部音轨", browse("external", "请选择音轨", "音频或视频 (*.*)")));
            if (op == "poster")
                l->addWidget(
                    field("封面图", browse("poster", "请选择图片", "图片 (*.png *.webp *.jpg *.jpeg)")));
            if (op == "trim" || op == "frame")
                l->addWidget(field("开始位置（秒）", decimal("start", 1e7, 3)));
            if (op == "trim")
                l->addWidget(field("结束位置（秒）", decimal("end", 1e7, 3)));
            if (Args{"audio", "mp3", "black", "poster"}.contains(op))
                l->addWidget(field("音频码率", integer("abr", 16, 512, " kbps")));
            hint(
                "独立工具使用左侧素材和输出目录，可批量处理。快速剪切按关键帧定位。切回「视频」恢复常规压制。");
        }
        l->addStretch();
        scroll->setWidget(page);
        updateFooter();
    }
    Json singleOptions, commonOptions;
    QLineEdit *baseName = nullptr;
    static constexpr int SettingsRole = Qt::UserRole + 2;
    void storeRow(QListWidgetItem *item) {
        if (!item || busy)
            return;
        item->setData(SettingsRole, opt);
        if (item->data(Qt::UserRole + 1).toBool())
            return;
        auto name = QFileInfo(item->data(Qt::UserRole).toString()).fileName();
        QString mode = value("mode");
        QString size = value("size") == "source"   ? "原尺寸"
                       : value("size") == "custom" ? num(opt["w"].toInt()) + "×" + num(opt["h"].toInt())
                                                   : value("size") + "p";
        QString detail = mode == "crf"           ? "x264  ·  CRF " + QString::number(opt["crf"].toDouble())
                         : mode == "abr"         ? "x264  ·  " + num(opt["rate"].toInt()) + "k"
                         : mode == "uhd"         ? "x264  ·  CRF 18"
                         : mode == "nvFast"      ? "NVEnc 极速"
                         : mode == "bili"        ? "B 站 6000"
                         : mode == "nvBili"      ? "NVEnc 6000"
                         : mode.startsWith("nv") ? "NVEnc " + mode.mid(2)
                                                 : mode;
        if (value("op") != "encode")
            detail = "FFmpeg  ·  " + value("op");
        item->setText(name + "\n" + detail + "    /    " + size);
    }
    void syncFields() {
        out->setText(value("out"));
        baseName->setText(value("name"));
        format->setCurrentIndex(format->findData(value("container")));
        resolveInput(opt, selected());
        if (value("op") != "encode" && current < 5)
            current = 4;
        for (int i = 0; i < nav.size(); i++)
            nav[i]->setChecked(i == current);
        redraw();
    }
    void useRow(QListWidgetItem *item) {
        if (!item || busy)
            return;
        int workers = opt["parallel"].toInt();
        profiles->setCurrentIndex(0);
        opt = item->data(SettingsRole).toJsonObject();
        opt["parallel"] = workers;
        syncFields();
    }
    void applyOptions(bool sizeOnly) {
        if (!list->currentItem())
            return;
        storeRow(list->currentItem());
        Json batch = opt;
        if (sizeOnly) {
            QDialog d(this);
            d.setWindowTitle("批量分辨率");
            d.resize(425, 220);
            auto l = col(&d, 20);
            l->addWidget(
                label("建议保留各自的源分辨率。选择固定尺寸将等比缩放并补边，包含 B 站与 4K 预设。", "tip"));
            QComboBox *sizes = new QComboBox;
            sizes->addItems({"保留各自原分辨率（推荐）", "720p  ·  1280 × 720", "1080p  ·  1920 × 1080",
                             "4K  ·  3840 × 2160", "自定义宽高"});
            l->addWidget(sizes);
            auto x = new QSpinBox, y = new QSpinBox;
            for (auto c : {x, y}) {
                c->setRange(2, 16384);
                c->setSingleStep(2);
            }
            x->setValue(1920);
            y->setValue(1080);
            auto dims = pairOf(x, y);
            l->addWidget(dims);
            dims->hide();
            connect(sizes, &QComboBox::currentIndexChanged, dims, [dims](int i) { dims->setVisible(i == 4); });
            auto r = row();
            l->addLayout(r);
            r->addStretch();
            r->addWidget(button("取消", "", "", [&] { d.reject(); }));
            r->addWidget(button("应用到全部", "check", "primary", [&] { d.accept(); }));
            if (!d.exec())
                return;
            if ((x->value() % 2 || y->value() % 2) && sizes->currentIndex() == 4) {
                message("宽高必须为偶数，未修改队列。");
                return;
            }
            batch["size"] = Args{"source", "720", "1080", "2160", "custom"}[sizes->currentIndex()];
            batch["w"] = x->value();
            batch["h"] = y->value();
        } else if (QMessageBox::question(this, "覆盖队列参数",
                                         "将当前设置用于全部未完成任务？保留各自的文件名。") !=
                   QMessageBox::Yes)
            return;
        auto assign = [&](Json previous) {
            if (sizeOnly) {
                for (auto k : {"size", "w", "h"})
                    previous[k] = batch[k];
                return previous;
            }
            auto result = batch;
            result["name"] = previous["name"];
            return result;
        };
        commonOptions = assign(commonOptions);
        for (int i = 0; i < list->count(); ++i) {
            auto item = list->item(i);
            if (item->data(Qt::UserRole + 1).toBool())
                continue;
            opt = assign(item->data(SettingsRole).toJsonObject());
            storeRow(item);
        }
        opt["parallel"] = batch["parallel"];
        useRow(list->currentItem());
        status->setText(sizeOnly ? "已统一分辨率设置" : "已应用通用参数");
    }
    void setQueue(bool yes) {
        if (yes && queue) {
            storeRow(list->currentItem());
            return;
        }
        if (queue && !yes) {
            storeRow(list->currentItem());
            int workers = opt["parallel"].toInt();
            if (!singleOptions.isEmpty())
                opt = singleOptions;
            opt["parallel"] = workers;
        } else if (!queue && yes) {
            singleOptions = opt;
            if (commonOptions.isEmpty())
                commonOptions = opt;
        }
        queue = yes;
        one->setChecked(!yes);
        many->setChecked(yes);
        if (yes && !list->count() && !single.isEmpty())
            append(single);
        if (yes && !one->isChecked() && list->currentItem())
            useRow(list->currentItem());
        else if (!yes && !singleOptions.isEmpty())
            syncFields();
        refreshMedia();
        updateFooter();
    }
    void append(QString path) {
        inspector.enqueue(path);
        auto item = new QListWidgetItem(icon("file-video", "#4d66e2"), QFileInfo(path).fileName());
        Json settings = list->count() ? commonOptions : opt;
        if (suffix(path) == "avi") {
            QFile f(path);
            if (f.open(QFile::ReadOnly) && f.read(16384).toUpper().contains("DFSC"))
                settings["avs"] = "pr";
        }
        item->setData(Qt::UserRole, path);
        item->setToolTip(native(path));
        auto old = opt;
        opt = settings;
        storeRow(item);
        opt = old;
        list->addItem(item);
        if (list->count() == 1)
            list->setCurrentRow(0);
    }
    void addMedia(Args files) {
        if (busy || files.isEmpty())
            return;
        Args inputs;
        for (auto s : files) {
            if (Args{"ass", "ssa", "srt"}.contains(suffix(s))) {
                opt["sub"] = native(s);
                opt["subMode"] = "manual";
                showPage(2);
            } else if (QFileInfo(s).isFile())
                inputs << QFileInfo(s).absoluteFilePath();
            else if (QFileInfo(s).isDir()) {
                QDir dir(s);
                for (auto name : dir.entryList(
                         {"*.mp4", "*.mkv", "*.mov", "*.avi", "*.webm", "*.flv", "*.m4v", "*.ts", "*.avs"},
                         QDir::Files))
                    inputs << dir.absoluteFilePath(name);
            }
        }
        if (inputs.isEmpty())
            return;
        if (inputs.size() > 1 && !queue) {
            singleOptions = opt;
            commonOptions = opt;
            queue = true;
            one->setChecked(false);
            many->setChecked(true);
        }
        int duplicates = 0;
        for (auto path : inputs) {
            if (queue) {
                bool dup = false;
                for (int i = 0; i < list->count(); ++i)
                    if (QFileInfo(list->item(i)->data(Qt::UserRole).toString()) == QFileInfo(path)) {
                        dup = true;
                        break;
                    }
                if (dup) {
                    ++duplicates;
                    continue;
                }
            }
            if (queue)
                append(path);
            else
                single = path;
        }
        if (duplicates)
            message("已跳过 " + num(duplicates) + " 个重复文件。");
        if (current == 5)
            redraw();
        if (!queue && inputs.size() == 1 && suffix(inputs[0]) == "avi") {
            QFile avi(inputs[0]);
            if (avi.open(QFile::ReadOnly) && avi.read(16384).toUpper().contains("DFSC")) {
                opt["avs"] = "pr";
                showPage(3);
            }
        }
        refreshMedia();
        updateFooter();
    }
    void pick() {
        addMedia(QFileDialog::getOpenFileNames(
            this, "添加素材", {},
            "媒体文件 (*.mp4 *.mkv *.mov *.webm *.avi *.mxf *.ts *.m2ts *.avs *.flv *.mpg *.mpeg *.m4v *.wmv "
            "*.vob *.wav *.flac *.mp3 *.m4a *.aac *.ogg *.opus *.ass *.ssa *.srt);;全部文件 (*.*)"));
    }
    void refreshMedia() {
        int token = ++generation;
        meta = {};
        mediaTitle->setText(queue ? "任务队列" : "输入素材");
        add->setText(queue ? " 添加文件" : single.isEmpty() ? " 打开文件" : " 更换文件");
        count->setText(num(list->count()));
        count->setVisible(queue);
        mediaBox->removeWidget(list);
        list->hide();
        while (auto i = mediaBox->takeAt(0)) {
            if (auto w = i->widget()) {
                w->hide();
                w->deleteLater();
            }
            delete i;
        }
        if (queue && list->count()) {
            mediaBox->addWidget(list, 1);
            list->show();
            auto tools = panel();
            auto r = row(tools, 0, 4);
            mediaBox->addWidget(tools);
            auto move = [this](int d) {
                int i = list->currentRow();
                if (i >= 0 && i + d >= 0 && i + d < list->count()) {
                    list->insertItem(i + d, list->takeItem(i));
                    list->setCurrentRow(i + d);
                }
            };
            r->addWidget(button("", "arrow-up", "flat", [move] { move(-1); }));
            r->addWidget(button("", "arrow-down", "flat", [move] { move(1); }));
            r->addWidget(button("移除", "x", "flat", [this] {
                delete list->takeItem(list->currentRow());
                refreshMedia();
                updateFooter();
            }));
            r->addStretch();
            r->addWidget(button("清空", "trash-2", "flat", [this] {
                list->clear();
                refreshMedia();
                updateFooter();
            }));
            auto options = panel();
            auto opts = row(options, 0, 8);
            mediaBox->addWidget(options);
            opts->addWidget(button("应用到全部", "copy", "soft", [this] { applyOptions(false); }));
            opts->addWidget(button("批量分辨率", "scan", "", [this] { applyOptions(true); }));
            opts->addStretch();
            auto t = label("选中一项独立编辑，推荐保留各自的原分辨率。", "muted");
            t->setWordWrap(true);
            mediaBox->addWidget(t);
            return;
        }
        if (queue || single.isEmpty()) {
            auto drop = new DropArea([this] { pick(); });
            auto l = col(drop, 12, 7);
            l->addStretch();
            auto image = label("");
            image->setPixmap(picture("drop", {201, 115}));
            l->addWidget(image, 0, Qt::AlignCenter);
            l->addWidget(label(queue ? "拖入多个文件或文件夹" : "拖入视频或点击选择文件", "h2"), 0,
                         Qt::AlignCenter);
            l->addWidget(label("MP4、MOV、MKV、AVI、AVS 等格式", "muted"), 0, Qt::AlignCenter);
            l->addSpacing(10);
            l->addWidget(button(" 选择素材", "file-plus-2", "soft", [this] { pick(); }), 0, Qt::AlignCenter);
            l->addStretch();
            mediaBox->addWidget(drop, 1);
            return;
        }
        inspector.enqueue(single);
        resolveInput(opt, single);
        if (current == 0)
            redraw();
        auto thumb = label("正在分析素材…", "muted");
        thumb->setAlignment(Qt::AlignCenter);
        thumb->setMinimumHeight(90);
        thumb->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
        thumb->setStyleSheet("background:#141c31;color:#c6d2ec;border-radius:10px;");
        mediaBox->addWidget(thumb, 1);
        auto info = panel();
        auto c = col(info, 0, 7);
        mediaBox->addWidget(info);
        auto r = row();
        c->addLayout(r);
        auto name = label(fontMetrics().elidedText(QFileInfo(single).fileName(), Qt::ElideMiddle, 340), "h2");
        name->setToolTip(native(single));
        r->addWidget(name, 1);
        r->addWidget(button("", "x", "flat", [this] {
            single.clear();
            refreshMedia();
            if (current == 5)
                redraw();
            updateFooter();
        }));
        auto desc = label(fileSize(single), "muted");
        desc->setWordWrap(true);
        c->addWidget(desc);
        mediaHint = label(mediaSummary(single), "accent");
        mediaHint->setWordWrap(true);
        c->addWidget(mediaHint);
        auto suggest = row();
        c->addLayout(suggest);
        if (isScript(single) || value("avs") == "pr") {
            thumb->setText(isScript(single) ? "AVS   /   压制时加载脚本" : "Premiere Pro   /   AVS 帧服务器");
            return;
        }
        auto p = new QProcess(this);
        QString path = single;
        connect(p, &QProcess::finished, this, [=, this] {
            p->deleteLater();
            if (token != generation)
                return;
            meta = parseProbe(p->readAllStandardOutput());
            desc->setText(meta.summary() + "   ·   " + fileSize(path) + "   ·   " +
                          QTime(0, 0).addSecs(int(meta.seconds)).toString("HH:mm:ss"));
            if (!meta.width) {
                thumb->setText(meta.audio ? "音频素材" : "未能读取视频信息");
                return;
            }
            bool large = qMax(meta.width, meta.height) >= 3840 || qMin(meta.width, meta.height) >= 2160;
            suggest->addWidget(label("推荐", "accent"));
            if (large) {
                suggest->addWidget(button("高画质  ·  CRF 18", "cpu", "soft", [this] { changeMode("uhd"); }));
                suggest->addWidget(button("极速  ·  NVEnc", "zap", "", [this] { changeMode("nvFast"); }));
            } else
                suggest->addWidget(
                    button(meta.fps > 60.001 ? "B 站 6000  ·  转 60 fps" : "B 站 1080p  ·  6000 kbps", "video",
                           "soft", [this] {
                               opt["cap"] = true;
                               changeMode(value("mode").startsWith("nv") ? "nvBili" : "bili");
                           }));
            suggest->addStretch();
            auto pic = new QProcess(this);
            connect(pic, &QProcess::finished, this, [=, this] {
                pic->deleteLater();
                if (token != generation)
                    return;
                QPixmap px;
                if (px.loadFromData(pic->readAllStandardOutput()))
                    thumb->setPixmap(px.scaled(thumb->size() * devicePixelRatioF(), Qt::KeepAspectRatio,
                                               Qt::SmoothTransformation)
                                         .scaled(thumb->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
                else
                    thumb->setText("无预览画面");
            });
            pic->start(ff(),
                       {"-v", "error", "-ss", QString::number(qMin(meta.seconds * .15, 8.)), "-i", path,
                        "-frames:v", "1", "-vf", "scale=800:-2", "-f", "image2pipe", "-vcodec", "png", "-"});
        });
        p->start(probe(), probeArgs(path));
    }

    void updateFooter() {
        if (busy)
            return;
        if (queue)
            storeRow(list->currentItem());
        bool encode = value("op") == "encode";
        start->setText(queue ? "  开始队列" : encode ? "  开始压制" : "  执行工具");
        start->setEnabled(!selected().isEmpty());
        auto mode = value("mode");
        QString fmt = mode.startsWith("nv") ? "NVEncC" : mode == "x265" ? "x265" : "x264";
        QString detail = mode == "crf" || mode == "x265" ? "CRF " + QString::number(opt["crf"].toDouble())
                         : mode == "uhd"                 ? "CRF 18"
                         : mode == "abr"                 ? num(opt["rate"].toInt()) + " kbps"
                         : mode == "nvFast"              ? "P1 高速"
                         : mode == "custom"              ? "自定义"
                         : mode.endsWith("000")          ? mode.mid(2) + " kbps"
                                                         : "6000 kbps";
        if (mode.startsWith("nv") && opt["rawNv"].toBool())
            detail = "原生模式";
        summary->setText(encode ? fmt + "   ·   " + detail + "   ·   " + value("container").toUpper()
                                : "FFmpeg  /  " + value("op"));
        status->setText(queue              ? "队列  ·  " + num(list->count()) + " 个文件"
                        : single.isEmpty() ? "等待添加素材"
                                           : "准备就绪");
        phase->clear();
        progress->setValue(0);
    }
    void preview() {
        if (busy) {
            message("任务运行中，完成后可预览命令。");
            return;
        }
        auto file = selected();
        if (file.isEmpty()) {
            message("请先添加素材。");
            return;
        }
        QString text;
        try {
            auto media = queue ? Media() : meta;
            if ((queue || !media.width) && !isScript(file) && value("avs") != "pr") {
                Control probeControl;
                media = inspect(file, probeControl);
            }
            for (auto j : expand(file, opt))
                text += prepare(j, media, home() + "/<临时目录>").display() + "\n";
            dialog("执行命令预览  ·  " + QFileInfo(file).fileName(), text);
        } catch (QString e) {
            message(e);
        }
    }
    void lock(bool flag) {
        busy = flag;
        profiles->setEnabled(!flag);
        body->setEnabled(!flag);
        one->setEnabled(!flag);
        many->setEnabled(!flag);
        start->setVisible(!flag);
        stop->setVisible(flag);
        hold->setVisible(flag && queue);
        hold->setText("本项后暂停");
        hold->setEnabled(true);
        stop->setEnabled(true);
        if (!flag)
            updateFooter();
    }
    void execute() {
        if (busy)
            return;
        Args files;
        if (queue) {
            storeRow(list->currentItem());
            for (int i = 0; i < list->count(); ++i)
                if (!list->item(i)->data(Qt::UserRole + 1).toBool())
                    files << list->item(i)->data(Qt::UserRole).toString();
            if (files.isEmpty()) {
                message("队列已全部完成。如需重新压制，请移除后重新添加。");
                return;
            }
            for (int i = list->count() - 1; i >= 0; --i)
                if (list->item(i)->data(Qt::UserRole + 1).toBool())
                    delete list->takeItem(i);
            refreshMedia();
        } else if (!single.isEmpty())
            files << single;
        if (files.isEmpty())
            return;
        if (value("op") != "encode" && value("avs") == "pr") {
            message("帧服务器请切回视频压制。");
            return;
        }
        int risk = 0, scan = 0, waiting = 0;
        QJsonArray snapshots;
        for (int i = 0; i < files.size(); i++) {
            auto file = files[i];
            inspector.enqueue(file);
            if (!inspector.reports.contains(file))
                ++waiting;
            Json cfg = queue ? list->item(i)->data(SettingsRole).toJsonObject() : opt;
            resolveInput(cfg, file);
            if (cfg["op"] == "encode") {
                if (syncRisk(inspector.reports.value(file)) && !cfg["preCfr"].toBool())
                    ++risk;
                if (cfg["interlaced"].toBool() && cfg["scan"].toString().isEmpty())
                    ++scan;
            }
            snapshots.append(cfg);
        }
        if (waiting) {
            status->setText("另有 " + num(waiting) + " 个素材正在检查，请稍后开始");
            return;
        }
        bool realtime = false;
        for (auto item : snapshots)
            realtime |= item.toObject()["priority"] == "realtime";
        if (realtime &&
            QMessageBox::warning(this, "实时优先级", "实时优先级可能导致系统无响应。确定继续？",
                                 QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return;
        if (risk || scan) {
            QString msg;
            if (risk)
                msg += num(risk) + " 条素材帧率差超过 1 fps，可能音画不同步，建议先转 CFR。\n";
            if (scan)
                msg += num(scan) + " 条隔行素材可能出现梳齿或撕裂，建议转逐行。CRT 可保留隔行。\n";
            QMessageBox prompt(this);
            prompt.setWindowTitle("素材检查");
            prompt.setText(msg);
            auto accept = prompt.addButton("使用推荐设置", QMessageBox::AcceptRole);
            auto keep = prompt.addButton("保留原设置", QMessageBox::ActionRole);
            prompt.addButton("取消", QMessageBox::RejectRole);
            prompt.exec();
            if (prompt.clickedButton() != accept && prompt.clickedButton() != keep)
                return;
            for (int i = 0; i < files.size(); ++i) {
                auto x = snapshots[i].toObject();
                if (x["op"] != "encode")
                    continue;
                if (prompt.clickedButton() == accept && syncRisk(inspector.reports[files[i]]))
                    x["preCfr"] = true;
                if (x["interlaced"].toBool() && x["scan"].toString().isEmpty())
                    x["scan"] = prompt.clickedButton() == accept ? "deint" : "keep";
                snapshots[i] = x;
            }
        }
        if (queue)
            for (int i = 0; i < list->count(); ++i)
                list->item(i)->setText("等待   " + QFileInfo(files[i]).fileName());
        save();
        lock(true);
        control.stop = false;
        control.hold = false;
        logText.clear();
        QDir().mkpath(home() + "/log");
        logPath = home() + "/log/" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss-zzz") + "-" +
                  QUuid::createUuid().toString(QUuid::Id128).left(6) + ".txt";
        Json cfg = opt;
        auto log = logPath;
        cfg["items"] = snapshots;
        auto worker = QThread::create([this, files, cfg, log] {
            auto ui = [this](auto fn) { QMetaObject::invokeMethod(this, fn, Qt::QueuedConnection); };
            int good = 0, bad = 0, total = 0, ways = 0;
            QMutex mutex;
            QSet<int> failed;
            QHash<int, int> remaining;
            for (int i = 0; i < files.size(); ++i)
                remaining[i] = int(expand(files[i], rowOptions(cfg, i)).size());
            Dispatch hooks;
            hooks.begin = [&](int n, int count) {
                total = count;
                ways = n;
            };
            hooks.progress = [&](int i, QString stage, int percent, QString detail) {
                QMutexLocker lock(&mutex);
                int done = good + bad, parallel = ways, all = total;
                auto name = QFileInfo(files[i]).fileName();
                ui([=, this] {
                    auto state = stage + "  " + num(percent) + "%";
                    status->setText(num(parallel) + " 路   ·   " + num(done) + " / " + num(all) + "    " +
                                    state);
                    phase->setText(fontMetrics().elidedText(name, Qt::ElideMiddle, 230));
                    if (queue)
                        list->item(i)->setText(state + "    " + name);
                    progress->setValue((done * 100 + percent) / qMax(1, all));
                });
            };
            hooks.end = [&](int i, bool ok, QString result) {
                QMutexLocker lock(&mutex);
                if (ok)
                    ++good;
                else if (!control.stop) {
                    ++bad;
                    failed.insert(i);
                }
                bool final = --remaining[i] == 0, error = failed.contains(i);
                auto name = QFileInfo(files[i]).fileName();
                ui([=, this] {
                    if (ok)
                        lastOutput = result;
                    else if (!control.stop)
                        logText += name + "    " + friendlyError(result) + "\n";
                    if (queue && final) {
                        auto item = list->item(i);
                        item->setText((control.stop ? QString("已取消   ")
                                       : error      ? QString("失败   ")
                                                    : QString("完成   ")) +
                                      name);
                        item->setData(Qt::UserRole + 1, !control.stop && !error);
                    }
                });
            };
            schedule(files, cfg, control, log, hooks);
            ui([=, this] {
                if (queue && control.stop)
                    for (int k = 0; k < list->count(); ++k) {
                        auto item = list->item(k);
                        if (!item->data(Qt::UserRole + 1).toBool())
                            item->setText("待重试   " +
                                          QFileInfo(item->data(Qt::UserRole).toString()).fileName());
                    }
                lock(false);
                progress->setValue(control.stop ? 0 : 100);
                status->setText(control.stop ? "已取消，未完成任务可重试"
                                             : QString("完成 %1 项   ·   失败 %2 项").arg(good).arg(bad));
                phase->setText(bad ? "请检查输入与设置" : good ? "点击输出文件夹查看成品" : "");
                if (bad && !control.stop)
                    message(logText.left(800) + "\n失败项已退回，请调整设置后重试。");
            });
        });
        connect(worker, &QThread::finished, worker, &QObject::deleteLater);
        worker->start();
    }
    QString friendlyError(QString e) {
        auto has = [&](QString s) { return e.contains(s, Qt::CaseInsensitive); };
        if (has("timeout") || has("超时"))
            return "任务超时，已停止相关进程。请检查源文件、帧服务器或磁盘。";
        if (has("unknown option") || has("invalid argument") || has("unrecognized"))
            return "参数不兼容，请检查所选编码器与附加参数。";
        if (has("avisynth") || has("avisource"))
            return "AVS 读取失败，请检查帧服务器、脚本、插件位数和文件路径。";
        if (has("nvenc") || has("cuda"))
            return "显卡编码失败，请检查驱动、硬件能力和 NVEncC 参数。";
        if (has("space"))
            return "请检查磁盘空间。";
        return e.section('\n', 0, 0).left(175);
    }
    void detach() {
        auto w = new Studio;
        w->setAttribute(Qt::WA_DeleteOnClose);
        w->detached = true;
        w->setWindowTitle("Giftia 工具箱  ·  独立 CPU 窗口");
        w->opt = opt;
        w->format->setCurrentIndex(format->currentIndex());
        w->out->setText(value("out"));
        w->baseName->setText(value("name"));
        w->setQueue(false);
        w->single = selected();
        w->refreshMedia();
        w->showPage(0);
        w->move(pos() + QPoint(30, 30));
        w->show();
        if (queue && list->currentRow() >= 0) {
            delete list->takeItem(list->currentRow());
            refreshMedia();
            updateFooter();
        } else if (!queue) {
            single.clear();
            refreshMedia();
            updateFooter();
        }
    }
    void about() {
        QMessageBox box(this);
        box.setWindowTitle("关于 Giftia 工具箱");
        box.setTextFormat(Qt::RichText);
        box.setText("<h2>Giftia 工具箱 1.0</h2>基于小丸工具箱工作流重构的非官方更新版。<br>使用 C++ / Qt 6 "
                    "制作的编码工具 GUI。<br><br>支持 x264、rigaya NVEncC "
                    "显卡高速编码、直接烧录字幕、<br>AviSynth 帧服务器和 FFmpeg 工具。<br><br><a "
                    "href='https://github.com/ExpGiftia/GiftiaToolbox'>GitHub · ExpGiftia / GiftiaToolbox</a>");
        box.exec();
    }

  public:
    Studio() {
        QFile f(settingsPath());
        if (f.open(QFile::ReadOnly)) {
            auto stored = QJsonDocument::fromJson(f.readAll()).object();
            for (auto it = stored.begin(); it != stored.end(); ++it)
                opt[it.key()] = it.value();
        }
        setObjectName("root");
        setWindowTitle("Giftia 工具箱");
        setWindowIcon(QIcon(picture("logo", {64, 64})));
        setAcceptDrops(true);
        setMinimumSize(970, 660);
        resize(1160, 810);
        auto root = col(this, 0, 0);
        auto bar = panel("bar");
        bar->setFixedHeight(78);
        root->addWidget(bar);
        auto top = row(bar, 0, 9);
        top->setContentsMargins(25, 0, 22, 0);
        auto logo = label("");
        logo->setPixmap(picture("logo", {40, 40}));
        top->addWidget(logo);
        top->addWidget(label("Giftia 工具箱", "h1"));
        top->addStretch();
        auto segment = panel("segment");
        segment->setFixedHeight(45);
        auto modes = row(segment, 4, 3);
        top->addWidget(segment);
        one = button("  单文件", "file-video", "seg", [this] { setQueue(false); });
        many = button("  队列", "list-video", "seg", [this] { setQueue(true); });
        for (auto b : {one, many}) {
            b->setCheckable(true);
            b->setFixedWidth(114);
            modes->addWidget(b);
        }
        top->addStretch();
        profiles = new QComboBox;
        profiles->setView(new QListView);
        profiles->setFixedWidth(140);
        reloadProfiles();
        connect(profiles, &QComboBox::activated, this, [this](int i) {
            if (i > 0)
                loadProfile(profiles->currentText());
        });
        top->addWidget(profiles);
        auto saveBtn = button("", "save", "flat", [this] {
            if (!busy)
                profileMenu();
        });
        saveBtn->setToolTip("保存、导入、导出与分享预设");
        top->addWidget(saveBtn);
        auto info = button("", "circle-help", "flat", [this] { about(); });
        info->setToolTip("关于 Giftia 工具箱");
        top->addWidget(info);
        body = panel();
        root->addWidget(body, 1);
        auto mid = row(body, 20, 18);
        left = panel("card");
        right = panel("card");
        mid->addWidget(left, 47);
        mid->addWidget(right, 53);
        auto a = col(left, 21, 14);
        auto title = row();
        a->addLayout(title);
        mediaTitle = label("输入素材", "h2");
        title->addWidget(mediaTitle);
        count = label("0", "badge");
        title->addWidget(count);
        title->addStretch();
        add = button(" 添加文件", "plus", "soft", [this] { pick(); });
        title->addWidget(add);
        mediaBox = col(nullptr, 0, 11);
        a->addLayout(mediaBox, 1);
        list = new QListWidget(left);
        list->setSelectionMode(QAbstractItemView::SingleSelection);
        list->setTextElideMode(Qt::ElideMiddle);
        list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        a->addWidget(rule());
        auto output = row();
        a->addLayout(output);
        output->addWidget(label("输出设置", "h2"));
        output->addStretch();
        output->addWidget(button(" 打开目录", "folder-open", "flat", [this] {
            auto dir = value("out");
            if (dir.isEmpty())
                dir = QFileInfo(lastOutput.isEmpty() ? selected() : lastOutput).absolutePath();
            if (!dir.isEmpty() && QDir(dir).exists())
                openPath(dir);
            else
                message("输出目录尚未创建。");
        }));
        a->addWidget(field("保存位置", browse("out", "与源文件相同的目录")));
        a->addWidget(pairOf(field("文件名  ·  自动添加后缀", baseName = line("name", "沿用源文件名")),
                            field("封装格式", format = choice("container", {{"mp4", "MP4"}, {"mkv", "MKV"}})),
                            2, 1));
        auto b = col(right, 0, 0);
        b->setContentsMargins(1, 5, 1, 13);
        tabs = panel("tabs");
        b->addWidget(tabs);
        auto navrow = row(tabs, 0, 1);
        navrow->setContentsMargins(8, 0, 8, 0);
        Options pages = {{"video", "视频"},  {"audio-lines", "音频"}, {"captions", "字幕"}, {"code-xml", "AVS"},
                         {"wrench", "工具"}, {"info", "MediaInfo"},   {"settings", "设置"}};
        for (auto pair : pages) {
            int i = nav.size();
            auto tab = button(" " + pair.second, pair.first, "tab", [this, i] { showPage(i); });
            tab->setStyleSheet("padding:0 3px;");
            tab->setCheckable(true);
            nav << tab;
            if (i == 5) {
                tab->setIcon(QIcon());
                tab->setMinimumWidth(91);
            }
            navrow->addWidget(tab, i == 5 ? 0 : 1);
        }
        reset = button("", "rotate-ccw", "flat", [this] {
            auto r = QMessageBox::question(this, "恢复设置",
                                           "恢复本机小丸配置及默认输入模式？当前未保存的参数将被清除。");
            if (r == QMessageBox::Yes) {
                auto fmt = value("container");
                opt = defaults();
                opt["container"] = fmt;
                out->clear();
                baseName->clear();
                showPage(0);
                refreshMedia();
            }
        });
        reset->setToolTip("恢复小丸默认参数");
        reset->setParent(right);
        reset->hide();
        scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        b->addWidget(scroll, 1);
        auto footer = panel("bottom");
        footer->setFixedHeight(82);
        root->addWidget(footer);
        auto bottom = row(footer, 0, 14);
        bottom->setContentsMargins(25, 0, 24, 0);
        auto stats = col(nullptr, 0, 6);
        bottom->addLayout(stats, 1);
        auto r = row();
        stats->addLayout(r);
        status = label("", "label");
        phase = label("", "muted");
        r->addWidget(status);
        r->addWidget(phase, 1);
        progress = new QProgressBar;
        progress->setRange(0, 100);
        progress->setTextVisible(false);
        progress->setFixedHeight(5);
        stats->addWidget(progress);
        summary = label("", "muted");
        bottom->addWidget(summary);
        bottom->addWidget(button(" 命令预览", "terminal", "", [this] { preview(); }));
        hold = button("本项后暂停", "pause", "", [this] {
            control.hold = !control.hold;
            hold->setText(control.hold ? "继续队列" : "本项后暂停");
        });
        stop = button(" 停止", "square", "", [this] {
            control.stop = true;
            control.hold = false;
            stop->setEnabled(false);
            status->setText("正在停止…");
        });
        bottom->addWidget(hold);
        bottom->addWidget(stop);
        hold->hide();
        stop->hide();
        start = button("  开始压制", "play", "primary", [this] { execute(); });
        start->setMinimumWidth(153);
        bottom->addWidget(start);
        connect(list, &QListWidget::currentItemChanged, this, [this](auto *next, auto *prev) {
            if (!queue || busy)
                return;
            storeRow(prev);
            useRow(next);
        });
        inspector.ready = [this](QString f) {
            if (!queue && single == f && mediaHint)
                mediaHint->setText(mediaSummary(f));
            if (f == selected() && !busy) {
                resolveInput(opt, f);
                if (current == 0)
                    redraw();
            }
            for (int i = 0; i < list->count(); i++) {
                auto item = list->item(i);
                if (item->data(Qt::UserRole).toString() == f) {
                    item->setToolTip(native(f) + "\n" + mediaSummary(f) + "\n" +
                                     inspector.reports[f]["note"].toString());
                    if (syncRisk(inspector.reports[f]) || interlaced(inspector.reports[f]))
                        item->setIcon(icon("circle-alert", "#dd8417"));
                }
            }
            if (f == selected() && current == 5)
                redraw();
        };
        compat = QSettings().value("compat", false).toBool();
        autoUpdate = QSettings().value("autoUpdate", true).toBool();
        resolveInput(opt, {});
        setQueue(false);
        showPage(0);
        if (autoUpdate && QCoreApplication::applicationName() == "GiftiaToolbox" &&
            !QCoreApplication::arguments().contains("--snapshot"))
            QTimer::singleShot(2500, this, [this] {
                if (detached || !autoUpdate)
                    return;
                auto last = QSettings().value("ffChecked").toDateTime();
                if (!last.isValid() || last.daysTo(QDateTime::currentDateTime()) >= 7)
                    checkUpdate(false);
            });
    }
    void dragEnterEvent(QDragEnterEvent *e) override {
        if (!busy && e->mimeData()->hasUrls())
            e->acceptProposedAction();
    }
    void dropEvent(QDropEvent *e) override {
        Args files;
        for (auto url : e->mimeData()->urls())
            if (url.isLocalFile())
                files << url.toLocalFile();
        addMedia(files);
        e->acceptProposedAction();
    }
    void closeEvent(QCloseEvent *e) override {
        if (busy) {
            e->ignore();
            message("任务仍在运行，请先停止或等待完成。");
            return;
        }
        save();
        e->accept();
    }
    void load(Args a) { addMedia(a); }
    void snapshot(QString dir) {
        QDir().mkpath(dir);
        auto capture = [&](QString name) {
            QApplication::processEvents();
            grab().save(dir + "/" + name + ".png");
        };
        capture("main");
        changeMode("nv7000");
        capture("nv");
        showPage(3);
        capture("avs");
        setQueue(true);
        showPage(0);
        capture("queue");
        showPage(5);
        capture("info");
        rawInfo = true;
        redraw();
        capture("raw");
        showPage(6);
        capture("settings");
    }
};
} // namespace
int showStudio(QApplication &app) {
    app.setStyleSheet(QString::fromUtf8(asset("light.qss")).replace("@ASSET", home() + "/assets"));
    auto *win = new Studio;
    win->setAttribute(Qt::WA_DeleteOnClose);
    auto &w = *win;
    auto a = app.arguments().mid(1);
    bool capture = a.value(0) == "--snapshot";
    if (capture) {
        w.setAttribute(Qt::WA_DontShowOnScreen);
        a = a.mid(1);
    }
    if (!a.isEmpty())
        w.load(a);
    w.show();
    if (capture)
        QTimer::singleShot(800, &w, [&] {
            w.snapshot(home() + "/build/shots");
            app.quit();
        });
    return app.exec();
}

// All mutable presentation state is owned by the GUI thread. Only Control is
// shared with encoders. Both the embedded panel and the optional separate
// progress window observe the same run.
struct LoadPlan {
    int count = 0, lanes = 1, limit = 1;
    bool gpu = false, live = false, cpu = false;
};
class TaskRun final : public QObject {
  public:
    inline static QList<TaskRun *> all;
    Args files;
    Json cfg;
    Control ctl;
    LoadPlan plan;
    QHash<int, QVariantMap> successes, earlier;
    enum class State { Waiting, Running, Done, Failed, Cancelled };
    struct FileStatus {
        State state = State::Waiting;
        QString progress;
    };
    QList<FileStatus> fileState;
    QString stage, errors, output;
    int good = 0, bad = 0, percent = 0;
    bool finished = false;
    QPointer<QDialog> floating;
    TaskRun(Args sources, Json options, LoadPlan load)
        : QObject(qApp), files(sources), cfg(options), plan(load) {
        fileState.resize(files.size());
        all.prepend(this);
    }
    QString batchTitle() const {
        auto name = QFileInfo(files.first()).fileName();
        if (files.size() > 1)
            name += uiText(" 等 ") + num(files.size()) + uiText(" 个文件");
        return name;
    }
    QString fileStatus(int i) const {
        const auto &info = fileState.at(i);
        switch (info.state) {
        case State::Running: return info.progress;
        case State::Done: return uiText("已完成 ") + num(successes.value(i).size()) + uiText(" 项");
        case State::Failed: return uiText("失败，待重试");
        case State::Cancelled: return uiText("已取消，待重试");
        default: return uiText("等待");
        }
    }
    static int running() {
        int n = 0;
        for (auto t : all)
            if (!t->finished)
                n += qMax(0, t->ctl.running.load() - t->ctl.paused.load());
        return n;
    }
    static int reserved() {
        int n = 0;
        for (auto t : all)
            if (!t->finished)
                n += t->ctl.hold ? qMax(0, t->ctl.running.load() - t->ctl.paused.load())
                                 : qMin(t->plan.lanes, t->plan.count - t->good - t->bad);
        return n;
    }
    static int active() {
        int n = 0;
        for (auto t : all)
            if (!t->finished)
                ++n;
        return n;
    }
    static QString identity(const Job &j) {
        QFileInfo f(j.input);
        auto key = f.canonicalFilePath();
        return (key.isEmpty() ? f.absoluteFilePath() : key).toCaseFolded() + "|" +
               (j.opt["avs"] == "pr" ? "live" : j.encoder.toLower());
    }
    static bool inUse(const Job &job) {
        for (auto task : all)
            if (!task->finished && task->keys.contains(identity(job)))
                return true;
        return false;
    }
    QSet<QString> keys;
    QString summary() const {
        if (finished)
            return (ctl.stop ? uiText("已取消   ·   ") : QString()) + uiText("完成 ") + num(good) +
                   uiText(" 项   ·   失败 ") + num(bad) + uiText(" 项");
        if (ctl.stop)
            return uiText("正在终止…");
        if (ctl.hold)
            return ctl.running > ctl.paused.load() ? uiText("正在暂停…") : uiText("已暂停");
        return num(good + bad) + " / " + num(plan.count) + "    ·    " + (stage.isEmpty() ? uiText("正在准备") : stage) + "    " + num(percent) + "%";
    }
    QString logFile;
    std::atomic_bool logError = false;
    QPointer<QDialog> errorWindow;
    QPointer<QLabel> errorSummary;
    void reportError() {
        if (errorWindow && errorSummary && errorWindow->isVisible()) {
            errorSummary->setText(errors.left(510));
            return;
        }
        auto d = new QDialog(nullptr, Qt::Window);
        d->setObjectName("encodeFailure");
        errorWindow = d;
        d->setWindowIcon(QIcon(picture("logo", {64, 64})));
        d->setAttribute(Qt::WA_DeleteOnClose);
        onLanguage(d, [d] { d->setWindowTitle(uiText("Giftia 工具箱  ·  压制失败")); });
        d->setMinimumWidth(510);
        auto l = col(d, 20, 12);
        l->addWidget(liveLabel("压制失败", "h2"));
        auto scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setFixedHeight(84);
        errorSummary = label(errors.left(510));
        errorSummary->setWordWrap(true);
        errorSummary->setTextInteractionFlags(Qt::TextSelectableByMouse);
        errorSummary->setAlignment(Qt::AlignLeft | Qt::AlignTop);
        scroll->setWidget(errorSummary);
        l->addWidget(scroll);
        l->addWidget(liveLabel("批次结束后，可在任务管理中将未完成项退回队列。", "muted"));
        bool saved = !logError && QFileInfo(logFile).size() > 0;
        auto help =
            liveLabel(saved ? QString("寻求帮助时，请附上本次压制日志和报错截图。分享前请检查并遮挡私人路径等敏感信息。")
                        : QString("日志写入失败，请检查磁盘空间和 log 目录权限。寻求帮助时，请附上报错截图。"),
                  "tip");
        l->addWidget(help);
        if (saved) {
            auto path = label(native(logFile), "muted");
            path->setTextInteractionFlags(Qt::TextSelectableByMouse);
            path->setWordWrap(true);
            l->addWidget(path);
        }
        auto actions = row();
        l->addLayout(actions);
        if (saved) {
            actions->addWidget(liveButton("打开日志", "file", "soft", [path = logFile] { openPath(path); }));
            actions->addWidget(liveButton("定位文件", "folder-open", "", [path = logFile] {
                auto exe = qEnvironmentVariable("SystemRoot") + "/explorer.exe";
                if (!QProcess::startDetached(exe, {"/select,", native(path)}))
                    openPath(QFileInfo(path).absolutePath());
            }));
        } else
            actions->addWidget(liveButton("查看控制台", "terminal", "soft", [this] { openConsole(); }));
        actions->addStretch();
        actions->addWidget(liveButton("知道了", "check", "primary", [d] { d->close(); }));
        d->show();
        d->raise();
        d->activateWindow();
    }
    void run() {
        ctl.monitor = [this](QString chunk) { record(chunk); };
        clock.start();
        auto now = QDateTime::currentDateTime();
        auto directory = home() + "/log/压制日志/" + now.toString("yyyy-MM-dd");
        QDir().mkpath(directory);
        auto log = logFile = directory + "/压制_" + now.toString("yyyy-MM-dd_HH-mm-ss") + "_" +
                             QUuid::createUuid().toString(QUuid::Id128).left(8) + ".txt";
        for (int i = 0; i < files.size(); ++i)
            for (const auto &j : expand(files[i], rowOptions(cfg, i)))
                keys.insert(identity(j));
        record("Giftia Toolbox  ·  " + QSysInfo::prettyProductName() + "  ·  " + CpuInfo().model);
        record("FFmpeg " + (activeVersion().isEmpty() ? QString(uiText("本地基线")) : activeVersion()) + "  ·  " +
               num(plan.count) + uiText(" 项  ·  ") + num(plan.lanes) + uiText(" 路"));
        record(uiText("准备开始  ·  ") + batchTitle());
        auto thread = QThread::create([this, log] {
            Dispatch hooks;
            hooks.begin = [this](int lanes, int count) {
                QMetaObject::invokeMethod(
                    this,
                    [=, this] {
                        plan.lanes = lanes;
                        plan.count = count;
                    },
                    Qt::QueuedConnection);
            };
            hooks.progress = [this](int i, QString name, int pct, QString) {
                QMetaObject::invokeMethod(
                    this,
                    [=, this] {
                        stage = name;
                        fileState[i] = {State::Running, name + "  " + num(pct) + "%"};
                        percent = qMax(percent, qMin(99, ((good + bad) * 100 + pct) / qMax(1, plan.count)));
                    },
                    Qt::QueuedConnection);
            };
            hooks.end = [this](int i, QString encoder, bool ok, QString result) {
                QMetaObject::invokeMethod(
                    this,
                    [=, this] {
                        if (ok) {
                            ++good;
                            successes[i][encoder] = result;
                            output = result;
                            fileState[i].state = State::Done;
                        } else if (!ctl.stop) {
                            ++bad;
                            record(result);
                            errors += QFileInfo(files[i]).fileName() + "    " + friendlyError(result) + "\n";
                            fileState[i].state = State::Failed;
                            reportError();
                        }
                    },
                    Qt::QueuedConnection);
            };
            schedule(files, cfg, ctl, log, hooks);
        });
        connect(thread, &QThread::finished, this, [this] {
            finished = true;
            if (!ctl.stop)
                percent = 100;
            record(summary());
            for (int i = 0; i < files.size(); i++)
                if (incomplete(i))
                    fileState[i].state = ctl.stop ? State::Cancelled : State::Failed;
            if (logError && errors.isEmpty()) {
                auto msg = new QMessageBox(QMessageBox::Warning, uiText("压制日志写入失败"),
                                           uiText("请检查压制日志目录权限和磁盘空间。最近输出可在控制台查看。"),
                                           QMessageBox::Ok);
                msg->setAttribute(Qt::WA_DeleteOnClose);
                msg->show();
            }
        });
        connect(thread, &QThread::finished, thread, &QObject::deleteLater);
        thread->start();
    }
    bool incomplete(int i) const {
        return successes.value(i).size() < expand(files[i], rowOptions(cfg, i)).size();
    }
    bool overload(int extra, int limit, bool gpu) const {
        bool conflict = false;
        for (auto other : all)
            if (other != this && !other->finished && !other->ctl.hold) {
                limit = qMin(limit, other->plan.limit);
                conflict |= gpu && other->plan.gpu;
            }
        return conflict || reserved() + extra > limit;
    }
    void pauseOrResume(QWidget *parent) {
        if (finished || ctl.stop)
            return;
        if (ctl.hold && overload(qMin(plan.lanes, plan.count - good - bad), plan.limit, plan.gpu) &&
            QMessageBox::warning(parent, uiText("并行负载偏高"),
                                 uiText("继续后可能使系统过载。建议先暂停其他任务，仍要继续吗？"),
                                 QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return;
        ctl.hold = !ctl.hold;
        record(ctl.hold ? uiText("已请求暂停") : uiText("继续压制"));
    }
    void cancel(QWidget *parent) {
        if (finished || ctl.stop)
            return;
        if (QMessageBox::question(parent, uiText("终止任务"), uiText("终止本批次的运行与等待项？已完成的文件会保留。"),
                                  QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes ||
            finished)
            return;
        record(uiText("已请求终止"));
        ctl.stop = true;
        ctl.hold = false;
    }
    QString friendlyError(QString e) {
        auto has = [&](QString s) { return e.contains(s, Qt::CaseInsensitive); };
        if (has("timeout") || has(uiText("超时")))
            return uiText("任务超时，已停止相关进程。请检查源文件、帧服务器或磁盘。");
        if (has("unknown option") || has("invalid argument") || has("unrecognized"))
            return uiText("参数不兼容，请检查所选编码器与附加参数。");
        if (has("avisynth") || has("avisource"))
            return uiText("AVS 读取失败，请检查帧服务器、脚本、插件位数和文件路径。");
        if (has("nvenc") || has("cuda"))
            return uiText("显卡编码失败，请检查驱动、硬件能力和 NVEncC 参数。");
        if (has("space"))
            return uiText("请检查磁盘空间。");
        return e.section('\n', 0, 0).left(175);
    }
    // Keep a bounded tail even when the optional console is closed.
    QPointer<QDialog> console;
    QMutex monitorLock;
    QStringList tail;
    qint64 sequence = 0;
    int tailSize = 0;
    QElapsedTimer clock;
    QString prefix() const {
        // FILETIME uses 100 ns units since 1601. Stamp receipt, not media PTS.
        FILETIME ft{};
        GetSystemTimePreciseAsFileTime(&ft);
        const auto ticks = (quint64(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
        const auto us = (ticks - 116444736000000000ULL) / 10;
        auto local = QDateTime::fromMSecsSinceEpoch(qint64(us / 1000));
        return "[" + local.toString("yyyy-MM-dd HH:mm:ss.zzz") +
               QString::number(us % 1000).rightJustified(3, '0') + local.toString("ttt") + "] [+" +
               QString::number(clock.nsecsElapsed() / 1e9, 'f', 6) + "s] ";
    }
    void record(QString chunk) {
        chunk = chunk.trimmed();
        if (chunk.isEmpty())
            return;
        QMutexLocker lock(&monitorLock);
        QFile log(logFile);
        const QString stamp = prefix();
        chunk.replace("\r\n", "\n").replace('\r', '\n');
        chunk = stamp + chunk.replace("\n", "\n" + stamp);
        const auto bytes = (chunk + "\n").toUtf8();
        if (!log.open(QFile::WriteOnly | QFile::Append) || log.write(bytes) != bytes.size() || !log.flush())
            logError = true;
        chunk = chunk.right(65536);
        tail.append(chunk);
        ++sequence;
        tailSize += chunk.size();
        while (tailSize > 192 * 1024 || tail.size() > 1000)
            tailSize -= tail.takeFirst().size();
    }
    void openConsole() {
        if (console) {
            console->showNormal();
            console->raise();
            console->activateWindow();
            return;
        }
        auto d = new QDialog(nullptr, Qt::Window);
        console = d;
        d->setAttribute(Qt::WA_DeleteOnClose);
        onLanguage(d, [this, d] { d->setWindowTitle(uiText("Giftia 工具箱  ·  编码控制台  ·  ") + batchTitle()); });
        d->setWindowIcon(QIcon(picture("logo", {64, 64})));
        d->resize(QSize(840, 500).boundedTo(d->screen()->availableGeometry().size() - QSize(36, 58)));
        auto l = col(d, 16, 12);
        auto top = row();
        l->addLayout(top);
        top->addWidget(liveLabel("编码控制台", "h2"));
        top->addStretch();
        auto state = label(summary(), "accent");
        top->addWidget(state);
        auto outputView = new QPlainTextEdit;
        outputView->setReadOnly(true);
        outputView->setMaximumBlockCount(1500);
        outputView->setStyleSheet("QPlainTextEdit{background:#101622;color:#dbe6ff;border:1px solid "
                                  "#36435d;padding:12px;selection-background-color:#435ddd;}");
        l->addWidget(outputView, 1);
        auto bar = new QProgressBar;
        bar->setTextVisible(false);
        bar->setFixedHeight(5);
        l->addWidget(bar);
        auto bottom = row();
        l->addLayout(bottom);
        auto follow = liveText(new QCheckBox, "自动滚动");
        follow->setChecked(true);
        bottom->addWidget(follow);
        bottom->addWidget(liveButton("复制", "copy", "flat", [outputView] {
            auto cur = outputView->textCursor();
            if (cur.hasSelection())
                outputView->copy();
            else
                QApplication::clipboard()->setText(outputView->toPlainText());
        }));
        bottom->addStretch();
        bottom->addWidget(liveButton("日志", "file", "flat", [this] {
            if (QFileInfo::exists(logFile))
                openPath(logFile);
        }));
        auto pause = liveButton("暂停", "pause", "soft", [this, d] { pauseOrResume(d); });
        auto stop = liveButton("终止", "square", "", [this, d] { cancel(d); });
        bottom->addWidget(pause);
        bottom->addWidget(stop);
        bottom->addWidget(liveButton("关闭", "", "", [d] { d->close(); }));
        auto timer = new QTimer(d);
        auto refresh = [=, this, cursor = qint64(0)]() mutable {
            QStringList added;
            {
                QMutexLocker lock(&monitorLock);
                if (cursor != sequence) {
                    auto from = qMax<qint64>(0, tail.size() - (sequence - cursor));
                    added = tail.mid(from);
                    cursor = sequence;
                }
            }
            if (!added.isEmpty()) {
                auto sc = outputView->verticalScrollBar();
                int past = sc->value();
                outputView->appendPlainText(added.join("\n"));
                sc->setValue(follow->isChecked() ? sc->maximum() : past);
            }
            state->setText(summary());
            bar->setValue(percent);
            pause->setText(ctl.hold ? uiText("继续") : uiText("暂停"));
            pause->setEnabled(!finished && !ctl.stop);
            stop->setEnabled(!finished && !ctl.stop);
        };
        refresh();
        connect(timer, &QTimer::timeout, d, refresh);
        timer->start(180);
        d->show();
    }
    void openProgress(QWidget *host, Action manage) {
        if (floating) {
            floating->showNormal();
            floating->raise();
            floating->activateWindow();
            return;
        }
        auto d = new QDialog(nullptr, Qt::Window);
        d->setAttribute(Qt::WA_DeleteOnClose);
        onLanguage(d, [this, d] { d->setWindowTitle(uiText("Giftia 工具箱  ·  ") + batchTitle()); });
        d->setWindowIcon(host->windowIcon());
        d->resize(710, 236);
        auto box = col(d, 12);
        box->addWidget(view(d, true, [] {}));
        floating = d;
        connect(d, &QDialog::finished, host, [manage] { manage(); });
        d->show();
    }
    QWidget *view(QWidget *host, bool separate, Action retry, Action manage = {}) {
        auto frame = panel("card");
        auto l = col(frame, 16, 10);
        auto header = row();
        l->addLayout(header);
        auto name = label("", "h2");
        onLanguage(name, [this, name] {
            const auto title = batchTitle();
            name->setText(name->fontMetrics().elidedText(title, Qt::ElideMiddle, 315));
            name->setToolTip(title);
        });
        header->addWidget(name);
        header->addStretch();
        auto badge = label("", "badge");
        onLanguage(badge, [this, badge] {
            badge->setText(num(plan.lanes) + uiText(" 路  ·  ") + num(plan.count) + uiText(" 项"));
        });
        header->addWidget(badge);
        auto state = label(summary(), "accent");
        l->addWidget(state);
        auto progress = new QProgressBar;
        progress->setTextVisible(false);
        progress->setFixedHeight(6);
        l->addWidget(progress);
        auto details = new QListWidget;
        details->setFixedHeight(qMin(160, int(files.size() * 48 + 12)));
        for (auto f : files)
            details->addItem(QFileInfo(f).fileName());
        l->addWidget(details);
        details->hide();
        auto actions = row();
        l->addLayout(actions);
        auto show = liveButton("明细", "list", "flat", [details] { details->setVisible(!details->isVisible()); });
        actions->addWidget(show);
        actions->addWidget(liveButton("控制台", "terminal", "flat", [this] { openConsole(); }));
        auto folder = liveButton("目录", "folder-open", "flat", [this] {
            if (!output.isEmpty())
                openPath(QFileInfo(output).absolutePath());
        });
        actions->addWidget(folder);
        actions->addStretch();
        auto back = liveButton("退回队列", "list-restart", "soft", retry);
        if (separate)
            back->hide();
        actions->addWidget(back);
        auto pause = liveButton("暂停", "pause", "soft", [=, this] { pauseOrResume(host); });
        actions->addWidget(pause);
        auto stop = liveButton("终止", "square", "", [=, this] { cancel(host); });
        actions->addWidget(stop);
        QPushButton *split = nullptr;
        if (!separate) {
            split = liveButton("分离窗口", "external-link", "", [=, this] {
                if (!finished || floating)
                    openProgress(host, manage);
            });
            actions->addWidget(split);
        } else {
            actions->addWidget(liveButton("回到主界面", "layers", "", [this] {
                if (floating)
                    floating->close();
            }));
        }
        auto refresh = [=, this] {
            if (split) {
                split->setVisible(!finished || bool(floating));
                split->setText(floating ? uiText("显示窗口") : uiText("分离窗口"));
            }
            state->setText(summary());
            progress->setValue(percent);
            pause->setText(ctl.hold ? uiText("继续") : uiText("暂停"));
            pause->setVisible(!finished);
            stop->setVisible(!finished);
            pause->setEnabled(!ctl.stop);
            stop->setEnabled(!ctl.stop);
            folder->setVisible(!output.isEmpty());
            back->setVisible(!separate && finished && good < plan.count);
            if (details->isVisible())
                for (int i = 0; i < files.size(); ++i) {
                    auto caption = fileStatus(i) + "    " + QFileInfo(files[i]).fileName();
                    if (details->item(i)->text() != caption)
                        details->item(i)->setText(caption);
                }
        };
        auto timer = new QTimer(frame);
        connect(timer, &QTimer::timeout, frame, refresh);
        timer->start(240);
        refresh();
        return frame;
    }
};
inline LoadPlan estimate(const Args &files, const QJsonArray &snapshots, const Inspector &inspector,
                         int requested) {
    LoadPlan p;
    bool high = false, hevc = false;
    for (int i = 0; i < files.size(); ++i) {
        auto o = snapshots[i].toObject();
        auto r = inspector.reports.value(files[i]);
        int w = r["width"].toString().toInt(), h = r["height"].toString().toInt();
        auto mode = o["mode"].toString();
        high |= qMax(w, h) >= 3840 || qMin(w, h) >= 2160 || mode == "uhd" || mode == "nvFast" ||
                o["size"] == "2160";
        hevc |= mode == "x265";
        p.live |= o["avs"] == "pr";
        p.gpu |= o["op"] == "encode" && mode.startsWith("nv");
        p.cpu |= o["op"] == "encode" && !mode.startsWith("nv");
        p.count += expand(files[i], o).size();
    }
    p.limit = CpuInfo().recommend(high, hevc);
    p.lanes = p.cpu && !p.live ? qBound(1, requested ? requested : p.limit, qMin(32, p.count)) : 1;
    return p;
}
inline bool confirmLaunch(QWidget *owner, LoadPlan plan, QString name, bool &separate, Action manage) {
    QDialog d(owner);
    d.setWindowTitle(uiText("开始前确认"));
    d.setMinimumWidth(490);
    auto l = col(&d, 22, 14);
    l->addWidget(label(uiText("确认开始任务"), "h2"));
    l->addWidget(label(d.fontMetrics().elidedText(name, Qt::ElideMiddle, 415)));
    l->addWidget(rule());
    l->addWidget(label(uiText("本次 ") + num(plan.count) + uiText(" 项    ·    并行 ") + num(plan.lanes) + uiText(" 路    ·    ") +
                           (plan.live              ? uiText("PR 帧服务器")
                            : plan.gpu && plan.cpu ? "CPU + NVEnc"
                            : plan.gpu             ? "NVEnc"
                            : plan.cpu             ? "CPU"
                                                   : "FFmpeg"),
                       "accent"));
    auto load = label("");
    l->addWidget(load);
    auto warning = label(uiText("并行任务过多可能导致系统卡顿或过载。请考虑先暂停已运行的任务，或降低并行数。暂停不会") +
                         uiText("释放全部内存和显存。"),
                         "tip");
    warning->setStyleSheet(dark ? "color:#ffd096;background:#4a3424;" : "color:#90480b;background:#fff1dd;");
    l->addWidget(warning);
    auto split = new QCheckBox(uiText("分离到独立进度窗口"));
    split->setChecked(separate);
    l->addWidget(split);
    l->addWidget(label(uiText("所有任务始终可在主界面「任务管理」中查看和控制。"), "muted"));
    auto r = row();
    l->addLayout(r);
    auto review = button(uiText("管理已有任务"), "list", "flat", [&] { d.done(2); });
    r->addWidget(review);
    r->addStretch();
    auto cancel = button(uiText("取消"), "", "", [&] { d.reject(); });
    r->addWidget(cancel);
    auto start = button(uiText("确认开始"), "play", "primary", [&] { d.accept(); });
    r->addWidget(start);
    auto update = [&] {
        int limit = plan.limit, occupied = TaskRun::reserved();
        bool dualGpu = false;
        for (auto other : TaskRun::all)
            if (!other->finished && !other->ctl.hold) {
                limit = qMin(limit, other->plan.limit);
                dualGpu |= plan.gpu && other->plan.gpu;
            }
        auto over = occupied + plan.lanes > limit || dualGpu;
        load->setText(uiText("正在运行 ") + num(TaskRun::running()) + uiText(" 项    ·    启动后最多 ") +
                      num(occupied + plan.lanes) + uiText(" 路    ·    建议不超过 ") + num(limit) + uiText(" 路"));
        review->setVisible(TaskRun::active() > 0);
        warning->setVisible(over);
        start->setText(over ? uiText("仍然开始") : uiText("确认开始"));
        cancel->setDefault(true);
    };
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, &d, update);
    timer.start(250);
    update();
    int result = d.exec();
    if (result == 2)
        manage();
    separate = split->isChecked();
    return result == QDialog::Accepted;
}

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
    QStringList fileState;
    QString title, stage = "正在准备", errors, output;
    int good = 0, bad = 0, percent = 0;
    bool finished = false;
    QPointer<QDialog> floating;
    TaskRun(Args sources, Json options, LoadPlan load)
        : QObject(qApp), files(sources), cfg(options), plan(load) {
        title = QFileInfo(files.first()).fileName();
        if (files.size() > 1)
            title += " 等 " + num(files.size()) + " 个文件";
        for (int i = 0; i < files.size(); i++)
            fileState << "等待";
        all.prepend(this);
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
            return stage;
        if (ctl.stop)
            return "正在停止…";
        if (ctl.hold)
            return ctl.running > ctl.paused.load() ? "正在暂停…" : "已暂停";
        return num(good + bad) + " / " + num(plan.count) + "    ·    " + stage + "    " + num(percent) + "%";
    }
    void run() {
        QDir().mkpath(home() + "/log");
        auto log = home() + "/log/" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss-zzz") + "-" +
                   QUuid::createUuid().toString(QUuid::Id128).left(6) + ".txt";
        for (int i = 0; i < files.size(); ++i)
            for (const auto &j : expand(files[i], rowOptions(cfg, i)))
                keys.insert(identity(j));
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
                        fileState[i] = name + "  " + num(pct) + "%";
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
                            fileState[i] = "已完成 " + num(successes[i].size()) + " 项";
                        } else if (!ctl.stop) {
                            ++bad;
                            errors += QFileInfo(files[i]).fileName() + "    " + friendlyError(result) + "\n";
                            fileState[i] = "失败，待重试";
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
            stage = (ctl.stop ? QString("已取消   ·   ") : QString()) + "完成 " + num(good) +
                    " 项   ·   失败 " + num(bad) + " 项";
            for (int i = 0; i < files.size(); i++)
                if (incomplete(i))
                    fileState[i] = ctl.stop ? "已取消，待重试" : "失败，待重试";
            if (!errors.isEmpty() && !ctl.stop) {
                auto box =
                    new QMessageBox(QMessageBox::Warning, "压制失败",
                                    errors.left(700) + "\n在主界面任务管理中可退回未完成项。", QMessageBox::Ok);
                box->setTextFormat(Qt::PlainText);
                box->setAttribute(Qt::WA_DeleteOnClose);
                box->show();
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
            QMessageBox::warning(parent, "并行负载偏高",
                                 "继续后可能使系统过载。建议先暂停其他任务，仍要继续吗？",
                                 QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return;
        ctl.hold = !ctl.hold;
    }
    void cancel(QWidget *parent) {
        if (finished || ctl.stop)
            return;
        if (QMessageBox::question(parent, "停止任务", "停止本批次的运行与等待项？已完成的文件会保留。",
                                  QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes ||
            finished)
            return;
        ctl.stop = true;
        ctl.hold = false;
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
    void openProgress(QWidget *host, Action manage) {
        if (floating) {
            floating->showNormal();
            floating->raise();
            floating->activateWindow();
            return;
        }
        auto d = new QDialog(nullptr, Qt::Window);
        d->setAttribute(Qt::WA_DeleteOnClose);
        d->setWindowTitle("Giftia 工具箱  ·  " + title);
        d->setWindowIcon(host->windowIcon());
        d->resize(620, 236);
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
        auto name = label(frame->fontMetrics().elidedText(title, Qt::ElideMiddle, 315), "h2");
        name->setToolTip(title);
        header->addWidget(name);
        header->addStretch();
        header->addWidget(label(num(plan.lanes) + " 路  ·  " + num(plan.count) + " 项", "badge"));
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
        auto show = button("明细", "list", "flat", [details] { details->setVisible(!details->isVisible()); });
        actions->addWidget(show);
        auto folder = button("目录", "folder-open", "flat", [this] {
            if (!output.isEmpty())
                openPath(QFileInfo(output).absolutePath());
        });
        actions->addWidget(folder);
        actions->addStretch();
        auto back = button("退回队列", "list-restart", "soft", retry);
        if (separate)
            back->hide();
        actions->addWidget(back);
        auto pause = button("暂停", "pause", "soft", [=, this] { pauseOrResume(host); });
        actions->addWidget(pause);
        auto stop = button("停止", "square", "", [=, this] { cancel(host); });
        actions->addWidget(stop);
        QPushButton *split = nullptr;
        if (!separate) {
            split = button("分离窗口", "external-link", "", [=, this] {
                if (!finished || floating)
                    openProgress(host, manage);
            });
            actions->addWidget(split);
        } else {
            actions->addWidget(button("回到主界面", "layers", "", [this] {
                if (floating)
                    floating->close();
            }));
        }
        auto refresh = [=, this] {
            if (split) {
                split->setVisible(!finished || bool(floating));
                split->setText(floating ? "显示窗口" : "分离窗口");
            }
            state->setText(summary());
            progress->setValue(percent);
            pause->setText(ctl.hold ? "继续" : "暂停");
            pause->setVisible(!finished);
            stop->setVisible(!finished);
            pause->setEnabled(!ctl.stop);
            stop->setEnabled(!ctl.stop);
            folder->setVisible(!output.isEmpty());
            back->setVisible(!separate && finished && good < plan.count);
            if (details->isVisible())
                for (int i = 0; i < files.size(); ++i) {
                    auto caption = fileState[i] + "    " + QFileInfo(files[i]).fileName();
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
    d.setWindowTitle("开始前确认");
    d.setMinimumWidth(490);
    auto l = col(&d, 22, 14);
    l->addWidget(label("确认开始任务", "h2"));
    l->addWidget(label(d.fontMetrics().elidedText(name, Qt::ElideMiddle, 415)));
    l->addWidget(rule());
    l->addWidget(label("本次 " + num(plan.count) + " 项    ·    并行 " + num(plan.lanes) + " 路    ·    " +
                           (plan.live              ? "PR 帧服务器"
                            : plan.gpu && plan.cpu ? "CPU + NVEnc"
                            : plan.gpu             ? "NVEnc"
                            : plan.cpu             ? "CPU"
                                                   : "FFmpeg"),
                       "accent"));
    auto load = label("");
    l->addWidget(load);
    auto warning = label("并行任务过多可能导致系统卡顿或过载。请考虑先暂停已运行的任务，或降低并行数。暂停不会"
                         "释放全部内存和显存。",
                         "tip");
    warning->setStyleSheet(dark ? "color:#ffd096;background:#4a3424;" : "color:#90480b;background:#fff1dd;");
    l->addWidget(warning);
    auto split = new QCheckBox("分离到独立进度窗口");
    split->setChecked(separate);
    l->addWidget(split);
    l->addWidget(label("所有任务始终可在主界面「任务管理」中查看和控制。", "muted"));
    auto r = row();
    l->addLayout(r);
    auto review = button("管理已有任务", "list", "flat", [&] { d.done(2); });
    r->addWidget(review);
    r->addStretch();
    auto cancel = button("取消", "", "", [&] { d.reject(); });
    r->addWidget(cancel);
    auto start = button("确认开始", "play", "primary", [&] { d.accept(); });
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
        load->setText("正在运行 " + num(TaskRun::running()) + " 项    ·    启动后最多 " +
                      num(occupied + plan.lanes) + " 路    ·    建议不超过 " + num(limit) + " 路");
        review->setVisible(TaskRun::active() > 0);
        warning->setVisible(over);
        start->setText(over ? "仍然开始" : "确认开始");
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

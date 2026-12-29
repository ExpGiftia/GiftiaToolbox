// Native tests share implementations to exercise the actual widget callbacks and process runner.
#include "../src/window.cpp"
#include "../src/engine.cpp"
#include <thread>
#include <iostream>

static void expect(bool value, const char *msg) {
    if (!value) {
        std::cerr << "FAIL: " << msg << std::endl;
        std::exit(2);
    }
    std::cout << "PASS: " << msg << std::endl;
}
int main(int argc, char **argv) {
    if (argc > 1 && QString::fromLocal8Bit(argv[1]) == "--stall") {
        if (argc == 3) {
            QFile pid(QString::fromLocal8Bit(argv[2]));
            if (pid.open(QFile::WriteOnly))
                pid.write(QByteArray::number(GetCurrentProcessId()));
        }
        QThread::sleep(15);
        return 0;
    }
    QApplication a(argc, argv);
    a.setStyle("Fusion");
    if (a.arguments().value(1) == "--install-test") {
        const auto archive = a.arguments().value(2);
        expect(!QFileInfo::exists(nv()), "no NVEncC in public tree");
        expect(NvInstall::install(home() + "/LICENSE").contains("SHA-256") && !QFileInfo::exists(nv()),
               "reject incorrect NVEncC archive before extraction");
        auto error = NvInstall::install(archive);
        if (!error.isEmpty())
            std::cerr << error.toStdString() << std::endl;
        expect(error.isEmpty() && QFileInfo(nv()).isFile(), "install verified original archive");
        expect(!NvInstall::install(archive).isEmpty(), "preserve existing NVEnc directory");
        const auto catalog = nvCatalog();
        expect(catalog.size() > 100 && catalog.contains("--vpp-resize"), "installed NVEnc option-list coverage");
        std::cout << "options=" << catalog.size() << std::endl;
        return 0;
    }
    if (a.arguments().value(1) == "--media-info")
        return emitReport(a.arguments().value(2));
    if (a.arguments().value(1) == "--child-owner") {
        Control ctl;
        Stage stage = {"cleanup", {{a.applicationFilePath(), {"--stall", a.arguments().at(2)}}}};
        runStage(stage, QDir::currentPath(), ctl, 30, [](QString) {});
        return 0;
    }
    expect(syncRisk({{"FrameRate_Minimum", "29.970"}, {"FrameRate_Maximum", "31.001"}}), "VFR over 1 fps");
    expect(!syncRisk({{"FrameRate_Minimum", "29.970"}, {"FrameRate_Maximum", "30.970"}}),
           "VFR exact 1 fps boundary");
    expect(interlaced({{"field_order", "tt"}}) && bottomFirst({{"field_order", "bb"}}),
           "field order detection");
    expect(sourceDepth({{"pix_fmt", "yuv420p10le"}}) == 10, "10-bit detection");
    a.setStyleSheet(QString::fromUtf8(asset("light.qss")).replace("@ASSET", home() + "/assets"));
    QTemporaryDir tmp;
    Json profile = defaults();
    if (QFileInfo::exists(home() + "/config/preset.xml")) {
        expect(tool("") == home() + "/tools", "encoders are local to this installation");
        expect(localSettings().fileName() == home() + "/config/settings.ini", "isolated INI settings");
        expect(!profile["custom"].toString().isEmpty(), "factory x264 parameters are available offline");
        expect(profile["audio"] == "aac" || QFileInfo::exists(tool("neroAacEnc.exe")), "available AAC encoder");
    }
    profile["sub"] = "C:/private/sub.srt";
    profile["out"] = "D:/private";
    profile["script"] = "private";
    profile["priority"] = "above";
    profile["mode"] = "nv10000";
    auto safe = Presets::filter(profile);
    expect(!safe.contains("script") && !safe.contains("out") && !safe.contains("sub") &&
               safe["priority"] == "above",
           "preset privacy and priority");
    auto bank = Json{{"test", safe}, {"cpu", Presets::filter(defaults())}};
    auto bytes = Presets::encode(bank);
    expect(Presets::valid(bank) && QJsonDocument::fromJson(bytes).object()["presets"].toObject() == bank,
           "bulk JSON round trip");
    auto noop = [](QString) {};
    for (int action : {0, 1}) {
        Control ctl;
        Stage s = {"stall", {{a.applicationFilePath(), {"--stall"}}}};
        QElapsedTimer timer;
        timer.start();
        std::thread cancel([&] {
            if (action == 1) {
                QThread::msleep(200);
                ctl.stop = true;
            }
        });
        QString error;
        try {
            runStage(s, tmp.path(), ctl, action ? 20 : 1, noop);
        } catch (QString e) {
            error = e;
        }
        cancel.join();
        expect(timer.elapsed() < 5000 && error.contains(action ? "取消" : "超时"),
               action ? "cancel child" : "timeout and kill child");
    }
    {
        Control ctl;
        Stage task = {"pause", {{a.applicationFilePath(), {"--stall"}}}};
        bool acknowledged = false;
        std::thread control([&] {
            QThread::msleep(150);
            ctl.hold = true;
            QThread::msleep(1250);
            acknowledged = (ctl.paused == 1);
            ctl.hold = false;
            QThread::msleep(150);
            ctl.stop = true;
        });
        QString error;
        try {
            runStage(task, tmp.path(), ctl, 1, noop);
        } catch (const QString &e) {
            error = e;
        }
        control.join();
        expect(acknowledged && error.contains("取消") && !ctl.paused, "pause excludes timeout and resumes");
    }
    {
        QProcess owner;
        owner.setWorkingDirectory(tmp.path());
        owner.start(a.applicationFilePath(), {"--child-owner", "child.pid"});
        expect(owner.waitForStarted(3000), "start child-process owner");
        QFile pid(tmp.filePath("child.pid"));
        for (int n = 0; n < 150 && pid.size() < 1; ++n)
            QThread::msleep(20);
        expect(pid.open(QFile::ReadOnly), "child started for crash cleanup");
        auto handle = OpenProcess(SYNCHRONIZE, FALSE, pid.readAll().toUInt());
        expect(handle && WaitForSingleObject(handle, 0) == WAIT_TIMEOUT, "stage process alive");
        owner.kill();
        owner.waitForFinished(3000);
        bool exited = WaitForSingleObject(handle, 3000) == WAIT_OBJECT_0;
        CloseHandle(handle);
        expect(exited, "owner crash also ends running child");
    }
    auto catalog = nvCatalog();
    if (QFileInfo::exists(nv())) {
        for (auto line : nvQuery({"--option-list"}).split('\n'))
            if (line.startsWith("--") && !catalog.contains(line.trimmed()))
                return 4;
        expect(catalog.size() > 100 && catalog.contains("--vpp-resize"), "NVEnc option-list coverage");
        std::cout << "options=" << catalog.size() << std::endl;
    }
    Studio w;
    w.setAttribute(Qt::WA_DontShowOnScreen);
    w.show();
    auto pump = []() {
        QCoreApplication::processEvents();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    };
    auto click = [&](QString text) {
        for (auto b : w.findChildren<QPushButton *>())
            if (b->isVisible() && b->text().trimmed() == text) {
                b->click();
                pump();
                return true;
            }
        return false;
    };
    w.load({ff(), probe()});
    pump();
    auto list = w.findChild<QListWidget *>();
    expect(list && list->count() == 2, "queue import");
    expect(click("NVEnc  /  显卡"), "GPU switch");
    list->setCurrentRow(1);
    pump();
    auto checked = [&](QString s) {
        for (auto b : w.findChildren<QPushButton *>())
            if (b->isVisible() && b->isChecked() && b->text().contains(s))
                return true;
        return false;
    };
    expect(checked("CPU"), "independent CPU row");
    list->setCurrentRow(0);
    pump();
    expect(checked("NVEnc"), "restore independent GPU row");
    for (int i = 0; i < 3; i++) {
        expect(click("单文件") && click("队列") && list->count() == 2, "mode round trip");
    }
    QTimer::singleShot(40, [] {
        if (auto box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
            box->button(QMessageBox::Yes)->click();
    });
    expect(click("应用到全部"), "common options");
    list->setCurrentRow(1);
    pump();
    expect(checked("NVEnc"), "common options copied");
    QTimer::singleShot(40, [] {
        auto d = QApplication::activeModalWidget();
        if (!d)
            return;
        d->findChild<QComboBox *>()->setCurrentIndex(1);
        for (auto b : d->findChildren<QPushButton *>())
            if (b->text() == "应用到全部") {
                b->click();
                break;
            }
    });
    expect(click("批量分辨率"), "batch dimensions");
    for (int i = 0; i < 2; i++)
        expect(list->item(i)->data(Qt::UserRole + 2).toJsonObject()["size"] == "720", "720p override");
    for (auto t : Args{"音频", "字幕", "AVS", "工具", "视频"})
        expect(click(t), "tab switch");
    expect(click("MediaInfo") && click("原始模式") && click("整理视图"), "MediaInfo views");
    expect(click("设置"), "dedicated settings tab");
    struct DialogWatch final : QObject {
        bool shown = false;
        bool eventFilter(QObject *obj, QEvent *event) override {
            if (event->type() == QEvent::Show)
                if (auto dialog = qobject_cast<QDialog *>(obj)) {
                    shown = true;
                    QTimer::singleShot(0, dialog, &QDialog::reject);
                }
            return false;
        }
    } watch;

    const auto selectedRow = list->currentRow();
    const auto untouched = list->item(1 - selectedRow)->data(Qt::UserRole + 2).toJsonObject();
    const auto hasButton = [&](const QString &key) {
        for (auto b : w.findChildren<QPushButton *>())
            if (b->isVisible() && b->text().trimmed() == uiText(key)) return true;
        return false;
    };
    const auto hasLabel = [&](const QString &key) {
        for (auto l : w.findChildren<QLabel *>())
            if (l->isVisible() && l->text() == uiText(key)) return true;
        return false;
    };
    TaskRun languageTask({"保存位置.mp4", "two.mp4"}, defaults(), LoadPlan{});
    languageTask.finished = true;
    languageTask.logError = true;
    languageTask.reportError();
    pump();
    a.installEventFilter(&watch);
    for (int i : {2, 3, 1, 3, 2, 0}) {
        auto languages = w.findChild<QComboBox *>("uiLanguage");
        expect(languages && languages->count() == 4, "four built-in languages");
        languages->setCurrentIndex(i);
        languages->activated(i);
        pump();
        expect(Language::strings().at(i).size() >= 700 && w.windowTitle() == uiText("Giftia 工具箱") &&
               localSettings().value("language") == Language::codes.at(i), "switch UI and persist language");
        expect(!watch.shown && !QApplication::activeModalWidget() && w.isVisible(),
               "live language switch without dialogs or restart");
        expect(hasButton("设置") && hasButton("视频") && hasButton("打开目录") && hasButton("命令预览") &&
               hasButton("开始队列") && hasLabel("界面语言") && hasLabel("保存位置") && hasLabel("外观"),
               "live tabs, settings, footer and output controls");
        bool namingOK = false, profileOK = false;
        for (auto c : w.findChildren<QComboBox *>()) {
            if (c->property("optionKey") == "naming")
                namingOK = c->itemText(2) == uiText("详细后缀") &&
                    c->toolTip().endsWith(uiText("片名_x264_Bili_6000.mp4\n多编码器自动标注版本，输入素材受保护。"));
            if (c->property("optionKey") == "profiles")
                profileOK = c->itemText(0) == uiText("我的预设");
        }
        expect(namingOK && profileOK, "live naming tooltip, suffixes and preset menu");
        expect(list->count() == 2 && list->currentRow() == selectedRow &&
               list->item(1 - selectedRow)->data(Qt::UserRole + 2).toJsonObject() == untouched,
               "language change preserves queue and independent options");
        bool translatedHint = false;
        for (auto label : languageTask.errorWindow->findChildren<QLabel *>())
            translatedHint |= label->text() == uiText("日志写入失败，请检查磁盘空间和 log 目录权限。寻求帮助时，请附上报错截图。");
        expect(translatedHint && languageTask.errorWindow->windowTitle() == uiText("Giftia 工具箱  ·  压制失败") &&
               languageTask.batchTitle() == "保存位置.mp4" + uiText(" 等 ") + "2" + uiText(" 个文件") &&
               languageTask.fileStatus(0) == uiText("等待") && languageTask.summary().startsWith(uiText("完成 ")),
               "live task dialog and batch strings preserve filenames");
    }
    a.removeEventFilter(&watch);
    languageTask.errorWindow->close();
    pump();
    TaskRun::all.removeOne(&languageTask);
    QComboBox *theme = nullptr;
    for (auto c : w.findChildren<QComboBox *>())
        if (c->property("appearance").toBool())
            theme = c;
    expect(theme && theme->itemText(2) == "跟随系统", "third appearance choice");
    for (int pref : {1, 0, 2}) {
        paintTheme(pref);
        pump();
        expect(theme->currentIndex() == pref &&
                   dark == (pref == 1 || (pref == 2 && a.styleHints()->colorScheme() == Qt::ColorScheme::Dark)),
               "live theme change");
    }
    for (auto box : w.findChildren<QCheckBox *>())
        if (box->text().contains("兼容模式") && !box->isChecked()) {
            QTimer::singleShot(20, [] {
                if (auto dialog = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
                    dialog->defaultButton()->click();
            });
            box->click();
            expect(!box->isChecked(), "32-bit warning cancels by default");
        }
    expect(click("移除") && list->count() == 1, "remove row");
    expect(click("清空") && list->count() == 0, "clear queue");
    expect(click("视频") && w.findChild<QComboBox *>("compressionPresets"), "main compression preset picker");
    auto opts = defaults();
    opts["naming"] = "classic";
    auto input = tmp.filePath("source.mp4");
    auto target = tmp.filePath("source_x264.mp4");
    auto name = [&] { return namedOutput(expand(input, opts).first()); };
    expect(name() == target, "classic x264 output");
    opts["mode"] = "x265";
    expect(name() == tmp.filePath("source_x265.mp4"), "classic x265 output");
    opts["mode"] = "nv7000";
    expect(name() == tmp.filePath("source_NVEnc.mp4"), "classic NVEnc output");
    opts["naming"] = "elegant";
    expect(name() == tmp.filePath("source [NVEnc 7000].mp4"), "elegant output");
    opts["naming"] = "plain";
    expect(name() == input, "plain output");
    opts["naming"] = "classic";
    opts["mode"] = "crf";
    opts["name"] = "demo_x264.mp4";
    expect(name() == tmp.filePath("demo_x264.mp4"), "avoid repeated suffix or extension");
    opts.remove("name");
    opts["also"] = QJsonArray{"x264_64-10bit.exe", "x264_64-10bit.exe"};
    expect(expand(input, opts).size() == 2, "deduplicate encoders");
    opts["doneVariants"] = QJsonArray{"x264_64-8bit.exe"};
    expect(expand(input, opts).size() == 1 && expand(input, opts).first().encoder == "x264_64-10bit.exe",
           "retry only failed encoder");
    opts.remove("doneVariants");
    opts.remove("also");
    if (!QFileInfo::exists(ff()) || !QFileInfo::exists(tool("x264_64-8bit.exe")))
        return 0;
    expect(QProcess::execute(ff(), {"-v", "error", "-f", "lavfi", "-i", "testsrc2=s=240x160:r=30:d=0.4", "-c:v",
                                    "libx264", input}) == 0,
           "generate UI fixture");
    auto writeTarget = [&](QByteArray data) {
        QFile previous(target);
        if (!previous.open(QFile::WriteOnly) || previous.write(data) != data.size())
            std::exit(3);
    };
    auto content = [&] {
        QFile read(target);
        read.open(QFile::ReadOnly);
        return read.readAll();
    };
    writeTarget("old");
    auto guarded = [&](Json cfg, bool change) {
        auto job = expand(input, cfg).first();
        Control ctl;
        ctl.outputs.insert({input, job.encoder}, {target, outputVersion(target)});
        if (change)
            writeTarget("newer version");
        try {
            perform(job, ctl, [](auto, auto, int) {}, tmp.filePath("test.log"));
        } catch (const QString &error) {
            return error;
        }
        return QString();
    };
    Json broken = opts;
    broken["extra"] = "--not-a-valid-option";
    expect(!guarded(broken, false).isEmpty() && content() == "old", "failed encode preserves existing target");
    expect(guarded(opts, true).contains("已变化") && content() == "newer version",
           "stale overwrite approval rejected");
    Studio interactive;
    interactive.setAttribute(Qt::WA_DontShowOnScreen);
    interactive.show();
    interactive.load({input});
    pump();
    auto startButton = [&]() -> QPushButton * {
        for (auto b : interactive.findChildren<QPushButton *>())
            if (b->text().trimmed() == "开始压制")
                return b;
        return nullptr;
    };
    auto noSplitButtons = [&]() {
        for (auto b : interactive.findChildren<QPushButton *>())
            if (b->isVisible() && b->text().contains("分离窗口"))
                return false;
        return true;
    };
    expect(noSplitButtons(), "no split button on primary screen");
    auto start = startButton();
    expect(start && start->isEnabled(), "ready to run GUI fixture");
    auto interact = [&](QString text) {
        for (auto b : interactive.findChildren<QPushButton *>())
            if (b->isVisible() && b->text().trimmed() == text) {
                b->click();
                pump();
                return true;
            }
        return false;
    };
    for (QString action : Args{"取消", "保留两份", "覆盖"}) {
        bool confirmed = false;
        QTimer timer;
        bool answered = false;
        QObject::connect(&timer, &QTimer::timeout, [&] {
            auto dialog = a.activeModalWidget();
            if (dialog && dialog->windowTitle() == "开始前确认") {
                if (action == "覆盖")
                    dialog->findChild<QCheckBox *>()->setChecked(true);
                for (auto b : dialog->findChildren<QPushButton *>())
                    if (b->text() == "确认开始") {
                        confirmed = true;
                        b->click();
                        return;
                    }
            }
            if (auto box = qobject_cast<QMessageBox *>(a.activeModalWidget())) {
                if (box->windowTitle() == "文件已存在") {
                    for (auto b : box->buttons())
                        if (b->text() == action) {
                            answered = true;
                            b->click();
                            return;
                        }
                }
                std::cerr << box->text().toStdString() << std::endl;
                std::exit(7);
            }
        });
        timer.start(30);
        start->click();
        if (action == "保留两份") {
            expect(TaskRun::active() == 1, "task manager tracks launch");
            auto run = TaskRun::all.first();
            expect(interact("分离窗口") && run->floating && run->floating->isVisible(),
                   "detach running batch from manager");
            auto window = run->floating.data();
            run->openProgress(&interactive, [] {});
            expect(window == run->floating, "one progress window per run");
            run->floating->close();
            pump();
            expect(!run->floating && interact("单文件") && noSplitButtons(),
                   "return from floating progress to editor");
            for (auto b : interactive.findChildren<QPushButton *>())
                if (b->isVisible() && b->text().startsWith("任务管理")) {
                    b->click();
                    break;
                }
        }
        QElapsedTimer elapsed;
        elapsed.start();
        while ((!answered || TaskRun::active()) && elapsed.elapsed() < 10000) {
            pump();
            QThread::msleep(10);
        }
        timer.stop();
        expect(answered && !TaskRun::active(), "GUI collision dialog and return");
        expect(confirmed == (action != "取消"), "mandatory launch confirmation");
        if (confirmed) {
            auto task = TaskRun::all.first();
            expect(task->finished && task->good == 1, "managed encode completed");

            if (action == "覆盖") {
                expect(task->floating && task->floating->isVisible(), "optional floating progress");
                task->floating->close();
                pump();
            }
            expect(interact("明细") && interact("单文件"), "embedded task manager and return to editing");
        }
        expect(action == "覆盖" ? content().size() > 1000 : content() == "newer version",
               "GUI replacement only on approval");
        if (action == "保留两份")
            expect(QFileInfo(tmp.filePath("source_x264 (2).mp4")).size() > 1000, "GUI separate copy");
    }
    auto waitUntil = [&](auto done, int timeout = 7000) {
        QElapsedTimer time;
        time.start();
        while (time.elapsed() < timeout) {
            if (done())
                return true;
            pump();
            QThread::msleep(12);
        }
        return bool(done());
    };
    auto press = [&](QWidget *root, QString text) {
        for (auto b : root->findChildren<QPushButton *>())
            if (b->isVisible() && b->isEnabled() && b->text() == text) {
                b->click();
                pump();
                return true;
            }
        return false;
    };
    auto readLog = [](TaskRun *task) {
        QFile file(task->logFile);
        file.open(QFile::ReadOnly);
        return QString::fromUtf8(file.readAll());
    };
    LoadPlan plan;
    plan.count = 1;
    auto failed = new TaskRun({input}, broken, plan);
    failed->run();
    expect(waitUntil([&] { return failed->finished && failed->errorWindow; }), "automatic failure popup");
    expect(!failed->console && failed->logFile.contains("/log/压制日志/") &&
               readLog(failed).contains("not-a-valid-option"),
           "default dated failure log without console");
    expect(QRegularExpression(R"(^压制_\d{4}-\d{2}-\d{2}_\d{2}-\d{2}-\d{2}_[a-f0-9]{8}\.txt$)")
               .match(QFileInfo(failed->logFile).fileName())
               .hasMatch(),
           "log name includes date, seconds and batch ID");
    QRegularExpression stamp(R"(^\[\d{4}-\d\d-\d\d \d\d:\d\d:\d\d\.\d{6}[+-]\d\d:\d\d\] \[\+(\d+\.\d{6})s\] )");
    double previousTime = 0;
    for (const auto &line : readLog(failed).split('\n', Qt::SkipEmptyParts)) {
        auto match = stamp.match(line);
        if (!match.hasMatch() || match.captured(1).toDouble() < previousTime)
            expect(false, "per-line timestamp");
        previousTime = match.captured(1).toDouble();
    }
    expect(previousTime > 0, "microsecond log lines and monotonic elapsed time");
    bool hint = false, opener = false;
    for (auto label : failed->errorWindow->findChildren<QLabel *>())
        hint |= label->text().contains("压制日志和报错截图");
    for (auto b : failed->errorWindow->findChildren<QPushButton *>())
        opener |= b->text() == "打开日志";
    expect(hint && opener, "failure dialog offers log and screenshot guidance");
    failed->errorWindow->close();
    pump();
    auto clip = tmp.filePath("pause.mp4");
    expect(QProcess::execute(ff(), {"-v", "error", "-f", "lavfi", "-i", "testsrc2=s=640x360:r=30:d=12",
                                    "-preset", "ultrafast", "-c:v", "libx264", clip}) == 0,
           "pause fixture");
    auto session = new TaskRun({clip}, opts, plan);
    auto card = session->view(&interactive, false, [] {});
    card->setAttribute(Qt::WA_DontShowOnScreen);
    card->show();
    session->run();
    expect(!session->console && press(card, "控制台") && session->console, "console opt in");
    expect(waitUntil([&] {
               return session->console->findChild<QPlainTextEdit *>()->toPlainText().contains("x264_64") &&
                      TaskRun::running() == 1;
           }),
           "live console output");
    expect(stamp.match(session->console->findChild<QPlainTextEdit *>()->toPlainText()).hasMatch(),
           "console uses log timestamps");
    expect(press(session->console, "暂停") &&
               waitUntil([&] { return session->ctl.paused == 1 && TaskRun::running() == 0; }),
           "pause active encoder from console");
    session->console->close();
    pump();
    expect(!session->console && !session->finished && session->ctl.hold, "closing console keeps job");
    expect(waitUntil([&] { return press(card, "继续"); }) &&
               waitUntil([&] { return session->ctl.paused == 0 && TaskRun::running() == 1; }),
           "resume encoder from manager");
    session->openProgress(&interactive, [] {});
    expect(press(session->floating, "控制台") && session->console, "open console from detached view");
    QTimer::singleShot(50, [] {
        if (auto box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
            box->button(QMessageBox::Yes)->click();
    });
    expect(press(session->console, "终止") && waitUntil([&] { return session->finished; }) && session->ctl.stop,
           "terminate from console");
    expect(!QFileInfo::exists(tmp.filePath("pause_x264.mp4")) && readLog(session).contains("已请求终止"),
           "rollback and cancellation log");
    session->console->close();
    session->floating->close();
    delete card;
    pump();
    LoadPlan crowded;
    crowded.count = 4;
    crowded.lanes = 4;
    crowded.limit = 2;
    bool warned = false, split = false;
    QTimer::singleShot(40, [&] {
        if (auto d = qobject_cast<QDialog *>(a.activeModalWidget())) {
            for (auto b : d->findChildren<QPushButton *>())
                if (b->text() == "仍然开始" && b->isVisible())
                    warned = true;
            d->reject();
        }
    });
    expect(!confirmLaunch(&interactive, crowded, "load", split, [] {}) && warned,
           "overload warning and cancel");
    return 0;
}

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
        QThread::sleep(15);
        return 0;
    }
    QApplication a(argc, argv);
    a.setStyle("Fusion");
    if (a.arguments().value(1) == "--media-info")
        return emitReport(a.arguments().value(2));
    expect(syncRisk({{"FrameRate_Minimum", "29.970"}, {"FrameRate_Maximum", "31.001"}}), "VFR over 1 fps");
    expect(!syncRisk({{"FrameRate_Minimum", "29.970"}, {"FrameRate_Maximum", "30.970"}}),
           "VFR exact 1 fps boundary");
    expect(interlaced({{"field_order", "tt"}}) && bottomFirst({{"field_order", "bb"}}),
           "field order detection");
    expect(sourceDepth({{"pix_fmt", "yuv420p10le"}}) == 10, "10-bit detection");
    a.setStyleSheet(QString::fromUtf8(asset("light.qss")).replace("@ASSET", home() + "/assets"));
    QTemporaryDir tmp;
    Json profile = defaults();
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
    return 0;
}

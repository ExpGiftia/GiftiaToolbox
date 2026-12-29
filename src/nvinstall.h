#pragma once
#include "engine.h"
#include <QtWidgets>

namespace NvInstall {
inline QString install(const QString &file) {
    // Verify the exact copy passed to 7-Zip. Never replace a user's existing directory.
    const auto dest = home() + "/NVEnc";
    if (QFileInfo::exists(dest))
        return uiText("NVEnc 目录已存在。请先将原目录移出程序文件夹，再重新安装。");
    QTemporaryDir tmp(home() + "/.nv-install-XXXXXX");
    const auto archive = tmp.filePath("NVEncC.7z"), dir = tmp.filePath("files");
    if (!tmp.isValid() || !QFile::copy(file, archive))
        return uiText("无法复制安装包，请检查目录权限和剩余空间。");
    QFile input(archive);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!input.open(QFile::ReadOnly) || !hash.addData(&input) ||
        hash.result().toHex() != "f4eb5f73492685a628219e90ef01e58154319203ca338d191534b865512ea2a7")
        return uiText("SHA-256 不匹配。请从 rigaya 官方 9.45 发布页下载 NVEncC_9.45_x64.7z 原包。");
    input.close();
    QProcess p;
    p.start(tool("7za.exe"), {"x", "-y", "-o" + native(dir), native(archive)});
    if (!p.waitForStarted(5000) || !p.waitForFinished(180000)) {
        p.kill();
        p.waitForFinished();
        return uiText("解压失败。请检查 tools/7za.exe 和可用磁盘空间。");
    }
    if (p.exitStatus() != QProcess::NormalExit || p.exitCode() ||
        !QFileInfo(dir + "/NVEncC64.exe").isFile() || !QFileInfo(dir + "/avcodec-63.dll").isFile())
        return uiText("未完整解压 NVEncC 和运行库，安装已取消。");
    for (QString name : {"NVEnc_readme.txt", "NVEnc_license.txt"})
        if (!QFile::copy(home() + "/licenses/" + name, dir + "/" + name))
            return uiText("缺少上游许可说明或无法写入，安装已取消。");
    if (!QDir().rename(dir, dest))
        return uiText("无法保存到 NVEnc 目录，请检查权限及目录是否已存在。");
    return {};
}
inline bool setup(QWidget *owner) {
    QMessageBox box(owner);
    box.setWindowTitle(uiText("安装 rigaya NVEncC"));
    box.setTextFormat(Qt::PlainText);
    box.setText(uiText("请从 rigaya 官方发布页下载 NVEncC_9.45_x64.7z。"));
    box.setInformativeText(uiText("选择本地原包后将校验 SHA-256 并解压全部配套 DLL。请预留 1.3 GB 空间。") +
                           uiText("也可以手动完整解压到下方目录再重新检测。\n") +
                           native(QFileInfo(nv()).absolutePath()) + uiText("\n显卡编码需要兼容的 NVIDIA 显卡和驱动。"));
    auto download = box.addButton(uiText("官方下载"), QMessageBox::ActionRole);
    auto local = box.addButton(uiText("安装本地 7z"), QMessageBox::AcceptRole);
    auto folder = box.addButton(uiText("打开程序目录"), QMessageBox::ActionRole);
    auto check = box.addButton(uiText("重新检测"), QMessageBox::ActionRole);
    box.addButton(uiText("取消"), QMessageBox::RejectRole);
    box.setDefaultButton(local);
    for (;;) {
        box.exec();
        auto selected = box.clickedButton();
        if (selected == download) {
            if (!QDesktopServices::openUrl(QUrl(nvRelease())))
                QMessageBox::information(owner, uiText("官方下载"), nvRelease());
        } else if (selected == folder) {
            QDesktopServices::openUrl(QUrl::fromLocalFile(home()));
        } else if (selected == check) {
            if (QFileInfo(nv()).isFile())
                return true;
            QMessageBox::information(owner, uiText("没有检测到 NVEncC"), native(nv()));
        } else if (selected == local) {
            auto file = QFileDialog::getOpenFileName(owner, uiText("选择 rigaya 官方原包"), {}, "NVEncC (*.7z)");
            if (file.isEmpty())
                continue;
            QString error;
            QProgressDialog busy(uiText("正在校验并安装 NVEncC 和运行库…"), QString(), 0, 0, owner);
            busy.setWindowTitle(uiText("安装 NVEncC"));
            busy.setWindowFlags(Qt::Dialog | Qt::CustomizeWindowHint | Qt::WindowTitleHint);
            busy.setCancelButton(nullptr);
            busy.setWindowModality(Qt::ApplicationModal);
            busy.show();
            QEventLoop loop;
            auto worker = QThread::create([&] { error = install(file); });
            QObject::connect(worker, &QThread::finished, &loop, &QEventLoop::quit);
            worker->start();
            loop.exec();
            worker->wait();
            delete worker;
            busy.close();
            if (error.isEmpty()) {
                QMessageBox::information(owner, uiText("安装完成"), uiText("已校验并安装 NVEncC 9.45 和配套 DLL。"));
                return true;
            }
            QMessageBox::warning(owner, uiText("未安装 NVEncC"), error);
        } else {
            return false;
        }
    }
}
} // namespace NvInstall

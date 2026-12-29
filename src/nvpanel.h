#pragma once
#include <QtWidgets>
#include "engine.h"

inline QString nvQuery(Args args) {
    QProcess p;
    p.setProcessChannelMode(QProcess::MergedChannels);
    p.start(nv(), args);
    if (!p.waitForStarted(4000))
        return p.errorString();
    if (!p.waitForFinished(12000)) {
        p.kill();
        p.waitForFinished();
        return uiText("查询超时");
    }
    return QString::fromUtf8(p.readAll()).remove('\r');
}
inline QMap<QString, QString> nvCatalog() {
    auto help = nvQuery({"--help"}), options = nvQuery({"--option-list"});
    QMap<QString, QString> result;
    for (QString line : options.split('\n'))
        if (line.startsWith("--"))
            result[line.trimmed()] = "";
    QRegularExpression re(R"(^(?:-\S+[, ]\s*| {1,4})(--[a-zA-Z0-9_-]+))");
    QString key;
    for (auto s : help.split('\n')) {
        auto match = re.match(s);
        if (match.hasMatch())
            key = match.captured(1);
        if (!key.isEmpty())
            result[key] += s + "\n";
    }
    return result;
}
inline bool nvPanel(QWidget *owner, Json &cfg) {
    QDialog d(owner);
    d.setWindowTitle(uiText("rigaya NVEncC  ·  完整选项"));
    d.resize(940, 685);
    auto root = new QVBoxLayout(&d);
    root->setContentsMargins(20, 20, 20, 20);
    root->setSpacing(12);
    const auto catalog = nvCatalog();
    auto heading = new QLabel("NVEncC  /  " + QString::number(catalog.size()) + uiText(" 个选项"));
    heading->setObjectName("h2");
    auto top = new QHBoxLayout;
    root->addLayout(top);
    top->addWidget(heading);
    top->addStretch();
    auto cat = new QComboBox;
    cat->addItems({uiText("全部功能"), uiText("视频处理 VPP"), uiText("音频与字幕"), uiText("色彩与 HDR"), uiText("设备与诊断"), uiText("其余选项")});
    top->addWidget(cat);
    auto search = new QLineEdit;
    search->setPlaceholderText(uiText("搜索参数、说明或关键词"));
    search->setClearButtonEnabled(true);
    top->addWidget(search, 1);
    auto center = new QHBoxLayout;
    root->addLayout(center, 1);
    auto list = new QListWidget;
    list->setMinimumWidth(280);
    list->setStyleSheet(
        "QListWidget::item {padding:5px 8px;margin:1px;border-radius:4px;font-family:Consolas;}");
    center->addWidget(list, 2);
    auto right = new QVBoxLayout;
    center->addLayout(right, 4);
    auto help = new QPlainTextEdit;
    help->setReadOnly(true);
    right->addWidget(help, 1);
    auto tools = new QHBoxLayout;
    right->addLayout(tools);
    auto value = new QLineEdit;
    value->setPlaceholderText(uiText("参数值  ·  开关项留空，路径含空格请加双引号"));
    tools->addWidget(value, 1);
    auto insert = new QPushButton(uiText("加入参数"));
    tools->addWidget(insert);
    auto parameters = new QPlainTextEdit(cfg["gpuExtra"].toString());
    parameters->setFixedHeight(105);
    root->addWidget(
        new QLabel(uiText("附加参数  ·  可直接编辑或粘贴。需要完整控制码率、音轨和封装时，使用原生模式。")));
    root->addWidget(parameters);
    auto bottom = new QHBoxLayout;
    root->addLayout(bottom);
    auto raw = new QCheckBox(uiText("原生模式  ·  仅自动补齐输入、输出和 AVS 管道"));
    raw->setChecked(cfg["rawNv"].toBool());
    bottom->addWidget(raw);
    bottom->addStretch();
    auto cancel = new QPushButton(uiText("取消")), save = new QPushButton(uiText("应用参数"));
    save->setObjectName("primary");
    bottom->addWidget(cancel);
    bottom->addWidget(save);
    QObject::connect(save, &QPushButton::clicked, &d, &QDialog::accept);
    QObject::connect(cancel, &QPushButton::clicked, &d, &QDialog::reject);
    auto filter = [&] {
        list->clear();
        for (auto i = catalog.begin(); i != catalog.end(); ++i) {
            auto k = i.key();
            auto query = search->text().trimmed();
            int group = k.startsWith("--vpp-")                                                             ? 1
                        : k.contains(QRegularExpression("audio|sub|chapter|attachment"))                   ? 2
                        : k.contains(QRegularExpression("color|transfer|hdr|dovi|max-cll|master-display")) ? 3
                        : k.startsWith("--check") || k == "--help" || k == "--version" || k == "--option-list"
                            ? 4
                            : 5;
            if (cat->currentIndex() && group != cat->currentIndex())
                continue;
            if (!(k + " " + i.value()).contains(query, Qt::CaseInsensitive))
                continue;
            list->addItem(k);
        }
        list->setCurrentRow(0);
    };
    auto diagnostic = [](QString s) {
        return s.startsWith("--check-") || s == "--version" || s == "--help" || s == "--option-list";
    };
    QObject::connect(list, &QListWidget::currentTextChanged, &d, [&](QString k) {
        help->setPlainText(catalog.value(k).trimmed().isEmpty() ? k + uiText("\n请参阅当前版本的 NVEncC 选项文档。")
                                                                : catalog.value(k).trimmed());
        value->clear();
        insert->setText(diagnostic(k) ? uiText("执行查询") : uiText("加入参数"));
        insert->setEnabled(!k.isEmpty() && k != "--input" && k != "--output");
    });
    QObject::connect(search, &QLineEdit::textChanged, &d, filter);
    QObject::connect(cat, &QComboBox::currentIndexChanged, &d, filter);
    QObject::connect(insert, &QPushButton::clicked, &d, [&] {
        if (!list->currentItem())
            return;
        auto k = list->currentItem()->text(), s = value->text().trimmed();
        if (diagnostic(k)) {
            help->setPlainText(nvQuery(Args{k} + QProcess::splitCommand(s)));
            return;
        }
        parameters->appendPlainText((k + " " + s).trimmed());
        value->clear();
    });
    filter();
    search->setFocus();
    if (d.exec() != QDialog::Accepted)
        return false;
    cfg["gpuExtra"] = parameters->toPlainText().trimmed();
    cfg["rawNv"] = raw->isChecked();
    return true;
}

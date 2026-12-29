#pragma once
#include "engine.h"
#include <QtWidgets>

namespace Presets {
inline QString path() {
    return home() + "/presets.json";
}
inline Json read() {
    QFile f(path());
    if (!f.open(QFile::ReadOnly))
        return {};
    return QJsonDocument::fromJson(f.readAll()).object()["presets"].toObject();
}
inline QByteArray encode(const Json &bank) {
    return QJsonDocument(Json{{"format", "GiftiaToolbox"}, {"version", 1}, {"presets", bank}}).toJson();
}
inline bool write(const QString &file, const Json &bank) {
    QSaveFile out(file);
    auto bytes = encode(bank);
    return out.open(QFile::WriteOnly) && out.write(bytes) == bytes.size() && out.commit();
}
inline Json filter(Json o) {
    // Keep file locations, scripts, cached analysis and metadata out of exchanged profiles.
    static const Args allowed = {
        "mode",     "cpu",         "crf",       "rate",    "abr",        "audio",     "threads",  "extra",
        "custom",   "w",           "h",         "source",  "size",       "fps",       "nvRate",   "nvDecode",
        "quality",  "timeout",     "also",      "cap",     "hevc",       "hevcExtra", "gpuExtra", "rawNv",
        "priority", "followDepth", "container", "avs",     "avsSource",  "classic",   "subMode",  "subRenderer",
        "preCfr",   "cfrRate",     "scan",      "prAudio", "scriptSound"};
    Json result;
    for (auto k : allowed) {
        if (!o.contains(k))
            continue;
        if (o[k].isString() && o[k].toString().contains(QRegularExpression(R"(([a-zA-Z]:[\\/]|\\\\|file://))")))
            continue;
        if (k == "also") {
            QJsonArray names;
            for (auto x : o[k].toArray())
                if (QRegularExpression(R"(^x264[\w.-]*\.exe$)").match(x.toString()).hasMatch() &&
                    !names.contains(x))
                    names.append(x);
            result[k] = names;
            continue;
        }
        if (o[k].isBool() || o[k].isDouble() || o[k].isString())
            result[k] = o[k];
    }
    if (result["avs"] == "paste")
        result["avs"] = "off";
    if (result["subMode"] == "manual")
        result["subMode"] = "off";
    if (result["mode"] == "custom" && !result.contains("custom"))
        result["mode"] = "crf";
    if (!result.contains("gpuExtra"))
        result["rawNv"] = false;
    return result;
}
inline bool valid(Json bank) {
    if (bank.isEmpty() || bank.size() > 500)
        return false;
    for (auto it = bank.begin(); it != bank.end(); ++it) {
        auto o = it.value().toObject();
        if (it.key().trimmed().isEmpty() || it.key().size() > 80 ||
            !Args{"crf", "abr", "uhd", "bili", "x265", "nv7000", "nv10000", "nvFast", "nvBili", "custom"}
                 .contains(o["mode"].toString()))
            return false;
    }
    return true;
}
inline QStringList choose(QWidget *owner, Json bank, QString title) {
    QDialog d(owner);
    d.setWindowTitle(title);
    d.resize(500, 460);
    auto l = new QVBoxLayout(&d);
    l->setContentsMargins(18, 18, 18, 18);
    auto all = new QCheckBox(uiText("全选"));
    l->addWidget(all);
    auto list = new QListWidget;
    l->addWidget(list, 1);
    for (QString key : bank.keys()) {
        auto item = new QListWidgetItem(key + "   ·   " + bank[key].toObject()["mode"].toString(), list);
        item->setData(Qt::UserRole, key);
        item->setCheckState(Qt::Checked);
    }
    all->setChecked(true);
    QObject::connect(all, &QCheckBox::clicked, list, [list](bool on) {
        for (int i = 0; i < list->count(); i++)
            list->item(i)->setCheckState(on ? Qt::Checked : Qt::Unchecked);
    });
    auto box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    box->button(QDialogButtonBox::Ok)->setText(uiText("确定"));
    box->button(QDialogButtonBox::Cancel)->setText(uiText("取消"));
    QObject::connect(box, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    QObject::connect(box, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    l->addWidget(box);
    Args names;
    if (d.exec() == QDialog::Accepted)
        for (int i = 0; i < list->count(); i++)
            if (list->item(i)->checkState() == Qt::Checked)
                names << list->item(i)->data(Qt::UserRole).toString();
    return names;
}
} // namespace Presets

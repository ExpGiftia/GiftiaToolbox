#pragma once
#include <QtCore>
#include <atomic>

namespace Language {
inline const QStringList codes = {"zh-Hans", "zh-Hant", "en", "ja"};
inline const QStringList names = {"简体中文", "繁體中文", "English", "日本語"};
inline const QList<QJsonObject> &strings() {
    static const auto tables = [] {
        QList<QJsonObject> result;
        for (const auto &code : codes) {
            QFile f(QCoreApplication::applicationDirPath() + "/languages/" + code + ".json");
            result << (f.open(QFile::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject());
        }
        return result;
    }();
    return tables;
}
inline std::atomic_int &index() {
    static std::atomic_int value(qMax(0, int(codes.indexOf(QSettings(
        QCoreApplication::applicationDirPath() + "/config/settings.ini", QSettings::IniFormat)
        .value("language").toString()))));
    return value;
}
inline QString lookup(const QString &text, int language) {
    if (!language) return text;
    const auto key = text.trimmed();
    auto value = strings().at(language).value(key).toString();
    if (value.isEmpty()) return text;
    auto start = text.indexOf(key);
    return text.left(start) + value + text.mid(start + key.size());
}
// Only GUI-thread widgets subscribe. Worker threads use the atomic language index.
class Changes final : public QObject {
    Q_OBJECT
  public:
    static Changes &instance() {
        static Changes events;
        return events;
    }
  signals:
    void changed();
};
class Buttons final : public QTranslator {
public:
    bool isEmpty() const override { return false; }
    QString translate(const char *context, const char *source, const char *, int) const override {
        if (qstrcmp(context, "QPlatformTheme") && qstrcmp(context, "QDialogButtonBox")) return {};
        static const QMap<QString, QString> buttons = {{"OK","确定"},{"Cancel","取消"},{"Close","关闭"},
            {"Yes","是"},{"No","否"},{"Open","打开"}};
        auto key = buttons.value(QString::fromUtf8(source).remove('&'));
        return key.isEmpty() ? QString() : lookup(key, index());
    }
};
}
inline QString uiText(const QString &s) { return Language::lookup(s, Language::index()); }

#include "UiLanguage.h"

#include <QCoreApplication>
#include <QDir>
#include <QLibraryInfo>
#include <QLocale>
#include <QTranslator>

namespace UiLanguage {

QStringList qtTranslationDirs()
{
    return {QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("translations")),
            QLibraryInfo::path(QLibraryInfo::TranslationsPath)};
}

QString installQtSpanish(QCoreApplication& app, const QStringList& dirs)
{
    for (const QString& dir : dirs) {
        auto* translator = new QTranslator(&app);
        if (translator->load(QStringLiteral("qtbase_es"), dir)) {
            app.installTranslator(translator);
            return translator->filePath();
        }
        delete translator;
    }
    return QString();
}

bool install(QCoreApplication& app, const QString& language, const QString& englishFile)
{
    if (language != QLatin1String("en")) {
        if (QLocale().language() != QLocale::Spanish)
            QLocale::setDefault(QLocale(QLocale::Spanish, QLocale::Colombia));
        return !installQtSpanish(app).isEmpty();
    }
    auto* translator = new QTranslator(&app);
    if (!translator->load(englishFile)) {
        delete translator;
        installQtSpanish(app);
        return false;
    }
    app.installTranslator(translator);
    QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
    return true;
}

} // namespace UiLanguage

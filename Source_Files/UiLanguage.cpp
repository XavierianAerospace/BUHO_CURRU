#include "UiLanguage.h"

#include <QCoreApplication>
#include <QDir>
#include <QLibraryInfo>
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

} // namespace UiLanguage

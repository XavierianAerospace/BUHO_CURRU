#ifndef UILANGUAGE_H
#define UILANGUAGE_H

#include <QString>
#include <QStringList>

class QCoreApplication;

// Idioma de la interfaz (UI-11). Los textos propios ya están en español; lo que
// salía en inglés eran los de Qt: los botones estándar de los diálogos («Yes», «No»,
// «Cancel», «OK»), los menús contextuales de los campos de texto y los diálogos de
// Qt. Se carga la traducción de Qt al español (qtbase_es.qm), que el paquete instala
// en translations\ junto al ejecutable.
namespace UiLanguage {

// Carpetas donde se busca qtbase_es.qm, por orden: translations\ junto al
// ejecutable (paquete) y la de la instalación de Qt (compilación de desarrollo).
QStringList qtTranslationDirs();

// Instala la traducción de Qt al español. Devuelve la ruta del archivo cargado, o
// vacío si no se encontró (la interfaz sigue funcionando, con esos textos en inglés).
QString installQtSpanish(QCoreApplication& app, const QStringList& dirs = qtTranslationDirs());

// Idioma de la interfaz (ui.language, 2026-12-26): "es", los textos del código y
// los de Qt en español; "en", la traducción translations/xae003_en.ts, compilada en
// el ejecutable (:/i18n/xae003_en.qm), con números en formato inglés. Se instala
// antes de crear ninguna ventana. Devuelve false si falta la traducción pedida; la
// interfaz sale entonces en español. Los errores técnicos del registro y del disco
// siguen en español.
bool install(QCoreApplication& app, const QString& language, const QString& englishFile = QStringLiteral(":/i18n/xae003_en.qm"));

} // namespace UiLanguage

#endif // UILANGUAGE_H

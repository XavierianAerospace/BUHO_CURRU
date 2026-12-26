#include "DeploymentCheck.h"

#include "ExternalViewers.h"
#include "SerialConfigDialog.h"
#include "VideoManager.h"
#include "core/config/AppConfig.h"
#include "infrastructure/storage/DataPaths.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QImageReader>
#include <QLibraryInfo>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QSaveFile>
#include <QStyle>
#include <QSysInfo>
#include <QTemporaryFile>
#include <QApplication>

namespace DeploymentCheck {

namespace {

Item ok(const QString& name, const QString& detail) { return {name, Status::Ok, detail}; }
Item warn(const QString& name, const QString& detail) { return {name, Status::Warning, detail}; }
Item fail(const QString& name, const QString& detail) { return {name, Status::Failed, detail}; }

QString statusText(Status s)
{
    switch (s) {
    case Status::Ok: return QStringLiteral("OK");
    case Status::Warning: return QStringLiteral("AVISO");
    case Status::Failed: return QStringLiteral("FALLO");
    }
    return QString();
}

} // namespace

QVector<Item> run(const AppConfig& config)
{
    QVector<Item> items;
    items << ok("Versión", QStringLiteral("XAE_003_Telemetry %1 · Qt %2 (compilado con %3) · %4")
                               .arg(QCoreApplication::applicationVersion(), QString::fromLatin1(qVersion()),
                                    QStringLiteral(QT_VERSION_STR), QSysInfo::prettyProductName()));
    // Si una DLL de Qt faltara, el proceso no habría llegado hasta aquí.
    items << (QString::fromLatin1(qVersion()) == QStringLiteral(QT_VERSION_STR)
                  ? ok("Bibliotecas de Qt", "cargadas, misma versión que la de compilación")
                  : warn("Bibliotecas de Qt", "versión distinta de la de compilación"));
    const QString platform = QGuiApplication::platformName();
    items << (platform.isEmpty() ? fail("Plugin de plataforma", "ninguno")
                                 : ok("Plugin de plataforma", platform));
    if (auto* app = qobject_cast<QApplication*>(QCoreApplication::instance()); app && app->style())
        items << ok("Estilo", app->style()->name());
    // UI-11: la traducción de Qt (botones estándar de los diálogos en español).
    const QString si = QCoreApplication::translate("QPlatformTheme", "&Yes");
    items << (si != QStringLiteral("&Yes") ? ok("Traducción de Qt", QStringLiteral("español (%1)").arg(si))
                                          : warn("Traducción de Qt", "falta translations/qtbase_es.qm: botones en inglés"));

    const QList<QByteArray> formats = QImageReader::supportedImageFormats();
    items << (formats.contains("gif") ? ok("Lector GIF", "disponible (pantalla de inicio)")
                                      : fail("Lector GIF", "falta imageformats/qgif.dll"));
    items << (formats.contains("png") ? ok("Lector PNG", "disponible") : fail("Lector PNG", "no disponible"));

    QStringList missing;
    for (const char* res : {":/assets/logo_xae.png", ":/assets/Inicio.gif", ":/assets/Menu.png"})
        if (!QFile::exists(QString::fromLatin1(res)))
            missing << QString::fromLatin1(res);
    items << (missing.isEmpty() ? ok("Recursos compilados", "logo, pantalla de inicio y menú")
                                : fail("Recursos compilados", "faltan " + missing.join(", ")));

    const QString root = DataPaths::dataRoot();
    {
        QDir().mkpath(root);
        QTemporaryFile probe(root + "/selftest-XXXXXX");
        items << (probe.open() ? ok("Carpeta de datos", QDir::toNativeSeparators(root) + " (escribible)")
                               : fail("Carpeta de datos", QDir::toNativeSeparators(root) + " no es escribible"));
    }

    {
        QOffscreenSurface surface;
        surface.create();
        QOpenGLContext context;
        if (context.create() && context.makeCurrent(&surface)) {
            const auto* version = reinterpret_cast<const char*>(context.functions()->glGetString(GL_VERSION));
            const auto* renderer = reinterpret_cast<const char*>(context.functions()->glGetString(GL_RENDERER));
            items << ok("OpenGL", QStringLiteral("%1 · %2").arg(QString::fromLatin1(version ? version : "?"),
                                                                 QString::fromLatin1(renderer ? renderer : "?")));
            context.doneCurrent();
        } else {
            items << warn("OpenGL", "no se pudo crear un contexto: la vista 3D y el video no se dibujarán");
        }
    }

    items << ok("Puertos serie", QStringLiteral("%1 encontrados").arg(SerialConfigDialog::availablePorts().size()));

    const QString ffmpeg = VideoManager(0, config.ffmpegPath()).findFfmpegExecutable();
    items << (ffmpeg.isEmpty() ? warn("ffmpeg", "no encontrado: sin video (video.ffmpegPath o FRECCIA_FFMPEG_PATH)")
                               : ok("ffmpeg", QDir::toNativeSeparators(ffmpeg)));
    const QString viewer = ExternalViewers::findLegacyViewer(config);
    items << (viewer.isEmpty() ? warn("Visor (mapa 3D y ángulo de ataque)", "no encontrado (viewer.path o BUHO_VIEWER_PATH)")
                               : ok("Visor (mapa 3D y ángulo de ataque)", QDir::toNativeSeparators(viewer)));

    // Mapa 3D: opcional (sin él, el visor se abre y explica qué falta).
    if (!config.mapUrl().isEmpty()) {
        items << ok("Mapa 3D (servidor)", QStringLiteral("map.url = %1").arg(config.mapUrl()));
    } else {
        const ExternalViewers::OfflineMap map = ExternalViewers::findOfflineMap(config);
        items << (map.problem.isEmpty()
                      ? ok("Mapa 3D (servidor)", map.executable.isEmpty()
                                  ? QStringLiteral("%1 con %2").arg(QDir::toNativeSeparators(map.script),
                                                                   QDir::toNativeSeparators(map.python))
                                  : QDir::toNativeSeparators(map.executable))
                      : warn("Mapa 3D (servidor)", map.problem));
        const QString mbtiles = ExternalViewers::findMbtiles(config);
        const QFileInfo tiles(mbtiles);
        items << (tiles.isFile()
                      ? ok("Mapa 3D (.mbtiles)", QStringLiteral("%1 (%2 GB)")
                                                     .arg(QDir::toNativeSeparators(mbtiles))
                                                     .arg(double(tiles.size()) / (1024.0 * 1024.0 * 1024.0), 0, 'f', 1))
                      : warn("Mapa 3D (.mbtiles)", mbtiles.isEmpty()
                                                       ? QStringLiteral("no hay ninguno en el Escritorio ni en map.mbtiles")
                                                       : QStringLiteral("no existe: %1").arg(mbtiles)));
    }
    return items;
}

bool passed(const QVector<Item>& items)
{
    for (const Item& i : items)
        if (i.status == Status::Failed)
            return false;
    return true;
}

QString report(const QVector<Item>& items)
{
    QString out = QStringLiteral("Autodiagnóstico de XAE_003_Telemetry\n");
    for (const Item& i : items)
        out += QStringLiteral("[%1] %2: %3\n").arg(statusText(i.status), i.name, i.detail);
    out += passed(items) ? QStringLiteral("Resultado: correcto\n") : QStringLiteral("Resultado: FALLO\n");
    return out;
}

bool writeReport(const QVector<Item>& items, const QString& path)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;
    file.write(report(items).toUtf8());
    return file.commit();
}

} // namespace DeploymentCheck

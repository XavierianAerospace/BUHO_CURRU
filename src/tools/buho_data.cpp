// buho_data: herramientas sobre las sesiones guardadas (Etapa 3, ADR-0004).
//
//   buho_data reprocess <sesión> [--rules <archivo.json>] [--out <carpeta>]
//       Vuelve a procesar el raw.log de una sesión con el parser y las reglas de
//       calidad. Sin --rules usa las reglas guardadas en su manifest.json: el
//       samples.csv resultante es idéntico al original (reproceso determinista).
//   buho_data convert <archivo.csv> [--rules <archivo.json>] [--out <carpeta>]
//       Convierte un CSV de un formato anterior (o samples-v1) en una sesión v1.
//   buho_data export <sesión|archivo.csv> [--out <archivo.csv>] [--keep-invalid]
//       Exporta al CSV de 17 columnas anterior a la Etapa 1.
//
// --rules es un archivo con la forma de un perfil ({"quality": {...}}, parcial):
// se aplica sobre config/defaults.json. Nada se sobrescribe: si la salida existe,
// la orden falla. Código de salida: 0 bien, 1 error, 2 uso incorrecto.
#include "core/config/AppConfig.h"
#include "core/quality/QualityRules.h"
#include "infrastructure/storage/DataPaths.h"
#include "infrastructure/storage/SessionTools.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QTextStream>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace {

QTextStream& out()
{
    static QTextStream s(stdout);
    return s;
}

QTextStream& err()
{
    static QTextStream s(stderr);
    return s;
}

int usage(const QCommandLineParser& cli, const QString& problem)
{
    err() << problem << "\n\n" << cli.helpText();
    err().flush();
    return 2;
}

// Reglas: --rules sobre defaults.json; sin --rules, `fallback`.
bool rulesFrom(const QCommandLineParser& cli, const QString& option, const QualityRules& fallback,
               QualityRules* rules)
{
    if (!cli.isSet(option)) {
        *rules = fallback;
        return true;
    }
    AppConfig config;
    QStringList warnings;
    if (!config.applyFile(QStringLiteral("reglas"), cli.value(option), &warnings) && warnings.isEmpty())
        warnings << QStringLiteral("no se encontró %1").arg(cli.value(option));
    for (const QString& w : std::as_const(warnings))
        err() << "aviso: " << w << "\n";
    if (!warnings.isEmpty())
        return false;   // unas reglas a medias no se aplican: se corrige el archivo
    *rules = QualityRules::fromConfig(config);
    return true;
}

int report(const SessionTools::Result& r)
{
    for (const QString& w : r.warnings)
        err() << "aviso: " << w << "\n";
    if (!r.ok) {
        err() << "error: " << r.error << "\n";
        return 1;
    }
    out() << "salida: " << QDir::toNativeSeparators(r.output) << "\n";
    if (!r.sessionId.isEmpty())
        out() << "sesion: " << r.sessionId << "\n";
    if (r.rawLines > 0)
        out() << "lineas: " << r.rawLines << "\n";
    out() << "muestras: " << r.samples << "\n";
    if (r.skipped > 0)
        out() << "omitidas: " << r.skipped << "\n";
    return 0;
}

} // namespace

int main(int argc, char* argv[])
{
#ifdef Q_OS_WIN
    SetConsoleOutputCP(CP_UTF8);
#endif
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("BUHO_CURRU"));   // carpeta de datos

    QCommandLineParser cli;
    cli.setApplicationDescription(QStringLiteral(
        "Herramientas de datos de XAE_003_Telemetry.\n"
        "  reprocess <sesión>      reprocesa raw.log (mismas reglas: mismo samples.csv)\n"
        "  convert <archivo.csv>   convierte un CSV antiguo en una sesión v1\n"
        "  export <sesión|csv>     exporta al CSV de 17 columnas anterior a la Etapa 1"));
    cli.addHelpOption();
    cli.addPositionalArgument(QStringLiteral("orden"), QStringLiteral("reprocess, convert o export"));
    cli.addPositionalArgument(QStringLiteral("entrada"), QStringLiteral("carpeta de sesión o archivo CSV"));
    const QString rulesOption = QStringLiteral("rules");
    const QString outOption = QStringLiteral("out");
    const QString keepOption = QStringLiteral("keep-invalid");
    cli.addOptions({
        {rulesOption, QStringLiteral("Reglas de calidad: archivo con la forma de un perfil ({\"quality\": ...})."),
         QStringLiteral("archivo.json")},
        {outOption, QStringLiteral("Carpeta (reprocess, convert) o archivo (export) de salida; no debe existir."),
         QStringLiteral("ruta")},
        {keepOption, QStringLiteral("export: escribe también los valores inválidos (por defecto, vacíos).")},
    });
    cli.process(app);

    const QStringList args = cli.positionalArguments();
    if (args.size() != 2)
        return usage(cli, QStringLiteral("Se esperan una orden y una entrada."));
    const QString command = args[0];
    const QString input = QDir::cleanPath(QFileInfo(args[1]).absoluteFilePath());
    const QString name = QFileInfo(input).completeBaseName();

    if (command == QLatin1String("reprocess")) {
        QStringList warnings;
        const QualityRules stored = SessionTools::manifestRules(SessionTools::readManifest(input), &warnings);
        QualityRules rules;
        if (!rulesFrom(cli, rulesOption, stored, &rules))
            return 1;
        if (!cli.isSet(rulesOption)) {
            for (const QString& w : std::as_const(warnings))
                err() << "aviso: " << w << "\n";
        }
        const QString target = cli.isSet(outOption)
            ? cli.value(outOption)
            : input + QStringLiteral("_reproceso_") + rules.sha256().left(8);
        out() << "reglas: " << rules.sha256() << "\n";
        return report(SessionTools::reprocess(input, rules, QDir::cleanPath(QFileInfo(target).absoluteFilePath())));
    }
    if (command == QLatin1String("convert")) {
        QualityRules rules;
        if (!rulesFrom(cli, rulesOption, QualityRules(), &rules))
            return 1;
        const QString target = cli.isSet(outOption)
            ? cli.value(outOption)
            : DataPaths::sessionsDir() + QLatin1Char('/') + name + QStringLiteral("_convertida");
        out() << "reglas: " << rules.sha256() << "\n";
        return report(SessionTools::convertLegacy(input, rules, QDir::cleanPath(QFileInfo(target).absoluteFilePath())));
    }
    if (command == QLatin1String("export")) {
        const QString base = QFileInfo(input).isDir() ? input : QFileInfo(input).absolutePath() + QLatin1Char('/') + name;
        const QString target = cli.isSet(outOption) ? cli.value(outOption) : base + QStringLiteral("_legacy17.csv");
        return report(SessionTools::exportLegacy17(input, QFileInfo(target).absoluteFilePath(), cli.isSet(keepOption)));
    }
    return usage(cli, QStringLiteral("Orden desconocida: %1").arg(command));
}

// AppConfig (src/core/config) — Etapa 2, ADR-0008 (COM-05, COM-06, COM-09, COD-07,
// DAT-17).
//
// Antes los puertos, rutas y umbrales estaban dispersos en el código o en
// variables de entorno sueltas, y el puerto serie volvía a COM3 en cada
// arranque. Ahora hay una sola configuración por capas con esquema. Estas
// pruebas comprueban el orden de las capas, que nada inválido se aplique en
// silencio, que el archivo del usuario se conserve al guardar y que el esquema
// (config/config.schema.json), los valores por defecto y el código coinciden.
#include "core/config/AppConfig.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcessEnvironment>
#include <QTemporaryDir>
#include <QtTest>

#include <cmath>
#include <functional>

namespace {

QByteArray readFile(const QString& path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

QJsonObject readJson(const QString& path)
{
    return QJsonDocument::fromJson(readFile(path)).object();
}

void writeFile(const QString& path, const QByteArray& content)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(content);
}

// {"a": {"b": v}} a partir de "a.b".
QJsonObject layerFor(const QString& dotted, const QJsonValue& v)
{
    const QStringList parts = dotted.split('.');
    QJsonValue current = v;
    for (int i = int(parts.size()) - 1; i >= 0; --i)
        current = QJsonObject{{parts[i], current}};
    return current.toObject();
}

// Aplica un único valor y devuelve si se aceptó (sin avisos y con el valor puesto).
bool accepts(const QString& key, const QJsonValue& v)
{
    AppConfig config;
    QStringList warnings;
    config.applyObject("prueba", layerFor(key, v), &warnings);
    return warnings.isEmpty() && config.value(key) == v;
}

QProcessEnvironment emptyEnvironment()
{
    return QProcessEnvironment();
}

QString schemaPath() { return QStringLiteral(BUHO_SOURCE_DIR "/config/config.schema.json"); }
QString defaultsPath() { return QStringLiteral(BUHO_SOURCE_DIR "/config/defaults.json"); }

// Nodo del esquema con su referencia interna (#/$defs/...) resuelta; las claves
// junto a $ref (la descripción de cada campo) se conservan.
QJsonObject resolved(const QJsonObject& node)
{
    const QString ref = node.value("$ref").toString();
    if (!ref.startsWith("#/$defs/"))
        return node;
    QJsonObject out = readJson(schemaPath()).value("$defs").toObject().value(ref.mid(8)).toObject();
    for (auto it = node.begin(); it != node.end(); ++it)
        if (it.key() != "$ref")
            out.insert(it.key(), it.value());
    return out;
}

// Recorre las hojas del esquema: fn(clave con puntos, esquema de la hoja).
void forEachLeaf(const QJsonObject& schema, const QString& prefix,
                 const std::function<void(const QString&, const QJsonObject&)>& fn)
{
    const QJsonObject properties = schema.value("properties").toObject();
    for (auto it = properties.begin(); it != properties.end(); ++it) {
        const QString key = prefix.isEmpty() ? it.key() : prefix + '.' + it.key();
        const QJsonObject sub = resolved(it.value().toObject());
        if (sub.value("type").toString() == "object")
            forEachLeaf(sub, key, fn);
        else
            fn(key, sub);
    }
}

// Un valor válido de cada tipo distinto al de la hoja (para probar el rechazo).
QJsonValue wrongTypeFor(const QString& type)
{
    if (type == "string")
        return 5;
    return QStringLiteral("texto");
}

} // namespace

class TestAppConfig : public QObject
{
    Q_OBJECT

private slots:
    void defaultsAreCompiledFromTheRepositoryFile()
    {
        QByteArray file = readFile(defaultsPath());
        QVERIFY(!file.isEmpty());
        QByteArray compiled = AppConfig::defaultsJson();
        file.replace("\r\n", "\n");
        compiled.replace("\r\n", "\n");
        QCOMPARE(compiled, file);
    }

    void defaultValues()
    {
        const AppConfig config;
#ifdef Q_OS_WIN
        QCOMPARE(config.serialPort(), QString("COM3"));   // "port": "" = valor de la plataforma
#else
        QCOMPARE(config.serialPort(), QString("/dev/pts/3"));
#endif
        QCOMPARE(config.serialBaud(), 115200);
        QCOMPARE(config.topicBind(), QString("127.0.0.1"));
        QCOMPARE(config.topicPort(), quint16(5000));
        QCOMPARE(config.videoPorts(), (QList<quint16>{5600, 5601, 5602, 5603}));
        QCOMPARE(config.videoBind(), QString("127.0.0.1"));   // SEG-03: solo este equipo, como antes
        QCOMPARE(config.pressureWarn(), (std::pair<double, double>(800.0, 1200.0)));
        QCOMPARE(config.pressureCrit(), (std::pair<double, double>(700.0, 1300.0)));
        QCOMPARE(config.signalTimeoutMs(), 30000);
        QVERIFY(config.dataDir().isEmpty());
        QCOMPARE(config.sourceOf("serial.baud"), QString("por defecto"));
    }

    // Orden: por defecto < perfil < usuario < entorno < argumentos.
    void layersApplyInOrder()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        QDir(tmp.path()).mkpath("profiles");
        writeFile(tmp.filePath("profiles/lab.json"), R"({"serial": {"baud": 57600, "port": "COM9"}, "topic": {"port": 5001}})");
        writeFile(tmp.filePath("user.json"), R"({"version": 1, "serial": {"port": "COM5"}, "topic": {"port": 5002}})");

        AppConfig::LoadRequest request;
        request.profile = "lab";
        request.profileDirs = {tmp.filePath("profiles")};
        request.userFile = tmp.filePath("user.json");
        request.environment = emptyEnvironment();
        request.environment.insert("BUHO_TOPIC_PORT", "5003");
        request.assignments = {"session.signalTimeoutS=5"};
        QStringList warnings;
        const AppConfig config = AppConfig::load(request, &warnings);
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));

        QCOMPARE(config.serialBaud(), 57600);              // perfil
        QVERIFY(config.sourceOf("serial.baud").startsWith("perfil lab"));
        QCOMPARE(config.serialPort(), QString("COM5"));    // el usuario gana al perfil
        QVERIFY(config.sourceOf("serial.port").startsWith("usuario"));
        QCOMPARE(config.topicPort(), quint16(5003));       // el entorno gana al usuario
        QCOMPARE(config.sourceOf("topic.port"), QString("entorno"));
        QCOMPARE(config.signalTimeoutMs(), 5000);          // argumentos
        QCOMPARE(config.sourceOf("session.signalTimeoutS"), QString("argumentos"));

        request.assignments << "topic.port=5004";
        const AppConfig withArgs = AppConfig::load(request, &warnings);
        QCOMPARE(withArgs.topicPort(), quint16(5004));     // los argumentos ganan a todo
    }

    // Perfil del repositorio para la misión orbital simulada: carga sin avisos,
    // admite 400 km de altura y deja intacto lo demás de las reglas.
    void orbitalMissionProfileLoads()
    {
        AppConfig::LoadRequest request;
        request.profile = "mision_orbital";
        request.profileDirs = {QStringLiteral(BUHO_SOURCE_DIR "/config/profiles")};
        request.environment = emptyEnvironment();
        QStringList warnings;
        const AppConfig config = AppConfig::load(request, &warnings);
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        const QJsonArray range = config.value("quality.fields.alt_rel_m.range").toArray();
        QCOMPARE(range.at(1).toDouble(), 1000000.0);
        QCOMPARE(config.value("quality.fields.alt_rel_m.spikeFloor").toDouble(), 0.5);   // sin tocar
        QCOMPARE(config.value("quality.fields.sats.range").toArray().at(1).toDouble(), 100.0);
        QVERIFY(config.sourceOf("quality.fields.alt_rel_m.range").startsWith("perfil mision_orbital"));
    }

    void missingProfileIsReported()
    {
        AppConfig::LoadRequest request;
        request.profile = "no-existe";
        request.profileDirs = {QDir::tempPath()};
        request.userFile = QDir::temp().filePath("buho-no-existe-config.json");
        request.environment = emptyEnvironment();
        QStringList warnings;
        AppConfig::load(request, &warnings);
        QCOMPARE(warnings.size(), 1);
        QVERIFY(warnings.first().contains("no-existe"));
    }

    // Nada inválido se aplica en silencio; la capa anterior sigue vigente.
    void invalidValuesAreIgnoredWithAWarning()
    {
        AppConfig config;
        QStringList warnings;
        config.applyObject("prueba", QJsonObject{
            {"serial", QJsonObject{{"baud", "rápido"}, {"paridad", "par"}}},
            {"topic", QJsonObject{{"port", 70000}}},
            {"inexistente", 1},
            {"video", QJsonObject{{"ports", QJsonArray{5600, 5601}}}},
        }, &warnings);
        QCOMPARE(warnings.size(), 5);
        QCOMPARE(config.serialBaud(), 115200);
        QCOMPARE(config.topicPort(), quint16(5000));
        QCOMPARE(config.videoPorts().size(), 4);
        for (const QString& w : warnings)
            QVERIFY2(w.startsWith("prueba:") && w.contains("se ignora"), qPrintable(w));
    }

    void otherVersionIsIgnoredEntirely()
    {
        AppConfig config;
        QStringList warnings;
        config.applyObject("usuario", QJsonObject{{"version", 2}, {"serial", QJsonObject{{"baud", 9600}}}}, &warnings);
        QCOMPARE(warnings.size(), 1);
        QVERIFY(warnings.first().contains("versión"));
        QCOMPARE(config.serialBaud(), 115200);
    }

    void unreadableFilesAreReportedMissingOnesAreNot()
    {
        QTemporaryDir tmp;
        AppConfig config;
        QStringList warnings;
        QVERIFY(!config.applyFile("usuario", tmp.filePath("no-existe.json"), &warnings));
        QVERIFY(warnings.isEmpty());   // primer arranque: sin archivo del usuario

        writeFile(tmp.filePath("roto.json"), "{ \"serial\": ");
        QVERIFY(!config.applyFile("usuario", tmp.filePath("roto.json"), &warnings));
        QCOMPARE(warnings.size(), 1);
        writeFile(tmp.filePath("lista.json"), "[1, 2]");
        QVERIFY(!config.applyFile("usuario", tmp.filePath("lista.json"), &warnings));
        QCOMPARE(warnings.size(), 2);
    }

    // Las variables de las Etapas 1 y 2 siguen funcionando (ahora como una capa).
    void environmentVariablesKeepWorking()
    {
        QProcessEnvironment env;
        env.insert("BUHO_SERIAL_PORT", "COM8");
        env.insert("BUHO_TOPIC_BIND", "0.0.0.0");
        env.insert("BUHO_TOPIC_PORT", "5050");
        env.insert("BUHO_DATA_DIR", "D:/datos");
        env.insert("BUHO_VIEWER_PATH", "D:/visor/FRECCIA_XAE.exe");
        env.insert("FRECCIA_FFMPEG_PATH", "D:/ffmpeg/ffmpeg.exe");
        env.insert("BUHO_PRESSURE_WARN", " 700 , 800 ");
        env.insert("BUHO_PRESSURE_CRIT", "650,850");
        AppConfig config;
        QStringList warnings;
        config.applyEnvironment(env, &warnings);
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCOMPARE(config.serialPort(), QString("COM8"));
        QCOMPARE(config.topicBind(), QString("0.0.0.0"));
        QCOMPARE(config.topicPort(), quint16(5050));
        QCOMPARE(config.dataDir(), QString("D:/datos"));
        QCOMPARE(config.viewerPath(), QString("D:/visor/FRECCIA_XAE.exe"));
        QCOMPARE(config.ffmpegPath(), QString("D:/ffmpeg/ffmpeg.exe"));
        QCOMPARE(config.pressureWarn(), (std::pair<double, double>(700.0, 800.0)));

        QProcessEnvironment bad;
        bad.insert("BUHO_TOPIC_PORT", "cinco mil");
        bad.insert("BUHO_PRESSURE_CRIT", "900,700");
        AppConfig other;
        warnings.clear();
        other.applyEnvironment(bad, &warnings);
        QCOMPARE(warnings.size(), 2);
        QCOMPARE(other.topicPort(), quint16(5000));
        QCOMPARE(other.pressureCrit(), (std::pair<double, double>(700.0, 1300.0)));
    }

    // --set clave=valor: el valor se lee como JSON y, si no lo es, como texto.
    void assignmentsParseJsonOrText()
    {
        AppConfig config;
        QStringList warnings;
        config.applyAssignments({"serial.port=COM5", "topic.port=5050", "video.ports=[1,2,3,4]",
                                 "alerts.pressure.warn=[700, 800]"}, &warnings);
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCOMPARE(config.serialPort(), QString("COM5"));
        QCOMPARE(config.topicPort(), quint16(5050));
        QCOMPARE(config.videoPorts(), (QList<quint16>{1, 2, 3, 4}));
        QCOMPARE(config.pressureWarn(), (std::pair<double, double>(700.0, 800.0)));

        config.applyAssignments({"serial.baud=\"9600\"", "sin-igual", "=5"}, &warnings);
        QCOMPARE(warnings.size(), 3);
        QCOMPARE(config.serialBaud(), 115200);
    }

    // COM-05: el diálogo serie guarda la elección sin tocar el resto del archivo.
    void savingKeepsTheRestOfTheUserFile()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath("sub/config.json");
        QDir().mkpath(tmp.filePath("sub"));
        writeFile(path, R"({"version": 1, "topic": {"port": 5050}, "nota": "del operador"})");

        AppConfig config;
        config.setUserFile(path);
        QString error;
        QVERIFY2(config.saveUserValues(QJsonObject{{"serial.port", "COM7"}, {"serial.baud", 57600}}, &error),
                 qPrintable(error));
        const QJsonObject saved = readJson(path);
        QCOMPARE(saved.value("version").toInt(), 1);
        QCOMPARE(saved.value("topic").toObject().value("port").toInt(), 5050);
        QCOMPARE(saved.value("nota").toString(), QString("del operador"));
        QCOMPARE(saved.value("serial").toObject().value("port").toString(), QString("COM7"));
        QCOMPARE(saved.value("serial").toObject().value("baud").toInt(), 57600);
        QCOMPARE(config.serialPort(), QString("COM7"));

        // Y se lee igual en el siguiente arranque.
        AppConfig::LoadRequest request;
        request.userFile = path;
        request.environment = emptyEnvironment();
        QStringList warnings;
        const AppConfig next = AppConfig::load(request, &warnings);
        QCOMPARE(next.serialPort(), QString("COM7"));
        QCOMPARE(next.serialBaud(), 57600);
        QCOMPARE(warnings.size(), 1);   // "nota" no es una clave de la configuración
    }

    void savingRefusesInvalidValuesAndBrokenFiles()
    {
        QTemporaryDir tmp;
        AppConfig config;
        config.setUserFile(tmp.filePath("config.json"));
        QString error;
        QVERIFY(!config.saveUserValues(QJsonObject{{"serial.baud", -1}}, &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(!QFile::exists(tmp.filePath("config.json")));

        writeFile(tmp.filePath("config.json"), "{ esto no es JSON");
        error.clear();
        QVERIFY(!config.saveUserValues(QJsonObject{{"serial.port", "COM7"}}, &error));
        QVERIFY(error.contains("no se sobrescribe"));
        QCOMPARE(readFile(tmp.filePath("config.json")), QByteArray("{ esto no es JSON"));
    }

    void userConfigPathHonoursBuhoConfig()
    {
        QProcessEnvironment env;
        env.insert("BUHO_CONFIG", QDir::temp().filePath("buho/mi-config.json"));
        QCOMPARE(AppConfig::userConfigPath(env), QDir::cleanPath(QDir::temp().filePath("buho/mi-config.json")));
        QVERIFY(AppConfig::userConfigPath(emptyEnvironment()).endsWith("/config.json"));
    }

    // config/defaults.json cumple el esquema completo: mismas claves, tipos y límites.
    void schemaAndDefaultsAgree()
    {
        const QJsonObject schema = readJson(schemaPath());
        const QJsonObject defaults = readJson(defaultsPath());
        QVERIFY(!schema.isEmpty());
        QVERIFY(!defaults.isEmpty());

        // Toda clave de defaults está en el esquema y viceversa (additionalProperties: false).
        std::function<void(const QJsonObject&, const QJsonObject&, const QString&)> sameKeys =
            [&](const QJsonObject& s, const QJsonObject& d, const QString& prefix) {
                const QJsonObject props = s.value("properties").toObject();
                QCOMPARE(s.value("additionalProperties").toBool(true), false);
                QStringList schemaKeys = props.keys();
                QStringList defaultKeys = d.keys();
                schemaKeys.sort();
                defaultKeys.sort();
                QCOMPARE(defaultKeys, schemaKeys);
                QStringList required;
                for (const QJsonValue& r : s.value("required").toArray())
                    required << r.toString();
                required.sort();
                QCOMPARE(required, schemaKeys);
                for (const QString& k : schemaKeys)
                    if (resolved(props.value(k).toObject()).value("type").toString() == "object")
                        sameKeys(resolved(props.value(k).toObject()), d.value(k).toObject(), prefix + k + '.');
            };
        sameKeys(schema, defaults, QString());

        AppConfig config;
        forEachLeaf(schema, QString(), [&](const QString& key, const QJsonObject& leaf) {
            const QJsonValue v = config.value(key);
            const QString type = leaf.value("type").toString();
            const QString where = key + ": " + QString::fromUtf8(QJsonDocument(QJsonArray{v}).toJson(QJsonDocument::Compact));
            if (type == "string") QVERIFY2(v.isString(), qPrintable(where));
            if (type == "number") QVERIFY2(v.isDouble(), qPrintable(where));
            if (type == "integer") QVERIFY2(v.isDouble() && std::floor(v.toDouble()) == v.toDouble(), qPrintable(where));
            if (type == "array") QVERIFY2(v.isArray(), qPrintable(where));
            if (leaf.contains("const")) QVERIFY2(v == leaf.value("const"), qPrintable(where));
            if (leaf.contains("minimum")) QVERIFY2(v.toDouble() >= leaf.value("minimum").toDouble(), qPrintable(where));
            if (leaf.contains("maximum")) QVERIFY2(v.toDouble() <= leaf.value("maximum").toDouble(), qPrintable(where));
            if (type == "array") {
                const QJsonArray a = v.toArray();
                if (leaf.contains("minItems")) QVERIFY2(a.size() >= leaf.value("minItems").toInt(), qPrintable(where));
                if (leaf.contains("maxItems")) QVERIFY2(a.size() <= leaf.value("maxItems").toInt(), qPrintable(where));
                const QJsonObject items = leaf.value("items").toObject();
                for (const QJsonValue& item : a) {
                    QVERIFY2(item.isDouble(), qPrintable(where));
                    if (items.contains("minimum")) QVERIFY2(item.toDouble() >= items.value("minimum").toDouble(), qPrintable(where));
                    if (items.contains("maximum")) QVERIFY2(item.toDouble() <= items.value("maximum").toDouble(), qPrintable(where));
                }
                if (leaf.value("x-ascending").toBool()) QVERIFY2(a.at(0).toDouble() < a.at(1).toDouble(), qPrintable(where));
            }
        });
    }

    // El código aplica exactamente los límites del esquema: acepta los extremos y
    // rechaza lo que queda fuera, el tipo equivocado y las listas de otro tamaño.
    void codeEnforcesSchemaLimits()
    {
        const QJsonObject schema = readJson(schemaPath());
        int checked = 0;
        forEachLeaf(schema, QString(), [&](const QString& key, const QJsonObject& leaf) {
            if (key == "version")
                return;   // se prueba en otherVersionIsIgnoredEntirely
            const QString type = leaf.value("type").toString();
            QVERIFY2(!accepts(key, wrongTypeFor(type)), qPrintable(key + ": acepta un tipo equivocado"));
            ++checked;
            if (type == "integer" || type == "number") {
                const double step = type == "integer" ? 1.0 : 0.5;
                if (leaf.contains("minimum")) {
                    const double lo = leaf.value("minimum").toDouble();
                    QVERIFY2(accepts(key, lo), qPrintable(key + ": rechaza el mínimo"));
                    QVERIFY2(!accepts(key, lo - step), qPrintable(key + ": acepta menos del mínimo"));
                    checked += 2;
                }
                if (leaf.contains("maximum")) {
                    const double hi = leaf.value("maximum").toDouble();
                    QVERIFY2(accepts(key, hi), qPrintable(key + ": rechaza el máximo"));
                    QVERIFY2(!accepts(key, hi + step), qPrintable(key + ": acepta más del máximo"));
                    checked += 2;
                }
                if (type == "integer")
                    QVERIFY2(!accepts(key, leaf.value("minimum").toDouble(1.0) + 0.5), qPrintable(key + ": acepta un no entero"));
            }
            if (type == "array") {
                const QJsonObject items = leaf.value("items").toObject();
                const int n = leaf.value("minItems").toInt();
                QVERIFY(n == leaf.value("maxItems").toInt());   // listas de tamaño fijo
                const double base = items.value("minimum").toDouble(100.0);
                QJsonArray good;
                for (int i = 0; i < n; ++i)
                    good.append(base + i);
                QVERIFY2(accepts(key, good), qPrintable(key + ": rechaza una lista válida"));
                QJsonArray shorter = good;
                shorter.removeLast();
                QJsonArray longer = good;
                longer.append(base + n);
                QVERIFY2(!accepts(key, shorter), qPrintable(key + ": acepta menos elementos"));
                QVERIFY2(!accepts(key, longer), qPrintable(key + ": acepta más elementos"));
                QJsonArray textItems = good;
                textItems[0] = QStringLiteral("x");
                QVERIFY2(!accepts(key, textItems), qPrintable(key + ": acepta elementos de otro tipo"));
                if (items.contains("minimum")) {
                    QJsonArray low = good;
                    low[0] = items.value("minimum").toDouble() - 1;
                    QVERIFY2(!accepts(key, low), qPrintable(key + ": acepta un elemento bajo el mínimo"));
                }
                if (items.contains("maximum")) {
                    QJsonArray high = good;
                    high[n - 1] = items.value("maximum").toDouble() + 1;
                    QVERIFY2(!accepts(key, high), qPrintable(key + ": acepta un elemento sobre el máximo"));
                }
                if (leaf.value("x-ascending").toBool()) {
                    QVERIFY2(!accepts(key, QJsonArray{good.at(1), good.at(0)}), qPrintable(key + ": acepta [máx, mín]"));
                    QVERIFY2(!accepts(key, QJsonArray{good.at(0), good.at(0)}), qPrintable(key + ": acepta mín = máx"));
                }
                checked += 4;
            }
        });
        QVERIFY(checked > 30);
    }
};

QTEST_GUILESS_MAIN(TestAppConfig)
#include "tst_appconfig.moc"

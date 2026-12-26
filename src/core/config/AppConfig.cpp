#include "core/config/AppConfig.h"
#include "core/config/DefaultsJson.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSaveFile>
#include <QStandardPaths>

#include <cmath>

namespace {

const char* const kDefaultLayer = "por defecto";

QJsonValue getPath(const QJsonObject& root, const QString& key)
{
    QJsonValue v = root;
    const QStringList parts = key.split('.');
    for (const QString& part : parts) {
        if (!v.isObject())
            return QJsonValue(QJsonValue::Undefined);
        v = v.toObject().value(part);
    }
    return v;
}

// Inserta `value` en la ruta con puntos, creando los objetos intermedios.
void setPath(QJsonObject& root, const QStringList& parts, int index, const QJsonValue& value)
{
    const QString& key = parts[index];
    if (index == parts.size() - 1) {
        root.insert(key, value);
        return;
    }
    QJsonObject child = root.value(key).toObject();
    setPath(child, parts, index + 1, value);
    root.insert(key, child);
}

QString typeName(const QJsonValue& v)
{
    switch (v.type()) {
    case QJsonValue::Bool:   return QStringLiteral("booleano");
    case QJsonValue::Double: return QStringLiteral("número");
    case QJsonValue::String: return QStringLiteral("texto");
    case QJsonValue::Array:  return QStringLiteral("lista");
    case QJsonValue::Object: return QStringLiteral("objeto");
    default:                 return QStringLiteral("nulo");
    }
}

bool isInteger(const QJsonValue& v)
{
    const double d = v.toDouble();
    return v.isDouble() && std::isfinite(d) && std::floor(d) == d;
}

bool integerIn(const QJsonValue& v, double lo, double hi)
{
    return isInteger(v) && v.toDouble() >= lo && v.toDouble() <= hi;
}

bool numberIn(const QJsonValue& v, double lo, double hi)
{
    return v.isDouble() && std::isfinite(v.toDouble()) && v.toDouble() >= lo && v.toDouble() <= hi;
}

bool ascendingPair(const QJsonValue& v)
{
    const QJsonArray pair = v.toArray();
    return pair.size() == 2 && pair[0].isDouble() && pair[1].isDouble()
           && std::isfinite(pair[0].toDouble()) && std::isfinite(pair[1].toDouble())
           && pair[0].toDouble() < pair[1].toDouble();
}

// Reglas de calidad (Etapa 3): quality.rateMinDtS, quality.spike.*, quality.fix.*
// y quality.fields.<campo>.{range, maxRate, spikeFloor}. Los mismos límites que
// valida QualityRules al leer un manifest.json.
bool checkQualityLimits(const QString& key, const QJsonValue& v, QString* why)
{
    if (!key.startsWith(QLatin1String("quality.")))
        return true;
    if (key == QLatin1String("quality.rateMinDtS")) {
        if (numberIn(v, 0.001, 10)) return true;
        *why = QStringLiteral("debe ser un número entre 0,001 y 10");
        return false;
    }
    if (key == QLatin1String("quality.spike.window")) {
        if (integerIn(v, 3, 501)) return true;
        *why = QStringLiteral("debe ser un entero entre 3 y 501");
        return false;
    }
    if (key == QLatin1String("quality.spike.k")) {
        if (numberIn(v, 0.5, 100)) return true;
        *why = QStringLiteral("debe ser un número entre 0,5 y 100");
        return false;
    }
    if (key == QLatin1String("quality.fix.minSats")) {
        if (integerIn(v, 0, 100)) return true;
        *why = QStringLiteral("debe ser un entero entre 0 y 100");
        return false;
    }
    if (key.startsWith(QLatin1String("quality.fields."))) {
        if (key.endsWith(QLatin1String(".range"))) {
            if (ascendingPair(v)) return true;
            *why = QStringLiteral("debe ser [mín, máx] con mín < máx");
            return false;
        }
        if (key.endsWith(QLatin1String(".maxRate")) || key.endsWith(QLatin1String(".spikeFloor"))) {
            if (numberIn(v, 0, 1e300)) return true;
            *why = QStringLiteral("debe ser un número ≥ 0");
            return false;
        }
    }
    return true;
}

// Límites por clave: los mismos que config/config.schema.json (la prueba
// tst_appconfig::codeEnforcesSchemaLimits los compara).
bool checkLimits(const QString& key, const QJsonValue& v, QString* why)
{
    if (key == QLatin1String("serial.baud")) {
        if (integerIn(v, 1, 4000000)) return true;
        *why = QStringLiteral("debe ser un entero entre 1 y 4000000");
        return false;
    }
    if (key == QLatin1String("topic.port") || key == QLatin1String("topic.v1Port")) {
        if (integerIn(v, 0, 65535)) return true;
        *why = QStringLiteral("debe ser un entero entre 0 y 65535");
        return false;
    }
    if (key == QLatin1String("video.ports")) {
        const QJsonArray ports = v.toArray();
        bool ok = ports.size() == 4;
        for (const QJsonValue& p : ports)
            ok = ok && integerIn(p, 1, 65535);
        if (ok) return true;
        *why = QStringLiteral("debe ser una lista de 4 enteros entre 1 y 65535");
        return false;
    }
    if (key == QLatin1String("alerts.pressure.warn") || key == QLatin1String("alerts.pressure.crit")) {
        const QJsonArray pair = v.toArray();
        if (pair.size() == 2 && pair[0].isDouble() && pair[1].isDouble()
            && std::isfinite(pair[0].toDouble()) && std::isfinite(pair[1].toDouble())
            && pair[0].toDouble() < pair[1].toDouble())
            return true;
        *why = QStringLiteral("debe ser [mín, máx] con mín < máx");
        return false;
    }
    if (key == QLatin1String("session.signalTimeoutS")) {
        if (integerIn(v, 1, 3600)) return true;
        *why = QStringLiteral("debe ser un entero entre 1 y 3600");
        return false;
    }
    // Modo vuelo, vista móvil: [clave, mínimo, máximo, ¿entero?].
    struct Limit { const char* key; double lo; double hi; bool integer; };
    static const Limit kLimits[] = {
        {"flight.liftoffHeightM", 2, 1000, false},   {"flight.apogeeDropM", 1, 1000, false},
        {"flight.maxTiltDeg", 0, 180, false},        {"flight.maxDescentMps", 0, 1000, false},
        {"flight.signalLostS", 1, 60, false},        {"flight.minBatteryV", 0, 100, false},
        {"flight.minDiskGb", 0, 10000, false},       {"flight.expectedApogeeM", 0, 30000, false},
        {"flight.descentRateMps", 0.5, 200, false},  {"flight.windSpeedMps", 0, 100, false},
        {"flight.windFromDeg", 0, 360, false},       {"mobile.port", 1, 65535, true},
    };
    for (const Limit& limit : kLimits) {
        if (key != QLatin1String(limit.key))
            continue;
        if (limit.integer ? integerIn(v, limit.lo, limit.hi) : numberIn(v, limit.lo, limit.hi)) return true;
        *why = QStringLiteral("debe ser un %1 entre %2 y %3")
                   .arg(limit.integer ? QStringLiteral("entero") : QStringLiteral("número")).arg(limit.lo).arg(limit.hi);
        return false;
    }
    if (key == QLatin1String("ui.language")) {
        if (v.toString() == QLatin1String("es") || v.toString() == QLatin1String("en")) return true;
        *why = QStringLiteral("debe ser es o en");
        return false;
    }
    if (key == QLatin1String("ui.theme")) {
        if (v.toString() == QLatin1String("dark") || v.toString() == QLatin1String("light")) return true;
        *why = QStringLiteral("debe ser dark o light");
        return false;
    }
    return checkQualityLimits(key, v, why);
}

// Variables de entorno que ya usaba la aplicación (Etapas 1 y 2).
struct EnvKey {
    const char* variable;
    const char* key;
    enum Kind { Text, Integer, Pair } kind;
};

const EnvKey kEnvironment[] = {
    {"BUHO_SERIAL_PORT",    "serial.port",          EnvKey::Text},
    {"BUHO_DATA_DIR",       "data.dir",             EnvKey::Text},
    {"BUHO_TOPIC_BIND",     "topic.bind",           EnvKey::Text},
    {"BUHO_TOPIC_PORT",     "topic.port",           EnvKey::Integer},
    {"BUHO_VIEWER_PATH",    "viewer.path",          EnvKey::Text},
    {"FRECCIA_FFMPEG_PATH", "video.ffmpegPath",     EnvKey::Text},
    {"BUHO_PRESSURE_WARN",  "alerts.pressure.warn", EnvKey::Pair},
    {"BUHO_PRESSURE_CRIT",  "alerts.pressure.crit", EnvKey::Pair},
};

// Texto de una variable -> valor JSON (Undefined si no se puede convertir).
QJsonValue fromEnvironmentText(EnvKey::Kind kind, const QString& text)
{
    switch (kind) {
    case EnvKey::Text:
        return text;
    case EnvKey::Integer: {
        bool ok = false;
        const qlonglong n = text.toLongLong(&ok);
        return ok ? QJsonValue(double(n)) : QJsonValue(QJsonValue::Undefined);
    }
    case EnvKey::Pair: {
        const QStringList parts = text.split(',');
        if (parts.size() != 2)
            return QJsonValue(QJsonValue::Undefined);
        bool okLo = false, okHi = false;
        const double lo = parts[0].trimmed().toDouble(&okLo);
        const double hi = parts[1].trimmed().toDouble(&okHi);
        if (!okLo || !okHi)
            return QJsonValue(QJsonValue::Undefined);
        return QJsonArray{lo, hi};
    }
    }
    return QJsonValue(QJsonValue::Undefined);
}

void warn(QStringList* warnings, const QString& text)
{
    if (warnings)
        warnings->append(text);
}

} // namespace

AppConfig::AppConfig()
{
    QJsonParseError error{};
    const QJsonDocument doc = QJsonDocument::fromJson(defaultsJson(), &error);
    // config/defaults.json se valida en las pruebas; aquí nunca debería fallar.
    Q_ASSERT(error.error == QJsonParseError::NoError && doc.isObject());
    m_defaults = doc.object();
    m_values = m_defaults;
}

QByteArray AppConfig::defaultsJson()
{
    return QByteArray(buho_config::kDefaultsJson);
}

QString AppConfig::userConfigPath(const QProcessEnvironment& env)
{
    const QString fromEnv = env.value(QStringLiteral("BUHO_CONFIG")).trimmed();
    if (!fromEnv.isEmpty())
        return QDir::cleanPath(QDir(fromEnv).absolutePath());
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return (dir.isEmpty() ? QDir::homePath() + QStringLiteral("/BUHO_CURRU") : dir) + QStringLiteral("/config.json");
}

AppConfig AppConfig::load(const LoadRequest& request, QStringList* warnings)
{
    AppConfig config;
    if (!request.profile.isEmpty()) {
        bool found = false;
        for (const QString& dir : request.profileDirs) {
            const QString path = QDir(dir).filePath(request.profile + QStringLiteral(".json"));
            if (QFileInfo(path).isFile()) {
                config.applyFile(QStringLiteral("perfil ") + request.profile, path, warnings);
                found = true;
                break;
            }
        }
        if (!found)
            warn(warnings, QStringLiteral("Perfil «%1» no encontrado en: %2")
                               .arg(request.profile, request.profileDirs.join(QStringLiteral("; "))));
    }
    config.m_userFile = request.userFile.isEmpty() ? userConfigPath(request.environment) : request.userFile;
    config.applyFile(QStringLiteral("usuario"), config.m_userFile, warnings);
    config.applyEnvironment(request.environment, warnings);
    config.applyAssignments(request.assignments, warnings);
    return config;
}

void AppConfig::applyObject(const QString& layer, const QJsonObject& values, QStringList* warnings)
{
    if (values.contains(QStringLiteral("version"))) {
        const QJsonValue v = values.value(QStringLiteral("version"));
        if (!isInteger(v) || v.toInt() != kVersion) {
            const QString shown = v.isDouble() ? QString::number(v.toDouble()) : typeName(v);
            warn(warnings, QStringLiteral("%1: versión de configuración %2 no admitida (se espera %3); se ignora entera")
                               .arg(layer, shown).arg(kVersion));
            return;
        }
    }
    merge(m_values, m_defaults, values, QString(), layer, warnings);
}

void AppConfig::merge(QJsonObject& target, const QJsonObject& defaults, const QJsonObject& layerValues,
                      const QString& prefix, const QString& layer, QStringList* warnings)
{
    for (auto it = layerValues.begin(); it != layerValues.end(); ++it) {
        if (prefix.isEmpty() && it.key() == QLatin1String("version"))
            continue;
        const QString key = prefix.isEmpty() ? it.key() : prefix + QLatin1Char('.') + it.key();
        if (!defaults.contains(it.key())) {
            warn(warnings, QStringLiteral("%1: clave desconocida «%2»; se ignora").arg(layer, key));
            continue;
        }
        const QJsonValue def = defaults.value(it.key());
        const QJsonValue v = it.value();
        if (def.type() != v.type()) {
            warn(warnings, QStringLiteral("%1: «%2» debe ser %3, no %4; se ignora")
                               .arg(layer, key, typeName(def), typeName(v)));
            continue;
        }
        if (def.isObject()) {
            QJsonObject child = target.value(it.key()).toObject();
            merge(child, def.toObject(), v.toObject(), key, layer, warnings);
            target.insert(it.key(), child);
            continue;
        }
        if (def.isArray() && !def.toArray().isEmpty()) {
            const QJsonValue::Type itemType = def.toArray().first().type();
            bool sameType = true;
            for (const QJsonValue& item : v.toArray())
                sameType = sameType && item.type() == itemType;
            if (!sameType) {
                warn(warnings, QStringLiteral("%1: «%2» debe ser una lista de %3; se ignora")
                                   .arg(layer, key, typeName(def.toArray().first())));
                continue;
            }
        }
        QString why;
        if (!checkLimits(key, v, &why)) {
            warn(warnings, QStringLiteral("%1: «%2» %3; se ignora").arg(layer, key, why));
            continue;
        }
        target.insert(it.key(), v);
        m_sources.insert(key, layer);
    }
}

bool AppConfig::applyFile(const QString& layer, const QString& path, QStringList* warnings)
{
    QFile file(path);
    if (!file.exists())
        return false;   // normal: sin archivo del usuario hasta el primer cambio
    if (!file.open(QIODevice::ReadOnly)) {
        warn(warnings, QStringLiteral("%1: no se pudo leer %2: %3").arg(layer, path, file.errorString()));
        return false;
    }
    QJsonParseError error{};
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) {
        warn(warnings, QStringLiteral("%1: %2 no es un objeto JSON válido (%3, posición %4); se ignora")
                           .arg(layer, path, error.errorString()).arg(error.offset));
        return false;
    }
    applyObject(QStringLiteral("%1 (%2)").arg(layer, QFileInfo(path).fileName()), doc.object(), warnings);
    return true;
}

void AppConfig::applyEnvironment(const QProcessEnvironment& env, QStringList* warnings)
{
    QJsonObject layer;
    for (const EnvKey& e : kEnvironment) {
        const QString variable = QString::fromLatin1(e.variable);
        const QString text = env.value(variable).trimmed();
        if (text.isEmpty())
            continue;
        const QJsonValue v = fromEnvironmentText(e.kind, text);
        if (v.isUndefined()) {
            warn(warnings, QStringLiteral("entorno: %1=%2 no es válido; se ignora").arg(variable, text));
            continue;
        }
        setPath(layer, QString::fromLatin1(e.key).split('.'), 0, v);
    }
    if (!layer.isEmpty())
        applyObject(QStringLiteral("entorno"), layer, warnings);
}

void AppConfig::applyAssignments(const QStringList& assignments, QStringList* warnings)
{
    for (const QString& assignment : assignments) {
        const int eq = int(assignment.indexOf(QLatin1Char('=')));
        const QString key = eq > 0 ? assignment.left(eq).trimmed() : QString();
        if (key.isEmpty()) {
            warn(warnings, QStringLiteral("argumentos: «%1» no tiene la forma clave=valor; se ignora").arg(assignment));
            continue;
        }
        // El valor se interpreta como JSON (5000, true, [700,800], "texto");
        // si no lo es, como texto (COM5).
        const QString text = assignment.mid(eq + 1);
        QJsonParseError error{};
        const QJsonDocument doc = QJsonDocument::fromJson("[" + text.toUtf8() + "]", &error);
        const QJsonValue v = (error.error == QJsonParseError::NoError && doc.array().size() == 1)
                                 ? doc.array().first()
                                 : QJsonValue(text);
        QJsonObject layer;
        setPath(layer, key.split(QLatin1Char('.')), 0, v);
        applyObject(QStringLiteral("argumentos"), layer, warnings);
    }
}

bool AppConfig::saveUserValues(const QJsonObject& dottedValues, QString* error)
{
    if (m_userFile.isEmpty())
        m_userFile = userConfigPath();

    QJsonObject layer;
    for (auto it = dottedValues.begin(); it != dottedValues.end(); ++it)
        setPath(layer, it.key().split(QLatin1Char('.')), 0, it.value());

    // Nunca se escribe un valor que la propia aplicación rechazaría al leerlo.
    AppConfig probe = *this;
    QStringList problems;
    probe.applyObject(QStringLiteral("usuario"), layer, &problems);
    if (!problems.isEmpty()) {
        if (error) *error = problems.join(QLatin1Char('\n'));
        return false;
    }

    QJsonObject fileObject;
    if (QFile::exists(m_userFile)) {
        // Se cierra antes de escribir: en Windows no se puede reemplazar un
        // archivo abierto.
        QFile existing(m_userFile);
        if (!existing.open(QIODevice::ReadOnly)) {
            if (error) *error = QStringLiteral("No se pudo leer %1: %2").arg(m_userFile, existing.errorString());
            return false;
        }
        const QByteArray content = existing.readAll();
        existing.close();
        QJsonParseError parse{};
        const QJsonDocument doc = QJsonDocument::fromJson(content, &parse);
        if (parse.error != QJsonParseError::NoError || !doc.isObject()) {
            if (error) *error = QStringLiteral("%1 no es JSON válido; no se sobrescribe").arg(m_userFile);
            return false;
        }
        fileObject = doc.object();
    }
    fileObject.insert(QStringLiteral("version"), kVersion);
    for (auto it = dottedValues.begin(); it != dottedValues.end(); ++it)
        setPath(fileObject, it.key().split(QLatin1Char('.')), 0, it.value());

    QDir().mkpath(QFileInfo(m_userFile).absolutePath());
    QSaveFile out(m_userFile);
    if (!out.open(QIODevice::WriteOnly)
        || out.write(QJsonDocument(fileObject).toJson(QJsonDocument::Indented)) < 0
        || !out.commit()) {
        if (error) *error = QStringLiteral("No se pudo escribir %1: %2").arg(m_userFile, out.errorString());
        return false;
    }
    applyObject(QStringLiteral("usuario"), layer, nullptr);
    return true;
}

QJsonValue AppConfig::value(const QString& key) const
{
    return getPath(m_values, key);
}

QString AppConfig::sourceOf(const QString& key) const
{
    return m_sources.value(key, QString::fromLatin1(kDefaultLayer));
}

QString AppConfig::serialPort() const
{
    const QString port = value(QStringLiteral("serial.port")).toString().trimmed();
    if (!port.isEmpty())
        return port;
#ifdef Q_OS_WIN
    return QStringLiteral("COM3");
#else
    return QStringLiteral("/dev/pts/3");
#endif
}

int AppConfig::serialBaud() const { return value(QStringLiteral("serial.baud")).toInt(); }

QString AppConfig::topicBind() const { return value(QStringLiteral("topic.bind")).toString().trimmed(); }

quint16 AppConfig::topicPort() const { return quint16(value(QStringLiteral("topic.port")).toInt()); }

quint16 AppConfig::topicV1Port() const { return quint16(value(QStringLiteral("topic.v1Port")).toInt()); }

QList<quint16> AppConfig::videoPorts() const
{
    QList<quint16> ports;
    const QJsonArray array = value(QStringLiteral("video.ports")).toArray();
    for (const QJsonValue& p : array)
        ports << quint16(p.toInt());
    return ports;
}

QString AppConfig::videoBind() const { return value(QStringLiteral("video.bind")).toString().trimmed(); }

QString AppConfig::ffmpegPath() const { return value(QStringLiteral("video.ffmpegPath")).toString().trimmed(); }

QString AppConfig::viewerPath() const { return value(QStringLiteral("viewer.path")).toString().trimmed(); }

QString AppConfig::mapPython() const { return value(QStringLiteral("map.python")).toString().trimmed(); }

QString AppConfig::mapScript() const { return value(QStringLiteral("map.script")).toString().trimmed(); }

QString AppConfig::mapMbtiles() const { return value(QStringLiteral("map.mbtiles")).toString().trimmed(); }

QString AppConfig::mapUrl() const { return value(QStringLiteral("map.url")).toString().trimmed(); }

QString AppConfig::dataDir() const { return value(QStringLiteral("data.dir")).toString().trimmed(); }

std::pair<double, double> AppConfig::pressureWarn() const
{
    const QJsonArray pair = value(QStringLiteral("alerts.pressure.warn")).toArray();
    return {pair.at(0).toDouble(), pair.at(1).toDouble()};
}

std::pair<double, double> AppConfig::pressureCrit() const
{
    const QJsonArray pair = value(QStringLiteral("alerts.pressure.crit")).toArray();
    return {pair.at(0).toDouble(), pair.at(1).toDouble()};
}

QString AppConfig::sessionOperator() const { return value(QStringLiteral("session.operator")).toString().trimmed(); }

int AppConfig::signalTimeoutMs() const { return value(QStringLiteral("session.signalTimeoutS")).toInt() * 1000; }

bool AppConfig::shellEnabled() const { return value(QStringLiteral("ui.shell")).toBool(); }

QString AppConfig::uiTheme() const { return value(QStringLiteral("ui.theme")).toString(); }

double AppConfig::flight(const char* key) const { return value(QStringLiteral("flight.") + QLatin1String(key)).toDouble(); }

QStringList AppConfig::flightChecklist() const
{
    QStringList items;
    for (const QString& item : value(QStringLiteral("flight.checklist")).toString().split(QLatin1Char('|')))
        if (!item.trimmed().isEmpty())
            items << item.trimmed();
    return items;
}

bool AppConfig::flightVoice() const { return value(QStringLiteral("flight.voice")).toBool(); }

QString AppConfig::mobileBind() const { return value(QStringLiteral("mobile.bind")).toString().trimmed(); }

quint16 AppConfig::mobilePort() const { return quint16(value(QStringLiteral("mobile.port")).toInt()); }

bool AppConfig::commandsEnabled() const { return value(QStringLiteral("commands.enabled")).toBool(); }

bool AppConfig::recordVideo() const { return value(QStringLiteral("video.record")).toBool(); }

QString AppConfig::uiLanguage() const { return value(QStringLiteral("ui.language")).toString(); }

bool AppConfig::showCalibration() const { return value(QStringLiteral("ui.showCalibration")).toBool(); }

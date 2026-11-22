#include "core/quality/QualityRules.h"

#include "core/config/AppConfig.h"

#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>

#include <cmath>

namespace {

bool isMeasured(SensorField f)
{
    return f != SensorField::Date && f != SensorField::UtcTime && f != SensorField::Secs
           && f != SensorField::Count;
}

bool finiteNumber(const QJsonValue& v)
{
    return v.isDouble() && std::isfinite(v.toDouble());
}

void fail(QStringList* errors, const QString& text)
{
    if (errors)
        errors->append(text);
}

} // namespace

QualityRules::QualityRules()
{
    // config/defaults.json se valida en las pruebas (tst_quality_rules).
    QStringList problems;
    const bool ok = parse(AppConfig().value(QStringLiteral("quality")).toObject(), &problems);
    Q_ASSERT(ok);
    Q_UNUSED(ok);
}

QualityRules QualityRules::fromJson(const QJsonObject& quality, QStringList* errors)
{
    QualityRules candidate;
    QStringList problems;
    if (candidate.parse(quality, &problems))
        return candidate;
    if (errors)
        *errors += problems;
    return QualityRules();   // la candidata quedó a medias
}

QualityRules QualityRules::fromConfig(const AppConfig& config)
{
    return fromJson(config.value(QStringLiteral("quality")).toObject());
}

bool QualityRules::isCircular(SensorField f)
{
    return f == SensorField::Roll || f == SensorField::Pitch || f == SensorField::Yaw;
}

QString QualityRules::sha256() const
{
    const QByteArray canonical = QJsonDocument(m_json).toJson(QJsonDocument::Compact);
    return QString::fromLatin1(QCryptographicHash::hash(canonical, QCryptographicHash::Sha256).toHex());
}

bool QualityRules::parse(const QJsonObject& quality, QStringList* errors)
{
    const int before = errors ? int(errors->size()) : 0;
    const auto failed = [&]() { return errors && errors->size() > before; };

    for (const QString& key : quality.keys()) {
        if (key != QLatin1String("rateMinDtS") && key != QLatin1String("spike")
            && key != QLatin1String("fix") && key != QLatin1String("fields"))
            fail(errors, QStringLiteral("quality.%1: clave desconocida").arg(key));
    }

    const QJsonValue minDt = quality.value(QStringLiteral("rateMinDtS"));
    if (!finiteNumber(minDt) || minDt.toDouble() < 0.001 || minDt.toDouble() > 10)
        fail(errors, QStringLiteral("quality.rateMinDtS: debe ser un número entre 0,001 y 10"));
    else
        m_minDt = minDt.toDouble();

    const QJsonObject spike = quality.value(QStringLiteral("spike")).toObject();
    const QJsonValue window = spike.value(QStringLiteral("window"));
    if (!finiteNumber(window) || std::floor(window.toDouble()) != window.toDouble()
        || window.toDouble() < 3 || window.toDouble() > 501)
        fail(errors, QStringLiteral("quality.spike.window: debe ser un entero entre 3 y 501"));
    else
        m_window = window.toInt();
    const QJsonValue k = spike.value(QStringLiteral("k"));
    if (!finiteNumber(k) || k.toDouble() < 0.5 || k.toDouble() > 100)
        fail(errors, QStringLiteral("quality.spike.k: debe ser un número entre 0,5 y 100"));
    else
        m_k = k.toDouble();

    const QJsonValue minSats = quality.value(QStringLiteral("fix")).toObject().value(QStringLiteral("minSats"));
    if (!finiteNumber(minSats) || std::floor(minSats.toDouble()) != minSats.toDouble()
        || minSats.toDouble() < 0 || minSats.toDouble() > 100)
        fail(errors, QStringLiteral("quality.fix.minSats: debe ser un entero entre 0 y 100"));
    else
        m_minSats = minSats.toInt();

    const QJsonObject fields = quality.value(QStringLiteral("fields")).toObject();
    int known = 0;
    for (int i = 0; i < static_cast<int>(SensorField::Count); ++i) {
        const SensorField f = static_cast<SensorField>(i);
        if (!isMeasured(f))
            continue;
        const QString name = QString::fromLatin1(SensorData::fieldName(f));
        if (!fields.contains(name)) {
            fail(errors, QStringLiteral("quality.fields.%1: falta").arg(name));
            continue;
        }
        ++known;
        const QJsonObject rule = fields.value(name).toObject();
        const QJsonArray range = rule.value(QStringLiteral("range")).toArray();
        const QJsonValue maxRate = rule.value(QStringLiteral("maxRate"));
        const QJsonValue floor = rule.value(QStringLiteral("spikeFloor"));
        if (rule.size() != 3)
            fail(errors, QStringLiteral("quality.fields.%1: debe tener range, maxRate y spikeFloor").arg(name));
        if (range.size() != 2 || !finiteNumber(range.at(0)) || !finiteNumber(range.at(1))
            || range.at(0).toDouble() >= range.at(1).toDouble())
            fail(errors, QStringLiteral("quality.fields.%1.range: debe ser [mín, máx] con mín < máx").arg(name));
        if (!finiteNumber(maxRate) || maxRate.toDouble() < 0)
            fail(errors, QStringLiteral("quality.fields.%1.maxRate: debe ser un número ≥ 0").arg(name));
        if (!finiteNumber(floor) || floor.toDouble() < 0)
            fail(errors, QStringLiteral("quality.fields.%1.spikeFloor: debe ser un número ≥ 0").arg(name));
        FieldRule& r = m_fields[static_cast<size_t>(i)];
        r.checked = true;
        r.min = range.at(0).toDouble();
        r.max = range.at(1).toDouble();
        r.maxRate = maxRate.toDouble();
        r.spikeFloor = floor.toDouble();
    }
    if (fields.size() != known)
        fail(errors, QStringLiteral("quality.fields: hay campos desconocidos"));

    m_json = quality;
    return !failed();
}

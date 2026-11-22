// Reglas de calidad configurables (Etapa 3, ADR-0004 §4.1; DAT-15).
//
// Pruebas de propiedades exigidas por el plan (rampa, escalón, ruido, cruce de
// 360°, valores faltantes) sobre DataCleaner con las reglas de
// config/defaults.json, y las reglas como configuración: perfil, hash y
// rechazo de reglas mal formadas. Ninguna regla cambia un valor: cada serie
// comprueba además que lo guardado es exactamente lo recibido.
#include "BuhoTestSupport.h"

#include "core/config/AppConfig.h"
#include "core/quality/DataCleaner.h"
#include "core/quality/QualityRules.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

#include <cmath>
#include <cstring>
#include <vector>

using namespace buho_test;

namespace {

constexpr SensorField kSpikeFields[] = {SensorField::Latitude, SensorField::Longitude, SensorField::AltDiff,
                                        SensorField::Pressure, SensorField::Temperature, SensorField::Roll,
                                        SensorField::Pitch, SensorField::Yaw};

void setValue(SensorData& d, SensorField f, double v)
{
    switch (f) {
    case SensorField::Latitude: d.latitude = v; break;
    case SensorField::Longitude: d.longitude = v; break;
    case SensorField::Satellites: d.satellites = std::isfinite(v) ? int(v) : -1; break;
    case SensorField::Hdop: d.hdop = float(v); break;
    case SensorField::Roll: d.Roll = float(v); break;
    case SensorField::Pitch: d.Pitch = float(v); break;
    case SensorField::Yaw: d.Yaw = float(v); break;
    case SensorField::Servo1: d.Servo1 = float(v); break;
    case SensorField::AltDiff: d.AltDiff = float(v); break;
    case SensorField::Pressure: d.pressure = float(v); break;
    case SensorField::Temperature: d.temperature = float(v); break;
    default: QFAIL("campo no previsto en la prueba");
    }
}

// Valor de partida dentro del rango de cada campo.
double base(SensorField f)
{
    switch (f) {
    case SensorField::Latitude: return 4.6;
    case SensorField::Longitude: return -74.1;
    case SensorField::AltDiff: return 100.0;
    case SensorField::Pressure: return 752.0;
    case SensorField::Temperature: return 18.0;
    default: return 10.0;   // ángulos
    }
}

// Generador determinista (LCG) y ruido aproximadamente normal (suma de 12
// uniformes). Las pruebas no usan <random>: mismo resultado en cualquier equipo.
class Noise {
public:
    double next()
    {
        double sum = 0;
        for (int i = 0; i < 12; ++i) {
            m_state = m_state * 6364136223846793005ULL + 1442695040888963407ULL;
            sum += double(m_state >> 11) / double(1ULL << 53);
        }
        return sum - 6.0;
    }

private:
    uint64_t m_state = 0x2545F4914F6CDD1DULL;
};

struct Run {
    std::vector<uint32_t> rate, spike, noFix, invalid;
    int changed = 0;   // valores modificados por la limpieza (debe ser 0)
    int spikes(SensorField f) const { return count(spike, f); }
    int rates(SensorField f) const { return count(rate, f); }
    static int count(const std::vector<uint32_t>& masks, SensorField f)
    {
        int n = 0;
        for (uint32_t m : masks)
            n += (m & fieldBit(f)) ? 1 : 0;
        return n;
    }
    int lastSpike(SensorField f) const
    {
        for (int i = int(spike.size()) - 1; i >= 0; --i)
            if (spike[size_t(i)] & fieldBit(f))
                return i;
        return -1;
    }
};

bool sameBits(double a, double b)
{
    return std::memcmp(&a, &b, sizeof a) == 0 || (std::isnan(a) && std::isnan(b));
}

// Una serie de un campo, a `hz` muestras por segundo (tiempo de recepción).
Run run(DataCleaner& cleaner, SensorField f, const std::vector<double>& values, double hz)
{
    Run r;
    for (size_t i = 0; i < values.size(); ++i) {
        SensorData d = sample(int(i));
        setValue(d, f, values[i]);
        d.rxMonoNs = int64_t(std::llround(double(i + 1) * 1e9 / hz));
        const SensorData received = d;
        cleaner.assess(d);
        for (int k = 0; k < int(SensorField::Count); ++k)
            if (!sameBits(d.stored(SensorField(k)), received.stored(SensorField(k))))
                ++r.changed;
        r.rate.push_back(d.rateMask);
        r.spike.push_back(d.spikeMask);
        r.noFix.push_back(d.noFixMask);
        r.invalid.push_back(d.invalidMask);
        if (d.suspectMask != (d.rateMask | d.spikeMask | d.noFixMask))
            ++r.changed;   // suspect debe ser exactamente la unión de los motivos
    }
    return r;
}

// Ángulo envuelto como lo envía la IMU: yaw en [0, 360), roll y pitch en [-180, 180).
double wrapAngle(SensorField f, double deg)
{
    const double lo = f == SensorField::Yaw ? 0.0 : -180.0;
    double x = std::fmod(deg - lo, 360.0);
    if (x < 0)
        x += 360.0;
    return x + lo;
}

QualityRules rulesWith(const QString& dotted, const QJsonValue& v)
{
    AppConfig config;
    QStringList warnings;
    QJsonValue current = v;
    const QStringList parts = dotted.split('.');
    for (int i = int(parts.size()) - 1; i >= 0; --i)
        current = QJsonObject{{parts[i], current}};
    config.applyObject("prueba", current.toObject(), &warnings);
    if (!warnings.isEmpty())
        qWarning().noquote() << warnings.join('\n');
    return QualityRules::fromConfig(config);
}

} // namespace

class TestQualityRules : public QObject
{
    Q_OBJECT

private slots:
    // ---- Las reglas como configuración --------------------------------------

    void defaultsComeFromTheConfiguration()
    {
        const QualityRules rules;
        QCOMPARE(rules.toJson(), AppConfig().value("quality").toObject());
        QCOMPARE(rules.rule(SensorField::Latitude).min, -90.0);
        QCOMPARE(rules.rule(SensorField::Pressure).max, 2000.0);
        QCOMPARE(rules.rule(SensorField::AltDiff).maxRate, 1000.0);
        QCOMPARE(rules.spikeWindow(), 21);
        QCOMPARE(rules.spikeK(), 4.0);
        QCOMPARE(rules.minSats(), 4);
        QVERIFY(!rules.rule(SensorField::Secs).checked);   // tiempo del firmware: sin reglas
        QVERIFY(!rules.rule(SensorField::Date).checked);
        QVERIFY(rules.rule(SensorField::Servo4).checked);
    }

    // Un perfil cambia solo lo que lleva; el resto sigue por defecto.
    void profileChangesOnlyItsKeys()
    {
        const QualityRules rules = rulesWith("quality.fields.alt_rel_m.maxRate", 5);
        QCOMPARE(rules.rule(SensorField::AltDiff).maxRate, 5.0);
        QCOMPARE(rules.rule(SensorField::AltDiff).spikeFloor, 0.5);
        QCOMPARE(rules.rule(SensorField::Pressure).maxRate, 150.0);
    }

    // El SHA-256 identifica las reglas: estable, y distinto si cambia un valor.
    void hashIdentifiesTheRules()
    {
        const QualityRules a, b;
        QCOMPARE(a.sha256().size(), 64);
        QCOMPARE(a.sha256(), b.sha256());
        QCOMPARE(QualityRules::fromJson(a.toJson()).sha256(), a.sha256());   // ida y vuelta (manifest.json)
        QVERIFY(rulesWith("quality.spike.k", 3.5).sha256() != a.sha256());
        QVERIFY(rulesWith("quality.fields.lat.range", QJsonArray{-80, 80}).sha256() != a.sha256());
    }

    // Unas reglas mal formadas (p. ej. un manifest.json editado a mano) no se
    // aplican a medias: se informa y quedan las de por defecto.
    void brokenRulesAreRejected_data()
    {
        QTest::addColumn<QString>("key");
        QTest::addColumn<QJsonValue>("value");
        QTest::newRow("rango invertido") << "fields.lat.range" << QJsonValue(QJsonArray{90, -90});
        QTest::newRow("tasa negativa") << "fields.yaw.maxRate" << QJsonValue(-1);
        QTest::newRow("escala negativa") << "fields.temp_c.spikeFloor" << QJsonValue(-0.1);
        QTest::newRow("ventana 2") << "spike.window" << QJsonValue(2);
        QTest::newRow("k 0") << "spike.k" << QJsonValue(0);
        QTest::newRow("satélites 1,5") << "fix.minSats" << QJsonValue(1.5);
        QTest::newRow("dt 0") << "rateMinDtS" << QJsonValue(0);
        QTest::newRow("clave desconocida") << "extra" << QJsonValue(1);
        QTest::newRow("campo desconocido") << "fields.servo9" << QJsonValue(QJsonObject{});
    }
    void brokenRulesAreRejected()
    {
        QFETCH(QString, key);
        QFETCH(QJsonValue, value);
        QJsonObject quality = QualityRules().toJson();
        const QStringList parts = key.split('.');
        if (parts.size() == 1) {
            quality.insert(parts[0], value);
        } else if (parts.size() == 2) {
            QJsonObject sub = quality.value(parts[0]).toObject();
            sub.insert(parts[1], value);
            quality.insert(parts[0], sub);
        } else {
            QJsonObject fields = quality.value(parts[0]).toObject();
            QJsonObject field = fields.value(parts[1]).toObject();
            field.insert(parts[2], value);
            fields.insert(parts[1], field);
            quality.insert(parts[0], fields);
        }
        QStringList errors;
        const QualityRules rules = QualityRules::fromJson(quality, &errors);
        QVERIFY2(!errors.isEmpty(), qPrintable(key));
        QCOMPARE(rules.sha256(), QualityRules().sha256());
    }

    void missingFieldIsRejected()
    {
        QJsonObject quality = QualityRules().toJson();
        QJsonObject fields = quality.value("fields").toObject();
        fields.remove("press_hpa");
        quality.insert("fields", fields);
        QStringList errors;
        QualityRules::fromJson(quality, &errors);
        QVERIFY(errors.join(' ').contains("press_hpa"));
    }

    // ---- Propiedades (ADR-0004 §4.1, punto 7) --------------------------------

    // Una rampa, a la mitad de la tasa máxima, nunca es pico ni tasa excesiva, en
    // ningún campo y a 5 o 50 Hz. Para los ángulos la rampa da vueltas completas.
    void rampIsNeverFlagged_data()
    {
        QTest::addColumn<int>("field");
        QTest::addColumn<double>("hz");
        for (SensorField f : kSpikeFields) {
            for (double hz : {5.0, 50.0}) {
                QTest::addRow("%s a %g Hz", SensorData::fieldName(f), hz) << int(f) << hz;
            }
        }
    }
    void rampIsNeverFlagged()
    {
        QFETCH(int, field);
        QFETCH(double, hz);
        const SensorField f = SensorField(field);
        DataCleaner cleaner;
        const FieldRule& rule = cleaner.rules().rule(f);
        const double slope = 0.5 * rule.maxRate;   // unidades por segundo
        // Sin salir del rango (los ángulos dan vueltas: no tienen ese límite).
        int n = 400;
        if (!QualityRules::isCircular(f))
            n = std::min(n, int(0.9 * (rule.max - base(f)) / (slope / hz)));
        QVERIFY(n >= 2 * cleaner.rules().spikeWindow());
        std::vector<double> values;
        for (int i = 0; i < n; ++i) {
            const double v = base(f) + slope * double(i) / hz;
            values.push_back(QualityRules::isCircular(f) ? wrapAngle(f, v) : v);
        }
        const Run r = run(cleaner, f, values, hz);
        QCOMPARE(r.changed, 0);
        QCOMPARE(r.spikes(f), 0);
        QCOMPARE(r.rates(f), 0);
        QCOMPARE(Run::count(r.invalid, f), 0);
    }

    // Un escalón grande tras ruido: es pico solo mientras la ventana conserva más
    // valores anteriores que posteriores (como mucho la mitad de la ventana) y es
    // tasa excesiva solo en la muestra del salto.
    void stepIsFlaggedBriefly_data()
    {
        QTest::addColumn<int>("field");
        for (SensorField f : kSpikeFields)
            QTest::addRow("%s", SensorData::fieldName(f)) << int(f);
    }
    void stepIsFlaggedBriefly()
    {
        QFETCH(int, field);
        const SensorField f = SensorField(field);
        DataCleaner cleaner;
        const FieldRule& rule = cleaner.rules().rule(f);
        const double hz = 50.0;
        const double step = 2.0 * rule.maxRate * cleaner.rules().rateMinDtS() + 50.0 * rule.spikeFloor;
        Noise noise;
        std::vector<double> values;
        for (int i = 0; i < 40; ++i)
            values.push_back(base(f) + 0.2 * rule.spikeFloor * noise.next());
        for (int i = 0; i < 60; ++i)
            values.push_back(base(f) + step + 0.2 * rule.spikeFloor * noise.next());
        const Run r = run(cleaner, f, values, hz);
        QCOMPARE(r.changed, 0);
        const int window = cleaner.rules().spikeWindow();
        int afterStep = 0;
        for (int i = 40; i < 100; ++i)
            afterStep += (r.spike[size_t(i)] & fieldBit(f)) ? 1 : 0;
        qInfo("%s: escalón de %g marcado como pico en %d muestras", SensorData::fieldName(f), step, afterStep);
        QVERIFY(afterStep >= 1);
        QVERIFY2(afterStep <= window / 2 + 1, qPrintable(QString::number(afterStep)));
        QVERIFY(r.lastSpike(f) < 40 + window);
        QCOMPARE(r.rates(f), 1);
        QVERIFY(r.rate[40] & fieldBit(f));
    }

    // Ruido normal sin señal: casi ningún pico (con k = 3, del orden de lo que
    // supera 3 desviaciones típicas) y ninguna tasa excesiva.
    void noiseIsRarelyFlagged_data() { stepIsFlaggedBriefly_data(); }
    void noiseIsRarelyFlagged()
    {
        QFETCH(int, field);
        const SensorField f = SensorField(field);
        DataCleaner cleaner;
        const FieldRule& rule = cleaner.rules().rule(f);
        Noise noise;
        std::vector<double> values;
        for (int i = 0; i < 2000; ++i)
            values.push_back(base(f) + 10.0 * rule.spikeFloor * noise.next());
        const Run r = run(cleaner, f, values, 1.0);
        QCOMPARE(r.changed, 0);
        QCOMPARE(r.rates(f), 0);
        const double share = 100.0 * r.spikes(f) / double(values.size());
        qInfo("%s: ruido normal marcado como pico en el %.2f %% de las muestras", SensorData::fieldName(f), share);
        QVERIFY2(share < 1.0, qPrintable(QString::number(share)));
    }

    // Un pico aislado: es pico una vez; la tasa marca el pico y la vuelta.
    void isolatedSpikeIsFlaggedOnce()
    {
        DataCleaner cleaner;
        Noise noise;
        std::vector<double> values;
        for (int i = 0; i < 30; ++i)
            values.push_back(100.0 + 0.1 * noise.next());
        values.push_back(400.0);   // +300 m en 0,02 s
        for (int i = 0; i < 30; ++i)
            values.push_back(100.0 + 0.1 * noise.next());
        const Run r = run(cleaner, SensorField::AltDiff, values, 50.0);
        QCOMPARE(r.changed, 0);
        QCOMPARE(r.spikes(SensorField::AltDiff), 1);
        QVERIFY(r.spike[30] & fieldBit(SensorField::AltDiff));
        QCOMPARE(r.rates(SensorField::AltDiff), 2);
        QVERIFY(r.rate[30] & fieldBit(SensorField::AltDiff));
        QVERIFY(r.rate[31] & fieldBit(SensorField::AltDiff));
    }

    // Cruce de 360° -> 0° (yaw) y de 180° -> -180° (roll, pitch), en ambos
    // sentidos, con ruido: ni pico ni tasa (DAT-06).
    void angleCrossingIsNotFlagged_data()
    {
        QTest::addColumn<int>("field");
        QTest::addColumn<double>("degPerSample");
        for (SensorField f : {SensorField::Roll, SensorField::Pitch, SensorField::Yaw}) {
            for (double step : {0.5, -0.5, 7.0, -7.0}) {
                QTest::addRow("%s %+g°/muestra", SensorData::fieldName(f), step) << int(f) << step;
            }
        }
    }
    void angleCrossingIsNotFlagged()
    {
        QFETCH(int, field);
        QFETCH(double, degPerSample);
        const SensorField f = SensorField(field);
        const double start = f == SensorField::Yaw ? 300.0 : 120.0;
        Noise noise;
        std::vector<double> values;
        for (int i = 0; i < 200; ++i)
            values.push_back(wrapAngle(f, start + degPerSample * i + 0.05 * noise.next()));
        DataCleaner cleaner;
        const Run r = run(cleaner, f, values, 50.0);
        QCOMPARE(r.changed, 0);
        QCOMPARE(r.spikes(f), 0);
        QCOMPARE(r.rates(f), 0);
    }

    // La tasa usa el tiempo de recepción; en una ráfaga (Δt ≈ 0) cuenta rateMinDtS.
    void rateUsesReceptionTime()
    {
        const auto jumpFlagged = [](int64_t dtNs, const QualityRules& rules = QualityRules()) {
            DataCleaner cleaner(rules);
            SensorData a = sample(0);
            a.AltDiff = 0.0f;
            a.rxMonoNs = 1000000000;
            cleaner.assess(a);
            SensorData b = sample(1);
            b.AltDiff = 30.0f;
            b.rxMonoNs = a.rxMonoNs + dtNs;
            cleaner.assess(b);
            return b.isSuspect(SensorField::AltDiff) && (b.rateMask & fieldBit(SensorField::AltDiff));
        };
        QVERIFY(!jumpFlagged(1000000000));   // 30 m/s
        QVERIFY(jumpFlagged(10000000));      // Δt 0,01 s < rateMinDtS: 30 m / 0,02 s = 1500 m/s
        QVERIFY(jumpFlagged(0));             // ráfaga: 30 m / 0,02 s = 1500 m/s
        QVERIFY(!jumpFlagged(0, rulesWith("quality.rateMinDtS", 0.05)));          // 600 m/s
        QVERIFY(!jumpFlagged(10000000, rulesWith("quality.fields.alt_rel_m.maxRate", 0)));   // sin regla
    }

    // Sin tiempos de recepción (sesiones convertidas de formatos antiguos) la
    // tasa no se evalúa; el resto de reglas sí.
    void withoutReceptionTimesRateIsNotEvaluated()
    {
        DataCleaner cleaner;
        SensorData a = sample(0);
        a.rxMonoNs = 0;
        a.AltDiff = 0.0f;
        cleaner.assess(a);
        SensorData b = sample(1);
        b.rxMonoNs = 0;
        b.AltDiff = 5000.0f;
        cleaner.assess(b);
        QCOMPARE(b.rateMask, 0u);
        b.latitude = 95.0;
        cleaner.assess(b);
        QVERIFY(b.isInvalid(SensorField::Latitude));
    }

    // Sin fix: se marcan latitud y longitud, que se conservan y se publican.
    void noFixFlagsOnlyThePosition()
    {
        const auto flagsFor = [](int sats, const QualityRules& rules = QualityRules()) {
            DataCleaner cleaner(rules);
            SensorData d = sample();
            d.satellites = sats;
            cleaner.assess(d);
            return d;
        };
        const uint32_t position = fieldBit(SensorField::Latitude) | fieldBit(SensorField::Longitude);
        SensorData three = flagsFor(3);
        QCOMPARE(three.noFixMask, position);
        QCOMPARE(three.suspectMask & position, position);
        QCOMPARE(three.invalidMask, 0u);
        QVERIFY(std::isfinite(three.numeric(SensorField::Latitude)));   // se publica
        QCOMPARE(flagsFor(4).noFixMask, 0u);
        QCOMPARE(flagsFor(-1).noFixMask, 0u);    // satélites sin dato: no se puede juzgar
        QCOMPARE(flagsFor(150).noFixMask, 0u);   // satélites inválidos: tampoco
        QCOMPARE(flagsFor(0, rulesWith("quality.fix.minSats", 0)).noFixMask, 0u);
        SensorData noLat = sample();
        noLat.satellites = 2;
        noLat.latitude = SensorData::kNaN;
        DataCleaner cleaner;
        cleaner.assess(noLat);
        QCOMPARE(noLat.noFixMask, fieldBit(SensorField::Longitude));   // un dato ausente no se marca
    }

    // Valores faltantes intercalados: no se marcan, no entran en el historial y la
    // tasa compara con el último valor válido.
    void missingValuesAreSkipped()
    {
        DataCleaner cleaner;
        std::vector<double> values;
        Noise noise;
        for (int i = 0; i < 60; ++i)
            values.push_back(i % 3 == 1 ? SensorData::kNaN : 752.0 + 0.02 * noise.next());
        const Run r = run(cleaner, SensorField::Pressure, values, 5.0);
        QCOMPARE(r.changed, 0);
        QCOMPARE(r.spikes(SensorField::Pressure) + r.rates(SensorField::Pressure), 0);
    }

    // El rango es cerrado y configurable: sus extremos son válidos.
    void rangeBoundsAreInclusive()
    {
        DataCleaner cleaner;
        SensorData d = sample();
        d.latitude = 90.0;
        d.longitude = -180.0;
        d.Servo1 = 0.0f;
        d.Servo2 = 180.0f;
        cleaner.assess(d);
        QCOMPARE(d.invalidMask, 0u);
        DataCleaner narrow(rulesWith("quality.fields.temp_c.range", QJsonArray{-10, 40}));
        SensorData hot = sample();
        hot.temperature = 41.0f;
        narrow.assess(hot);
        QCOMPARE(hot.invalidMask, fieldBit(SensorField::Temperature));
    }

    // La misma secuencia con las mismas reglas da las mismas marcas (base del
    // reproceso determinista); setRules() empieza con el historial vacío.
    void sameInputSameFlags()
    {
        Noise noise;
        std::vector<double> values;
        for (int i = 0; i < 300; ++i)
            values.push_back(100.0 + (i % 50 == 0 ? 80.0 : 0.5 * noise.next()));
        DataCleaner a, b;
        const Run ra = run(a, SensorField::AltDiff, values, 20.0);
        const Run rb = run(b, SensorField::AltDiff, values, 20.0);
        QCOMPARE(ra.spike, rb.spike);
        QCOMPARE(ra.rate, rb.rate);
        b.setRules(QualityRules());
        QCOMPARE(run(b, SensorField::AltDiff, values, 20.0).spike, ra.spike);
    }
};

QTEST_GUILESS_MAIN(TestQualityRules)
#include "tst_quality_rules.moc"

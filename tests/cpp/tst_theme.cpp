// Sistema de diseño (Etapa 4, UI-06, UI-08, UI-09; Documento 8 §3).
//
// Contraste WCAG 2.x medido en las pruebas, en los dos temas: texto ≥ 4,5:1,
// colores de las gráficas ≥ 3:1 (objetos gráficos) también sobre el fondo de
// aviso y de crítico. La hoja de estilo sale de los tokens (ningún token sin
// resolver), con tamaños de fuente en puntos, y el código de la interfaz ya no
// fija fuentes en píxeles. El tema se cambia y se guarda en la configuración.
#include "BuhoTestSupport.h"
#include "FakeProbes.h"
#include "NotificationCenter.h"
#include "AlertBanner.h"
#include "Theme.h"
#include "WindowManager.h"

#include <QApplication>
#include <QDirIterator>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QtTest>

using namespace buho_test;

namespace {

const Theme::Mode kModes[] = {Theme::Mode::Dark, Theme::Mode::Light};

QString name(Theme::Mode m) { return Theme::modeName(m); }

} // namespace

class TestTheme : public QObject
{
    Q_OBJECT

private slots:
    void init() { resetProbes(); }

    void wcagFormula()
    {
        QCOMPARE(Theme::contrast(Qt::black, Qt::white), 21.0);
        QCOMPARE(Theme::contrast(Qt::white, Qt::white), 1.0);
        // Valores del Documento 8 §2.1, medidos sobre el código anterior.
        QVERIFY(qAbs(Theme::contrast(Qt::white, QColor("#FF0000")) - 4.0) < 0.01);
        QVERIFY(qAbs(Theme::contrast(QColor("#0000FF"), Qt::black) - 2.44) < 0.01);
    }

    // Texto normal ≥ 4,5:1 sobre cualquier fondo del tema.
    void textContrast_data()
    {
        QTest::addColumn<int>("mode");
        for (Theme::Mode m : kModes)
            QTest::addRow("%s", qPrintable(name(m))) << int(m);
    }
    void textContrast()
    {
        QFETCH(int, mode);
        const Theme::Palette& p = Theme::palette(Theme::Mode(mode));
        for (const QColor& bg : {p.bg, p.surface, p.surface2}) {
            for (const QColor& fg : {p.text, p.textMuted, p.accent, p.ok, p.warn, p.crit, p.focus}) {
                const double c = Theme::contrast(fg, bg);
                QVERIFY2(c >= 4.5, qPrintable(QString("%1 sobre %2: %3").arg(fg.name(), bg.name()).arg(c)));
            }
        }
        QVERIFY(Theme::contrast(p.onAccent, p.accent) >= 4.5);   // botón primario
        QVERIFY(Theme::contrast(p.onCrit, p.crit) >= 4.5);       // botón de peligro
        // En los avisos el texto va sobre el fondo teñido.
        for (const QColor& tint : {p.warnTint, p.critTint})
            QVERIFY2(Theme::contrast(p.text, tint) >= 4.5, qPrintable(tint.name()));
    }

    // Gráficas: cada familia ≥ 3:1 sobre la superficie y sobre los fondos de
    // aviso y crítico (antes, Longitud 2,4:1 y Presión 2,2:1 sobre negro).
    void chartContrast_data() { textContrast_data(); }
    void chartContrast()
    {
        QFETCH(int, mode);
        const Theme::Palette& p = Theme::palette(Theme::Mode(mode));
        for (const QColor& series : p.family) {
            for (const QColor& bg : {p.surface, p.warnTint, p.critTint}) {
                const double c = Theme::contrast(series, bg);
                QVERIFY2(c >= 3.0, qPrintable(QString("%1 sobre %2: %3").arg(series.name(), bg.name()).arg(c)));
            }
        }
        QCOMPARE(QSet<QRgb>({p.family[0].rgb(), p.family[1].rgb(), p.family[2].rgb(), p.family[3].rgb()}).size(), 4);
    }

    // El estado nunca va solo con color: cada nivel tiene su icono y su nombre.
    void levelsHaveGlyphAndText()
    {
        QSet<QString> glyphs, names;
        for (Theme::Level l : {Theme::Level::Off, Theme::Level::Ok, Theme::Level::Warn, Theme::Level::Crit}) {
            glyphs << Theme::levelGlyph(l);
            names << Theme::levelName(l);
        }
        QCOMPARE(glyphs.size(), 4);
        QCOMPARE(names.size(), 4);
    }

    void styleSheetComesFromTokens_data() { textContrast_data(); }
    void styleSheetComesFromTokens()
    {
        QFETCH(int, mode);
        const QString qss = Theme::styleSheet(Theme::Mode(mode));
        QVERIFY(!qss.contains('@'));   // ningún token sin resolver
        QVERIFY(qss.contains(Theme::palette(Theme::Mode(mode)).surface.name(), Qt::CaseInsensitive));
        // UI-08: tamaños de fuente en puntos (escalan con los ppp), nunca en px.
        QVERIFY(!QRegularExpression("font-size:\\s*\\d+(\\.\\d+)?px").match(qss).hasMatch());
        const auto sizes = QRegularExpression("font-size:\\s*([\\d.]+)pt").globalMatch(qss);
        auto it = sizes;
        int count = 0;
        while (it.hasNext()) {
            const double pt = it.next().captured(1).toDouble();
            QVERIFY2(pt >= Theme::Type::caption, qPrintable(QString::number(pt)));
            ++count;
        }
        QVERIFY(count >= 4);
    }

    // UI-08: el código de la interfaz no fija fuentes en píxeles.
    void uiCodeHasNoPixelFonts()
    {
        QStringList offenders;
        for (const char* dir : {"/Source_Files", "/Header_Files"}) {
            QDirIterator it(QStringLiteral(BUHO_SOURCE_ROOT) + dir, {"*.cpp", "*.h"}, QDir::Files);
            while (it.hasNext()) {
                const QString path = it.next();
                const QString text = QString::fromUtf8(readAll(path));
                if (QRegularExpression("font-size:\\s*\\d+px").match(text).hasMatch()
                    || text.contains("setPixelSize("))
                    offenders << QFileInfo(path).fileName();
            }
        }
        QVERIFY2(offenders.isEmpty(), qPrintable(offenders.join(", ")));
    }

    // El tema se aplica a toda la aplicación, avisa a las vistas y, si se pide,
    // se guarda en el archivo del usuario (ui.theme).
    void themeIsAppliedAndSaved()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        WindowManager windows;
        QSignalSpy changed(&windows, &WindowManager::themeChanged);
        windows.setThemeMode(Theme::Mode::Light, true);
        QCOMPARE(changed.count(), 1);
        QCOMPARE(windows.themeMode(), Theme::Mode::Light);
        QCOMPARE(qApp->styleSheet(), Theme::styleSheet(Theme::Mode::Light));
        QCOMPARE(qApp->palette().color(QPalette::Window), Theme::palette(Theme::Mode::Light).bg);
        const QJsonObject saved = readJsonObject(ws.configFile());
        QCOMPARE(saved.value("ui").toObject().value("theme").toString(), QString("light"));
        windows.setThemeMode(Theme::Mode::Dark);
        QCOMPARE(qApp->styleSheet(), Theme::styleSheet(Theme::Mode::Dark));
        QCOMPARE(readJsonObject(ws.configFile()).value("ui").toObject().value("theme").toString(), QString("light"));
        QCOMPARE(Theme::modeFromName("LIGHT"), Theme::Mode::Light);
        QCOMPARE(Theme::modeFromName("otro"), Theme::Mode::Dark);
    }

    // UI-02: centro de notificaciones y franja de aviso con reconocimiento.
    void notificationsAreGroupedAndAcknowledged()
    {
        NotificationCenter center;
        AlertBanner banner(&center);
        QVERIFY(banner.text().isEmpty());
        const quint64 a = center.post(Theme::Level::Warn, "Puerto serie", "COM3 no responde", "Revise el cable");
        QCOMPARE(center.post(Theme::Level::Warn, "Puerto serie", "COM3 no responde"), a);   // agrupada
        QCOMPARE(center.all().size(), 1);
        QCOMPARE(center.all().first().count, 2);
        QVERIFY(banner.text().contains(QString::fromUtf8("▲ Aviso · Puerto serie: COM3 no responde (×2) — Revise el cable")));
        const quint64 b = center.post(Theme::Level::Crit, "Almacenamiento", "Disco lleno");
        QVERIFY(banner.text().startsWith(QString::fromUtf8("✖ Crítico · Almacenamiento")));   // la más grave primero
        center.post(Theme::Level::Ok, "Puerto serie", "COM3 abierto de nuevo");   // informativa: no ocupa la franja
        QCOMPARE(center.mostRelevant().id, b);
        center.acknowledge(b);
        QVERIFY(banner.text().contains("Puerto serie"));
        center.acknowledgeAll();
        QVERIFY(banner.text().isEmpty());
        QCOMPARE(center.unacknowledgedCount(), 0);
        QCOMPARE(center.all().size(), 3);   // reconocidas, siguen en el historial
        for (int i = 0; i < NotificationCenter::kMaxKept + 10; ++i)
            center.post(Theme::Level::Warn, QString("origen %1").arg(i), "x");
        QCOMPARE(center.all().size(), NotificationCenter::kMaxKept);   // memoria acotada
    }
};

QTEST_MAIN(TestTheme)
#include "tst_theme.moc"

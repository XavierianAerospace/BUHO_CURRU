// Autodiagnóstico de la instalación (Etapa 6; Documento 13 §7): lo que
// comprueba `XAE_003_Telemetry --self-test` en el equipo donde se instala.
#include "BuhoTestSupport.h"
#include "DeploymentCheck.h"
#include "core/config/AppConfig.h"

#include <QtTest>

using namespace buho_test;

namespace {

const DeploymentCheck::Item* find(const QVector<DeploymentCheck::Item>& items, const QString& name)
{
    for (const DeploymentCheck::Item& i : items)
        if (i.name == name)
            return &i;
    return nullptr;
}

} // namespace

class TestDeploymentCheck : public QObject
{
    Q_OBJECT

private slots:
    // En el árbol de compilación todo lo imprescindible está.
    void buildTreePasses()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        AppConfig config;
        const auto items = DeploymentCheck::run(config);
        const QString text = DeploymentCheck::report(items);
        QVERIFY2(DeploymentCheck::passed(items), qPrintable(text));
        for (const char* name : {"Versión", "Bibliotecas de Qt", "Plugin de plataforma", "Lector GIF", "Lector PNG",
                                 "Recursos compilados", "Carpeta de datos", "OpenGL", "Puertos serie", "ffmpeg",
                                 "Visor (mapa 3D y ángulo de ataque)",
                                 "Mapa 3D (servidor)", "Mapa 3D (.mbtiles)"})
            QVERIFY2(find(items, QString::fromUtf8(name)), name);
        QCOMPARE(find(items, "Recursos compilados")->status, DeploymentCheck::Status::Ok);
        QCOMPARE(find(items, "Lector GIF")->status, DeploymentCheck::Status::Ok);
        QVERIFY(text.contains("Resultado: correcto"));
        QVERIFY(text.contains(QCoreApplication::applicationVersion()));
    }

    // Un fallo imprescindible hace fallar el resultado; un aviso no.
    void failuresAndWarnings()
    {
        using DeploymentCheck::Status;
        QVector<DeploymentCheck::Item> items{{"A", Status::Ok, "x"}, {"B", Status::Warning, "y"}};
        QVERIFY(DeploymentCheck::passed(items));
        items.append({"C", Status::Failed, "z"});
        QVERIFY(!DeploymentCheck::passed(items));
        const QString text = DeploymentCheck::report(items);
        QVERIFY(text.contains("[AVISO] B: y"));
        QVERIFY(text.contains("[FALLO] C: z"));
        QVERIFY(text.contains("Resultado: FALLO"));
    }

    void reportIsWritten()
    {
        Workspace ws;
        const QString path = ws.path("informe.txt");
        QVERIFY(DeploymentCheck::writeReport({{"A", DeploymentCheck::Status::Ok, "x"}}, path));
        QVERIFY(readLines(path).contains("[OK] A: x"));
        QVERIFY(!DeploymentCheck::writeReport({}, ws.path("no/existe/informe.txt")));
    }
};

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setApplicationName("BUHO_CURRU");
    QCoreApplication::setApplicationVersion(QStringLiteral(BUHO_VERSION));
    TestDeploymentCheck test;
    return QTest::qExec(&test, argc, argv);
}
#include "tst_deployment_check.moc"

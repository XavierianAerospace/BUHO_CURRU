// Ventana «Trayectoria 3D y cámaras»: lo que se corrigió sin cambiar su
// división (cámaras 2×2 a la izquierda, trayectoria a la derecha) ni sus
// herramientas (cámara a pantalla completa, imagen en imagen, trayectoria a
// pantalla completa con doble clic).
//
// Las tarjetas de cámara y el recuadro de miniaturas se prueban offscreen. La
// vista 3D (Q3DScatter) necesita OpenGL: sus pruebas se omiten sin él (la CI
// usa offscreen) y se ejecutan en un equipo con pantalla.
#include "BuhoTestSupport.h"
#include "FakeProbes.h"
#include "CameraWidget.h"
#include "Graph3DWindow.h"
#include "GeoAxisFormatter.h"
#include "SensorManager.h"
#include "Theme.h"
#include "WindowManager.h"
#include "core/bus/TelemetryBus.h"

#include <QDir>
#include <QElapsedTimer>
#include <QLabel>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLWidget>
#include <QSignalSpy>
#include <QWindow>
#include <QtTest>

#include <QtDataVisualization/QCustom3DItem>
#include <QtDataVisualization/Q3DCamera>
#include <QtDataVisualization/Q3DScene>
#include <QtDataVisualization/QScatter3DSeries>
#include <QtDataVisualization/QScatterDataProxy>
#include <QtDataVisualization/QValue3DAxis>

#include <cmath>
#include <memory>

using namespace buho_test;

namespace {

bool hiddenOpenGlTest()
{
    return qEnvironmentVariable("BUHO_TEST_HIDE_OPENGL") == "1";
}

QImage frame(int w = 640, int h = 360)
{
    QImage img(w, h, QImage::Format_RGB888);
    img.fill(Qt::darkGray);
    return img;
}

QString labelText(QWidget* root, const char* name)
{
    auto* l = root->findChild<QLabel*>(name);
    return l ? l->text() : QString();
}

bool openGlAvailable()
{
    QOffscreenSurface surface;
    surface.create();
    QOpenGLContext ctx;
    return ctx.create() && ctx.makeCurrent(&surface);
}

SensorData fix(double lat, double lon, double seconds, float alt = 0.0f)
{
    SensorData d;
    d.latitude = lat;
    d.longitude = lon;
    d.AltDiff = alt;
    d.rxMonoNs = qint64(seconds * 1e9);
    return d;
}

// Ventana de trayectoria con la adquisición y el coordinador reales.
struct Rig {
    Workspace ws;
    TelemetryBus bus;
    SensorManager manager{&bus};
    WindowManager windows;
    std::unique_ptr<Graph3DWindow> window;

    explicit Rig(bool hidden = false)
    {
        serialOpenSucceeds() = true;
        manager.setSerialDefaults("COM3", 115200);
        windows.setSensorManager(&manager);
        window = std::make_unique<Graph3DWindow>(&windows);
        window->setAttribute(Qt::WA_DeleteOnClose, false);
        window->setAttribute(Qt::WA_DontShowOnScreen, hidden || hiddenOpenGlTest());
        window->resize(1400, 800);
        window->show();
    }
    ~Rig()
    {
        window.reset();
        manager.shutdown();
    }
};

} // namespace

class TestTrajectoryWindow : public QObject
{
    Q_OBJECT

private slots:
    void resizingPreservesTheUsersZoom()
    {
        if (!openGlAvailable())
            QSKIP("Sin OpenGL para mostrar la trayectoria");
        Rig rig(/*hidden=*/true);
        auto* graph = rig.window->scatter();
        QVERIFY(graph);
        QTRY_VERIFY(graph->width() > 0 && graph->height() > 0);
        auto* camera = graph->scene()->activeCamera();
        const float original = camera->zoomLevel();
        camera->setZoomLevel(original * 1.25f);
        const float adjusted = camera->zoomLevel();
        QVERIFY(adjusted > original);
        const QSize initialSize = graph->size();
        rig.window->resize(1450, 620);
        QTRY_VERIFY(graph->size() != initialSize);
        rig.window->resize(1400, 800);
        QTRY_COMPARE(graph->size(), initialSize);
        QVERIFY(std::abs(camera->zoomLevel() - adjusted) < 0.5f);
    }

    void cameraRendererPreservesRowsAndUpdatesTheTexture()
    {
        if (!openGlAvailable())
            QSKIP("Sin un contexto OpenGL para verificar la textura");
        CameraWidget camera("Prueba");
        camera.setAttribute(Qt::WA_DontShowOnScreen);
        camera.resize(360, 240);
        camera.show();
        auto* renderer = camera.findChild<QOpenGLWidget*>();
        QVERIFY(renderer);
        QTRY_VERIFY(renderer->isValid());
        QImage image(7, 8, QImage::Format_RGB888);  // 21 bytes útiles + 3 de relleno por fila
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x)
                image.setPixelColor(x, y, y < image.height() / 2 ? Qt::red : Qt::blue);
        camera.setFrame(image);
        const QImage drawn = renderer->grabFramebuffer();
        QVERIFY(!drawn.isNull());
        QCOMPARE(drawn.pixelColor(drawn.width() / 2, drawn.height() / 4).red(), 255);
        QCOMPARE(drawn.pixelColor(drawn.width() / 2, drawn.height() * 3 / 4).blue(), 255);
        image.fill(Qt::green);
        camera.setFrame(image);
        const QImage updated = renderer->grabFramebuffer();
        QCOMPARE(updated.pixelColor(updated.width() / 2, updated.height() / 2).green(), 255);
    }

    // UI-01: antes «Calidad Imagen/Señal: --%» siempre, porque nada lo medía.
    // Ahora fps y resolución de los frames recibidos; sin frames, «--».
    void cameraCardShowsMeasuredFpsAndResolution()
    {
        CameraWidget cam("Prueba");
        cam.resize(400, 300);
        cam.show();
        QCOMPARE(labelText(&cam, "cameraFps"), QString("Video: -- fps"));
        QCOMPARE(labelText(&cam, "cameraResolution"), QString("Resolución: --"));

        QElapsedTimer t;
        t.start();
        while (t.elapsed() < 1300) {   // ~30 fps durante 1,3 s
            cam.setFrame(frame());
            QTest::qWait(33);
        }
        QCOMPARE(labelText(&cam, "cameraResolution"), QString("Resolución: 640×360"));
        const QString fps = labelText(&cam, "cameraFps");
        bool ok = false;
        const int n = fps.section(' ', 1, 1).toInt(&ok);
        QVERIFY2(ok && n >= 10 && n <= 40, qPrintable(fps));   // holgado: el temporizador de la prueba varía
        QVERIFY(labelText(&cam, "cameraStatus").contains("CONECTADO"));

        // El vigilante (3 s sin frames) devuelve las métricas a «sin dato».
        QTRY_COMPARE_WITH_TIMEOUT(labelText(&cam, "cameraFps"), QString("Video: -- fps"), 5000);
        QCOMPARE(labelText(&cam, "cameraResolution"), QString("Resolución: --"));
        QVERIFY(labelText(&cam, "cameraStatus").contains("DESCONECTADO"));
    }

    // La resolución es la de la cámara cuando el receptor la conoce (la imagen
    // mostrada es siempre 640×360).
    void cameraCardShowsTheSourceResolution()
    {
        CameraWidget cam("Prueba");
        cam.show();
        cam.setSourceSize(QSize(1280, 720));
        cam.setFrame(frame());
        QCOMPARE(labelText(&cam, "cameraResolution"), QString("Resolución: 1280×720"));
    }

    // El clic cuenta al soltar dentro de la tarjeta (como un botón).
    void cameraClickCountsOnRelease()
    {
        CameraWidget cam("Prueba");
        cam.resize(400, 300);
        cam.show();
        QVERIFY(QTest::qWaitForWindowExposed(&cam));
        QSignalSpy clicked(&cam, &CameraWidget::clicked);
        QTest::mousePress(&cam, Qt::LeftButton, {}, QPoint(200, 100));
        QCOMPARE(clicked.count(), 0);
        QTest::mouseRelease(&cam, Qt::LeftButton, {}, QPoint(200, 100));
        QCOMPARE(clicked.count(), 1);
    }

    // Antes: arrastrar desde una miniatura cambiaba de cámara y el recuadro solo
    // se movía desde su borde de 2 px. Ahora el arrastre lo mueve y un clic sin
    // arrastre sigue cambiando de cámara.
    void pictureInPictureDragsFromAThumbnail()
    {
        QWidget area;
        area.resize(900, 600);
        auto* pip = new PiPContainer(&area);
        auto* a = new CameraWidget("A");
        auto* b = new CameraWidget("B");
        for (CameraWidget* c : {a, b}) {
            c->setCompactMode(true);
            c->setFixedSize(150, 110);
            pip->addThumbnail(c);
        }
        area.show();
        pip->show();
        pip->place({20, 20});
        QVERIFY(QTest::qWaitForWindowExposed(&area));
        QSignalSpy clickedA(a, &CameraWidget::clicked);

        const QPoint start = pip->pos();
        QTest::mousePress(a, Qt::LeftButton, {}, QPoint(75, 55));
        QTest::mouseMove(a, QPoint(115, 85));
        QTest::mouseMove(a, QPoint(175, 135));
        QTest::mouseRelease(a, Qt::LeftButton, {}, QPoint(175, 135));
        QVERIFY2(pip->pos() != start, "el recuadro no se movió");
        QCOMPARE(clickedA.count(), 0);   // el arrastre no cambia de cámara

        QTest::mouseClick(a, Qt::LeftButton, {}, QPoint(75, 55));
        QCOMPARE(clickedA.count(), 1);   // un clic sí
    }

    // El recuadro no sale del área: ni al colocarlo ni al achicar la ventana.
    void pictureInPictureStaysInsideTheArea()
    {
        QWidget area;
        area.resize(900, 600);
        auto* pip = new PiPContainer(&area);
        auto* c = new QWidget;
        c->setFixedSize(150, 110);
        pip->addThumbnail(c);
        area.show();
        pip->show();
        pip->place({5000, 5000});
        QVERIFY(area.rect().contains(pip->geometry()));
        area.resize(400, 300);
        QTRY_VERIFY(area.rect().contains(pip->geometry()));

        // En franja (trayectoria a pantalla completa) no se arrastra.
        pip->setDocked(true);
        const QPoint at = pip->pos();
        QTest::mousePress(pip, Qt::LeftButton, {}, QPoint(1, 1));
        QTest::mouseMove(pip, QPoint(60, 60));
        QTest::mouseRelease(pip, Qt::LeftButton, {}, QPoint(60, 60));
        QCOMPARE(pip->pos(), at);
    }

    // --- Con OpenGL (se omiten offscreen) ---------------------------------

    // Longitud, latitud y altura. Por dentro, Este y Norte en metros desde la
    // primera posición válida (misma escala); los ejes se rotulan en grados.
    void trajectoryIsInMetresFromTheFirstFix()
    {
        if (!openGlAvailable())
            QSKIP("Sin OpenGL (offscreen): la vista 3D no se puede crear");
        Rig rig;
        rig.bus.publish(fix(4.65, -74.1, 0.0, 0.0f));
        rig.bus.publish(fix(4.651, -74.1, 1.0, 50.0f));      // 110,58 m al norte (sobre el elipsoide)
        SensorData noAltitude = fix(4.7, -74.0, 1.5);
        noAltitude.AltDiff = SensorData::kNaNf;              // sin altura: no se dibuja
        rig.bus.publish(noAltitude);
        rig.bus.publish(fix(4.651, -74.099, 2.0, 120.0f));   // y 110,95 m al este, a 120 m
        rig.window->flushTrajectory();

        QVERIFY(rig.window->origin().has_value());
        QCOMPARE(rig.window->origin()->originLatitude(), 4.65);
        Q3DScatter* g = rig.window->scatter();
        QCOMPARE(g->axisX()->title(), QString("Longitud (°)"));
        QCOMPARE(g->axisZ()->title(), QString("Latitud (°)"));
        QCOMPARE(g->axisY()->title(), QString("Altura (m)"));

        // Trayectoria (las dos primeras) y estela (las dos últimas).
        QScatter3DSeries* trail = g->seriesList().at(1);
        QCOMPARE(trail->dataProxy()->itemCount(), 2);
        const QVector3D last = trail->dataProxy()->itemAt(1)->position();
        QVERIFY2(std::abs(last.x() - 110.95f) < 0.1f, qPrintable(QString::number(last.x())));
        QVERIFY2(std::abs(last.z() - 110.58f) < 0.1f, qPrintable(QString::number(last.z())));
        QCOMPARE(last.y(), 120.0f);
        QCOMPARE(rig.window->scatter()->seriesList().at(0)->dataProxy()->itemCount(), 1);   // 3 puntos: 1 + estela de 2

        // El tiempo, que ya no es un eje, aparece al seleccionar un punto.
        trail->setSelectedItem(1);
        QVERIFY2(trail->itemLabelFormat().endsWith(" · 2.0 s"), qPrintable(trail->itemLabelFormat()));

        // El cohete: la punta en la última posición.
        QCustom3DItem* rocket = rig.window->rocket();
        QVERIFY(rocket);
        QVERIFY(rocket->isVisible());
        QCOMPARE(rocket->position(), last);
        QVERIFY(!trail->isVisible());   // sin las esferas rojas
        // La cola apunta a la penúltima (al norte y más abajo): en la vista el
        // Z de los datos va invertido y la altura hacia abajo es -y.
        const QVector3D toTail = rocket->rotation().rotatedVector(QVector3D(0, 1, 0));
        QVERIFY2(toTail.z() > 0.0f && toTail.y() < 0.0f,
                 qPrintable(QString("%1 %2 %3").arg(toTail.x()).arg(toTail.y()).arg(toTail.z())));
        QVERIFY(rocket->scaling().y() >= 1.4f);

        // Misma escala en los dos ejes horizontales.
        QCOMPARE(g->axisX()->max() - g->axisX()->min(), g->axisZ()->max() - g->axisZ()->min());
        QVERIFY(g->axisX()->min() <= 0.0f && g->axisX()->max() >= 110.9f);
    }

    // Rótulos en grados con los decimales que hacen falta para el ancho del eje.
    void axisLabelsAreInDegrees()
    {
        GeoAxisFormatter lon(GeoAxisFormatter::Kind::Longitude);
        GeoAxisFormatter lat(GeoAxisFormatter::Kind::Latitude);
        QCOMPARE(lon.labelFor(0.0, 1000.0), QString("—"));   // sin origen todavía
        const std::optional<LocalTangentPlane> origin = LocalTangentPlane(4.65, -74.1);
        lon.setOrigin(origin);
        lat.setOrigin(origin);
        QCOMPARE(lon.labelFor(0.0, 1000.0), QString("-74.1000°"));
        QCOMPARE(lat.labelFor(110.58, 1000.0), QString("4.6510°"));
        QCOMPARE(GeoAxisFormatter::decimalsFor(1000.0), 4);         // 1 km: 0,0018° por división
        QCOMPARE(GeoAxisFormatter::decimalsFor(1000000.0), 1);      // 1000 km
    }

    // Antes, tras «Reiniciar» la trayectoria volvía a un azul fijo distinto del tema.
    void resetKeepsTheThemeColourAndOrigin()
    {
        if (!openGlAvailable())
            QSKIP("Sin OpenGL (offscreen): la vista 3D no se puede crear");
        Rig rig;
        rig.bus.publish(fix(4.65, -74.1, 0.0));
        rig.window->flushTrajectory();
        rig.window->resetData();
        QVERIFY(!rig.window->origin().has_value());
        const QColor expected = Theme::familyColor(rig.windows.themeMode(), Theme::Family::Gnss);
        QCOMPARE(rig.window->scatter()->seriesList().at(0)->baseColor(), expected);

        rig.bus.publish(fix(10.0, 20.0, 0.0));   // nuevo origen
        QCOMPARE(rig.window->origin()->originLatitude(), 10.0);
    }

    // Antes, el doble clic no hacía nada (el filtro estaba en el contenedor y el
    // evento llega a la ventana 3D) y la barra superior se repartía el alto.
    void doubleClickPutsTheTrajectoryFullWindowWithTheCamerasOnTop()
    {
        if (!openGlAvailable())
            QSKIP("Sin OpenGL (offscreen): la vista 3D no se puede crear");
        Rig rig;
        if (hiddenOpenGlTest())
            QCoreApplication::processEvents();
        else
            QVERIFY(QTest::qWaitForWindowExposed(rig.window.get()));
        QCOMPARE(rig.window->maximizeMode(), Graph3DWindow::Grid);
        const int gridHeight = rig.window->trajectoryContainer()->height();

        QMouseEvent dbl(QEvent::MouseButtonDblClick, QPointF(50, 50), QPointF(50, 50), Qt::LeftButton,
                        Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(rig.window->scatter(), &dbl);
        QTRY_COMPARE(rig.window->maximizeMode(), Graph3DWindow::Graph3D);
        QTRY_VERIFY(rig.window->pictureInPicture()->isVisible());
        QVERIFY(rig.window->pictureInPicture()->isDocked());
        QVERIFY(!rig.window->camerasContainer()->isVisible());
        QCOMPARE(rig.window->pictureInPicture()->layout()->count(), 4);
        QTRY_VERIFY(rig.window->trajectoryContainer()->width() > rig.window->width() * 0.9);
        // La franja de miniaturas va encima de la trayectoria, no sobre ella.
        QVERIFY(rig.window->pictureInPicture()->geometry().bottom() < rig.window->trajectoryContainer()->geometry().top());
        QVERIFY(rig.window->trajectoryContainer()->height() > gridHeight - 200);

        QMouseEvent again(QEvent::MouseButtonDblClick, QPointF(50, 50), QPointF(50, 50), Qt::LeftButton,
                          Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(rig.window->scatter(), &again);
        QTRY_COMPARE(rig.window->maximizeMode(), Graph3DWindow::Grid);
        QTRY_VERIFY(rig.window->camerasContainer()->isVisible());
        QVERIFY(!rig.window->pictureInPicture()->isVisible());
    }

    // Antes el recuadro de miniaturas se colocaba sobre la barra superior.
    void pictureInPictureIsOverTheViewsNotTheToolbar()
    {
        if (!openGlAvailable())
            QSKIP("Sin OpenGL (offscreen): la vista 3D no se puede crear");
        Rig rig;
        if (hiddenOpenGlTest())
            QCoreApplication::processEvents();
        else
            QVERIFY(QTest::qWaitForWindowExposed(rig.window.get()));
        CameraWidget* first = rig.window->cameras().first();
        QTest::mouseClick(first, Qt::LeftButton, {}, QPoint(20, 20));
        QTRY_COMPARE(rig.window->maximizeMode(), Graph3DWindow::Cam1);
        PiPContainer* pip = rig.window->pictureInPicture();
        QTRY_VERIFY(pip->isVisible());
        QVERIFY(pip->parentWidget() != rig.window.get());
        QVERIFY(pip->parentWidget()->geometry().top() > 0);   // debajo de la barra superior
        QCOMPARE(pip->layout()->count(), 4);   // las otras 3 cámaras y la trayectoria
        QVERIFY(pip->isAncestorOf(rig.window->trajectoryContainer()));
        QVERIFY(rig.window->trajectoryContainer()->isVisible());
    }

    // Con una cámara ampliada, un clic en la trayectoria en miniatura la pone a
    // pantalla completa; arrastrarla mueve el recuadro.
    void trajectoryThumbnailActsLikeACameraThumbnail()
    {
        if (!openGlAvailable())
            QSKIP("Sin OpenGL (offscreen): la vista 3D no se puede crear");
        Rig rig;
        if (hiddenOpenGlTest())
            QCoreApplication::processEvents();
        else
            QVERIFY(QTest::qWaitForWindowExposed(rig.window.get()));
        QTest::mouseClick(rig.window->cameras().at(1), Qt::LeftButton, {}, QPoint(20, 20));
        QTRY_COMPARE(rig.window->maximizeMode(), Graph3DWindow::Cam2);
        QTRY_VERIFY(rig.window->trajectoryContainer()->isVisible());
        PiPContainer* pip = rig.window->pictureInPicture();
        QWindow* w = rig.window->scatter();
        const auto send = [w](QEvent::Type type, QPoint local, Qt::MouseButtons buttons) {
            QMouseEvent e(type, local, w->mapToGlobal(local), Qt::LeftButton, buttons, Qt::NoModifier);
            QCoreApplication::sendEvent(w, &e);
        };

        const QPoint start = pip->pos();
        send(QEvent::MouseButtonPress, {40, 40}, Qt::LeftButton);
        send(QEvent::MouseMove, {80, 70}, Qt::LeftButton);
        send(QEvent::MouseMove, {140, 120}, Qt::LeftButton);
        send(QEvent::MouseButtonRelease, {140, 120}, Qt::NoButton);
        QTRY_VERIFY(pip->pos() != start);
        QCOMPARE(rig.window->maximizeMode(), Graph3DWindow::Cam2);   // arrastrar no cambia de vista

        send(QEvent::MouseButtonPress, {40, 40}, Qt::LeftButton);
        send(QEvent::MouseButtonRelease, {40, 40}, Qt::NoButton);
        QTRY_COMPARE(rig.window->maximizeMode(), Graph3DWindow::Graph3D);
        QTRY_VERIFY(rig.window->camerasContainer()->isHidden());
        QTRY_VERIFY(rig.window->trajectoryContainer()->width() > rig.window->width() * 0.9);
    }

    // Cabe en 1366×768 al 125 % (1093×545 lógicos útiles). Con el mínimo
    // anterior de la vista 3D (460×500) pedía 1082×540, al límite; ahora 922×288.
    void fitsASmallLaptopScreen()
    {
        if (!openGlAvailable())
            QSKIP("Sin OpenGL (offscreen): la vista 3D no se puede crear");
        Rig rig;
        const QSize min = rig.window->minimumSizeHint().expandedTo(rig.window->minimumSize());
        qInfo("tamaño mínimo de «Trayectoria 3D y cámaras»: %dx%d", min.width(), min.height());
        QVERIFY2(min.width() <= 1093 && min.height() <= 545, qPrintable(QString("%1x%2").arg(min.width()).arg(min.height())));
    }
};

QTEST_MAIN(TestTrajectoryWindow)
#include "tst_trajectory_window.moc"

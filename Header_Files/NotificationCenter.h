#ifndef NOTIFICATIONCENTER_H
#define NOTIFICATIONCENTER_H

#include "Theme.h"

#include <QDateTime>
#include <QList>
#include <QObject>
#include <QString>

// Centro de notificaciones (Etapa 4, UI-02, UI-06).
//
// Antes los fallos de servicios, archivos y enlace solo llegaban a qDebug o a
// la consola: el operador no se enteraba. Ahora cada fallo se publica aquí con
// su nivel, su origen y una acción sugerida; las vistas lo muestran
// (AlertBanner, módulo Diagnóstico) y el operador lo reconoce. Lo crea y lo
// posee WindowManager: no es un singleton.
struct Notification {
    quint64 id = 0;
    QDateTime time;           // última vez que ocurrió
    Theme::Level level = Theme::Level::Off;
    QString source;           // "Puerto serie", "Almacenamiento", "Mapa offline"...
    QString text;
    QString action;           // acción sugerida ("Revise el cable USB")
    int count = 1;            // repeticiones agrupadas
    bool acknowledged = false;
};

// Centro de notificaciones (Etapa 4, UI-02): guarda los avisos de toda la
// aplicación, agrupa los repetidos y lleva su reconocimiento. Lo muestran la
// franja de avisos, la cabecera y el módulo Diagnóstico.
class NotificationCenter : public QObject {
    Q_OBJECT

public:
    static constexpr int kMaxKept = 200;

    explicit NotificationCenter(QObject* parent = nullptr);

    // Publica una notificación. Si la última sin reconocer del mismo origen
    // tiene el mismo texto, la agrupa (count + 1) en lugar de repetirla.
    quint64 post(Theme::Level level, const QString& source, const QString& text,
                 const QString& action = QString());
    void acknowledge(quint64 id);
    void acknowledgeAll();

    QList<Notification> all() const { return m_items; }   // de la más antigua a la más reciente
    int unacknowledgedCount() const;
    // La más grave sin reconocer (y, entre iguales, la más reciente); id 0 si no hay.
    Notification mostRelevant() const;

signals:
    void changed();

private:
    QList<Notification> m_items;
    quint64 m_nextId = 1;
};

#endif // NOTIFICATIONCENTER_H

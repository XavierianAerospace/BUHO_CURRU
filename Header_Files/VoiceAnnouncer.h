#ifndef VOICEANNOUNCER_H
#define VOICEANNOUNCER_H

#include "FlightMonitor.h"

#include <QObject>

// Avisos hablados del modo vuelo: quien mira al cielo no mira la pantalla.
//
// En Windows usa la voz del sistema (SAPI, sin dependencias ni red), en el idioma
// de la interfaz si está instalado; las alarmas van precedidas de un tono. En otros
// sistemas, o sin voces, queda el tono de aviso.
class VoiceAnnouncer : public QObject {
    Q_OBJECT

public:
    explicit VoiceAnnouncer(QObject* parent = nullptr);
    ~VoiceAnnouncer() override;

    void setEnabled(bool enabled);
    bool isEnabled() const { return m_enabled; }
    bool hasVoice() const { return m_voice != nullptr; }
    // Devuelve sin esperar: la voz habla en segundo plano y en orden.
    void announce(const QString& text, FlightMonitor::Tone tone);

private:
    void speak(const QString& text);

    bool m_enabled = true;
    void* m_voice = nullptr;   // IDispatch* de SAPI.SpVoice (solo Windows)
};

#endif // VOICEANNOUNCER_H

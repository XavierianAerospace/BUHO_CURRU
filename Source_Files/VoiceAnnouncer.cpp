#include "VoiceAnnouncer.h"

#include <QApplication>
#include <QByteArray>
#include <QDataStream>
#include <QIODevice>
#include <QLocale>
#include <QTimer>

#include <cmath>

#ifdef Q_OS_WIN
#include <windows.h>
#include <mmsystem.h>
#include <oleauto.h>
#endif

namespace {

#ifdef Q_OS_WIN
// Llama a un método o propiedad de un objeto de automatización; false si falla.
bool invoke(IDispatch* object, const wchar_t* name, WORD kind, std::initializer_list<VARIANT> args, VARIANT* result)
{
    LPOLESTR id = const_cast<LPOLESTR>(name);
    DISPID dispid = 0;
    if (!object || FAILED(object->GetIDsOfNames(IID_NULL, &id, 1, LOCALE_USER_DEFAULT, &dispid)))
        return false;
    VARIANT reversed[3];   // los argumentos van del último al primero
    UINT n = 0;
    for (auto it = args.end(); it != args.begin();)
        reversed[n++] = *--it;
    DISPPARAMS params{reversed, nullptr, n, 0};
    DISPID put = DISPID_PROPERTYPUT;
    if (kind == DISPATCH_PROPERTYPUTREF) {
        params.rgdispidNamedArgs = &put;
        params.cNamedArgs = 1;
    }
    return SUCCEEDED(object->Invoke(dispid, IID_NULL, LOCALE_USER_DEFAULT, kind, &params, result, nullptr, nullptr));
}

VARIANT text(BSTR s)
{
    VARIANT v;
    VariantInit(&v);
    v.vt = VT_BSTR;
    v.bstrVal = s;
    return v;
}

VARIANT integer(long n)
{
    VARIANT v;
    VariantInit(&v);
    v.vt = VT_I4;
    v.lVal = n;
    return v;
}

// Primera voz instalada del idioma de la interfaz; si no hay, la predeterminada.
void chooseVoice(IDispatch* voice)
{
    const bool english = QLocale().language() == QLocale::English;
    const wchar_t* const spanish[] = {L"Language=240A", L"Language=580A", L"Language=80A", L"Language=C0A", L"Language=40A"};
    const wchar_t* const englishIds[] = {L"Language=409", L"Language=809"};
    const auto attempt = [voice](const wchar_t* filter) {
        const BSTR required = SysAllocString(filter);
        const BSTR optional = SysAllocString(L"");
        VARIANT tokens, item;
        VariantInit(&tokens);
        VariantInit(&item);
        bool done = false;
        if (invoke(voice, L"GetVoices", DISPATCH_METHOD, {text(required), text(optional)}, &tokens) && tokens.vt == VT_DISPATCH
            && invoke(tokens.pdispVal, L"Item", DISPATCH_METHOD, {integer(0)}, &item) && item.vt == VT_DISPATCH)
            done = invoke(voice, L"Voice", DISPATCH_PROPERTYPUTREF, {item}, nullptr);
        VariantClear(&item);
        VariantClear(&tokens);
        SysFreeString(required);
        SysFreeString(optional);
        return done;
    };
    if (english) {
        for (const wchar_t* id : englishIds)
            if (attempt(id)) return;
    } else {
        for (const wchar_t* id : spanish)
            if (attempt(id)) return;
    }
}

// Tres pitidos cortos (alarma) en un WAV de memoria: 16 bits, 22 050 Hz.
const QByteArray& alarmTone()
{
    static const QByteArray wav = [] {
        constexpr int rate = 22050;
        QByteArray pcm;
        QDataStream samples(&pcm, QIODevice::WriteOnly);
        samples.setByteOrder(QDataStream::LittleEndian);
        for (int beep = 0; beep < 3; ++beep) {
            for (int i = 0; i < rate * 12 / 100; ++i) {
                const double fade = std::min(1.0, std::min(i, rate * 12 / 100 - i) / (rate * 0.008));
                samples << qint16(9000 * fade * std::sin(2 * 3.14159265358979 * 988.0 * i / rate));
            }
            for (int i = 0; i < rate * 6 / 100; ++i)
                samples << qint16(0);
        }
        QByteArray out;
        QDataStream header(&out, QIODevice::WriteOnly);
        header.setByteOrder(QDataStream::LittleEndian);
        header.writeRawData("RIFF", 4);
        header << quint32(36 + pcm.size());
        header.writeRawData("WAVEfmt ", 8);
        header << quint32(16) << quint16(1) << quint16(1) << quint32(rate) << quint32(rate * 2) << quint16(2) << quint16(16);
        header.writeRawData("data", 4);
        header << quint32(pcm.size());
        return out + pcm;
    }();
    return wav;
}
#endif

} // namespace

VoiceAnnouncer::VoiceAnnouncer(QObject* parent) : QObject(parent)
{
#ifdef Q_OS_WIN
    CLSID clsid;
    IDispatch* voice = nullptr;
    // Qt ya inició COM (OLE) en el hilo de la interfaz.
    if (SUCCEEDED(CLSIDFromProgID(L"SAPI.SpVoice", &clsid))
        && SUCCEEDED(CoCreateInstance(clsid, nullptr, CLSCTX_ALL, IID_IDispatch, reinterpret_cast<void**>(&voice)))) {
        chooseVoice(voice);
        m_voice = voice;
    }
#endif
}

VoiceAnnouncer::~VoiceAnnouncer()
{
#ifdef Q_OS_WIN
    if (m_voice)
        static_cast<IDispatch*>(m_voice)->Release();
#endif
}

void VoiceAnnouncer::setEnabled(bool enabled)
{
    m_enabled = enabled;
    if (!enabled)
        speak(QString());   // calla lo que estuviera diciendo
}

void VoiceAnnouncer::announce(const QString& text, FlightMonitor::Tone tone)
{
    if (!m_enabled)
        return;
#ifdef Q_OS_WIN
    if (tone == FlightMonitor::Tone::Warning) {
        PlaySoundW(reinterpret_cast<LPCWSTR>(alarmTone().constData()), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
        QTimer::singleShot(600, this, [this, text] {
            if (m_enabled)
                speak(text);
        });
        return;
    }
#else
    Q_UNUSED(tone);
#endif
    speak(text);
}

void VoiceAnnouncer::speak(const QString& message)
{
#ifdef Q_OS_WIN
    if (!m_voice)
        return;
    constexpr long kAsync = 1, kPurge = 2, kIsNotXml = 16;
    const BSTR s = SysAllocStringLen(reinterpret_cast<const OLECHAR*>(message.utf16()), UINT(message.size()));
    invoke(static_cast<IDispatch*>(m_voice), L"Speak", DISPATCH_METHOD,
           {text(s), integer(message.isEmpty() ? kAsync | kPurge : kAsync | kIsNotXml)}, nullptr);
    SysFreeString(s);
#else
    if (!message.isEmpty())
        QApplication::beep();
#endif
}

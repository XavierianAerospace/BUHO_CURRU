#include "infrastructure/publish/MobileServer.h"

#include <QDebug>
#include <QJsonDocument>
#include <QNetworkInterface>
#include <QRandomGenerator>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>

#include <algorithm>

namespace {

// Página autónoma: sin recursos externos (el teléfono puede no tener internet).
const char kPage[] = R"HTML(<!DOCTYPE html>
<html lang="@LANG@"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<meta name="theme-color" content="#0D1117"><title>XAE_003</title>
<style>
:root{color-scheme:dark}*{box-sizing:border-box}
body{margin:0;padding:max(16px,env(safe-area-inset-top)) 16px 24px;background:#0D1117;color:#E6EDF3;font:16px/1.4 system-ui,sans-serif}
header{display:flex;justify-content:space-between;align-items:baseline;gap:12px}
h1{font-size:1.5rem;margin:0}#clock{font:600 1.5rem ui-monospace,monospace}
#link{margin:4px 0 16px;color:#9DA7B3}#link.bad{color:#FF7B72;font-weight:600}
dl{display:grid;grid-template-columns:1fr 1fr;gap:12px;margin:0}
dl div{background:#161B22;border:1px solid #30363D;border-radius:10px;padding:12px;min-width:0}
dt{color:#9DA7B3;font-size:.85rem}dd{margin:0;font-size:1.6rem;font-weight:600;overflow-wrap:anywhere}
a{display:block;margin-top:16px;padding:16px;border-radius:10px;background:#1F6FEB;color:#fff;text-align:center;text-decoration:none;font-weight:600}
a[hidden]{display:none}#pos{margin-top:12px;color:#9DA7B3;text-align:center;user-select:all}
</style></head><body>
<header><h1 id="phase">—</h1><span id="clock">T+ —</span></header>
<p id="link" role="status">…</p><dl id="cards"></dl>
<a id="map" hidden rel="noreferrer"></a><p id="pos"></p>
<script>
const T=@TEXTS@,key=new URLSearchParams(location.search).get("k")||"",$=id=>document.getElementById(id);
const cards=$("cards");
function show(s){
  $("phase").textContent=s.phase;$("clock").textContent=s.clock;
  $("link").textContent=s.link;$("link").className=s.linkOk?"":"bad";
  cards.replaceChildren(...s.cards.map(([name,value])=>{const d=document.createElement("div"),t=document.createElement("dt"),v=document.createElement("dd");
    t.textContent=name;v.textContent=value;d.append(t,v);return d}));
  const p=s.position,a=$("map");a.hidden=!p;
  if(p){a.href="https://maps.google.com/?q="+p.lat+","+p.lon;a.textContent=T.open;$("pos").textContent=p.lat+", "+p.lon}
}
async function tick(){
  // Fuera del alcance de la Wi-Fi la petición no falla: se queda esperando.
  const c=new AbortController(),limit=setTimeout(()=>c.abort(),3000);
  try{const r=await fetch("state?k="+encodeURIComponent(key),{cache:"no-store",signal:c.signal});if(!r.ok)throw 0;show(await r.json())}
  catch{$("link").textContent=T.offline;$("link").className="bad"}
  finally{clearTimeout(limit)}
  setTimeout(tick,document.hidden?5000:1000)
}
tick();
</script></body></html>
)HTML";

const char* reason(int status)
{
    switch (status) {
    case 200: return "OK";
    case 403: return "Forbidden";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    default: return "Bad Request";
    }
}

bool isPrivate(const QHostAddress& a)
{
    return a.isInSubnet(QHostAddress(QStringLiteral("192.168.0.0")), 16) || a.isInSubnet(QHostAddress(QStringLiteral("10.0.0.0")), 8)
           || a.isInSubnet(QHostAddress(QStringLiteral("172.16.0.0")), 12);
}

} // namespace

MobileServer::MobileServer(QObject* parent) : QObject(parent)
{
    m_server = new QTcpServer(this);
    connect(m_server, &QTcpServer::newConnection, this, &MobileServer::onConnection);
}

bool MobileServer::start(const QString& bind, quint16 port, QString* error)
{
    stop();
    QHostAddress address;
    if (!address.setAddress(bind.trimmed())) {
        if (error) *error = QStringLiteral("«%1» no es una dirección IP").arg(bind);
        return false;
    }
    // El puerto elegido o, si está ocupado, uno libre: la dirección va en el código QR.
    if (!m_server->listen(address, port) && !m_server->listen(address, 0)) {
        if (error) *error = m_server->errorString();
        return false;
    }
    m_bind = address;
    quint32 random[4];
    QRandomGenerator::system()->fillRange(random);
    m_key = QString::fromLatin1(QByteArray(reinterpret_cast<const char*>(random), sizeof(random)).toHex());
    m_served = 0;
    qInfo() << "Vista móvil escuchando en" << address.toString() << m_server->serverPort();
    return true;
}

void MobileServer::stop()
{
    m_server->close();
    const QList<QTcpSocket*> open = m_pending.keys();
    m_pending.clear();
    for (QTcpSocket* s : open) {
        s->disconnect(this);
        s->abort();
        s->deleteLater();
    }
    m_key.clear();
}

bool MobileServer::isRunning() const { return m_server->isListening(); }

quint16 MobileServer::port() const { return m_server->serverPort(); }

QStringList MobileServer::localAddresses(const QList<QHostAddress>& all)
{
    QStringList local, other;
    for (const QHostAddress& a : all) {
        if (a.protocol() != QAbstractSocket::IPv4Protocol || a.isLoopback() || a.isLinkLocal() || a.isMulticast())
            continue;
        (isPrivate(a) ? local : other) << a.toString();
    }
    return local + other;
}

QStringList MobileServer::urls() const
{
    if (!isRunning())
        return {};
    QStringList hosts;
    if (m_bind == QHostAddress(QHostAddress::AnyIPv4) || m_bind == QHostAddress(QHostAddress::Any)) {
        // Primero las interfaces en marcha con difusión (Wi-Fi, cable) y puerta real:
        // las virtuales (VPN, máquinas virtuales) suelen ir después en la lista.
        QList<QHostAddress> all;
        for (const QNetworkInterface& i : QNetworkInterface::allInterfaces()) {
            const auto f = i.flags();
            if (!(f & QNetworkInterface::IsUp) || !(f & QNetworkInterface::IsRunning) || (f & QNetworkInterface::IsLoopBack))
                continue;
            const bool physical = i.type() == QNetworkInterface::Wifi || i.type() == QNetworkInterface::Ethernet;
            const bool virtualName = i.humanReadableName().contains(QLatin1String("vEthernet")) || i.humanReadableName().contains(QLatin1String("Virtual"));
            for (const QNetworkAddressEntry& e : i.addressEntries())
                (physical && !virtualName) ? all.prepend(e.ip()) : all.append(e.ip());
        }
        hosts = localAddresses(all);
    } else {
        hosts << m_bind.toString();
    }
    QStringList out;
    for (const QString& h : hosts)
        out << QStringLiteral("http://%1:%2/?k=%3").arg(h).arg(port()).arg(m_key);
    return out;
}

void MobileServer::onConnection()
{
    while (QTcpSocket* s = m_server->nextPendingConnection()) {
        if (m_pending.size() >= kMaxClients) {
            s->abort();
            s->deleteLater();
            continue;
        }
        m_pending.insert(s, QByteArray());
        connect(s, &QTcpSocket::readyRead, this, [this, s] { onReadyRead(s); });
        connect(s, &QTcpSocket::disconnected, this, [this, s] {
            m_pending.remove(s);
            s->deleteLater();
        });
        QTimer::singleShot(kTimeoutMs, s, [s] { s->abort(); });   // petición que no termina
    }
}

void MobileServer::onReadyRead(QTcpSocket* socket)
{
    const auto it = m_pending.find(socket);
    if (it == m_pending.end())
        return;
    it.value() += socket->readAll();
    if (it.value().size() > kMaxRequestBytes)
        return reply(socket, 400, "text/plain", "");
    if (!it.value().contains("\r\n\r\n"))
        return;
    const QList<QByteArray> first = it.value().left(it.value().indexOf("\r\n")).split(' ');
    if (first.size() != 3)
        return reply(socket, 400, "text/plain", "");
    if (first[0] != "GET")
        return reply(socket, 405, "text/plain", "");
    const QUrl url = QUrl::fromEncoded(first[1], QUrl::StrictMode);
    const QString path = url.path();
    if (path != QLatin1String("/") && path != QLatin1String("/state"))
        return reply(socket, 404, "text/plain", "");
    if (m_key.isEmpty() || QUrlQuery(url).queryItemValue(QStringLiteral("k")) != m_key)
        return reply(socket, 403, "text/plain; charset=utf-8", "Escanee de nuevo el codigo QR / Scan the QR code again");
    ++m_served;
    if (path == QLatin1String("/state"))
        return reply(socket, 200, "application/json",
                     QJsonDocument(m_state ? m_state() : QJsonObject()).toJson(QJsonDocument::Compact));
    QByteArray page(kPage);
    page.replace("@LANG@", m_texts.value(QStringLiteral("lang")).toString(QStringLiteral("es")).toUtf8());
    page.replace("@TEXTS@", QJsonDocument(m_texts).toJson(QJsonDocument::Compact).replace("<", "\\u003c"));
    reply(socket, 200, "text/html; charset=utf-8", page);
}

void MobileServer::reply(QTcpSocket* socket, int status, const QByteArray& type, const QByteArray& body)
{
    socket->write("HTTP/1.1 " + QByteArray::number(status) + ' ' + reason(status)
                  + "\r\nContent-Type: " + type + "\r\nContent-Length: " + QByteArray::number(body.size())
                  + "\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nReferrer-Policy: no-referrer"
                    "\r\nContent-Security-Policy: default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; "
                    "connect-src 'self'\r\nConnection: close\r\n\r\n" + body);
    socket->disconnectFromHost();   // al terminar de enviar
}

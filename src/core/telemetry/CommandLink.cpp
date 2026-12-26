#include "core/telemetry/CommandLink.h"

#include "core/telemetry/TelemetryParser.h"

#include <QList>

namespace CommandLink {

QStringList allowed()
{
    return {QStringLiteral("PING"), QStringLiteral("CAL_ACC"), QStringLiteral("CAL_GYRO")};
}

QByteArray encode(int id, const QString& command)
{
    if (id < 1 || !allowed().contains(command))
        return {};
    const QByteArray body = "$XAE," + QByteArray::number(id) + ',' + command.toLatin1();
    return body + '*' + QByteArray::number(telemetryCrc16(body), 16).toUpper().rightJustified(4, '0') + "\r\n";
}

bool isReply(const QByteArray& line)
{
    return line.trimmed().startsWith("#ACK,");
}

Reply parseReply(const QByteArray& raw)
{
    Reply reply;
    const QByteArray line = raw.trimmed();
    const int star = line.lastIndexOf('*');
    if (!isReply(line) || star < 0)
        return reply;
    bool ok = false;
    const uint sent = line.mid(star + 1).toUInt(&ok, 16);
    const QByteArray body = line.left(star);
    if (!ok || sent != telemetryCrc16(body))
        return reply;
    const QList<QByteArray> v = body.split(',');
    if (v.size() != 4 || (v[3] != "OK" && v[3] != "ERR"))
        return reply;
    reply.id = v[1].toInt(&ok);
    reply.command = QString::fromLatin1(v[2]);
    reply.ok = v[3] == "OK";
    reply.valid = ok && reply.id > 0 && allowed().contains(reply.command);
    return reply;
}

} // namespace CommandLink

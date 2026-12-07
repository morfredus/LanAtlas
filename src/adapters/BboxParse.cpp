#include "adapters/BboxParse.h"

#include <QDateTime>
#include <QJsonDocument>

namespace {

bool flag(const QJsonValue& v)
{
    if (v.isBool())
        return v.toBool();
    if (v.isDouble())
        return v.toInt() != 0;
    return v.toString() == QLatin1String("1") || v.toString() == QLatin1String("true");
}

} // namespace

QJsonObject bboxUnwrap(const QJsonDocument& doc, const QString& key)
{
    const QJsonObject root = doc.isArray() ? doc.array().first().toObject() : doc.object();
    return root.value(key).toObject();
}

Device bboxHostToDevice(const QJsonObject& h)
{
    Device d;
    d.extra = h;
    d.sources << QStringLiteral("bbox");
    d.hostname = h.value(QStringLiteral("hostname")).toString();
    d.mac = h.value(QStringLiteral("macaddress")).toString().trimmed().toUpper();
    d.ip = h.value(QStringLiteral("ipaddress")).toString();
    d.online = flag(h.value(QStringLiteral("active")));

    // "lastseen" = secondes ecoulees depuis la derniere activite.
    const int ago = h.value(QStringLiteral("lastseen")).toInt(-1);
    if (ago >= 0)
        d.lastSeen = QDateTime::currentDateTime().addSecs(-ago);

    // Lien : "Ethernet", "WiFi 5" (5 GHz), "WiFi 2.4"... Le dernier mot donne la bande.
    const QString link = h.value(QStringLiteral("link")).toString();
    if (link.contains(QLatin1String("ethernet"), Qt::CaseInsensitive)) {
        d.connection = QStringLiteral("ethernet");
    } else if (link.contains(QLatin1String("wifi"), Qt::CaseInsensitive)
               || link.contains(QLatin1String("wi-fi"), Qt::CaseInsensitive)) {
        d.connection = QStringLiteral("wifi");
        const QString band = link.section(QLatin1Char(' '), -1);
        if (!band.isEmpty() && band != link && band[0].isDigit())
            d.band = band + QLatin1Char('G');
        d.rssi = h.value(QStringLiteral("wireless")).toObject().value(QStringLiteral("rssi0")).toInt();
    }
    return d;
}

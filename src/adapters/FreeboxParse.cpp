#include "adapters/FreeboxParse.h"

#include <QDateTime>
#include <QJsonArray>
#include <QMessageAuthenticationCode>

namespace {

QString normMac(QString mac)
{
    mac = mac.trimmed().toUpper();
    mac.replace('-', ':');
    return mac;
}

// l2ident : la doc le decrit comme un tableau, les exemples comme un objet {id,type}.
QString macFromL2ident(const QJsonValue& v)
{
    QJsonObject o = v.isArray() ? v.toArray().first().toObject() : v.toObject();
    if (o.value(QStringLiteral("type")).toString() == QLatin1String("mac_address"))
        return normMac(o.value(QStringLiteral("id")).toString());
    return {};
}

} // namespace

QString freeboxPassword(const QString& appToken, const QString& challenge)
{
    return QString::fromLatin1(QMessageAuthenticationCode::hash(challenge.toUtf8(),
                                                                 appToken.toUtf8(),
                                                                 QCryptographicHash::Sha1)
                                   .toHex());
}

QString freeboxApiPrefix(const QString& apiVersion, const QString& apiBaseUrl)
{
    const QString major = apiVersion.section(QLatin1Char('.'), 0, 0);
    if (major.isEmpty())
        return {};
    QString base = apiBaseUrl.isEmpty() ? QStringLiteral("/api/") : apiBaseUrl;
    if (!base.endsWith(QLatin1Char('/')))
        base += QLatin1Char('/');
    return base + QLatin1Char('v') + major;
}

Device freeboxHostToDevice(const QJsonObject& h, QString* apMac, QString* apType)
{
    Device d;
    d.extra = h;
    d.sources << QStringLiteral("freebox");

    d.hostname = h.value(QStringLiteral("primary_name")).toString();
    if (d.hostname.isEmpty())
        d.hostname = h.value(QStringLiteral("default_name")).toString();
    d.vendor = h.value(QStringLiteral("vendor_name")).toString();

    d.mac = macFromL2ident(h.value(QStringLiteral("l2ident")));
    if (d.mac.isEmpty()) {
        // L'identifiant d'hote porte la MAC : "ether-AA:BB:CC:DD:EE:FF".
        const QString id = h.value(QStringLiteral("id")).toString();
        if (id.startsWith(QLatin1String("ether-")))
            d.mac = normMac(id.mid(6));
    }

    // Adresse IPv4 : une active de preference, sinon la premiere connue.
    for (const QJsonValue& v : h.value(QStringLiteral("l3connectivities")).toArray()) {
        const QJsonObject c = v.toObject();
        if (c.value(QStringLiteral("af")).toString() != QLatin1String("ipv4"))
            continue;
        if (d.ip.isEmpty() || c.value(QStringLiteral("active")).toBool()) {
            d.ip = c.value(QStringLiteral("addr")).toString();
            if (c.value(QStringLiteral("active")).toBool())
                break;
        }
    }

    d.online = h.value(QStringLiteral("active")).toBool();
    const qint64 last = qint64(h.value(QStringLiteral("last_activity")).toDouble());
    if (last > 0)
        d.lastSeen = QDateTime::fromSecsSinceEpoch(last);

    const QJsonObject ap = h.value(QStringLiteral("access_point")).toObject();
    const QString link = ap.value(QStringLiteral("connectivity_type")).toString();
    if (link == QLatin1String("wifi")) {
        d.connection = QStringLiteral("wifi");
        const QJsonObject wi = ap.value(QStringLiteral("wifi_information")).toObject();
        d.band = wi.value(QStringLiteral("band")).toString();
        d.ssid = wi.value(QStringLiteral("ssid")).toString();
        d.rssi = wi.value(QStringLiteral("signal")).toInt();
    } else if (link == QLatin1String("ethernet")) {
        d.connection = QStringLiteral("ethernet");
    }
    if (apMac)
        *apMac = normMac(ap.value(QStringLiteral("mac")).toString());
    if (apType)
        *apType = ap.value(QStringLiteral("type")).toString();
    return d;
}

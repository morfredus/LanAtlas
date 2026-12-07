#include "adapters/VelopParse.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>

VelopResponse velopParse(const QByteArray& json)
{
    VelopResponse r;
    const QJsonObject o = QJsonDocument::fromJson(json).object();
    r.result = o.value(QStringLiteral("result")).toString();
    r.ok = r.result == QLatin1String("OK");
    r.output = o.value(QStringLiteral("output")).toObject();
    // Apres un mot de passe refuse la box annonce les essais restants et un delai de blocage.
    r.attemptsRemaining = r.output.value(QStringLiteral("attemptsRemaining")).toInt(-1);
    r.delaySecs = r.output.value(QStringLiteral("delayTimeRemaining")).toInt(-1);
    return r;
}

QVector<Device> velopDevices(const QJsonObject& output)
{
    QVector<Device> out;
    QHash<QString, int> byDeviceId;    // deviceID Linksys -> index dans `out`
    QHash<QString, QString> parentOf;  // deviceID -> parentDeviceID
    const QJsonArray devices = output.value(QStringLiteral("devices")).toArray();
    for (const QJsonValue& v : devices) {
        const QJsonObject e = v.toObject();
        Device d;
        d.sources << QStringLiteral("velop");
        d.deviceId = e.value(QStringLiteral("deviceID")).toString();
        d.hostname = e.value(QStringLiteral("friendlyName")).toString();
        const QJsonObject model = e.value(QStringLiteral("model")).toObject();
        d.vendor = model.value(QStringLiteral("manufacturer")).toString();
        d.model = model.value(QStringLiteral("modelNumber")).toString();
        d.notes = e.value(QStringLiteral("unit")).toObject().value(QStringLiteral("firmwareVersion")).toString();

        const QJsonArray conns = e.value(QStringLiteral("connections")).toArray();
        const QJsonArray ifaces = e.value(QStringLiteral("knownInterfaces")).toArray();
        const QJsonObject c0 = conns.isEmpty() ? QJsonObject() : conns.first().toObject();
        const QJsonObject i0 = ifaces.isEmpty() ? QJsonObject() : ifaces.first().toObject();
        d.mac = c0.value(QStringLiteral("macAddress")).toString(i0.value(QStringLiteral("macAddress")).toString()).toUpper();
        d.ip = c0.value(QStringLiteral("ipAddress")).toString();
        // Presence : une liste de connexions non vide prouve que l'appareil est joint en ce moment.
        d.online = !conns.isEmpty();
        const QString type = i0.value(QStringLiteral("interfaceType")).toString().toLower();
        if (type == QLatin1String("wired"))
            d.connection = QStringLiteral("ethernet");
        else if (type == QLatin1String("wireless"))
            d.connection = QStringLiteral("wifi");

        const QString nodeType = e.value(QStringLiteral("nodeType")).toString();
        if (!nodeType.isEmpty()) {
            d.infrastructure = true;
            d.category = nodeType == QLatin1String("Master") ? QStringLiteral("box")
                                                              : QStringLiteral("mesh_node");
        }
        if (c0.value(QStringLiteral("isGuest")).toBool())
            d.ssid = QStringLiteral("guest");
        d.extra = e;
        parentOf.insert(d.deviceId, c0.value(QStringLiteral("parentDeviceID")).toString());
        byDeviceId.insert(d.deviceId, out.size());
        out.append(d);
    }
    // Deuxieme passe : un parent est connu par son deviceID, la carte le reference par id().
    for (Device& d : out) {
        const QString pid = parentOf.value(d.deviceId);
        if (pid.isEmpty() || !byDeviceId.contains(pid))
            continue;
        const Device& p = out.at(byDeviceId.value(pid));
        // Meme cle que Device::id() : la MAC si elle est complete, sinon le deviceID Linksys.
        d.parentId = p.mac.size() >= 17 ? p.mac : p.deviceId;
        d.parentName = p.hostname.isEmpty() ? p.deviceId : p.hostname;
    }
    return out;
}

#include "adapters/SfrParse.h"

#include <QCryptographicHash>
#include <QMessageAuthenticationCode>
#include <QXmlStreamReader>

const SfrElement* SfrResponse::first(const QString& name) const
{
    for (const SfrElement& e : elements) {
        if (e.name == name)
            return &e;
    }
    return nullptr;
}

SfrResponse sfrParseXml(const QByteArray& xmlIn)
{
    SfrResponse r;
    // Bug connu d'un firmware (3DCM020200r015) : balise </firewall> mal fermee.
    QByteArray xml = xmlIn;
    if (xml.contains("</firewall>") && xml.contains("<dsl"))
        xml.replace("</firewall>", "/>");
    QXmlStreamReader rd(xml);
    bool first = true;
    while (!rd.atEnd()) {
        if (rd.readNext() != QXmlStreamReader::StartElement)
            continue;
        SfrElement e;
        e.name = rd.name().toString();
        for (const QXmlStreamAttribute& a : rd.attributes())
            e.attrs.insert(a.name().toString(), a.value().toString());
        if (first) {   // racine <rsp>
            first = false;
            r.ok = e.attrs.value(QStringLiteral("stat")) == QLatin1String("ok");
            continue;
        }
        if (e.name == QLatin1String("err")) {
            r.errCode = e.attrs.value(QStringLiteral("code"));
            r.errMsg = e.attrs.value(QStringLiteral("msg"));
            continue;
        }
        r.elements.append(e);
    }
    if (rd.hasError())
        r.ok = false;
    return r;
}

namespace {
QString hmacOf(const QString& token, const QString& value)
{
    const QByteArray valueHash =
        QCryptographicHash::hash(value.toUtf8(), QCryptographicHash::Sha256).toHex();
    return QString::fromLatin1(QMessageAuthenticationCode::hash(valueHash, token.toUtf8(),
                                                                 QCryptographicHash::Sha256)
                                   .toHex());
}
} // namespace

QString sfrAuthHash(const QString& token, const QString& user, const QString& password)
{
    return hmacOf(token, user) + hmacOf(token, password);
}

Device sfrHostToDevice(const QMap<QString, QString>& a)
{
    Device d;
    d.sources << QStringLiteral("sfr");
    d.mac = a.value(QStringLiteral("mac"), a.value(QStringLiteral("mac_addr"))).trimmed().toUpper();
    d.ip = a.value(QStringLiteral("ip"), a.value(QStringLiteral("ip_addr")));
    d.hostname = a.value(QStringLiteral("name"));
    const QString iface = a.value(QStringLiteral("iface")).toLower();
    if (iface.startsWith(QLatin1String("lan")) || iface.startsWith(QLatin1String("eth")))
        d.connection = QStringLiteral("ethernet");
    else if (iface.startsWith(QLatin1String("wlan")) || iface.startsWith(QLatin1String("wl")))
        d.connection = QStringLiteral("wifi");
    // Presence : jamais supposee. Un <host> dit "status" (online/offline) ou "alive" (0/1) ;
    // un <client> Wi-Fi n'a aucun de ces champs (sa seule presence dans la liste vaut preuve,
    // geree par l'appelant).
    if (a.contains(QStringLiteral("status")))
        d.online = a.value(QStringLiteral("status")) == QLatin1String("online");
    else if (a.contains(QStringLiteral("alive")))
        d.online = a.value(QStringLiteral("alive")) == QLatin1String("1");
    d.extra = QJsonObject();
    for (auto it = a.constBegin(); it != a.constEnd(); ++it)
        d.extra.insert(it.key(), it.value());
    return d;
}

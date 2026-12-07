#include "adapters/NetgearParse.h"

#include <QXmlStreamReader>

namespace {

// Netgear ecrit "unknown", "<unknown>" ou "--" pour une valeur absente.
QString clean(QString v)
{
    v = v.trimmed();
    if (v == QLatin1String("unknown") || v == QLatin1String("<unknown>")
        || v == QLatin1String("&lt;unknown&gt;") || v == QLatin1String("--"))
        return QString();
    return v;
}

QString local(const QXmlStreamReader& r)
{
    const QString n = r.name().toString();
    const int colon = n.indexOf(QLatin1Char(':'));
    return colon >= 0 ? n.mid(colon + 1) : n;
}

} // namespace

QString netgearResponseCode(const QByteArray& xml)
{
    const int a = xml.indexOf("<ResponseCode>");
    if (a < 0)
        return QString();
    const int s = a + 14;
    const int e = xml.indexOf("</ResponseCode>", s);
    return e < 0 ? QString() : QString::fromUtf8(xml.mid(s, e - s)).trimmed();
}

bool netgearIsValid(int httpStatus, const QByteArray& xml)
{
    if (httpStatus != 200)
        return false;
    const QString c = netgearResponseCode(xml);
    return c == QLatin1String("0") || c == QLatin1String("000") || c == QLatin1String("0000")
           || c == QLatin1String("1") || c == QLatin1String("001");
}

NetgearFields netgearFlat(const QByteArray& xml)
{
    NetgearFields out;
    QXmlStreamReader r(xml);
    r.setNamespaceProcessing(false);   // tolerer les prefixes non declares
    QString current;
    while (!r.atEnd()) {
        r.readNext();
        if (r.isStartElement())
            current = local(r);
        else if (r.isCharacters() && !r.isWhitespace() && !current.isEmpty())
            out.insert(current, clean(r.text().toString()));
        else if (r.isEndElement())
            current.clear();
    }
    return out;
}

namespace {

// Rassemble, pour chaque element `itemName` (ou chaque enfant direct de `parentName`), ses
// feuilles. Un seul mecanisme pour <Device> et pour les satellites.
QVector<NetgearFields> collect(const QByteArray& xml, const QString& itemName,
                               const QString& parentName)
{
    QVector<NetgearFields> out;
    QXmlStreamReader r(xml);
    r.setNamespaceProcessing(false);
    NetgearFields cur;
    QString leaf;
    int depth = 0;           // profondeur relative a l'element en cours de collecte
    bool inItem = false;
    bool inParent = false;
    while (!r.atEnd()) {
        r.readNext();
        if (r.isStartElement()) {
            const QString n = local(r);
            if (!inItem && !parentName.isEmpty() && n == parentName) {
                inParent = true;
            } else if (!inItem && ((!parentName.isEmpty() && inParent)
                                   || (parentName.isEmpty() && n == itemName))) {
                inItem = true;
                depth = 0;
                cur.clear();
            } else if (inItem) {
                ++depth;
                leaf = n;
            }
        } else if (r.isCharacters() && inItem && !leaf.isEmpty() && !r.isWhitespace()) {
            cur.insert(leaf, clean(r.text().toString()));
        } else if (r.isEndElement()) {
            if (inItem && depth == 0) {
                if (!cur.isEmpty())
                    out.append(cur);
                inItem = false;
            } else if (inItem) {
                --depth;
            } else if (inParent && local(r) == parentName) {
                inParent = false;
            }
            leaf.clear();
        }
    }
    return out;
}

} // namespace

QVector<NetgearFields> netgearDevicesV2(const QByteArray& xml)
{
    return collect(xml, QStringLiteral("Device"), QString());
}

QVector<NetgearFields> netgearSatellites(const QByteArray& xml)
{
    return collect(xml, QString(), QStringLiteral("CurrentSatellites"));
}

QVector<NetgearFields> netgearDevicesV1(const QString& text)
{
    QVector<NetgearFields> out;
    QString t = text;
    t.replace(QLatin1String("&lt;unknown&gt;"), QLatin1String("<unknown>"));
    t = t.trimmed();
    if (t.isEmpty() || t == QLatin1String("0"))
        return out;
    QStringList entries = t.split(QLatin1Char('@'));
    if (entries.size() > 1)
        entries.removeFirst();   // le premier element est le nombre d'appareils annonce
    for (const QString& e : entries) {
        const QStringList p = e.split(QLatin1Char(';'));
        if (p.size() < 2)
            continue;
        NetgearFields f;
        f.insert(QStringLiteral("IP"), clean(p.value(1)));
        f.insert(QStringLiteral("Name"), clean(p.value(2)));
        f.insert(QStringLiteral("MAC"), clean(p.value(3)));
        f.insert(QStringLiteral("ConnectionType"), clean(p.value(4)));
        f.insert(QStringLiteral("Linkspeed"), clean(p.value(5)));
        f.insert(QStringLiteral("SignalStrength"), clean(p.value(6)));
        out.append(f);
    }
    return out;
}

Device netgearItemToDevice(const NetgearFields& f)
{
    Device d;
    d.sources << QStringLiteral("netgear");
    d.ip = f.value(QStringLiteral("IP"));
    d.mac = f.value(QStringLiteral("MAC")).toUpper();
    d.hostname = f.value(QStringLiteral("Name"));
    d.model = f.value(QStringLiteral("DeviceModel"));
    d.ssid = f.value(QStringLiteral("SSID"));
    d.rssi = f.value(QStringLiteral("SignalStrength")).toInt();
    // Un appareil de cette liste est rattache a la box en ce moment : sa presence est prouvee.
    d.online = true;
    const QString t = f.value(QStringLiteral("ConnectionType")).toLower();
    if (t.contains(QLatin1String("wired")) || t.contains(QLatin1String("ethernet"))) {
        d.connection = QStringLiteral("ethernet");
    } else if (!t.isEmpty()) {
        d.connection = QStringLiteral("wifi");
        if (t.contains(QLatin1String("5g")) || t.contains(QLatin1String("5 g")))
            d.band = QStringLiteral("5 GHz");
        else if (t.contains(QLatin1String("2.4")))
            d.band = QStringLiteral("2.4 GHz");
        else if (t.contains(QLatin1String("6g")))
            d.band = QStringLiteral("6 GHz");
    }
    for (auto it = f.constBegin(); it != f.constEnd(); ++it)
        d.extra.insert(it.key(), it.value());
    return d;
}

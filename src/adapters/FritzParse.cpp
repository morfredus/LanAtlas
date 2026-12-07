#include "adapters/FritzParse.h"

#include <QCryptographicHash>
#include <QRegularExpression>
#include <QXmlStreamReader>

namespace {

// Les noms TR-064 sont prefixes "New" (reponses SOAP) ; la liste d'hotes ne l'est pas.
QString bare(QString n)
{
    if (n.startsWith(QLatin1String("New")))
        n = n.mid(3);
    return n;
}

QString md5hex(const QString& s)
{
    return QString::fromLatin1(
        QCryptographicHash::hash(s.toUtf8(), QCryptographicHash::Md5).toHex());
}

} // namespace

FritzFields fritzSoapValues(const QByteArray& xml)
{
    FritzFields out;
    QXmlStreamReader r(xml);
    r.setNamespaceProcessing(false);   // tolerer les prefixes non declares
    QString current;
    while (!r.atEnd()) {
        r.readNext();
        if (r.isStartElement()) {
            current = r.name().toString();
        } else if (r.isCharacters() && !r.isWhitespace() && !current.isEmpty()) {
            out.insert(bare(current), r.text().toString().trimmed());
        } else if (r.isEndElement()) {
            current.clear();
        }
    }
    return out;
}

QVector<FritzFields> fritzHostListItems(const QByteArray& xml)
{
    QVector<FritzFields> items;
    QXmlStreamReader r(xml);
    r.setNamespaceProcessing(false);   // tolerer les prefixes non declares
    FritzFields cur;
    QString leaf;
    bool inItem = false;
    while (!r.atEnd()) {
        r.readNext();
        if (r.isStartElement()) {
            if (r.name() == QLatin1String("Item")) {
                inItem = true;
                cur.clear();
            } else if (inItem) {
                leaf = r.name().toString();
            }
        } else if (r.isCharacters() && inItem && !leaf.isEmpty() && !r.isWhitespace()) {
            cur.insert(leaf, r.text().toString().trimmed());
        } else if (r.isEndElement()) {
            if (r.name() == QLatin1String("Item")) {
                if (!cur.isEmpty())
                    items.append(cur);
                inItem = false;
            }
            leaf.clear();
        }
    }
    return items;
}

Device fritzItemToDevice(const FritzFields& in)
{
    // Accepter les deux formes : "MACAddress" (liste) et "NewMACAddress" (GetGenericHostEntry).
    FritzFields f;
    for (auto it = in.constBegin(); it != in.constEnd(); ++it)
        f.insert(bare(it.key()), it.value());

    Device d;
    d.sources << QStringLiteral("fritz");
    d.mac = f.value(QStringLiteral("MACAddress")).trimmed().toUpper();
    d.ip = f.value(QStringLiteral("IPAddress"));
    d.hostname = f.value(QStringLiteral("HostName"));
    // Presence : le champ Active dit 1/0. Absent = inconnu, jamais "en ligne" par defaut.
    if (f.contains(QStringLiteral("Active")))
        d.online = f.value(QStringLiteral("Active")) == QLatin1String("1");
    const QString type = f.value(QStringLiteral("InterfaceType")).toLower();
    if (type.contains(QLatin1String("802.11")))
        d.connection = QStringLiteral("wifi");
    else if (type.contains(QLatin1String("ethernet")))
        d.connection = QStringLiteral("ethernet");
    d.model = f.value(QStringLiteral("X_AVM-DE_Model"));
    for (auto it = f.constBegin(); it != f.constEnd(); ++it)
        d.extra.insert(it.key(), it.value());
    return d;
}

FritzDigestChallenge fritzParseChallenge(const QByteArray& header)
{
    FritzDigestChallenge c;
    const QString h = QString::fromLatin1(header);
    if (!h.trimmed().startsWith(QLatin1String("Digest"), Qt::CaseInsensitive))
        return c;
    static const QRegularExpression re(QStringLiteral("(\\w+)=(?:\"([^\"]*)\"|([^,\\s]+))"));
    auto it = re.globalMatch(h);
    while (it.hasNext()) {
        const auto m = it.next();
        const QString k = m.captured(1).toLower();
        const QString v = m.captured(2).isEmpty() ? m.captured(3) : m.captured(2);
        if (k == QLatin1String("realm")) c.realm = v;
        else if (k == QLatin1String("nonce")) c.nonce = v;
        else if (k == QLatin1String("opaque")) c.opaque = v;
        else if (k == QLatin1String("qop")) c.qop = v;
    }
    return c;
}

QByteArray fritzDigestHeader(const FritzDigestChallenge& c, const QString& user,
                             const QString& password, const QString& method, const QString& uri,
                             const QString& cnonce, int nc)
{
    const QString ha1 = md5hex(user + QLatin1Char(':') + c.realm + QLatin1Char(':') + password);
    const QString ha2 = md5hex(method + QLatin1Char(':') + uri);
    const QString ncs = QStringLiteral("%1").arg(nc, 8, 16, QLatin1Char('0'));
    // qop absent (vieux RFC 2069) : forme sans nc ni cnonce ; "auth" sinon.
    const bool useQop = c.qop.contains(QLatin1String("auth"));
    const QString response = useQop
        ? md5hex(ha1 + QLatin1Char(':') + c.nonce + QLatin1Char(':') + ncs + QLatin1Char(':')
                 + cnonce + QLatin1String(":auth:") + ha2)
        : md5hex(ha1 + QLatin1Char(':') + c.nonce + QLatin1Char(':') + ha2);
    QString h = QStringLiteral("Digest username=\"%1\", realm=\"%2\", nonce=\"%3\", uri=\"%4\", "
                               "response=\"%5\"")
                    .arg(user, c.realm, c.nonce, uri, response);
    if (useQop)
        h += QStringLiteral(", qop=auth, nc=%1, cnonce=\"%2\"").arg(ncs, cnonce);
    if (!c.opaque.isEmpty())
        h += QStringLiteral(", opaque=\"%1\"").arg(c.opaque);
    return h.toUtf8();
}

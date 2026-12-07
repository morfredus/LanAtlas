#include "adapters/AsusParse.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace {

// Valeur de l'objet englobant `key`, sinon le document lui-meme (la forme exacte de la
// reponse varie selon le firmware et l'appel).
QJsonValue unwrap(const QByteArray& json, const QString& key)
{
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (doc.isObject() && doc.object().contains(key))
        return doc.object().value(key);
    return doc.isObject() ? QJsonValue(doc.object()) : QJsonValue(doc.array());
}

QString band(const QString& key)
{
    const QString k = key.toUpper();
    if (k.startsWith(QLatin1String("2G"))) return QStringLiteral("2.4 GHz");
    if (k.startsWith(QLatin1String("5G"))) return QStringLiteral("5 GHz");
    if (k.startsWith(QLatin1String("6G"))) return QStringLiteral("6 GHz");
    return QString();
}

} // namespace

AsusLogin asusParseLogin(const QByteArray& json)
{
    AsusLogin l;
    const QJsonObject o = QJsonDocument::fromJson(json).object();
    l.token = o.value(QStringLiteral("asus_token")).toString();
    // error_status arrive en chaine ("3") ou en nombre selon le firmware.
    const QJsonValue e = o.value(QStringLiteral("error_status"));
    l.errorStatus = e.isString() ? e.toString().toInt() : e.toInt(0);
    const QJsonValue t = o.value(QStringLiteral("remaining_lock_time"));
    if (!t.isUndefined())
        l.lockSecs = t.isString() ? t.toString().toInt() : t.toInt(-1);
    return l;
}

QString asusLoginMessage(const AsusLogin& l)
{
    switch (l.errorStatus) {
    case 0:
        return l.token.isEmpty() ? QStringLiteral("pas de jeton recu") : QString();
    case 2:
        return QStringLiteral("acces refuse");
    case 3:
        return QStringLiteral("identifiant ou mot de passe incorrect");
    case 7:
        return l.lockSecs > 0
            ? QStringLiteral("connexion bloquee, reessayer dans %1 s").arg(l.lockSecs)
            : QStringLiteral("connexion bloquee temporairement, reessayer plus tard");
    case 9:
        return QStringLiteral("un autre utilisateur est deja connecte a l'interface");
    case 10:
        return QStringLiteral("la box demande un captcha : se connecter une fois par le navigateur");
    case 11:
        return QStringLiteral("la box exige un changement de mot de passe : le faire par le navigateur");
    default:
        return QStringLiteral("erreur de connexion %1").arg(l.errorStatus);
    }
}

QVector<Device> asusNodes(const QByteArray& json)
{
    QVector<Device> out;
    QJsonValue v = unwrap(json, QStringLiteral("get_cfg_clientlist"));
    // [[noeud, ...]] -> [noeud, ...]
    if (v.isArray() && v.toArray().size() == 1 && v.toArray().first().isArray())
        v = v.toArray().first();
    for (const QJsonValue& item : v.toArray()) {
        const QJsonObject n = item.toObject();
        const QString mac = n.value(QStringLiteral("mac")).toString().toUpper();
        if (mac.isEmpty())
            continue;
        Device d;
        d.sources << QStringLiteral("asus");
        d.mac = mac;
        d.ip = n.value(QStringLiteral("ip")).toString();
        d.vendor = QStringLiteral("ASUS");
        d.hostname = n.value(QStringLiteral("alias")).toString();
        d.model = n.value(QStringLiteral("ui_model_name")).toString(
            n.value(QStringLiteral("model_name")).toString());
        d.notes = n.value(QStringLiteral("fwver")).toString();
        d.infrastructure = true;
        const QJsonValue online = n.value(QStringLiteral("online"));
        d.online = online.isString() ? online.toString() == QLatin1String("1") : online.toInt() == 1;
        const int level = n.value(QStringLiteral("level")).isString()
            ? n.value(QStringLiteral("level")).toString().toInt()
            : n.value(QStringLiteral("level")).toInt(0);
        d.category = level == 0 ? QStringLiteral("box") : QStringLiteral("mesh_node");
        // Parent : le premier pap* renseigne (2g, 5g, 6g) donne la MAC du noeud amont.
        for (const char* f : {"pap2g", "pap5g", "pap5g1", "pap6g"}) {
            const QString p = n.value(QLatin1String(f)).toString().toUpper();
            if (!p.isEmpty()) {
                d.parentId = p;
                d.band = band(QString::fromLatin1(f).mid(3));
                d.connection = QStringLiteral("wifi");
                break;
            }
        }
        if (d.parentId.isEmpty() && level > 0)
            d.connection = QStringLiteral("ethernet");
        d.extra = n;
        out.append(d);
    }
    return out;
}

QVector<Device> asusAttachedClients(const QByteArray& json)
{
    QVector<Device> out;
    QJsonValue v = unwrap(json, QStringLiteral("get_allclientlist"));
    if (v.isArray() && !v.toArray().isEmpty())
        v = v.toArray().first();
    const QJsonObject nodes = v.toObject();
    for (auto n = nodes.constBegin(); n != nodes.constEnd(); ++n) {
        const QJsonObject conns = n.value().toObject();
        for (auto c = conns.constBegin(); c != conns.constEnd(); ++c) {
            const bool wired = c.key() == QLatin1String("wired_mac");
            const QJsonObject clients = c.value().toObject();
            for (auto m = clients.constBegin(); m != clients.constEnd(); ++m) {
                Device d;
                d.sources << QStringLiteral("asus");
                d.mac = m.key().toUpper();
                const QJsonObject info = m.value().toObject();
                d.ip = info.value(QStringLiteral("ip")).toString();
                d.parentId = n.key().toUpper();
                d.connection = wired ? QStringLiteral("ethernet") : QStringLiteral("wifi");
                d.band = wired ? QString() : band(c.key());
                const QJsonValue rssi = info.value(QStringLiteral("rssi"));
                d.rssi = rssi.isString() ? rssi.toString().toInt() : rssi.toInt(0);
                // Present dans la liste d'un noeud : rattache en ce moment.
                d.online = true;
                // "5G_1" ou "2G_guest" : le suffixe non nul marque un reseau invite.
                if (c.key().contains(QLatin1Char('_')) && !wired)
                    d.ssid = QStringLiteral("guest");
                d.extra = info;
                out.append(d);
            }
        }
    }
    return out;
}

QMap<QString, QJsonObject> asusClientDetails(const QByteArray& json)
{
    QMap<QString, QJsonObject> out;
    const QJsonValue v = unwrap(json, QStringLiteral("get_clientlist"));
    const QJsonObject o = v.toObject();
    for (auto it = o.constBegin(); it != o.constEnd(); ++it) {
        // Les cles sont des MAC ; "maclist", "ClientAPILevel" etc. sont ignorees.
        if (it.key().count(QLatin1Char(':')) == 5 && it.value().isObject())
            out.insert(it.key().toUpper(), it.value().toObject());
    }
    return out;
}

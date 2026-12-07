#include "adapters/FritzClient.h"

#include "adapters/AdapterCommon.h"
#include "adapters/FritzParse.h"
#include "scan/HttpUtil.h"

#include <QRandomGenerator>
#include <QUrl>

namespace {

// Port TR-064 en HTTP (49443 pour HTTPS, non utilise ici : certificat auto-signe).
QString base(const QString& host)
{
    return host.contains(QLatin1Char(':')) ? host : host + QStringLiteral(":49000");
}

// Session TR-064 : un defi Digest garde pour toutes les requetes (nc incremente), renouvele
// si la box repond a nouveau 401 (nonce expire).
struct Session {
    HttpClient http;
    QString user, password;
    FritzDigestChallenge challenge;
    int nc = 0;
    QString cnonce = QString::number(QRandomGenerator::global()->generate64(), 16);

    HttpResult send(const QString& host, const QString& path, const QByteArray& soapAction,
                    const QByteArray& body, int timeoutMs = 8000)
    {
        const QUrl url(QStringLiteral("http://%1%2").arg(base(host), path));
        const QString method = body.isEmpty() ? QStringLiteral("GET") : QStringLiteral("POST");
        for (int attempt = 0; attempt < 2; ++attempt) {
            if (challenge.valid())
                http.setHeader("Authorization",
                               fritzDigestHeader(challenge, user, password, method, path,
                                                 cnonce, ++nc));
            else
                http.clearHeader("Authorization");
            if (!soapAction.isEmpty())
                http.setHeader("SOAPACTION", soapAction);
            else
                http.clearHeader("SOAPACTION");
            const HttpResult r = body.isEmpty()
                ? http.get(url, timeoutMs)
                : http.post(url, body, "text/xml; charset=\"utf-8\"", timeoutMs);
            if (r.status != 401)
                return r;
            const FritzDigestChallenge c = fritzParseChallenge(r.header("www-authenticate"));
            if (!c.valid())
                return r;
            // Meme defi deja essaye avec un nonce identique = identifiants refuses.
            if (challenge.valid() && attempt == 0 && c.nonce == challenge.nonce)
                return r;
            challenge = c;
            nc = 0;
        }
        return HttpResult{401, {}, {}, QStringLiteral("unauthorized"), {}};
    }

    // Appelle une action TR-064 et renvoie les valeurs aplaties de la reponse.
    FritzFields action(const QString& host, const QString& controlPath, const QString& service,
                       const QString& name, const QString& args = QString(), int timeoutMs = 8000)
    {
        const QByteArray body =
            QStringLiteral("<?xml version=\"1.0\"?><s:Envelope "
                           "xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
                           "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body>"
                           "<u:%1 xmlns:u=\"%2\">%3</u:%1></s:Body></s:Envelope>")
                .arg(name, service, args)
                .toUtf8();
        const HttpResult r = send(host, controlPath, QStringLiteral("%1#%2").arg(service, name).toUtf8(),
                                  body, timeoutMs);
        FritzFields f = fritzSoapValues(r.body);
        f.insert(QStringLiteral("_status"), QString::number(r.status));
        return f;
    }
};

const char* kHosts = "urn:dslforum-org:service:Hosts:1";

} // namespace

bool fritzProbe(const QString& host, int timeoutMs)
{
    if (host.isEmpty())
        return false;
    HttpClient http;
    const HttpResult r = http.get(QUrl(QStringLiteral("http://%1/tr64desc.xml").arg(base(host))),
                                  timeoutMs);
    const QString body = QString::fromUtf8(r.body.left(4096));
    return r.status == 200 && body.contains(QLatin1String("<root"))
           && (body.contains(QLatin1String("AVM"), Qt::CaseInsensitive)
               || body.contains(QLatin1String("FRITZ"), Qt::CaseInsensitive));
}

QVector<Device> queryFritz(const Creds& creds, Inventory& inventory, const QStringList& hosts)
{
    QVector<Device> out;
    Session s;
    s.user = creds.value(QStringLiteral("user"));
    s.password = creds.value(QStringLiteral("password"));
    if (s.password.isEmpty()) {
        inventory.log(QStringLiteral("FRITZ! : mot de passe non renseigne (Parametres)."));
        return out;
    }
    const QStringList candidates = hostCandidates(
        creds, hosts, {QStringLiteral("fritz.box"), QStringLiteral("192.168.178.1")});

    QString host;
    for (const QString& h : candidates) {
        if (fritzProbe(h, 2500)) {
            host = h;
            break;
        }
    }
    if (host.isEmpty()) {
        inventory.log(QStringLiteral("FRITZ! : box introuvable (essaye : ")
                      + candidates.join(QStringLiteral(", "))
                      + QStringLiteral("). Activer l'acces TR-064 : Reseau domestique > Reseau > "
                                       "Parametres du reseau > Autoriser l'acces pour les applications."));
        inventory.lastError = QStringLiteral("FRITZ unreachable");
        return out;
    }

    // Test d'identifiants : GetInfo exige un utilisateur valide, contrairement au nombre d'hotes.
    const FritzFields info = s.action(host, QStringLiteral("/upnp/control/deviceinfo"),
                                      QStringLiteral("urn:dslforum-org:service:DeviceInfo:1"),
                                      QStringLiteral("GetInfo"));
    if (info.value(QStringLiteral("_status")) == QLatin1String("401")) {
        inventory.log(QStringLiteral("FRITZ! : identifiant ou mot de passe refuse. Un utilisateur "
                                     "avec le droit \"Parametres de la FRITZ!Box\" est requis."));
        inventory.lastError = QStringLiteral("FRITZ login failed");
        return out;
    }
    inventory.log(QStringLiteral("FRITZ! : session ouverte sur ") + host);

    Device box = makeBox(boxAddress(host, hosts), QStringLiteral("AVM"),
                         info.value(QStringLiteral("ModelName"), QStringLiteral("FRITZ!Box")),
                         QStringLiteral("fritz.box"), QStringLiteral("fritz"));
    box.notes = info.value(QStringLiteral("SoftwareVersion"));
    setSummary(inventory, box);
    out.append(box);

    const FritzFields wan = s.action(host, QStringLiteral("/upnp/control/wanipconnection1"),
                                     QStringLiteral("urn:dslforum-org:service:WANIPConnection:1"),
                                     QStringLiteral("GetExternalIPAddress"));
    if (!wan.value(QStringLiteral("ExternalIPAddress")).isEmpty())
        inventory.wanIpv4 = wan.value(QStringLiteral("ExternalIPAddress"));

    // Hotes : la liste complete (fichier XML) d'abord, entree par entree en repli.
    QVector<FritzFields> items;
    const FritzFields path = s.action(host, QStringLiteral("/upnp/control/hosts"),
                                      QString::fromLatin1(kHosts),
                                      QStringLiteral("X_AVM-DE_GetHostListPath"));
    const QString listPath = path.value(QStringLiteral("X_AVM-DE_HostListPath"));
    if (!listPath.isEmpty()) {
        const HttpResult r = s.send(host, listPath, {}, {}, 15000);
        if (r.ok())
            items = fritzHostListItems(r.body);
    }
    if (items.isEmpty()) {
        const FritzFields n = s.action(host, QStringLiteral("/upnp/control/hosts"),
                                       QString::fromLatin1(kHosts),
                                       QStringLiteral("GetHostNumberOfEntries"));
        const int count = qMin(n.value(QStringLiteral("HostNumberOfEntries")).toInt(), 400);
        for (int i = 0; i < count; ++i) {
            FritzFields e = s.action(host, QStringLiteral("/upnp/control/hosts"),
                                     QString::fromLatin1(kHosts),
                                     QStringLiteral("GetGenericHostEntry"),
                                     QStringLiteral("<NewIndex>%1</NewIndex>").arg(i));
            if (!e.value(QStringLiteral("MACAddress")).isEmpty()
                || !e.value(QStringLiteral("IPAddress")).isEmpty())
                items.append(e);
        }
    }
    int n = 0;
    for (const FritzFields& f : items) {
        Device d = fritzItemToDevice(f);
        if (d.mac.isEmpty() && d.ip.isEmpty())
            continue;
        if (d.ip == box.ip || (!box.mac.isEmpty() && d.mac == box.mac))
            continue;
        if (d.connection == QLatin1String("ethernet"))
            d.attachTo(box);
        out.append(d);
        ++n;
    }
    inventory.log(QStringLiteral("FRITZ! : %1 hote(s).").arg(n));
    return out;
}

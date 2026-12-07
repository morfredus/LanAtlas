#include "adapters/AsusClient.h"

#include "adapters/AdapterCommon.h"
#include "adapters/AsusParse.h"
#include "scan/HttpUtil.h"

#include <QUrl>

#include <algorithm>

namespace {

// Le firmware ASUS filtre les clients : ce User-Agent est celui de l'application officielle.
const char* kAgent = "asusrouter--DUTUtil-";

struct Endpoint {
    QString host;
    bool https = false;
    QString base() const
    {
        // HTTPS sur 8443 par defaut ; un port explicite ("ip:port") est respecte.
        const bool hasPort = host.contains(QLatin1Char(':'));
        return QStringLiteral("%1://%2%3")
            .arg(https ? QStringLiteral("https") : QStringLiteral("http"), host,
                 (https && !hasPort) ? QStringLiteral(":8443") : QString());
    }
};

HttpResult hook(HttpClient& http, const Endpoint& ep, const QString& token, const QString& name,
                int timeoutMs = 10000)
{
    http.setHeader("User-Agent", kAgent);
    http.setHeader("Cookie", ("asus_token=" + token).toUtf8());
    QUrl url(ep.base() + QStringLiteral("/appGet.cgi"));
    url.setQuery(QStringLiteral("hook=") + name + QStringLiteral("()"));
    return http.get(url, timeoutMs);
}

} // namespace

bool asusProbe(const QString& host, int timeoutMs)
{
    if (host.isEmpty())
        return false;
    HttpClient http;
    http.setTlsRelaxed(true);
    http.setHeader("User-Agent", kAgent);
    const HttpResult r = http.get(QUrl(QStringLiteral("http://%1/Main_Login.asp").arg(host)), timeoutMs);
    const QString body = QString::fromUtf8(r.body.left(8192));
    return r.status == 200 && body.contains(QLatin1String("ASUS"), Qt::CaseSensitive);
}

QVector<Device> queryAsus(const Creds& creds, Inventory& inventory, const QStringList& hosts)
{
    QVector<Device> out;
    const QString password = creds.value(QStringLiteral("password"));
    const QString user = credOr(creds, QStringLiteral("user"), QStringLiteral("admin"));
    if (password.isEmpty()) {
        inventory.log(QStringLiteral("ASUS : mot de passe non renseigne (Parametres)."));
        return out;
    }
    const QStringList candidates = hostCandidates(
        creds, hosts, {QStringLiteral("router.asus.com"), QStringLiteral("192.168.50.1")});

    HttpClient http;
    http.setTlsRelaxed(true);
    const QByteArray payload =
        "login_authorization=" + (user + QLatin1Char(':') + password).toUtf8().toBase64();

    Endpoint ep;
    QString token;
    QString lastError;
    bool reachable = false;
    // Une seule tentative de mot de passe par hote : un echec declenche un blocage temporaire.
    for (const QString& h : candidates) {
        for (bool tls : {false, true}) {
            ep = {h, tls};
            http.setHeader("User-Agent", kAgent);
            http.setHeader("Referer", (ep.base() + QStringLiteral("/Main_Login.asp")).toUtf8());
            http.clearHeader("Cookie");
            const HttpResult r = http.post(QUrl(ep.base() + QStringLiteral("/login.cgi")), payload,
                                           "application/x-www-form-urlencoded", 6000);
            if (r.status <= 0)
                continue;   // port ferme : essayer l'autre protocole
            reachable = true;
            const AsusLogin l = asusParseLogin(r.body);
            if (!l.token.isEmpty()) {
                token = l.token;
                break;
            }
            lastError = asusLoginMessage(l);
            // Une reponse de la box (meme un refus) vaut identification : ne pas reessayer en TLS.
            if (l.errorStatus != 0)
                break;
        }
        if (!token.isEmpty() || !lastError.isEmpty())
            break;
    }
    if (token.isEmpty()) {
        inventory.log(reachable
                          ? QStringLiteral("ASUS : connexion refusee (") + lastError + QLatin1Char(')')
                          : QStringLiteral("ASUS : routeur introuvable (essaye : ")
                                + candidates.join(QStringLiteral(", ")) + QLatin1Char(')'));
        inventory.lastError = QStringLiteral("ASUS login failed");
        return out;
    }
    inventory.log(QStringLiteral("ASUS : session ouverte sur ") + ep.host);

    QVector<Device> nodes = asusNodes(hook(http, ep, token, QStringLiteral("get_cfg_clientlist")).body);
    QVector<Device> clients = asusAttachedClients(hook(http, ep, token, QStringLiteral("get_allclientlist")).body);
    const auto details = asusClientDetails(hook(http, ep, token, QStringLiteral("get_clientlist")).body);

    // Routeur autonome (sans AiMesh) : get_cfg_clientlist peut etre vide, la box est alors
    // l'hote interroge.
    const auto isBox = [](const Device& n) { return n.category == QLatin1String("box"); };
    if (std::none_of(nodes.cbegin(), nodes.cend(), isBox))
        nodes.prepend(makeBox(boxAddress(ep.host, hosts), QStringLiteral("ASUS"),
                              QStringLiteral("ASUS"), QStringLiteral("router.asus.com"),
                              QStringLiteral("asus")));
    QStringList nodeMacs;
    const Device* gateway = nullptr;
    for (const Device& n : std::as_const(nodes)) {
        nodeMacs << n.mac;
        if (isBox(n)) {
            gateway = &n;
            setSummary(inventory, n);
        }
    }
    // La reponse donne la MAC de l'amont (= id() d'un autre noeud) : retrouver son nom.
    for (Device& d : nodes) {
        for (const Device& p : std::as_const(nodes)) {
            if (!d.parentId.isEmpty() && p.id() == d.parentId)
                d.parentName = p.displayName();
        }
    }
    out = nodes;
    int n = 0;
    for (Device d : clients) {
        if (nodeMacs.contains(d.mac))
            continue;   // un noeud apparait aussi comme client de son amont
        const QJsonObject det = details.value(d.mac);
        if (!det.isEmpty()) {
            const QString nick = det.value(QStringLiteral("nickName")).toString();
            d.hostname = nick.isEmpty() ? det.value(QStringLiteral("name")).toString() : nick;
            d.vendor = det.value(QStringLiteral("vendor")).toString();
            if (d.ip.isEmpty())
                d.ip = det.value(QStringLiteral("ip")).toString();
            for (auto it = det.constBegin(); it != det.constEnd(); ++it)
                d.extra.insert(it.key(), it.value());
        }
        if (!nodeMacs.contains(d.parentId) && gateway)
            d.parentId = gateway->id();   // pas d'AiMesh : tout est rattache a la box
        for (const Device& nd : nodes) {
            if (nd.id() == d.parentId) {
                d.parentName = nd.displayName();
                break;
            }
        }
        out.append(d);
        ++n;
    }
    inventory.log(QStringLiteral("ASUS : %1 noeud(s), %2 appareil(s).").arg(nodes.size()).arg(n));
    return out;
}

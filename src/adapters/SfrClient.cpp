#include "adapters/SfrClient.h"

#include "adapters/AdapterCommon.h"
#include "adapters/SfrParse.h"
#include "scan/HttpUtil.h"

#include <QHash>
#include <QUrl>
#include <QUrlQuery>

namespace {

SfrResponse call(HttpClient& http, const QString& host, const QString& method,
                 const QList<QPair<QString, QString>>& params = {}, int timeoutMs = 8000)
{
    QUrl url(QStringLiteral("http://%1/api/1.0/").arg(host));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("method"), method);
    for (const auto& p : params)
        q.addQueryItem(p.first, p.second);
    url.setQuery(q);
    return sfrParseXml(http.get(url, timeoutMs).body);
}

// Codes d'erreur d'authentification relevés dans sfrbox-api : le jeton est a refaire.
bool isAuthError(const SfrResponse& r)
{
    return r.errCode == QLatin1String("115") || r.errCode == QLatin1String("204")
           || r.errCode == QLatin1String("901");
}

} // namespace

bool sfrProbe(const QString& host, int timeoutMs)
{
    if (host.isEmpty())
        return false;
    HttpClient http;
    const HttpResult r = http.get(
        QUrl(QStringLiteral("http://%1/api/1.0/?method=system.getInfo").arg(host)), timeoutMs);
    const QString body = QString::fromUtf8(r.body.left(512));
    return body.contains(QLatin1String("<rsp")) && body.contains(QLatin1String("stat="));
}

QVector<Device> querySfr(const Creds& creds, Inventory& inventory, const QStringList& hosts)
{
    QVector<Device> out;
    const QString password = creds.value(QStringLiteral("password"));
    const QString user = credOr(creds, QStringLiteral("user"), QStringLiteral("admin"));
    if (password.isEmpty()) {
        inventory.log(QStringLiteral("SFR : mot de passe non renseigne (Parametres)."));
        return out;
    }
    const QStringList candidates = hostCandidates(creds, hosts, {QStringLiteral("192.168.0.1")});

    // Informations publiques : trouver la box et son modele sans identifiant.
    HttpClient http;
    QString host;
    SfrResponse sys;
    for (const QString& h : candidates) {
        sys = call(http, h, QStringLiteral("system.getInfo"), {}, 3000);
        if (sys.ok) {
            host = h;
            break;
        }
    }
    if (host.isEmpty()) {
        inventory.log(QStringLiteral("SFR : box introuvable (essaye : ")
                      + candidates.join(QStringLiteral(", "))
                      + QStringLiteral("). Les modeles NCC n'ont pas d'API locale."));
        inventory.lastError = QStringLiteral("SFR unreachable");
        return out;
    }

    // Jeton : getToken donne un jeton et la methode permise, checkToken l'echange contre
    // un jeton valide (~10 min) en prouvant l'identifiant et le mot de passe.
    const SfrResponse tk = call(http, host, QStringLiteral("auth.getToken"));
    const SfrElement* auth = tk.first(QStringLiteral("auth"));
    if (!tk.ok || !auth) {
        inventory.log(QStringLiteral("SFR : pas de jeton d'authentification (") + tk.errMsg + QLatin1Char(')'));
        inventory.lastError = QStringLiteral("SFR token failed");
        return out;
    }
    const QString method = auth->attrs.value(QStringLiteral("method"));
    if (method != QLatin1String("all") && method != QLatin1String("passwd")) {
        inventory.log(QStringLiteral("SFR : l'authentification par mot de passe n'est pas permise "
                                     "par la box (methodes : ") + method + QLatin1Char(')'));
        return out;
    }
    const QString token0 = auth->attrs.value(QStringLiteral("token"));
    const SfrResponse ck = call(http, host, QStringLiteral("auth.checkToken"),
                                {{QStringLiteral("token"), token0},
                                 {QStringLiteral("hash"), sfrAuthHash(token0, user, password)}});
    const SfrElement* checked = ck.first(QStringLiteral("auth"));
    const QString token = checked ? checked->attrs.value(QStringLiteral("token")) : QString();
    if (!ck.ok || token.isEmpty()) {
        inventory.log(QStringLiteral("SFR : identifiant ou mot de passe refuse (")
                      + (ck.errMsg.isEmpty() ? ck.errCode : ck.errMsg) + QLatin1Char(')'));
        inventory.lastError = QStringLiteral("SFR login failed");
        return out;
    }
    inventory.log(QStringLiteral("SFR : session ouverte sur ") + host);

    // La box.
    Device box = makeBox(boxAddress(host, hosts), QStringLiteral("SFR"), QStringLiteral("SFR Box"),
                         QStringLiteral("sfrbox"), QStringLiteral("sfr"));
    if (const SfrElement* s = sys.first(QStringLiteral("system"))) {
        box.model = s->attrs.value(QStringLiteral("product_id"), box.model);
        box.mac = s->attrs.value(QStringLiteral("mac_addr")).toUpper();
        box.notes = s->attrs.value(QStringLiteral("version_mainfirmware"));
        setSummary(inventory, box);
    }
    const SfrResponse wan = call(http, host, QStringLiteral("wan.getInfo"));
    if (const SfrElement* w = wan.first(QStringLiteral("wan"))) {
        if (!w->attrs.value(QStringLiteral("ip_addr")).isEmpty())
            inventory.wanIpv4 = w->attrs.value(QStringLiteral("ip_addr"));
    }
    out.append(box);

    // Hotes. lan.getHostsList (tous les hotes, filaire compris) n'est pas dans sfrbox-api :
    // essai tolerant. wlan.getClientList (clients Wi-Fi, confirme) sert de repli et de
    // preuve de presence pour le Wi-Fi.
    QHash<QString, Device> byKey;   // MAC (ou IP) -> hote
    auto key = [](const Device& d) { return d.mac.isEmpty() ? d.ip : d.mac; };
    const SfrResponse hostsResp = call(http, host, QStringLiteral("lan.getHostsList"),
                                       {{QStringLiteral("token"), token}}, 10000);
    for (const SfrElement& e : hostsResp.elements) {
        if (e.name != QLatin1String("host"))
            continue;
        Device d = sfrHostToDevice(e.attrs);
        if (!key(d).isEmpty())
            byKey.insert(key(d), d);
    }
    const bool haveHostList = !byKey.isEmpty();
    const SfrResponse wifi = call(http, host, QStringLiteral("wlan.getClientList"),
                                  {{QStringLiteral("token"), token}});
    for (const SfrElement& e : wifi.elements) {
        if (e.name != QLatin1String("client"))
            continue;
        Device d = sfrHostToDevice(e.attrs);
        if (key(d).isEmpty())
            continue;
        d.connection = QStringLiteral("wifi");
        d.online = true;   // present dans la liste des clients Wi-Fi actuels
        if (byKey.contains(key(d))) {
            Device& dest = byKey[key(d)];
            dest.connection = QStringLiteral("wifi");
            dest.online = true;
            if (dest.ip.isEmpty())
                dest.ip = d.ip;
        } else {
            byKey.insert(key(d), d);
        }
    }
    if (byKey.isEmpty() && isAuthError(hostsResp) && isAuthError(wifi)) {
        inventory.log(QStringLiteral("SFR : jeton refuse pour la liste des hotes."));
        return out;
    }
    int n = 0;
    for (Device d : byKey) {
        if (d.ip == box.ip)
            continue;
        if (d.connection == QLatin1String("ethernet"))
            d.attachTo(box);
        out.append(d);
        ++n;
    }
    inventory.log(QStringLiteral("SFR : %1 hote(s)%2.")
                      .arg(n)
                      .arg(haveHostList ? QString()
                                        : QStringLiteral(" (clients Wi-Fi seulement : liste complete indisponible)")));
    return out;
}

#include "adapters/NetgearClient.h"

#include "adapters/AdapterCommon.h"
#include "adapters/NetgearParse.h"
#include "scan/HttpUtil.h"

#include <QUrl>

namespace {

struct Endpoint {
    QString host;
    int port = 0;
    bool https = false;
    QString url() const
    {
        return QStringLiteral("%1://%2:%3/soap/server_sa/")
            .arg(https ? QStringLiteral("https") : QStringLiteral("http"), host)
            .arg(port);
    }
};

// pynetgear essaie 5555/TLS, 443/TLS, 5000, 80 ; le HTTP simple passe d'abord ici (Orbi : 5000).
const QVector<QPair<int, bool>>& ports()
{
    static const QVector<QPair<int, bool>> p{{5000, false}, {80, false}, {443, true}, {5555, true}};
    return p;
}

const char* kPrefix = "urn:NETGEAR-ROUTER:service:";

QByteArray envelope(const QString& body)
{
    return (QStringLiteral(
                "<?xml version=\"1.0\" encoding=\"utf-8\" standalone=\"no\"?>"
                "<SOAP-ENV:Envelope xmlns:SOAPSDK1=\"http://www.w3.org/2001/XMLSchema\" "
                "xmlns:SOAPSDK2=\"http://www.w3.org/2001/XMLSchema-instance\" "
                "xmlns:SOAPSDK3=\"http://schemas.xmlsoap.org/soap/encoding/\" "
                "xmlns:SOAP-ENV=\"http://schemas.xmlsoap.org/soap/envelope/\">"
                "<SOAP-ENV:Header><SessionID>A7D88AE69687E58D9A00</SessionID></SOAP-ENV:Header>"
                "%1</SOAP-ENV:Envelope>")
                .arg(body))
        .toUtf8();
}

struct Session {
    HttpClient http;
    Endpoint ep;
    QString cookie;   // connexion v2 ; vide en v1 (session liee a l'IP)

    Session() { http.setTlsRelaxed(true); }

    HttpResult call(const QString& service, const QString& method, const QString& params = {},
                    bool auth = true, const QString& rawBody = {}, int timeoutMs = 8000)
    {
        const QString body = rawBody.isEmpty()
            ? QStringLiteral("<SOAP-ENV:Body><M1:%1 xmlns:M1=\"%2%3\">%4</M1:%1></SOAP-ENV:Body>")
                  .arg(method, QString::fromLatin1(kPrefix), service, params)
            : rawBody;
        http.setHeader("SOAPAction",
                       (QString::fromLatin1(kPrefix) + service + QLatin1Char('#') + method).toUtf8());
        http.setHeader("Cache-Control", "no-cache");
        if (auth && !cookie.isEmpty())
            http.setHeader("Cookie", cookie.toUtf8());
        else
            http.clearHeader("Cookie");
        // Particularite Netgear : le corps SOAP est annonce en multipart/form-data.
        return http.post(QUrl(ep.url()), envelope(body), "multipart/form-data", timeoutMs);
    }
};

} // namespace

bool netgearProbe(const QString& host, int timeoutMs)
{
    if (host.isEmpty())
        return false;
    for (const auto& p : ports()) {
        Session s;
        s.ep = {host, p.first, p.second};
        const HttpResult r = s.call(QStringLiteral("Test:1"), QStringLiteral("test"), {}, false, {},
                                    timeoutMs);
        // Un Netgear repond une enveloppe SOAP ou un <ResponseCode> meme a une methode inconnue.
        if (r.status > 0 && (r.body.contains("ResponseCode") || r.body.contains("SOAP-ENV")))
            return true;
    }
    return false;
}

QVector<Device> queryNetgear(const Creds& creds, Inventory& inventory, const QStringList& hosts)
{
    QVector<Device> out;
    const QString password = creds.value(QStringLiteral("password"));
    const QString user = credOr(creds, QStringLiteral("user"), QStringLiteral("admin"));
    if (password.isEmpty()) {
        inventory.log(QStringLiteral("Netgear : mot de passe non renseigne (Parametres)."));
        return out;
    }
    const QStringList candidates = hostCandidates(creds, hosts, {QStringLiteral("routerlogin.net")});

    Session s;
    bool logged = false;
    bool reachable = false;
    for (const QString& h : candidates) {
        for (const auto& p : ports()) {
            s.ep = {h, p.first, p.second};
            s.cookie.clear();
            // Connexion v2 (SOAPLogin, cookie de session) puis v1 (Authenticate, session liee a l'IP).
            HttpResult r = s.call(QStringLiteral("DeviceConfig:1"), QStringLiteral("SOAPLogin"),
                                  QStringLiteral("<Username>%1</Username><Password>%2</Password>")
                                      .arg(user.toHtmlEscaped(), password.toHtmlEscaped()),
                                  false, {}, 4000);
            if (r.status > 0)
                reachable = true;
            const QString setCookie = QString::fromLatin1(r.header("set-cookie"));
            if (netgearIsValid(r.status, r.body) && !setCookie.isEmpty()) {
                s.cookie = setCookie.section(QLatin1Char(';'), 0, 0);
                logged = true;
                break;
            }
            r = s.call(QStringLiteral("ParentalControl:1"), QStringLiteral("Authenticate"), {}, false,
                       QStringLiteral("<SOAP-ENV:Body><Authenticate><NewUsername>%1</NewUsername>"
                                      "<NewPassword>%2</NewPassword></Authenticate></SOAP-ENV:Body>")
                           .arg(user.toHtmlEscaped(), password.toHtmlEscaped()),
                       4000);
            if (r.status > 0)
                reachable = true;
            if (netgearIsValid(r.status, r.body)) {
                // La session v1 n'a pas de cookie : verifier par un appel reel.
                const HttpResult info = s.call(QStringLiteral("DeviceInfo:1"), QStringLiteral("GetInfo"));
                if (netgearIsValid(info.status, info.body)) {
                    logged = true;
                    break;
                }
            }
        }
        if (logged)
            break;
    }
    if (!logged) {
        inventory.log(reachable
                          ? QStringLiteral("Netgear : identifiant ou mot de passe refuse (ou connexion "
                                           "SOAP desactivee sur ce firmware).")
                          : QStringLiteral("Netgear : routeur introuvable (essaye : ")
                                + candidates.join(QStringLiteral(", ")) + QLatin1Char(')'));
        inventory.lastError = QStringLiteral("Netgear login failed");
        return out;
    }
    inventory.log(QStringLiteral("Netgear : session ouverte sur %1:%2").arg(s.ep.host).arg(s.ep.port));

    const HttpResult infoR = s.call(QStringLiteral("DeviceInfo:1"), QStringLiteral("GetInfo"));
    const NetgearFields info = netgearFlat(infoR.body);
    Device box = makeBox(boxAddress(s.ep.host, hosts), QStringLiteral("Netgear"),
                         info.value(QStringLiteral("ModelName"), QStringLiteral("Netgear")),
                         info.value(QStringLiteral("DeviceName")), QStringLiteral("netgear"));
    box.notes = info.value(QStringLiteral("Firmwareversion"));
    setSummary(inventory, box);
    out.append(box);

    // Satellites Orbi (absent ou vide sur un routeur seul : sans consequence).
    QHash<QString, Device> satByMac;
    const HttpResult sats = s.call(QStringLiteral("DeviceInfo:1"), QStringLiteral("GetAllSatellites"));
    if (netgearIsValid(sats.status, sats.body)) {
        for (const NetgearFields& f : netgearSatellites(sats.body)) {
            Device d;
            d.sources << QStringLiteral("netgear");
            d.category = QStringLiteral("mesh_node");
            d.vendor = QStringLiteral("Netgear");
            d.infrastructure = true;
            d.ip = f.value(QStringLiteral("IP"));
            d.mac = f.value(QStringLiteral("MAC")).toUpper();
            d.hostname = f.value(QStringLiteral("DeviceName"), f.value(QStringLiteral("Name")));
            d.model = f.value(QStringLiteral("ModelName"), f.value(QStringLiteral("DeviceModel")));
            d.online = true;   // la liste ne contient que les satellites connectes
            d.attachTo(box);
            for (auto it = f.constBegin(); it != f.constEnd(); ++it)
                d.extra.insert(it.key(), it.value());
            if (d.ip.isEmpty() && d.mac.isEmpty())
                continue;
            satByMac.insert(d.mac, d);
            out.append(d);
        }
    }

    // Appareils : GetAttachDevice2 (details, ConnAPMAC) puis GetAttachDevice en repli.
    QVector<NetgearFields> items;
    const HttpResult d2 = s.call(QStringLiteral("DeviceInfo:1"), QStringLiteral("GetAttachDevice2"),
                                 {}, true, {}, 15000);
    if (netgearIsValid(d2.status, d2.body))
        items = netgearDevicesV2(d2.body);
    if (items.isEmpty()) {
        const HttpResult d1 = s.call(QStringLiteral("DeviceInfo:1"), QStringLiteral("GetAttachDevice"));
        if (netgearIsValid(d1.status, d1.body))
            items = netgearDevicesV1(netgearFlat(d1.body).value(QStringLiteral("NewAttachDevice")));
    }
    int n = 0;
    for (const NetgearFields& f : items) {
        Device d = netgearItemToDevice(f);
        if (d.ip.isEmpty() && d.mac.isEmpty())
            continue;
        if (d.ip == box.ip || satByMac.contains(d.mac))
            continue;
        // Rattachement au point d'acces reellement utilise (Orbi), a defaut a la box en filaire.
        const QString ap = f.value(QStringLiteral("ConnAPMAC")).toUpper();
        if (satByMac.contains(ap))
            d.attachTo(satByMac.value(ap));
        else if (d.connection == QLatin1String("ethernet"))
            d.attachTo(box);
        out.append(d);
        ++n;
    }
    inventory.log(QStringLiteral("Netgear : %1 satellite(s), %2 appareil(s).")
                      .arg(satByMac.size())
                      .arg(n));
    return out;
}

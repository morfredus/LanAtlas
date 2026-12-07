#include "adapters/BboxClient.h"

#include "adapters/AdapterCommon.h"
#include "adapters/BboxParse.h"
#include "scan/HttpUtil.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QUrl>
#include <QUrlQuery>

namespace {

QJsonDocument getDoc(HttpClient& http, const QString& url, int timeoutMs = 8000)
{
    return QJsonDocument::fromJson(http.get(QUrl(url), timeoutMs).body);
}

} // namespace

bool bboxProbe(const QString& host, int timeoutMs)
{
    if (host.isEmpty())
        return false;
    HttpClient http;
    const HttpResult r = http.get(QUrl(QStringLiteral("http://%1/api/v1/device").arg(host)), timeoutMs);
    const QJsonDocument doc = QJsonDocument::fromJson(r.body);
    if (doc.isNull())
        return false;
    // Reponse authentifiee : [{"device":{...}}] ; sinon enveloppe d'erreur "exception"
    // dont le domaine commence par "v1/". Aucune autre box ne repond ainsi.
    const QJsonObject root = doc.isArray() ? doc.array().first().toObject() : doc.object();
    if (root.contains(QStringLiteral("device")))
        return true;
    return root.value(QStringLiteral("exception")).toObject()
        .value(QStringLiteral("domain")).toString().startsWith(QLatin1String("v1"));
}

QVector<Device> queryBbox(const Creds& creds, Inventory& inventory, const QStringList& hosts)
{
    QVector<Device> out;
    const QString password = creds.value(QStringLiteral("password"));
    if (password.isEmpty()) {
        inventory.log(QStringLiteral("Bbox : mot de passe non renseigne (Parametres)."));
        return out;
    }
    // Le nom ne resout pas toujours (reseau 10.x, DNS tiers) : toujours en dernier.
    const QStringList candidates = hostCandidates(creds, hosts, {QStringLiteral("mabbox.bytel.fr")});

    // Login : POST /api/v1/login, le cookie BBOX_ID de la reponse (garde par le client
    // HTTP) authentifie la suite. HTTP simple : le TLS de la Bbox refuse les suites
    // modernes d'OpenSSL (DH_KEY_TOO_SMALL), et le reseau local n'en a pas besoin.
    HttpClient http;
    QString base, host, loginErr;
    for (const QString& h : candidates) {
        const QString root = QStringLiteral("http://%1/api/v1").arg(h);
        QUrlQuery form;
        form.addQueryItem(QStringLiteral("password"), password);
        form.addQueryItem(QStringLiteral("remember"), QStringLiteral("1"));
        const HttpResult r = http.post(QUrl(root + QStringLiteral("/login")),
                                       form.toString(QUrl::FullyEncoded).toUtf8(),
                                       "application/x-www-form-urlencoded", 8000);
        if (r.ok()) {
            base = root;
            host = h;
            break;
        }
        if (r.status == 401 || r.status == 403)
            loginErr = QStringLiteral("mot de passe refuse sur ") + h;
        else if (r.status == 429)
            loginErr = QStringLiteral("trop de tentatives sur ") + h + QStringLiteral(" : attendre quelques minutes");
        else if (loginErr.isEmpty())
            loginErr = QStringLiteral("pas de reponse de ") + h;
    }
    if (base.isEmpty()) {
        inventory.log(QStringLiteral("Bbox : ") + (loginErr.isEmpty() ? QStringLiteral("box introuvable") : loginErr));
        inventory.lastError = QStringLiteral("Bbox login failed");
        return out;
    }
    inventory.log(QStringLiteral("Bbox : session ouverte (") + base + QLatin1Char(')'));

    Device box = makeBox(boxAddress(host, hosts), QStringLiteral("Bouygues Telecom"),
                         QStringLiteral("Bbox"), QStringLiteral("bbox"), QStringLiteral("bbox"));
    const QJsonObject dev = bboxUnwrap(getDoc(http, base + QStringLiteral("/device")), QStringLiteral("device"));
    if (!dev.isEmpty()) {
        box.model = dev.value(QStringLiteral("modelname")).toString(box.model);
        box.notes = dev.value(QStringLiteral("main")).toObject().value(QStringLiteral("version")).toString();
        box.extra = dev;
        setSummary(inventory, box);
    }
    // Adresse WAN : facultative, la forme exacte n'est pas garantie selon le firmware.
    const QJsonObject wan = bboxUnwrap(getDoc(http, base + QStringLiteral("/wan/ip")), QStringLiteral("wan"));
    const QString wanIp = wan.value(QStringLiteral("ip")).toObject().value(QStringLiteral("address")).toString();
    if (!wanIp.isEmpty())
        inventory.wanIpv4 = wanIp;
    out.append(box);

    const QJsonObject hostsObj = bboxUnwrap(getDoc(http, base + QStringLiteral("/hosts"), 12000), QStringLiteral("hosts"));
    const QJsonArray list = hostsObj.value(QStringLiteral("list")).toArray();
    http.get(QUrl(base + QStringLiteral("/logout")), 3000);   // meilleur effort
    if (list.isEmpty()) {
        inventory.log(QStringLiteral("Bbox : liste des hotes vide ou refusee."));
        return out;
    }
    int n = 0;
    for (const QJsonValue& v : list) {
        Device d = bboxHostToDevice(v.toObject());
        if (d.ip.isEmpty() && d.mac.isEmpty())
            continue;
        if (d.ip == box.ip)
            continue;
        // Comme pour la Livebox : seul le filaire est certainement porte par la box ;
        // un client Wi-Fi peut dependre d'un point d'acces que l'API ne nomme pas.
        if (d.connection == QLatin1String("ethernet"))
            d.attachTo(box);
        out.append(d);
        ++n;
    }
    inventory.log(QStringLiteral("Bbox : %1 hote(s).").arg(n));
    return out;
}

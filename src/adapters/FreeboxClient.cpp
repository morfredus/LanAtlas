#include "adapters/FreeboxClient.h"

#include "adapters/AdapterCommon.h"
#include "adapters/FreeboxParse.h"
#include "scan/HttpUtil.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QSysInfo>
#include <QThread>
#include <QUrl>

namespace {

const QString kAppId = QStringLiteral("fr.morfredus.lanatlas");

struct Api {
    HttpClient http;
    QString host;         // hote qui a repondu
    QString base;         // http://<hote>/api/v8
    QString boxModel;     // champ box_model_name de /api_version
};

QJsonObject getObj(HttpClient& http, const QString& url, int timeoutMs = 6000)
{
    return http.json(http.get(QUrl(url), timeoutMs));
}

QJsonObject postObj(HttpClient& http, const QString& url, const QJsonObject& body)
{
    return http.json(http.post(QUrl(url), QJsonDocument(body).toJson(QJsonDocument::Compact),
                               "application/json"));
}

// Trouve la box et la version de son API (jamais figee : v8 sur Pop, plus recent ailleurs).
bool locate(Api& api, const QStringList& hosts)
{
    for (const QString& host : hosts) {
        if (host.isEmpty())
            continue;
        const QJsonObject info = getObj(api.http, QStringLiteral("http://%1/api_version").arg(host), 2500);
        const QString prefix = freeboxApiPrefix(info.value(QStringLiteral("api_version")).toString(),
                                                info.value(QStringLiteral("api_base_url")).toString());
        if (prefix.isEmpty())
            continue;
        api.host = host;
        api.base = QStringLiteral("http://%1%2").arg(host, prefix);
        api.boxModel = info.value(QStringLiteral("box_model_name")).toString();
        return true;
    }
    return false;
}

// Message clair pour les erreurs d'API connues.
QString explain(const QJsonObject& r)
{
    const QString code = r.value(QStringLiteral("error_code")).toString();
    if (code == QLatin1String("invalid_token"))
        return QStringLiteral("jeton refuse ou revoque : refaire l'autorisation");
    if (code == QLatin1String("pending_token"))
        return QStringLiteral("autorisation pas terminee sur la box");
    if (code == QLatin1String("insufficient_rights"))
        return QStringLiteral("permission manquante : dans les parametres de la Freebox "
                              "(Gestion des acces), accorder a l'application la modification "
                              "des reglages");
    if (code == QLatin1String("denied_from_external_ip"))
        return QStringLiteral("acces refuse depuis une adresse externe : se connecter au "
                              "reseau local de la Freebox");
    const QString msg = r.value(QStringLiteral("msg")).toString();
    return msg.isEmpty() ? code : msg;
}

// Ouvre la session : challenge, puis HMAC-SHA1 du challenge avec le jeton d'application.
bool openSession(Api& api, const QString& appToken, QString* err)
{
    const QJsonObject ch = getObj(api.http, api.base + QStringLiteral("/login/"));
    const QString challenge = ch.value(QStringLiteral("result")).toObject()
                                  .value(QStringLiteral("challenge")).toString();
    if (challenge.isEmpty()) {
        *err = QStringLiteral("pas de challenge (box injoignable ?)");
        return false;
    }
    const QJsonObject r = postObj(api.http, api.base + QStringLiteral("/login/session/"),
                                  {{QStringLiteral("app_id"), kAppId},
                                   {QStringLiteral("password"), freeboxPassword(appToken, challenge)}});
    const QString token = r.value(QStringLiteral("result")).toObject()
                              .value(QStringLiteral("session_token")).toString();
    if (token.isEmpty()) {
        *err = explain(r);
        return false;
    }
    api.http.setHeader("X-Fbx-App-Auth", token.toUtf8());
    return true;
}

} // namespace

QString freeboxProbe(const QString& host, int timeoutMs)
{
    if (host.isEmpty())
        return {};
    HttpClient http;
    const QJsonObject info =
        http.json(http.get(QUrl(QStringLiteral("http://%1/api_version").arg(host)), timeoutMs));
    // Une box qui n'est pas une Freebox repond 404 ou autre chose que ce JSON.
    if (info.value(QStringLiteral("api_version")).toString().isEmpty())
        return {};
    return info.value(QStringLiteral("box_model_name")).toString(QStringLiteral("freebox"));
}

FreeboxAuthResult freeboxAuthorize(const QStringList& hosts,
                                   const std::function<void(const QString&)>& progress)
{
    FreeboxAuthResult res;
    Api api;
    if (!locate(api, hosts)) {
        res.message = QStringLiteral("Freebox introuvable (essayer de saisir l'IP de la box).");
        return res;
    }
    const QJsonObject req = postObj(
        api.http, api.base + QStringLiteral("/login/authorize/"),
        {{QStringLiteral("app_id"), kAppId},
         {QStringLiteral("app_name"), QStringLiteral("LanAtlas")},
         {QStringLiteral("app_version"), QStringLiteral(LA_APP_VERSION)},
         {QStringLiteral("device_name"), QSysInfo::machineHostName()}});
    const QJsonObject result = req.value(QStringLiteral("result")).toObject();
    const QString token = result.value(QStringLiteral("app_token")).toString();
    const int trackId = result.value(QStringLiteral("track_id")).toInt(-1);
    if (token.isEmpty() || trackId < 0) {
        res.message = QStringLiteral("La box a refuse la demande : ") + explain(req);
        return res;
    }
    if (progress)
        progress(QStringLiteral("Appuyer sur la fleche de la Freebox (ecran ou bouton) pour accepter."));
    // La box laisse environ une minute : interroger une fois par seconde.
    for (int i = 0; i < 70; ++i) {
        const QJsonObject st = getObj(api.http, api.base + QStringLiteral("/login/authorize/%1").arg(trackId));
        const QString status = st.value(QStringLiteral("result")).toObject()
                                   .value(QStringLiteral("status")).toString();
        if (status == QLatin1String("granted")) {
            res.ok = true;
            res.appToken = token;
            res.message = QStringLiteral("Autorise. Cliquer sur Tester pour verifier.");
            return res;
        }
        if (status == QLatin1String("denied")) {
            res.message = QStringLiteral("Demande refusee sur la box.");
            return res;
        }
        if (status == QLatin1String("timeout"))
            break;
        QThread::msleep(1000);
    }
    res.message = QStringLiteral("Delai depasse : la fleche n'a pas ete pressee a temps.");
    return res;
}

QVector<Device> queryFreebox(const Creds& creds, Inventory& inventory, const QStringList& hosts)
{
    QVector<Device> out;
    const QString appToken = creds.value(QStringLiteral("app_token"));
    if (appToken.isEmpty()) {
        inventory.log(QStringLiteral("Freebox : pas encore autorisee (Parametres, bouton "
                                     "Autoriser, puis appuyer sur la fleche de la box)."));
        return out;
    }
    const QStringList candidates =
        hostCandidates(creds, hosts, {QStringLiteral("mafreebox.freebox.fr")});

    Api api;
    if (!locate(api, candidates)) {
        inventory.log(QStringLiteral("Freebox : box introuvable (essaye : ")
                      + candidates.join(QStringLiteral(", ")) + QLatin1Char(')'));
        inventory.lastError = QStringLiteral("Freebox unreachable");
        return out;
    }
    QString err;
    if (!openSession(api, appToken, &err)) {
        inventory.log(QStringLiteral("Freebox : session refusee, ") + err);
        inventory.lastError = QStringLiteral("Freebox login failed");
        return out;
    }
    inventory.log(QStringLiteral("Freebox : session ouverte (") + api.base + QLatin1Char(')'));

    // La box elle-meme. Modele et WAN sont facultatifs : un echec n'arrete rien.
    Device box = makeBox(boxAddress(api.host, hosts), QStringLiteral("Free"),
                         api.boxModel.isEmpty() ? QStringLiteral("Freebox") : api.boxModel,
                         QStringLiteral("freebox"), QStringLiteral("freebox"));
    const QJsonObject sys = getObj(api.http, api.base + QStringLiteral("/system/")).value(QStringLiteral("result")).toObject();
    if (!sys.isEmpty()) {
        const QString pretty = sys.value(QStringLiteral("model_info")).toObject()
                                   .value(QStringLiteral("pretty_name")).toString();
        if (!pretty.isEmpty())
            box.model = pretty;
        box.mac = sys.value(QStringLiteral("mac")).toString().toUpper();
        box.notes = sys.value(QStringLiteral("firmware_version")).toString();
        box.extra = sys;
        setSummary(inventory, box);
    }
    const QJsonObject conn = getObj(api.http, api.base + QStringLiteral("/connection/")).value(QStringLiteral("result")).toObject();
    if (!conn.value(QStringLiteral("ipv4")).toString().isEmpty())
        inventory.wanIpv4 = conn.value(QStringLiteral("ipv4")).toString();
    out.append(box);

    // Repeteurs Free : point d'API NON documente (voir docs/adaptateurs-box.md). Essai
    // facultatif et tolerant : un echec ou une forme inattendue est ignore sans bruit.
    QHash<QString, Device> repeaters;   // MAC -> repeteur
    const QJsonObject rep = getObj(api.http, api.base + QStringLiteral("/repeater/"));
    for (const QJsonValue& v : rep.value(QStringLiteral("result")).toArray()) {
        const QJsonObject o = v.toObject();
        Device r;
        r.mac = o.value(QStringLiteral("main_mac")).toString().toUpper();
        if (r.mac.isEmpty())
            r.mac = o.value(QStringLiteral("mac")).toString().toUpper();
        r.hostname = o.value(QStringLiteral("name")).toString(QStringLiteral("repeteur Free"));
        r.model = o.value(QStringLiteral("model")).toString();
        r.ip = o.value(QStringLiteral("ip")).toString();
        r.category = QStringLiteral("mesh_node");
        r.vendor = QStringLiteral("Free");
        r.infrastructure = true;
        r.online = o.value(QStringLiteral("status")).toString() == QLatin1String("connected");
        r.extra = o;
        r.sources << QStringLiteral("freebox");
        if (!r.mac.isEmpty()) {
            repeaters.insert(r.mac, r);
            out.append(r);
        }
    }

    // Les hotes du reseau local.
    const QJsonObject hostsJson = getObj(api.http, api.base + QStringLiteral("/lan/browser/pub/"), 10000);
    if (!hostsJson.value(QStringLiteral("success")).toBool()) {
        inventory.log(QStringLiteral("Freebox : liste des hotes refusee, ") + explain(hostsJson));
        inventory.lastError = QStringLiteral("Freebox hosts failed");
        postObj(api.http, api.base + QStringLiteral("/login/logout/"), {});
        return out;
    }
    int n = 0;
    for (const QJsonValue& v : hostsJson.value(QStringLiteral("result")).toArray()) {
        QString apMac, apType;
        Device d = freeboxHostToDevice(v.toObject(), &apMac, &apType);
        if (d.ip == box.ip)
            continue;
        // Rattachement : repeteur identifie, sinon la box pour ce qui est branche ou en
        // Wi-Fi sur elle. Un mesh tiers (Deco) reprend la main au recalcul des parents.
        if (apType == QLatin1String("repeater") && repeaters.contains(apMac))
            d.attachTo(repeaters.value(apMac));
        else if (d.connection == QLatin1String("ethernet") || apType == QLatin1String("freebox"))
            d.attachTo(box);
        out.append(d);
        ++n;
    }
    inventory.log(QStringLiteral("Freebox : %1 hote(s), %2 repeteur(s).").arg(n).arg(repeaters.size()));
    postObj(api.http, api.base + QStringLiteral("/login/logout/"), {});
    return out;
}

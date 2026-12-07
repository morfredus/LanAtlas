#include "adapters/VelopClient.h"

#include "adapters/AdapterCommon.h"
#include "adapters/VelopParse.h"
#include "scan/HttpUtil.h"

#include <QJsonDocument>
#include <QUrl>

namespace {

const char* kBase = "http://linksys.com/jnap/";

HttpResult jnap(HttpClient& http, const QString& host, const QString& action,
                const QString& user, const QString& password, int timeoutMs = 8000)
{
    http.setHeader("X-JNAP-Action", (QString::fromLatin1(kBase) + action).toUtf8());
    if (password.isEmpty()) {
        http.clearHeader("X-JNAP-Authorization");
    } else {
        http.setHeader("X-JNAP-Authorization",
                       "Basic " + (user + QLatin1Char(':') + password).toUtf8().toBase64());
    }
    http.setHeader("Accept", "*/*");
    return http.post(QUrl(QStringLiteral("http://%1/JNAP/").arg(host)), "{}", "application/json",
                     timeoutMs);
}

} // namespace

bool velopProbe(const QString& host, int timeoutMs)
{
    if (host.isEmpty())
        return false;
    HttpClient http;
    const HttpResult r = jnap(http, host, QStringLiteral("core/GetDeviceInfo"), {}, {}, timeoutMs);
    return r.status == 200 && velopParse(r.body).ok;
}

QVector<Device> queryVelop(const Creds& creds, Inventory& inventory, const QStringList& hosts)
{
    QVector<Device> out;
    const QString password = creds.value(QStringLiteral("password"));
    const QString user = credOr(creds, QStringLiteral("user"), QStringLiteral("admin"));
    if (password.isEmpty()) {
        inventory.log(QStringLiteral("Linksys : mot de passe non renseigne (Parametres)."));
        return out;
    }
    const QStringList candidates = hostCandidates(
        creds, hosts, {QStringLiteral("192.168.1.1"), QStringLiteral("myrouter.local")});

    HttpClient http;
    QString host;
    VelopResponse info;
    for (const QString& h : candidates) {
        const HttpResult r = jnap(http, h, QStringLiteral("core/GetDeviceInfo"), {}, {}, 3000);
        const VelopResponse v = velopParse(r.body);
        if (r.status == 200 && v.ok) {
            host = h;
            info = v;
            break;
        }
    }
    if (host.isEmpty()) {
        inventory.log(QStringLiteral("Linksys : routeur introuvable (essaye : ")
                      + candidates.join(QStringLiteral(", ")) + QLatin1Char(')'));
        inventory.lastError = QStringLiteral("Linksys unreachable");
        return out;
    }

    // Un seul essai : un mot de passe refuse declenche un delai de blocage cote Linksys.
    const HttpResult r = jnap(http, host, QStringLiteral("devicelist/GetDevices3"), user, password, 15000);
    const VelopResponse devs = velopParse(r.body);
    if (!devs.ok) {
        QString msg = QStringLiteral("Linksys : acces refuse (") + devs.result + QStringLiteral(").");
        if (devs.result == QLatin1String("ErrorInvalidAdminPassword")
            || devs.result == QLatin1String("_ErrorUnauthorized")
            || devs.result == QLatin1String("ErrorPasswordCheckDelayed")) {
            msg = QStringLiteral("Linksys : mot de passe refuse.");
            if (devs.attemptsRemaining >= 0)
                msg += QStringLiteral(" Essais restants : %1.").arg(devs.attemptsRemaining);
            if (devs.delaySecs > 0)
                msg += QStringLiteral(" Blocage de %1 s : attendre avant de reessayer.").arg(devs.delaySecs);
        } else if (devs.result == QLatin1String("_ErrorUnknownAction")) {
            msg = QStringLiteral("Linksys : GetDevices3 inconnu sur ce firmware (non gere pour l'instant).");
        }
        inventory.log(msg);
        inventory.lastError = QStringLiteral("Linksys login failed");
        return out;
    }
    inventory.log(QStringLiteral("Linksys : session ouverte sur ") + host);

    out = velopDevices(devs.output);
    for (Device& d : out) {
        if (d.category == QLatin1String("box")) {
            if (d.ip.isEmpty())
                d.ip = host;
            setSummary(inventory, d);
        }
    }
    // Modele et firmware du noeud interroge, si la liste ne les a pas donnes.
    if (inventory.liveboxSummary.isEmpty()) {
        const QJsonObject o = info.output;
        inventory.liveboxSummary = o.value(QStringLiteral("modelNumber")).toString()
                                   + QStringLiteral("  fw ") + o.value(QStringLiteral("firmwareVersion")).toString();
    }
    const HttpResult w = jnap(http, host, QStringLiteral("router/GetWANStatus"), user, password);
    const VelopResponse wan = velopParse(w.body);
    if (wan.ok)
        inventory.wanIpv4 = wan.output.value(QStringLiteral("wanConnection")).toObject()
                                .value(QStringLiteral("ipAddress")).toString();
    int nodes = 0;
    for (const Device& d : out)
        nodes += d.infrastructure ? 1 : 0;
    inventory.log(QStringLiteral("Linksys : %1 noeud(s), %2 appareil(s).").arg(nodes).arg(out.size() - nodes));
    return out;
}

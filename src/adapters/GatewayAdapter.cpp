#include "adapters/GatewayAdapter.h"

#include "adapters/AdapterCommon.h"
#include "adapters/AsusClient.h"
#include "adapters/BboxClient.h"
#include "adapters/DecoClient.h"
#include "adapters/FreeboxClient.h"
#include "adapters/FritzClient.h"
#include "adapters/LiveboxClient.h"
#include "adapters/NetgearClient.h"
#include "adapters/SfrClient.h"
#include "adapters/VelopClient.h"
#include "scan/HttpUtil.h"

#include <QRegularExpression>
#include <QUrl>

bool GatewayAdapter::hasSecret(const Creds& creds) const
{
    for (const CredentialField& f : fields()) {
        if (f.secret && !creds.value(f.key).isEmpty())
            return true;
    }
    return false;
}

namespace {

bool contains(const QString& hay, const char* needle)
{
    return hay.contains(QLatin1String(needle), Qt::CaseInsensitive);
}

bool fingerprintHas(const AdapterContext& ctx, std::initializer_list<const char*> needles)
{
    for (const char* n : needles) {
        if (contains(ctx.fingerprint, n))
            return true;
    }
    return false;
}

// Une box deja vue par le scan (OUI, SSDP) sous ce fabricant.
bool hasBoxOf(const Inventory& inventory, const char* vendor)
{
    for (const Device& d : inventory.devices()) {
        if (d.category == QLatin1String("box")
            && d.vendor.startsWith(QLatin1String(vendor), Qt::CaseInsensitive))
            return true;
    }
    return false;
}

// IP des equipements de ce fabricant qui ne sont pas de simples clients : routeur ou noeud
// mesh place derriere une box d'operateur.
QStringList infraIps(const Inventory& inventory, std::initializer_list<const char*> vendors)
{
    QStringList out;
    for (const Device& d : inventory.devices()) {
        if (d.category == QLatin1String("client") || d.ip.isEmpty())
            continue;
        for (const char* v : vendors) {
            if (contains(d.vendor, v)) {
                out << d.ip;
                break;
            }
        }
    }
    return out;
}

QStringList gatewayHosts(const AdapterContext& ctx, const QStringList& more = {})
{
    QStringList h;
    if (!ctx.gatewayIp.isEmpty())
        h << ctx.gatewayIp;
    return h << more;
}

CredentialField hostField(const QString& label, const QString& hint)
{
    return {QStringLiteral("host"), label, false, {}, hint};
}

CredentialField userField(const QString& def = QStringLiteral("admin"), const QString& hint = {})
{
    return {QStringLiteral("user"), QStringLiteral("Utilisateur"), false, def, hint};
}

CredentialField passwordField(const QString& label = QStringLiteral("Mot de passe"))
{
    return {QStringLiteral("password"), label, true, {}, {}};
}

const QString kDetectedGateway = QStringLiteral("vide = passerelle detectee");
const QString kNotValidated =
    QStringLiteral(" Adaptateur pas encore valide sur un vrai materiel : signaler tout ecart.");

class LiveboxAdapter : public GatewayAdapter {
public:
    QString id() const override { return QStringLiteral("livebox"); }
    QString label() const override { return QStringLiteral("Livebox (Orange)"); }
    QVector<CredentialField> fields() const override
    {
        return {hostField(QStringLiteral("IP de la box"), kDetectedGateway), userField(),
                passwordField()};
    }
    // "sagem" seul ne suffit pas : Sagemcom fabrique aussi des box Bouygues et SFR.
    bool applies(const AdapterContext& ctx, const Inventory& inventory) const override
    {
        return fingerprintHas(ctx, {"livebox", "orange"}) || hasBoxOf(inventory, "Orange");
    }
    QVector<Device> query(const Creds& creds, Inventory& inventory,
                          const AdapterContext& ctx) const override
    {
        Creds c = creds;
        c[QStringLiteral("host")] =
            credOr(creds, QStringLiteral("host"),
                   ctx.gatewayIp.isEmpty() ? QStringLiteral("192.168.1.1") : ctx.gatewayIp);
        c[QStringLiteral("user")] = credOr(creds, QStringLiteral("user"), QStringLiteral("admin"));
        return queryLivebox(c, inventory);
    }
};

class FreeboxAdapter : public GatewayAdapter {
public:
    QString id() const override { return QStringLiteral("freebox"); }
    QString label() const override { return QStringLiteral("Freebox (Free)"); }
    QString help() const override
    {
        return QStringLiteral("Pas de mot de passe : cliquer sur Autoriser, puis appuyer sur la "
                              "fleche de la Freebox (ecran ou bouton) dans la minute.")
               + kNotValidated;
    }
    QVector<CredentialField> fields() const override
    {
        return {hostField(QStringLiteral("IP de la box"), kDetectedGateway),
                {QStringLiteral("app_token"), QStringLiteral("Jeton d'application"), true, {},
                 QStringLiteral("rempli par Autoriser")}};
    }
    bool applies(const AdapterContext& ctx, const Inventory& inventory) const override
    {
        return fingerprintHas(ctx, {"freebox"}) || hasBoxOf(inventory, "Free");
    }
    QVector<Device> query(const Creds& creds, Inventory& inventory,
                          const AdapterContext& ctx) const override
    {
        return queryFreebox(creds, inventory, gatewayHosts(ctx));
    }
    bool canAuthorize() const override { return true; }
    AuthorizeResult authorize(const Creds& creds, const AdapterContext& ctx,
                              const std::function<void(const QString&)>& progress) const override
    {
        QStringList h = gatewayHosts(ctx);
        if (!creds.value(QStringLiteral("host")).isEmpty())
            h.prepend(creds.value(QStringLiteral("host")));
        h << QStringLiteral("mafreebox.freebox.fr");
        const FreeboxAuthResult r = freeboxAuthorize(h, progress);
        return {r.ok, QStringLiteral("app_token"), r.appToken, r.message};
    }
};

class BboxAdapter : public GatewayAdapter {
public:
    QString id() const override { return QStringLiteral("bbox"); }
    QString label() const override { return QStringLiteral("Bbox (Bouygues Telecom)"); }
    QString help() const override
    {
        return QStringLiteral("Mot de passe de l'interface d'administration de la Bbox "
                              "(mabbox.bytel.fr).")
               + kNotValidated;
    }
    QVector<CredentialField> fields() const override
    {
        return {hostField(QStringLiteral("IP de la box"), kDetectedGateway), passwordField()};
    }
    bool applies(const AdapterContext& ctx, const Inventory& inventory) const override
    {
        return fingerprintHas(ctx, {"bbox", "bouygues"}) || hasBoxOf(inventory, "Bouygues Telecom");
    }
    QVector<Device> query(const Creds& creds, Inventory& inventory,
                          const AdapterContext& ctx) const override
    {
        return queryBbox(creds, inventory, gatewayHosts(ctx));
    }
};

class SfrAdapter : public GatewayAdapter {
public:
    QString id() const override { return QStringLiteral("sfr"); }
    QString label() const override { return QStringLiteral("SFR Box"); }
    QString help() const override
    {
        return QStringLiteral("Identifiant et mot de passe de l'interface d'administration de la "
                              "box. Les modeles NCC n'ont pas d'API locale.")
               + kNotValidated;
    }
    QVector<CredentialField> fields() const override
    {
        return {hostField(QStringLiteral("IP de la box"), kDetectedGateway), userField(),
                passwordField()};
    }
    bool applies(const AdapterContext& ctx, const Inventory& inventory) const override
    {
        return fingerprintHas(ctx, {"sfr", "neufbox"}) || hasBoxOf(inventory, "SFR");
    }
    QVector<Device> query(const Creds& creds, Inventory& inventory,
                          const AdapterContext& ctx) const override
    {
        return querySfr(creds, inventory, gatewayHosts(ctx));
    }
};

class FritzAdapter : public GatewayAdapter {
public:
    QString id() const override { return QStringLiteral("fritz"); }
    QString label() const override { return QStringLiteral("AVM FRITZ!Box"); }
    QString help() const override
    {
        return QStringLiteral(
                   "Utilisateur et mot de passe d'un compte de la FRITZ!Box avec le droit "
                   "\"Parametres de la FRITZ!Box\". L'acces TR-064 doit etre active (Reseau "
                   "domestique > Reseau > Parametres du reseau > Autoriser l'acces pour les "
                   "applications).")
               + kNotValidated;
    }
    QVector<CredentialField> fields() const override
    {
        return {hostField(QStringLiteral("IP de la box"),
                          QStringLiteral("vide = passerelle detectee, sinon fritz.box")),
                userField({}, QStringLiteral("vide si la box n'a qu'un mot de passe")),
                passwordField()};
    }
    bool applies(const AdapterContext& ctx, const Inventory& inventory) const override
    {
        return fingerprintHas(ctx, {"fritz", "avm"}) || hasBoxOf(inventory, "AVM");
    }
    QVector<Device> query(const Creds& creds, Inventory& inventory,
                          const AdapterContext& ctx) const override
    {
        return queryFritz(creds, inventory, gatewayHosts(ctx));
    }
};

class NetgearAdapter : public GatewayAdapter {
public:
    QString id() const override { return QStringLiteral("netgear"); }
    QString label() const override { return QStringLiteral("Netgear / Orbi"); }
    QString help() const override
    {
        return QStringLiteral(
                   "Mot de passe d'administration du routeur Netgear ou de l'Orbi (utilisateur "
                   "admin). Un Orbi place derriere une box d'operateur n'est pas la passerelle : "
                   "renseigner son adresse IP.")
               + kNotValidated;
    }
    QVector<CredentialField> fields() const override
    {
        return {hostField(QStringLiteral("IP du routeur / Orbi"),
                          QStringLiteral("vide = passerelle detectee, sinon routerlogin.net")),
                userField(), passwordField()};
    }
    bool applies(const AdapterContext& ctx, const Inventory& inventory) const override
    {
        return fingerprintHas(ctx, {"netgear", "orbi"}) || !infraIps(inventory, {"netgear"}).isEmpty();
    }
    QVector<Device> query(const Creds& creds, Inventory& inventory,
                          const AdapterContext& ctx) const override
    {
        return queryNetgear(creds, inventory,
                            gatewayHosts(ctx, infraIps(inventory, {"netgear"})));
    }
};

class VelopAdapter : public GatewayAdapter {
public:
    QString id() const override { return QStringLiteral("velop"); }
    QString label() const override { return QStringLiteral("Linksys Velop"); }
    QString help() const override
    {
        return QStringLiteral(
                   "Mot de passe d'administration du Velop (utilisateur admin). Plusieurs mots "
                   "de passe errones d'affilee bloquent l'acces pendant un delai. Un Velop place "
                   "derriere une box d'operateur n'est pas la passerelle : renseigner l'IP du "
                   "noeud principal.")
               + kNotValidated;
    }
    QVector<CredentialField> fields() const override
    {
        return {hostField(QStringLiteral("IP du noeud principal"), kDetectedGateway), userField(),
                passwordField()};
    }
    bool applies(const AdapterContext& ctx, const Inventory& inventory) const override
    {
        return fingerprintHas(ctx, {"velop", "linksys"})
               || !infraIps(inventory, {"linksys", "belkin"}).isEmpty();
    }
    QVector<Device> query(const Creds& creds, Inventory& inventory,
                          const AdapterContext& ctx) const override
    {
        return queryVelop(creds, inventory,
                          gatewayHosts(ctx, infraIps(inventory, {"linksys", "belkin"})));
    }
};

class AsusAdapter : public GatewayAdapter {
public:
    QString id() const override { return QStringLiteral("asus"); }
    QString label() const override { return QStringLiteral("ASUS / AiMesh"); }
    QString help() const override
    {
        return QStringLiteral(
                   "Identifiant et mot de passe de l'interface web du routeur ASUS (firmware "
                   "d'origine ou Asuswrt-Merlin). Un seul essai par scan : des echecs repetes "
                   "bloquent la connexion un moment. Un routeur ASUS derriere une box "
                   "d'operateur n'est pas la passerelle : renseigner son IP.")
               + kNotValidated;
    }
    QVector<CredentialField> fields() const override
    {
        return {hostField(QStringLiteral("IP du routeur ASUS"),
                          QStringLiteral("vide = passerelle detectee, sinon router.asus.com")),
                userField(), passwordField()};
    }
    bool applies(const AdapterContext& ctx, const Inventory& inventory) const override
    {
        return fingerprintHas(ctx, {"asus", "aimesh"}) || !infraIps(inventory, {"asus"}).isEmpty();
    }
    QVector<Device> query(const Creds& creds, Inventory& inventory,
                          const AdapterContext& ctx) const override
    {
        return queryAsus(creds, inventory, gatewayHosts(ctx, infraIps(inventory, {"asus"})));
    }
};

class DecoAdapter : public GatewayAdapter {
public:
    QString id() const override { return QStringLiteral("deco"); }
    QString label() const override { return QStringLiteral("TP-Link Deco (mesh)"); }
    QString help() const override
    {
        return QStringLiteral(
            "Le mot de passe est celui du compte de l'appli Deco, pas un second admin. "
            "Derriere une box, coller l'IP d'un noeud : le login local passe en HTTPS "
            "avec un certificat interne.");
    }
    QVector<CredentialField> fields() const override
    {
        return {hostField(QStringLiteral("IP du noeud principal"),
                          QStringLiteral("vide = auto-decouverte")),
                passwordField(QStringLiteral("Mot de passe appli Deco"))};
    }
    // Candidats = hotes deja decouverts qui ressemblent a un noeud Deco.
    static QStringList candidates(const Inventory& inventory)
    {
        QStringList out;
        for (const Device& d : inventory.devices()) {
            const QString blob = d.hostname + d.vendor + d.model + d.notes;
            if (contains(blob, "deco") || contains(blob, "tp-link") || contains(blob, "tplink")
                || contains(blob, "x50") || d.category == QLatin1String("mesh_node")) {
                if (!d.ip.isEmpty())
                    out << d.ip;
            }
        }
        return out;
    }
    bool applies(const AdapterContext&, const Inventory& inventory) const override
    {
        return !candidates(inventory).isEmpty();
    }
    QVector<Device> query(const Creds& creds, Inventory& inventory,
                          const AdapterContext&) const override
    {
        return queryDeco(creds, inventory, candidates(inventory));
    }
};

// Signature d'une page d'accueil : titre + balises meta qui nomment le produit. Le titre
// seul ne suffit pas : celui de la Livebox est vide (rempli en JavaScript), alors que sa
// meta "description" dit "Livebox Configurator" et sa meta "author" "SoftAtHome".
QString htmlSignature(const QByteArray& body)
{
    const QString html = QString::fromUtf8(body.left(16384));
    const auto ci = QRegularExpression::CaseInsensitiveOption
                    | QRegularExpression::DotMatchesEverythingOption;
    QStringList out;
    static const QRegularExpression title(QStringLiteral("<title[^>]*>\\s*(.*?)\\s*</title>"), ci);
    const auto t = title.match(html);
    if (t.hasMatch())
        out << t.captured(1).simplified();
    static const QRegularExpression meta(
        QStringLiteral("<meta[^>]+name=[\"'](?:description|author|generator|application-name)"
                       "[\"'][^>]+content=[\"']([^\"']*)[\"']"), ci);
    auto it = meta.globalMatch(html);
    while (it.hasNext())
        out << it.next().captured(1).simplified();
    return out.join(QLatin1Char(' '));
}

} // namespace

const QVector<const GatewayAdapter*>& gatewayAdapters()
{
    static const LiveboxAdapter livebox;
    static const FreeboxAdapter freebox;
    static const BboxAdapter bbox;
    static const SfrAdapter sfr;
    static const FritzAdapter fritz;
    static const NetgearAdapter netgear;
    static const VelopAdapter velop;
    static const AsusAdapter asus;
    static const DecoAdapter deco;
    static const QVector<const GatewayAdapter*> all{&livebox, &freebox, &bbox, &sfr, &fritz, &netgear, &velop, &asus, &deco};
    return all;
}

AdapterContext buildAdapterContext(const QString& gatewayIp, Inventory& inventory)
{
    AdapterContext ctx;
    ctx.gatewayIp = gatewayIp;
    QStringList parts;
    for (const Device& d : inventory.devices()) {
        if (d.ip == gatewayIp)
            parts << d.hostname << d.vendor << d.model << d.notes;
    }
    if (!gatewayIp.isEmpty()) {
        HttpClient http;
        http.setTlsRelaxed(true);
        const HttpResult r = http.get(QUrl(QStringLiteral("http://") + gatewayIp
                                            + QStringLiteral("/")), 1500);
        if (r.status > 0)
            parts << htmlSignature(r.body) << QString::fromLatin1(r.header("Server"));

        // Sondes sans identifiant : la page d'accueil ne nomme pas toujours la marque.
        // Freebox : /api_version ; Bbox (firmware >= 23.7.8, tout exige un login) : enveloppe
        // d'erreur de l'API ; SFR : system.getInfo public ; FRITZ! : /tr64desc.xml ; Netgear :
        // /soap/server_sa/ ; Velop : GetDeviceInfo (JNAP) ; ASUS : /Main_Login.asp.
        const QString fbx = freeboxProbe(gatewayIp);
        if (!fbx.isEmpty())
            parts << QStringLiteral("freebox") << fbx;
        const struct {
            const char* tag;
            bool (*probe)(const QString&, int);
            int timeoutMs;
        } probes[] = {{"bbox", bboxProbe, 1500},     {"sfr", sfrProbe, 1500},
                      {"fritz", fritzProbe, 1500},   {"netgear", netgearProbe, 800},
                      {"velop", velopProbe, 800},    {"asus", asusProbe, 800}};
        for (const auto& p : probes) {
            if (p.probe(gatewayIp, p.timeoutMs))
                parts << QString::fromLatin1(p.tag);
        }
    }
    ctx.fingerprint = parts.join(QLatin1Char(' ')).toLower();
    // Famille inconnue : garder l'empreinte dans le journal, c'est elle qui permettra
    // d'ajouter la marque a partir d'un vrai retour (voir docs/adaptateurs-box.md).
    inventory.log(QStringLiteral("Passerelle %1, empreinte : %2")
                      .arg(gatewayIp, ctx.fingerprint.isEmpty() ? QStringLiteral("(vide)")
                                                                 : ctx.fingerprint));
    return ctx;
}

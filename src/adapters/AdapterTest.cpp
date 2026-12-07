#include "adapters/AdapterTest.h"

#include "scan/LanContext.h"

AdapterTestResult testAdapter(const GatewayAdapter& adapter, const Creds& creds)
{
    AdapterTestResult res;
    Inventory scratch;
    const LanContext lan = detectLanContext();
    const AdapterContext ctx =
        buildAdapterContext(lan.gateway.isNull() ? QString() : lan.gateway.toString(), scratch);
    // Les familles qui reposent sur des hotes deja decouverts (mesh) n'ont rien a se
    // mettre sous la dent sur un inventaire vide : l'IP saisie fait alors foi.
    const QVector<Device> devices = adapter.query(creds, scratch, ctx);
    if (!devices.isEmpty()) {
        res.ok = true;
        res.message = QStringLiteral("Connexion reussie : %1 equipement(s) lu(s).")
                          .arg(devices.size());
        return res;
    }
    // Derniere ligne du journal de l'adaptateur = la raison la plus precise de l'echec.
    // La ligne d'empreinte de passerelle (ajoutee par buildAdapterContext) est ecartee.
    QString reason;
    for (int i = scratch.logLines.size() - 1; i >= 0; --i) {
        if (!scratch.logLines.at(i).contains(QLatin1String("empreinte"))) {
            reason = scratch.logLines.at(i);
            break;
        }
    }
    res.message = reason.isEmpty() ? QStringLiteral("Aucune reponse de ce materiel.") : reason;
    return res;
}

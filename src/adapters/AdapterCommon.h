#pragma once

// Briques partagees par les clients d'adaptateurs (Freebox, Bbox, SFR, FRITZ!, Netgear, Velop,
// ASUS). Livebox et Deco ne les utilisent pas.

#include "AppSettings.h"
#include "core/Device.h"
#include "core/Inventory.h"

#include <QHostAddress>
#include <QStringList>

// Valeur d'identifiant, `def` si absente OU vide (QMap::value(k, def) ne remplace que l'absente).
inline QString credOr(const Creds& creds, const QString& key, const QString& def = {})
{
    const QString v = creds.value(key);
    return v.isEmpty() ? def : v;
}

// Adresses a essayer, sans doublon : champ "host" saisi, adresses deduites du scan, puis
// les adresses par defaut de la marque.
inline QStringList hostCandidates(const Creds& creds, const QStringList& hosts,
                                  const QStringList& fallbacks)
{
    QStringList out;
    out << creds.value(QStringLiteral("host")) << hosts << fallbacks;
    out.removeAll(QString());
    out.removeDuplicates();
    return out;
}

// Adresse a inscrire sur le Device de la box : l'IP atteinte si c'en est une, sinon la
// passerelle detectee (un nom comme fritz.box ne doit pas servir d'identite). Atteindre un
// routeur place derriere une box d'operateur ne doit pas lui donner l'IP de la box.
inline QString boxAddress(const QString& reached, const QStringList& hosts)
{
    QHostAddress a;
    if (a.setAddress(reached))
        return reached;
    return hosts.value(0).isEmpty() ? reached : hosts.value(0);
}

inline Device makeBox(const QString& ip, const QString& vendor, const QString& model,
                      const QString& hostname, const QString& source)
{
    Device d;
    d.ip = ip;
    d.category = QStringLiteral("box");
    d.vendor = vendor;
    d.model = model;
    d.hostname = hostname;
    d.infrastructure = true;
    d.online = true;
    d.sources << source;
    return d;
}

inline void setSummary(Inventory& inventory, const Device& box)
{
    inventory.liveboxSummary = box.model + QStringLiteral("  fw ") + box.notes;
}

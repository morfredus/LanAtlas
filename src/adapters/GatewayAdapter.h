#pragma once

#include "AppSettings.h"
#include "core/Device.h"
#include "core/Inventory.h"

#include <QString>
#include <QVector>

#include <functional>

// Un champ d'identifiant que l'adaptateur demande a l'utilisateur. Le dialogue de
// reglages (et plus tard l'assistant de premier lancement) construit son formulaire
// a partir de cette liste : ajouter une marque n'oblige a toucher aucune interface.
struct CredentialField {
    QString key;            // cle de stockage ("host", "user", "password")
    QString label;
    bool secret = false;    // masque a la saisie
    QString defaultValue;
    QString placeholder;
};

// Ce que l'orchestrateur sait de la passerelle avant d'interroger quiconque.
struct AdapterContext {
    QString gatewayIp;      // vraie passerelle par defaut (route), pas une hypothese
    QString fingerprint;    // empreinte en minuscules : nom, fabricant, modele, titre HTTP...
};

// Resultat d'une autorisation interactive (ex. appui sur le bouton de la box) : la valeur
// obtenue va dans le champ secret `key`.
struct AuthorizeResult {
    bool ok = false;
    QString key;
    QString value;
    QString message;
};

// Une famille de materiel (box d'un operateur, mesh independant...). Une famille =
// un fichier. Aucune ne doit lever d'exception : un echec se journalise dans
// l'inventaire et renvoie une liste vide, le scan continue.
class GatewayAdapter {
public:
    virtual ~GatewayAdapter() = default;

    virtual QString id() const = 0;       // stable : sert de cle de stockage
    virtual QString label() const = 0;
    virtual QString help() const { return {}; }
    virtual QVector<CredentialField> fields() const = 0;

    // Cette famille est-elle presente sur ce reseau ? (sans identifiant)
    virtual bool applies(const AdapterContext& ctx, const Inventory& inventory) const = 0;

    virtual QVector<Device> query(const Creds& creds, Inventory& inventory,
                                  const AdapterContext& ctx) const = 0;

    // Autorisation interactive, pour les materiels sans mot de passe (Freebox : appui sur
    // la box). Bloquant, a lancer dans un thread. `progress` recoit les consignes a afficher.
    virtual bool canAuthorize() const { return false; }
    virtual AuthorizeResult authorize(const Creds&, const AdapterContext&,
                                      const std::function<void(const QString&)>&) const
    {
        return {};
    }

    // Vrai si l'utilisateur a deja saisi au moins un champ secret.
    bool hasSecret(const Creds& creds) const;
};

// Registre ordonne : l'ordre est celui des interrogations (box avant mesh).
const QVector<const GatewayAdapter*>& gatewayAdapters();

// Construit l'empreinte de la passerelle : donnees deja decouvertes (ARP, OUI, SSDP)
// plus une sonde HTTP courte (titre de la page, en-tete Server).
AdapterContext buildAdapterContext(const QString& gatewayIp, Inventory& inventory);

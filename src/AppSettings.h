#pragma once

#include <QMap>
#include <QString>
#include <QSettings>
#include <QMetaType>

// Identifiants d'un adaptateur (box ou repeteur) : cle de champ -> valeur.
// Les champs eux-memes sont declares par chaque adaptateur (GatewayAdapter.h).
using Creds = QMap<QString, QString>;

struct AppSettings {
    // Identifiants par identifiant d'adaptateur ("livebox", "deco"...). Une seule
    // structure pour toutes les marques : ajouter une marque n'ajoute aucun champ ici.
    QMap<QString, Creds> adapters;
    int     pingTimeoutMs = 250;
    int     tcpTimeoutMs = 80;
    int     maxParallelPings = 64;
    bool    deepPortScan = true;
    // Rescan automatique : active ou non, et periode choisie par l'utilisateur.
    bool    autoRescan = false;
    int     autoRescanMinutes = 5;
    // Comportement general.
    bool    scanOnStartup = true;          // lancer un scan a l'ouverture
    bool    checkUpdatesOnStartup = true;  // chercher une nouvelle version a l'ouverture
    bool    webLookup = true;              // bases web (OUI, adresse WAN) apres un scan
    bool    announceBeacon = true;         // s'annoncer sur le LAN (morfBeacon), au demarrage

    static AppSettings load();
    void save() const;
    static QSettings store();

    // Local keys Tuya, stockees par identifiant d'appareil (jamais dans le git).
    // Necessaires pour piloter un appareil ; obtenues via le cloud Tuya.
    static QString tuyaLocalKey(const QString& deviceId);
    static void setTuyaLocalKey(const QString& deviceId, const QString& key);
};

Q_DECLARE_METATYPE(AppSettings)

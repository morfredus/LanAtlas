#pragma once

#include "AppSettings.h"
#include "core/Device.h"
#include "core/Inventory.h"

#include <QString>
#include <QStringList>
#include <QVector>

#include <functional>

struct FreeboxAuthResult {
    bool ok = false;
    QString appToken;
    QString message;
};

// Demande l'autorisation a la box : l'utilisateur doit appuyer sur la fleche de la
// Freebox (ecran ou bouton). Bloquant (jusqu'a ~60 s) : a lancer dans un thread.
FreeboxAuthResult freeboxAuthorize(const QStringList& hosts,
                                   const std::function<void(const QString&)>& progress);

// creds : host (optionnel), app_token. hosts = adresses a essayer (IP de la box d'abord).
QVector<Device> queryFreebox(const Creds& creds, Inventory& inventory,
                             const QStringList& hosts);

// Sonde /api_version : renvoie le modele de box si ce materiel est une Freebox, sinon vide.
QString freeboxProbe(const QString& host, int timeoutMs = 1500);

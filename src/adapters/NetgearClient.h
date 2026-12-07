#pragma once

#include "AppSettings.h"
#include "core/Device.h"
#include "core/Inventory.h"

#include <QString>
#include <QStringList>
#include <QVector>

// creds : host (optionnel), user (defaut admin), password.
// hosts : passerelle detectee puis IP d'appareils Netgear deja vus (Orbi derriere une box).
QVector<Device> queryNetgear(const Creds& creds, Inventory& inventory, const QStringList& hosts);

// Sonde sans identifiant : vrai si une adresse (avec port optionnel "ip:port") repond a
// /soap/server_sa/ comme un routeur Netgear. Essaie les ports connus si aucun n'est donne.
bool netgearProbe(const QString& host, int timeoutMs = 1500);

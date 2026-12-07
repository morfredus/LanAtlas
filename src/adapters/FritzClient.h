#pragma once

#include "AppSettings.h"
#include "core/Device.h"
#include "core/Inventory.h"

#include <QString>
#include <QStringList>
#include <QVector>

// creds : host (optionnel), user (peut rester vide sur les vieux firmwares), password.
QVector<Device> queryFritz(const Creds& creds, Inventory& inventory, const QStringList& hosts);

// Sonde sans identifiant : vrai si l'adresse sert la description TR-064 d'une FRITZ!
// (/tr64desc.xml, port 49000, public).
bool fritzProbe(const QString& host, int timeoutMs = 1500);

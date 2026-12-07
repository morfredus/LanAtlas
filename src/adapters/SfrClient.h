#pragma once

#include "AppSettings.h"
#include "core/Device.h"
#include "core/Inventory.h"

#include <QString>
#include <QStringList>
#include <QVector>

// creds : host (optionnel), user (defaut admin), password.
QVector<Device> querySfr(const Creds& creds, Inventory& inventory, const QStringList& hosts);

// Sonde sans identifiant : vrai si l'adresse repond comme une box SFR (enveloppe XML
// <rsp stat=...> de /api/1.0/). system.getInfo est public.
bool sfrProbe(const QString& host, int timeoutMs = 1500);

#pragma once

#include "AppSettings.h"
#include "core/Device.h"
#include "core/Inventory.h"

#include <QString>
#include <QStringList>
#include <QVector>

// creds : host (optionnel), user (defaut admin), password.
QVector<Device> queryVelop(const Creds& creds, Inventory& inventory, const QStringList& hosts);

// Sonde sans identifiant : GetDeviceInfo (core) est public sur JNAP.
bool velopProbe(const QString& host, int timeoutMs = 1500);

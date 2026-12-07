#pragma once

#include "AppSettings.h"
#include "core/Device.h"
#include "core/Inventory.h"

#include <QString>
#include <QStringList>
#include <QVector>

// creds : host (optionnel), user (defaut admin), password.
QVector<Device> queryAsus(const Creds& creds, Inventory& inventory, const QStringList& hosts);

// Sonde sans identifiant : la page de connexion (/Main_Login.asp) nomme ASUS.
bool asusProbe(const QString& host, int timeoutMs = 1500);

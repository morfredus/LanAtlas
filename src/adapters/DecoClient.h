#pragma once

#include "core/Device.h"
#include "core/Inventory.h"
#include "AppSettings.h"
#include <QString>
#include <QVector>

// creds : host (optionnel), password (voir DecoAdapter pour les champs declares).
QVector<Device> queryDeco(const Creds& creds, Inventory& inventory,
                          const QStringList& candidateHosts);

#pragma once

#include "core/Device.h"
#include "core/Inventory.h"
#include "AppSettings.h"
#include <QString>
#include <QVector>

// creds : host, user, password (voir LiveboxAdapter pour les champs declares).
QVector<Device> queryLivebox(const Creds& creds, Inventory& inventory, QString* boxIpOut = nullptr);

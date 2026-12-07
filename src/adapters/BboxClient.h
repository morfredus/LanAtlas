#pragma once

#include "AppSettings.h"
#include "core/Device.h"
#include "core/Inventory.h"

#include <QString>
#include <QStringList>
#include <QVector>

// creds : host (optionnel), password. hosts = adresses a essayer (passerelle d'abord).
QVector<Device> queryBbox(const Creds& creds, Inventory& inventory, const QStringList& hosts);

// Sonde sans identifiant : vrai si l'adresse repond comme une Bbox (API /api/v1 avec
// son enveloppe d'erreur "exception"). Depuis le firmware 23.7.8 tout exige un login.
bool bboxProbe(const QString& host, int timeoutMs = 1500);

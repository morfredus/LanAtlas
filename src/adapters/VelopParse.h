#pragma once

#include "core/Device.h"

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QVector>

// Parties pures de l'adaptateur Linksys Velop (JNAP) : QtCore seulement, sans reseau.

struct VelopResponse {
    bool ok = false;              // "result": "OK"
    QString result;               // OK, _ErrorUnauthorized, ErrorInvalidAdminPassword...
    QJsonObject output;
    int attemptsRemaining = -1;   // renseigne apres un mot de passe refuse
    int delaySecs = -1;
};
VelopResponse velopParse(const QByteArray& json);

// output de GetDevices3 : nodes (nodeType present) et appareils. Le rattachement
// (connections[].parentDeviceID) est converti en parentId d'un appareil de la liste.
QVector<Device> velopDevices(const QJsonObject& output);

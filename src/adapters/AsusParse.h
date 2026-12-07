#pragma once

#include "core/Device.h"

#include <QByteArray>
#include <QJsonValue>
#include <QMap>
#include <QString>
#include <QVector>

// Parties pures de l'adaptateur Asus (stock et Asuswrt-Merlin, AiMesh) : QtCore seulement.

struct AsusLogin {
    QString token;          // asus_token, vide si la connexion a echoue
    int errorStatus = 0;    // 2 acces, 3 identifiants, 7 reessayer plus tard, 10 captcha, 11 reinit
    int lockSecs = -1;      // remaining_lock_time apres un blocage
};
AsusLogin asusParseLogin(const QByteArray& json);

// Message lisible pour un code error_status de login.cgi (vide si 0).
QString asusLoginMessage(const AsusLogin& login);

// get_cfg_clientlist() : les noeuds AiMesh (niveau 0 = routeur principal). Tolere un tableau
// de noeuds ou un tableau contenant ce tableau, avec ou sans cle englobante.
QVector<Device> asusNodes(const QByteArray& json);

// get_allclientlist() : { mac_du_noeud : { "wired_mac" | "2G" | "5G" | "5G1" | "6G"... :
// { mac_client : {ip, rssi} } } }. Chaque client sort avec son noeud (parentId = MAC du noeud).
QVector<Device> asusAttachedClients(const QByteArray& json);

// get_clientlist() : details par MAC (nom, fabricant...), pour completer les clients.
QMap<QString, QJsonObject> asusClientDetails(const QByteArray& json);

#pragma once

#include "core/Device.h"

#include <QByteArray>
#include <QMap>
#include <QString>
#include <QVector>

// Parties pures de l'adaptateur SFR (QtCore seulement, testables sans reseau).

// Reponse XML de l'API SFR : <rsp stat="ok|fail"> avec des elements portant des attributs.
struct SfrElement {
    QString name;
    QMap<QString, QString> attrs;
};
struct SfrResponse {
    bool ok = false;           // stat == "ok"
    QString errCode, errMsg;   // si stat == "fail"
    QVector<SfrElement> elements;
    const SfrElement* first(const QString& name) const;
};
SfrResponse sfrParseXml(const QByteArray& xml);

// Hash d'authentification de auth.checkToken : HMAC-SHA256(jeton, SHA256_hex(identifiant))
// puis la meme chose pour le mot de passe, les deux en hexadecimal, concatenes.
QString sfrAuthHash(const QString& token, const QString& user, const QString& password);

// Un <host> de lan.getHostsList, ou un <client> de wlan.getClientList (mac_addr / ip_addr).
Device sfrHostToDevice(const QMap<QString, QString>& attrs);

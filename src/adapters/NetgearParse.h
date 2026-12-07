#pragma once

#include "core/Device.h"

#include <QByteArray>
#include <QMap>
#include <QString>
#include <QVector>

// Parties pures de l'adaptateur Netgear / Orbi (QtCore seulement, testables sans reseau).

using NetgearFields = QMap<QString, QString>;

// Code de la balise <ResponseCode> (000 = succes, 401 = non autorise...), vide si absente.
QString netgearResponseCode(const QByteArray& xml);

// Reponse acceptee : HTTP 200 et un code de la famille "succes" (000, 0, 001...).
bool netgearIsValid(int httpStatus, const QByteArray& xml);

// Feuilles de la reponse SOAP a plat (nom sans espace de noms -> texte).
NetgearFields netgearFlat(const QByteArray& xml);

// Elements repetes : <Device> de GetAttachDevice2, ou chaque enfant de <CurrentSatellites>.
QVector<NetgearFields> netgearDevicesV2(const QByteArray& xml);
QVector<NetgearFields> netgearSatellites(const QByteArray& xml);

// GetAttachDevice (ancienne forme) : "3@1;ip;nom;mac;type;debit;signal;allow@2;..."
QVector<NetgearFields> netgearDevicesV1(const QString& text);

// Un appareil connecte (cles de GetAttachDevice2) vers un Device. "unknown" et "--" = absent.
Device netgearItemToDevice(const NetgearFields& fields);

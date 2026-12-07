#pragma once

#include "core/Device.h"

#include <QJsonObject>
#include <QString>

// Parties pures de l'adaptateur Freebox (QtCore seulement, testables sans reseau).

// Mot de passe de session Freebox OS : HMAC-SHA1 hexadecimal du "challenge" avec le
// jeton d'application comme cle (formule de la doc officielle dev.freebox.fr).
QString freeboxPassword(const QString& appToken, const QString& challenge);

// Un hote de /lan/browser/pub/ vers un Device. Tolere les ecarts connus entre la doc et
// l'API reelle (l2ident tableau ou objet, champs absents). apMac / apType recoivent le
// point d'acces porteur ("freebox" ou "repeater") pour rattacher l'hote ensuite.
Device freeboxHostToDevice(const QJsonObject& host, QString* apMac = nullptr,
                           QString* apType = nullptr);

// "8.0" -> "v8" : seul le numero majeur compte dans l'URL de l'API.
QString freeboxApiPrefix(const QString& apiVersion, const QString& apiBaseUrl);

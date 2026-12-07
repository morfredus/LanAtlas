#pragma once

#include "core/Device.h"

#include <QJsonArray>
#include <QJsonObject>

// Parties pures de l'adaptateur Bbox (QtCore seulement, testables sans reseau).

// L'API Bbox enveloppe tout dans un tableau a un element : [{"hosts":{"list":[...]}}].
// Renvoie l'objet interne sous `key` ("hosts", "device"...), ou un objet vide.
QJsonObject bboxUnwrap(const QJsonDocument& doc, const QString& key);

// Un hote de /api/v1/hosts vers un Device. Tolere les champs absents et les booleens
// ecrits en entier (active: 1).
Device bboxHostToDevice(const QJsonObject& host);

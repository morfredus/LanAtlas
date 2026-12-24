#pragma once

#include "core/Device.h"

#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QVector>

class QNetworkAccessManager;

// Objets connectes connus de morfIoT, pour enrichir la carte. Lecture seule :
// LanAtlas ne pilote rien et reste complet quand aucun morfIoT ne s'annonce.
class IotDirectory : public QObject {
    Q_OBJECT
public:
    explicit IotDirectory(QObject* parent = nullptr);

    // Cherche morfIoT par sa capacite "iot_control" parmi les services entendus.
    void update(const QVector<MorfService>& services);

    // Ajoute nom et piece aux appareils dont morfIoT connait l'adresse.
    void attach(QVector<Device>& devices) const;

    // Page d'administration de morfIoT ; vide tant qu'aucun n'est entendu.
    QString adminUrl() const { return base_; }

signals:
    void changed();

private:
    void refresh();

    QNetworkAccessManager* nam_;
    QString base_;
    QHash<QString, QJsonObject> byAddress_;
    bool reading_ = false;
};

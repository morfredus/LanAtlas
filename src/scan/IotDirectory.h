#pragma once

#include "core/Device.h"

#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QVector>

class QNetworkAccessManager;

// Objets connectes connus de morfIoT : de quoi enrichir la carte et les
// commander par son API. LanAtlas ne parle a aucun appareil lui-meme, et reste
// complet quand aucun morfIoT ne s'annonce.
class IotDirectory : public QObject {
    Q_OBJECT
public:
    explicit IotDirectory(QObject* parent = nullptr);

    // Cherche morfIoT par sa capacite "iot_control" parmi les services entendus.
    void update(const QVector<MorfService>& services);

    // Ajoute nom et piece aux appareils dont morfIoT connait l'adresse.
    void attach(QVector<Device>& devices) const;

    // Page d'administration de morfIoT ; vide tant qu'aucun ne repond.
    QString adminUrl() const { return online_ ? base_ : QString(); }

    // Equipements tels que morfIoT les publie, etat compris.
    QVector<QJsonObject> devices() const { return devices_; }
    // References commandables a cette adresse : l'appareil lui-meme, ou tout ce
    // qui passe par le pont Hue qui s'y trouve.
    QStringList refsAt(const QString& address) const;

    void command(const QString& ref, const QString& capability, const QJsonValue& value);

signals:
    void changed();   // identite (nom, piece, adresse) : la carte est a redessiner
    void updated();   // etats compris : les panneaux sont a rafraichir
    void commandDone(const QString& error);   // vide en cas de succes

private:
    void refresh();

    QNetworkAccessManager* nam_;
    QString base_;
    QString hueBridge_;
    QVector<QJsonObject> devices_;
    QByteArray identity_;
    bool reading_ = false;
    bool online_ = false;   // a repondu, et pas en echec deux fois de suite
    int failures_ = 0;
};

#include "scan/IotDirectory.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTimer>
#include <QUrl>

IotDirectory::IotDirectory(QObject* parent)
    : QObject(parent), nam_(new QNetworkAccessManager(this))
{
    auto* timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &IotDirectory::refresh);
    timer->start(5000);
}

void IotDirectory::update(const QVector<MorfService>& services)
{
    QString base;
    for (const MorfService& s : services) {
        if (!s.stale() && s.statusPort != 0 && !s.ip.isEmpty()
            && s.capabilities.contains(QLatin1String("iot_control"))) {
            base = QStringLiteral("http://%1:%2").arg(s.ip).arg(s.statusPort);
            break;
        }
    }
    if (base == base_)
        return;
    base_ = base;
    devices_.clear();
    identity_.clear();
    hueBridge_.clear();
    online_ = false;
    failures_ = 0;
    emit changed();
    emit updated();
    refresh();
}

void IotDirectory::refresh()
{
    if (base_.isEmpty() || reading_)
        return;
    reading_ = true;

    // Adresse du pont Hue : ses lampes n'en ont pas en propre.
    QNetworkRequest which{QUrl(base_ + QStringLiteral("/api/v1/integrations"))};
    which.setTransferTimeout(5000);
    QNetworkReply* info = nam_->get(which);
    connect(info, &QNetworkReply::finished, this, [this, info]() {
        info->deleteLater();
        const QJsonArray list = QJsonDocument::fromJson(info->readAll())
                                    .object().value(QStringLiteral("integrations")).toArray();
        for (const QJsonValue& v : list) {
            const QString bridge = v.toObject().value(QStringLiteral("bridge")).toString();
            if (!bridge.isEmpty())
                hueBridge_ = QUrl(bridge).host();
        }
    });

    QNetworkRequest req{QUrl(base_ + QStringLiteral("/api/v1/devices"))};
    req.setTransferTimeout(5000);
    QNetworkReply* reply = nam_->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        reading_ = false;
        if (reply->error() != QNetworkReply::NoError) {
            // Une annonce peut ne jamais s'eteindre (plus aucun datagramme pour
            // le constater) : c'est l'absence de reponse qui retire morfIoT.
            if (++failures_ >= 2 && online_) {
                online_ = false;
                devices_.clear();
                identity_.clear();
                emit changed();
                emit updated();
            }
            return;
        }
        failures_ = 0;
        QVector<QJsonObject> next;
        QJsonArray identity;
        const QJsonArray list = QJsonDocument::fromJson(reply->readAll())
                                    .object().value(QStringLiteral("devices")).toArray();
        for (const QJsonValue& v : list) {
            QJsonObject d = v.toObject();
            d.remove(QStringLiteral("last_seen"));   // change sans cesse
            next.push_back(d);
            d.remove(QStringLiteral("state"));
            d.remove(QStringLiteral("reachable"));
            d.remove(QStringLiteral("error"));
            identity.append(d);
        }
        const QByteArray print = QJsonDocument(identity).toJson(QJsonDocument::Compact);
        const bool renamed = !online_ || print != identity_;
        online_ = true;
        const bool moved = renamed || next != devices_;
        identity_ = print;
        devices_ = next;
        if (renamed)
            emit changed();
        if (moved)
            emit updated();
    });
}

QStringList IotDirectory::refsAt(const QString& address) const
{
    QStringList out;
    if (address.isEmpty())
        return out;
    for (const QJsonObject& d : devices_) {
        const bool behindBridge = address == hueBridge_
            && d.value(QStringLiteral("integration")).toString() == QLatin1String("hue");
        if (behindBridge || d.value(QStringLiteral("address")).toString() == address)
            out << d.value(QStringLiteral("ref")).toString();
    }
    return out;
}

void IotDirectory::command(const QString& ref, const QString& capability, const QJsonValue& value)
{
    if (base_.isEmpty())
        return;
    QNetworkRequest req{QUrl(base_ + QStringLiteral("/api/v1/devices/") + ref
                             + QStringLiteral("/commands"))};
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setTransferTimeout(20000);   // la reponse suit celle de l'appareil
    const QJsonObject body{{QStringLiteral("capability"), capability},
                           {QStringLiteral("value"), value}};
    QNetworkReply* reply = nam_->post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        QString error;
        if (reply->error() != QNetworkReply::NoError) {
            error = QJsonDocument::fromJson(reply->readAll())
                        .object().value(QStringLiteral("error")).toString();
            if (error.isEmpty())
                error = reply->errorString();
        }
        emit commandDone(error);
        refresh();
    });
}

void IotDirectory::attach(QVector<Device>& devices) const
{
    for (Device& d : devices) {
        if (d.ip.isEmpty())
            continue;
        for (const QJsonObject& iot : devices_) {
            if (iot.value(QStringLiteral("address")).toString() != d.ip)
                continue;
            const QString name = iot.value(QStringLiteral("name")).toString();
            const QString room = iot.value(QStringLiteral("room")).toString();
            if (!d.sources.contains(QLatin1String("morfiot")))
                d.sources << QStringLiteral("morfiot");
            d.extra.insert(QStringLiteral("iot_ref"), iot.value(QStringLiteral("ref")));
            d.extra.insert(QStringLiteral("iot_name"), name);
            d.extra.insert(QStringLiteral("iot_room"), room);
            if (d.customName.isEmpty() && !name.isEmpty())
                d.customName = room.isEmpty() ? name : name + QStringLiteral(" (") + room
                                                           + QLatin1Char(')');
            break;
        }
    }
}

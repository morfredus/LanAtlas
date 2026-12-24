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
    timer->start(15000);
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
    byAddress_.clear();
    emit changed();
    refresh();
}

void IotDirectory::refresh()
{
    if (base_.isEmpty() || reading_)
        return;
    reading_ = true;
    QNetworkRequest req{QUrl(base_ + QStringLiteral("/api/v1/devices"))};
    req.setTransferTimeout(5000);
    QNetworkReply* reply = nam_->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        reading_ = false;
        if (reply->error() != QNetworkReply::NoError)
            return;
        QHash<QString, QJsonObject> next;
        const QJsonArray list = QJsonDocument::fromJson(reply->readAll())
                                    .object().value(QStringLiteral("devices")).toArray();
        for (const QJsonValue& v : list) {
            QJsonObject d = v.toObject();
            const QString address = d.value(QStringLiteral("address")).toString();
            // L'etat change sans cesse et n'interesse pas la carte.
            d.remove(QStringLiteral("state"));
            d.remove(QStringLiteral("last_seen"));
            if (!address.isEmpty())
                next.insert(address, d);
        }
        if (next != byAddress_) {
            byAddress_ = next;
            emit changed();
        }
    });
}

void IotDirectory::attach(QVector<Device>& devices) const
{
    for (Device& d : devices) {
        const auto it = byAddress_.constFind(d.ip);
        if (d.ip.isEmpty() || it == byAddress_.constEnd())
            continue;
        const QString name = it->value(QStringLiteral("name")).toString();
        const QString room = it->value(QStringLiteral("room")).toString();
        if (!d.sources.contains(QLatin1String("morfiot")))
            d.sources << QStringLiteral("morfiot");
        d.extra.insert(QStringLiteral("iot_ref"), it->value(QStringLiteral("ref")));
        d.extra.insert(QStringLiteral("iot_name"), name);
        d.extra.insert(QStringLiteral("iot_room"), room);
        if (d.customName.isEmpty() && !name.isEmpty())
            d.customName = room.isEmpty() ? name : name + QStringLiteral(" (") + room
                                                       + QLatin1Char(')');
    }
}

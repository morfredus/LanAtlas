#include "ui/IotPanel.h"

#include <QApplication>
#include <QColorDialog>
#include <QDateTime>
#include <QDesktopServices>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QTabBar>
#include <QTabWidget>
#include <QTableWidget>
#include <QUrl>
#include <QVBoxLayout>

namespace {

QString str(const QJsonObject& o, const char* key)
{
    return o.value(QLatin1String(key)).toString();
}

QString when(double epoch)
{
    return QDateTime::fromSecsSinceEpoch(qint64(epoch)).toString(QStringLiteral("dd/MM HH:mm"));
}

// Etat lisible, commun au tableau et aux blocs de commande.
QString summary(const QJsonObject& device)
{
    if (!device.value(QStringLiteral("reachable")).toBool()) {
        const QString why = str(device, "error");
        return why.isEmpty() ? QStringLiteral("injoignable") : why;
    }
    const QJsonObject s = device.value(QStringLiteral("state")).toObject();
    QStringList out;
    auto number = [&s](const char* key) { return s.value(QLatin1String(key)).toDouble(); };
    auto flag = [&s](const char* key) { return s.value(QLatin1String(key)).toBool(); };
    if (s.contains(QStringLiteral("alarm")) && flag("alarm"))
        out << QStringLiteral("ALARME");
    if (s.contains(QStringLiteral("on")))
        out << (flag("on") ? QStringLiteral("allume") : QStringLiteral("eteint"));
    if (s.contains(QStringLiteral("brightness")) && flag("on"))
        out << QStringLiteral("%1 %").arg(number("brightness"));
    if (s.contains(QStringLiteral("temperature")))
        out << QStringLiteral("%1 °C").arg(number("temperature"));
    if (s.contains(QStringLiteral("humidity")))
        out << QStringLiteral("humidite %1 %").arg(number("humidity"));
    if (s.contains(QStringLiteral("target")))
        out << QStringLiteral("consigne %1 °C").arg(number("target"));
    if (s.contains(QStringLiteral("co_ppm")))
        out << QStringLiteral("CO %1 ppm").arg(number("co_ppm"));
    if (s.contains(QStringLiteral("motion_time")))
        out << QStringLiteral("mouvement le %1").arg(when(number("motion_time")));
    if (s.contains(QStringLiteral("motion_count")))
        out << QStringLiteral("%1 sur 24 h").arg(number("motion_count"));
    if (s.contains(QStringLiteral("battery_percent")))
        out << QStringLiteral("pile %1 %").arg(number("battery_percent"));
    if (flag("battery_low"))
        out << QStringLiteral("pile faible");
    else if (s.contains(QStringLiteral("battery_level")))
        out << QStringLiteral("pile %1/3").arg(number("battery_level"));
    if (flag("fault"))
        out << QStringLiteral("en defaut");
    if (flag("end_of_life"))
        out << QStringLiteral("fin de vie");
    if (s.contains(QStringLiteral("alarm")) && !flag("alarm"))
        out << QStringLiteral("pas d'alarme");
    return out.join(QStringLiteral(" · "));
}

} // namespace

IotPanel::IotPanel(IotDirectory* directory, QWidget* parent)
    : QGroupBox(QStringLiteral("Commandes (morfIoT)"), parent), iot_(directory),
      scroll_(new QScrollArea(this)), message_(new QLabel(this)),
      nam_(new QNetworkAccessManager(this))
{
    auto* lay = new QVBoxLayout(this);
    scroll_->setWidgetResizable(true);
    scroll_->setFrameShape(QFrame::NoFrame);
    message_->setWordWrap(true);
    lay->addWidget(scroll_, 1);
    lay->addWidget(message_);
    auto* admin = new QPushButton(QStringLiteral("Ouvrir morfIoT"), this);
    connect(admin, &QPushButton::clicked, this, [this]() {
        QDesktopServices::openUrl(QUrl(iot_->adminUrl()));
    });
    lay->addWidget(admin);
    setMinimumWidth(280);
    connect(iot_, &IotDirectory::updated, this, [this]() { rebuild(false); });
    connect(iot_, &IotDirectory::commandDone, this, [this](const QString& error) {
        message_->setText(error);
        scroll_->setEnabled(true);
        rebuild(true);
    });
    setVisible(false);
}

void IotPanel::show(const QStringList& refs)
{
    if (refs != refs_) {
        refs_ = refs;
        message_->clear();
        scroll_->setEnabled(true);
        rebuild(true);
    }
    setVisible(!refs_.isEmpty());
}

void IotPanel::rebuild(bool force)
{
    // Ne pas retirer un controle sous la main de l'utilisateur.
    if (!force && QApplication::mouseButtons() != Qt::NoButton)
        return;
    QWidget* focus = QApplication::focusWidget();
    if (!force && focus && isAncestorOf(focus) && qobject_cast<QDoubleSpinBox*>(focus))
        return;
    QJsonArray shown;
    QVector<QJsonObject> list;
    for (const QJsonObject& d : iot_->devices()) {
        if (refs_.contains(str(d, "ref"))) {
            list.push_back(d);
            shown.append(d);
        }
    }
    const QByteArray print = QJsonDocument(shown).toJson(QJsonDocument::Compact);
    if (!force && print == drawn_)
        return;
    drawn_ = print;
    auto* body = new QWidget;
    auto* lay = new QVBoxLayout(body);
    for (const QJsonObject& d : list)
        lay->addWidget(block(d));
    lay->addStretch(1);
    scroll_->setWidget(body);   // detruit l'ancien
}

QWidget* IotPanel::block(const QJsonObject& device)
{
    const QString ref = str(device, "ref");
    const QJsonObject state = device.value(QStringLiteral("state")).toObject();
    const QJsonArray caps = device.value(QStringLiteral("capabilities")).toArray();
    auto has = [&caps](const char* c) { return caps.contains(QLatin1String(c)); };

    auto* box = new QWidget;
    auto* lay = new QVBoxLayout(box);
    lay->setContentsMargins(0, 0, 0, 8);
    const QString room = str(device, "room");
    auto* title = new QLabel(str(device, "name") + (room.isEmpty() ? QString()
                                                    : QStringLiteral(" - ") + room), box);
    QFont bold = title->font();
    bold.setBold(true);
    title->setFont(bold);
    auto* info = new QLabel(summary(device), box);
    info->setWordWrap(true);
    lay->addWidget(title);
    lay->addWidget(info);
    const QString image = str(state, "image");
    if (image.startsWith(QLatin1String("http"))) {
        const double time = state.value(QStringLiteral("image_time")).toDouble();
        lay->addWidget(snapshot(ref, image, time, box));
        if (time > 0)
            lay->addWidget(new QLabel(QStringLiteral("Image du ") + when(time), box));
    }

    auto send = [this, ref](const char* capability, const QJsonValue& value) {
        message_->setText(QStringLiteral("..."));
        scroll_->setEnabled(false);   // une commande a la fois
        iot_->command(ref, QLatin1String(capability), value);
    };

    if (has("switch")) {
        const bool on = state.value(QStringLiteral("on")).toBool();
        auto* b = new QPushButton(on ? QStringLiteral("Eteindre") : QStringLiteral("Allumer"), box);
        b->setMinimumHeight(32);
        connect(b, &QPushButton::clicked, this, [send, on]() { send("switch", !on); });
        lay->addWidget(b);
    }
    auto slider = [&](const char* capability, const QString& label, int min, int max) {
        if (!has(capability))
            return;
        lay->addWidget(new QLabel(label, box));
        auto* s = new QSlider(Qt::Horizontal, box);
        s->setRange(min, max);
        s->setValue(state.value(QLatin1String(capability)).toInt(min));
        // La valeur part au relachement, pas a chaque pixel parcouru.
        s->setTracking(false);
        connect(s, &QSlider::valueChanged, this, [send, capability](int v) { send(capability, v); });
        lay->addWidget(s);
    };
    slider("brightness", QStringLiteral("Luminosite"), 1, 100);
    slider("color_temperature", QStringLiteral("Blanc (K)"), 2000, 6500);
    if (has("color")) {
        auto* b = new QPushButton(QStringLiteral("Couleur..."), box);
        const QJsonObject c = state.value(QStringLiteral("color")).toObject();
        const QColor now = QColor::fromHsv(c.value(QStringLiteral("h")).toInt(),
                                           c.value(QStringLiteral("s")).toInt() * 255 / 100, 255);
        connect(b, &QPushButton::clicked, this, [this, send, now]() {
            const QColor picked = QColorDialog::getColor(now, this);
            if (picked.isValid())
                send("color", QJsonObject{{QStringLiteral("h"), qMax(0, picked.hsvHue())},
                                          {QStringLiteral("s"), picked.hsvSaturation() * 100 / 255}});
        });
        lay->addWidget(b);
    }
    if (has("thermostat")) {
        auto* row = new QHBoxLayout;
        auto* target = new QDoubleSpinBox(box);
        target->setRange(5, 25);
        target->setSingleStep(0.5);
        target->setSuffix(QStringLiteral(" °C"));
        target->setValue(state.value(QStringLiteral("target")).toDouble(19));
        auto* apply = new QPushButton(QStringLiteral("Appliquer"), box);
        auto* plan = new QPushButton(QStringLiteral("Programme"), box);
        connect(apply, &QPushButton::clicked, this,
                [send, target]() { send("thermostat", target->value()); });
        connect(plan, &QPushButton::clicked, this,
                [send]() { send("thermostat", QJsonValue(QJsonValue::Null)); });
        row->addWidget(target);
        row->addWidget(apply);
        row->addWidget(plan);
        lay->addLayout(row);
    }
    return box;
}

// Vignette d'une camera, chargee chez le fournisseur avec l'adresse que donne
// morfIoT, et gardee tant que sa date ne change pas.
QLabel* IotPanel::snapshot(const QString& ref, const QString& url, double time, QWidget* parent)
{
    auto* label = new QLabel(parent);
    label->setObjectName(QStringLiteral("snapshot"));
    label->setAlignment(Qt::AlignCenter);
    const auto cached = images_.value(ref);
    if (cached.first == time && !cached.second.isNull()) {
        label->setPixmap(cached.second);
        return label;
    }
    label->setText(QStringLiteral("Chargement de l'image..."));
    QNetworkRequest req{QUrl(url)};
    req.setTransferTimeout(15000);
    QNetworkReply* reply = nam_->get(req);
    connect(reply, &QNetworkReply::finished, this,
            [this, reply, ref, time, target = QPointer<QLabel>(label)]() {
        reply->deleteLater();
        QPixmap picture;
        if (reply->error() == QNetworkReply::NoError && picture.loadFromData(reply->readAll())) {
            picture = picture.scaledToWidth(230, Qt::SmoothTransformation);
            images_.insert(ref, {time, picture});
            if (target)
                target->setPixmap(picture);
        } else if (target) {
            target->setText(QStringLiteral("Image indisponible"));
        }
    });
    return label;
}

IotPage::IotPage(IotDirectory* directory, QWidget* parent)
    : QWidget(parent), absent_(new QLabel(this)), iot_(directory),
      table_(new QTableWidget(0, 4, this)), panel_(new IotPanel(directory, this))
{
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(8, 8, 8, 8);
    absent_->setWordWrap(true);
    absent_->setText(QStringLiteral(
        "Disponible seulement quand un morfIoT est detecte sur le reseau. "
        "Les objets connectes et leurs commandes apparaitront ici des qu'il repondra."));
    outer->addWidget(absent_);
    auto* lay = new QHBoxLayout();
    outer->addLayout(lay, 1);
    table_->setHorizontalHeaderLabels({QStringLiteral("Piece"), QStringLiteral("Nom"),
                                       QStringLiteral("Systeme"), QStringLiteral("Etat")});
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->verticalHeader()->setVisible(false);
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setStretchLastSection(true);
    lay->addWidget(table_, 3);
    lay->addWidget(panel_, 1);
    connect(table_, &QTableWidget::currentCellChanged, this, [this](int row) {
        if (row < 0 || !table_->item(row, 0))
            return;
        selected_ = table_->item(row, 0)->data(Qt::UserRole).toString();
        panel_->show({selected_});
    });
    connect(iot_, &IotDirectory::updated, this, &IotPage::fill);
}

void IotPage::addTo(QTabWidget* tabs, IotDirectory* directory)
{
    auto* page = new IotPage(directory, tabs);
    // Le titre est un libelle a part : la feuille de style du theme impose la
    // couleur des onglets et ignore QTabBar::setTabTextColor.
    const int index = tabs->addTab(page, QString());
    auto* title = new QLabel(QStringLiteral("Objets connectes"));
    title->setAttribute(Qt::WA_TransparentForMouseEvents);   // le clic reste a l'onglet
    tabs->tabBar()->setTabButton(index, QTabBar::LeftSide, title);
    auto reflect = [tabs, index, page, directory, title]() {
        const bool here = !directory->adminUrl().isEmpty();
        page->absent_->setVisible(!here);
        page->table_->setEnabled(here);
        title->setStyleSheet(here ? QStringLiteral("background: transparent;")
                                  : QStringLiteral("background: transparent; color: #9A9386;"));
        tabs->setTabToolTip(index, here ? QString() : QStringLiteral(
            "Disponible seulement quand un morfIoT est detecte sur le reseau."));
    };
    connect(directory, &IotDirectory::changed, page, reflect);
    reflect();
}

void IotPage::fill()
{
    QVector<QJsonObject> list = iot_->devices();
    std::sort(list.begin(), list.end(), [](const QJsonObject& a, const QJsonObject& b) {
        return std::make_pair(str(a, "room"), str(a, "name"))
             < std::make_pair(str(b, "room"), str(b, "name"));
    });
    table_->blockSignals(true);
    table_->setRowCount(list.size());
    bool found = false;
    for (int row = 0; row < list.size(); ++row) {
        const QJsonObject& d = list[row];
        const QString ref = str(d, "ref");
        const QStringList cells{str(d, "room"), str(d, "name"), str(d, "integration"), summary(d)};
        for (int col = 0; col < cells.size(); ++col) {
            auto* item = new QTableWidgetItem(cells[col]);
            item->setData(Qt::UserRole, ref);
            if (d.value(QStringLiteral("state")).toObject().value(QStringLiteral("alarm")).toBool())
                item->setForeground(QColor(0xf8, 0x71, 0x71));
            table_->setItem(row, col, item);
        }
        if (ref == selected_) {
            table_->setCurrentCell(row, 0);
            found = true;
        }
    }
    table_->blockSignals(false);
    if (!found) {
        selected_.clear();
        panel_->show({});
    }
}

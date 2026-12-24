#include "ui/SettingsDialog.h"

#include "adapters/GatewayAdapter.h"
#include "ui/AdapterPanel.h"

#include <QAbstractItemView>
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QTabWidget>
#include <QVBoxLayout>

SettingsDialog::SettingsDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("Parametres - LanAtlas"));
    resize(820, 640);

    auto* tabs = new QTabWidget(this);

    // Onglet 1 : une section par famille de box ou de repeteur, avec son bouton Tester.
    // Dans une zone defilante : la liste s'allonge a chaque marque ajoutee.
    auto* boxesPage = new QWidget(tabs);
    auto* boxesLay = new QVBoxLayout(boxesPage);
    for (const GatewayAdapter* adapter : gatewayAdapters()) {
        auto* panel = new AdapterPanel(adapter, boxesPage);
        panels_.insert(adapter->id(), panel);
        boxesLay->addWidget(panel);
    }
    boxesLay->addStretch(1);
    auto* boxesScroll = new QScrollArea(tabs);
    boxesScroll->setWidgetResizable(true);
    boxesScroll->setFrameShape(QFrame::NoFrame);
    boxesScroll->setWidget(boxesPage);
    tabs->addTab(boxesScroll, QStringLiteral("Box et repeteurs"));

    // Onglet 2 : parametres du scan.
    pingTimeout_ = new QSpinBox(this);
    pingTimeout_->setRange(50, 3000);
    tcpTimeout_ = new QSpinBox(this);
    tcpTimeout_->setRange(50, 3000);
    parallel_ = new QSpinBox(this);
    parallel_->setRange(4, 256);
    deep_ = new QCheckBox(QStringLiteral("Scan de ports etendu"), this);
    autoRescan_ = new QCheckBox(QStringLiteral("Rescan automatique"), this);
    autoMinutes_ = new QSpinBox(this);
    autoMinutes_->setRange(1, 1440);
    autoMinutes_->setSuffix(QStringLiteral(" min"));
    autoMinutes_->setMaximumWidth(160);
    autoMinutes_->setToolTip(QStringLiteral("Periode entre deux rescans (1 min a 24 h)."));
    // La periode n'a de sens que si le rescan automatique est coche.
    connect(autoRescan_, &QCheckBox::toggled, autoMinutes_, &QWidget::setEnabled);
    auto* scanPage = new QWidget(tabs);
    auto* scanForm = new QFormLayout(scanPage);
    for (QSpinBox* sp : {pingTimeout_, tcpTimeout_, parallel_})
        sp->setMaximumWidth(160);
    scanForm->addRow(QStringLiteral("Timeout ping (ms)"), pingTimeout_);
    scanForm->addRow(QStringLiteral("Timeout TCP (ms)"), tcpTimeout_);
    scanForm->addRow(QStringLiteral("Pings paralleles"), parallel_);
    scanForm->addRow(deep_);
    scanForm->addRow(autoRescan_);
    scanForm->addRow(QStringLiteral("Rescan toutes les"), autoMinutes_);
    tabs->addTab(scanPage, QStringLiteral("Scan"));

    // Onglet General : comportement de l'application.
    scanOnStartup_ = new QCheckBox(QStringLiteral("Lancer un scan a l'ouverture"), this);
    updatesOnStartup_ = new QCheckBox(
        QStringLiteral("Chercher une nouvelle version a l'ouverture"), this);
    webLookup_ = new QCheckBox(
        QStringLiteral("Interroger les bases web apres un scan (fabricants OUI, adresse WAN)"), this);
    beacon_ = new QCheckBox(
        QStringLiteral("S'annoncer sur le reseau (morfBeacon) - pris en compte au prochain demarrage"),
        this);
    auto* generalPage = new QWidget(tabs);
    auto* generalLay = new QVBoxLayout(generalPage);
    generalLay->addWidget(scanOnStartup_);
    generalLay->addWidget(updatesOnStartup_);
    generalLay->addWidget(webLookup_);
    generalLay->addWidget(beacon_);
    generalLay->addStretch(1);
    tabs->insertTab(0, generalPage, QStringLiteral("General"));
    tabs->setCurrentIndex(1);   // l'onglet des box reste celui qui s'ouvre


    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* box = new QVBoxLayout(this);
    box->addWidget(tabs, 1);
    box->addWidget(buttons);
}

AppSettings SettingsDialog::values() const
{
    AppSettings s;
    for (auto it = panels_.constBegin(); it != panels_.constEnd(); ++it)
        s.adapters.insert(it.key(), it.value()->creds());
    s.pingTimeoutMs = pingTimeout_->value();
    s.tcpTimeoutMs = tcpTimeout_->value();
    s.maxParallelPings = parallel_->value();
    s.deepPortScan = deep_->isChecked();
    s.autoRescan = autoRescan_->isChecked();
    s.autoRescanMinutes = autoMinutes_->value();
    s.scanOnStartup = scanOnStartup_->isChecked();
    s.checkUpdatesOnStartup = updatesOnStartup_->isChecked();
    s.webLookup = webLookup_->isChecked();
    s.announceBeacon = beacon_->isChecked();
    return s;
}

void SettingsDialog::setValues(const AppSettings& s)
{
    for (auto it = panels_.constBegin(); it != panels_.constEnd(); ++it)
        it.value()->setCreds(s.adapters.value(it.key()));
    pingTimeout_->setValue(s.pingTimeoutMs);
    tcpTimeout_->setValue(s.tcpTimeoutMs);
    parallel_->setValue(s.maxParallelPings);
    deep_->setChecked(s.deepPortScan);
    autoRescan_->setChecked(s.autoRescan);
    autoMinutes_->setValue(s.autoRescanMinutes);
    autoMinutes_->setEnabled(s.autoRescan);
    scanOnStartup_->setChecked(s.scanOnStartup);
    updatesOnStartup_->setChecked(s.checkUpdatesOnStartup);
    webLookup_->setChecked(s.webLookup);
    beacon_->setChecked(s.announceBeacon);
}

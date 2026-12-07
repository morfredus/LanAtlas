#include "ui/SettingsDialog.h"

#include "adapters/GatewayAdapter.h"
#include "ui/AdapterPanel.h"

#include <QAbstractItemView>
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QScrollArea>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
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

    // Onglet 3 : local keys Tuya par appareil. Elles ne sont pas sur le LAN (elles
    // viennent du cloud Tuya via tinytuya) ; rangees dans les reglages, jamais dans le git.
    auto* tuyaPage = new QWidget(tabs);
    auto* tuyaLay = new QVBoxLayout(tuyaPage);
    auto* tuyaHint = new QLabel(
        QStringLiteral("Une ligne par appareil : identifiant (gwId, visible dans le "
                       "dossier) et local key (16 caracteres). Modifiable a tout moment."),
        tuyaPage);
    tuyaHint->setWordWrap(true);
    tuyaLay->addWidget(tuyaHint);
    tuyaKeys_ = new QTableWidget(0, 2, tuyaPage);
    tuyaKeys_->setHorizontalHeaderLabels(
        {QStringLiteral("Identifiant appareil"), QStringLiteral("Local key")});
    tuyaKeys_->horizontalHeader()->setStretchLastSection(true);
    tuyaKeys_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Interactive);
    tuyaKeys_->setColumnWidth(0, 320);
    tuyaKeys_->verticalHeader()->setVisible(false);
    tuyaKeys_->setSelectionBehavior(QAbstractItemView::SelectRows);
    tuyaKeys_->setSelectionMode(QAbstractItemView::SingleSelection);
    tuyaLay->addWidget(tuyaKeys_, 1);
    auto* tuyaBtns = new QHBoxLayout();
    auto* addBtn = new QPushButton(QStringLiteral("Ajouter"), tuyaPage);
    auto* rmBtn = new QPushButton(QStringLiteral("Retirer"), tuyaPage);
    connect(addBtn, &QPushButton::clicked, this, &SettingsDialog::addTuyaRow);
    connect(rmBtn, &QPushButton::clicked, this, &SettingsDialog::removeTuyaRow);
    tuyaBtns->addWidget(addBtn);
    tuyaBtns->addWidget(rmBtn);
    tuyaBtns->addStretch(1);
    tuyaLay->addLayout(tuyaBtns);
    tabs->addTab(tuyaPage, QStringLiteral("Pilotage Tuya"));
    tabs_ = tabs;
    loadTuyaKeys();

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    // Persister les cles Tuya avant la fermeture (elles ont leur propre stockage,
    // independant du reste des reglages).
    connect(buttons, &QDialogButtonBox::accepted, this, &SettingsDialog::persistTuyaKeys);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* box = new QVBoxLayout(this);
    box->addWidget(tabs, 1);
    box->addWidget(buttons);
}

void SettingsDialog::loadTuyaKeys()
{
    QSettings s = AppSettings::store();
    s.beginGroup(QStringLiteral("tuya/keys"));
    const QStringList ids = s.childKeys();
    s.endGroup();
    for (const QString& id : ids) {
        const int r = tuyaKeys_->rowCount();
        tuyaKeys_->insertRow(r);
        tuyaKeys_->setItem(r, 0, new QTableWidgetItem(id));
        tuyaKeys_->setItem(r, 1, new QTableWidgetItem(AppSettings::tuyaLocalKey(id)));
    }
}

void SettingsDialog::addTuyaRow()
{
    const int r = tuyaKeys_->rowCount();
    tuyaKeys_->insertRow(r);
    tuyaKeys_->setItem(r, 0, new QTableWidgetItem());
    tuyaKeys_->setItem(r, 1, new QTableWidgetItem());
    tuyaKeys_->editItem(tuyaKeys_->item(r, 0));
    tuyaKeys_->selectRow(r);
}

void SettingsDialog::removeTuyaRow()
{
    const int r = tuyaKeys_->currentRow();
    if (r >= 0)
        tuyaKeys_->removeRow(r);
}

void SettingsDialog::persistTuyaKeys()
{
    // Repartir a zero puis reecrire : gere aussi les suppressions de lignes.
    QSettings s = AppSettings::store();
    s.beginGroup(QStringLiteral("tuya/keys"));
    s.remove(QString());
    s.endGroup();
    for (int r = 0; r < tuyaKeys_->rowCount(); ++r) {
        const QString id = tuyaKeys_->item(r, 0) ? tuyaKeys_->item(r, 0)->text().trimmed() : QString();
        const QString key = tuyaKeys_->item(r, 1) ? tuyaKeys_->item(r, 1)->text().trimmed() : QString();
        if (!id.isEmpty() && !key.isEmpty())
            AppSettings::setTuyaLocalKey(id, key);
    }
}

void SettingsDialog::focusTuyaDevice(const QString& deviceId, const QString& label)
{
    Q_UNUSED(label);
    if (deviceId.isEmpty())
        return;
    tabs_->setCurrentWidget(tuyaKeys_->parentWidget());   // aller droit a l'onglet Tuya
    for (int r = 0; r < tuyaKeys_->rowCount(); ++r) {
        if (tuyaKeys_->item(r, 0) && tuyaKeys_->item(r, 0)->text().trimmed() == deviceId) {
            tuyaKeys_->selectRow(r);
            tuyaKeys_->scrollToItem(tuyaKeys_->item(r, 0));
            return;
        }
    }
    // Absent : creer une ligne pre-remplie avec l'identifiant, prete pour la cle.
    const int r = tuyaKeys_->rowCount();
    tuyaKeys_->insertRow(r);
    tuyaKeys_->setItem(r, 0, new QTableWidgetItem(deviceId));
    tuyaKeys_->setItem(r, 1, new QTableWidgetItem());
    tuyaKeys_->selectRow(r);
    tuyaKeys_->editItem(tuyaKeys_->item(r, 1));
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

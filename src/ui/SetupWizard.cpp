#include "ui/SetupWizard.h"

#include "adapters/GatewayAdapter.h"
#include "scan/LanContext.h"
#include "ui/AdapterPanel.h"

#include <QApplication>
#include <QDialogButtonBox>
#include <QGroupBox>
#include <QLabel>
#include <QScrollArea>
#include <QVBoxLayout>

static const char* kDoneKey = "ui/setupDone";

bool SetupWizard::shouldRunAutomatically(const AppSettings& s)
{
    if (AppSettings::store().value(kDoneKey, false).toBool())
        return false;
    for (const GatewayAdapter* a : gatewayAdapters()) {
        if (a->hasSecret(s.adapters.value(a->id())))
            return false;
    }
    return true;
}

void SetupWizard::markDone()
{
    AppSettings::store().setValue(kDoneKey, true);
}

SetupWizard::SetupWizard(const AppSettings& current, QWidget* parent)
    : QDialog(parent), base_(current)
{
    setWindowTitle(QStringLiteral("Assistant de configuration - LanAtlas"));
    resize(780, 640);

    // Detection : la passerelle reelle et son empreinte (une courte sonde HTTP).
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const LanContext lan = detectLanContext();
    Inventory scratch;
    const QString gw = lan.gateway.isNull() ? QString() : lan.gateway.toString();
    const AdapterContext ctx = buildAdapterContext(gw, scratch);
    QApplication::restoreOverrideCursor();

    auto* intro = new QLabel(this);
    intro->setWordWrap(true);
    intro->setText(
        gw.isEmpty()
            ? QStringLiteral("Aucune passerelle detectee : verifier la connexion au reseau.")
            : QStringLiteral("Passerelle detectee : <b>%1</b>.<br>Saisir les identifiants de "
                             "la box et des repeteurs, puis verifier avec <b>Tester</b>. "
                             "Tout peut etre ajoute plus tard dans les Parametres.")
                  .arg(gw));

    auto* content = new QWidget(this);
    auto* lay = new QVBoxLayout(content);
    QVector<AdapterPanel*> others;
    // Rien de reconnu (box inconnue, page muette) : tout afficher plutot qu'un assistant vide.
    bool anyDetected = false;
    for (const GatewayAdapter* adapter : gatewayAdapters())
        anyDetected = anyDetected || adapter->applies(ctx, scratch);
    for (const GatewayAdapter* adapter : gatewayAdapters()) {
        auto* panel = new AdapterPanel(adapter, content);
        panel->setCreds(current.adapters.value(adapter->id()));
        panels_.insert(adapter->id(), panel);
        if (!anyDetected) {
            lay->addWidget(panel);
        } else if (adapter->applies(ctx, scratch)) {
            panel->setTitle(adapter->label() + QStringLiteral("  (detecte sur ce reseau)"));
            lay->addWidget(panel);
        } else {
            others.append(panel);
        }
    }
    if (!others.isEmpty()) {
        // Les familles non detectees (ex. un mesh derriere la box, vu seulement apres un
        // premier scan) restent accessibles sous une case a cocher.
        auto* more = new QGroupBox(QStringLiteral("Autres materiels"), content);
        more->setCheckable(true);
        more->setChecked(false);
        auto* moreLay = new QVBoxLayout(more);
        for (AdapterPanel* p : others)
            moreLay->addWidget(p);
        // Replie par defaut : une case decochee grise seulement : masquer le contenu.
        auto fold = [others](bool on) {
            for (AdapterPanel* p : others)
                p->setVisible(on);
        };
        connect(more, &QGroupBox::toggled, this, fold);
        fold(false);
        lay->addWidget(more);
    }
    lay->addStretch(1);

    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setWidget(content);

    auto* buttons = new QDialogButtonBox(this);
    buttons->addButton(QStringLiteral("Terminer"), QDialogButtonBox::AcceptRole);
    buttons->addButton(QStringLiteral("Passer"), QDialogButtonBox::RejectRole);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* root = new QVBoxLayout(this);
    root->addWidget(intro);
    root->addWidget(scroll, 1);
    root->addWidget(buttons);
}

AppSettings SetupWizard::values() const
{
    AppSettings s = base_;
    for (auto it = panels_.constBegin(); it != panels_.constEnd(); ++it)
        s.adapters.insert(it.key(), it.value()->creds());
    return s;
}

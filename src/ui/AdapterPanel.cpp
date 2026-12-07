#include "ui/AdapterPanel.h"

#include "adapters/AdapterTest.h"
#include "scan/LanContext.h"

#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QThread>

#include <memory>

AdapterPanel::AdapterPanel(const GatewayAdapter* adapter, QWidget* parent)
    : QGroupBox(adapter->label(), parent), adapter_(adapter)
{
    auto* form = new QFormLayout(this);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    if (!adapter->help().isEmpty()) {
        auto* help = new QLabel(adapter->help(), this);
        help->setWordWrap(true);
        form->addRow(help);
    }
    for (const CredentialField& f : adapter->fields()) {
        auto* edit = new QLineEdit(this);
        edit->setPlaceholderText(f.placeholder);
        if (f.secret)
            edit->setEchoMode(QLineEdit::Password);
        edit->setMinimumWidth(280);
        edits_.insert(f.key, edit);
        form->addRow(f.label, edit);
    }
    // Une seule rangee : [Autoriser] [Tester] message. Le message prend la place restante.
    auto* row = new QHBoxLayout();
    if (adapter->canAuthorize()) {
        authBtn_ = new QPushButton(QStringLiteral("Autoriser sur la box"), this);
        row->addWidget(authBtn_);
        connect(authBtn_, &QPushButton::clicked, this, &AdapterPanel::runAuthorize);
    }
    testBtn_ = new QPushButton(QStringLiteral("Tester"), this);
    result_ = new QLabel(this);
    result_->setWordWrap(true);
    row->addWidget(testBtn_);
    row->addWidget(result_, 1);
    form->addRow(row);
    connect(testBtn_, &QPushButton::clicked, this, &AdapterPanel::runTest);
}

Creds AdapterPanel::creds() const
{
    Creds c;
    for (auto it = edits_.constBegin(); it != edits_.constEnd(); ++it) {
        // Un mot de passe ne se "trim" pas (une espace peut en faire partie).
        const bool secret = it.value()->echoMode() == QLineEdit::Password;
        c.insert(it.key(), secret ? it.value()->text() : it.value()->text().trimmed());
    }
    return c;
}

void AdapterPanel::setCreds(const Creds& creds)
{
    for (const CredentialField& f : adapter_->fields()) {
        if (QLineEdit* edit = edits_.value(f.key))
            edit->setText(creds.value(f.key, f.defaultValue));
    }
}

void AdapterPanel::runTest()
{
    testBtn_->setEnabled(false);
    result_->setText(QStringLiteral("Test en cours..."));
    // Le test fait du reseau bloquant : thread dedie, resultat relu a la fin. Le
    // QPointer evite de toucher un panneau ferme entre-temps.
    auto res = std::make_shared<AdapterTestResult>();
    const GatewayAdapter* adapter = adapter_;
    const Creds c = creds();
    QThread* t = QThread::create([res, adapter, c]() { *res = testAdapter(*adapter, c); });
    QPointer<AdapterPanel> self(this);
    connect(t, &QThread::finished, this, [self, res]() {
        if (!self)
            return;
        self->testBtn_->setEnabled(true);
        self->result_->setText((res->ok ? QStringLiteral("OK : ") : QStringLiteral("Echec : "))
                               + res->message);
    });
    connect(t, &QThread::finished, t, &QObject::deleteLater);
    t->start();
}

void AdapterPanel::runAuthorize()
{
    authBtn_->setEnabled(false);
    testBtn_->setEnabled(false);
    result_->setText(QStringLiteral("Demande en cours..."));
    // Meme principe que le test : thread dedie (la box attend un appui physique), et les
    // consignes sont renvoyees au thread de l'interface par un appel en file.
    auto res = std::make_shared<AuthorizeResult>();
    const GatewayAdapter* adapter = adapter_;
    const Creds c = creds();
    QPointer<AdapterPanel> self(this);
    QThread* t = QThread::create([res, adapter, c, self]() {
        const LanContext lan = detectLanContext();
        Inventory scratch;
        const AdapterContext ctx = buildAdapterContext(
            lan.gateway.isNull() ? QString() : lan.gateway.toString(), scratch);
        *res = adapter->authorize(c, ctx, [self](const QString& line) {
            if (self)
                QMetaObject::invokeMethod(self.data(), [self, line]() {
                    if (self)
                        self->result_->setText(line);
                }, Qt::QueuedConnection);
        });
    });
    connect(t, &QThread::finished, this, [self, res]() {
        if (!self)
            return;
        self->authBtn_->setEnabled(true);
        self->testBtn_->setEnabled(true);
        if (res->ok) {
            if (QLineEdit* e = self->edits_.value(res->key))
                e->setText(res->value);
        }
        self->result_->setText((res->ok ? QString() : QStringLiteral("Echec : ")) + res->message);
    });
    connect(t, &QThread::finished, t, &QObject::deleteLater);
    t->start();
}

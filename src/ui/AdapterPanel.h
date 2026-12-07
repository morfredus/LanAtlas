#pragma once

#include "adapters/GatewayAdapter.h"

#include <QGroupBox>
#include <QMap>

class QLabel;
class QLineEdit;
class QPushButton;

// Formulaire d'une famille de box ou de repeteur, construit d'apres les champs que
// l'adaptateur declare, avec un bouton pour verifier les identifiants sans lancer de
// scan. Partage par le dialogue de reglages et l'assistant de premier lancement.
class AdapterPanel : public QGroupBox {
    Q_OBJECT
public:
    explicit AdapterPanel(const GatewayAdapter* adapter, QWidget* parent = nullptr);

    const GatewayAdapter* adapter() const { return adapter_; }
    Creds creds() const;
    void setCreds(const Creds& creds);

private slots:
    void runTest();
    void runAuthorize();

private:
    const GatewayAdapter* adapter_;
    QMap<QString, QLineEdit*> edits_;
    QPushButton* testBtn_ = nullptr;
    QPushButton* authBtn_ = nullptr;
    QLabel* result_ = nullptr;
};

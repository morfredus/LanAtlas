#pragma once

#include "AppSettings.h"

#include <QDialog>
#include <QMap>

class AdapterPanel;

// Assistant de premier lancement : detecte la passerelle, met en avant les familles de
// materiel reconnues sur le reseau, demande leurs identifiants et les fait tester
// avant d'enregistrer. Les autres familles restent disponibles, repliees.
class SetupWizard : public QDialog {
    Q_OBJECT
public:
    explicit SetupWizard(const AppSettings& current, QWidget* parent = nullptr);
    AppSettings values() const;   // reglages courants + identifiants saisis

    // Faut-il le proposer automatiquement ? Oui tant qu'il n'a jamais ete traite et
    // qu'aucun mot de passe n'est enregistre (un utilisateur migre n'est pas derange).
    static bool shouldRunAutomatically(const AppSettings& s);
    static void markDone();

private:
    AppSettings base_;
    QMap<QString, AdapterPanel*> panels_;
};

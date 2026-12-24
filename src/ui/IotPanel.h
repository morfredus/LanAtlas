#pragma once

#include "scan/IotDirectory.h"

#include <QGroupBox>
#include <QJsonObject>
#include <QStringList>
#include <QWidget>

class QLabel;
class QTabWidget;
class QScrollArea;
class QTableWidget;

// Fenetre de commande : un bloc par equipement demande, avec les seules
// commandes que morfIoT lui reconnait. Se masque quand il n'y a rien a montrer.
class IotPanel : public QGroupBox {
    Q_OBJECT
public:
    explicit IotPanel(IotDirectory* directory, QWidget* parent = nullptr);
    void show(const QStringList& refs);

private:
    void rebuild(bool force);
    QWidget* block(const QJsonObject& device);

    IotDirectory* iot_;
    QScrollArea* scroll_;
    QLabel* message_;
    QStringList refs_;
    QByteArray drawn_;   // ce qui est affiche, pour ne pas reconstruire sans raison
};

// Onglet "Objets connectes" : tout ce que morfIoT publie, et la fenetre de
// commande de la ligne choisie.
class IotPage : public QWidget {
    Q_OBJECT
public:
    explicit IotPage(IotDirectory* directory, QWidget* parent = nullptr);

    // Ajoute l'onglet : toujours present et selectionnable, grise avec une
    // explication tant qu'aucun morfIoT ne repond.
    static void addTo(QTabWidget* tabs, IotDirectory* directory);

private:
    void fill();

    QLabel* absent_;
    IotDirectory* iot_;
    QTableWidget* table_;
    IotPanel* panel_;
    QString selected_;
};

#pragma once

#include "AppSettings.h"
#include <QDialog>
#include <QMap>

class AdapterPanel;
class QLineEdit;
class QSpinBox;
class QCheckBox;
class QTableWidget;
class QTabWidget;

class SettingsDialog : public QDialog {
    Q_OBJECT
public:
    explicit SettingsDialog(QWidget* parent = nullptr);
    AppSettings values() const;
    void setValues(const AppSettings& s);

    // Pre-selectionne (ou ajoute) une ligne pour cet appareil, afin d'aller droit
    // a la saisie de sa cle a l'ouverture des reglages depuis le panneau Piloter.
    void focusTuyaDevice(const QString& deviceId, const QString& label);

private slots:
    void addTuyaRow();
    void removeTuyaRow();
    void persistTuyaKeys();

private:
    void loadTuyaKeys();

    QMap<QString, AdapterPanel*> panels_;   // identifiant d'adaptateur -> panneau
    QSpinBox* pingTimeout_ = nullptr;
    QSpinBox* tcpTimeout_ = nullptr;
    QSpinBox* parallel_ = nullptr;
    QCheckBox* deep_ = nullptr;
    QCheckBox* autoRescan_ = nullptr;
    QSpinBox* autoMinutes_ = nullptr;
    QCheckBox* scanOnStartup_ = nullptr;
    QCheckBox* updatesOnStartup_ = nullptr;
    QCheckBox* webLookup_ = nullptr;
    QCheckBox* beacon_ = nullptr;
    QTabWidget* tabs_ = nullptr;
    QTableWidget* tuyaKeys_ = nullptr;   // identifiant appareil -> local key
};

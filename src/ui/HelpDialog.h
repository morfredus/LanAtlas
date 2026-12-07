#pragma once

#include <QDialog>

class QListWidget;
class QTextBrowser;

// Aide integree : un document HTML (ressource) avec captures d'ecran, un sommaire a gauche.
class HelpDialog : public QDialog {
    Q_OBJECT
public:
    explicit HelpDialog(QWidget* parent = nullptr);

private:
    QListWidget* toc_ = nullptr;
    QTextBrowser* view_ = nullptr;
};

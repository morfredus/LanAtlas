#pragma once

#include <QString>

// Genere les captures d'ecran de l'aide (resources/help/img) a partir de donnees fictives,
// avec des reglages isoles : LanAtlas --capture-help <dossier>. Lancer avec
// QT_QPA_PLATFORM=offscreen pour ne rien afficher. Renvoie 0 si tout est ecrit.
int captureHelpImages(const QString& outDir);

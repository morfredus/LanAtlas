#pragma once

#include "core/Device.h"

#include <QByteArray>
#include <QMap>
#include <QString>
#include <QVector>

// Parties pures de l'adaptateur AVM FRITZ! (QtCore seulement, testables sans reseau).

using FritzFields = QMap<QString, QString>;

// Reponse SOAP TR-064 : toutes les feuilles <NewXxx>texte</NewXxx>, a plat (nom -> texte).
// Une faute UPnP (<errorCode>) est rendue sous "errorCode" / "errorDescription".
FritzFields fritzSoapValues(const QByteArray& xml);

// Liste d'hotes (fichier pointe par X_AVM-DE_GetHostListPath) : un jeu de champs par <Item>.
QVector<FritzFields> fritzHostListItems(const QByteArray& xml);

// Un <Item> de la liste d'hotes, ou une reponse GetGenericHostEntry (champs prefixes "New").
Device fritzItemToDevice(const FritzFields& fields);

// Authentification HTTP Digest (RFC 2617, MD5, qop=auth) : TR-064 l'exige.
struct FritzDigestChallenge {
    QString realm, nonce, opaque, qop;
    bool valid() const { return !realm.isEmpty() && !nonce.isEmpty(); }
};
FritzDigestChallenge fritzParseChallenge(const QByteArray& wwwAuthenticate);
QByteArray fritzDigestHeader(const FritzDigestChallenge& c, const QString& user,
                             const QString& password, const QString& method, const QString& uri,
                             const QString& cnonce, int nc);

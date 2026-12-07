#include "AppSettings.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QStandardPaths>

namespace {
const auto kOrg = QStringLiteral("morfredus");
const auto kApp = QStringLiteral("LanAtlas");

// Fichier de reglages, range dans le MEME dossier que l'etat de session
// (session.json, labels.json) : un seul dossier par appli, a l'emplacement
// standard du systeme.
//   Windows : C:\Users\<user>\AppData\Roaming\morfredus\LanAtlas\settings.ini
//   Linux   : ~/.local/share/morfredus/LanAtlas/settings.ini
QString settingsFilePath()
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dir.isEmpty())
        dir = QCoreApplication::applicationDirPath();
    QDir().mkpath(dir);
    return dir + QStringLiteral("/settings.ini");
}

// Migration unique vers ce fichier depuis les anciens emplacements : le format
// natif (registre Windows / ancien .conf Linux) et l'INI intermediaire par
// portee utilisateur. Recopie les cles existantes (local key Tuya, mots de passe
// Livebox/Deco...), puis efface les anciens stockages : aucun secret en double.
bool ensureMigrated()
{
    QSettings target(settingsFilePath(), QSettings::IniFormat);
    if (!target.allKeys().isEmpty())
        return true;   // deja migre

    QSettings interIni(QSettings::IniFormat, QSettings::UserScope, kOrg, kApp);
    QSettings native(QSettings::NativeFormat, QSettings::UserScope, kOrg, kApp);
    QSettings* src = nullptr;
    if (!interIni.allKeys().isEmpty())
        src = &interIni;
    else if (!native.allKeys().isEmpty())
        src = &native;

    if (src) {
        for (const QString& k : src->allKeys())
            target.setValue(k, src->value(k));
        target.sync();
    }

    // Nettoyer les anciens emplacements (registre + INI intermediaire).
    const QString interFile = interIni.fileName();
    interIni.clear();
    interIni.sync();
    native.clear();
    native.sync();
    QFile::remove(interFile);   // supprimer le fichier INI intermediaire devenu vide
    return true;
}
} // namespace

// Le fichier contient des secrets en clair (local keys Tuya, mots de passe Livebox
// et Deco) : le reserver a son proprietaire. Choix assume : pas de trousseau systeme
// (dependance lourde, differente par OS) ; les droits 0600 suffisent sur une machine
// mono-utilisateur. Sous Windows, le profil utilisateur protege deja le dossier.
static void restrictSettingsFile()
{
#ifndef Q_OS_WIN
    QFile::setPermissions(settingsFilePath(), QFileDevice::ReadOwner | QFileDevice::WriteOwner);
#endif
}

QSettings AppSettings::store()
{
    // Une seule fois par processus : recuperer les anciens reglages si besoin.
    static const bool migrated = ensureMigrated();
    Q_UNUSED(migrated);
    // QSettings ne cree le fichier qu'a l'ecriture : le creer vide d'abord pour
    // pouvoir lui poser ses droits avant que des secrets y soient ecrits.
    if (!QFile::exists(settingsFilePath())) {
        QFile f(settingsFilePath());
        // open() est [[nodiscard]] : un echec est signale plutot qu'ignore en silence.
        if (!f.open(QIODevice::WriteOnly | QIODevice::Append))
            qWarning("AppSettings : creation du fichier de reglages impossible : %s",
                     qPrintable(f.errorString()));
    }
    restrictSettingsFile();
    return QSettings(settingsFilePath(), QSettings::IniFormat);
}

AppSettings AppSettings::load()
{
    QSettings s = store();
    AppSettings a;
    s.beginGroup(QStringLiteral("adapters"));
    for (const QString& id : s.childGroups()) {
        s.beginGroup(id);
        for (const QString& k : s.childKeys())
            a.adapters[id].insert(k, s.value(k).toString());
        s.endGroup();
    }
    s.endGroup();
    // Migration des anciens champs fixes (avant 0.10.0). Le "192.168.1.1" qui etait
    // le defaut est abandonne : la passerelle detectee prend le relais.
    if (!a.adapters.contains(QStringLiteral("livebox")) && s.contains("livebox/password")) {
        Creds c;
        const QString host = s.value("livebox/host").toString();
        if (host != QLatin1String("192.168.1.1"))
            c.insert(QStringLiteral("host"), host);
        c.insert(QStringLiteral("user"), s.value("livebox/user", "admin").toString());
        c.insert(QStringLiteral("password"), s.value("livebox/password").toString());
        a.adapters.insert(QStringLiteral("livebox"), c);
    }
    if (!a.adapters.contains(QStringLiteral("deco")) && s.contains("deco/password")) {
        Creds c;
        c.insert(QStringLiteral("host"), s.value("deco/host").toString());
        c.insert(QStringLiteral("password"), s.value("deco/password").toString());
        a.adapters.insert(QStringLiteral("deco"), c);
    }
    a.pingTimeoutMs = s.value("scan/pingTimeoutMs", a.pingTimeoutMs).toInt();
    a.tcpTimeoutMs = s.value("scan/tcpTimeoutMs", a.tcpTimeoutMs).toInt();
    a.maxParallelPings = s.value("scan/maxParallelPings", a.maxParallelPings).toInt();
    a.deepPortScan = s.value("scan/deepPortScan", true).toBool();
    a.autoRescan = s.value("scan/autoRescan", a.autoRescan).toBool();
    a.autoRescanMinutes = qBound(1, s.value("scan/autoRescanMinutes", a.autoRescanMinutes).toInt(), 1440);
    a.scanOnStartup = s.value("general/scanOnStartup", a.scanOnStartup).toBool();
    a.checkUpdatesOnStartup = s.value("general/checkUpdatesOnStartup", a.checkUpdatesOnStartup).toBool();
    a.webLookup = s.value("general/webLookup", a.webLookup).toBool();
    a.announceBeacon = s.value("general/announceBeacon", a.announceBeacon).toBool();
    return a;
}

void AppSettings::save() const
{
    QSettings s = store();
    // Reecriture complete du groupe (gere les champs retires) ; les anciennes cles
    // sont effacees pour ne laisser aucun mot de passe en double.
    s.remove(QStringLiteral("adapters"));
    for (auto ad = adapters.constBegin(); ad != adapters.constEnd(); ++ad)
        for (auto it = ad.value().constBegin(); it != ad.value().constEnd(); ++it)
            s.setValue(QStringLiteral("adapters/%1/%2").arg(ad.key(), it.key()), it.value());
    s.remove(QStringLiteral("livebox"));
    s.remove(QStringLiteral("deco"));
    s.setValue("scan/pingTimeoutMs", pingTimeoutMs);
    s.setValue("scan/tcpTimeoutMs", tcpTimeoutMs);
    s.setValue("scan/maxParallelPings", maxParallelPings);
    s.setValue("scan/deepPortScan", deepPortScan);
    s.setValue("scan/autoRescan", autoRescan);
    s.setValue("scan/autoRescanMinutes", autoRescanMinutes);
    s.setValue("general/scanOnStartup", scanOnStartup);
    s.setValue("general/checkUpdatesOnStartup", checkUpdatesOnStartup);
    s.setValue("general/webLookup", webLookup);
    s.setValue("general/announceBeacon", announceBeacon);
}

QString AppSettings::tuyaLocalKey(const QString& deviceId)
{
    if (deviceId.isEmpty())
        return {};
    QSettings s = store();
    return s.value(QStringLiteral("tuya/keys/") + deviceId).toString();
}

void AppSettings::setTuyaLocalKey(const QString& deviceId, const QString& key)
{
    if (deviceId.isEmpty())
        return;
    QSettings s = store();
    const QString path = QStringLiteral("tuya/keys/") + deviceId;
    if (key.isEmpty())
        s.remove(path);
    else
        s.setValue(path, key);
}

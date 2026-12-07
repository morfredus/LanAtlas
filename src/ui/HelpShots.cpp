#include "ui/HelpShots.h"

#include "AppSettings.h"
#include "core/Inventory.h"
#include "ui/HelpDialog.h"
#include "ui/MainWindow.h"
#include "ui/SettingsDialog.h"
#include "ui/SetupWizard.h"

#include <QApplication>
#include <QDir>
#include <QMetaObject>
#include <QStandardPaths>
#include <QTabWidget>
#include <QWidget>

namespace {

Device dev(const QString& ip, const QString& mac, const QString& name, const QString& vendor,
           const QString& cat, const QString& conn, const QString& band, const QString& parent,
           bool online = true)
{
    Device d;
    d.ip = ip;
    d.mac = mac;
    d.hostname = name;
    d.vendor = vendor;
    d.category = cat;
    d.connection = conn;
    d.band = band;
    d.parentId = parent;
    d.online = online;
    d.presence = online ? Device::Presence::Connected : Device::Presence::Historical;
    d.infrastructure = cat == QLatin1String("box") || cat == QLatin1String("mesh_node");
    // "icmp" : une preuve de presence reelle pour classifyPresence().
    d.sources << QStringLiteral("demo");
    if (online)
        d.sources << QStringLiteral("icmp");
    d.lastSeen = QDateTime::currentDateTime();
    return d;
}

// Reseau fictif : adresses privees d'exemple, noms inventes.
void fillDemo(Inventory& inv)
{
    const QString box = QStringLiteral("AA:00:00:00:00:01");
    const QString n1 = QStringLiteral("AA:00:00:00:00:02");
    const QString n2 = QStringLiteral("AA:00:00:00:00:03");
    QVector<Device> v;
    Device b = dev("192.168.1.1", box, "box", "Orange", "box", "", "", "");
    b.model = "Livebox";
    v << b;
    Device a = dev("192.168.1.2", n1, "deco-salon", "TP-Link", "mesh_node", "ethernet", "", box);
    a.model = "Deco X50";
    v << a;
    Device c = dev("192.168.1.3", n2, "deco-etage", "TP-Link", "mesh_node", "wifi", "5 GHz", n1);
    c.model = "Deco X50";
    v << c;
    v << dev("192.168.1.20", "AA:00:00:00:01:01", "nas", "Synology", "client", "ethernet", "", box)
      << dev("192.168.1.21", "AA:00:00:00:01:02", "tv-salon", "Samsung", "client", "wifi", "5 GHz", n1)
      << dev("192.168.1.22", "AA:00:00:00:01:03", "telephone-a", "Apple", "client", "wifi", "5 GHz", n1)
      << dev("192.168.1.23", "AA:00:00:00:01:04", "imprimante", "Brother", "client", "wifi", "2.4 GHz", n1)
      << dev("192.168.1.30", "AA:00:00:00:01:05", "portable-b", "Dell", "client", "wifi", "5 GHz", n2)
      << dev("192.168.1.31", "AA:00:00:00:01:06", "ampoule-bureau", "Tuya", "client", "wifi", "2.4 GHz", n2)
      << dev("192.168.1.32", "AA:00:00:00:01:07", "sonde-jardin", "Espressif", "client", "wifi", "2.4 GHz", n2)
      << dev("192.168.1.40", "AA:00:00:00:01:08", "ancien-pc", "Lenovo", "client", "", "", "", false);
    for (Device& d : v) {
        for (const Device& p : std::as_const(v)) {
            if (!d.parentId.isEmpty() && p.id() == d.parentId)
                d.parentName = p.displayName();
        }
    }
    inv.replaceAll(v);
    inv.liveboxSummary = QStringLiteral("Livebox  fw demo");
    inv.wanIpv4 = QStringLiteral("203.0.113.7");
    inv.lanCidr = QStringLiteral("192.168.1.0/24");
    inv.log(QStringLiteral("Donnees fictives pour les captures de l'aide."));
}

bool save(QWidget& w, const QString& dir, const QString& name)
{
    QApplication::processEvents();
    return w.grab().save(dir + QLatin1Char('/') + name);
}

} // namespace

int captureHelpImages(const QString& outDir)
{
    // Reglages et etat isoles : rien du poste de l'utilisateur n'est lu ni ecrit.
    QStandardPaths::setTestModeEnabled(true);
    QDir().mkpath(outDir);
    int failed = 0;

    {
        AppSettings s;
        SetupWizard w(s);
        w.resize(780, 640);
        w.show();
        failed += !save(w, outDir, QStringLiteral("assistant.png"));
    }
    {
        SettingsDialog dlg;
        dlg.resize(860, 640);
        dlg.show();
        auto* tabs = dlg.findChild<QTabWidget*>();
        const QStringList names = {QStringLiteral("parametres-general.png"),
                                   QStringLiteral("parametres-box.png"),
                                   QStringLiteral("parametres-scan.png"),
                                   QStringLiteral("parametres-tuya.png")};
        for (int i = 0; tabs && i < tabs->count() && i < names.size(); ++i) {
            tabs->setCurrentIndex(i);
            failed += !save(dlg, outDir, names.at(i));
        }
    }
    {
        // Verification de l'aide elle-meme (non reprise dans l'aide).
        HelpDialog h;
        h.show();
        failed += !save(h, outDir, QStringLiteral("_aide-fenetre.png"));
    }
    {
        MainWindow w;
        w.resize(1180, 720);
        fillDemo(*w.inventory());
        w.show();
        QMetaObject::invokeMethod(&w, "refreshViews", Qt::DirectConnection);
        auto* tabs = w.findChild<QTabWidget*>();
        const QStringList names = {QStringLiteral("carte.png"), QStringLiteral("inventaire.png"),
                                   QStringLiteral("historique.png")};
        for (int i = 0; tabs && i < names.size(); ++i) {
            tabs->setCurrentIndex(i);
            QApplication::processEvents();
            failed += !save(w, outDir, names.at(i));
        }
    }
    return failed;
}

// Commandes morfIoT : faux serveur sur la boucle locale, clic sur le bouton,
// verification de la requete envoyee. Argument facultatif : fichier PNG ou
// enregistrer l'onglet, pour le controle visuel.
#include "ui/IotPanel.h"
#include "ui/Theme.h"
#include <QTabWidget>

#include <QApplication>
#include <QBuffer>
#include <QElapsedTimer>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QTcpServer>
#include <QTcpSocket>
#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

static const char* kDevices = R"({"devices":[
 {"ref":"salon.lampe","name":"Lampe","room":"Salon","integration":"hue","reachable":true,
  "capabilities":["switch","brightness","color"],"state":{"on":false,"brightness":40}},
 {"ref":"salon.bar","name":"Bar","room":"Salon","integration":"tuya","reachable":true,"address":"10.0.0.5",
  "capabilities":["switch"],"state":{"on":true}},
 {"ref":"sdb.eau","name":"Detecteur d'eau","room":"Sdb","integration":"xsense","reachable":true,
  "capabilities":["sensor"],"state":{"alarm":true,"battery_low":false}},
 {"ref":"portail.cam","name":"Cam Portail","room":"Zz","integration":"xsense","reachable":true,
  "capabilities":["sensor","camera"],"state":{"image":"http://127.0.0.1:PORT/img","image_time":1798119276,
  "motion_time":1798119276,"motion_count":27,"battery_percent":99}}]})";

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QTcpServer server;
    CHECK(server.listen(QHostAddress::LocalHost));
    QByteArray posted;
    QByteArray png;
    {
        QImage frame(320, 180, QImage::Format_RGB32);
        frame.fill(QColor(0x2a, 0x6f, 0x4e));
        QBuffer buffer(&png);
        frame.save(&buffer, "PNG");
    }
    int imagesServed = 0;
    QObject::connect(&server, &QTcpServer::newConnection, &server, [&]() {
        QTcpSocket* s = server.nextPendingConnection();
        QObject::connect(s, &QTcpSocket::readyRead, s, [&, s]() {
            const QByteArray request = s->property("in").toByteArray() + s->readAll();
            s->setProperty("in", request);
            if (request.startsWith("POST") && !request.endsWith('}'))
                return;
            QByteArray body = R"({"ok":true})";
            if (request.startsWith("POST"))
                posted = request;
            else if (request.startsWith("GET /api/v1/devices "))
                body = QByteArray(kDevices).replace("PORT", QByteArray::number(server.serverPort()));
            else if (request.startsWith("GET /img "))
                body = png, ++imagesServed;
            else
                body = R"({"integrations":[{"name":"hue","bridge":"https://10.0.0.2"}]})";
            s->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nConnection: close\r\n"
                     "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body);
            s->disconnectFromHost();
        });
    });
    auto spin = [](auto ready) {
        QElapsedTimer t;
        t.start();
        while (t.elapsed() < 5000 && !ready())
            QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        return ready();
    };

    IotDirectory iot;
    IotPage page(&iot);
    page.resize(900, 420);
    MorfService s;
    s.ip = QStringLiteral("127.0.0.1");
    s.statusPort = server.serverPort();
    s.capabilities = {QStringLiteral("iot_control")};
    s.lastSeen = QDateTime::currentDateTime();
    iot.update({s});
    CHECK(spin([&] { return iot.devices().size() == 4 && !iot.refsAt("10.0.0.2").isEmpty(); }));
    CHECK(iot.refsAt("10.0.0.2") == QStringList{"salon.lampe"});   // pont Hue
    CHECK(iot.refsAt("10.0.0.5") == QStringList{"salon.bar"});     // appareil a adresse
    CHECK(iot.refsAt("10.0.0.9").isEmpty());

    auto* table = page.findChild<QTableWidget*>();
    CHECK(table && table->rowCount() == 4);
    // Camera : la vignette est chargee et affichee, l'etat dit le mouvement.
    table->setCurrentCell(3, 0);
    CHECK(table->item(3, 3)->text().contains(QLatin1String("mouvement le")));
    auto shown = [&page] {
        for (QLabel* l : page.findChildren<QLabel*>(QStringLiteral("snapshot")))
            if (!l->pixmap().isNull())
                return true;
        return false;
    };
    CHECK(spin(shown));
    if (argc > 3)
        CHECK(page.grab().save(QString::fromLocal8Bit(argv[3])));
    const int served = imagesServed;
    table->setCurrentCell(0, 0);
    table->setCurrentCell(3, 0);
    CHECK(shown() && imagesServed == served);   // meme date : pas de second telechargement
    table->setCurrentCell(1, 0);   // trie par piece puis nom : Bar, Lampe, Detecteur
    QPushButton* on = nullptr;
    for (QPushButton* b : page.findChildren<QPushButton*>())
        if (b->text() == QLatin1String("Allumer"))
            on = b;
    CHECK(on);
    if (argc > 1)
        CHECK(page.grab().save(QString::fromLocal8Bit(argv[1])));
    on->click();
    CHECK(spin([&] { return !posted.isEmpty(); }));
    CHECK(posted.startsWith("POST /api/v1/devices/salon.lampe/commands"));
    CHECK(posted.contains(R"("capability":"switch")") && posted.contains(R"("value":true)"));
    // morfIoT disparait sans qu'aucune annonce ne le signale : plus rien a montrer.
    CHECK(!iot.adminUrl().isEmpty());
    server.close();
    QElapsedTimer gone;
    gone.start();
    while (gone.elapsed() < 20000 && !iot.adminUrl().isEmpty())
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    CHECK(iot.adminUrl().isEmpty() && iot.devices().isEmpty() && table->rowCount() == 0);
    // L'onglet reste la et selectionnable : grise et explique quand morfIoT manque.
    app.setStyleSheet(Theme::stylesheet(false));
    QTabWidget tabs;
    tabs.resize(640, 160);
    tabs.addTab(new QWidget, QStringLiteral("Inventaire"));
    IotPage::addTo(&tabs, &iot);
    tabs.addTab(new QWidget, QStringLiteral("Journal"));
    CHECK(tabs.isTabVisible(1) && tabs.isTabEnabled(1));
    CHECK(tabs.tabToolTip(1).contains(QLatin1String("morfIoT")));
    tabs.setAttribute(Qt::WA_DontShowOnScreen);
    tabs.QWidget::show();
    QCoreApplication::processEvents();
    tabs.setCurrentIndex(1);
    CHECK(tabs.currentIndex() == 1);
    if (argc > 2) {
        tabs.setCurrentIndex(1);
        CHECK(tabs.grab().save(QString::fromLocal8Bit(argv[2])));
        tabs.setCurrentIndex(0);
        CHECK(tabs.grab().save(QString::fromLocal8Bit(argv[2]) + QStringLiteral(".off.png")));
    }
    std::printf("iot: OK\n");
    return 0;
}

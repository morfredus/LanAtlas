// Commandes morfIoT : faux serveur sur la boucle locale, clic sur le bouton,
// verification de la requete envoyee. Argument facultatif : fichier PNG ou
// enregistrer l'onglet, pour le controle visuel.
#include "ui/IotPanel.h"

#include <QApplication>
#include <QElapsedTimer>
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
  "capabilities":["sensor"],"state":{"alarm":true,"battery_low":false}}]})";

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QTcpServer server;
    CHECK(server.listen(QHostAddress::LocalHost));
    QByteArray posted;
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
                body = kDevices;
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
    CHECK(spin([&] { return iot.devices().size() == 3 && !iot.refsAt("10.0.0.2").isEmpty(); }));
    CHECK(iot.refsAt("10.0.0.2") == QStringList{"salon.lampe"});   // pont Hue
    CHECK(iot.refsAt("10.0.0.5") == QStringList{"salon.bar"});     // appareil a adresse
    CHECK(iot.refsAt("10.0.0.9").isEmpty());

    auto* table = page.findChild<QTableWidget*>();
    CHECK(table && table->rowCount() == 3);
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
    std::printf("iot: OK\n");
    return 0;
}

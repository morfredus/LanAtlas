// Tests des fonctions pures de LanAtlas (sans reseau ni interface).
#include "adapters/BboxParse.h"
#include "adapters/FreeboxParse.h"
#include "adapters/SfrParse.h"
#include "adapters/FritzParse.h"
#include "adapters/NetgearParse.h"
#include "adapters/VelopParse.h"
#include "adapters/AsusParse.h"
#include "core/IspDetect.h"
#include "scan/TuyaListener.h"

#include <QJsonDocument>
#include <QtEndian>
#include <cstdio>
#include <cstdlib>

#define CHECK(cond) do { if (!(cond)) { std::printf("ECHEC ligne %d : %s\n", __LINE__, #cond); \
    std::exit(1); } } while (0)

static TuyaAnnounce at(const QDateTime& t)
{
    TuyaAnnounce a;
    a.lastSeen = t;
    return a;
}

int main()
{
    const QDateTime now = QDateTime::currentDateTime();

    // Purge : les annonces de plus de 5 minutes disparaissent, les recentes restent.
    QHash<QString, TuyaAnnounce> t;
    t.insert("1.1.1.1", at(now.addSecs(-301)));
    t.insert("1.1.1.2", at(now.addSecs(-10)));
    pruneAnnounces(t, now);
    CHECK(t.size() == 1 && t.contains("1.1.1.2"));

    // Plafond : on garde les plus recentes.
    t.clear();
    for (int i = 0; i < 20; ++i)
        t.insert(QString::number(i), at(now.addSecs(-i)));
    pruneAnnounces(t, now, 5);
    CHECK(t.size() == 5 && t.contains("0") && t.contains("4") && !t.contains("5"));

    // Lecture big-endian non signee : 0xFF en tete ne doit pas donner un negatif UB.
    const unsigned char b[4] = {0xff, 0x00, 0x00, 0x01};
    CHECK(qFromBigEndian<quint32>(b) == 0xff000001u);

    // Identification d'operateur : "sagem" seul ne doit plus faire passer une Bbox
    // ou une SFR Box pour une Livebox.
    Device lb;
    lb.hostname = "livebox-6";
    IspDetect::enrich(lb);
    CHECK(lb.vendor == "Orange" && lb.model == "Livebox 6" && lb.category == "box");
    Device sagem;
    sagem.vendor = "Sagemcom";
    IspDetect::enrich(sagem);
    CHECK(sagem.vendor == "Sagemcom" && !sagem.infrastructure);
    Device bb;
    bb.hostname = "bbox";
    IspDetect::enrich(bb);
    CHECK(bb.vendor == "Bouygues Telecom" && bb.category == "box");
    Device sfr;
    sfr.hostname = "neufbox";
    IspDetect::enrich(sfr);
    CHECK(sfr.vendor == "SFR" && sfr.infrastructure);

    // Freebox : vecteur HMAC-SHA1 classique (cle "key", message "The quick brown fox...").
    CHECK(freeboxPassword("key", "The quick brown fox jumps over the lazy dog")
          == "de7c9b85b8b78aa6bc8a7a36f70a90701c9db4d9");
    CHECK(freeboxApiPrefix("8.0", "/api/") == "/api/v8");
    CHECK(freeboxApiPrefix("", "/api/").isEmpty());

    // Hote Freebox : wifi sur un repeteur, l2ident en OBJET puis en TABLEAU (ecart doc/API).
    const char* h1 = R"({"id":"ether-AA:BB:CC:DD:EE:01","primary_name":"tel","vendor_name":"Apple",
      "active":true,"last_activity":1700000000,
      "l2ident":{"id":"aa-bb-cc-dd-ee-01","type":"mac_address"},
      "l3connectivities":[{"af":"ipv6","addr":"fe80::1","active":true},
                          {"af":"ipv4","addr":"192.168.0.20","active":true}],
      "access_point":{"mac":"11:22:33:44:55:66","type":"repeater","connectivity_type":"wifi",
                      "wifi_information":{"band":"5G","ssid":"maison","signal":-55}}})";
    QString apMac, apType;
    Device f = freeboxHostToDevice(QJsonDocument::fromJson(h1).object(), &apMac, &apType);
    CHECK(f.mac == "AA:BB:CC:DD:EE:01" && f.ip == "192.168.0.20" && f.online);
    CHECK(f.connection == "wifi" && f.band == "5G" && f.ssid == "maison" && f.rssi == -55);
    CHECK(apMac == "11:22:33:44:55:66" && apType == "repeater");
    const char* h2 = R"({"id":"ether-AA:BB:CC:DD:EE:02","primary_name":"nas",
      "l2ident":[{"id":"AA:BB:CC:DD:EE:02","type":"mac_address"}],
      "l3connectivities":[{"af":"ipv4","addr":"192.168.0.30","active":false}],
      "access_point":{"connectivity_type":"ethernet","type":"freebox"}})";
    Device e = freeboxHostToDevice(QJsonDocument::fromJson(h2).object());
    CHECK(e.mac == "AA:BB:CC:DD:EE:02" && e.ip == "192.168.0.30" && !e.online
          && e.connection == "ethernet");
    // Sans l2ident : la MAC se lit dans l'identifiant d'hote.
    Device g = freeboxHostToDevice(QJsonDocument::fromJson(R"({"id":"ether-AA:BB:CC:DD:EE:03"})").object());
    CHECK(g.mac == "AA:BB:CC:DD:EE:03");

    // Bbox : enveloppe en tableau, booleen en entier, bande lue dans "WiFi 5".
    const char* b1 = R"([{"hosts":{"list":[
      {"id":1,"hostname":"tel","macaddress":"aa:bb:cc:dd:ee:10","ipaddress":"192.168.1.20",
       "link":"WiFi 5","active":1,"lastseen":12,"wireless":{"rssi0":-48}},
      {"id":2,"hostname":"nas","macaddress":"aa:bb:cc:dd:ee:11","ipaddress":"192.168.1.30",
       "link":"Ethernet","active":0}]}}])";
    const QJsonArray bl = bboxUnwrap(QJsonDocument::fromJson(b1), "hosts").value("list").toArray();
    CHECK(bl.size() == 2);
    Device bw = bboxHostToDevice(bl.at(0).toObject());
    CHECK(bw.mac == "AA:BB:CC:DD:EE:10" && bw.ip == "192.168.1.20" && bw.online);
    CHECK(bw.connection == "wifi" && bw.band == "5G" && bw.rssi == -48 && bw.lastSeen.isValid());
    Device be = bboxHostToDevice(bl.at(1).toObject());
    CHECK(be.connection == "ethernet" && !be.online && !be.lastSeen.isValid());
    CHECK(bboxUnwrap(QJsonDocument::fromJson("{}"), "hosts").isEmpty());

    // SFR : hash d'authentification (meme algorithme que sfrbox-api, valeur calculee en Python).
    CHECK(sfrAuthHash("tok123", "admin", "secret")
          == "061627c51fb4aa27e7125f1714dc7622008cf3ddc146562763e9b3f0b53dc492"
             "d328dd442a89d2d8a2c4e1b22139c8288485723df4bf0e65bfbea88e9bf9dccb");
    const SfrResponse sr = sfrParseXml(
        "<?xml version=\"1.0\"?><rsp stat=\"ok\" version=\"1.0\">"
        "<auth token=\"abc\" method=\"passwd\"/></rsp>");
    CHECK(sr.ok && sr.first("auth") && sr.first("auth")->attrs.value("token") == "abc");
    const SfrResponse fail = sfrParseXml("<rsp stat=\"fail\" version=\"1.0\"><err code=\"115\" msg=\"bad\"/></rsp>");
    CHECK(!fail.ok && fail.errCode == "115" && fail.errMsg == "bad");
    CHECK(!sfrParseXml("pas du xml").ok);
    Device sh = sfrHostToDevice({{"ip", "192.168.0.20"}, {"mac", "aa:bb:cc:dd:ee:20"},
                                 {"name", "nas"}, {"iface", "lan2"}, {"status", "online"}});
    CHECK(sh.mac == "AA:BB:CC:DD:EE:20" && sh.connection == "ethernet" && sh.online);
    Device sw = sfrHostToDevice({{"ip_addr", "192.168.0.21"}, {"mac_addr", "aa:bb:cc:dd:ee:21"}});
    CHECK(sw.ip == "192.168.0.21" && sw.mac == "AA:BB:CC:DD:EE:21" && !sw.online);

    // FRITZ! : digest RFC 2617 (exemple de la RFC, qop=auth).
    FritzDigestChallenge fc = fritzParseChallenge(
        "Digest realm=\"testrealm@host.com\", qop=\"auth,auth-int\", "
        "nonce=\"dcd98b7102dd2f0e8b11d0f600bfb0c093\", opaque=\"5ccc069c403ebaf9f0171e9517f40e41\"");
    CHECK(fc.valid() && fc.realm == "testrealm@host.com");
    CHECK(fritzDigestHeader(fc, "Mufasa", "Circle Of Life", "GET", "/dir/index.html",
                            "0a4f113b", 1)
              .contains("response=\"6629fae49393a05397450978507c4ef1\""));
    CHECK(!fritzParseChallenge("Basic realm=\"x\"").valid());
    const FritzFields sv = fritzSoapValues(
        "<s:Envelope><s:Body><u:R><NewModelName>FRITZ!Box 7590</NewModelName></u:R></s:Body></s:Envelope>");
    CHECK(sv.value("ModelName") == "FRITZ!Box 7590");
    const FritzFields fault = fritzSoapValues(
        "<s:Envelope><s:Body><s:Fault><detail><UPnPError><errorCode>606</errorCode>"
        "</UPnPError></detail></s:Fault></s:Body></s:Envelope>");
    CHECK(fault.value("errorCode") == "606");
    const auto items = fritzHostListItems(
        "<List><Item><IPAddress>192.168.178.20</IPAddress><MACAddress>aa:bb:cc:dd:ee:30</MACAddress>"
        "<HostName>tel</HostName><InterfaceType>802.11</InterfaceType><Active>1</Active></Item>"
        "<Item><IPAddress>192.168.178.30</IPAddress><MACAddress>aa:bb:cc:dd:ee:31</MACAddress>"
        "<InterfaceType>Ethernet</InterfaceType><Active>0</Active></Item></List>");
    CHECK(items.size() == 2);
    const Device fa = fritzItemToDevice(items.at(0));
    CHECK(fa.mac == "AA:BB:CC:DD:EE:30" && fa.connection == "wifi" && fa.online && fa.hostname == "tel");
    const Device fb = fritzItemToDevice(items.at(1));
    CHECK(fb.connection == "ethernet" && !fb.online);

    // Netgear : codes de reponse, GetAttachDevice2, satellites Orbi, ancienne forme GetAttachDevice.
    CHECK(netgearResponseCode("<a><ResponseCode>000</ResponseCode></a>") == "000");
    CHECK(netgearIsValid(200, "<ResponseCode>000</ResponseCode>"));
    CHECK(!netgearIsValid(200, "<ResponseCode>401</ResponseCode>"));
    CHECK(!netgearIsValid(401, "<ResponseCode>000</ResponseCode>"));
    const QByteArray ng =
        "<SOAP-ENV:Envelope xmlns:SOAP-ENV=\"x\"><SOAP-ENV:Body><m:GetAttachDevice2Response>"
        "<NewAttachDevice><Device><IP>192.168.1.20</IP><Name>tel</Name><MAC>aa:bb:cc:dd:ee:40</MAC>"
        "<ConnectionType>5G</ConnectionType><SignalStrength>-55</SignalStrength>"
        "<ConnAPMAC>aa:bb:cc:00:00:02</ConnAPMAC></Device>"
        "<Device><IP>192.168.1.30</IP><Name>&lt;unknown&gt;</Name><MAC>aa:bb:cc:dd:ee:41</MAC>"
        "<ConnectionType>wired</ConnectionType></Device></NewAttachDevice>"
        "</m:GetAttachDevice2Response><ResponseCode>000</ResponseCode></SOAP-ENV:Body></SOAP-ENV:Envelope>";
    const auto nd = netgearDevicesV2(ng);
    CHECK(nd.size() == 2);
    const Device na = netgearItemToDevice(nd.at(0));
    CHECK(na.mac == "AA:BB:CC:DD:EE:40" && na.connection == "wifi" && na.band == "5 GHz" && na.rssi == -55);
    const Device nb = netgearItemToDevice(nd.at(1));
    CHECK(nb.connection == "ethernet" && nb.hostname.isEmpty());
    const auto sat = netgearSatellites(
        "<R><CurrentSatellites><Satellite><IP>192.168.1.2</IP><MAC>aa:bb:cc:00:00:02</MAC>"
        "<DeviceName>salon</DeviceName></Satellite></CurrentSatellites><ResponseCode>000</ResponseCode></R>");
    CHECK(sat.size() == 1 && sat.at(0).value("DeviceName") == "salon");
    const auto v1 = netgearDevicesV1("2@1;192.168.1.5;pc;AA:BB:CC:DD:EE:50;wired;1000;--;Allow@2;192.168.1.6;<unknown>;AA:BB:CC:DD:EE:51;2.4G;72;-60;Allow");
    CHECK(v1.size() == 2 && v1.at(0).value("MAC") == "AA:BB:CC:DD:EE:50" && v1.at(1).value("SignalStrength") == "-60");

    // Linksys Velop : reponse JNAP, noeuds, appareils, rattachement par deviceID.
    const VelopResponse bad = velopParse("{\"result\":\"ErrorInvalidAdminPassword\",\"output\":{\"attemptsRemaining\":2,\"delayTimeRemaining\":0}}");
    CHECK(!bad.ok && bad.result == "ErrorInvalidAdminPassword" && bad.attemptsRemaining == 2);
    const VelopResponse good = velopParse(
        "{\"result\":\"OK\",\"output\":{\"devices\":["
        "{\"deviceID\":\"n1\",\"nodeType\":\"Master\",\"friendlyName\":\"Salon\","
        "\"model\":{\"manufacturer\":\"Linksys\",\"modelNumber\":\"MX4200\"},"
        "\"unit\":{\"firmwareVersion\":\"1.0.5\"},"
        "\"knownInterfaces\":[{\"macAddress\":\"AA:BB:CC:00:00:10\",\"interfaceType\":\"Wired\"}],"
        "\"connections\":[{\"macAddress\":\"AA:BB:CC:00:00:10\",\"ipAddress\":\"192.168.1.1\"}]},"
        "{\"deviceID\":\"d1\",\"friendlyName\":\"tel\","
        "\"knownInterfaces\":[{\"macAddress\":\"AA:BB:CC:DD:EE:60\",\"interfaceType\":\"Wireless\"}],"
        "\"connections\":[{\"macAddress\":\"AA:BB:CC:DD:EE:60\",\"ipAddress\":\"192.168.1.20\","
        "\"parentDeviceID\":\"n1\"}]},"
        "{\"deviceID\":\"d2\",\"friendlyName\":\"vieux\","
        "\"knownInterfaces\":[{\"macAddress\":\"AA:BB:CC:DD:EE:61\",\"interfaceType\":\"Wired\"}],"
        "\"connections\":[]}]}}");
    CHECK(good.ok);
    const auto vd = velopDevices(good.output);
    CHECK(vd.size() == 3 && vd.at(0).category == "box" && vd.at(0).model == "MX4200");
    CHECK(vd.at(1).connection == "wifi" && vd.at(1).online && vd.at(1).parentId == "AA:BB:CC:00:00:10");
    CHECK(!vd.at(2).online && vd.at(2).connection == "ethernet");

    // ASUS AiMesh : login.cgi, noeuds, clients par noeud, details.
    const AsusLogin al = asusParseLogin("{\"asus_token\":\"tok\"}");
    CHECK(al.token == "tok" && asusLoginMessage(al).isEmpty());
    const AsusLogin lock = asusParseLogin("{\"error_status\":\"7\",\"remaining_lock_time\":\"120\"}");
    CHECK(lock.token.isEmpty() && lock.errorStatus == 7 && lock.lockSecs == 120);
    CHECK(asusLoginMessage(lock).contains("120"));
    CHECK(asusLoginMessage(asusParseLogin("{\"error_status\":3}")).contains("mot de passe"));
    const auto an = asusNodes(
        "{\"get_cfg_clientlist\":[[{\"mac\":\"aa:bb:cc:00:00:20\",\"alias\":\"Routeur\","
        "\"model_name\":\"RT-AX88U\",\"ip\":\"192.168.50.1\",\"level\":\"0\",\"online\":\"1\"},"
        "{\"mac\":\"aa:bb:cc:00:00:21\",\"alias\":\"Etage\",\"ui_model_name\":\"ZenWiFi\","
        "\"ip\":\"192.168.50.2\",\"level\":\"1\",\"online\":\"1\",\"pap5g\":\"AA:BB:CC:00:00:20\"}]]}");
    CHECK(an.size() == 2 && an.at(0).category == "box" && an.at(1).category == "mesh_node");
    CHECK(an.at(1).parentId == "AA:BB:CC:00:00:20" && an.at(1).band == "5 GHz" && an.at(1).model == "ZenWiFi");
    const auto ac = asusAttachedClients(
        "{\"get_allclientlist\":[{\"AA:BB:CC:00:00:21\":{\"wired_mac\":{\"AA:BB:CC:DD:EE:70\":{\"ip\":\"192.168.50.30\"}},"
        "\"5G\":{\"AA:BB:CC:DD:EE:71\":{\"ip\":\"192.168.50.31\",\"rssi\":\"-48\"}}}}]}");
    CHECK(ac.size() == 2);
    bool seenWifi = false;
    for (const Device& c : ac) {
        if (c.mac == "AA:BB:CC:DD:EE:71")
            seenWifi = c.connection == "wifi" && c.band == "5 GHz" && c.rssi == -48
                       && c.parentId == "AA:BB:CC:00:00:21";
    }
    CHECK(seenWifi);
    const auto ad = asusClientDetails("{\"get_clientlist\":{\"AA:BB:CC:DD:EE:71\":{\"nickName\":\"tel\"},\"maclist\":[]}}");
    CHECK(ad.size() == 1 && ad.value("AA:BB:CC:DD:EE:71").value("nickName").toString() == "tel");

    std::puts("OK");
    return 0;
}

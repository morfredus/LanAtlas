#include "scan/LanContext.h"

#include <QFile>
#include <QNetworkInterface>
#include <QRegularExpression>
#include <QtEndian>

#ifdef Q_OS_WIN
#  include <winsock2.h>
#  include <ws2tcpip.h>
#  include <iphlpapi.h>
#endif

// Vraie passerelle par defaut de l'interface (route 0.0.0.0). L'ancienne hypothese
// "premiere adresse du sous-reseau" est fausse sur une Bbox (.254), derriere un
// double NAT, ou des qu'un routeur secondaire prend la tete du reseau.
#ifdef Q_OS_WIN
static QHostAddress defaultGatewayFor(const QNetworkInterface& iface)
{
    const ULONG flags = GAA_FLAG_INCLUDE_GATEWAYS | GAA_FLAG_SKIP_ANYCAST
                        | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER;
    ULONG size = 0;
    GetAdaptersAddresses(AF_INET, flags, nullptr, nullptr, &size);
    if (size == 0)
        return {};
    QByteArray buf(int(size), 0);
    auto* list = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buf.data());
    if (GetAdaptersAddresses(AF_INET, flags, nullptr, list, &size) != NO_ERROR)
        return {};
    for (auto* a = list; a; a = a->Next) {
        if (a->IfIndex != DWORD(iface.index()))
            continue;
        for (auto* g = a->FirstGatewayAddress; g; g = g->Next) {
            if (g->Address.lpSockaddr && g->Address.lpSockaddr->sa_family == AF_INET) {
                const auto* sin = reinterpret_cast<const sockaddr_in*>(g->Address.lpSockaddr);
                return QHostAddress(ntohl(sin->sin_addr.s_addr));
            }
        }
    }
    return {};
}
#else
static QHostAddress defaultGatewayFor(const QNetworkInterface& iface)
{
    QFile f(QStringLiteral("/proc/net/route"));
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    f.readLine();   // en-tete
    static const QRegularExpression spaces(QStringLiteral("\\s+"));
    while (!f.atEnd()) {
        const QStringList c = QString::fromLatin1(f.readLine()).split(spaces, Qt::SkipEmptyParts);
        if (c.size() < 3 || c.at(0) != iface.name() || c.at(1) != QLatin1String("00000000"))
            continue;
        bool ok = false;
        const quint32 g = c.at(2).toUInt(&ok, 16);
        // Le noyau ecrit les octets reseau lus comme un entier de la machine (petit
        // boutiste sur x86 et arm64) : il faut inverser pour retrouver l'adresse.
        if (ok && g != 0)
            return QHostAddress(qbswap(g));
    }
    return {};
}
#endif

QString ipv4String(quint32 host)
{
    return QHostAddress(host).toString();
}

LanContext detectLanContext()
{
    LanContext fallback;   // premiere interface utilisable, sans passerelle connue
    const auto ifaces = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface& iface : ifaces) {
        const auto flags = iface.flags();
        if (!flags.testFlag(QNetworkInterface::IsUp)
            || !flags.testFlag(QNetworkInterface::IsRunning)
            || flags.testFlag(QNetworkInterface::IsLoopBack))
            continue;

        for (const QNetworkAddressEntry& e : iface.addressEntries()) {
            if (e.ip().protocol() != QAbstractSocket::IPv4Protocol)
                continue;
            if (e.ip().isLoopback())
                continue;
            const quint32 ip = e.ip().toIPv4Address();
            const quint32 mask = e.netmask().toIPv4Address();
            if (mask == 0)
                continue;
            LanContext ctx;
            ctx.localIp = e.ip();
            ctx.netmask = e.netmask();
            ctx.broadcast = e.broadcast();
            ctx.interfaceName = iface.humanReadableName();
            const quint32 network = ip & mask;
            const quint32 bcast = network | ~mask;
            ctx.firstHost = network + 1;
            ctx.lastHost = bcast - 1;
            int prefix = 0;
            quint32 m = mask;
            while (m) {
                prefix += m & 1u;
                m >>= 1;
            }
            ctx.cidr = e.ip().toString() + "/" + QString::number(prefix);
            ctx.gateway = defaultGatewayFor(iface);
            // Une interface qui porte la route par defaut est la bonne (une carte
            // virtuelle WSL ou VPN n'en a pas) ; sinon retenir la premiere en dernier recours.
            if (!ctx.gateway.isNull())
                return ctx;
            if (!fallback.valid()) {
                ctx.gateway = QHostAddress(network + 1);
                fallback = ctx;
            }
        }
    }
    return fallback;
}

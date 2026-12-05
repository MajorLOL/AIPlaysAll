/*  AIPlaysAll Pi finder: the Raspberry Pi of the phone, found on the network when its name is not
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <mutex>
#include <set>
#include <thread>
#include <QElapsedTimer>
#include <QFile>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkInterface>
#include <QProcess>
#include <QRegularExpression>
#include <QTcpSocket>
#include "AIPlaysAll_PiFinder.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


const char* const PI_DEFAULT_NAME = "aiplaysall.local";

namespace{

//  The first three bytes of the MAC addresses of the Raspberry Pi Foundation and Raspberry Pi Ltd.
const char* const PI_MAC_PREFIXES[] = {
    "b8:27:eb", "dc:a6:32", "e4:5f:01", "d8:3a:dd", "2c:cf:67", "28:cd:c1",
};

//  How many addresses are asked at the same time, and how long one may take to accept.
constexpr int PROBE_THREADS = 48;
constexpr int CONNECT_MSEC = 400;
constexpr int ANSWER_MSEC = 1200;

QString normal_mac(const QString& mac){
    QString out = mac.trimmed().toLower();
    out.replace('-', ':');
    return out;
}

int distance(const QString& a, const QString& b){
    std::vector<int> row((size_t)b.size() + 1);
    for (int j = 0; j <= b.size(); j++){
        row[(size_t)j] = j;
    }
    for (int i = 1; i <= a.size(); i++){
        int diagonal = row[0];
        row[0] = i;
        for (int j = 1; j <= b.size(); j++){
            const int above = row[(size_t)j];
            row[(size_t)j] = std::min({above + 1, row[(size_t)j - 1] + 1, diagonal + (a[i - 1] == b[j - 1] ? 0 : 1)});
            diagonal = above;
        }
    }
    return row[(size_t)b.size()];
}

//  The ARP table of this computer: which addresses it has seen lately, with their MAC.
std::vector<std::pair<QString, QString>> read_arp_table(){
#ifdef _WIN32
    QProcess arp;
    arp.start("arp", {"-a"});
    if (!arp.waitForStarted(1000)){
        return {};
    }
    if (!arp.waitForFinished(1500)){
        arp.kill();
        arp.waitForFinished(500);
        return {};
    }
    return parse_arp_table(QString::fromLocal8Bit(arp.readAllStandardOutput()));
#else
    QFile file("/proc/net/arp");
    if (!file.open(QIODevice::ReadOnly)){
        return {};
    }
    return parse_arp_table(QString::fromUtf8(file.readAll()));
#endif
}

//  The networks to look at: the private IPv4 networks of the network cards that are up, Wi-Fi and
//  Ethernet first. At most four, and never larger than a /24.
std::vector<std::pair<uint32_t, int>> own_networks(){
    std::vector<std::pair<int, std::pair<uint32_t, int>>> ranked;
    std::set<uint32_t> seen;
    for (const QNetworkInterface& card : QNetworkInterface::allInterfaces()){
        const QNetworkInterface::InterfaceFlags flags = card.flags();
        if (!(flags & QNetworkInterface::IsUp) || !(flags & QNetworkInterface::IsRunning) || (flags & QNetworkInterface::IsLoopBack)){
            continue;
        }
        const QNetworkInterface::InterfaceType type = card.type();
        const int rank = type == QNetworkInterface::Wifi || type == QNetworkInterface::Ethernet ? 0 : 1;
        for (const QNetworkAddressEntry& entry : card.addressEntries()){
            const QHostAddress address = entry.ip();
            if (address.protocol() != QAbstractSocket::IPv4Protocol){
                continue;
            }
            const uint32_t v4 = address.toIPv4Address();
            if (!is_private_ipv4(v4)){
                continue;
            }
            const int prefix = std::max(24, entry.prefixLength());
            if (prefix > 30){
                continue;
            }
            const uint32_t mask = 0xffffffffu << (32 - prefix);
            if (!seen.insert((v4 & mask) | (uint32_t)prefix).second){
                continue;
            }
            ranked.push_back({rank, {v4, prefix}});
        }
    }
    std::stable_sort(ranked.begin(), ranked.end(), [](const auto& a, const auto& b){ return a.first < b.first; });
    std::vector<std::pair<uint32_t, int>> out;
    for (const auto& one : ranked){
        if (out.size() < 4){
            out.push_back(one.second);
        }
    }
    return out;
}

//  One address: does the AIPlaysAll agent answer GET /v1/ping on it?
bool ask_one(const QString& address, int port, QString& version){
    QTcpSocket socket;
    socket.connectToHost(QHostAddress(address), (quint16)port);
    if (!socket.waitForConnected(CONNECT_MSEC)){
        socket.abort();
        return false;
    }
    socket.write(
        "GET /v1/ping HTTP/1.1\r\nHost: " + address.toUtf8() + ":" + QByteArray::number(port) +
        "\r\nConnection: close\r\n\r\n"
    );
    if (!socket.waitForBytesWritten(ANSWER_MSEC)){
        socket.abort();
        return false;
    }
    QByteArray answer;
    QElapsedTimer clock;
    clock.start();
    while (clock.elapsed() < ANSWER_MSEC && answer.size() < 16384){
        if (socket.bytesAvailable() > 0 || socket.waitForReadyRead(100)){
            answer += socket.readAll();
            if (is_agent_answer(answer, &version)){
                socket.abort();
                return true;
            }
        }else if (socket.state() != QAbstractSocket::ConnectedState){
            break;
        }
    }
    answer += socket.readAll();
    socket.abort();
    return is_agent_answer(answer, &version);
}

}


bool is_pi_mac(const QString& mac){
    const QString normal = normal_mac(mac);
    for (const char* prefix : PI_MAC_PREFIXES){
        if (normal.startsWith(prefix)){
            return true;
        }
    }
    return false;
}

std::vector<std::pair<QString, QString>> parse_arp_table(const QString& text){
    static const QRegularExpression LINE(
        "(\\d{1,3}\\.\\d{1,3}\\.\\d{1,3}\\.\\d{1,3})\\s+(?:\\S+\\s+\\S+\\s+)?"
        "([0-9A-Fa-f]{2}[-:][0-9A-Fa-f]{2}[-:][0-9A-Fa-f]{2}[-:][0-9A-Fa-f]{2}[-:][0-9A-Fa-f]{2}[-:][0-9A-Fa-f]{2})"
    );
    std::vector<std::pair<QString, QString>> out;
    for (const QString& line : text.split('\n')){
        const QRegularExpressionMatch match = LINE.match(line);
        if (!match.hasMatch()){
            continue;
        }
        const QString mac = normal_mac(match.captured(2));
        if (mac == "00:00:00:00:00:00" || mac == "ff:ff:ff:ff:ff:ff"){
            continue;
        }
        out.emplace_back(match.captured(1), mac);
    }
    return out;
}

bool is_agent_answer(const QByteArray& answer, QString* version){
    const qsizetype split = answer.indexOf("\r\n\r\n");
    if (split < 0 || !answer.startsWith("HTTP/")){
        return false;
    }
    const QList<QByteArray> status = answer.left(answer.indexOf("\r\n")).split(' ');
    if (status.size() < 2 || status[1] != "200"){
        return false;
    }
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(answer.mid(split + 4), &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()){
        return false;
    }
    const QJsonObject object = document.object();
    if (!object.value("ok").toBool() || object.value("agent").toString() != "aiplaysall-agent"){
        return false;
    }
    if (version != nullptr){
        *version = object.value("version").toString();
    }
    return true;
}

bool is_private_ipv4(uint32_t address){
    return (address >> 24) == 10
        || (address >> 20) == ((172u << 4) | 1u)
        || (address >> 16) == ((192u << 8) | 168u);
}

std::vector<uint32_t> neighbour_addresses(uint32_t own, int prefix_length){
    const int prefix = std::min(30, std::max(24, prefix_length));
    const uint32_t mask = 0xffffffffu << (32 - prefix);
    const uint32_t network = own & mask;
    const uint32_t broadcast = network | ~mask;
    std::vector<uint32_t> out;
    for (uint32_t address = network + 1; address < broadcast; address++){
        if (address != own){
            out.push_back(address);
        }
    }
    return out;
}

QString meant_pi_name(const QString& typed){
    const QString name = typed.trimmed().toLower();
    const QString full = PI_DEFAULT_NAME;
    if (name.isEmpty() || name == full){
        return QString();
    }
    QHostAddress address;
    if (address.setAddress(name)){
        return QString();
    }
    if (!name.contains('.')){
        //  "aiplaysall" alone: Windows looks a name of the network up with .local only.
        return distance(name, "aiplaysall") <= 2 ? full : QString();
    }
    return distance(name, full) <= 2 ? full : QString();
}

std::vector<FoundAgent> probe_agents(const QStringList& addresses, int port, int deadline_msec, bool first_only){
    std::vector<FoundAgent> found;
    if (addresses.isEmpty() || port < 1 || port > 65535){
        return found;
    }
    std::vector<std::pair<int, FoundAgent>> numbered;
    std::mutex lock;
    std::atomic<int> next(0);
    std::atomic<bool> enough(false);
    QElapsedTimer clock;
    clock.start();
    auto work = [&]{
        while (!enough.load(std::memory_order_acquire) && clock.elapsed() < deadline_msec){
            const int index = next.fetch_add(1);
            if (index >= addresses.size()){
                return;
            }
            QString version;
            if (ask_one(addresses[index], port, version)){
                std::lock_guard<std::mutex> guard(lock);
                numbered.push_back({index, FoundAgent{addresses[index], version}});
                if (first_only){
                    enough.store(true, std::memory_order_release);
                }
            }
        }
    };
    const int count = std::min<int>(PROBE_THREADS, (int)addresses.size());
    std::vector<std::thread> threads;
    threads.reserve((size_t)count);
    for (int c = 0; c < count; c++){
        threads.emplace_back(work);
    }
    for (std::thread& thread : threads){
        thread.join();
    }
    std::sort(numbered.begin(), numbered.end(), [](const auto& a, const auto& b){ return a.first < b.first; });
    for (auto& one : numbered){
        found.push_back(std::move(one.second));
    }
    return found;
}

std::vector<FoundAgent> find_pi_agents(int port, int deadline_msec, QStringList* searched){
    const std::vector<std::pair<uint32_t, int>> networks = own_networks();
    std::vector<uint32_t> all;
    std::set<uint32_t> inside;
    for (const auto& network : networks){
        const int prefix = network.second;
        if (searched != nullptr){
            const uint32_t mask = 0xffffffffu << (32 - prefix);
            searched->append(QHostAddress(network.first & mask).toString() + "/" + QString::number(prefix));
        }
        for (uint32_t address : neighbour_addresses(network.first, prefix)){
            if (inside.insert(address).second){
                all.push_back(address);
            }
        }
    }
    if (all.empty()){
        return {};
    }
    //  What the ARP table knows first: its Raspberry Pis, then the other devices that are there, then the rest.
    std::vector<uint32_t> pis;
    std::vector<uint32_t> known;
    for (const auto& entry : read_arp_table()){
        const uint32_t address = QHostAddress(entry.first).toIPv4Address();
        if (inside.count(address) == 0){
            continue;
        }
        (is_pi_mac(entry.second) ? pis : known).push_back(address);
    }
    QStringList order;
    std::set<uint32_t> placed;
    for (const std::vector<uint32_t>* group : {&pis, &known, &all}){
        for (uint32_t address : *group){
            if (placed.insert(address).second){
                order.append(QHostAddress(address).toString());
            }
        }
    }
    return probe_agents(order, port, deadline_msec, false);
}


int run_pi_finder_checks(QStringList& report){
    int failures = 0;
    auto check = [&](bool fine, const QString& what){
        report << (fine ? "ok:     " : "FAILED: ") + what;
        failures += fine ? 0 : 1;
    };

    check(is_pi_mac("e4-5f-01-12-34-56") && is_pi_mac("B8:27:EB:00:11:22") && is_pi_mac("2c-cf-67-aa-bb-cc") && is_pi_mac("28:cd:c1:00:00:01"),
        "the MAC addresses of Raspberry Pis");
    check(!is_pi_mac("00-1a-2b-3c-4d-5e") && !is_pi_mac(""), "another MAC is not a Pi");

    const QString windows =
        "\r\nInterface: 192.168.0.100 --- 0x7\r\n"
        "  Internet Address      Physical Address      Type\r\n"
        "  192.168.0.1           a4-91-b1-00-00-01     dynamic   \r\n"
        "  192.168.0.2           dc-a6-32-11-22-33     dynamic   \r\n"
        "  192.168.0.189         e4-5f-01-aa-bb-cc     dynamic   \r\n"
        "  192.168.0.255         ff-ff-ff-ff-ff-ff     static    \r\n"
        "  224.0.0.22            01-00-5e-00-00-16     static    \r\n";
    const auto table = parse_arp_table(windows);
    check(table.size() == 4 && table[2].first == "192.168.0.189" && table[2].second == "e4:5f:01:aa:bb:cc",
        "the ARP table of Windows (" + QString::number(table.size()) + " entries)");
    const QString linux_table =
        "IP address       HW type     Flags       HW address            Mask     Device\n"
        "192.168.0.141    0x1         0x2         b8:27:eb:01:02:03     *        wlan0\n"
        "192.168.0.7      0x1         0x0         00:00:00:00:00:00     *        wlan0\n";
    const auto table2 = parse_arp_table(linux_table);
    check(table2.size() == 1 && table2[0].first == "192.168.0.141" && is_pi_mac(table2[0].second), "the ARP table of Linux");

    QString version;
    check(is_agent_answer("HTTP/1.0 200 OK\r\nContent-Type: application/json\r\n\r\n{\"ok\": true, \"agent\": \"aiplaysall-agent\", \"version\": \"0.5.3\"}", &version)
        && version == "0.5.3", "the answer of the agent counts");
    check(!is_agent_answer("HTTP/1.0 200 OK\r\n\r\n<html>router</html>"), "a web page on that port does not");
    check(!is_agent_answer("HTTP/1.0 200 OK\r\n\r\n{\"ok\": true}"), "nor another JSON");
    check(!is_agent_answer("HTTP/1.0 404 Not Found\r\n\r\n{\"ok\": true, \"agent\": \"aiplaysall-agent\"}"), "nor an error");
    check(!is_agent_answer("SSH-2.0-OpenSSH_9.2p1 Debian\r\n"), "nor something that is not HTTP");

    const uint32_t own = QHostAddress("192.168.0.100").toIPv4Address();
    const std::vector<uint32_t> around = neighbour_addresses(own, 24);
    check(around.size() == 253 && around.front() == QHostAddress("192.168.0.1").toIPv4Address()
        && around.back() == QHostAddress("192.168.0.254").toIPv4Address(), "a /24: 253 others, without .0 and .255");
    const std::vector<uint32_t> big = neighbour_addresses(QHostAddress("10.1.2.3").toIPv4Address(), 16);
    check(big.size() == 253 && (big.front() >> 8) == (QHostAddress("10.1.2.0").toIPv4Address() >> 8), "a larger network: only its /24");
    check(neighbour_addresses(QHostAddress("192.168.0.129").toIPv4Address(), 25).size() == 125, "a smaller network: only that one");
    check(is_private_ipv4(QHostAddress("192.168.0.4").toIPv4Address()) && is_private_ipv4(QHostAddress("172.20.1.1").toIPv4Address())
        && is_private_ipv4(QHostAddress("10.9.8.7").toIPv4Address()), "private networks");
    check(!is_private_ipv4(QHostAddress("8.8.8.8").toIPv4Address()) && !is_private_ipv4(QHostAddress("172.32.0.1").toIPv4Address())
        && !is_private_ipv4(QHostAddress("169.254.1.1").toIPv4Address()), "and the rest is not looked at");

    check(meant_pi_name("aiplayall.local") == PI_DEFAULT_NAME && meant_pi_name("AIPlaysAll.locl") == PI_DEFAULT_NAME
        && meant_pi_name("aiplaysall") == PI_DEFAULT_NAME, "a typo of the name of the Pi");
    check(meant_pi_name("AiPlaysAll.local").isEmpty() && meant_pi_name("192.168.0.189").isEmpty() && meant_pi_name("mypi.local").isEmpty(),
        "the name itself (in any case), an address or another name: nothing to say");

    check(probe_agents(QStringList{"127.0.0.1"}, 1, 1500, true).empty(), "a port where nothing listens: nothing found");
    return failures;
}


}
}

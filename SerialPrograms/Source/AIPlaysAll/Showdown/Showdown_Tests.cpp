/*  AIPlaysAll Pokemon Showdown: tests of what is around the player
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The WebSocket, the team, the rules, the question for an AI, and the client against
 *  a made-up server in this thread (no network but 127.0.0.1). The tests of the player:
 *  Showdown_PlayerTests.cpp.
 *
 */

#include <algorithm>
#include <functional>
#include <set>
#include <QByteArray>
#include <QEventLoop>
#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "ComputerPrograms/ComputerProgram.h"
#include "AIPlaysAll/AIPlaysAll_Scrub.h"
#include "Showdown_Client.h"
#include "Showdown_Helper.h"
#include "Showdown_Team.h"
#include "Showdown_Tests.h"
#include "Showdown_WebSocket.h"
#include "Showdown.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Showdown{


namespace{


class Test_WebSocket : public UnitTest{
public:
    Test_WebSocket() : UnitTest("AIPlaysAll::Showdown_WebSocket"){}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures;
        //  (The example of RFC 6455, 1.3.)
        failures.same(websocket_accept_key("dGhlIHNhbXBsZSBub25jZQ=="), "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=", "the key");
        //  (Those of 5.7.)
        failures.same(websocket_frame(WebSocketOpcode::TEXT, "Hello", std::nullopt), std::string("\x81\x05Hello"), "a frame");
        failures.same(
            websocket_frame(WebSocketOpcode::TEXT, "Hello", 0x37fa213du),
            std::string("\x81\x85\x37\xfa\x21\x3d\x7f\x9f\x4d\x51\x58"), "a masked frame"
        );

        for (const size_t bytes : {size_t(0), size_t(1), size_t(125), size_t(126), size_t(65535), size_t(65536), size_t(200001)}){
            for (const bool masked : {false, true}){
                std::string text(bytes, 'x');
                for (size_t c = 0; c < bytes; c += 7){
                    text[c] = static_cast<char>('a' + c % 26);
                }
                const std::string frame = websocket_frame(
                    WebSocketOpcode::TEXT, text, masked ? std::optional<uint32_t>(0x01020304u) : std::nullopt
                );
                WebSocketReader reader;
                //  In pieces, as they come from a network.
                bool early = false;
                size_t at = 0;
                while (at + 1 < frame.size()){
                    const size_t piece = std::min<size_t>(bytes < 1000 ? 1 : 1000, frame.size() - 1 - at);
                    reader.add(frame.data() + at, piece);
                    at += piece;
                    early |= reader.next().has_value();
                }
                failures.check(!early, "a message of " + std::to_string(bytes) + " bytes before it was complete");
                reader.add(frame.data() + at, 1);
                const std::optional<WebSocketMessage> message = reader.next();
                failures.check(message && message->payload == text, "a message of " + std::to_string(bytes) + " bytes");
                failures.check(!reader.next(), "one message, not two");
            }
        }

        //  In parts, with a ping in between.
        {
            WebSocketReader reader;
            const std::string all =
                websocket_frame(WebSocketOpcode::TEXT, "one ", std::nullopt, false) +
                websocket_frame(WebSocketOpcode::PING, "?", std::nullopt) +
                websocket_frame(WebSocketOpcode::CONTINUATION, "two ", std::nullopt, false) +
                websocket_frame(WebSocketOpcode::CONTINUATION, "three", std::nullopt) +
                websocket_frame(WebSocketOpcode::TEXT, "next", std::nullopt);
            reader.add(all.data(), all.size());
            const std::optional<WebSocketMessage> ping = reader.next();
            const std::optional<WebSocketMessage> parts = reader.next();
            const std::optional<WebSocketMessage> next = reader.next();
            failures.check(ping && ping->opcode == WebSocketOpcode::PING && ping->payload == "?", "a ping between the parts");
            failures.check(parts && parts->opcode == WebSocketOpcode::TEXT && parts->payload == "one two three", "a message in parts");
            failures.check(next && next->payload == "next", "the message after it");
        }

        //  What is not a WebSocket's.
        const auto refused = [&](const std::string& bytes, const std::string& what){
            WebSocketReader reader;
            reader.add(bytes.data(), bytes.size());
            try{
                (void)reader.next();
                failures.check(false, "not refused: " + what);
            }catch (const ConnectionLost&){}
        };
        refused("HTTP/1.1 400 Bad Request\r\n", "an answer of HTTP");
        refused(websocket_frame(WebSocketOpcode::CONTINUATION, "x", std::nullopt), "a part without a start");
        refused(
            websocket_frame(WebSocketOpcode::TEXT, "x", std::nullopt, false) + websocket_frame(WebSocketOpcode::TEXT, "y", std::nullopt),
            "a start within the parts"
        );
        refused(std::string("\x81\x7f\x7f\xff\xff\xff\xff\xff\xff\xff", 10), "a message of 2^63 bytes");
        refused(std::string("\x89\x7e\x01\x00", 4), "a long ping");
        return failures.result();
    }
};


class Test_Team : public UnitTest{
public:
    Test_Team() : UnitTest("AIPlaysAll::Showdown_Team"){}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures;
        const std::string TEAM =
            "=== [gen9ou] A team ===\r\n"
            "\r\n"
            "Sparky (Zapdos) @ Heavy-Duty Boots  \r\n"
            "Ability: Static  \r\n"
            "Shiny: Yes  \r\n"
            "Tera Type: Steel  \r\n"
            "EVs: 252 HP / 4 SpD / 252 Spe  \r\n"
            "Timid Nature  \r\n"
            "IVs: 0 Atk  \r\n"
            "- Thunderbolt  \r\n"
            "- U-turn  \r\n"
            "\r\n"
            "Great Tusk  \r\n"
            "Ability: Protosynthesis  \r\n"
            "Level: 50  \r\n"
            "- Headlong Rush  \r\n"
            "\r\n"
            "Nidoran-F (F) @ Eviolite\r\n"
            "- Hidden Power [Ice]\r\n"
            "- Frustration\r\n";
        const PackedTeam team = pack_team(TEAM);
        failures.same(team.error, "", "a team");
        failures.check(team.pokemon == 3, "three Pokemon");
        //  (What Pokemon Showdown's own sim/teams.ts makes of the same text.)
        failures.same(
            team.packed,
            "Sparky|Zapdos|HeavyDutyBoots|Static|Thunderbolt,Uturn|Timid|252,,,,4,252||,0,,,,|S||,,,,,Steel]"
            "Great Tusk|||Protosynthesis|HeadlongRush||||||50|]"
            "Nidoran-F||Eviolite||HiddenPowerIce,Frustration|||F||||0",
            "the packed team"
        );
        failures.same(pack_team(team.packed).packed, team.packed, "a team that is packed already");
        failures.check(pack_team(team.packed).pokemon == 3, "three Pokemon in a packed team");

        const auto wrong = [&](const std::string& text, const std::string& word, const std::string& what){
            const PackedTeam out = pack_team(text);
            failures.check(
                out.packed.empty() && out.error.find(word) != std::string::npos,
                what + ": \"" + out.error + "\""
            );
        };
        wrong("  \n ", "no team", "nothing");
        wrong("Pikachu\nAbility: Static\n", "no moves", "no moves");
        wrong("Pikachu\n- Surf\nRaichu @ Life Orb\n- Surf\n", "Raichu", "no empty line between two");
        wrong("Pikachu\n- a\n- b\n- c\n- d\n- e\n", "four moves", "five moves");
        wrong("Pikachu\nEVs: 300 Spe\n- Surf\n", "EVs", "too many EVs");
        wrong("Pikachu\nIVs: 4 Luck\n- Surf\n", "IVs", "a stat that is not one");
        wrong("Pikachu\nLevel: 101\n- Surf\n", "level", "level 101");
        wrong("[{\"species\":\"Pikachu\"}]", "Import/Export", "JSON");
        wrong("=== [gen9ou] One ===\n\nPikachu\n- Surf\n\n=== [gen9ou] Two ===\n\nPikachu\n- Surf\n", "more than one", "two teams");
        std::string seven;
        for (size_t c = 0; c < 7; c++){
            seven += "Pikachu\n- Surf\n\n";
        }
        wrong(seven, "at most six", "seven Pokemon");
        return failures.result();
    }
};


class Test_Rules : public UnitTest{
public:
    Test_Rules() : UnitTest("AIPlaysAll::Showdown_Rules"){}

    virtual UnitTestResult run(Logger&, CancellableScope& scope) const override{
        Failures failures;

        const auto address = [&](const std::string& text, const std::string& socket, const std::string& page){
            const ServerAddress out = parse_address(text);
            failures.same(out.error, "", text);
            failures.same(out.socket.text(), socket, text);
            failures.same(out.page, page, text);
        };
        address("localhost:8000", "ws://localhost:8000/showdown/websocket", "http://localhost:8000");
        address(" http://192.168.1.5 ", "ws://192.168.1.5:8000/showdown/websocket", "http://192.168.1.5:8000");
        address("wss://example.org/showdown/websocket", "wss://example.org/showdown/websocket", "https://example.org");
        failures.check(!parse_address("").error.empty(), "no address");
        failures.check(!parse_address("ftp://example.org").error.empty(), "an address of something else");
        failures.check(is_official(official_address().socket.host), "the official site");
        failures.check(is_official("SIM3.psim.us") && !is_official("notpsim.us") && !is_official("localhost"), "which server is official");

        ClientSettings settings;
        settings.server = parse_address("localhost");
        settings.name = "Robot";
        failures.same(why_not_settings(settings), "", "a server of your own");

        //  The official site: only with a registered account, also when its address is typed as "my own server".
        for (const ServerAddress& server : {official_address(), parse_address("wss://sim3.psim.us"), parse_address("http://play.pokemonshowdown.com")}){
            ClientSettings official = settings;
            official.server = server;
            official.password = "a password";
            failures.check(why_not_settings(official).find("registered as a bot") != std::string::npos, "an account that is not registered");
            //  And the client does not even connect.
            struct Quiet : public ClientHost{
                virtual void log(const std::string&, Color) override{}
            } host;
            try{
                Client client(scope, host, official);
                client.run();
                failures.check(false, "the client went to the official site");
            }catch (const Exception& error){
                failures.check(error.message().find("registered as a bot") != std::string::npos, "why the client does not start: " + error.message());
            }
            official.registered_bot = true;
            failures.same(why_not_settings(official), "", "an account that is registered");
            official.password.clear();
            failures.check(!why_not_settings(official).empty(), "no password");
        }

        const auto wrong = [&](const std::function<void(ClientSettings&)>& change, const std::string& what){
            ClientSettings other = settings;
            change(other);
            failures.check(!why_not_settings(other).empty(), "not refused: " + what);
        };
        wrong([](ClientSettings& s){ s.name = " - "; }, "no name");
        wrong([](ClientSettings& s){ s.name = "ThisNameIsTooLongForIt"; }, "a long name");
        wrong([](ClientSettings& s){ s.name = "Robot,0"; }, "a comma in the name");
        wrong([](ClientSettings& s){ s.job = Job::LADDER; }, "the ladder without a format");
        wrong([](ClientSettings& s){ s.job = Job::CHALLENGE; s.format = "gen9randombattle"; }, "nobody to challenge");
        wrong([](ClientSettings& s){ s.job = Job::CHALLENGE; s.format = "gen9randombattle"; s.foe = "robot"; }, "a challenge of itself");
        wrong([](ClientSettings& s){ s.format = "gen9ou"; }, "a format that needs a team");
        wrong([](ClientSettings& s){ s.format = "gen9randomdoublesbattle"; }, "double battles");

        const auto declined = [&](const ClientSettings& s, const std::string& from, const std::string& format, bool random_team){
            return !why_decline(s, from, format, random_team).empty();
        };
        failures.check(!declined(settings, "Ann", "gen9randombattle", true), "a random battle is accepted");
        failures.check(declined(settings, "Ann", "gen9randomdoublesbattle", true), "a double battle is declined");
        failures.check(declined(settings, "Ann", "gen9randombattle@@@inversemod", true), "rules of their own are declined");
        failures.check(declined(settings, "Ann", "gen9ou", false), "a format that needs a team is declined without one");
        settings.allowed = {"Bob K.", "Cas"};
        failures.check(declined(settings, "Ann", "gen9randombattle", true), "a name that is not on the list");
        failures.check(!declined(settings, "bobk", "gen9randombattle", true), "a name that is on the list");
        settings.allowed.clear();
        settings.format = "gen8randombattle";
        failures.check(declined(settings, "Ann", "gen9randombattle", true), "another format than the chosen one");

        //  The page of the program can be made, and its password does not get into a log.
        failures.check(make_battle_ai() != nullptr, "the page of the program");
        failures.check(!scrub_private_text("\"PASSWORD\": \"a b c\"").contains("a b c"), "the password in the settings");
        return failures.result();
    }
};


class Test_Helper : public UnitTest{
public:
    Test_Helper() : UnitTest("AIPlaysAll::Showdown_Helper"){}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures;
        Decision decision;
        decision.options = {
            {"move 1", "Earthquake", 0.5, 0.62},
            {"switch 3", "Switch to Pikachu", 0.1, 0.30},
            {"move 2", "Protect", 0.3, 0.60},
        };
        const std::vector<size_t> options = options_to_ask(decision);
        failures.check(options == std::vector<size_t>{0, 2}, "the option that is clearly worse is not asked");
        const std::string question = helper_question("Turn 4.", decision, options);
        failures.check(question.find("1. Earthquake (wins 62%") != std::string::npos, "the first option: " + question);
        failures.check(question.find("2. Protect (wins 60%") != std::string::npos, "the second option: " + question);
        failures.check(question.find("Pikachu") == std::string::npos, "not the third: " + question);

        const std::optional<HelperPick> pick = read_pick("{\"option\":2,\"reason\":\"It  wants\\nto attack.\"}", options);
        failures.check(pick && pick->option == 2 && pick->reason == "It wants to attack.", "an answer");
        failures.check(read_pick("{\"option\":\"1\"}", options).value_or(HelperPick{9, ""}).option == 0, "a number as text");
        failures.check(!read_pick("{\"option\":3,\"reason\":\"\"}", options), "an option that was not given");
        failures.check(!read_pick("{\"option\":0}", options) && !read_pick("move 1", options), "no option");

        decision.options.resize(2);
        failures.check(options_to_ask(decision).size() == 1, "nothing to ask");
        return failures.result();
    }
};



//  A server on 127.0.0.1, in the thread of the test: the client's own waiting lets it work.
class MadeUpServer{
public:
    //  Messages of the client, and one empty message for each new connection.
    std::function<void(const std::string&)> on_message;
    //  The last login that was asked for.
    std::string login;
    size_t connections = 0;
    bool pong = false;

    MadeUpServer(){
        QObject::connect(&m_server, &QTcpServer::newConnection, &m_server, [this]{ accept(); });
        m_server.listen(QHostAddress::LocalHost);
    }
    std::string address() const{
        return "127.0.0.1:" + std::to_string(m_server.serverPort());
    }
    void send(const std::string& text){
        if (m_client != nullptr){
            //  In two parts, with a ping in between.
            const size_t half = text.size() / 2;
            write(websocket_frame(WebSocketOpcode::TEXT, text.substr(0, half), std::nullopt, false));
            write(websocket_frame(WebSocketOpcode::PING, "hello", std::nullopt));
            write(websocket_frame(WebSocketOpcode::CONTINUATION, text.substr(half), std::nullopt));
        }
    }
    void hang_up(){
        if (m_client != nullptr){
            QTcpSocket* const client = m_client;
            m_client = nullptr;
            client->disconnectFromHost();
        }
    }

private:
    void write(const std::string& bytes){
        m_client->write(bytes.data(), static_cast<qint64>(bytes.size()));
    }
    void accept(){
        while (QTcpSocket* const socket = m_server.nextPendingConnection()){
            const auto start = std::make_shared<QByteArray>();
            QObject::connect(socket, &QTcpSocket::readyRead, socket, [this, socket, start]{ read(socket, *start); });
        }
    }
    void read(QTcpSocket* socket, QByteArray& start){
        const QByteArray bytes = socket->readAll();
        if (socket == m_client){
            m_reader.add(bytes.constData(), static_cast<size_t>(bytes.size()));
            messages();
            return;
        }
        start += bytes;
        const qsizetype end = start.indexOf("\r\n\r\n");
        if (end < 0){
            return;
        }
        if (start.startsWith("POST")){
            const QByteArray body = start.mid(end + 4);
            const QByteArray lengths = start.left(end).toLower();
            const qsizetype at = lengths.indexOf("content-length:");
            const qsizetype line = lengths.indexOf("\r\n", at);
            const int length = lengths.mid(at + 15, line < 0 ? -1 : line - at - 15).trimmed().toInt();
            if (body.size() < length){
                return;
            }
            login = body.toStdString();
            const QByteArray answer = "]{\"actionsuccess\":true,\"assertion\":\"word,of,the;server\"}";
            socket->write(
                "HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nConnection: close\r\nContent-Length: " +
                QByteArray::number(answer.size()) + "\r\n\r\n" + answer
            );
            socket->disconnectFromHost();
            return;
        }
        const QByteArray name = "Sec-WebSocket-Key: ";
        const qsizetype key = start.indexOf(name) + name.size();
        const std::string accept_key = websocket_accept_key(start.mid(key, start.indexOf("\r\n", key) - key).toStdString());
        m_client = socket;
        m_reader = WebSocketReader();
        connections++;
        write("HTTP/1.1 101 Switching Protocols\r\nupgrade: WebSocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: " + accept_key + "\r\n\r\n");
        on_message("");
    }
    void messages(){
        while (m_client != nullptr){
            const std::optional<WebSocketMessage> message = m_reader.next();
            if (!message){
                return;
            }
            if (message->opcode == WebSocketOpcode::TEXT){
                on_message(message->payload);
            }else if (message->opcode == WebSocketOpcode::PONG){
                pong = message->payload == "hello";
            }
        }
    }

    //  Before the server: see WebSocket::Data.
    QEventLoop m_first_loop;
    QTcpServer m_server;
    QTcpSocket* m_client = nullptr;
    WebSocketReader m_reader;
};


const char* const ROOM = "battle-gen9randombattle-7";

//  The start of a battle, as the server sends it.
std::string battle_start(){
    return std::string(">") + ROOM + "\n"
        "|init|battle\n"
        "|title|Robot vs. Ann\n"
        "|j|\xe2\x98\x86Robot\n"
        "|t:|1798445634\n"
        "|gametype|singles\n"
        "|player|p1|Robot|265|\n"
        "|player|p2|Ann|266|\n"
        "|gen|9\n"
        "|tier|[Gen 9] Random Battle\n"
        "|rule|HP Percentage Mod: HP is shown in percentages\n"
        "|\n"
        "|t:|1798445634\n"
        "|teamsize|p1|2\n"
        "|teamsize|p2|2\n"
        "|start\n"
        "|switch|p1a: Basculin|Basculin, L86, M|261/261\n"
        "|switch|p2a: Dragapult|Dragapult, L77, M|100/100\n"
        "|turn|1";
}
std::string battle_request(int number){
    return std::string(">") + ROOM + "\n"
        "|request|{\"active\":[{\"moves\":["
        "{\"move\":\"Wave Crash\",\"id\":\"wavecrash\",\"pp\":16,\"maxpp\":16,\"target\":\"normal\",\"disabled\":false},"
        "{\"move\":\"Flip Turn\",\"id\":\"flipturn\",\"pp\":32,\"maxpp\":32,\"target\":\"normal\",\"disabled\":false}"
        "],\"canTerastallize\":\"Water\"}],\"side\":{\"name\":\"Robot\",\"id\":\"p1\",\"pokemon\":["
        "{\"ident\":\"p1: Basculin\",\"details\":\"Basculin, L86, M\",\"condition\":\"261/261\",\"active\":true,"
        "\"stats\":{\"atk\":207,\"def\":161,\"spa\":187,\"spd\":144,\"spe\":218},\"moves\":[\"wavecrash\",\"flipturn\"],"
        "\"baseAbility\":\"adaptability\",\"item\":\"choiceband\",\"pokeball\":\"pokeball\",\"ability\":\"adaptability\","
        "\"commanding\":false,\"reviving\":false,\"teraType\":\"Water\",\"terastallized\":\"\"},"
        "{\"ident\":\"p1: Kingambit\",\"details\":\"Kingambit, L74, F\",\"condition\":\"270/270\",\"active\":false,"
        "\"stats\":{\"atk\":243,\"def\":221,\"spa\":132,\"spd\":169,\"spe\":117},\"moves\":[\"kowtowcleave\",\"suckerpunch\",\"ironhead\",\"swordsdance\"],"
        "\"baseAbility\":\"supremeoverlord\",\"item\":\"leftovers\",\"pokeball\":\"pokeball\",\"ability\":\"supremeoverlord\","
        "\"commanding\":false,\"reviving\":false,\"teraType\":\"Dark\",\"terastallized\":\"\"}"
        "]},\"rqid\":" + std::to_string(number) + "}";
}

class Test_Client : public UnitTest{
public:
    Test_Client() : UnitTest("AIPlaysAll::Showdown_Client"){}

    virtual UnitTestResult run(Logger& logger, CancellableScope& parent) const override{
        Failures failures;
        CancellableHolder<CancellableScope> scope(parent);
        MadeUpServer server;
        //  Whatever goes wrong: the test ends.
        QTimer limit;
        limit.setSingleShot(true);
        QObject::connect(&limit, &QTimer::timeout, &limit, [&]{ scope.cancel(nullptr); });
        limit.start(60000);

        std::vector<std::string> said;
        std::vector<std::string> choices;
        const std::string choose = std::string(ROOM) + "|/choose ";
        server.on_message = [&](const std::string& message){
            if (message.empty()){
                server.send("|updateuser| Guest 1|0|1|{}\n|formats|,1|S/V Singles|[Gen 9] Random Battle,f|[Gen 9] Random Doubles Battle,f|[Gen 9] OU,e");
                server.send("|challstr|4|abc");
                return;
            }
            said.emplace_back(message);
            if (message == "|/trn Robot,0,word,of,the;server"){
                server.send("|updateuser| Robot|1|1|{}");
                if (server.connections == 2){
                    //  The battle that was going on, from its start, and then what is asked now.
                    server.send("|updatesearch|{\"searching\":[],\"games\":{\"" + std::string(ROOM) + "\":\"[Gen 9] Random Battle\"}}");
                    server.send(battle_start());
                    server.send(battle_request(5));
                }
            }else if (message == "|/utm null" && server.connections == 1){
                server.send("|pm| Ann| Robot|/challenge gen9randomdoublesbattle|gen9randomdoublesbattle|||");
            }else if (message == "|/reject Ann"){
                server.send("|pm| Ann| Robot|/challenge gen9randombattle|gen9randombattle|||");
            }else if (message == "|/accept Ann"){
                server.send("|pm| Ann| Robot|/challenge");
                server.send(battle_start());
                server.send(battle_request(3));
            }else if (message.starts_with(choose)){
                choices.emplace_back(message.substr(choose.size()));
                if (choices.size() == 1){
                    server.send(std::string(">") + ROOM + "\n|error|[Invalid choice] Can't move: not that one");
                }else if (choices.size() == 2){
                    server.hang_up();
                }else{
                    server.send(std::string(">") + ROOM + "\n|\n|win|Robot");
                }
            }
        };

        struct Host : public ClientHost{
            Logger& logger;
            size_t started = 0;
            size_t ended = 0;
            size_t won = 0;
            std::string link;
            explicit Host(Logger& p_logger) : logger(p_logger){}
            virtual void log(const std::string& text, Color color) override{ logger.log(text, color); }
            virtual void battle_started(const std::string&, const std::string& p_link) override{
                started++;
                link = p_link;
            }
            virtual void battle_ended(const BattleResult& result) override{
                ended++;
                won += result.won ? 1 : 0;
            }
        } host(logger);

        ClientSettings settings;
        settings.server = parse_address(server.address());
        settings.login_url = "http://" + server.address() + "/api/login";
        settings.always_log_in = true;
        settings.name = "Robot";
        settings.password = "a & b";
        settings.battles = 1;
        settings.message_gap_ms = 0;
        settings.reconnect_ms = 10;
        settings.player.seconds = 0.2;
        settings.player.threads = 1;
        try{
            Client client(scope, host, settings);
            client.run();
            failures.check(client.battles() == 1, "one battle");
        }catch (const Exception& error){
            failures.check(false, std::string(error.name()) + ": " + error.message());
        }

        std::string all;
        for (const std::string& message : said){
            all += "  " + message + "\n";
        }
        failures.same(server.login, "name=Robot&pass=a%20%26%20b&challstr=4%7Cabc", "the login");
        failures.check(server.pong, "the answer to a ping");
        failures.check(server.connections == 2, "connected again after the connection was lost");
        failures.check(std::count(said.begin(), said.end(), "|/reject Ann") == 1, "the double battle is declined:\n" + all);
        failures.check(std::count(said.begin(), said.end(), "|/accept Ann") == 1, "the challenge is accepted:\n" + all);
        failures.check(said.empty() || said.back() == std::string("|/leave ") + ROOM, "it leaves the battle at the end:\n" + all);
        const std::set<std::string> POSSIBLE{
            "move 1", "move 2", "move 1 terastallize", "move 2 terastallize", "switch 2",
        };
        failures.check(choices.size() == 3, "three choices:\n" + all);
        for (size_t c = 0; c < choices.size(); c++){
            const std::string number = c < 2 ? "|3" : "|5";
            const std::string& choice = choices[c];
            failures.check(
                choice.ends_with(number) && POSSIBLE.count(choice.substr(0, choice.size() - number.size())) != 0,
                "the choice \"" + choice + "\""
            );
        }
        failures.check(choices.size() < 2 || choices[0] != choices[1], "a choice that was refused is not made again:\n" + all);
        failures.check(host.started == 1 && host.ended == 1 && host.won == 1, "one battle started, ended and was won");
        failures.same(host.link, "http://" + server.address() + "/" + ROOM, "the link to the battle");

        //  Stopped while it waits for a challenge.
        {
            CancellableHolder<CancellableScope> stopped(static_cast<CancellableScope&>(scope));
            server.on_message = [&](const std::string& message){
                if (message.empty()){
                    server.send("|challstr|4|abc");
                }else if (message.starts_with("|/trn")){
                    server.send("|updateuser| Robot|1|1|{}");
                }else if (message.starts_with("|/utm")){
                    stopped.cancel(nullptr);
                }
            };
            bool cancelled = false;
            try{
                Client client(stopped, host, settings);
                client.run();
            }catch (const OperationCancelledException&){
                cancelled = true;
            }catch (const Exception& error){
                failures.check(false, std::string("stopped: ") + error.name() + ": " + error.message());
            }
            failures.check(cancelled, "it stops when the program is stopped");
        }
        return failures.result();
    }
};


}   //  namespace


void add_tests_Showdown(UnitTestDatabase& database){
    database.add<Test_WebSocket>();
    database.add<Test_Team>();
    database.add<Test_Rules>();
    database.add<Test_Helper>();
    database.add<Test_Client>();
    add_player_tests(database);
}


}
}
}

/*  AIPlaysAll AI Plays: what the program knows of one game by itself
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include <QByteArray>
#include <QJsonDocument>
#include <QJsonObject>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "ClaudePlays_AnyGame.h"
#include "ClaudePlays_Expert.h"
#include "ClaudePlays_BrilliantDiamond.h"
#include "ClaudePlays_LegendsArceus.h"
#include "ClaudePlays_LegendsZA.h"
#include "ClaudePlays_LetsGo.h"
#include "ClaudePlays_RubySapphireEmerald.h"
#include "ClaudePlays_ScarletViolet.h"
#include "ClaudePlays_ScreenExperts.h"
#include "ClaudePlays_SwordShield.h"
#include "GameBoy/ClaudePlays_GoldSilverCrystal.h"
#include "GameBoy/ClaudePlays_LinksAwakening.h"
#include "GameBoy/ClaudePlays_MarioLand.h"
#include "GameBoy/ClaudePlays_Metroid2.h"
#include "GameBoy/ClaudePlays_RedBlueYellow.h"
#include "GameBoy/ClaudePlays_TradingCardGame.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


//
//  The experts. A new one is a line here.
//

namespace{

//  Of a game whose memory can be read: null when it is another game.
using MakeGameExpert = std::unique_ptr<GameExpert> (*)(GameBus& bus, const CartridgeHeader& header);
const MakeGameExpert GAME_EXPERTS[] = {
    &make_red_blue_yellow_expert,
    &make_gold_silver_crystal_expert,
    &make_mario_land_expert,
    &make_links_awakening_expert,
    &make_metroid2_expert,
    &make_trading_card_game_expert,
};

//  Of a game that is only seen, by the page of the program.
struct ScreenExpert{
    GameId game;
    std::unique_ptr<GameExpert> (*make)();
};
const ScreenExpert SCREEN_EXPERTS[] = {
    {GameId::SUIKA_GAME, &make_suika_expert},
    {GameId::BALATRO, &make_balatro_expert},
    {GameId::LETS_GO, &make_lets_go_expert},
    {GameId::SWORD_SHIELD, &make_sword_shield_expert},
    {GameId::BRILLIANT_DIAMOND_SHINING_PEARL, &make_brilliant_diamond_expert},
    {GameId::LEGENDS_ARCEUS, &make_legends_arceus_expert},
    {GameId::SCARLET_VIOLET, &make_scarlet_violet_expert},
    {GameId::LEGENDS_ZA, &make_legends_za_expert},
    {GameId::RUBY_SAPPHIRE_EMERALD, &make_ruby_sapphire_emerald_expert},
};

}   //  namespace

std::unique_ptr<GameExpert> make_game_expert(GameBus& bus, const CartridgeHeader& header){
    for (const MakeGameExpert make : GAME_EXPERTS){
        std::unique_ptr<GameExpert> expert = make(bus, header);
        if (expert){
            return expert;
        }
    }
    return nullptr;
}
std::unique_ptr<GameExpert> make_screen_expert(GameId game){
    for (const ScreenExpert& expert : SCREEN_EXPERTS){
        if (expert.game == game){
            return expert.make();
        }
    }
    return nullptr;
}



//
//  The memory, and the cartridge.
//

uint8_t GameBus::read8(uint32_t address){
    const std::vector<uint8_t> bytes = read(address, 1);
    return bytes.empty() ? (uint8_t)0 : bytes[0];
}
uint16_t GameBus::read16(uint32_t address){
    const std::vector<uint8_t> bytes = read(address, 2);
    return bytes.size() < 2 ? (uint16_t)0 : (uint16_t)(bytes[0] | (bytes[1] << 8));
}

namespace{

//  Of the header, up to the first zero, without the spaces at its end. A byte
//  that is no letter ends it too.
std::string header_text(const std::vector<uint8_t>& bytes, size_t at, size_t length){
    std::string text;
    for (size_t c = at; c < at + length && c < bytes.size(); c++){
        if (bytes[c] < 0x20 || bytes[c] > 0x7e){
            break;
        }
        text += (char)bytes[c];
    }
    while (!text.empty() && text.back() == ' '){
        text.pop_back();
    }
    return text;
}
//  "AAUE": a kind of cartridge, two for the game, one for the country.
bool is_code(const std::string& text){
    return
        text.size() == 4 &&
        std::string("ABCHKV").find(text[0]) != std::string::npos &&
        std::all_of(text.begin(), text.end(), [](char ch){
            return (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9');
        });
}

const uint32_t GAME_BOY_HEADER = 0x0100;
const size_t GAME_BOY_HEADER_BYTES = 0x50;

//  False: this is no Game Boy game. "sure": its first bytes are those of one
//  too, besides the checksum of the header.
bool read_game_boy(const std::vector<uint8_t>& bytes, CartridgeHeader& header, bool& sure){
    if (bytes.size() < GAME_BOY_HEADER_BYTES){
        return false;
    }
    uint8_t check = 0;
    for (size_t c = 0x34; c < 0x4d; c++){
        check = (uint8_t)(check - bytes[c] - 1);
    }
    if (check != bytes[0x4d]){
        return false;
    }
    header = CartridgeHeader();
    header.game_boy = true;
    //  A Game Boy Color game says so in the last byte of the title. The newer
    //  ones have a code of four letters before that.
    const bool color = (bytes[0x43] & 0x80) != 0;
    if (color){
        const std::string code = header_text(bytes, 0x3f, 4);
        if (is_code(code)){
            header.code = code;
        }
    }
    header.title = header_text(bytes, 0x34, !header.code.empty() ? 11 : color ? 15 : 16);
    header.destination = bytes[0x4a];
    header.version = bytes[0x4c];
    header.checksum = (uint16_t)((bytes[0x4e] << 8) | bytes[0x4f]);
    sure = bytes[0x04] == 0xce && bytes[0x05] == 0xed && bytes[0x06] == 0x66 && bytes[0x07] == 0x66;
    return true;
}

const uint32_t ADVANCE_HEADER = 0x080000a0;
const size_t ADVANCE_HEADER_BYTES = 0x1e;

bool read_advance(const std::vector<uint8_t>& bytes, CartridgeHeader& header){
    //  (0x96 is in every one of them.)
    if (bytes.size() < ADVANCE_HEADER_BYTES || bytes[0x12] != 0x96){
        return false;
    }
    uint8_t check = 0;
    for (size_t c = 0; c < 0x1d; c++){
        check = (uint8_t)(check - bytes[c]);
    }
    if ((uint8_t)(check - 0x19) != bytes[0x1d]){
        return false;
    }
    header = CartridgeHeader();
    header.title = header_text(bytes, 0, 12);
    header.code = header_text(bytes, 0x0c, 4);
    header.version = bytes[0x1c];
    //  (There is no byte for it: the country is the last letter of the code.)
    header.destination = header.code.size() == 4 && header.code[3] == 'J' ? (uint8_t)0 : (uint8_t)1;
    return true;
}

}   //  namespace

CartridgeHeader read_cartridge_header(GameBus& bus){
    CartridgeHeader header;
    bool sure = false;
    const bool game_boy = read_game_boy(bus.read(GAME_BOY_HEADER, GAME_BOY_HEADER_BYTES), header, sure);
    if (sure){
        return header;
    }
    //  A Game Boy Advance has the program of the console itself at that place,
    //  whose bytes could add up by chance. (A bridge.lua refuses this address
    //  on a Game Boy.)
    try{
        CartridgeHeader advance;
        if (read_advance(bus.read(ADVANCE_HEADER, ADVANCE_HEADER_BYTES), advance)){
            return advance;
        }
    }catch (ConnectionException&){
        if (!game_boy){
            throw;
        }
    }
    return header;
}


std::vector<uint8_t> MadeUpBus::read(uint32_t address, size_t bytes){
    std::vector<uint8_t> ret(bytes, 0);
    for (size_t c = 0; c < bytes && (uint64_t)address + c < m_bytes.size(); c++){
        ret[c] = m_bytes[address + c];
    }
    return ret;
}
std::vector<uint8_t> MadeUpBus::read_bank(uint16_t bank, uint16_t address, size_t bytes){
    if (m_banks.empty()){
        //  As an emulator that cannot.
        return {};
    }
    std::vector<uint8_t> ret(bytes, 0);
    //  (What was set last counts.)
    for (const Bank& part : m_banks){
        if (part.bank != bank){
            continue;
        }
        for (size_t c = 0; c < part.bytes.size(); c++){
            const size_t at = (size_t)part.address + c;
            if (at >= address && at - address < bytes){
                ret[at - address] = part.bytes[c];
            }
        }
    }
    return ret;
}
void MadeUpBus::set8(uint32_t address, uint8_t value){
    if (address < m_bytes.size()){
        m_bytes[address] = value;
    }
}
void MadeUpBus::set16(uint32_t address, uint16_t value){
    set8(address, (uint8_t)(value & 0xff));
    set8(address + 1, (uint8_t)(value >> 8));
}
void MadeUpBus::set(uint32_t address, const std::vector<uint8_t>& bytes){
    for (size_t c = 0; c < bytes.size(); c++){
        set8((uint32_t)(address + c), bytes[c]);
    }
}
void MadeUpBus::set_bank(uint16_t bank, uint16_t address, const std::vector<uint8_t>& bytes){
    m_banks.push_back(Bank{bank, address, bytes});
}



//
//  Tests.
//

namespace{

//  The header of a made-up Game Boy game at 0x0100. "code": four letters at the
//  end of the title. "first_bytes": those of a real one.
std::vector<uint8_t> made_up_header(
    const std::string& title, const std::string& code, uint8_t color, uint8_t version, uint16_t checksum,
    bool first_bytes = true
){
    std::vector<uint8_t> bytes(GAME_BOY_HEADER_BYTES, 0);
    if (first_bytes){
        const uint8_t mark[] = {0xce, 0xed, 0x66, 0x66};
        std::copy(std::begin(mark), std::end(mark), bytes.begin() + 0x04);
    }
    for (size_t c = 0; c < title.size() && c < 16; c++){
        bytes[0x34 + c] = (uint8_t)title[c];
    }
    for (size_t c = 0; c < code.size() && c < 4; c++){
        bytes[0x3f + c] = (uint8_t)code[c];
    }
    if (color != 0){
        bytes[0x43] = color;
    }
    bytes[0x4a] = 1;
    bytes[0x4c] = version;
    uint8_t check = 0;
    for (size_t c = 0x34; c < 0x4d; c++){
        check = (uint8_t)(check - bytes[c] - 1);
    }
    bytes[0x4d] = check;
    bytes[0x4e] = (uint8_t)(checksum >> 8);
    bytes[0x4f] = (uint8_t)(checksum & 0xff);
    return bytes;
}

//  A made-up Game Boy Advance: "console" at 0x0100, where its own program is.
class AdvanceBus : public GameBus{
public:
    explicit AdvanceBus(std::vector<uint8_t> console) : m_console(std::move(console)){}
    virtual std::vector<uint8_t> read(uint32_t address, size_t bytes) override{
        std::vector<uint8_t> header(ADVANCE_HEADER_BYTES, 0);
        const std::string text = "MADE UP GAMEAMUJ01";
        std::copy(text.begin(), text.end(), header.begin());
        header[0x12] = 0x96;
        header[0x1c] = 1;
        uint8_t check = 0;
        for (size_t c = 0; c < 0x1d; c++){
            check = (uint8_t)(check - header[c]);
        }
        header[0x1d] = (uint8_t)(check - 0x19);
        std::vector<uint8_t> ret(bytes, 0);
        for (size_t c = 0; c < bytes; c++){
            const uint32_t at = (uint32_t)(address + c);
            if (at >= ADVANCE_HEADER && at < ADVANCE_HEADER + header.size()){
                ret[c] = header[at - ADVANCE_HEADER];
            }else if (at >= GAME_BOY_HEADER && at < GAME_BOY_HEADER + m_console.size()){
                ret[c] = m_console[at - GAME_BOY_HEADER];
            }
        }
        return ret;
    }
    virtual std::vector<uint8_t> read_bank(uint16_t, uint16_t, size_t) override{
        return {};
    }

private:
    const std::vector<uint8_t> m_console;
};


class Test_ExpertHeader : public UnitTest{
public:
    Test_ExpertHeader()
        : UnitTest("AIPlaysAll::ClaudePlays Expert - the header of the cartridge")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        struct Case{
            std::string name;
            std::vector<uint8_t> bytes;
            bool game_boy;
            std::string title;
            std::string code;
            uint8_t version;
            uint16_t checksum;
        };
        std::vector<uint8_t> broken = made_up_header("MADE UP", "", 0, 0, 0x1234);
        broken[0x35] = 'X';
        const Case cases[] = {
            {"a first game", made_up_header("MADE UP GAME  ", "", 0, 1, 0xabcd), true, "MADE UP GAME", "", 1, 0xabcd},
            {"a title of all 16 letters", made_up_header("ABCDEFGHIJKLMNOP", "", 0, 0, 1), true, "ABCDEFGHIJKLMNOP", "", 0, 1},
            {"a color game with a code", made_up_header("MADE_UPGOLD", "AMUE", 0x80, 0, 2), true, "MADE_UPGOLD", "AMUE", 0, 2},
            {"a color game with a short title", made_up_header("ZED", "AZLE", 0xc0, 0, 2), true, "ZED", "AZLE", 0, 2},
            {"a color game with a long title", made_up_header("MADE UP YELLOW", "", 0x80, 0, 3), true, "MADE UP YELLOW", "", 0, 3},
            {"without the first bytes", made_up_header("MADE UP", "", 0, 0, 4, false), true, "MADE UP", "", 0, 4},
            {"a wrong checksum", broken, false, "", "", 0, 0},
            {"nothing", std::vector<uint8_t>(GAME_BOY_HEADER_BYTES, 0), false, "", "", 0, 0},
            {"no cartridge", std::vector<uint8_t>(GAME_BOY_HEADER_BYTES, 0xff), false, "", "", 0, 0},
        };
        for (const Case& item : cases){
            MadeUpBus bus;
            bus.set(GAME_BOY_HEADER, item.bytes);
            const CartridgeHeader header = read_cartridge_header(bus);
            if (header.game_boy != item.game_boy || header.title != item.title || header.code != item.code ||
                header.version != item.version || header.checksum != item.checksum
            ){
                return item.name + ": \"" + header.title + "\" \"" + header.code + "\" " + std::to_string(header.checksum);
            }
        }
        //  The console's own program can look like a header by chance.
        for (const std::vector<uint8_t>& console : {std::vector<uint8_t>(), made_up_header("CHANCE", "", 0, 0, 0, false)}){
            AdvanceBus bus(console);
            const CartridgeHeader header = read_cartridge_header(bus);
            if (header.game_boy || header.title != "MADE UP GAME" || header.code != "AMUJ" || header.version != 1 ||
                header.destination != 0
            ){
                return "a Game Boy Advance game: \"" + header.title + "\" \"" + header.code + "\"";
            }
        }
        return true;
    }
};

class Test_ExpertMadeUpBus : public UnitTest{
public:
    Test_ExpertMadeUpBus()
        : UnitTest("AIPlaysAll::ClaudePlays Expert - made-up memory")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        MadeUpBus bus;
        bus.set8(0xc000, 0x12);
        bus.set16(0xc001, 0x3456);
        bus.set(0xfffe, {1, 2, 3});
        if (bus.read8(0xc000) != 0x12 || bus.read16(0xc001) != 0x3456 || bus.read(0xc000, 3) != std::vector<uint8_t>{0x12, 0x56, 0x34}){
            return "a byte and a word";
        }
        if (bus.read(0xfffe, 4) != std::vector<uint8_t>{1, 2, 0, 0}){
            return "past the end";
        }
        if (!bus.read_bank(1, 0x4000, 2).empty()){
            return "without banks it cannot read one";
        }
        bus.set_bank(3, 0x4002, {7, 8});
        bus.set_bank(3, 0x4003, {9});
        if (bus.read_bank(3, 0x4001, 4) != std::vector<uint8_t>{0, 7, 9, 0} || bus.read_bank(2, 0x4002, 1) != std::vector<uint8_t>{0}){
            return "a bank";
        }
        return true;
    }
};

//  Every expert that is made for a header of its game: a name, instructions,
//  and tools that the AI can tell from the others.
class Test_Experts : public UnitTest{
public:
    Test_Experts()
        : UnitTest("AIPlaysAll::ClaudePlays Expert - the experts, their names and tools")
    {}

    static std::string wrong_with(GameExpert& expert){
        const std::string name = expert.name();
        if (name.empty() || expert.instructions().empty()){
            return "an expert without a name or instructions: " + name;
        }
        if (expert.instructions().size() > 6000){
            return name + ": its instructions are too long";
        }
        AnyGameOptions options;
        options.allow_save = true;
        options.go_back = true;
        std::set<std::string> taken;
        for (const PlayTool& tool : any_game_tools(game_boy_advance_layout(), options, true)){
            taken.insert(tool.name);
        }
        for (const PlayTool& tool : session_tools()){
            taken.insert(tool.name);
        }
        for (const PlayTool& tool : expert.tools()){
            if (!taken.insert(tool.name).second){
                return name + ": its tool " + tool.name + " has the name of another one";
            }
            if (tool.description.empty()){
                return name + ": its tool " + tool.name + " says nothing";
            }
            QJsonParseError error;
            const QJsonObject schema = QJsonDocument::fromJson(
                QByteArray(tool.input_schema.data(), (qsizetype)tool.input_schema.size()), &error
            ).object();
            if (error.error != QJsonParseError::NoError || schema.value("type").toString() != "object" ||
                !schema.value("properties").isObject()
            ){
                return name + ": the input of its tool " + tool.name + " is no JSON schema of an object";
            }
        }
        return "";
    }

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        struct Case{
            std::string title;
            std::string code;
            uint8_t color;
        };
        const Case cases[] = {
            {"POKEMON RED", "", 0},
            {"POKEMON BLUE", "", 0},
            {"POKEMON YELLOW", "", 0x80},
            {"POKEMON_GLD", "AAUE", 0x80},
            {"POKEMON_SLV", "AAXE", 0x80},
            {"PM_CRYSTAL", "BYTE", 0xc0},
            {"SUPER MARIOLAND", "", 0},
            {"ZELDA", "", 0},
            {"ZELDA", "AZLE", 0x80},
            {"METROID2", "", 0},
            {"POKECARD", "AXQE", 0x80},
        };
        std::set<std::string> names;
        for (const Case& item : cases){
            MadeUpBus bus;
            bus.set(GAME_BOY_HEADER, made_up_header(item.title, item.code, item.color, 0, 0));
            const CartridgeHeader header = read_cartridge_header(bus);
            if (!header.game_boy || header.title != item.title || header.code != item.code){
                return "the header of " + item.title;
            }
            const std::unique_ptr<GameExpert> expert = make_game_expert(bus, header);
            if (expert){
                const std::string wrong = wrong_with(*expert);
                if (!wrong.empty()){
                    return wrong;
                }
                names.insert(expert->name());
            }else if (item.title == "SUPER MARIOLAND"){
                return "no expert for " + item.title;
            }
        }
        MadeUpBus bus;
        bus.set(GAME_BOY_HEADER, made_up_header("ANOTHER GAME", "", 0, 0, 0));
        if (make_game_expert(bus, read_cartridge_header(bus)) || make_game_expert(bus, CartridgeHeader())){
            return "an expert for a game that nobody knows";
        }
        for (const ScreenExpert& item : SCREEN_EXPERTS){
            const std::unique_ptr<GameExpert> expert = make_screen_expert(item.game);
            if (!expert){
                return "no expert for the page of a game";
            }
            const std::string wrong = wrong_with(*expert);
            if (!wrong.empty()){
                return wrong;
            }
            if (!names.insert(expert->name()).second){
                return "two experts have the name " + expert->name();
            }
        }
        if (make_screen_expert(GameId::OTHER_GAMES)){
            return "an expert for whatever is on the screen";
        }
        return true;
    }
};

}   //  namespace

void add_tests_Expert(UnitTestDatabase& database){
    database.add<Test_ExpertHeader>();
    database.add<Test_ExpertMadeUpBus>();
    database.add<Test_Experts>();
}


}
}
}

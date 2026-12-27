/*  AIPlaysAll AI Plays: tests of the button that starts a Game Boy game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What a file is, by headers that are made up here: no game is needed.
 *
 */

#include <algorithm>
#include <memory>
#include <string>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll/AIPlaysAll_MgbaBuiltIn.h"
#include "ClaudePlays_EasyStart.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{

namespace{


using Kind = GameFile::Kind;

//  The header of a Game Boy cartridge. "color": the byte that says that it knows
//  the Game Boy Color.
std::vector<uint8_t> game_boy_header(const std::string& title, uint8_t color, const std::string& code = ""){
    std::vector<uint8_t> file(GAME_FILE_START, 0);
    const uint8_t mark[] = {0xCE, 0xED, 0x66, 0x66};
    std::copy(std::begin(mark), std::end(mark), file.begin() + 0x104);
    std::copy(title.begin(), title.end(), file.begin() + 0x134);
    std::copy(code.begin(), code.end(), file.begin() + 0x13F);
    if (color != 0){
        file[0x143] = color;
    }
    uint8_t check = 0;
    for (size_t c = 0x134; c < 0x14D; c++){
        check = (uint8_t)(check - file[c] - 1);
    }
    file[0x14D] = check;
    return file;
}
std::vector<uint8_t> game_boy_advance_header(const std::string& title, const std::string& code){
    std::vector<uint8_t> file(GAME_FILE_START, 0);
    file[3] = 0xEA;
    std::copy(title.begin(), title.end(), file.begin() + 0xA0);
    std::copy(code.begin(), code.end(), file.begin() + 0xAC);
    file[0xB2] = 0x96;
    uint8_t check = 0;
    for (size_t c = 0xA0; c < 0xBD; c++){
        check = (uint8_t)(check - file[c]);
    }
    file[0xBD] = (uint8_t)(check - 0x19);
    return file;
}

std::string kind_name(Kind kind){
    switch (kind){
    case Kind::NOT_A_GAME:          return "no game";
    case Kind::GAME_BOY:            return "Game Boy";
    case Kind::GAME_BOY_COLOR:      return "Game Boy Color";
    case Kind::GAME_BOY_ADVANCE:    return "Game Boy Advance";
    }
    return "?";
}
std::string words(const GameFile& game){
    return kind_name(game.kind) + " | " + game.title + " | " + game.code + " | " + game.name + " | " + game_profile(game.tile).category;
}


class Test_GameFile : public UnitTest{
public:
    Test_GameFile()
        : UnitTest("AIPlaysAll::ClaudePlays::read_game_file - what a game file is, by its header")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        struct Case{
            const char* what;
            std::vector<uint8_t> file;
            std::string expected;
        };
        std::vector<uint8_t> no_mark = game_boy_header("HOMEMADE", 0);
        no_mark[0x104] = 0;
        std::vector<uint8_t> no_check = game_boy_header("HOMEMADE", 0);
        no_check[0x14D] ^= 0x55;
        std::vector<uint8_t> neither = no_mark;
        neither[0x14D] ^= 0x55;
        std::vector<uint8_t> advance_no_check = game_boy_advance_header("HOMEMADE", "");
        advance_no_check[0xBD] ^= 0x55;
        std::vector<uint8_t> cut = game_boy_header("POKEMON RED", 0);
        cut.pop_back();

        const Case cases[] = {
            {"one of the first games", game_boy_header("POKEMON RED", 0),
                "Game Boy | POKEMON RED |  | Pok\xc3\xa9mon Red | Pok\xc3\xa9mon RBY"},
            {"a game that knows the Color", game_boy_header("POKEMON YELLOW", 0x80),
                "Game Boy Color | POKEMON YELLOW |  | Pok\xc3\xa9mon Yellow | Pok\xc3\xa9mon RBY"},
            {"a later game, with a code", game_boy_header("POKEMON_GLD", 0x80, "AAUE"),
                "Game Boy Color | POKEMON_GLD | AAUE | Pok\xc3\xa9mon Gold | Pok\xc3\xa9mon GSC"},
            {"a game for the Color only", game_boy_header("PM_CRYSTAL", 0xC0, "BYTE"),
                "Game Boy Color | PM_CRYSTAL | BYTE | Pok\xc3\xa9mon Crystal | Pok\xc3\xa9mon GSC"},
            {"a hack with a title of its own", game_boy_header("MY OWN HACK", 0),
                "Game Boy | MY OWN HACK |  |  | Game Boy"},
            {"another game that is known", game_boy_header("SUPER MARIOLAND", 0),
                "Game Boy | SUPER MARIOLAND |  | Super Mario Land | Game Boy"},
            {"a title of sixteen letters", game_boy_header("ABCDEFGHIJKLMNOP", 0),
                "Game Boy | ABCDEFGHIJKLMNOP |  |  | Game Boy"},
            {"a Game Boy Advance game", game_boy_advance_header("POKEMON EMER", "BPEE"),
                "Game Boy Advance | POKEMON EMER | BPEE | Pok\xc3\xa9mon Emerald | " +
                    game_profile(GameId::RUBY_SAPPHIRE_EMERALD).category},
            {"the same in another language", game_boy_advance_header("POKEMON EMER", "BPED"),
                "Game Boy Advance | POKEMON EMER | BPED | Pok\xc3\xa9mon Emerald | " +
                    game_profile(GameId::RUBY_SAPPHIRE_EMERALD).category},
            {"another Game Boy Advance game", game_boy_advance_header("AIPLAYSALL", "AIPT"),
                "Game Boy Advance | AIPLAYSALL | AIPT |  | Game Boy"},
            {"home-made, without the picture of the start", no_mark, "Game Boy | HOMEMADE |  |  | Game Boy"},
            {"home-made, without the checksum", no_check, "Game Boy | HOMEMADE |  |  | Game Boy"},
            {"home-made for the Advance, without the checksum", advance_no_check,
                "Game Boy Advance | HOMEMADE |  |  | Game Boy"},
            {"neither of the two", neither, "no game |  |  |  | Game Boy"},
            {"cut off", cut, "no game |  |  |  | Game Boy"},
            {"nothing", {}, "no game |  |  |  | Game Boy"},
            {"zeros", std::vector<uint8_t>(GAME_FILE_START, 0), "no game |  |  |  | Game Boy"},
            {"a zip", {'P', 'K', 3, 4, 20, 0, 0, 0}, "no game |  |  |  | Game Boy"},
            {"text", std::vector<uint8_t>(GAME_FILE_START, 'a'), "no game |  |  |  | Game Boy"},
        };
        std::string failures;
        for (const Case& item : cases){
            const std::string got = words(read_game_file(item.file));
            if (got != item.expected){
                failures += std::string(failures.empty() ? "" : "\n") + item.what + ": \"" + got + "\", expected \"" + item.expected + "\"";
            }
        }
        return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
    }
};


class Test_BuiltInPads : public UnitTest{
public:
    Test_BuiltInPads()
        : UnitTest("AIPlaysAll::ClaudePlays::pad_that_runs - without a game in the emulator, the buttons of the tile")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        if (running_builtin_mgba() != nullptr){
            return UnitTestResult(true);
        }
        std::string failures;
        for (GameId game : {GameId::RED_BLUE_YELLOW, GameId::GOLD_SILVER_CRYSTAL, GameId::GAME_BOY, GameId::ANIMAL_CROSSING_NEW_HORIZONS}){
            const GameProfile& profile = game_profile(game);
            if (pad_that_runs(profile) != profile.pad){
                failures += (failures.empty() ? "" : "\n") + profile.title;
            }
            const bool built_in = game != GameId::ANIMAL_CROSSING_NEW_HORIZONS;
            if (profile.built_in_mgba != built_in){
                failures += (failures.empty() ? "" : "\n") + profile.title + (built_in ? " is not" : " is") + " a game of the built-in emulator";
            }
        }
        return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
    }
};


}   //  namespace


void add_tests_EasyStart(UnitTestDatabase& database){
    database.add<Test_GameFile>();
    database.add<Test_BuiltInPads>();
}


}
}
}

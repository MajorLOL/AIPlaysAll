/*  AIPlaysAll AI Plays: tests of the tools for Ruby, Sapphire and Emerald
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Without the game: what the tools take and refuse, the ways over the maps, and
 *  screens drawn with the colors and at the places of the disassemblies
 *  (pret/pokeemerald, pret/pokeruby). There are no pictures of these games.
 *
 */

#include <stddef.h>
#include <stdint.h>
#include <algorithm>
#include <iterator>
#include <memory>
#include <string>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Color.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Settings.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryMapsData.h"
#include "ClaudePlays_GameRules.h"
#include "ClaudePlays_RubySapphireEmerald.h"
#include "ClaudePlays_ToolTests.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


namespace{

const GameId RSE = GameId::RUBY_SAPPHIRE_EMERALD;

const uint32_t WHITE = combine_rgb(255, 255, 255);
const uint32_t TEAL = combine_rgb(107, 165, 165);
const uint32_t TEAL_SHADOW = combine_rgb(107, 90, 115);
const uint32_t LETTER = combine_rgb(74, 74, 74);
const uint32_t LETTER_SHADOW = combine_rgb(214, 214, 206);
const uint32_t GRASS = combine_rgb(115, 198, 165);

//  A screen of 240 x 160 as a capture card gives it.
class DrawnRSE{
public:
    explicit DrawnRSE(uint32_t background)
        : m_image(240, 160)
    {
        m_image.fill(background);
    }

    void rect(size_t x, size_t y, size_t width, size_t height, uint32_t color){
        for (size_t r = y; r < y + height && r < 160; r++){
            for (size_t c = x; c < x + width && c < 240; c++){
                m_image.pixel(c, r) = color;
            }
        }
    }
    //  Something like letters, in the rows where the game's fonts have them.
    void text(size_t x, size_t y, const std::string& letters, uint32_t color, uint32_t shadow){
        for (const char ch : letters){
            if (ch != ' '){
                rect(x + 1, y + 4, 5, 9, shadow);
                rect(x, y + 3, 1, 9, color);
                rect(x + 4, y + 3, 1, 9, color);
                rect(x, y + 6, 5, 1, color);
            }
            x += 6;
        }
    }
    //  A window of tiles, its frame on the outer ones.
    void window(size_t x0, size_t y0, size_t x1, size_t y1){
        rect(x0 * 8, y0 * 8, (x1 - x0 + 1) * 8, (y1 - y0 + 1) * 8, combine_rgb(115, 107, 132));
        rect(x0 * 8 + 6, y0 * 8 + 6, (x1 - x0 + 1) * 8 - 12, (y1 - y0 + 1) * 8 - 12, WHITE);
    }
    void arrow(size_t x, size_t y){
        rect(x, y, 7, 2, combine_rgb(255, 0, 0));
        rect(x + 2, y + 2, 3, 2, combine_rgb(255, 0, 0));
    }
    //  The cursor: an arrow in Emerald, a red outline in Ruby and Sapphire.
    void cursor(bool emerald, size_t x, size_t y, size_t width){
        if (emerald){
            for (size_t c = 0; c < 5; c++){
                rect(x - 7 + c, y + 4 + c, 1, 11 - 2 * c, LETTER);
            }
            return;
        }
        const uint32_t red = combine_rgb(255, 99, 90);
        rect(x, y, width, 1, red);
        rect(x, y + 15, width, 1, red);
        rect(x - 1, y + 1, 1, 14, red);
        rect(x + width, y + 1, 1, 14, red);
    }

    ImageRGB32 picture() const{
        const ImageFloatBox box = NintendoSwitch::PokemonRSE::GameSettings::instance().GAME_BOX;
        ImageRGB32 out(1280, 720);
        for (size_t r = 0; r < out.height(); r++){
            const double y = (((double)r + 0.5) / 720 - box.y) / box.height * 160;
            for (size_t c = 0; c < out.width(); c++){
                const double x = (((double)c + 0.5) / 1280 - box.x) / box.width * 240;
                out.pixel(c, r) = x < 0 || x >= 240 || y < 0 || y >= 160
                    ? combine_rgb(0, 0, 0)
                    : m_image.pixel((size_t)x, (size_t)y);
            }
        }
        return out;
    }

private:
    ImageRGB32 m_image;
};

DrawnRSE battle_text(bool arrow, size_t letters = 20){
    DrawnRSE ret(combine_rgb(222, 255, 214));
    ret.rect(0, 112, 240, 48, combine_rgb(74, 66, 82));
    ret.rect(1, 115, 238, 42, combine_rgb(214, 74, 57));
    ret.rect(8, 117, 224, 38, TEAL);
    ret.text(16, 121, std::string(letters, 'a'), WHITE, TEAL_SHADOW);
    ret.text(16, 137, std::string(letters / 2, 'a'), WHITE, TEAL_SHADOW);
    if (arrow){
        ret.arrow(160, 141);
    }
    return ret;
}
DrawnRSE battle_menu(bool emerald, size_t place){
    DrawnRSE ret = battle_text(false, 9);
    const size_t left = emerald ? 136 : 144;
    const size_t right = emerald ? 192 : 190;
    ret.window(emerald ? 15 : 17, 14, 29, 19);
    ret.text(left, 121, "FIGHT", LETTER, LETTER_SHADOW);
    ret.text(right, 121, "BAG", LETTER, LETTER_SHADOW);
    ret.text(left, 137, "POKEMON", LETTER, LETTER_SHADOW);
    ret.text(right, 137, "RUN", LETTER, LETTER_SHADOW);
    ret.cursor(emerald, place % 2 ? right : left, place < 2 ? 120 : 136, 42);
    return ret;
}
//  A new move, the next Pokemon, a nickname: all that a battle asks.
DrawnRSE battle_question(bool emerald, bool yes){
    DrawnRSE ret = battle_text(false);
    const size_t x = emerald ? 208 : 200;
    ret.window(24, 8, 29, 13);
    ret.text(x, 73, "Yes", LETTER, LETTER_SHADOW);
    ret.text(x, 89, "No", LETTER, LETTER_SHADOW);
    ret.cursor(emerald, x, yes ? 72 : 88, 32);
    return ret;
}
DrawnRSE field_text(bool emerald, bool arrow){
    const uint32_t letter = emerald ? combine_rgb(99, 99, 99) : LETTER;
    DrawnRSE ret(GRASS);
    if (emerald){
        ret.rect(0, 113, 240, 45, combine_rgb(0, 206, 189));
    }else{
        ret.rect(3, 115, 234, 42, combine_rgb(156, 206, 255));
    }
    ret.rect(7, 117, 226, 38, WHITE);
    ret.text(16, 121, "Would you like to save", letter, LETTER_SHADOW);
    ret.text(16, 137, "the game", letter, LETTER_SHADOW);
    if (arrow){
        ret.arrow(80, 142);
    }
    return ret;
}
DrawnRSE field_question(bool emerald, bool yes){
    const uint32_t letter = emerald ? combine_rgb(99, 99, 99) : LETTER;
    const size_t x = emerald ? 176 : 168;
    DrawnRSE ret = field_text(emerald, false);
    ret.window(20, 8, 26, 13);
    ret.text(x, 73, "YES", letter, LETTER_SHADOW);
    ret.text(x, 89, "NO", letter, LETTER_SHADOW);
    ret.cursor(emerald, x, yes ? 72 : 88, 40);
    return ret;
}
//  SAVE and OPTION are lines of it.
DrawnRSE start_menu(bool emerald){
    DrawnRSE ret(GRASS);
    ret.window(emerald ? 21 : 22, 0, 29, 17);
    for (size_t c = 0; c < 8; c++){
        ret.text(184, 16 + 16 * c, "OPTION", LETTER, LETTER_SHADOW);
    }
    ret.cursor(emerald, 184, 16, 48);
    return ret;
}
DrawnRSE bag(bool emerald){
    DrawnRSE ret(emerald ? combine_rgb(131, 197, 98) : combine_rgb(98, 180, 230));
    ret.rect(108, 4, 128, 12, emerald ? combine_rgb(255, 230, 139) : combine_rgb(255, 197, 90));
    ret.rect(108, 16, 128, 130, emerald ? combine_rgb(255, 255, 205) : combine_rgb(255, 230, 172));
    for (size_t c = 0; c < 5; c++){
        ret.text(120, 17 + 16 * c, "POKE BALL", LETTER, LETTER_SHADOW);
    }
    if (emerald){
        ret.rect(113, 20, 4, 9, LETTER);
    }else{
        ret.rect(112, 16, 2, 16, combine_rgb(238, 98, 82));
        ret.rect(112, 16, 120, 1, combine_rgb(238, 98, 82));
    }
    return ret;
}
//  A piece of one of the maps in the shades of the map data, the player on (x, y).
DrawnRSE map_piece(const std::string& name, int x, int y){
    using NintendoSwitch::PokemonRSE::AutoStoryMapsData::MAP_SET;
    DrawnRSE ret(combine_rgb(0, 0, 0));
    for (size_t c = 0; c < MAP_SET.map_count; c++){
        const auto& map = MAP_SET.maps[c];
        if (name != map.name){
            continue;
        }
        for (int row = 0; row < 21; row++){
            for (int column = 0; column < 30; column++){
                const int map_x = x - 7 + column / 2;
                const int map_y = y - 5 + (row + 1) / 2;
                if (map_x < 0 || map_x >= (int)map.width || map_y < 0 || map_y >= (int)map.height){
                    continue;
                }
                const size_t tile = MAP_SET.tiles[map.first_tile + (size_t)(map_y * (int)map.width + map_x)];
                const uint32_t shade = MAP_SET.shades[tile][(size_t)((row + 1) % 2 * 2 + column % 2)];
                ret.rect((size_t)column * 8, (size_t)row * 8, 8, 8, 0xff000000 | (shade * 0x010101));
            }
        }
    }
    return ret;
}


class Test_RubySapphireEmeraldTools : public UnitTest{
public:
    Test_RubySapphireEmeraldTools()
        : UnitTest("AIPlaysAll::ClaudePlays Ruby, Sapphire and Emerald - what the tools take")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::unique_ptr<GameExpert> expert = make_ruby_sapphire_emerald_expert();
        const std::string told = expert->instructions();
        if (told.size() > 6000){
            return "The instructions have " + std::to_string(told.size()) + " letters.";
        }
        if (std::any_of(told.begin(), told.end(), [](char c){ return (unsigned char)c >= 128; })){
            return "The instructions are not plain ASCII.";
        }
        for (const PlayTool& tool : expert->tools()){
            if (told.find(tool.name) == std::string::npos){
                return "The instructions do not name " + tool.name + ".";
            }
        }

        const ToolCase cases[] = {
            {"fight", R"({"moves":[1]})", true},
            {"fight", R"({"moves":[4,2,1],"turns":3,"send_next":false})", true},
            {"fight", R"({"moves":[5]})", false},
            {"fight", R"({"moves":[0]})", false},
            {"fight", R"({"moves":["TACKLE"]})", false},
            {"fight", R"({"moves":[]})", false},
            {"fight", "{}", false},
            {"run_away", "{}", true},
            {"catch_pokemon", R"({"ball":"great-ball","max_balls":3})", true},
            {"catch_pokemon", R"({"ball":"master-ball"})", false},
            {"catch_pokemon", R"({"ball":"Master Ball"})", false},
            {"catch_pokemon", R"({"ball":"safari-ball"})", false},
            {"catch_pokemon", "{}", false},
            {"next_text", "{}", true},
            {"next_text", R"({"max_texts":100000})", true},
            {"close_menus", "{}", true},
            {"walk", R"({"direction":"up","steps":4})", true},
            {"walk", R"({"direction":"left","steps":100000,"surfing":true})", true},
            {"walk", R"({"direction":"north","steps":4})", false},
            {"walk", "{}", false},
            {"walk_to", R"({"place":"Oldale Town"})", true},
            {"walk_to", R"({"place":"oldale town"})", true},
            {"walk_to", R"({"place":"Pallet Town"})", false},
            {"walk_to", R"({"place":"Sootopolis City"})", false},
            {"walk_to", "{}", false},
            {"heal_at_nurse", "{}", true},
            {"use_hm", R"({"move":"rock-smash","direction":"up"})", true},
            {"use_hm", R"({"move":"dive","direction":"down"})", true},
            {"use_hm", R"({"move":"rock-smash"})", false},
            {"use_hm", R"({"move":"fly","direction":"up"})", false},
            {"use_hm", "{}", false},
        };
        const std::string failure = tool_cases_failure(RSE, std::vector<ToolCase>(std::begin(cases), std::end(cases)));
        if (!failure.empty()){
            return failure;
        }

        //  What the rules refuse of these games, and what they let through.
        const GameRules rules = GameRules::all(RSE);
        for (const char* text : {
            "Give a nickname to the\ncaptured WURMPLE?\nYes\nNo",
            "Would you like to save the game?\nYES\nNO",
            "There is already a saved file.\nIs it okay to overwrite it?\nYES\nNO",
            "TEXT SPEED SLOW MID FAST\nBATTLE SCENE ON OFF\nBATTLE STYLE SHIFT SET\nSOUND MONO STEREO\nBUTTON MODE NORMAL",
            "WITHDRAW\nSUMMARY\nMARK\nRELEASE\nCANCEL",
            "BUY\nSELL\nQUIT",
            "MASTER BALL is selected.\nUSE\nTOSS\nCANCEL",
        }){
            if (game_rule_refusal(RSE, rules, text).empty()){
                return std::string("The rules let this through: ") + text;
            }
        }
        for (const char* text : {
            "POKeDEX\nPOKeMON\nBAG\nPOKeNAV\nMAY\nSAVE\nOPTION\nEXIT",
            "What will MUDKIP do?\nFIGHT\nBAG\nPOKeMON\nRUN",
            "Would you like to rest your\nPOKeMON?\nYES\nNO",
            "Delete a move to make\nroom for PECK?\nYes\nNo",
            "This rock appears to be breakable.\nWould you like to use ROCK SMASH?\nYES\nNO",
        }){
            const std::string why = game_rule_refusal(RSE, rules, text);
            if (!why.empty()){
                return std::string("The rules refuse this: ") + text + ": " + why;
            }
        }
        return true;
    }
};


class Test_RubySapphireEmeraldWords : public UnitTest{
public:
    Test_RubySapphireEmeraldWords()
        : UnitTest("AIPlaysAll::ClaudePlays Ruby, Sapphire and Emerald - texts, balls and ways")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using namespace RubySapphireEmerald;
        if (!has_phrase("Gotcha! WURMPLE was caught!", "was caught", 1) ||
            !has_phrase("gotcha!\nwurmple wos cauqht!", "was caught", 2) ||
            has_phrase("Aww! It appeared to be caught!", "was caught", 1) ||
            has_phrase("", "was caught", 1)
        ){
            return "a phrase in a text";
        }

        const struct{
            const char* line;
            const char* ball;
        } lines[] = {
            {"POKe BALL", "poke-ball"},
            {"POKE BAIL", "poke-ball"},
            {"GREAT BALL", "great-ball"},
            {"NET BALL", "net-ball"},
            {"NEST BALL", "nest-ball"},
            {"MASTER BALL", "master-ball"},
            {"NASTER BALL", "master-ball"},
            {"MASTFR BAII", "master-ball"},
            {"SAFARI BALL", "safari-ball"},
            {"CLOSE BAG", ""},
            {"SUPER POTION", ""},
            {"", ""},
        };
        for (const auto& line : lines){
            if (ball_of_line(line.line) != line.ball){
                return std::string(line.line) + " is \"" + ball_of_line(line.line) + "\".";
            }
        }
        for (const std::string& ball : balls()){
            if (ball == "master-ball" || ball == "safari-ball"){
                return "It throws " + ball + ".";
            }
        }

        const std::vector<std::string>& known = places();
        for (const char* place : {
            "Littleroot Town", "Oldale Town", "Petalburg City", "Rustboro City", "Dewford Town", "Slateport City",
            "Mauville City", "Verdanturf Town", "Fallarbor Town", "Lavaridge Town", "Petalburg City Gym",
        }){
            if (std::count(known.begin(), known.end(), place) != 1){
                return std::string("walk_to does not know ") + place + ".";
            }
        }
        const std::string way = way_between("Oldale Town", 6, 17, "Rustboro City");
        if (way.find("Route 102") == std::string::npos || way.find("Petalburg City") == std::string::npos ||
            way.find("Petalburg Woods") == std::string::npos || way.find(", Rustboro City") == std::string::npos
        ){
            return "From Oldale to Rustboro: " + way;
        }
        //  Not through a rock that has to be smashed first.
        const std::string rock = way_between("Mauville City", 22, 6, "Fallarbor Town");
        if (rock.find("rock up") == std::string::npos || rock.find(", Fallarbor Town") != std::string::npos){
            return "From Mauville to Fallarbor: " + rock;
        }
        //  Only by boat, and from where no way is.
        if (!way_between("Oldale Town", 6, 17, "Dewford Town").empty() || !way_between("Oldale Town", 0, 0, "Route 101").empty() ||
            !way_between("Pallet Town", 6, 6, "Route 101").empty() || !way_between("Oldale Town", 6, 17, "Pallet Town").empty()
        ){
            return "a way that there is not";
        }
        return true;
    }
};


class Test_RubySapphireEmeraldScreens : public UnitTest{
public:
    Test_RubySapphireEmeraldScreens()
        : UnitTest("AIPlaysAll::ClaudePlays Ruby, Sapphire and Emerald - drawn screens")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using namespace RubySapphireEmerald;
        std::string error;
        const auto check = [&](
            const std::string& name, const DrawnRSE& drawn, const std::string& expected, bool nothing, bool menu = false
        ){
            if (!error.empty()){
                return;
            }
            const ImageRGB32 picture = drawn.picture();
            std::string seen;
            for (const std::string& what : sees(picture)){
                seen += (seen.empty() ? "" : "; ") + what;
            }
            if (seen != expected){
                error = name + " is \"" + seen + "\".";
            }else if (asks_nothing(picture) != nothing){
                error = name + (nothing ? " could be a question." : " asks nothing.");
            }else if (shows_main_menu(picture) != menu){
                error = name + (menu ? " is not the menu." : " is the menu.");
            }
        };
        static const char* const ACTIONS[] = {"FIGHT", "BAG", "POKEMON", "RUN"};
        for (const bool emerald : {true, false}){
            const std::string game = emerald ? "Emerald, " : "Ruby, ";
            for (size_t place = 0; place < 4; place++){
                check(
                    game + "the battle menu on " + ACTIONS[place], battle_menu(emerald, place),
                    std::string("the battle menu (the cursor is on ") + ACTIONS[place] + ")", true
                );
            }
            for (const bool yes : {true, false}){
                check(game + "a question of a battle", battle_question(emerald, yes), "a question with YES and NO in a battle", false);
                check(game + "a question", field_question(emerald, yes), "a text box with a question, YES and NO", false);
            }
            check(game + "a text", field_text(emerald, false), "a text box", false);
            check(game + "a text that waits", field_text(emerald, true), "a text box that waits for A", true);
            check(game + "the START menu", start_menu(emerald), "the START menu", false, true);
            check(game + "the bag", bag(emerald), "the bag", false);
        }
        check("a battle's text", battle_text(false), "a text of a battle", false);
        check("a battle's text that waits", battle_text(true), "a text of a battle that waits for A", true);
        check("black", DrawnRSE(combine_rgb(0, 0, 0)), "a black screen", false);
        //  Fades and flashes.
        for (const uint32_t level : {64, 128, 192, 224, 255}){
            check("grey " + std::to_string(level), DrawnRSE(0xff000000 | (level * 0x010101)), "", false);
        }
        check("the field", DrawnRSE(GRASS), "", false);
        {
            //  A stairway where a battle has its text.
            DrawnRSE stairs(combine_rgb(132, 90, 90));
            stairs.rect(0, 119, 240, 1, TEAL);
            stairs.rect(0, 152, 240, 1, TEAL);
            check("a stairway", stairs, "", false);
        }
        if (!error.empty()){
            return error;
        }

        const struct{
            const char* map;
            int x;
            int y;
            const char* expected;
        } spots[] = {
            {"Oldale Town", 9, 10, "Oldale Town, 9 10"},
            //  Beyond the border of this one a wrong tile once fitted better.
            {"Route 102", 19, 11, "Route 102, 19 11"},
            {"Petalburg Woods", 20, 20, "Petalburg Woods, 20 20"},
            {"Mauville City", 22, 6, "Mauville City, 22 6"},
            {"Oldale Town Pokemon Center 1F", 7, 4, "a Pokemon Center, 7 4"},
            {"Dewford Town Pokemon Center 1F", 7, 7, "a Pokemon Center, 7 7"},
            {"Mauville City House 1", 4, 6, "a house, 4 6"},
        };
        for (const auto& spot : spots){
            const std::string seen = place_seen(map_piece(spot.map, spot.x, spot.y).picture(), true);
            if (seen != spot.expected){
                return std::string(spot.map) + " is \"" + seen + "\".";
            }
        }
        for (const DrawnRSE& nowhere : {battle_text(true), DrawnRSE(GRASS), bag(true), field_text(true, false)}){
            const std::string seen = place_seen(nowhere.picture(), true);
            if (!seen.empty()){
                return "No map, but it is " + seen + ".";
            }
        }
        //  The room is the same in Ruby and Sapphire.
        if (place_seen(map_piece("Oldale Town Pokemon Center 1F", 7, 4).picture(), false) != "a Pokemon Center, 7 4" ||
            !place_seen(map_piece("Oldale Town", 9, 10).picture(), false).empty()
        ){
            return "a Pokemon Center of Ruby and Sapphire";
        }
        return true;
    }
};


}   //  namespace


void add_tests_RubySapphireEmerald(UnitTestDatabase& database){
    database.add<Test_RubySapphireEmeraldTools>();
    database.add<Test_RubySapphireEmeraldWords>();
    database.add<Test_RubySapphireEmeraldScreens>();
}


}
}
}

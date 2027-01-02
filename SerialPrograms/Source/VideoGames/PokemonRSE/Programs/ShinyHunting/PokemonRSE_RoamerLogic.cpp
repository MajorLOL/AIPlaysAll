/*  Roamer Logic
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <iterator>
#include <vector>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonTools/Images/SolidColorTest.h"
#include "NintendoSwitch/Controllers/MgbaLink/NintendoSwitch_MgbaLink_ProController.h"
#include "AIPlaysAll/AIPlaysAll_Gen3Wild.h"
#include "VideoGames/PokemonRSE/PokemonRSE_FieldSteps.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Settings.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryRuntime.h"
#include "PokemonRSE_RoamerLogic.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


using AIPlaysAll::FrlgMemory::PartyMon;
using AIPlaysAll::FrlgMemory::ReadMemory;


namespace RoamerRoute{

using PokemonFRLG::LegEnd;
using PokemonFRLG::MapPreview;
using PokemonFRLG::RunKind;
using PokemonFRLG::StoryLeg;
using PokemonFRLG::StoryRun;
using PokemonFRLG::StoryScript;

namespace{

const StoryRun RUNS[] = {
    //  0
    {DPAD_LEFT, 2, RunKind::WALK},
    {DPAD_DOWN, 3, RunKind::WALK},
    {DPAD_RIGHT, 7, RunKind::WALK},
    //  3
    {DPAD_RIGHT, 2, RunKind::WALK},
    {DPAD_DOWN, 3, RunKind::WALK},
    {DPAD_LEFT, 7, RunKind::WALK},
    //  6
    {DPAD_RIGHT, 5, RunKind::WALK},
    {DPAD_DOWN, 3, RunKind::WALK},
    //  8
    {DPAD_LEFT, 5, RunKind::WALK},
    {DPAD_DOWN, 3, RunKind::WALK},
    //  10
    {DPAD_DOWN, 7, RunKind::WALK},
    //  11
    {DPAD_LEFT, 2, RunKind::WALK},
    {DPAD_UP, 25, RunKind::WALK},
    {DPAD_LEFT, 3, RunKind::WALK},
    //  14
    {DPAD_RIGHT, 2, RunKind::WALK},
    {DPAD_UP, 6, RunKind::WALK},
    //  16
    {DPAD_DOWN, 6, RunKind::WALK},
    {DPAD_LEFT, 2, RunKind::WALK},
    //  18: north of the ledges of Route 118, and out of sight of DALTON.
    {DPAD_DOWN, 2, RunKind::WALK},
    {DPAD_RIGHT, 28, RunKind::WALK},
    {DPAD_DOWN, 4, RunKind::WALK},
    {DPAD_RIGHT, 5, RunKind::WALK},
    //  22: over the water, below the ledges and around them, and behind PERRY.
    {DPAD_RIGHT, 14, RunKind::SURF_CHECKED},
    {DPAD_RIGHT, 1, RunKind::DISMOUNT},
    {DPAD_RIGHT, 5, RunKind::WALK},
    {DPAD_DOWN, 1, RunKind::WALK},
    {DPAD_RIGHT, 7, RunKind::WALK},
    {DPAD_UP, 4, RunKind::WALK},
    {DPAD_RIGHT, 28, RunKind::WALK},
    {DPAD_DOWN, 1, RunKind::WALK},
    //  30: over the border, and out of sight of VIOLET.
    {DPAD_RIGHT, 17, RunKind::WALK},
    {DPAD_DOWN, 3, RunKind::WALK},
    {DPAD_RIGHT, 14, RunKind::WALK},
    {DPAD_UP, 6, RunKind::WALK},
    //  34
    {DPAD_DOWN, 6, RunKind::WALK},
    {DPAD_LEFT, 14, RunKind::WALK},
    {DPAD_UP, 3, RunKind::WALK},
    {DPAD_LEFT, 17, RunKind::WALK},
};
//  In the order of Leg.
const StoryLeg LEGS[] = {
    {
        "out of the house", 0, 3, DPAD_NONE, DPAD_DOWN, DPAD_NONE, LegEnd::WARP_PUSH,
        false, false, MapPreview::NONE, false, BOYS_HOUSE, 4, 5
    },
    {
        "out of the house", 3, 3, DPAD_NONE, DPAD_DOWN, DPAD_NONE, LegEnd::WARP_PUSH,
        false, false, MapPreview::NONE, false, GIRLS_HOUSE, 6, 5
    },
    {
        "out of the house", 6, 2, DPAD_NONE, DPAD_DOWN, DPAD_NONE, LegEnd::WARP_PUSH,
        false, false, MapPreview::NONE, false, BOYS_HOUSE, 4, 5
    },
    {
        "out of the house", 8, 2, DPAD_NONE, DPAD_DOWN, DPAD_NONE, LegEnd::WARP_PUSH,
        false, false, MapPreview::NONE, false, GIRLS_HOUSE, 6, 5
    },
    {
        "out of the lab", 10, 1, DPAD_NONE, DPAD_DOWN, DPAD_NONE, LegEnd::WARP_PUSH,
        false, false, MapPreview::NONE, false, LAB, 6, 5
    },
    {
        "from Slateport City to the grass of Route 110", 11, 3, DPAD_DOWN, DPAD_NONE, DPAD_NONE, LegEnd::STOP,
        false, false, MapPreview::NONE, true, SLATEPORT, 19, 20
    },
    {
        "from the grass to the gate", 14, 2, DPAD_NONE, DPAD_NONE, DPAD_NONE, LegEnd::STOP,
        false, false, MapPreview::NONE, true, ROUTE_110, 14, 95
    },
    {
        "from the gate to the grass", 16, 2, DPAD_DOWN, DPAD_NONE, DPAD_NONE, LegEnd::STOP,
        false, false, MapPreview::NONE, true, ROUTE_110, 16, 89
    },
    {
        "from Mauville City to the water of Route 118", 18, 4, DPAD_DOWN, DPAD_NONE, DPAD_NONE, LegEnd::STOP,
        false, false, MapPreview::NONE, true, MAUVILLE, 22, 6
    },
    {
        "over the water to the grass of Route 118", 22, 8, DPAD_RIGHT, DPAD_NONE, DPAD_NONE, LegEnd::STOP,
        false, false, MapPreview::NONE, true, ROUTE_118, 16, 12
    },
    {
        "from the grass to the Berry Master's house", 30, 4, DPAD_NONE, DPAD_NONE, DPAD_NONE, LegEnd::STOP,
        false, false, MapPreview::NONE, true, ROUTE_118, 71, 10
    },
    {
        "from the Berry Master's house to the grass", 34, 4, DPAD_DOWN, DPAD_NONE, DPAD_NONE, LegEnd::STOP,
        false, false, MapPreview::NONE, true, ROUTE_123, 22, 7
    },
};
//  As the walks of Emerald's Auto Play know them, in the order of Map.
const char* const MAPS[] = {
    "Littleroot Town Brendans House 1F",
    "Littleroot Town Mays House 1F",
    "Littleroot Town Professor Birchs Lab",
    "Slateport City",
    "Route 110",
    "Mauville City",
    "Route 118",
    "Route 123",
};

}

const StoryScript& script(){
    static const StoryScript ret{
        RUNS, std::size(RUNS),
        LEGS, std::size(LEGS),
        nullptr, 0,
        nullptr, 0,
        nullptr, 0,
        MAPS, std::size(MAPS),
    };
    return ret;
}

int steps(Leg leg){
    const StoryLeg& walk = script().leg(leg);
    int ret = 0;
    for (uint16_t r = 0; r < walk.run_count; r++){
        ret += script().leg_runs(walk)[r].count;
    }
    return ret;
}

}


int tv_question_cursor(const ImageViewRGB32& frame){
    //  A window from tile (23, 9), 5 tiles wide and 4 high: two rows of 16
    //  pixels, the arrow at x 184 and the letters from x 192 to 215.
    if (!is_white(game_part(frame, gba_box(217, 74, 6, 28)))){
        return -1;
    }
    for (int row = 0; row < 2; row++){
        const double dark = dark_part(frame, gba_box(192, 73 + 16 * row, 24, 14));
        if (dark < 0.08 || dark > 0.7){
            return -1;
        }
    }
    const double red = dark_part(frame, gba_box(184, 73, 7, 14));
    const double blue = dark_part(frame, gba_box(184, 89, 7, 14));
    if (std::max(red, blue) < 0.12 || std::min(red, blue) > 0.05){
        return -1;
    }
    return red > blue ? 0 : 1;
}


RoamerWild read_roamer_wild(const std::string& text){
    std::string letters;
    for (const char c : text){
        const char small = (char)(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
        if (small >= 'a' && small <= 'z'){
            letters += small;
        }
    }
    for (const char* words : {"wouldlike", "liketobattle", "tobattle"}){
        if (letters.find(words) != std::string::npos){
            return RoamerWild::TRAINER;
        }
    }

    //  And all that live in the grass of Route 110 and Route 118, and on the
    //  water there, in the three games.
    static const std::vector<std::string> NAMES{
        "LATIAS", "LATIOS",
        "POOCHYENA", "ZIGZAGOON", "ELECTRIKE", "GULPIN", "MINUN", "PLUSLE", "ODDISH", "WINGULL",
        "LINOONE", "MANECTRIC", "KECLEON", "TENTACOOL", "PELIPPER",
    };
    const int name = nearest_name(text, NAMES, false);
    return name < 0 ? RoamerWild::UNREAD : name < 2 ? RoamerWild::ROAMER : RoamerWild::OTHER;
}


std::optional<PartyMon> read_roamer(const ReadMemory& read){
    auto number = [&](const std::vector<uint8_t>& data, size_t at, size_t bytes){
        uint32_t ret = 0;
        for (size_t c = 0; c < bytes && at + c < data.size(); c++){
            ret |= (uint32_t)data[at + c] << (8 * c);
        }
        return ret;
    };

    const std::vector<uint8_t> code = read(0x080000AC, 4);
    if (code.size() != 4){
        return std::nullopt;
    }
    const std::string game(code.begin(), code.begin() + 3);

    //  gSaveBlock1.roamer and gSaveBlock2.playerTrainerId.
    uint32_t roamer;
    uint32_t trainer;
    if (game == "BPE" && code[3] != 'J'){
        //  Emerald moves its save blocks around, and keeps where they are.
        const std::vector<uint8_t> pointers = read(0x03005D8C, 8);
        const uint32_t block1 = number(pointers, 0, 4);
        const uint32_t block2 = number(pointers, 4, 4);
        if (block1 >> 24 != 0x02 || block2 >> 24 != 0x02){
            return std::nullopt;
        }
        roamer = block1 + 0x31DC;
        trainer = block2 + 0x0A;
    }else if ((game == "AXV" || game == "AXP") && code[3] == 'E'){
        roamer = 0x02025734 + 0x3144;
        trainer = 0x02024EA4 + 0x0A;
    }else{
        return std::nullopt;
    }

    const std::vector<uint8_t> data = read(roamer, 0x14);
    const std::vector<uint8_t> id = read(trainer, 4);
    if (data.size() != 0x14 || id.size() != 4){
        return std::nullopt;
    }
    PartyMon ret;
    ret.ivs_egg_ability = number(data, 0x00, 4) & 0x3FFFFFFF;
    ret.pid = number(data, 0x04, 4);
    ret.species = (uint16_t)number(data, 0x08, 2);
    ret.national = AIPlaysAll::FrlgMemory::national_dex(ret.species);
    ret.level = data[0x0C];
    ret.ot_id = number(id, 0, 4);
    //  Is it there at all, and is this the right place?
    const bool active = data[0x13] == 1;
    if (!active || ret.level != 40 || (ret.national != 380 && ret.national != 381)){
        return std::nullopt;
    }
    return ret;
}

std::optional<PartyMon> read_roamer(Logger& logger, ProController& controller){
    const auto* mgba = dynamic_cast<ProController_MgbaLink*>(&controller);
    if (mgba == nullptr){
        return std::nullopt;
    }
    try{
        //  (The save blocks can move between two of the reads.)
        for (int tries = 0; tries < 3; tries++){
            const std::optional<PartyMon> ret = read_roamer([mgba](uint32_t address, size_t bytes){
                return mgba->read_memory(address, bytes);
            });
            if (ret){
                return ret;
            }
        }
    }catch (ConnectionException& e){
        logger.log("The game's memory could not be read on mGBA: " + e.message(), COLOR_ORANGE);
    }
    return std::nullopt;
}



namespace{


//  A picture of the game at 4 times its size, where the game's box says.
class DrawnGame{
public:
    DrawnGame(uint32_t color)
        : m_image(960, 540)
        , m_game(GameSettings::instance().GAME_BOX.inner_to_outer({0, 0, 1, 1}))
    {
        m_image.fill(color);
    }
    void rect(double left, double top, double width, double height, uint32_t color){
        for (size_t y = 0; y < m_image.height(); y++){
            const double gy = (((double)y + 0.5) / (double)m_image.height() - m_game.y) / m_game.height * 160;
            for (size_t x = 0; x < m_image.width(); x++){
                const double gx = (((double)x + 0.5) / (double)m_image.width() - m_game.x) / m_game.width * 240;
                if (gx >= left && gx < left + width && gy >= top && gy < top + height){
                    m_image.pixel(x, y) = color;
                }
            }
        }
    }
    const ImageRGB32& image() const{ return m_image; }

private:
    ImageRGB32 m_image;
    const ImageFloatBox m_game;
};


class Test_RoamerReset : public UnitTest{
public:
    Test_RoamerReset()
        : UnitTest("PokemonRSE::RoamerReset")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  ------------------------------------------------------- the walks
        //  Where the player can walk: '.', in the grass 'g', the way out 'W'.
        //  From the games' own maps. Route 110 continues above Slateport City.
        const std::vector<std::string> boys{
            "###########", "###########", "########W##", "..........." , "..###......", "...........",
            "...##......", "...##......", "........WW.",
        };
        const std::vector<std::string> girls{
            "###########", "###########", "##W########", "...........", "......###..", "...........",
            "......##...", "......##...", ".WW........",
        };
        const std::vector<std::string> lab{
            "#############", "#############", "#.#........##", "#...........#", "......#..##..", ".............",
            "####......##.", "####......###", ".............", ".#.........##", "##.........#.", "##.........##",
            "...#..WW.....",
        };
        //  The rows 88 to 99 of the route, and then 0 to 20 of the city, up to
        //  column 24.
        const std::vector<std::string> north{
            "########......##W##W##~~~", "########..........#..##~~", "########.........##....#.",
            "########..........#......", "########..........#......", "########.gggg.....######.",
            "#########ggggg......#..#.", "#########.ggggg........#.", "##########.gggg........##",
            "###########..gg..........", "#############..........##", "###############......####",
            "###############.....#####", "################....#####", "################.....####",
            "################.....####", "~###############.....####", "~###############.....####",
            "~#############.#.....#.##", "~############..#.....#..#", "~###############.....####",
            "~###....#####...#...#....", "~~##...#######...........", "~~##...#######...........",
            "~~##...###W###...........", "~~~#.....................", "~~~#.....................",
            "~~~#.....................", "~~~#.....................", "~~~#####..........####...",
            "~~.#####..........#####..", "~~.##W###.........#W###~~", "~~.#..................#~~",
        };
        //  The rows 5 to 13 of Mauville City from column 20, of Route 118, and of
        //  Route 123 up to column 24. 'w': on the water, with Surf. Ledges are in
        //  the way, and so is all that is so in only one of the games.
        const std::vector<std::string> east{
            ".#W###.......##W#######..#############.#####ww####"
            "####.###.############ggggg.....gggg.###########################.##.###.####",
            ".............#.....##.....############.###wwwwww.."
            ".####....#######.....ggggg....gggggg######################.##........#.#W##",
            "...........................#.#.......###wwwwwwww#."
            "..####........#.......gggg#...ggggg....#######..########...####....####....",
            "................................#....#wwwwwwwwww#."
            "...####.###################...########################.....#...............",
            ".........#...............#............wwwwwwwwww.."
            ".....###..........gggggg.........ggggggggggg....###........###....#.#......",
            "....#....................#.#....#.....wwwwwwwwwwww"
            "w....###..........gggggggg........#gggggggg................##..............",
            ".........................#...#.......#wwwwwwwwwwww"
            "w.....###..........gggggggg........gggggggg................###########....#",
            "######.....#########.#####.#.#......wwwwwwwwwwwwww"
            "w......######...###.ggggggg.........gggggg..................#...#..........",
            "######.....###################......wwwwwwwwwwwwww"
            "w#..............######ggggg...####...ggggg....########.....................",
        };
        struct Walk{
            RoamerRoute::Leg leg;
            const std::vector<std::string>& map;
            int first_column;
            int first_row;
            int end_x;
            int end_y;
            char end;
        };
        const Walk walks[] = {
            {RoamerRoute::LEAVE_BOYS_HOUSE,     boys,    0,   0,   9,  8, 'W'},
            {RoamerRoute::LEAVE_GIRLS_HOUSE,    girls,   0,   0,   1,  8, 'W'},
            {RoamerRoute::LEAVE_BOYS_HOUSE_RS,  boys,    0,   0,   9,  8, 'W'},
            {RoamerRoute::LEAVE_GIRLS_HOUSE_RS, girls,   0,   0,   1,  8, 'W'},
            {RoamerRoute::LEAVE_LAB,            lab,     0,   0,   6, 12, 'W'},
            {RoamerRoute::SLATEPORT_TO_GRASS,   north,   0, -12,  14, -5, 'g'},
            {RoamerRoute::GRASS_TO_GATE,        north,   0,  88,  16, 89, '.'},
            {RoamerRoute::GATE_TO_GRASS,        north,   0,  88,  14, 95, 'g'},
            {RoamerRoute::MAUVILLE_TO_SHORE,    east,   20,   5,  55, 12, '.'},
            {RoamerRoute::SHORE_TO_GRASS,       east,  -20,   5,  71, 10, 'g'},
            {RoamerRoute::GRASS_TO_HOUSE,       east,  -20,   5, 102,  7, '.'},
            {RoamerRoute::HOUSE_TO_GRASS,       east, -100,   5,  -9, 10, 'g'},
        };
        const PokemonFRLG::StoryScript& script = RoamerRoute::script();
        for (const Walk& walk : walks){
            const PokemonFRLG::StoryLeg& leg = script.leg(walk.leg);
            int x = leg.start_x;
            int y = leg.start_y;
            char on = 0;
            int steps = 0;
            for (uint16_t r = 0; r < leg.run_count; r++){
                const PokemonFRLG::StoryRun& run = script.leg_runs(leg)[r];
                for (uint16_t c = 0; c < run.count; c++){
                    x += dpad_x(run.direction);
                    y += dpad_y(run.direction);
                    steps++;
                    on = walk.map[(size_t)(y - walk.first_row)][(size_t)(x - walk.first_column)];
                    const bool surf =
                        run.kind == PokemonFRLG::RunKind::SURF || run.kind == PokemonFRLG::RunKind::SURF_CHECKED;
                    if (on == '#' || on == '~' || (on == 'w') != surf){
                        return std::string("The walk ") + leg.name + " runs into something at (" +
                            std::to_string(x) + ", " + std::to_string(y) + ").";
                    }
                }
            }
            if (x != walk.end_x || y != walk.end_y || on != walk.end){
                return std::string("The walk ") + leg.name + " ends at (" + std::to_string(x) + ", " + std::to_string(y) + ").";
            }
            if (steps != RoamerRoute::steps(walk.leg)){
                return std::string("The walk ") + leg.name + " has " + std::to_string(steps) + " steps.";
            }
        }
        if (north[0][16] != 'W'){
            return std::string("The door of the gate is not above the end of the walk.");
        }
        if (east[1][102 + 20] != 'W'){
            return std::string("The door of the Berry Master is not above the end of the walk.");
        }
        //  Surf starts from the last tile of land, and the walk goes on from the
        //  first one of water.
        if (east[7][15 + 20] != '.' || east[7][16 + 20] != 'w'){
            return std::string("The water of Route 118 does not begin at the end of the walk.");
        }

        //  -------------------------------------------- the question on the TV
        const uint32_t WHITE = combine_rgb(255, 255, 255);
        const uint32_t LETTER = combine_rgb(98, 98, 98);
        for (int cursor = -1; cursor < 2; cursor++){
            DrawnGame game(combine_rgb(150, 130, 110));
            game.rect(8, 118, 224, 36, WHITE);
            if (tv_question_cursor(game.image()) != -1){
                return std::string("The question on the TV was seen without its window.");
            }
            game.rect(177, 65, 54, 46, combine_rgb(90, 120, 200));
            game.rect(184, 72, 40, 32, WHITE);
            for (int row = 0; row < 2; row++){
                for (int c = 0; c < (row == 0 ? 3 : 4); c++){
                    game.rect(192 + 6 * c, 75 + 16 * row, 1, 9, LETTER);
                    game.rect(192 + 6 * c, 75 + 16 * row, 5, 1, LETTER);
                }
            }
            if (cursor >= 0){
                game.rect(185, 75 + 16 * cursor, 4, 9, LETTER);
            }
            if (tv_question_cursor(game.image()) != cursor){
                return "The cursor on row " + std::to_string(cursor) + " of the TV's question is seen on " +
                    std::to_string(tv_question_cursor(game.image()));
            }
        }

        //  ------------------------------------------------------- the names
        struct Read{
            const char* text;
            RoamerWild wild;
        };
        for (const Read& read : {
            Read{"wild latias appeared!", RoamerWild::ROAMER},
            Read{"Wild LATIOS appeared! >", RoamerWild::ROAMER},
            Read{"wlld latlos appeared", RoamerWild::ROAMER},
            Read{"wild poochyena appeared!", RoamerWild::OTHER},
            Read{"wild zigzagoon appeared!", RoamerWild::OTHER},
            Read{"wild electrike appeared!", RoamerWild::OTHER},
            Read{"wild gulpin appeared!", RoamerWild::OTHER},
            Read{"wild minun appeared!", RoamerWild::OTHER},
            Read{"wild plusle appeared!", RoamerWild::OTHER},
            Read{"wild oddish appeared!", RoamerWild::OTHER},
            Read{"wild wingull appeared!", RoamerWild::OTHER},
            Read{"wild linoone appeared!", RoamerWild::OTHER},
            Read{"wild manectric appeared!", RoamerWild::OTHER},
            Read{"wild kecleon appeared!", RoamerWild::OTHER},
            Read{"wild tentacool appeared!", RoamerWild::OTHER},
            Read{"wild pelipper appeared!", RoamerWild::OTHER},
            Read{"bird keeper perry would like to battle!", RoamerWild::TRAINER},
            Read{"FISHERMAN BARNY would Iike\nto battle!", RoamerWild::TRAINER},
            Read{"", RoamerWild::UNREAD},
        }){
            if (read_roamer_wild(read.text) != read.wild){
                return std::string("Wrong Pokemon in: ") + read.text;
            }
        }

        //  ------------------------------------------------------- the memory
        //  407 is Latias, 408 Latios.
        std::vector<uint8_t> roamer{
            0xFF, 0xFF, 0xFF, 0x3F, 0x34, 0x12, 0x78, 0x56, 0x97, 0x01, 0x80, 0x00, 40, 0, 0, 0, 0, 0, 0, 1,
        };
        //  Trainer ID 0x1234, secret ID 0x5678: shiny with that PID.
        const std::vector<uint8_t> trainer{0x34, 0x12, 0x78, 0x56};
        struct Game{
            const char* code;
            uint32_t roamer;
            uint32_t trainer;
        };
        for (const Game& game : {
            Game{"BPEE", 0x02025A40 + 0x31DC, 0x02024A94 + 0x0A},
            Game{"BPED", 0x02025A40 + 0x31DC, 0x02024A94 + 0x0A},
            Game{"AXVE", 0x02028878, 0x02024EAE},
            Game{"AXPE", 0x02028878, 0x02024EAE},
        }){
            auto memory = [&](uint32_t address, size_t bytes) -> std::vector<uint8_t>{
                std::vector<uint8_t> ret;
                if (address == 0x080000AC){
                    ret.assign(game.code, game.code + 4);
                }else if (address == 0x03005D8C){
                    ret = {0x40, 0x5A, 0x02, 0x02, 0x94, 0x4A, 0x02, 0x02};
                }else if (address == game.roamer){
                    ret = roamer;
                }else if (address == game.trainer){
                    ret = trainer;
                }
                ret.resize(bytes);
                return ret;
            };
            roamer[0x13] = 1;
            roamer[0x04] = 0x34;
            std::optional<PartyMon> seen = read_roamer(memory);
            if (!seen || seen->national != 380 || seen->pid != 0x56781234 || !seen->is_shiny()){
                return std::string("The shiny Latias was not read in ") + game.code;
            }
            roamer[0x04] = 0x3C;
            seen = read_roamer(memory);
            if (!seen || seen->is_shiny()){
                return std::string("The Latias that is not shiny was not read in ") + game.code;
            }
            roamer[0x13] = 0;
            if (read_roamer(memory)){
                return std::string("One was read that does not roam, in ") + game.code;
            }
        }
        if (read_roamer([](uint32_t, size_t bytes){ return std::vector<uint8_t>(bytes, 'J'); })){
            return std::string("One was read in another game.");
        }
        return true;
    }
};


}

void add_tests_RoamerReset(UnitTestDatabase& database){
    database.add<Test_RoamerReset>();
}


}
}
}

/*  Story Moves
 *
 *  AIPlaysAll's own.
 *
 */

#include <algorithm>
#include <chrono>
#include <cmath>
#include <optional>
#include <set>
#include <tuple>
#include <utility>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/OCR/OCR_NumberReader.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "Tests/ImageUnitTest.h"
#include "Tests/TestUtils.h"
#include "VideoGames/PokemonSV/Inference/Battles/PokemonSV_NormalBattleMenus.h"
#include "VideoGames/PokemonSV/Inference/Dialogs/PokemonSV_DialogArrowDetector.h"
#include "VideoGames/PokemonSV/Inference/Dialogs/PokemonSV_DialogDetector.h"
#include "VideoGames/PokemonSV/Inference/Dialogs/PokemonSV_GradientArrowDetector.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_OverworldDetector.h"
#include "VideoGames/PokemonSV/Inference/PokemonSV_PokemonMovesReader.h"
#include "VideoGames/PokemonSV/Inference/PokemonSV_PokemonSummaryReader.h"
#include "VideoGames/PokemonSV/Programs/Battles/PokemonSV_SinglesBattler.h"
#include "VideoGames/PokemonSV/Programs/FormHunting/PokemonSV_RememberMove.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_MenuNavigation.h"
#include "PokemonSV_AutoStoryTools.h"
#include "PokemonSV_StoryMoves.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{


StoryLead story_lead(bool my_starter, StarterChoice starter){
    if (!my_starter){
        return StoryLead::GARDEVOIR;
    }
    switch (starter){
    case StarterChoice::SPRIGATITO:
        return StoryLead::MEOWSCARADA;
    case StarterChoice::FUECOCO:
        return StoryLead::SKELEDIRGE;
    case StarterChoice::QUAXLY:
        return StoryLead::QUAQUAVAL;
    }
    throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "story_lead: Unknown starter.");
}



//  The tables.

namespace{

enum class BattleKind{
    TRAINER,
    DOUBLE,     //  With two Pokemon on a side. The second one can be somebody else's.
    WILD,
};

//  The moves are the slots of story_move_set(), one for each opponent. "t": Terastallize there.
//  Chosen with a simulation of these battles (no switching, no items), at the levels where they
//  are hard. Not tried on a console. The order of the opponents is the one of Serebii's pages.
struct BattleRow{
    StoryBattle battle;
    const char* name;
    BattleKind kind;
    //  A leader or a rival speaks in the middle of the battle too. After this battle the program
    //  only waits for the overworld, so a bit of the last conversation may be gone already.
    bool talks;
    const char* skeledirge;
    const char* meowscarada;
    const char* quaquaval;
};

const std::vector<BattleRow>& battle_rows(){
    using enum StoryBattle;
    using enum BattleKind;
    static const std::vector<BattleRow> rows{
        {CORTONDO_TRAINER_1,    "Olive Roll, trainer 1",            TRAINER, false, "1",        "2",        "3"},
        {CORTONDO_TRAINER_2,    "Olive Roll, trainer 2",            TRAINER, false, "1",        "2",        "3"},
        {KATY,                  "Katy",                             TRAINER, true,  "1t",       "2",        "3"},
        {BOMBIRDIER_1,          "Bombirdier, phase 1",              WILD,    false, "1",        "1",        "1"},
        {BOMBIRDIER_2,          "Bombirdier, phase 2",              WILD,    false, "1t",       "1t",       "1t"},
        {STAR_DARK_GUARD,       "Team Star (Dark), guard",          TRAINER, false, "1",        "1",        "1"},
        {GIACOMO,               "Giacomo",                          TRAINER, true,  "1t",       "1",        "2t1"},
        {CASCARRAFA_TRAINER,    "Kofu's assistant",                 TRAINER, false, "1",        "1",        "21"},
        {KOFU,                  "Kofu",                             TRAINER, true,  "2t24",     "1t",       "12"},
        {QUAKING_EARTH_1,       "Great Tusk/Iron Treads, phase 1",  WILD,    false, "4",        "1",        "1"},
        {QUAKING_EARTH_2,       "Great Tusk/Iron Treads, phase 2",  WILD,    false, "1t",       "1t",       "1t"},
        {KLAWF_1,               "Klawf, phase 1",                   WILD,    false, "1",        "1",        "1"},
        {KLAWF_2,               "Klawf, phase 2",                   WILD,    false, "1t",       "1t",       "1t"},
        {NEMONA_ARTAZON,        "Nemona (Artazon)",                 TRAINER, true,  "1t",       "1t",       "1t"},
        {BRASSIUS,              "Brassius",                         TRAINER, true,  "1t",       "2",        "3"},
        {STAR_FIRE_GUARD,       "Team Star (Fire), guard",          TRAINER, false, "3",        "1",        "4"},
        {MELA,                  "Mela",                             TRAINER, true,  "1t",       "2",        "1t"},
        {LEVINCIA_TRAINER_1,    "Levincia, trainer 1",              TRAINER, false, "1",        "1",        "1"},
        {LEVINCIA_TRAINER_2,    "Levincia, trainer 2",              TRAINER, false, "1",        "1",        "1"},
        {IONO,                  "Iono",                             TRAINER, true,  "1t",       "1t",       "1t"},
        {ORTHWORM_1,            "Orthworm, phase 1",                WILD,    false, "1",        "2",        "2"},
        {ORTHWORM_2,            "Orthworm, phase 2",                WILD,    false, "1t",       "2",        "2"},
        {STAR_POISON_GUARD,     "Team Star (Poison), guard",        TRAINER, false, "1",        "1",        "1"},
        {ATTICUS,               "Atticus",                          TRAINER, true,  "1t",       "1t2",      "1t41"},
        {LARRY,                 "Larry",                            TRAINER, true,  "1t4",      "11t",      "2t"},
        {NEMONA_MEDALI,         "Nemona (Medali)",                  TRAINER, true,  "2t21",     "1t21",     "11t"},
        {DONDOZO_1,             "Dondozo, phase 1",                 WILD,    false, "2",        "1",        "2"},
        {DONDOZO_2,             "Dondozo, phase 2",                 WILD,    false, "2",        "1t",       "2"},
        {TATSUGIRI,             "Tatsugiri",                        WILD,    false, "2",        "1",        "2"},
        {STAR_FAIRY_GUARD,      "Harrington",                       TRAINER, false, "1",        "1",        "41"},
        //  Dachsbun, the third one, can't be hit by fire.
        {ORTEGA,                "Ortega",                           TRAINER, true,  "212t1",    "1t",       "3t141"},
        {MONTENEVERA_TRAINER_1, "Montenevera, trainer 1",           DOUBLE,  false, "4",        "2",        "1"},
        {MONTENEVERA_TRAINER_2, "Montenevera, trainer 2",           DOUBLE,  false, "2",        "2",        "1"},
        {MONTENEVERA_TRAINER_3, "MC Sledge",                        DOUBLE,  false, "1",        "1",        "1"},
        {RYME,                  "Ryme",                             DOUBLE,  true,  "2t",       "2t12",     "1t141"},
        {NEMONA_GLASEADO,       "Nemona (Glaseado)",                TRAINER, true,  "121",      "1t21",     "12t1"},
        {GRUSHA,                "Grusha",                           TRAINER, true,  "1t",       "2t1",      "3t2"},
        {STAR_FIGHTING_GUARD,   "Team Star (Fighting), guard",      TRAINER, false, "14",       "1",        "31"},
        {ERI,                   "Eri",                              TRAINER, true,  "11t",      "3t131",    "3t313"},
        {ALFORNADA_TRAINER_1,   "Alfornada, trainer 1",             TRAINER, false, "1",        "1",        "1"},
        {ALFORNADA_TRAINER_2,   "Alfornada, trainer 2",             TRAINER, false, "21",       "113",      "143"},
        {TULIP,                 "Tulip",                            TRAINER, true,  "1t212",    "2t12",     "2t414"},
        {CLAVELL,               "Clavell",                          TRAINER, true,  "1t12312",  "22121",    "1t21313"},
        //  There is one Terastallization, and no Pokemon Center, from Rika to Geeta.
        {RIKA,                  "Rika",                             TRAINER, true,  "321",      "41",       "31312"},
        {POPPY,                 "Poppy",                            TRAINER, true,  "41",       "22221",    "41114"},
        {LARRY_ELITE_FOUR,      "Larry (Elite Four)",               TRAINER, true,  "12241",    "3241",     "321"},
        {HASSEL,                "Hassel",                           TRAINER, true,  "22242",    "3323",     "32332"},
        {GEETA,                 "Geeta",                            TRAINER, true,  "2t14112",  "1t21",     "2t33221"},
        {NEMONA_CHAMPION,       "Nemona (Champion)",                TRAINER, true,  "1t41421",  "1t3121",   "13t2121"},
        {PENNY,                 "Penny",                            TRAINER, true,  "1t24211",  "11t",      "1t31131"},
        {ARVEN,                 "Arven",                            TRAINER, true,  "1t11141",  "1t121",    "1t12342"},
        {AREA_ZERO_STATION_1,   "Area Zero, Station 1",             DOUBLE,  false, "2",        "1",        "1"},
        {AREA_ZERO_STATION_2,   "Area Zero, Station 2",             DOUBLE,  false, "1",        "1",        "3"},
        {AREA_ZERO_STATION_3,   "Area Zero, Station 3",             DOUBLE,  false, "4",        "1",        "1"},
        {ZERO_LAB_DOOR_1,       "Zero Lab, first Paradox",          DOUBLE,  false, "4",        "1",        "1"},
        {ZERO_LAB_DOOR_2,       "Zero Lab, second Paradox",         DOUBLE,  false, "4",        "1",        "2"},
        {ZERO_LAB_DOOR_3,       "Zero Lab, third Paradox",          DOUBLE,  false, "2",        "3",        "1"},
        //  The battle after this one needs the Terastallization.
        {AI_SADA,               "AI Professor (Scarlet)",           TRAINER, false, "121113",   "313113",   "313112"},
        {AI_TURO,               "AI Professor (Violet)",            TRAINER, false, "214122",   "241311",   "122223"},
    };
    return rows;
}

const BattleRow& battle_row(StoryBattle battle){
    for (const BattleRow& row : battle_rows()){
        if (row.battle == battle){
            return row;
        }
    }
    throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "story_moves: Unknown battle.");
}

std::vector<SinglesMoveEntry> parse_moves(const std::string& text){
    std::vector<SinglesMoveEntry> moves;
    for (const char ch : text){
        if (ch == 't' && !moves.empty()){
            moves.back().terastallize = true;
        }else if (ch >= '1' && ch <= '4'){
            moves.emplace_back(SinglesMoveEntry{SinglesMoveType((int)SinglesMoveType::Move1 + (ch - '1')), false});
        }else{
            throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "story_moves: Invalid table: " + text);
        }
    }
    return moves;
}


//  The battles with a table for the Gardevoir (Moonblast, Mystical Fire, Psychic, Misty Terrain),
//  as they were in segments 33, 34 and 40, with the error for a loss.
struct GardevoirRow{
    StoryBattle battle;
    const char* moves;
    const char* lost;
};
const std::vector<GardevoirRow> GARDEVOIR_ROWS{
    //  Moonblast for the Whiscash. Then Misty Terrain, so that the Donphan, that survives with
    //  Sturdy, can't poison: there is no easy way to heal that. Not on the Whiscash, since Muddy
    //  Water can lower the accuracy.
    {StoryBattle::RIKA,         "141",  "Failed to beat the Ground trainer. Reset."},
    //  Mystical Fire on the steel types.
    {StoryBattle::POPPY,        "2",    "Failed to beat the Steel trainer. Reset."},
    {StoryBattle::PENNY,        "1t",   "Failed to beat the Penny. Reset."},
    //  Psychic for the Iron Moth of Violet, which resists Moonblast twice.
    {StoryBattle::AI_SADA,      "31",   "Failed to beat the AI Professor. Reset."},
    {StoryBattle::AI_TURO,      "31",   "Failed to beat the AI Professor. Reset."},
};
const GardevoirRow* gardevoir_row(StoryBattle battle){
    for (const GardevoirRow& row : GARDEVOIR_ROWS){
        if (row.battle == battle){
            return &row;
        }
    }
    return nullptr;
}

}


const std::vector<StoryBattle>& all_story_battles(){
    static const std::vector<StoryBattle> battles = []{
        std::vector<StoryBattle> ret;
        for (const BattleRow& row : battle_rows()){
            ret.emplace_back(row.battle);
        }
        return ret;
    }();
    return battles;
}
std::string story_battle_name(StoryBattle battle){
    return battle_row(battle).name;
}

uint8_t StoryMove::learned_at(int level) const{
    return levels[level < 16 ? 0 : level < 36 ? 1 : 2];
}
bool StoryMove::can_be_known(int level) const{
    const uint8_t learned = learned_at(level);
    return learned != 0 && learned <= level;
}

const std::array<std::vector<StoryMove>, 4>& story_move_set(StoryLead lead){
    //  Only moves that are learned by level: they need no TM. U-turn is left out: it takes the
    //  lead out of the battle.
    //  The levels are from Pokemon Showdown (data/learnsets.ts, generation 9).
    static const std::array<std::vector<StoryMove>, 4> GARDEVOIR{};
    static const std::array<std::vector<StoryMove>, 4> SKELEDIRGE{{
        {{"torch-song", {0, 0, 36}, 140}, {"flamethrower", {28, 32, 32}, 135}, {"incinerate", {15, 17, 17}, 90}, {"ember", {1, 1, 1}, 60}},
        {{"shadow-ball", {0, 0, 38}, 120}, {"bite", {12, 12, 15}, 45}, {"lick", {0, 7, 7}, 30}},
        {{"hyper-voice", {32, 38, 42}, 90}, {"round", {7, 10, 10}, 60}, {"snarl", {21, 24, 24}, 50}, {"tackle", {1, 1, 1}, 40}},
        {{"flamethrower", {28, 32, 32}, 135}, {"incinerate", {15, 17, 17}, 90}, {"ember", {1, 1, 1}, 60}},
    }};
    static const std::array<std::vector<StoryMove>, 4> MEOWSCARADA{{
        {{"flower-trick", {0, 0, 36}, 157}, {"seed-bomb", {17, 20, 20}, 120}, {"magical-leaf", {13, 13, 13}, 70}, {"leafage", {1, 1, 1}, 60}},
        {{"night-slash", {0, 0, 38}, 110}, {"knock-off", {0, 0, 52}, 100}, {"bite", {7, 7, 7}, 65}},
        {{"play-rough", {36, 42, 47}, 85}, {"slash", {28, 33, 33}, 75}, {"quick-attack", {15, 15, 15}, 40}, {"scratch", {1, 1, 1}, 40}},
        {{"seed-bomb", {17, 20, 20}, 120}, {"magical-leaf", {13, 13, 13}, 70}, {"leafage", {1, 1, 1}, 60}},
    }};
    static const std::array<std::vector<StoryMove>, 4> QUAQUAVAL{{
        {
            {"aqua-step", {0, 0, 36}, 130}, {"liquidation", {35, 43, 47}, 127}, {"aqua-cutter", {21, 23, 21}, 105},
            {"water-pulse", {0, 17, 17}, 70}, {"aqua-jet", {13, 13, 13}, 60}, {"water-gun", {1, 1, 1}, 50},
        },
        {{"close-combat", {0, 0, 58}, 160}, {"low-sweep", {0, 19, 17}, 97}, {"double-hit", {17, 1, 1}, 60}, {"pound", {1, 1, 1}, 40}},
        {{"acrobatics", {31, 38, 43}, 100}, {"air-slash", {24, 27, 27}, 60}, {"wing-attack", {10, 10, 10}, 60}},
        {{"liquidation", {35, 43, 47}, 127}, {"aqua-cutter", {21, 23, 21}, 105}, {"aqua-jet", {13, 13, 13}, 60}, {"water-gun", {1, 1, 1}, 50}},
    }};
    switch (lead){
    case StoryLead::GARDEVOIR:
        return GARDEVOIR;
    case StoryLead::SKELEDIRGE:
        return SKELEDIRGE;
    case StoryLead::MEOWSCARADA:
        return MEOWSCARADA;
    case StoryLead::QUAQUAVAL:
        return QUAQUAVAL;
    }
    throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "story_move_set: Unknown lead.");
}

std::vector<SinglesMoveEntry> story_moves(StoryLead lead, StoryBattle battle){
    const BattleRow& row = battle_row(battle);
    switch (lead){
    case StoryLead::GARDEVOIR:{
        const GardevoirRow* table = gardevoir_row(battle);
        return parse_moves(table == nullptr ? "1" : table->moves);
    }
    case StoryLead::SKELEDIRGE:
        return parse_moves(row.skeledirge);
    case StoryLead::MEOWSCARADA:
        return parse_moves(row.meowscarada);
    case StoryLead::QUAQUAVAL:
        return parse_moves(row.quaquaval);
    }
    throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "story_moves: Unknown lead.");
}



//  The list of moves in a battle.

namespace{

//  Measured on the pictures of TerastallizingDetector. The four lines have the same distance as
//  in MoveSelectDetector.
const double MENU_LINE = 0.103549;
const ImageFloatBox MENU_NAME(0.7695, 0.5600, 0.2050, 0.0460);
const ImageFloatBox MENU_EFFECT(0.7719, 0.6157, 0.0167, 0.0297);
const ImageFloatBox MENU_PP(0.9110, 0.6148, 0.0640, 0.0315);

ImageFloatBox menu_box(const ImageFloatBox& first, int slot){
    return ImageFloatBox(first.x, first.y + MENU_LINE * slot, first.width, first.height);
}

int red(uint32_t pixel){ return (int)((pixel >> 16) & 0xff); }
int green(uint32_t pixel){ return (int)((pixel >> 8) & 0xff); }
int blue(uint32_t pixel){ return (int)(pixel & 0xff); }

struct Blob{
    size_t min_x = 0;
    size_t min_y = 0;
    size_t max_x = 0;
    size_t max_y = 0;
    size_t area = 0;
    size_t width() const{ return max_x - min_x + 1; }
    size_t height() const{ return max_y - min_y + 1; }
};

//  A small picture as black and white.
class Ink{
public:
    template <typename IsInk>
    Ink(const ImageViewRGB32& image, IsInk&& is_ink)
        : m_width(image.width()), m_height(image.height()), m_pixels(m_width * m_height)
    {
        for (size_t y = 0; y < m_height; y++){
            for (size_t x = 0; x < m_width; x++){
                m_pixels[y * m_width + x] = is_ink(image.pixel(x, y));
            }
        }
    }
    bool get(size_t x, size_t y) const{ return m_pixels[y * m_width + x]; }

    //  The connected pieces of at least this many pixels.
    std::vector<Blob> blobs(size_t min_area) const{
        std::vector<Blob> ret;
        std::vector<bool> seen(m_pixels.size());
        for (size_t start = 0; start < m_pixels.size(); start++){
            if (!m_pixels[start] || seen[start]){
                continue;
            }
            Blob blob{start % m_width, start / m_width, start % m_width, start / m_width, 0};
            std::vector<size_t> todo{start};
            seen[start] = true;
            while (!todo.empty()){
                const size_t x = todo.back() % m_width;
                const size_t y = todo.back() / m_width;
                todo.pop_back();
                blob.area++;
                blob.min_x = std::min(blob.min_x, x);
                blob.max_x = std::max(blob.max_x, x);
                blob.min_y = std::min(blob.min_y, y);
                blob.max_y = std::max(blob.max_y, y);
                for (size_t ny = y == 0 ? 0 : y - 1; ny <= std::min(y + 1, m_height - 1); ny++){
                    for (size_t nx = x == 0 ? 0 : x - 1; nx <= std::min(x + 1, m_width - 1); nx++){
                        const size_t index = ny * m_width + nx;
                        if (m_pixels[index] && !seen[index]){
                            seen[index] = true;
                            todo.emplace_back(index);
                        }
                    }
                }
            }
            if (blob.area >= min_area){
                ret.emplace_back(blob);
            }
        }
        return ret;
    }

private:
    size_t m_width;
    size_t m_height;
    std::vector<bool> m_pixels;
};

//  The sign before "Effective": a circle, a triangle (not very), two circles (super) or a cross
//  (no effect). Only the circle and the triangle are on a stored picture of the game.
MoveEffect read_effect(const ImageViewRGB32& image){
    //  The line of the cursor is yellow with dark letters. The others are dark with white ones.
    size_t yellow = 0;
    for (size_t y = 0; y < image.height(); y++){
        for (size_t x = 0; x < image.width(); x++){
            const uint32_t pixel = image.pixel(x, y);
            yellow += red(pixel) > 180 && green(pixel) > 150 && blue(pixel) < 100;
        }
    }
    const bool selected = yellow * 3 > image.width() * image.height();
    const Ink ink(image, [=](uint32_t pixel){
        return selected
            ? std::max({red(pixel), green(pixel), blue(pixel)}) < 130
            : std::min({red(pixel), green(pixel), blue(pixel)}) > 170;
    });

    const std::vector<Blob> blobs = ink.blobs(image.width() * image.height() / 40);
    const auto iter = std::max_element(
        blobs.begin(), blobs.end(),
        [](const Blob& a, const Blob& b){ return a.width() * a.height() < b.width() * b.height(); }
    );
    if (iter == blobs.end()){
        return MoveEffect::UNKNOWN;
    }
    const Blob& sign = *iter;
    const double width = (double)sign.width();
    const double height = (double)sign.height();
    const double box_height = (double)image.height();
    if (height < box_height * 0.45 || height > box_height * 0.90 || width < height * 0.75 || width > height * 1.4){
        return MoveEffect::UNKNOWN;
    }

    //  How wide the sign is at its top and at its bottom.
    const size_t rows = std::max<size_t>(1, (size_t)(height * 0.12 + 0.5));
    auto width_of_rows = [&](size_t first){
        double sum = 0;
        for (size_t y = first; y < first + rows; y++){
            size_t left = sign.max_x + 1;
            size_t right = 0;
            for (size_t x = sign.min_x; x <= sign.max_x; x++){
                if (ink.get(x, y)){
                    left = std::min(left, x);
                    right = std::max(right, x);
                }
            }
            sum += left <= right ? (double)(right - left + 1) : 0;
        }
        return sum / (double)rows / width;
    };
    const double top = width_of_rows(sign.min_y);
    const double bottom = width_of_rows(sign.max_y + 1 - rows);

    //  What is inside, away from the line of a circle.
    size_t filled = 0;
    size_t inside = 0;
    const double center_x = ((double)sign.min_x + (double)sign.max_x) / 2;
    const double center_y = ((double)sign.min_y + (double)sign.max_y) / 2;
    for (size_t y = sign.min_y; y <= sign.max_y; y++){
        for (size_t x = sign.min_x; x <= sign.max_x; x++){
            const double dx = ((double)x - center_x) / width;
            const double dy = ((double)y - center_y) / height;
            if (dx * dx + dy * dy <= 0.28 * 0.28){
                inside++;
                filled += ink.get(x, y);
            }
        }
    }
    const bool has_inside = filled * 10 > inside;

    if (top < 0.45 && bottom > 0.80){
        return MoveEffect::NOT_VERY;
    }
    if (top > 0.75 && bottom > 0.75){
        return has_inside ? MoveEffect::NO_EFFECT : MoveEffect::UNKNOWN;
    }
    if (top < 0.75 && bottom < 0.75){
        return has_inside ? MoveEffect::SUPER_EFFECTIVE : MoveEffect::EFFECTIVE;
    }
    return MoveEffect::UNKNOWN;
}

//  "0/10" is the only number of PP that starts with a 0.
bool read_no_pp(Logger& logger, const ImageViewRGB32& image){
    const Ink ink(image, [](uint32_t pixel){
        return std::min({red(pixel), green(pixel), blue(pixel)}) > 170;
    });
    std::vector<Blob> blobs = ink.blobs(image.height());
    for (const Blob& blob : blobs){
        //  Not a clean picture.
        if (blob.height() * 2 < image.height() || blob.height() == image.height()){
            return false;
        }
    }
    //  "0/ 5" or "0/10".
    if (blobs.size() < 3 || blobs.size() > 4){
        return false;
    }
    std::sort(blobs.begin(), blobs.end(), [](const Blob& a, const Blob& b){ return a.min_x < b.min_x; });

    //  The number is in the middle of its box. If it isn't, there was one more digit before it.
    const double center = (double)(blobs.front().min_x + blobs.back().max_x) / 2 / (double)image.width();
    if (center > 0.53){
        return false;
    }
    const Blob& first = blobs.front();
    return OCR::read_number_waterfill(
        logger,
        image.sub_image(first.min_x, first.min_y, first.width(), first.height()),
        0xffaaaaaa, 0xffffffff
    ) == 0;
}

void read_names(MoveMenu& menu, Logger& logger, Language language, const ImageViewRGB32& screen){
    if (language == Language::None){
        return;
    }
    for (int slot = 0; slot < 4; slot++){
        const OCR::StringMatchResult result = PokemonMovesOCR::instance().read_substring(
            logger, language,
            extract_box_reference(screen, menu_box(MENU_NAME, slot)),
            OCR::BLACK_OR_WHITE_TEXT_FILTERS()
        );
        if (result.results.size() == 1){
            menu[slot].slug = result.results.begin()->second.token;
        }
    }
}
void read_signs(MoveMenu& menu, Logger& logger, const ImageViewRGB32& screen){
    for (int slot = 0; slot < 4; slot++){
        menu[slot].effect = read_effect(extract_box_reference(screen, menu_box(MENU_EFFECT, slot)));
        menu[slot].no_pp = read_no_pp(logger, extract_box_reference(screen, menu_box(MENU_PP, slot)));
    }
}

}


std::string MenuMove::to_str() const{
    std::string str = slug.empty() ? "?" : slug;
    switch (effect){
    case MoveEffect::UNKNOWN:
        break;
    case MoveEffect::SUPER_EFFECTIVE:
        str += " (super effective)";
        break;
    case MoveEffect::EFFECTIVE:
        str += " (effective)";
        break;
    case MoveEffect::NOT_VERY:
        str += " (not very effective)";
        break;
    case MoveEffect::NO_EFFECT:
        str += " (no effect)";
        break;
    }
    return no_pp ? str + " (no PP)" : str;
}

MoveMenu read_move_menu(Logger& logger, Language language, const ImageViewRGB32& screen){
    MoveMenu menu;
    read_names(menu, logger, language, screen);
    read_signs(menu, logger, screen);
    return menu;
}

int choose_story_move(
    StoryLead lead, SinglesMoveType wanted,
    const MoveMenu& menu, const std::array<bool, 4>& refused
){
    const std::array<std::vector<StoryMove>, 4>& set = story_move_set(lead);

    auto strength = [&](const std::string& slug) -> int{
        for (const std::vector<StoryMove>& slot : set){
            for (const StoryMove& move : slot){
                if (move.slug == slug){
                    return move.strength;
                }
            }
        }
        return -1;
    };

    size_t names = 0;
    size_t known = 0;
    bool any_effect = false;
    for (const MenuMove& move : menu){
        names += !move.slug.empty();
        known += !move.slug.empty() && strength(move.slug) >= 0;
        any_effect |= move.effect != MoveEffect::UNKNOWN;
    }
    if (names >= 2 && known == 0){
        return -1;
    }

    auto usable = [&](int slot){ return !menu[slot].no_pp && !refused[slot]; };
    auto score = [&](int slot) -> double{
        const MenuMove& move = menu[slot];
        double value = 100;
        if (known > 0){
            const int power = move.slug.empty() ? 50 : strength(move.slug);
            //  A move that is not in the set: an attack only if the menu says what it does.
            value = power >= 0 ? power : move.effect != MoveEffect::UNKNOWN ? 40 : 0;
        }else if (any_effect && move.effect == MoveEffect::UNKNOWN){
            value = 0;
        }
        switch (move.effect){
        case MoveEffect::UNKNOWN:
        case MoveEffect::EFFECTIVE:
            return value;
        case MoveEffect::SUPER_EFFECTIVE:
            return value * 2;
        case MoveEffect::NOT_VERY:
            return value / 2;
        case MoveEffect::NO_EFFECT:
            return 0;
        }
        return value;
    };

    //  Where the wanted move is.
    const int wanted_slot = std::clamp((int)wanted - (int)SinglesMoveType::Move1, 0, 3);
    int planned = -1;
    if (known == 0){
        planned = wanted_slot;
    }else{
        for (const StoryMove& move : set[wanted_slot]){
            for (int slot = 0; slot < 4 && planned < 0; slot++){
                if (menu[slot].slug == move.slug && usable(slot)){
                    planned = slot;
                }
            }
        }
    }
    if (planned >= 0 && !usable(planned)){
        planned = -1;
    }

    //  The table knows the opponent, but the menu knows better. Without a sign in the menu, take
    //  the move of the table, unless another one is so strong that it does more, even if the
    //  opponent resists it. That is so for a starter that does not have its best moves yet.
    if (planned >= 0 && menu[planned].effect == MoveEffect::UNKNOWN){
        int strongest = planned;
        for (int slot = 0; slot < 4; slot++){
            if (usable(slot) && score(slot) > score(strongest)){
                strongest = slot;
            }
        }
        return score(planned) * 3 <= score(strongest) ? strongest : planned;
    }

    int best = -1;
    double best_score = -1;
    for (int slot = 0; slot < 4; slot++){
        if (!usable(slot)){
            continue;
        }
        const double value = score(slot) * (slot == planned ? 1.3 : 1.0);
        if (value > best_score){
            best = slot;
            best_score = value;
        }
    }
    //  Nothing left: the game uses Struggle, whatever is chosen.
    return best < 0 ? 0 : best;
}



//  Running a battle.

namespace{

//  With the Gardevoir: what the segments did before there was a choice.
void run_gardevoir_battle(
    VideoStream& stream, ProControllerContext& context,
    StoryBattle battle, BattleStopCondition stop_condition,
    std::unordered_set<CallbackEnum> enum_optional_callbacks,
    bool detect_wipeout
){
    const GardevoirRow* table = gardevoir_row(battle);
    if (table != nullptr){
        bool terastallized = false;
        if (!run_pokemon(stream, context, parse_moves(table->moves), true, terastallized)){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT, table->lost, stream
            );
        }
        return;
    }
    switch (battle_row(battle).kind){
    case BattleKind::TRAINER:
        run_trainer_battle_press_A(stream, context, stop_condition, std::move(enum_optional_callbacks), detect_wipeout);
        return;
    case BattleKind::DOUBLE:
        run_trainer_double_battle_press_A(stream, context, stop_condition, std::move(enum_optional_callbacks), detect_wipeout);
        return;
    case BattleKind::WILD:
        run_wild_battle_press_A(stream, context, stop_condition, std::move(enum_optional_callbacks), detect_wipeout);
        return;
    }
}


//  With "My starter": the state of one battle.
class StarterBattle{
public:
    StarterBattle(VideoStream& stream, const StoryTeam& team, const BattleRow& row)
        : m_stream(stream)
        , m_team(team)
        , m_kind(row.kind)
        , m_moves(story_moves(team.lead, row.battle))
    {}

    void new_opponent(){
        //  The same question can still be on the screen after the press.
        if (!m_had_turn){
            return;
        }
        m_had_turn = false;
        m_opponent++;
        m_stream.log("Opponent " + std::to_string(m_opponent + 1) + " of the battle.");
    }
    void battle_menu(){
        m_had_turn = true;
        m_move_selects = 0;
        m_refused = {};
        m_last_slot = -1;
    }
    void move_select(ProControllerContext& context, MoveSelectWatcher& watcher);

private:
    //  The menu is not what it should be: what the program did without a choice.
    void mash_first_move(ProControllerContext& context){
        select_top_move(m_stream, context, m_move_selects);
    }

private:
    VideoStream& m_stream;
    const StoryTeam& m_team;
    const BattleKind m_kind;
    const std::vector<SinglesMoveEntry> m_moves;

    size_t m_opponent = 0;
    bool m_had_turn = false;        //  Against this opponent.
    size_t m_move_selects = 0;      //  Since the last battle menu.
    int m_last_slot = -1;
    std::array<bool, 4> m_refused{};
    std::optional<MoveMenu> m_menu;
    bool m_terastallized = false;
};

void StarterBattle::move_select(ProControllerContext& context, MoveSelectWatcher& watcher){
    m_move_selects++;
    m_had_turn = true;

    //  The menu is still there after the move was chosen twice: no PP left, or the opponent
    //  prevents it (Taunt, Disable, Torment).
    if (m_move_selects > 2 && m_last_slot >= 0 && !m_refused[m_last_slot]){
        m_stream.log("Move " + std::to_string(m_last_slot + 1) + " can't be chosen. Taking another one.", COLOR_RED);
        m_refused[m_last_slot] = true;
        if (std::all_of(m_refused.begin(), m_refused.end(), [](bool x){ return x; })){
            m_refused = {};
        }
    }

    const VideoSnapshot screen = m_stream.video().snapshot();
    if (!screen || watcher.detect_slot(screen) < 0){
        m_stream.log("The list of moves is not recognized. Mashing A.", COLOR_RED);
        mash_first_move(context);
        return;
    }

    //  The names stay the same during a battle, unless there is a second Pokemon.
    if (!m_menu || m_kind == BattleKind::DOUBLE){
        m_menu = MoveMenu{};
        read_names(*m_menu, m_stream.logger(), m_team.language, screen);
    }
    read_signs(*m_menu, m_stream.logger(), screen);
    std::string text = "Moves: ";
    for (const MenuMove& move : *m_menu){
        text += move.to_str() + (&move == &m_menu->back() ? "" : ", ");
    }
    m_stream.log(text);

    const SinglesMoveEntry& entry = m_moves[std::min(m_opponent, m_moves.size() - 1)];
    const int slot = choose_story_move(m_team.lead, entry.type, *m_menu, m_refused);
    if (slot < 0){
        m_stream.log("These are not the moves of the first Pokemon. Mashing A.");
        mash_first_move(context);
        return;
    }

    //  Not again if the menu came back: R would turn it off.
    if (entry.terastallize && !m_terastallized && m_move_selects <= 1 && TerastallizingDetector(COLOR_CYAN).detect(screen)){
        m_stream.log("Terastallizing.");
        pbf_press_button(context, BUTTON_R, 160ms, 1000ms);
        m_terastallized = true;
    }

    if (!watcher.move_to_slot(m_stream, context, (uint8_t)slot)){
        m_stream.log("Unable to choose move " + std::to_string(slot + 1) + ". Mashing A.", COLOR_RED);
        mash_first_move(context);
        return;
    }
    m_stream.log("Using move " + std::to_string(slot + 1) + ".", COLOR_BLUE);
    m_last_slot = slot;
    if (m_kind == BattleKind::TRAINER){
        pbf_press_button(context, BUTTON_A, 160ms, 840ms);
    }else{
        //  Also for the target. The game can ask for it in phase 2 of a Titan too, with Arven there.
        pbf_mash_button(context, BUTTON_A, 800ms);
    }
}


//  The double battles without a friend next to you.
bool two_of_yours(StoryBattle battle){
    return battle == StoryBattle::MONTENEVERA_TRAINER_1 ||
        battle == StoryBattle::MONTENEVERA_TRAINER_2 ||
        battle == StoryBattle::MONTENEVERA_TRAINER_3 ||
        battle == StoryBattle::RYME;
}

//  The same as run_battle_press_A() in PokemonSV_WorldNavigation.cpp, but with a choice of moves.
void run_starter_battle(
    VideoStream& stream, ProControllerContext& context,
    const StoryTeam& team, const BattleRow& row,
    BattleStopCondition stop_condition,
    const std::unordered_set<CallbackEnum>& enum_optional_callbacks,
    bool detect_wipeout
){
    const Milliseconds SAME_TALK = 8000ms;
    const size_t MAX_PAGES_IN_BATTLE = 3;
    const Seconds TIMEOUT(120);

    StarterBattle battle(stream, team, row);
    size_t num_times_seen_overworld = 0;
    size_t timeouts = 0;
    size_t pages = 0;       //  Of a talk, since the last turn.
    size_t sent_out = 0;
    WallClock last_page = WallClock::min();

    while (true){
        NormalBattleMenuWatcher battle_menu(COLOR_BLUE);
        MoveSelectWatcher       move_select(COLOR_YELLOW);
        SwapMenuWatcher         fainted(COLOR_PURPLE);
        NextPokemonOrRunWatcher next_or_run(COLOR_PURPLE);
        OverworldWatcher        overworld(stream.logger(), COLOR_CYAN);
        AdvanceDialogWatcher    dialog(COLOR_RED);
        DialogArrowWatcher      dialog_arrow(COLOR_RED, stream.overlay(), {0.850, 0.820, 0.020, 0.050}, 0.8365, 0.846);
        GradientArrowWatcher    next_pokemon(COLOR_BLUE, GradientArrowType::RIGHT, {0.50, 0.51, 0.30, 0.10});
        GradientArrowWatcher    bag(COLOR_BLUE, GradientArrowType::RIGHT, {0.10, 0.10, 0.05, 0.90});
        GradientArrowWatcher    select_move_target(COLOR_BLUE, GradientArrowType::DOWN, {0.38, 0.08, 0.25, 0.1});

        std::vector<PeriodicInferenceCallback> callbacks{battle_menu, move_select, fainted, overworld, dialog};
        std::vector<CallbackEnum> callback_enums{
            CallbackEnum::BATTLE, CallbackEnum::MOVE_SELECT, CallbackEnum::SWAP_MENU,
            CallbackEnum::OVERWORLD, CallbackEnum::ADVANCE_DIALOG,
        };
        auto add_optional = [&](CallbackEnum callback_enum, PeriodicInferenceCallback callback, bool always){
            if (always || enum_optional_callbacks.contains(callback_enum)){
                callback_enums.emplace_back(callback_enum);
                callbacks.emplace_back(callback);
            }
        };
        add_optional(CallbackEnum::DIALOG_ARROW,        dialog_arrow,       false);
        add_optional(CallbackEnum::NEXT_POKEMON,        next_pokemon,       row.kind != BattleKind::DOUBLE);
        add_optional(CallbackEnum::BATTLE_BAG,          bag,                row.kind == BattleKind::WILD);
        add_optional(CallbackEnum::SELECT_MOVE_TARGET,  select_move_target, row.kind == BattleKind::DOUBLE);
        add_optional(CallbackEnum::NEXT_POKEMON_OR_RUN, next_or_run,        row.kind == BattleKind::WILD);

        context.wait_for_all_requests();
        const int ret = wait_until(stream, context, TIMEOUT, callbacks);
        context.wait_for(std::chrono::milliseconds(100));
        if (ret < 0){
            if (pages > 0){
                stream.log("Nothing after the conversation for 2 minutes: the battle is over.");
                return;
            }
            timeouts++;
            if (timeouts >= 3){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "run_story_battle(): Timed out. Did not detect expected stop condition.",
                    stream
                );
            }
            stream.log("Nothing recognized for 2 minutes. Mashing A.", COLOR_RED);
            pbf_mash_button(context, BUTTON_A, 1000ms);
            continue;
        }
        timeouts = 0;

        switch (callback_enums[ret]){
        case CallbackEnum::BATTLE:
            stream.log("Detected battle menu.");
            pages = 0;
            battle.battle_menu();
            pbf_press_button(context, BUTTON_A, 160ms, 840ms);
            break;
        case CallbackEnum::MOVE_SELECT:
            stream.log("Detected move select.");
            pages = 0;
            battle.move_select(context, move_select);
            break;
        case CallbackEnum::OVERWORLD:
            stream.log("Detected overworld, battle over.");
            num_times_seen_overworld++;
            if (stop_condition == BattleStopCondition::STOP_OVERWORLD || pages > 0){
                return;
            }
            if (num_times_seen_overworld > 30){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "run_story_battle(): Stuck in overworld. Did not detect expected stop condition.",
                    stream
                );
            }
            break;
        case CallbackEnum::ADVANCE_DIALOG:
            stream.log("Detected dialog.");
            if (detect_wipeout){
                context.wait_for_all_requests();
                if (WipeoutDetector().detect(stream.video().snapshot())){
                    OperationFailedExceptionWithScreenshot::fire(
                        ErrorReportMode::SEND_ERROR_REPORT,
                        "run_story_battle(): Detected wipeout. All pokemon fainted.",
                        stream
                    );
                }
            }
            if (stop_condition == BattleStopCondition::STOP_DIALOG){
                //  A leader speaks before the last Pokemon Terastallizes, and the battle goes on.
                //  The talk after the battle comes some time later, or is longer.
                if (!row.talks || pages >= MAX_PAGES_IN_BATTLE || (pages > 0 && current_time() - last_page > SAME_TALK)){
                    return;
                }
                pages++;
                stream.log("This can be a conversation in the middle of the battle. Going on.");
            }
            pbf_press_button(context, BUTTON_A, 160ms, 840ms);
            context.wait_for_all_requests();
            last_page = current_time();
            break;
        case CallbackEnum::DIALOG_ARROW:
            stream.log("Detected dialog arrow.");
            pbf_press_button(context, BUTTON_A, 160ms, 840ms);
            break;
        case CallbackEnum::NEXT_POKEMON:
            if (row.kind == BattleKind::WILD){
                //  "Use next Pokemon?" The list after it is the end of this battle.
                stream.log("Your Pokemon fainted.", COLOR_RED);
                pbf_press_button(context, BUTTON_A, 160ms, 840ms);
                break;
            }
            stream.log("Detected prompt for bringing in next pokemon. Keep current pokemon.");
            battle.new_opponent();
            pbf_mash_button(context, BUTTON_B, 800ms);
            break;
        case CallbackEnum::NEXT_POKEMON_OR_RUN:
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "run_story_battle(): Lead pokemon fainted.",
                stream
            );
        case CallbackEnum::SWAP_MENU:
            if (two_of_yours(row.battle) && sent_out < 20){
                //  Mostly the second one, and the first one can still win. If it was the first one,
                //  the others lose, and that ends the battle too. The same steps as in
                //  run_singles_battle(): one place further each time.
                stream.log("One of your two Pokemon fainted. Sending out another one.", COLOR_ORANGE);
                sent_out++;
                pbf_press_dpad(context, DPAD_DOWN, 160ms, 840ms);
                pbf_press_button(context, BUTTON_A, 160ms, 840ms);
                pbf_press_button(context, BUTTON_A, 160ms, 840ms);
                pbf_mash_button(context, BUTTON_B, 2000ms);
                break;
            }
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "run_story_battle(): Lead pokemon fainted.",
                stream
            );
        case CallbackEnum::SELECT_MOVE_TARGET:
            stream.log("Detected arrows to select move target. Press A.");
            pbf_press_button(context, BUTTON_A, 160ms, 840ms);
            break;
        case CallbackEnum::BATTLE_BAG:
            stream.log("Detected Bag. Press B. Hold Dpad Up so cursor is back on 'Battle'.");
            pbf_mash_button(context, BUTTON_B, 800ms);
            pbf_press_dpad(context, DPAD_UP, 2000ms, 100ms);
            break;
        default:
            throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "run_story_battle: Unknown callback triggered.");
        }
    }
}

}


void run_story_battle(
    VideoStream& stream, ProControllerContext& context,
    const StoryTeam& team, StoryBattle battle,
    BattleStopCondition stop_condition,
    std::unordered_set<CallbackEnum> enum_optional_callbacks,
    bool detect_wipeout
){
    if (team.lead == StoryLead::GARDEVOIR){
        run_gardevoir_battle(stream, context, battle, stop_condition, std::move(enum_optional_callbacks), detect_wipeout);
        return;
    }
    const BattleRow& row = battle_row(battle);
    stream.log(std::string("Battle of the story with your starter: ") + row.name, COLOR_ORANGE);
    run_starter_battle(stream, context, team, row, stop_condition, enum_optional_callbacks, detect_wipeout);
}



//  The moves of the first Pokemon.

namespace{

//  From the overworld to the page with the moves, ready to change their order. The same way as
//  swap_starter_moves().
void open_move_order(const ProgramInfo& info, VideoStream& stream, ProControllerContext& context){
    press_Bs_to_back_to_overworld(info, stream, context);
    //  This presses A on the first Pokemon, which opens its small menu. "Check summary" is the
    //  first line there.
    enter_menu_from_overworld(info, stream, context, 0, MenuSide::LEFT);
    context.wait_for_all_requests();
    PokemonSummaryWatcher summary(COLOR_MAGENTA);
    const int ret = run_until<ProControllerContext>(
        stream, context,
        [](ProControllerContext& context){
            for (int c = 0; c < 3; c++){
                pbf_press_button(context, BUTTON_A, 160ms, 4840ms);
            }
        },
        {summary}
    );
    if (ret < 0){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "The summary of the first Pokemon did not open.",
            stream
        );
    }
    context.wait_for(std::chrono::milliseconds(500));
    pbf_press_dpad(context, DPAD_RIGHT, 160ms, 1000ms);
    pbf_press_button(context, BUTTON_Y, 160ms, 640ms);
    context.wait_for_all_requests();
}

std::array<std::string, 4> read_move_order(VideoStream& stream, ProControllerContext& context, Language language){
    const PokemonMovesReader reader(language);
    std::array<std::string, 4> moves;
    for (int attempt = 0; attempt < 3; attempt++){
        context.wait_for_all_requests();
        const VideoSnapshot screen = stream.video().snapshot();
        for (int8_t slot = 0; screen && slot < 4; slot++){
            try{
                moves[slot] = reader.read_move(stream.logger(), screen, slot);
            }catch (OperationFailedException&){
                moves[slot].clear();    //  More than one move fits.
            }
        }
        if (!moves[0].empty()){
            break;
        }
        context.wait_for(std::chrono::milliseconds(1000));
    }
    stream.log("Moves of the first Pokemon: " + moves[0] + ", " + moves[1] + ", " + moves[2] + ", " + moves[3]);
    return moves;
}

std::array<std::string, 4> open_and_read(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context, Language language
){
    for (int attempt = 0;; attempt++){
        open_move_order(info, stream, context);
        const std::array<std::string, 4> moves = read_move_order(stream, context, language);
        if (!moves[0].empty()){
            return moves;
        }
        if (attempt >= 1){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "Unable to read the moves of the first Pokemon.\n" + language_warning(language),
                stream
            );
        }
    }
}

//  From the page of open_move_order(): the cursor is on slot 1. This is what
//  swap_starter_moves() presses too.
void swap_with_first(ProControllerContext& context, int slot){
    pbf_press_button(context, BUTTON_A, 160ms, 340ms);
    for (int c = 0; c < slot; c++){
        pbf_press_dpad(context, DPAD_DOWN, 160ms, 340ms);
    }
    pbf_press_button(context, BUTTON_A, 160ms, 840ms);
}

int slot_of(const std::array<std::string, 4>& moves, const std::string& slug){
    const auto iter = std::find(moves.begin(), moves.end(), slug);
    return iter == moves.end() ? -1 : (int)(iter - moves.begin());
}

//  From the page of open_move_order(), with these moves on it. "moves" is what is there after it.
bool put_first(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    Language language, const std::string& move_slug, std::array<std::string, 4>& moves
){
    for (int attempt = 0; attempt < 4; attempt++){
        const int slot = slot_of(moves, move_slug);
        if (slot <= 0){
            return slot == 0;
        }
        if (attempt > 0){
            //  Not where it should be. The cursor is only known on a page that just opened.
            moves = open_and_read(info, stream, context, language);
            if (slot_of(moves, move_slug) != slot){
                continue;
            }
        }
        stream.log("Swapping move 1 with move " + std::to_string(slot + 1) + ": " + move_slug);
        swap_with_first(context, slot);
        moves = read_move_order(stream, context, language);
    }
    return slot_of(moves, move_slug) == 0;
}

}


std::array<std::string, 4> read_lead_moves(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    Language language
){
    const std::array<std::string, 4> moves = open_and_read(info, stream, context, language);
    press_Bs_to_back_to_overworld(info, stream, context);
    return moves;
}

bool lead_moves_are(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    Language language, const std::vector<std::string>& moves
){
    const std::array<std::string, 4> actual = read_lead_moves(info, stream, context, language);
    return moves.size() <= actual.size() && std::equal(moves.begin(), moves.end(), actual.begin());
}

bool put_move_first(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    Language language, const std::string& move_slug
){
    std::array<std::string, 4> moves = open_and_read(info, stream, context, language);
    const bool first = put_first(info, stream, context, language, move_slug, moves);
    press_Bs_to_back_to_overworld(info, stream, context);
    return first;
}


namespace{

//  What the lead should know: for each slot the best move of the set that is not needed for a
//  slot before it, without the ones that it can't learn yet.
std::vector<std::string> wanted_moves(
    StoryLead lead, uint8_t level,
    const std::array<std::string, 4>& known, const std::set<std::string>& not_in_list
){
    std::vector<std::string> wanted;
    for (const std::vector<StoryMove>& slot : story_move_set(lead)){
        for (const StoryMove& move : slot){
            const bool has_it = slot_of(known, move.slug) >= 0;
            const bool can_learn = (level == 0 || move.can_be_known(level)) && !not_in_list.contains(move.slug);
            if ((has_it || can_learn) && std::find(wanted.begin(), wanted.end(), move.slug) == wanted.end()){
                wanted.emplace_back(move.slug);
                break;
            }
        }
    }
    return wanted;
}

}

LeadMoves prepare_lead_moves(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    const StoryTeam& team, uint8_t level,
    bool remember_moves
){
    LeadMoves ret;
    if (team.lead == StoryLead::GARDEVOIR){
        return ret;
    }
    if (team.language == Language::None){
        ret.problem = "Choose the language of the game: the names of the moves have to be read.";
        return ret;
    }

    ret.moves = open_and_read(info, stream, context, team.language);

    //  Looking through "Remember Moves" for a move that is not there takes up to a minute.
    const size_t MAX_NOT_IN_LIST = 3;
    std::set<std::string> not_in_list;
    std::vector<std::string> wanted;
    bool has_four = false;
    for (int attempt = 0; remember_moves && attempt < 8; attempt++){
        wanted = wanted_moves(team.lead, level, ret.moves, not_in_list);
        const auto missing = std::find_if(
            wanted.begin(), wanted.end(),
            [&](const std::string& slug){ return slot_of(ret.moves, slug) < 0; }
        );
        if (missing == wanted.end() || not_in_list.size() >= MAX_NOT_IN_LIST){
            break;
        }

        //  The new move replaces the first one, if there are four.
        has_four |= std::none_of(ret.moves.begin(), ret.moves.end(), [](const std::string& x){ return x.empty(); });
        if (has_four && std::find(wanted.begin(), wanted.end(), ret.moves[0]) != wanted.end()){
            const auto useless = std::find_if(
                ret.moves.begin(), ret.moves.end(),
                [&](const std::string& slug){ return std::find(wanted.begin(), wanted.end(), slug) == wanted.end(); }
            );
            if (useless == ret.moves.end() || !put_first(info, stream, context, team.language, std::string(*useless), ret.moves)){
                break;
            }
        }

        stream.log("Remembering a move: " + *missing, COLOR_BLUE);
        press_Bs_to_back_to_overworld(info, stream, context);
        enter_menu_from_overworld(info, stream, context, -1);
        if (remember_move(info, stream, context, team.language, 0, *missing) == RememberMoveResult::NOT_IN_LIST){
            stream.log("It is not in the list yet: " + *missing, COLOR_ORANGE);
            not_in_list.insert(*missing);
        }
        const std::string replaced = ret.moves[0];
        ret.moves = open_and_read(info, stream, context, team.language);
        //  Then the move that could not be read was one too.
        has_four |= slot_of(ret.moves, replaced) < 0;
    }

    //  The best one that it knows comes first.
    const std::vector<StoryMove>& first = story_move_set(team.lead)[0];
    const auto best = std::find_if(
        first.begin(), first.end(),
        [&](const StoryMove& move){ return slot_of(ret.moves, move.slug) >= 0; }
    );
    if (best == first.end()){
        ret.problem = "The first Pokemon does not know " + first.back().slug + " or a better move. "
            "It has to be your starter. Put it in the first place of your party, or teach it one of its own moves.";
    }else if (!put_first(info, stream, context, team.language, best->slug, ret.moves)){
        ret.problem = "Put this move in the first place by hand, in the summary of your starter: " + best->slug;
    }
    press_Bs_to_back_to_overworld(info, stream, context);
    if (!ret.problem.empty()){
        stream.log(ret.problem, COLOR_RED);
    }
    return ret;
}



//  Tests

namespace{

class Test_StoryMoves_Tables : public UnitTest{
public:
    Test_StoryMoves_Tables() : UnitTest("PokemonSV::StoryMoves - the tables") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        if (all_story_battles().size() != (size_t)StoryBattle::AI_TURO + 1){
            return std::string("Not every battle has one row.");
        }
        const std::vector<StoryLead> LEADS{
            StoryLead::GARDEVOIR, StoryLead::SKELEDIRGE, StoryLead::MEOWSCARADA, StoryLead::QUAQUAVAL,
        };
        for (size_t c = 0; c < all_story_battles().size(); c++){
            const StoryBattle battle = all_story_battles()[c];
            if (battle != (StoryBattle)c){
                return story_battle_name(battle) + " is not in the order of StoryBattle.";
            }
            for (const StoryLead lead : LEADS){
                const std::vector<SinglesMoveEntry> moves = story_moves(lead, battle);
                if (moves.empty() || moves.size() > 6){
                    return story_battle_name(battle) + " has " + std::to_string(moves.size()) + " moves.";
                }
                size_t terastallizations = 0;
                for (const SinglesMoveEntry& move : moves){
                    terastallizations += move.terastallize;
                }
                if (terastallizations > 1){
                    return story_battle_name(battle) + " Terastallizes more than once.";
                }
            }
        }
        for (const StoryLead lead : LEADS){
            for (const std::vector<StoryMove>& slot : story_move_set(lead)){
                if (lead == StoryLead::GARDEVOIR){
                    continue;
                }
                if (slot.empty() || !slot.back().can_be_known(19)){
                    return slot.empty() ? "A slot has no moves." : "Nothing at a low level: " + slot.back().slug;
                }
                for (const StoryMove& move : slot){
                    if (!move.can_be_known(100)){
                        return "The last form never learns " + move.slug + ".";
                    }
                }
            }
        }

        //  The Gardevoir: what was in segments 33, 34 and 40, and else always move 1.
        auto text = [](StoryBattle battle){
            std::string str;
            for (const SinglesMoveEntry& move : story_moves(StoryLead::GARDEVOIR, battle)){
                str += move.to_str() + " ";
            }
            return str;
        };
        TEST_RESULT_EQUAL_STR(text(StoryBattle::KATY),          std::string("Move 1. "));
        TEST_RESULT_EQUAL_STR(text(StoryBattle::RIKA),          std::string("Move 1. Move 4. Move 1. "));
        TEST_RESULT_EQUAL_STR(text(StoryBattle::POPPY),         std::string("Move 2. "));
        TEST_RESULT_EQUAL_STR(text(StoryBattle::HASSEL),        std::string("Move 1. "));
        TEST_RESULT_EQUAL_STR(text(StoryBattle::PENNY),         std::string("Move 1 (terastallize). "));
        TEST_RESULT_EQUAL_STR(text(StoryBattle::AI_SADA),       std::string("Move 3. Move 1. "));
        TEST_RESULT_EQUAL_STR(text(StoryBattle::AI_TURO),       std::string("Move 3. Move 1. "));
        return true;
    }
};

class Test_StoryMoves_Choice : public UnitTest{
public:
    Test_StoryMoves_Choice() : UnitTest("PokemonSV::StoryMoves - the choice of a move") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        using enum MoveEffect;
        using enum SinglesMoveType;
        struct Case{
            const char* what;
            StoryLead lead;
            SinglesMoveType wanted;
            MoveMenu menu;
            std::array<bool, 4> refused;
            int expected;
        };
        const std::vector<Case> CASES{
            {"no names, no signs: the slot of the table",
                StoryLead::SKELEDIRGE, Move2, {}, {}, 1},
            {"the wanted move is in another slot",
                StoryLead::SKELEDIRGE, Move1,
                {{{"shadow-ball"}, {"flamethrower"}, {"torch-song"}, {"hyper-voice"}}}, {}, 2},
            {"no PP left: the other fire move",
                StoryLead::SKELEDIRGE, Move1,
                {{{"torch-song", UNKNOWN, true}, {"shadow-ball"}, {"hyper-voice"}, {"flamethrower"}}}, {}, 3},
            {"refused by the game",
                StoryLead::SKELEDIRGE, Move2,
                {{{"torch-song"}, {"shadow-ball"}, {"hyper-voice"}, {"flamethrower"}}}, {{false, true, false, false}}, 0},
            {"the menu knows better: the opponent resists",
                StoryLead::MEOWSCARADA, Move1,
                {{{"flower-trick", NOT_VERY}, {"night-slash", EFFECTIVE}, {"play-rough", EFFECTIVE}, {"seed-bomb", NOT_VERY}}}, {}, 1},
            {"the menu knows better: no effect",
                StoryLead::SKELEDIRGE, Move2,
                {{{"torch-song", NOT_VERY}, {"shadow-ball", NO_EFFECT}, {"hyper-voice", EFFECTIVE}, {"yawn"}}}, {}, 2},
            {"nearly the same: keep to the table",
                StoryLead::QUAQUAVAL, Move1,
                {{{"aqua-step", EFFECTIVE}, {"close-combat", EFFECTIVE}, {"acrobatics", EFFECTIVE}, {"liquidation", EFFECTIVE}}}, {}, 0},
            {"super effective",
                StoryLead::QUAQUAVAL, Move1,
                {{{"aqua-step", EFFECTIVE}, {"close-combat", SUPER_EFFECTIVE}, {"acrobatics", EFFECTIVE}, {"liquidation", EFFECTIVE}}}, {}, 1},
            {"a young starter: a strong move that is resisted is better than Quick Attack",
                StoryLead::MEOWSCARADA, Move3,
                {{{"seed-bomb"}, {"bite"}, {"quick-attack"}, {"tail-whip"}}}, {}, 0},
            {"names are not readable, but the signs are",
                StoryLead::SKELEDIRGE, Move1,
                {{{"", NO_EFFECT}, {"", UNKNOWN}, {"", SUPER_EFFECTIVE}, {"", EFFECTIVE}}}, {}, 2},
            {"another Pokemon",
                StoryLead::SKELEDIRGE, Move1,
                {{{"parabolic-charge"}, {"mud-slap"}, {"light-screen"}, {"electric-terrain"}}}, {}, -1},
            {"nothing left",
                StoryLead::SKELEDIRGE, Move1,
                {{{"torch-song", UNKNOWN, true}, {"shadow-ball", UNKNOWN, true}, {"hyper-voice", UNKNOWN, true}, {"flamethrower", UNKNOWN, true}}}, {}, 0},
        };
        for (const Case& test : CASES){
            const int slot = choose_story_move(test.lead, test.wanted, test.menu, test.refused);
            if (slot != test.expected){
                return std::string(test.what) + ": slot " + std::to_string(slot) + ", not " + std::to_string(test.expected);
            }
        }

        //  What to teach.
        const std::set<std::string> EVERYTHING;
        auto wanted = [&](uint8_t level, const std::array<std::string, 4>& known, const std::set<std::string>& not_in_list){
            std::string str;
            for (const std::string& slug : wanted_moves(StoryLead::SKELEDIRGE, level, known, not_in_list)){
                str += slug + " ";
            }
            return str;
        };
        TEST_RESULT_EQUAL_STR(
            wanted(42, {"ember", "leer", "yawn", "bite"}, EVERYTHING),
            std::string("torch-song shadow-ball hyper-voice flamethrower ")
        );
        TEST_RESULT_EQUAL_STR(
            wanted(20, {"ember", "leer", "yawn", "bite"}, EVERYTHING),
            std::string("incinerate bite round ember ")
        );
        //  Fuecoco never learns Lick, only what it evolves to does.
        TEST_RESULT_EQUAL_STR(
            wanted(10, {"ember", "leer", "tackle", "round"}, EVERYTHING),
            std::string("ember round ")
        );
        TEST_RESULT_EQUAL_STR(
            wanted(12, {"ember", "leer", "tackle", "round"}, EVERYTHING),
            std::string("ember bite round ")
        );
        TEST_RESULT_EQUAL_STR(
            wanted(17, {"ember", "leer", "tackle", "round"}, {"bite"}),
            std::string("incinerate lick round ember ")
        );
        TEST_RESULT_EQUAL_STR(
            wanted(0, {"ember", "leer", "yawn", "bite"}, {"torch-song", "flamethrower", "shadow-ball"}),
            std::string("incinerate bite hyper-voice ember ")
        );
        return true;
    }
};


//  The list of moves on real screens. (Of Tera raids: there are no others.)
class Test_StoryMoves_Menu : public ImageUnitTest{
public:
    Test_StoryMoves_Menu(const std::string& image, Language language, std::string expected)
        : ImageUnitTest("PokemonSV::StoryMoves - menu - " + image, {image})
        , m_language(language)
        , m_expected(std::move(expected))
    {}

    static std::string text(const MoveMenu& menu){
        std::string str;
        for (const MenuMove& move : menu){
            str += (str.empty() ? "" : ", ") + move.to_str();
        }
        return str;
    }

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope, const std::vector<ImageRGB32>& images
    ) const override{
        TEST_RESULT_EQUAL_STR(text(read_move_menu(logger, m_language, images[0])), m_expected);
        return true;
    }

private:
    Language m_language;
    std::string m_expected;
};

//  The same screen with other signs and no PP. There is no picture of the game with those: two
//  circles, a cross and "0/10" are drawn.
class Test_StoryMoves_DrawnMenu : public ImageUnitTest{
public:
    Test_StoryMoves_DrawnMenu(const std::string& image)
        : ImageUnitTest("PokemonSV::StoryMoves - drawn menu - " + image, {image})
    {}

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope, const std::vector<ImageRGB32>& images
    ) const override{
        //  The first move has the cursor: black on yellow. The second one is white on dark blue.
        for (const auto& [y, ink, slot] : std::vector<std::tuple<size_t, uint32_t, size_t>>{
            {681, 0xff101010, 0}, {793, 0xffffffff, 1},
        }){
            ImageRGB32 screen = images[0].copy();
            const uint32_t back = screen.pixel(1482, y - 14);
            auto draw = [&](auto&& is_ink){
                for (int dy = -13; dy <= 13; dy++){
                    for (int dx = -14; dx <= 14; dx++){
                        screen.pixel(size_t(1498 + dx), size_t((int)y + dy)) = is_ink(dx, dy) ? ink : back;
                    }
                }
            };
            draw([](int dx, int dy){
                const int r = dx * dx + dy * dy;
                return (r <= 121 && r >= 68) || r <= 25;
            });
            TEST_RESULT_COMPONENT_EQUAL_STR(
                read_move_menu(logger, Language::None, screen)[slot].to_str(), std::string("? (super effective)"), "a circle and a dot"
            );
            draw([](int dx, int dy){
                const int r = dx * dx + dy * dy;
                return (r <= 121 && r >= 68) || (r <= 36 && r >= 9);
            });
            TEST_RESULT_COMPONENT_EQUAL_STR(
                read_move_menu(logger, Language::None, screen)[slot].to_str(), std::string("? (super effective)"), "two circles"
            );
            draw([](int dx, int dy){
                return std::abs(dx) <= 11 && std::abs(dy) <= 11 && std::abs(std::abs(dx) - std::abs(dy)) <= 2;
            });
            TEST_RESULT_COMPONENT_EQUAL_STR(
                read_move_menu(logger, Language::None, screen)[slot].to_str(), std::string("? (no effect)"), "a cross"
            );
        }

        //  "9/10" with the 0 of "10" over the 9.
        {
            ImageRGB32 screen = images[0].copy();
            for (size_t y = 1003; y < 1031; y++){
                for (size_t x = 0; x < 19; x++){
                    screen.pixel(1772 + x, y) = screen.pixel(1840 + x, y);
                }
            }
            TEST_RESULT_COMPONENT_EQUAL_STR(
                read_move_menu(logger, Language::None, screen)[3].to_str(), std::string("? (no PP)"), "0/10"
            );
        }
        //  "20/20" without its first digit.
        {
            ImageRGB32 screen = images[0].copy();
            for (size_t y = 775; y < 811; y++){
                for (size_t x = 1750; x < 1779; x++){
                    screen.pixel(x, y) = 0xff3a4a5a;
                }
            }
            TEST_RESULT_COMPONENT_EQUAL_STR(
                read_move_menu(logger, Language::None, screen)[1].no_pp, false, "a lost digit"
            );
        }
        return true;
    }
};

class Test_StoryMoves_NoMenu : public ImageUnitTest{
public:
    Test_StoryMoves_NoMenu(const std::string& image)
        : ImageUnitTest("PokemonSV::StoryMoves - no menu - " + image, {image})
    {}

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope, const std::vector<ImageRGB32>& images
    ) const override{
        TEST_RESULT_EQUAL_STR(
            Test_StoryMoves_Menu::text(read_move_menu(logger, Language::None, images[0])), std::string("?, ?, ?, ?")
        );
        return true;
    }
};

}

void add_tests_StoryMoves(UnitTestDatabase& database){
    database.add<Test_StoryMoves_Tables>();
    database.add<Test_StoryMoves_Choice>();

    const std::string RAID = "PokemonSV/TerastallizingDetector/";
    const std::string FRENCH =
        "parabolic-charge (not very effective), dragon-pulse (effective), "
        "electro-drift (not very effective), power-gem (effective)";
    const std::string ENGLISH =
        "mud-slap (effective), parabolic-charge (effective), light-screen, electric-terrain";
    database.add<Test_StoryMoves_Menu>(RAID + "French_True.jpg", Language::French, FRENCH);
    database.add<Test_StoryMoves_Menu>(RAID + "French_Not_Ready_False.jpg", Language::French, FRENCH);
    database.add<Test_StoryMoves_Menu>(RAID + "French_Already_Did_False.jpg", Language::French, FRENCH);
    database.add<Test_StoryMoves_Menu>(RAID + "720p_tera_eleTerrainOverlap2_True.png", Language::English, ENGLISH);
    database.add<Test_StoryMoves_Menu>(RAID + "tera_eleTerrainOverlap1_False.png", Language::English, ENGLISH);
    database.add<Test_StoryMoves_Menu>(RAID + "tera_eleTerrainOverlap2_False.png", Language::English, ENGLISH);
    database.add<Test_StoryMoves_Menu>(RAID + "tera_eleTerrainOverlap_Sandstorm_True.png", Language::English, ENGLISH);
    database.add<Test_StoryMoves_DrawnMenu>(RAID + "tera_eleTerrainOverlap2_False.png");
    database.add<Test_StoryMoves_NoMenu>("PokemonSV/OverworldDetector/ZeroGateDay_True.png");
    database.add<Test_StoryMoves_NoMenu>("PokemonSV/DialogBoxDetector/French_True.png");
}


}
}
}

/*  Story Moves
 *
 *  AIPlaysAll's own.
 *
 *  Which move to use in the battles of the main story of the Auto Story. Pokemon Automation's
 *  guide needs a Gardevoir of level 100 that wins with its first move. With your own starter as
 *  the first Pokemon, a battle needs a move that works on the opponent.
 *
 */

#ifndef PokemonAutomation_PokemonSV_StoryMoves_H
#define PokemonAutomation_PokemonSV_StoryMoves_H

#include <stdint.h>
#include <array>
#include <string>
#include <unordered_set>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Language.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "VideoGames/PokemonSV/Options/PokemonSV_SinglesMoveTable.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_WorldNavigation.h"

namespace PokemonAutomation{
    struct ProgramInfo;
    class ImageViewRGB32;
    class Logger;
namespace NintendoSwitch{
namespace PokemonSV{

enum class StarterChoice;   //  In PokemonSV_AutoStoryTools.h.


//  The first Pokemon of the party in the main story.
enum class StoryLead{
    GARDEVOIR,      //  Level 100, as in Pokemon Automation's guide.
    SKELEDIRGE,     //  "My starter". Also for the forms before the last one.
    MEOWSCARADA,
    QUAQUAVAL,
};
StoryLead story_lead(bool my_starter, StarterChoice starter);

struct StoryTeam{
    StoryLead lead = StoryLead::GARDEVOIR;
    Language language = Language::None;     //  Of the game: to read the names of the moves.
};


//  The battles of the main story (segments 11 to 40), in the order of the program.
enum class StoryBattle{
    CORTONDO_TRAINER_1,
    CORTONDO_TRAINER_2,
    KATY,
    BOMBIRDIER_1,
    BOMBIRDIER_2,
    STAR_DARK_GUARD,
    GIACOMO,
    CASCARRAFA_TRAINER,
    KOFU,
    QUAKING_EARTH_1,        //  Great Tusk or Iron Treads.
    QUAKING_EARTH_2,
    KLAWF_1,
    KLAWF_2,
    NEMONA_ARTAZON,
    BRASSIUS,
    STAR_FIRE_GUARD,
    MELA,
    LEVINCIA_TRAINER_1,
    LEVINCIA_TRAINER_2,
    IONO,
    ORTHWORM_1,
    ORTHWORM_2,
    STAR_POISON_GUARD,
    ATTICUS,
    LARRY,
    NEMONA_MEDALI,
    DONDOZO_1,
    DONDOZO_2,
    TATSUGIRI,
    STAR_FAIRY_GUARD,
    ORTEGA,
    MONTENEVERA_TRAINER_1,
    MONTENEVERA_TRAINER_2,
    MONTENEVERA_TRAINER_3,
    RYME,
    NEMONA_GLASEADO,
    GRUSHA,
    STAR_FIGHTING_GUARD,
    ERI,
    ALFORNADA_TRAINER_1,
    ALFORNADA_TRAINER_2,
    TULIP,
    CLAVELL,
    RIKA,
    POPPY,
    LARRY_ELITE_FOUR,
    HASSEL,
    GEETA,
    NEMONA_CHAMPION,
    PENNY,
    ARVEN,
    AREA_ZERO_STATION_1,
    AREA_ZERO_STATION_2,
    AREA_ZERO_STATION_3,
    ZERO_LAB_DOOR_1,
    ZERO_LAB_DOOR_2,
    ZERO_LAB_DOOR_3,
    AI_SADA,                //  Scarlet.
    AI_TURO,                //  Violet.
};
const std::vector<StoryBattle>& all_story_battles();
std::string story_battle_name(StoryBattle battle);


//  A move of a starter that is learned by level.
struct StoryMove{
    std::string slug;       //  As in PokemonMovesOCR.json.
    //  From here it is known, or in the list "Remember Moves": as the first form (Fuecoco), the second
    //  one (Crocalor) and the last one (Skeledirge). 0: that form never learns it.
    std::array<uint8_t, 3> levels;
    uint16_t strength;      //  Power, with the bonus for the own type and what it costs.

    //  The level that counts for a starter of this level. It evolves at 16 and 36.
    uint8_t learned_at(int level) const;
    bool can_be_known(int level) const;
};
//  What belongs in slots 1 to 4 of this lead: the best one first, for each slot.
//  Empty for the Gardevoir.
const std::array<std::vector<StoryMove>, 4>& story_move_set(StoryLead lead);


//  The moves for a battle. "Move 1" is what belongs in slot 1 of story_move_set().
//  Gardevoir:  one entry per turn, as Pokemon Automation made them.
//  My starter: one entry per opponent.
//  The last entry goes on until the battle is over.
std::vector<SinglesMoveEntry> story_moves(StoryLead lead, StoryBattle battle);



//  What the list of moves shows below the name, if you met the opponent before.
enum class MoveEffect{
    UNKNOWN,            //  Nothing.
    SUPER_EFFECTIVE,
    EFFECTIVE,
    NOT_VERY,
    NO_EFFECT,
};
struct MenuMove{
    std::string slug;   //  Empty if it could not be read.
    MoveEffect effect = MoveEffect::UNKNOWN;
    bool no_pp = false;     //  Only true if the 0 was read.
    std::string to_str() const;
};
using MoveMenu = std::array<MenuMove, 4>;

//  Read the list of moves in a battle. No names without a language.
MoveMenu read_move_menu(Logger& logger, Language language, const ImageViewRGB32& screen);

//  The slot (0 to 3) to use, if "wanted" is the entry of story_moves(). Takes another one if the
//  wanted move is used up or refused, or if the menu shows that another one does more.
//  -1 if these are not the moves of the lead (the second Pokemon in a double battle).
int choose_story_move(
    StoryLead lead, SinglesMoveType wanted,
    const MoveMenu& menu, const std::array<bool, 4>& refused = {}
);


//  Run a battle of the story, from the battle menu.
//  Gardevoir: exactly what the segments did before: run_..._battle_press_A(), or run_pokemon()
//  with the table of the battle.
//  My starter: the same stop conditions and errors, but with the moves of story_moves(). If the
//  list of moves is not recognized, it mashes A.
void run_story_battle(
    VideoStream& stream, ProControllerContext& context,
    const StoryTeam& team, StoryBattle battle,
    BattleStopCondition stop_condition,
    std::unordered_set<CallbackEnum> enum_optional_callbacks = {},
    bool detect_wipeout = true
);



//  The functions below start and end in the overworld.

//  The four moves of the first Pokemon, from its summary. Empty: no move, or not readable.
std::array<std::string, 4> read_lead_moves(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    Language language
);

//  Whether the first Pokemon has these moves in this order. Fewer than four: only the first ones.
bool lead_moves_are(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    Language language, const std::vector<std::string>& moves
);

//  Put a move that the first Pokemon knows in slot 1, and check it. False if it does not know it.
bool put_move_first(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    Language language, const std::string& move_slug
);

struct LeadMoves{
    std::array<std::string, 4> moves;
    std::string problem;    //  Empty: ready. If not: what you have to do by hand.
};
//  Give "My starter" the moves of story_move_set(): what is missing comes from "Remember Moves"
//  (the game never asks to learn a move, the Auto Story turns that off), and the best move goes
//  to slot 1. A level of 0 is an unknown level. Nothing happens with the Gardevoir.
//  Without remember_moves it only puts the best move that it knows in slot 1.
LeadMoves prepare_lead_moves(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    const StoryTeam& team, uint8_t level = 0,
    bool remember_moves = true
);


void add_tests_StoryMoves(UnitTestDatabase& database);


}
}
}
#endif

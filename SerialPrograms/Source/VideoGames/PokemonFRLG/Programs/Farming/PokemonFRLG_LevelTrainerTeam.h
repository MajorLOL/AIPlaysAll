/*  Pokemon FRLG Level Trainer: the team
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the Level Trainer knows of the party: the HP and the PP as last read,
 *  with the time of the reading. What it decides with it when a weak Pokemon
 *  learns along: when to switch, when to look, when to heal. And the text of
 *  the list on the page and in the log on the video.
 *
 *  The game (pret pokefirered):
 *
 *  -   A switch goes before every move, so the foe's move of that turn hits
 *      the one that comes in (src/battle_main.c, SetActionsAndBattlersTurnOrder).
 *      Only PURSUIT hits the one that leaves (data/battle_scripts_1.s,
 *      BattleScript_PursuitDmgOnSwitchOut). ARENA TRAP, SHADOW TAG and the like
 *      keep it in the battle: then it has to fight.
 *
 *  -   The experience is shared among those who were out and have not fainted
 *      (src/battle_script_commands.c, Cmd_getexp).
 *
 *  -   The party menu shows the HP of all of them, but no PP: those are on
 *      each one's own summary.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_LevelTrainerTeam_H
#define PokemonAutomation_PokemonFRLG_LevelTrainerTeam_H

#include <stdint.h>
#include <array>
#include <set>
#include <string>
#include <vector>
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"

namespace PokemonAutomation{

class Logger;

namespace NintendoSwitch{
namespace PokemonFRLG{


struct TrainerMove{
    int move = -1;          //  Index into AutoStoryDex::moves(). -1: its name was not read.
    int left = -1;          //  PP. -1: not read.
    int full = -1;
};

struct TrainerMember{
    bool here = false;      //  A Pokemon (no egg, no empty place).
    std::string species;    //  Its slug. "": not read.
    int level = -1;
    double hp = -1;         //  0 to 1. -1: not read.
    std::string hp_time;    //  When: "14:32".
    std::vector<TrainerMove> moves;
    std::string pp_time;    //  When the PP were read (or restored). "": never.
    bool counted = false;   //  Its moves in battles since then are taken off.
};

struct TrainerTeam{
    //  In the order of the party. The first one is the one to train.
    std::array<TrainerMember, 6> members;
    //  The one that comes in for it (1 to 5: party slot 2 to 6). 0: nobody.
    int helper = 0;
};


//  ---- The party menu ----

//  The HP bar (0 to 1) of a place (0 to 5) on the party menu. -1: there is no
//  bar (nobody there, an egg, something in front of it).
double read_party_menu_hp(const ImageViewRGB32& frame, int place);
//  The name there is that of the species. False: a nickname (or not read).
bool party_menu_shows_species(
    Logger& logger, const ImageViewRGB32& frame, int place, const std::string& species
);

//  The part of the game's screen (0 to 1) that is not what it was: whether the
//  summary shows another Pokemon.
double screen_difference(const ImageViewRGB32& before, const ImageViewRGB32& after);


//  ---- Names ----

//  The move whose name is in the text (an index into AutoStoryDex::moves()).
//  -1: none.
int trainer_move_in_text(const std::string& text);
//  A line of the summary's moves: its name as text (or the slug that another
//  reader made of it), its PP and full PP (-1: not read). Numbers that this move
//  cannot have are left out.
TrainerMove trainer_move_read(const std::string& text, const std::string& slug, int left, int full);
//  A slug as the game writes it: "MR. MIME". Without the sign of a NIDORAN.
std::string trainer_species_name(const std::string& species);
//  The words that tell in "X is trying to learn Y" that X is this Pokemon: its
//  species and all it can become by a level-up (it may evolve on the way).
std::set<std::string> learner_words(const std::string& species);
//  That text tells which of the two learns: the weak one goes by the name of its
//  species, and none of its words is in the name of the other one.
bool learner_is_clear(const std::string& weak, bool nickname, const std::string& helper);


//  ---- What the battles do to the HP and the PP ----

//  After a battle: the one that was out has these moves, and used them so
//  often. "hp" -1: its HP bar was not seen. "out_of_pp": a bit for each move.
void trainer_fought(
    TrainerMember& member,
    const int moves[4], const uint8_t used[4], uint8_t out_of_pp,
    double hp, const std::string& time
);
//  At the nurse: everything is full again.
void trainer_healed(TrainerTeam& team, const std::string& time);
//  The PP left of the moves that do damage. False: no such move is known.
bool trainer_damage_pp(const TrainerMember& member, int& left, int& full);


//  ---- A weak Pokemon learns along ----

struct LearnAlongRules{
    double weak_hp = 0.5;       //  Below this part of its HP the weak one gets no battle.
    double helper_hp = 0.5;     //  The same for the one that comes in.
    bool nurse = false;         //  There is a nurse to go to.
    int look_every = 3;         //  Battles between two looks at the party. 0: none.
};

enum class LearnAlong{
    GO_ON,
    WEAK_NOT_READ,
    WEAK_FAINTED,
    WEAK_LOW,
    HELPER_FAINTED,
    HELPER_LOW,
    HELPER_FEW_PP,
};
//  Another battle, or first to the nurse (none there: stop)?
LearnAlong learn_along_next(const TrainerTeam& team, const LearnAlongRules& rules);
//  Why not, for the log: "the weak one is at 40% of its HP (below 50%)".
std::string learn_along_why(LearnAlong next, const TrainerTeam& team, const LearnAlongRules& rules);

//  Whether to look at the party menu after a battle: the weak one's HP is
//  nowhere else to be seen.
bool learn_along_look(
    const LearnAlongRules& rules, int battles_since_look,
    bool weak_fought, bool somebody_fainted
);

//  How many times in a row the party had to be healed after hardly any battle,
//  or fainted: with this many the program stops, or it would go on for ever.
constexpr int LEARN_ALONG_MAX_SHORT_ROUNDS = 4;
int learn_along_short_rounds(int so_far, uint64_t battles, bool whited_out);

//  The one that can come in: a Pokemon in the party that has not fainted. Empty
//  if it can, else why it cannot.
std::string helper_problem(const TrainerTeam& team);


//  ---- The list ----

//  For the page: a line for each Pokemon (HTML), "translated" into the language
//  of the interface.
std::string trainer_team_page(const TrainerTeam& team, bool translated = false);
//  For the log on the video: "2 CHARIZARD Lv 36: HP 85% (14:32), PP 25/25 9/15
//  (14:05)". Empty: nobody there. Without the times to see what changed.
std::string trainer_team_line(const TrainerTeam& team, int place, bool times = true);


}
}
}
#endif

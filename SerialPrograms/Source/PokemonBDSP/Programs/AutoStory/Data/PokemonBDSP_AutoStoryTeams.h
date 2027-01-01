/*  BDSP AutoStory - Teams
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Who we fight, what our own Pokemon can do, which moves it keeps and to which
 *  level it trains. The tables (PokemonBDSP_AutoStoryTeamTables.h) come from the
 *  simulation of the story's battles, SerialPrograms/Tools/SinnohStoryGen/BattleSim.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_AutoStoryTeams_H
#define PokemonAutomation_PokemonBDSP_AutoStoryTeams_H

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "PokemonBDSP/Programs/AutoStory/PokemonBDSP_AutoStoryCheckpoint.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


namespace AutoStoryTables{
    struct Move;
    struct Own;
}
//  A move or a form of ours in the tables; they are there for as long as the program runs.
using StoryMove = AutoStoryTables::Move;
using OwnForm = AutoStoryTables::Own;


//  One of theirs, as far as our moves go.
struct FoeMember{
    std::string_view species = {};
    std::string_view type1 = {};
    std::string_view type2 = {};
    //  A type that its ability makes nothing of.
    std::string_view immune = {};
    int defense = 100;
    int special_defense = 100;
    //  The power of Grass Knot against it.
    int weight_power = 60;
    //  0 when it is not known.
    int level = 0;
};
//  How `attack` does against `foe`: 0, 0.25 ... 4.
double type_factor(std::string_view attack, const FoeMember& foe);

//  A species of the story by the slug that the name readers give.
std::optional<FoeMember> foe_species(std::string_view slug);

//  A trainer by the number in Pokemon Diamond. Barry has one per starter of
//  ours: any of the three gives the one that `starter` meets.
struct StoryTrainer{
    std::string_view name = {};
    //  Where the team is from: "BDSP", "Diamond" or "BDSP, partly".
    std::string_view source = {};
    //  A Leader, a Commander, Cyrus, Barry, the Elite Four or Cynthia.
    bool boss = false;
    std::vector<FoeMember> team = {};
};
std::optional<StoryTrainer> story_trainer(int id, StarterChoice starter);


//  "chimchar", "dialga"...: what the tables call our Pokemon and what it was before.
std::string_view starter_line(StarterChoice starter);
//  What `line` is at `level` (1: the first of the line).
const OwnForm* own_form(std::string_view line, int level);
//  About how much HP it has at `level`, without what it won in battle.
int usual_hp(const OwnForm& form, int level);

const StoryMove* story_move(std::string_view slug);
//  The moves of the tables, and those that any line keeps: for the name readers.
std::vector<std::string> story_move_slugs();

//  Whether `line` wants `next`, and for which of its moves: the place in `moves`
//  (slugs) of the one to forget. Nothing: it keeps those that it has.
std::optional<size_t> move_to_forget(std::string_view line, const std::vector<std::string>& moves, std::string_view next);

//  Dialga of Brilliant Diamond or Palkia of Shining Pearl, by a move that only one
//  of them has; "" when `moves` do not tell.
std::string_view legendary_line(const std::vector<std::string>& moves);

//  The level that the lead should have before the battles of `checkpoint`; 0: no training
//  for this starter. Nothing where the levels were not worked out.
std::optional<int> train_level(std::string_view checkpoint, StarterChoice starter);

//  The battle items that the lead gets in the battles of `checkpoint` that count, in that order.
std::vector<std::string_view> battle_boosts(std::string_view checkpoint, StarterChoice starter);
//  How many of `item` this starter should have after the shopping of `checkpoint`; 0: none.
//  Nothing for an item that is the same for every starter.
std::optional<int> item_need(std::string_view checkpoint, std::string_view item, StarterChoice starter);

//  The Pokemon that is caught in the grass where `checkpoint` trains and leads its battles:
//  its slug, which is also its line. "" when this starter does them itself.
std::string_view recruit_at(std::string_view checkpoint, StarterChoice starter);
//  Whether one is caught anywhere in the story.
bool has_recruit(StarterChoice starter);



}
}
}
#endif

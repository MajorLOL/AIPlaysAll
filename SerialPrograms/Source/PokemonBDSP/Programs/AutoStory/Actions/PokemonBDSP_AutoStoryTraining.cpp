/*  BDSP AutoStory - Training
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <chrono>
#include <format>
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "PokemonBDSP/Programs/AutoStory/Data/PokemonBDSP_AutoStoryTeams.h"
#include "PokemonBDSP/Programs/AutoStory/Utils/PokemonBDSP_AutoStoryRouteWalk.h"
#include "PokemonBDSP_AutoStoryBag.h"
#include "PokemonBDSP_AutoStoryBattle.h"
#include "PokemonBDSP_AutoStoryCenter.h"
#include "PokemonBDSP_AutoStoryMart.h"
#include "PokemonBDSP_AutoStoryMenuActions.h"
#include "PokemonBDSP_AutoStoryTraining.h"
#include "PokemonBDSP_AutoStoryWildBattle.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace std::chrono_literals;
using Pokemon::StoryFailure;


namespace{

//  To the nurse under this part of the HP, with this few attacks left, or after this
//  many battles when neither was read.
constexpr double HEAL_BELOW = 0.4;
constexpr int FEW_ATTACKS = 5;
constexpr size_t BLIND_BATTLES = 10;
//  A level takes 40 battles or so in the grass at most.
constexpr size_t MOST_WITHOUT_LEVEL = 120;
constexpr size_t MOST_UNREAD = 12;
constexpr size_t MOST_FAINTS = 5;

struct TeachRule{
    std::string_view line;
    //  From when on we have it.
    std::string_view checkpoint;
    std::string_view item;
    std::string_view move;
};
//  As in the simulation (prepare.js). "": every starter's line.
constexpr TeachRule TEACHING[] = {
    {"", "03.01", "tm86", "grass-knot"},
    {"chimchar", "04.01", "tm35", "flamethrower"},
    {"piplup", "05.01", "tm95", "surf"},
    {"chimchar", "06.01", "tm65", "shadow-claw"},
    {"piplup", "07.01", "tm91", "flash-cannon"},
    //  The moves of the legendary Pokemon are known after its first battles.
    {"palkia", "08.06", "tm95", "surf"},
    {"dialga", "08.06", "tm13", "ice-beam"},
    {"palkia", "08.06", "tm13", "ice-beam"},
    {"dialga", "08.06", "tm24", "thunderbolt"},
    {"palkia", "08.06", "tm24", "thunderbolt"},
};

//  The Bag's pocket with the TMs.
constexpr int TM_POCKET = 6;

//  From this shopping trip on the battle items are for the legendary Pokemon as well,
//  which attacks from its special side.
constexpr std::string_view FOR_LEGENDARY = "08.02";

//  The place in the party of the Pokemon that was caught on the Spear Pillar.
constexpr size_t LEGENDARY_PLACE = 3;

void presses(ProControllerContext& context, Button button, size_t count, Milliseconds wait){
    for (size_t i = 0; i < count; i++){
        pbf_press_button(context, button, 120ms, wait);
    }
}
void presses_down(ProControllerContext& context, size_t count){
    for (size_t i = 0; i < count; i++){
        pbf_press_dpad(context, DPAD_DOWN, 80ms, 300ms);
    }
}

//  From the overworld and back to it. The game asks which move to forget, since the
//  lead has four.
bool teach_lead(VideoStream& stream, ProControllerContext& context, const TeachPlan& plan){
    open_menu_icon(stream, context, MenuCursorPosition::BAG);
    pbf_wait(context, 1000ms);
    if (!find_bag_item_in_open_bag(stream, context, std::string(plan.item), TM_POCKET)){
        return false;
    }
    //  "Use this TM", then the first of the party.
    presses(context, BUTTON_A, 2, 1000ms);
    presses(context, BUTTON_A, 1, 1500ms);
    //  It knows four moves already; forget one; which one.
    presses(context, BUTTON_A, 4, 1200ms);
    presses_down(context, plan.forget);
    presses(context, BUTTON_A, 2, 1500ms);
    context.wait_for_all_requests();
    return true;
}

//  Pokemon in the menu: the one at LEGENDARY_PLACE changes places with the first.
void put_legendary_first(VideoStream& stream, ProControllerContext& context){
    open_menu_icon(stream, context, MenuCursorPosition::POKEMON);
    pbf_wait(context, 1500ms);
    presses_down(context, LEGENDARY_PLACE - 1);
    //  Y takes it along, Up, and Y puts it down.
    presses(context, BUTTON_Y, 1, 600ms);
    for (size_t i = 1; i < LEGENDARY_PLACE; i++){
        pbf_press_dpad(context, DPAD_UP, 80ms, 300ms);
    }
    presses(context, BUTTON_Y, 1, 1000ms);
    context.wait_for_all_requests();
}

void back_to_overworld(VideoStream& stream, ProControllerContext& context, const std::string& label){
    pbf_mash_button(context, BUTTON_B, 6000ms);
    context.wait_for_all_requests();
    confirm_battle_overworld(stream, context, label);
}

}


TrainWatch::TrainWatch(int target)
    : m_target(target)
{}

TrainNext TrainWatch::next(const StoryBattler& battler){
    if (battler.level >= m_target){
        return TrainNext::DONE;
    }
    if (battler.level > m_level){
        m_level = battler.level;
        m_since_level = 0;
    }
    if (m_faints >= MOST_FAINTS || m_since_level >= (m_level == 0 ? MOST_UNREAD : MOST_WITHOUT_LEVEL)){
        return TrainNext::GIVE_UP;
    }
    if (m_fainted){
        return TrainNext::HEAL;
    }
    //  What was read before the nurse does not count.
    if (m_since_heal > 0){
        const bool weak = battler.hp >= 0 && battler.hp < HEAL_BELOW;
        const bool empty = battler.attacks_left >= 0 && battler.attacks_left <= FEW_ATTACKS;
        const bool blind = (battler.hp < 0 || battler.attacks_left < 0) && m_since_heal >= BLIND_BATTLES;
        if (weak || empty || blind){
            return TrainNext::HEAL;
        }
    }
    return TrainNext::BATTLE;
}
void TrainWatch::fought(bool fainted){
    m_fainted = fainted;
    m_faints = fainted ? m_faints + 1 : 0;
    m_since_heal++;
    m_since_level++;
}
void TrainWatch::healed(){
    m_fainted = false;
    m_since_heal = 0;
}

std::optional<StoryFailure> train_to_level(
    VideoStream& stream, ProControllerContext& context, int level,
    const std::function<std::optional<StoryFailure>()>& heal_trip
){
    TrainWatch watch(level);
    const StoryBattler& battler = story_battler();
    for (size_t battles = 0;; battles++){
        const TrainNext next = watch.next(battler);
        route_status(stream, std::format(
            "Training: level {} of {}, {} battles", battler.level, level, battles
        ));
        switch (next){
        case TrainNext::DONE:
            stream.log(std::format("[Training] Level {} after {} battles.", battler.level, battles), COLOR_GREEN);
            end_on_south_tile(stream, context);
            return std::nullopt;
        case TrainNext::GIVE_UP:
            return StoryFailure{
                .code = "train_no_progress",
                .detail = std::format("Training to level {}: the lead reads level {} after {} battles.", level, battler.level, battles)
            };
        case TrainNext::HEAL:
            stream.log("[Training] To the Pokemon Center and back.", COLOR_BLUE);
            end_on_south_tile(stream, context);
            if (std::optional<StoryFailure> failure = heal_trip()){
                return failure;
            }
            watch.healed();
            break;
        case TrainNext::BATTLE:
            break;
        }
        watch.fought(!battle_1_pokemon(stream, context));
        fail_if_blacked_out(stream, context, "Training");
    }
}


std::optional<TeachPlan> plan_teaching(const StoryBattler& battler, const std::set<std::string>& skip){
    if (!battler.journey() || battler.moves.size() != 4){
        return std::nullopt;
    }
    const std::string_view line = battler.line();
    for (const TeachRule& rule : TEACHING){
        const std::string move(rule.move);
        if (battler.checkpoint < rule.checkpoint || (!rule.line.empty() && rule.line != line) || skip.contains(move)){
            continue;
        }
        if (std::find(battler.moves.begin(), battler.moves.end(), move) != battler.moves.end()){
            continue;
        }
        if (const std::optional<size_t> forget = move_to_forget(line, battler.moves, move)){
            return TeachPlan{rule.item, rule.move, *forget};
        }
    }
    return std::nullopt;
}

void prepare_team(VideoStream& stream, ProControllerContext& context){
    StoryBattler& battler = story_battler();
    std::set<std::string> tried;
    while (const std::optional<TeachPlan> plan = plan_teaching(battler, tried)){
        tried.insert(std::string(plan->move));
        stream.log(std::format("[Team] {} over {}.", plan->move, battler.moves[plan->forget]), COLOR_BLUE);
        try{
            if (teach_lead(stream, context, *plan)){
                battler.moves[plan->forget] = std::string(plan->move);
            }else{
                stream.log("[Team] That TM is not in the Bag.", COLOR_ORANGE);
            }
        }catch (OperationFailedException& error){
            stream.log("[Team] Not taught: " + error.message(), COLOR_ORANGE);
        }
        back_to_overworld(stream, context, "Teaching a move");
    }
    if (battler.checkpoint == "08.05"){
        stream.log("[Team] The legendary Pokemon goes first.", COLOR_BLUE);
        try{
            put_legendary_first(stream, context);
        }catch (OperationFailedException& error){
            stream.log("[Team] Not moved: " + error.message(), COLOR_ORANGE);
        }
        back_to_overworld(stream, context, "Changing places");
        battler.moves.clear();
    }
}


std::vector<Pokemon::StoryItem> shopping_for(const StoryBattler& battler, const std::vector<Pokemon::StoryItem>& items){
    const bool turtwig = battler.starter == StarterChoice::TURTWIG;
    std::vector<Pokemon::StoryItem> ret;
    for (const Pokemon::StoryItem& item : items){
        const bool wanted = item.item == "x-attack" ? turtwig :
            item.item == "x-sp-atk" ? !turtwig || battler.checkpoint >= FOR_LEGENDARY :
            item.item != "tm35" || battler.starter == StarterChoice::CHIMCHAR;
        if (wanted){
            ret.push_back(item);
        }
    }
    return ret;
}

std::optional<StoryFailure> buy_for_team(
    VideoStream& stream, ProControllerContext& context, const std::vector<Pokemon::StoryItem>& items
){
    const std::vector<Pokemon::StoryItem> ours = shopping_for(story_battler(), items);
    if (ours.empty()){
        stream.log("[Team] Nothing to buy here for this starter.");
        return std::nullopt;
    }
    std::optional<StoryFailure> failure = buy_items(stream, context, ours);
    const bool only_tms = std::all_of(ours.begin(), ours.end(), [](const Pokemon::StoryItem& item){ return item.item.starts_with("tm"); });
    if (failure && only_tms && failure->code == "items_not_sold"){
        stream.log("[Team] The TM is not sold here; going on without it.", COLOR_ORANGE);
        return std::nullopt;
    }
    return failure;
}



}
}
}

/*  BDSP AutoStory - Battle
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Adapted from PokemonAutomation/Arduino-Source#1717 by Developer-Butters.
 *
 */

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <format>
#include <iterator>
#include <optional>
#include <set>
#include <vector>
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/PrettyPrint.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/OCR/OCR_RawTesseractOCR.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "PokemonBDSP/Inference/Battles/PokemonBDSP_BattleMenuDetector.h"
#include "PokemonBDSP/Inference/Battles/PokemonBDSP_EndBattleDetector.h"
#include "PokemonBDSP/Inference/Battles/PokemonBDSP_WildNameReader.h"
#include "PokemonBDSP/Inference/PokemonBDSP_DialogDetector.h"
#include "PokemonBDSP/Inference/PokemonBDSP_SelectionArrow.h"
#include "PokemonBDSP/Programs/AutoStory/Data/PokemonBDSP_AutoStoryTeamTables.h"
#include "PokemonBDSP/Programs/AutoStory/Detect/PokemonBDSP_AutoStoryBattleMenuReader.h"
#include "PokemonBDSP/Programs/AutoStory/Detect/PokemonBDSP_AutoStoryOverworldDetector.h"
#include "PokemonBDSP/Programs/AutoStory/Utils/PokemonBDSP_AutoStoryLanguage.h"
#include "PokemonBDSP/Programs/AutoStory/Utils/PokemonBDSP_AutoStoryLocation.h"
#include "PokemonBDSP/Programs/PokemonBDSP_BasicCatcher.h"
#include "PokemonBDSP_AutoStoryBag.h"
#include "PokemonBDSP_AutoStoryBattleMoves.h"
#include "PokemonBDSP_AutoStoryBattler.h"
#include "PokemonBDSP_AutoStoryLearning.h"
#include "PokemonBDSP_AutoStoryTalkOver.h"
#include "PokemonBDSP_AutoStoryWildBattle.h"
#include "PokemonBDSP_AutoStoryBattle.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace std::chrono_literals;


BattleDialogWatcher::BattleDialogWatcher(Color color)
    : DetectorToFinder(
        "BattleDialogWatcher",
        std::chrono::milliseconds(250),
        color
    )
{
}

namespace{

//  On the battle menu: the cursor onto Battle (the command list's first
//  row), confirmed on three frames, then A.
void choose_battle_command(VideoStream& stream, ProControllerContext& context, BattleType battle_type, const std::string& label){
    BattleMenuDetector commands(battle_type);
    VideoOverlaySet overlays(stream.overlay());
    commands.make_overlays(overlays);
    overlays.add(COLOR_GREEN, {0.90, 0.48, 0.075, 0.505});
    size_t confirmed = 0;
    for (size_t check = 0; check < 30 && confirmed < 3; check++){
        context.wait_for_all_requests();
        auto frame = stream.video().snapshot();
        BattleMenuOption selected = frame ? battle_menu_selected_option(commands, frame) : BattleMenuOption::UNKNOWN;
        stream.log("[" + label + "] Command cursor=" + std::to_string((int)selected + 1) + "; target Battle=1.");
        if (selected == BattleMenuOption::BATTLE){
            if (++confirmed < 3){
                pbf_wait(context, 100ms);
            }
        }else if (selected == BattleMenuOption::UNKNOWN){
            confirmed = 0;
            pbf_wait(context, 150ms);
        }else{
            confirmed = 0;
            pbf_press_dpad(context, DPAD_UP, 80ms, 250ms);
        }
    }
    if (confirmed < 3){
        OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::SEND_ERROR_REPORT,
            label + ": Could not confirm Battle command; A not pressed.", stream);
    }
    pbf_press_button(context, BUTTON_A, 80ms, 500ms);
}

//  Watching the move menu settle: how many frames in a row showed the same
//  number of moves, and how many had the cursor on the target.
struct MoveMenuWatch{
    size_t previous_move_count = 0;
    size_t stable_move_count = 0;
    size_t confirmed = 0;
    //  The move to use, 1-based; 0 until the menu has settled and the best is picked.
    size_t target = 0;
};

//  One look at the move menu. Returns whether the target is confirmed
//  under the cursor; otherwise moves the cursor toward it or waits.
bool move_menu_step(
    VideoStream& stream, ProControllerContext& context, MoveMenuWatch& watch,
    const FoeTeam& foe, const std::string& label, const OwnForm* own
){
    context.wait_for_all_requests();
    auto frame = stream.video().snapshot();
    const BattleMoveMenuState moves = frame ? detect_battle_move_menu(frame) : BattleMoveMenuState{};
    const int slot = (int)moves.selected_slot;
    VideoOverlaySet move_overlays(stream.overlay());
    for (size_t i = 0; i < moves.move_count; i++){
        move_overlays.add(moves.selected_slot == i + 1 ? COLOR_GREEN : COLOR_YELLOW, moves.buttons[i]);
    }
    stream.log("[" + label + "] Available moves=" + std::to_string(moves.move_count) +
        "; selected slot=" + std::to_string(slot) + "/4; target=" + std::to_string(watch.target) + ".");
    if (moves.move_count == watch.previous_move_count && moves.move_count > 0){
        watch.stable_move_count++;
    }else{
        watch.previous_move_count = moves.move_count;
        watch.stable_move_count = 1;
        watch.confirmed = 0;
    }
    // Pick the best move once the menu has settled.
    if (watch.target == 0 && watch.stable_move_count >= 3 && frame){
        watch.target = pick_best_move(stream, *frame.frame, moves, foe, label, own);
    }
    if (moves.move_count > 0 && moves.move_count < watch.target && watch.stable_move_count >= 3){
        OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::SEND_ERROR_REPORT,
            label + ": Move slot " + std::to_string(watch.target) + " is absent; no move confirmed.", stream);
    }
    if (slot == (int)watch.target && watch.stable_move_count >= 3){
        if (++watch.confirmed >= 3){
            return true;
        }
        pbf_wait(context, 100ms);
    }else{
        watch.confirmed = 0;
        if (slot == 0 || slot == (int)watch.target){
            pbf_wait(context, 150ms);
        }else{
            pbf_press_dpad(context, slot < (int)watch.target ? DPAD_DOWN : DPAD_UP, 80ms, 250ms);
        }
    }
    context.wait_for_all_requests();
    return false;
}

//  On the battle menu: Battle, then the best move against `foe` on the move
//  menu once it has settled, confirmed under the cursor, then A.
void use_best_move(
    VideoStream& stream, ProControllerContext& context, BattleType battle_type,
    const FoeTeam& foe, const std::string& label, const OwnForm* own = nullptr
){
    choose_battle_command(stream, context, battle_type, label);
    MoveMenuWatch watch;
    for (size_t check = 0; check < 30; check++){
        if (move_menu_step(stream, context, watch, foe, label, own)){
            stream.log("[" + label + "] Move " + std::to_string(watch.target) + " confirmed; using it.");
            pbf_press_button(context, BUTTON_A, 80ms, 3000ms);
            return;
        }
    }
    OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::SEND_ERROR_REPORT,
        label + ": Could not confirm move " + std::to_string(watch.target) + "; A not pressed.", stream);
}

// Our HP bar in the battle's bottom-left panel, as a fraction; -1 if
// no bar is there. Measured on 1920x1080 frames: the bar runs from
// x 88 to 466 on rows 961 to 965.
double battle_player_hp(const ImageViewRGB32& frame){
    const ImageViewRGB32 bar = extract_box_reference(frame, ImageFloatBox{0.046, 0.890, 0.197, 0.004});
    size_t filled = 0;
    for (size_t x = 0; x < bar.width(); x++){
        size_t color = 0;
        for (size_t y = 0; y < bar.height(); y++){
            const uint32_t p = bar.pixel(x, y);
            const int r = (p >> 16) & 255, g = (p >> 8) & 255, b = p & 255;
            const bool green = g > r + 30 && g > b + 20;
            const bool yellow = r > 150 && g > 120 && b < 100;
            const bool red = r > 150 && r > g + 50 && r > b + 50;
            color += green || yellow || red;
        }
        filled += color > bar.height() / 2;
    }
    return bar.width() && filled ? (double)filled / (double)bar.width() : -1;
}

//  Our HP at the battle menu, from up to five looks; -1 if unread.
double read_battle_hp(VideoStream& stream, ProControllerContext& context){
    context.wait_for_all_requests();
    double hp = -1;
    for (size_t check = 0; check < 5 && hp < 0; check++){
        const auto frame = stream.video().snapshot();
        if (frame){
            hp = battle_player_hp(*frame.frame);
        }
        if (hp < 0){
            pbf_wait(context, 150ms);
        }
        context.wait_for_all_requests();
    }
    return hp;
}

//  On the battle menu: the cursor onto Bag. Whether it got there.
bool cursor_to_bag(VideoStream& stream, ProControllerContext& context, BattleType battle_type){
    BattleMenuDetector commands(battle_type);
    for (size_t check = 0; check < 30; check++){
        context.wait_for_all_requests();
        const auto frame = stream.video().snapshot();
        const BattleMenuOption selected = frame ? battle_menu_selected_option(commands, frame) : BattleMenuOption::UNKNOWN;
        if (selected == BattleMenuOption::BAG){
            return true;
        }
        if (selected == BattleMenuOption::UNKNOWN){
            pbf_wait(context, 150ms);
        }else{
            pbf_press_dpad(context, (int)selected < (int)BattleMenuOption::BAG ? DPAD_DOWN : DPAD_UP, 80ms, 300ms);
        }
    }
    return false;
}

enum class BattleHeal{ NOT_NEEDED, USED, NONE_LEFT };

// At the battle menu: if our HP is under `heal_below`, use a Potion
// from the Bag on the lead, which takes the turn. Otherwise the
// battle menu is left up.
BattleHeal battle_heal_if_low(VideoStream& stream, ProControllerContext& context,
    BattleType battle_type, double heal_below, const std::string& label){
    const double hp = read_battle_hp(stream, context);
    stream.log("[" + label + "] Our HP bar reads " + std::to_string((int)(hp * 100)) + "%.");
    if (hp < 0 || hp >= heal_below){
        return BattleHeal::NOT_NEEDED;
    }
    if (!cursor_to_bag(stream, context, battle_type)){
        stream.log("[" + label + "] Could not reach the Bag command; fighting on.", COLOR_ORANGE);
        return BattleHeal::NONE_LEFT;
    }
    pbf_press_button(context, BUTTON_A, 80ms, 2000ms);
    if (!find_bag_item_in_open_bag(stream, context, "potion", 1)){
        stream.log("[" + label + "] No Potion left; fighting on.", COLOR_ORANGE);
        pbf_press_button(context, BUTTON_B, 80ms, 1500ms);
        pbf_press_button(context, BUTTON_B, 80ms, 1500ms);
        context.wait_for_all_requests();
        return BattleHeal::NONE_LEFT;
    }
    // Potion, then the lead in the party list, then Use.
    stream.log("[" + label + "] Using a Potion on the lead.", COLOR_BLUE);
    pbf_press_button(context, BUTTON_A, 80ms, 1500ms);
    pbf_press_button(context, BUTTON_A, 80ms, 1500ms);
    pbf_press_button(context, BUTTON_A, 80ms, 2500ms);
    context.wait_for_all_requests();
    return BattleHeal::USED;
}

//  How a battle is fought: every battle here takes the best move each turn.
struct BestMoveBattle{
    BattleType battle_type = BattleType::TRAINER;
    BattleFormat format = BattleFormat::SINGLES;
    //  After a faint the game shows the party: send out the next Pokemon.
    //  Without, a quiet two minutes is a timeout.
    bool switch_on_faint = false;
    //  In wild training: if the lead faints and a backup switches in, flee
    //  at the battle menu instead of fighting on with the backup.
    bool flee_after_faint = false;
    //  Who we fight, when the story knows; else every move counts at its power.
    FoeTeam foe = {};
};

//  What a battle has done so far, across turns.
struct BattleProgress{
    bool battle_menu_seen = false;
    bool out_of_potions = false;
    size_t potions_used = 0;
    size_t turns = 0;
    size_t faint_switches = 0;

    //  AIPlaysAll: from Floaroma Town on.
    BattleCare care = {};
    //  How many of story_battler().boosts() are used, or not there.
    size_t boosts = 0;
    //  What the Bag has not, by slug.
    std::set<std::string_view> gone = {};
};

//  AIPlaysAll: from the battle menu, the first of `items` that the Bag has in `pocket`,
//  on the Pokemon that is out. Takes the turn; false when there is none, and the
//  battle menu is left up.
bool use_battle_item(
    VideoStream& stream, ProControllerContext& context, BattleType battle_type,
    const std::vector<std::string_view>& items, int pocket,
    std::set<std::string_view>& gone, const std::string& label
){
    if (std::all_of(items.begin(), items.end(), [&](std::string_view item){ return gone.contains(item); })){
        return false;
    }
    if (!cursor_to_bag(stream, context, battle_type)){
        stream.log("[" + label + "] Could not reach the Bag command; fighting on.", COLOR_ORANGE);
        return false;
    }
    pbf_press_button(context, BUTTON_A, 80ms, 2000ms);
    for (std::string_view item : items){
        if (gone.contains(item)){
            continue;
        }
        if (!find_bag_item_in_open_bag(stream, context, std::string(item), pocket)){
            gone.insert(item);
            continue;
        }
        //  The item, then who it is for (the one that is out is the first), then Use.
        stream.log("[" + label + "] Using: " + std::string(item) + ".", COLOR_BLUE);
        pbf_press_button(context, BUTTON_A, 80ms, 1500ms);
        pbf_press_button(context, BUTTON_A, 80ms, 1500ms);
        pbf_press_button(context, BUTTON_A, 80ms, 2500ms);
        context.wait_for_all_requests();
        return true;
    }
    stream.log("[" + label + "] Nothing for it in the Bag; fighting on.", COLOR_ORANGE);
    pbf_press_button(context, BUTTON_B, 80ms, 1500ms);
    pbf_press_button(context, BUTTON_B, 80ms, 1500ms);
    context.wait_for_all_requests();
    return false;
}

//  AIPlaysAll: those of `team` that the plate of the opponent can name, or all of
//  them; a wild Pokemon, or a trainer that we do not know, is told by the plate only.
std::vector<FoeMember> foes_on_screen(VideoStream& stream, const ImageViewRGB32& screen, const std::vector<FoeMember>& team){
    const std::set<std::string> names = WildNameReader(stream.logger(), story_language()).read(screen);
    std::vector<FoeMember> seen;
    if (team.empty()){
        for (const std::string& name : names){
            if (const std::optional<FoeMember> foe = foe_species(name)){
                seen.push_back(*foe);
            }
        }
        return seen;
    }
    std::copy_if(team.begin(), team.end(), std::back_inserter(seen), [&](const FoeMember& foe){
        return names.contains(std::string(foe.species));
    });
    return seen.empty() ? team : seen;
}

//  AIPlaysAll: a turn after Floaroma Town, by the rules that the levels of the story are
//  worked out with (PokemonBDSP_AutoStoryBattler.h): medicine by its strength, battle
//  items against those who count, and the best move against who is out.
void take_journey_turn(
    VideoStream& stream, ProControllerContext& context,
    const BestMoveBattle& battle, BattleProgress& progress, const std::string& label
){
    StoryBattler& battler = story_battler();
    const size_t most_turns = battle.foe.boss ? 150 : 80;
    progress.battle_menu_seen = true;
    if (++progress.turns > most_turns){
        OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::SEND_ERROR_REPORT,
            label + ": still at the battle menu after " + std::to_string(most_turns) + " turns.", stream);
    }

    const bool alone = battle.format == BattleFormat::SINGLES;
    FoeTeam foe = battle.foe;
    const OwnForm* own = nullptr;
    bool lead = false;
    context.wait_for_all_requests();
    const VideoSnapshot screen = stream.video().snapshot();
    //  With two on each side the plates are elsewhere.
    if (alone && screen){
        const OwnPlate plate = read_own_plate(stream.logger(), *screen.frame);
        own = plate.species.empty() && progress.faint_switches > 0 ? nullptr : form_in_battle(battler, plate);
        lead = own != nullptr && (battler.line().empty() || own->line == battler.line());
        if (lead && battler.legendary_leads()){
            battler.leader = own->line;
        }
        if (lead){
            battler.saw_level(plate.level);
        }
        if (foe.members.empty()){
            foe.pokemon = foes_on_screen(stream, *screen.frame, foe.pokemon);
        }
        stream.log(std::format(
            "[{}] Turn {}: {} at level {}, against {}.", label, progress.turns,
            own ? own->slug : plate.species.empty() ? std::string_view("a Pokemon that was not read") : std::string_view(plate.species),
            plate.level, foe.pokemon.size() == 1 ? foe.pokemon.front().species : std::string_view("one of several")
        ));
    }

    const double hp = alone ? read_battle_hp(stream, context) : -1;
    battler.hp = hp;
    if (hp >= 0 && battle.battle_type == BattleType::TRAINER){
        const std::vector<std::string_view> boosts = battle.foe.boss ? battler.boosts() : std::vector<std::string_view>{};
        if (progress.care.wants_medicine(hp, progress.turns)){
            const int full = own ? usual_hp(*own, std::max(battler.level, 1)) : 120;
            const int missing = static_cast<int>((1 - hp) * full);
            if (use_battle_item(stream, context, battle.battle_type, medicine_for(missing), 1, progress.gone, label)){
                progress.care.healed(hp, progress.turns);
                return;
            }
        }
        while (lead && progress.boosts < boosts.size() && progress.care.wants_boost(hp)){
            if (use_battle_item(stream, context, battle.battle_type, {boosts[progress.boosts++]}, 3, progress.gone, label)){
                return;
            }
        }
    }
    use_best_move(stream, context, battle.battle_type, foe, label, own);
    if (own != nullptr && own->line == battler.line()){
        battler.saw_moves(remembered_moves());
    }
    if (!alone){
        pbf_wait(context, 1200ms);
        pbf_press_button(context, BUTTON_A, 80ms, 1500ms);
    }
}

//  One turn at the battle menu: a Potion when a trainer's battle has left
//  our HP low, else the best move (and the default target in doubles).
void take_turn(
    VideoStream& stream, ProControllerContext& context,
    const BestMoveBattle& battle, BattleProgress& progress, const std::string& label
){
    if (story_battler().journey()){
        take_journey_turn(stream, context, battle, progress, label);
        return;
    }
    progress.battle_menu_seen = true;
    // Early battles take a few turns; this many means the chosen
    // move is not being used (no PP, a misread menu).
    if (++progress.turns > 25){
        OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::SEND_ERROR_REPORT,
            label + ": still at the battle menu after 25 turns.", stream);
    }
    stream.log("[AutoStory] Battle menu detected.", COLOR_BLUE);
    // A trainer battle we may lose: a Potion when HP is low.
    if (battle.battle_type == BattleType::TRAINER && !progress.out_of_potions && progress.potions_used < 4){
        const BattleHeal heal = battle_heal_if_low(stream, context, battle.battle_type, 0.35, label);
        if (heal == BattleHeal::USED){
            progress.potions_used++;
            return;
        }
        progress.out_of_potions = heal == BattleHeal::NONE_LEFT;
    }
    stream.log("[" + label + "] Move list position 1: use move 0.");
    use_best_move(stream, context, battle.battle_type, battle.foe, label);
    // A double battle asks for the target next; B would
    // back out of it. The default target is an opponent.
    if (battle.format == BattleFormat::DOUBLES){
        pbf_wait(context, 1200ms);
        pbf_press_button(context, BUTTON_A, 80ms, 1500ms);
    }
}

//  The battle has ended: its text to the overworld, which must stay
//  dialogue-free for four seconds. For wild battles (`allow_evolution`), press
//  A so post-battle evolution (e.g. Chimchar -> Monferno + Mach Punch at Lv 14)
//  is not cancelled; in a Pokemon Center after a whiteout, TalkOver falls back
//  to B so Nurse Joy is not re-triggered.
//  AIPlaysAll: from Floaroma Town on an evolution is let through after every battle, and
//  the question that comes with a new move is answered.
void finish_battle(VideoStream& stream, ProControllerContext& context, const std::string& label, bool allow_evolution){
    stream.log("[AutoStory] " + label + " battle complete.", COLOR_GREEN);
    if (story_battler().journey()){
        leave_battle(stream, context, label);
        if (allow_evolution){
            talk_over(stream, context, label + " cleanup");
        }else{
            confirm_battle_overworld(stream, context, label + " cleanup");
        }
        return;
    }
    OverworldWatcher overworld;
    const Button button = allow_evolution ? BUTTON_A : BUTTON_B;
    const int cleanup_ret = run_until<ProControllerContext>(stream, context,
        [button](ProControllerContext& ctx){
            pbf_mash_button(ctx, button, 120000ms);
        }, {{overworld}});
    if (cleanup_ret != 0){
        OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::SEND_ERROR_REPORT,
            label + ": Post-battle cleanup timed out.", stream);
    }
    context.wait_for_all_requests();
    if (allow_evolution){
        talk_over(stream, context, label + " cleanup", {.next = BUTTON_A, .clear = BUTTON_A});
    }else{
        confirm_battle_overworld(stream, context, label + " cleanup");
    }
}

//  B through the battle's text until its menu, its end, or a move-learning
//  prompt shows: 0, 1 or 2; -1 after the wait.
int wait_for_battle_screen(
    VideoStream& stream, ProControllerContext& context, const BestMoveBattle& battle,
    const BattleProgress& progress, EndBattleWatcher& end_battle
){
    context.wait_for_all_requests();
    BattleMenuWatcher battle_menu(battle.battle_type);
    //  AIPlaysAll: later on a turn has more to tell than 30 s of text.
    const Milliseconds quiet = !battle.switch_on_faint ? 120000ms : story_battler().journey() ? 45000ms : 30000ms;
    // Reuse the farming handlers' move-learning prompt recovery.
    SelectionArrowFinder learn_move(stream.overlay(), {0.50, 0.62, 0.40, 0.18}, COLOR_YELLOW);
    const bool watch_learn_move = battle.format == BattleFormat::DOUBLES || battle.switch_on_faint;
    return run_until<ProControllerContext>(
        stream,
        context,
        [&](ProControllerContext& context){
            // Clear narration with B while watching for commands.
            // A here can open Fight before selection begins.
            // With faint switching, a quiet 30 s means the party
            // screen after a faint, which B cannot leave.
            pbf_mash_button(context, BUTTON_B, quiet);
        },
        {
            {battle_menu},
            progress.battle_menu_seen ? PeriodicInferenceCallback{end_battle} : PeriodicInferenceCallback{},
            watch_learn_move ? PeriodicInferenceCallback{learn_move} : PeriodicInferenceCallback{},
        }
    );
}

//  Fights the battle on screen to its end and the overworld after it.
//  Returns false if the lead fainted and fled (flee_after_faint).
bool fight_with_best_move(VideoStream& stream, ProControllerContext& context, const BestMoveBattle& battle, const std::string& label){
    stream.log("[AutoStory] Starting " + label + " battle...", COLOR_BLUE);
    // Preserve the existing early-game transition delay.
    pbf_wait(context, 5000ms);
    BattleProgress progress;
    EndBattleWatcher end_battle;
    while (true){
        const int ret = wait_for_battle_screen(stream, context, battle, progress, end_battle);
        if (ret == 0){
            if (battle.flee_after_faint && progress.faint_switches > 0){
                stream.log("[" + label + "] Lead fainted; running from wild battle to heal.", COLOR_ORANGE);
                run_from_wild_battle(stream, context);
                return false;
            }
            take_turn(stream, context, battle, progress, label);
        }else if (ret == 1){
            finish_battle(stream, context, label, battle.battle_type == BattleType::STANDARD);
            return true;
        }else if (ret == 2 && story_battler().journey()){
            answer_learning(stream, context, label);
        }else if (ret == 2){
            stream.log("[" + label + "] Declining move learning; preserving scripted move positions.");
            pbf_move_right_joystick(context, {0, -1}, 160ms, 840ms);
            pbf_press_button(context, BUTTON_ZL, 160ms, 840ms);
        }else if (battle.switch_on_faint && progress.faint_switches < (story_battler().journey() ? 9u : 5u)){
            // After a faint the game shows the party: Down to the next
            // Pokemon, A, then A on "Send out" (by hand, 2026-10-29 against Roark).
            progress.faint_switches++;
            stream.log("[" + label + "] No battle menu for a while: a faint; sending out the next Pokemon.", COLOR_ORANGE);
            //  AIPlaysAll: whoever comes in changes places with the first of the list, so
            //  those who fainted are above the next one that can fight.
            const size_t downs = story_battler().journey() ? (progress.faint_switches - 1) % 5 + 1 : 1;
            for (size_t i = 0; i < downs; i++){
                pbf_press_dpad(context, DPAD_DOWN, 80ms, 500ms);
            }
            pbf_press_button(context, BUTTON_A, 80ms, 1200ms);
            pbf_press_button(context, BUTTON_A, 80ms, 2000ms);
        }else{
            stream.log("[AutoStory] " + label + " battle timeout.", COLOR_RED);
            OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::SEND_ERROR_REPORT,
                "[AutoStory] " + label + " battle timeout.", stream);
        }
    }
}

} // namespace

void confirm_battle_overworld(VideoStream& stream, ProControllerContext& context,
    const std::string& label){
    talk_over(stream, context, label);
}

void fight_story_battle(
    VideoStream& stream, ProControllerContext& context, const std::string& label,
    BattleFormat format, const FoeTeam& foe
){
    // The best move each turn; the next Pokemon after a faint; no new moves.
    fight_with_best_move(stream, context, {
        .battle_type = BattleType::TRAINER,
        .format = format,
        .switch_on_faint = true,
        .foe = foe,
    }, label);
}

void fight_trainer(VideoStream& stream, ProControllerContext& context, const std::string& label){
    // The best move on the menu each turn, whatever the starter; the next Pokemon after a faint.
    fight_with_best_move(stream, context, {.battle_type = BattleType::TRAINER, .format = BattleFormat::SINGLES, .switch_on_faint = true}, label);
}

void catch_legendary(VideoStream& stream, ProControllerContext& context, const std::string& label, const FoeTeam& foe){
    stream.log("[AutoStory] " + label + ": waiting for the battle, for the Master Ball.", COLOR_BLUE);
    BattleMenuWatcher battle_menu(BattleType::STANDARD);
    const int ret = run_until<ProControllerContext>(
        stream, context,
        [](ProControllerContext& scope){
            pbf_mash_button(scope, BUTTON_B, 180000ms);
        },
        {{battle_menu}}
    );
    if (ret != 0){
        OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::SEND_ERROR_REPORT, label + ": no battle came.", stream);
    }
    context.wait_for_all_requests();
    const CatchResults thrown = throw_balls(stream, context, story_language(), "master-ball", 1);
    if (thrown.result == CatchResult::POKEMON_CAUGHT){
        stream.log("[AutoStory] " + label + ": caught.", COLOR_GREEN);
        //  The Pokedex, no nickname, and the scene after it.
        confirm_battle_overworld(stream, context, label + " cleanup");
        return;
    }
    stream.log("[AutoStory] " + label + ": the Master Ball was not thrown; fighting.", COLOR_ORANGE);
    fight_with_best_move(stream, context, {
        .battle_type = BattleType::STANDARD,
        .format = BattleFormat::SINGLES,
        .switch_on_faint = true,
        .foe = foe,
    }, label);
}

bool fight_wild_battle(VideoStream& stream, ProControllerContext& context, const std::string& label){
    return fight_with_best_move(stream, context, {
        .battle_type = BattleType::STANDARD,
        .format = BattleFormat::SINGLES,
        .switch_on_faint = true,
        .flee_after_faint = true,
    }, label);
}


} // namespace PokemonBDSP
} // namespace NintendoSwitch
} // namespace PokemonAutomation

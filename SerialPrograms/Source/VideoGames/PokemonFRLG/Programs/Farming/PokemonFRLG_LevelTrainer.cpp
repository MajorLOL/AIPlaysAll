/*  Pokemon FRLG Level Trainer
 *
 *  AIPlaysAll's own program (experimental: not tested on a console yet).
 *
 *  The training is the AutoStory's (PokemonFRLG_AutoStoryActions.cpp):
 *
 *  -   At one of the story's training places, its GRIND step with another
 *      level: from the nurse to the grass, back and forth along the grass
 *      line, to the nurse when the one that fights is below half its HP (or
 *      every 20 battles, for the PP), until the level is reached. Ends in
 *      front of the nurse, healed.
 *
 *  -   Where the player stands: back and forth along a line of
 *      wild-encounter tiles from the player's tile. No nurse, so it stops
 *      when the one that fights is low on HP, out of PP or fainted.
 *
 *  A weak Pokemon learns along: the same battles, with the AutoStory's "shared
 *  experience" (StoryBattleSettings::share_position). The first Pokemon of the
 *  party is sent out and switched at once for the strong one, which wins the
 *  battle; both get experience. The story's own loop at a training place
 *  (story_train_at()) has no such battles, so train_along_at() goes the same
 *  ways here. What is decided in it: PokemonFRLG_LevelTrainerTeam.cpp.
 *
 *  Unlike the AutoStory, nothing is reloaded and retried here: an error
 *  stops the program where it is. So does a shiny that is not caught (no ball
 *  left): in the battle, for the user to go on by hand.
 *
 */

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <vector>
#include <QDateTime>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "Pokemon/Pokemon_Strings.h"
#include "AIPlaysAll/AIPlaysAll_ShinyClip.h"
#include "AIPlaysAll/AIPlaysAll_StuckWatch.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_SummaryDetector.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_SummaryMovesReader.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_StatsReader.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Navigation.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStory.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryActions.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryDex.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryMemory.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryScript.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryTools.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryWords.h"
#include "PokemonFRLG_LevelTrainerTeam.h"
#include "PokemonFRLG_LevelTrainer.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

using namespace std::chrono_literals;


LevelTrainer_Descriptor::LevelTrainer_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonFRLG:LevelTrainer",
        Pokemon::STRING_POKEMON + " FRLG", "Level Trainer",
        "",
        "Train the first Pokemon of the party to a level, in the grass where the player stands or at one "
        "of the Auto Story's training places (from its nurse and back, healing on the way).",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_RequiresPrecision,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS,
        {
            //  Multi-line OCR (battle text).
            "PaddleOCRDetection",
        }
    )
{}

struct LevelTrainer_Descriptor::Stats : public StatsTracker{
    Stats()
        : battles(m_stats["Battles"])
        , level_ups(m_stats["Level-ups"])
        , shinies(m_stats["Shinies"])
    {
        m_display_order.emplace_back("Battles");
        m_display_order.emplace_back("Level-ups");
        m_display_order.emplace_back("Shinies", HIDDEN_IF_ZERO);
    }

    std::atomic<uint64_t>& battles;
    std::atomic<uint64_t>& level_ups;
    std::atomic<uint64_t>& shinies;
};

std::unique_ptr<StatsTracker> LevelTrainer_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}


namespace{

//  The story's GRIND step of a training place, by its label. (The same in
//  the story of every starter but for the level.)
const char* place_label(LevelTrainer::Place place){
    switch (place){
    case LevelTrainer::Place::HERE:                 return "";
    case LevelTrainer::Place::VIRIDIAN_ROUTE2:      return "GrindRoute2South";
    case LevelTrainer::Place::PEWTER_ROUTE2:        return "GrindForBrock";
    case LevelTrainer::Place::CERULEAN_ROUTE4:      return "GrindRoute4";
    case LevelTrainer::Place::CERULEAN_ROUTE24:     return "GrindRoute24";
    case LevelTrainer::Place::VERMILION_ROUTE11:    return "GrindRoute11";
    case LevelTrainer::Place::CELADON_ROUTE7:       return "GrindRoute7";
    case LevelTrainer::Place::FUCHSIA_ROUTE15:      return "GrindRoute15";
    case LevelTrainer::Place::CINNABAR_MANSION:     return "GrindMansion";
    case LevelTrainer::Place::INDIGO_VICTORY_ROAD:  return "GrindVictoryRoad";
    }
    return "";
}

//  The highest level of the wild Pokemon there (as the options say). 0: not
//  known.
int place_top_level(LevelTrainer::Place place){
    switch (place){
    case LevelTrainer::Place::HERE:                 return 0;
    case LevelTrainer::Place::VIRIDIAN_ROUTE2:      return 5;
    case LevelTrainer::Place::PEWTER_ROUTE2:        return 5;
    case LevelTrainer::Place::CERULEAN_ROUTE4:      return 12;
    case LevelTrainer::Place::CERULEAN_ROUTE24:     return 14;
    case LevelTrainer::Place::VERMILION_ROUTE11:    return 17;
    case LevelTrainer::Place::CELADON_ROUTE7:       return 22;
    case LevelTrainer::Place::FUCHSIA_ROUTE15:      return 30;
    case LevelTrainer::Place::CINNABAR_MANSION:     return 36;
    case LevelTrainer::Place::INDIGO_VICTORY_ROAD:  return 48;
    }
    return 0;
}

const StoryStep* find_place(const StoryScript& script, const std::string& label){
    for (size_t i = 0; i < script.step_count; i++){
        const StoryStep& step = script.steps[i];
        if (step.type == StepType::GRIND && label == step.label){
            return &step;
        }
    }
    return nullptr;
}

const char* end_text(StoryTrainEnd end){
    switch (end){
    case StoryTrainEnd::LEVEL_REACHED:  return "The level is reached.";
    case StoryTrainEnd::LOW_HP:         return "Stopped: the Pokemon in party slot 1 is low on HP. Heal it and start again.";
    case StoryTrainEnd::OUT_OF_PP:      return "Stopped: no PP left for any of its moves. Heal it and start again.";
    case StoryTrainEnd::LEAD_FAINTED:   return "Stopped: the Pokemon in party slot 1 fainted.";
    case StoryTrainEnd::WHITED_OUT:     return "Stopped: the party fainted. The player is at the last Pokemon Center; the game is not saved.";
    case StoryTrainEnd::BATTLE_LIMIT:   return "Stopped: the number of battles asked for is done.";
    }
    return "";
}

//  "14:32", for the list of the team.
std::string clock_time(){
    return QDateTime::currentDateTime().toString("HH:mm").toStdString();
}

const AutoStoryDex::SpeciesInfo* find_species(const std::string& slug){
    for (const AutoStoryDex::SpeciesInfo& info : AutoStoryDex::species()){
        if (slug == info.slug){
            return &info;
        }
    }
    return nullptr;
}


//  What the program knows of the team, behind the battles of the AutoStory
//  (StoryRuntime::on_battle): the list on the page and in the log on the video,
//  and, when a weak Pokemon learns along, whether there is another battle.
class TeamWatch{
public:
    TeamWatch(
        StoryRuntime& rt, StaticTextOption& page,
        bool list, int helper, const LearnAlongRules& rules
    )
        : m_rt(rt)
        , m_page(page)
        , m_list(list)
        , m_rules(rules)
    {
        m_team.helper = helper;
        m_page.set_text(trainer_team_page(TrainerTeam(), true));
    }

    //  A strong one comes in for the first one.
    bool along() const{ return m_team.helper > 0; }

    //  In the overworld (at the nurse: healed), before the first battle.
    void start(){
        if (!m_list && !along()){
            return;
        }
        ConsoleHandle& console = m_rt.console;
        std::vector<int> places{0, 1, 2, 3, 4, 5};
        if (!m_list){
            places = {0, m_team.helper};
        }
        if (!along()){
            look_if_possible(places);
            forget_uses();
            show(true);
            return;
        }

        console.log(
            "Party slot 1 learns along, party slot " + std::to_string(m_team.helper + 1) + " fights for it.",
            COLOR_BLUE
        );
        look(places);
        if (m_team.members[0].hp < 0){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "Level Trainer: the HP of the Pokemon in party slot 1 could not be read on the party menu. "
                "Without them it cannot learn along safely.",
                console
            );
        }
        const std::string problem = helper_problem(m_team);
        if (!problem.empty()){
            throw UserSetupError(
                console.logger(),
                "\"Let a weak Pokemon learn along\": " + problem + ". Choose another party slot, or heal the party first."
            );
        }
        const TrainerMember& weak = m_team.members[0];
        const TrainerMember& helper = m_team.members[(size_t)m_team.helper];
        if (weak.level > 0 && helper.level > 0 && helper.level <= weak.level){
            console.log(
                "The Pokemon that comes in is not stronger (level " + std::to_string(helper.level) +
                ") than the one that learns along (level " + std::to_string(weak.level) + ").",
                COLOR_ORANGE
            );
        }
        int left = 0;
        int full = 0;
        if (!trainer_damage_pp(helper, left, full)){
            console.log(
                "The attacks of the Pokemon that comes in were not read: their PP are counted from full, from its "
                "first battle on.",
                COLOR_ORANGE
            );
        }
        //  The weak one is in front on the ways, too: it runs from what comes.
        m_rt.always_wild_run = true;
        m_rt.battle.wild_run = true;
        m_rt.memory.member_moves_known = false;
        set_battles();
        forget_uses();
        show(true);
    }

    //  On the line in the grass (true): the strong one comes in there. Else the
    //  first one is out.
    void in_the_grass(bool on){
        m_in_grass = on;
        if (on && along()){
            m_rt.lead_fainted = false;
            forget_uses();
        }
    }

    //  The next battle can come.
    bool fit_for_battle(){
        if (!along()){
            return true;
        }
        if (m_rt.lead_fainted || m_since_look > 0){
            look({});
            show(false);
        }
        decide();
        return m_next == LearnAlong::GO_ON;
    }

    //  Why there is no other battle ("the Pokemon in party slot 3 fainted").
    //  Empty: nothing that this knows of.
    std::string why() const{
        if (!along()){
            return "";
        }
        if (m_next == LearnAlong::GO_ON){
            return m_fainted ? "a Pokemon of the party fainted" : "";
        }
        return learn_along_why(m_next, m_team, m_rules);
    }

    //  After each battle, the player free to walk.
    void after_battle(){
        if (!m_list && !along()){
            return;
        }
        const StoryBattleMemory& memory = m_rt.memory;
        m_fainted = memory.lead_faints != m_faints;
        m_faints = memory.lead_faints;
        const bool level_up = memory.level_ups != m_level_ups;
        m_level_ups = memory.level_ups;
        if (along()){
            along_battle(level_up);
        }else{
            own_battle(level_up);
        }
        show(false);
    }

    //  At the nurse, everyone healed.
    void healed(){
        if (!m_list && !along()){
            return;
        }
        trainer_healed(m_team, clock_time());
        m_next = LearnAlong::GO_ON;
        m_fainted = false;
        m_since_look = 0;
        forget_uses();
        show(true);
    }

    int level() const{ return m_team.members[0].level; }
    //  The attacks of the strong one are known, so their PP are counted.
    bool counts_pp() const{
        int left = 0;
        int full = 0;
        return trainer_damage_pp(m_team.members[(size_t)m_team.helper], left, full);
    }


private:
    //  The first one fought itself.
    void own_battle(bool level_up){
        const std::string now = clock_time();
        StoryBattleMemory& memory = m_rt.memory;
        if (memory.team_hp[NURSE_MARK] < 0){
            //  The training of the story was at the nurse since the last battle.
            trainer_healed(m_team, now);
            forget_uses();
        }
        if (m_fainted){
            //  What was seen last is of the one that came in after it.
            look_if_possible({});
            forget_uses();
            return;
        }
        uint8_t used[4] = {0, 0, 0, 0};
        for (int i = 0; i < 4; i++){
            used[i] = (uint8_t)std::max(0, (int)memory.pp_used[i] - (int)m_used[i]);
        }
        trainer_fought(m_team.members[0], memory.moves, used, memory.no_pp, memory.player_hp, now);
        forget_uses();
        if (level_up){
            look_if_possible({0});
        }
    }

    //  The first one was out, and in the grass the strong one came in for it.
    void along_battle(bool level_up){
        AIPlaysAll::note_run_progress();
        const std::string now = clock_time();
        StoryBattleMemory& memory = m_rt.memory;
        bool weak_fought = false;
        //  After a faint the readings may be anybody's: a look tells.
        if (!m_fainted){
            weak_fought = m_in_grass && memory.member_moves_known &&
                std::equal(memory.moves, memory.moves + 4, memory.member_moves);
            const bool used = std::any_of(
                memory.pp_used, memory.pp_used + 4, [](uint8_t uses){ return uses > 0; }
            );
            //  Moves that were not used may be those of an earlier battle.
            const int no_moves[4] = {-1, -1, -1, -1};
            TrainerMember& fighter = m_team.members[m_in_grass && !weak_fought ? (size_t)m_team.helper : 0];
            trainer_fought(
                fighter, used ? memory.moves : no_moves, memory.pp_used, used ? memory.no_pp : (uint8_t)0,
                memory.player_hp, now
            );
        }
        if (weak_fought){
            m_rt.console.log("The strong one did not come in: the first one had to fight.", COLOR_ORANGE);
        }
        m_since_look++;
        if (level_up){
            //  New moves, a new form: of either of the two.
            look({0, m_team.helper});
            set_battles();
        }else if (learn_along_look(m_rules, m_since_look, weak_fought, m_fainted)){
            look({});
        }
        forget_uses();

        decide();
        if (m_in_grass && m_next != LearnAlong::GO_ON){
            //  Ends the training in the grass (story_train_here()), as if the
            //  first one had fainted.
            const std::string text = "No other battle now: " + learn_along_why(m_next, m_team, m_rules) + ".";
            m_rt.console.log(text, COLOR_ORANGE);
            story_note(m_rt, text, COLOR_ORANGE);
            m_rt.lead_fainted = true;
        }
    }

    void decide(){
        m_next = learn_along_next(m_team, m_rules);
    }

    //  The uses of the moves are counted from here on.
    void forget_uses(){
        StoryBattleMemory& memory = m_rt.memory;
        if (along()){
            for (uint8_t& used : memory.pp_used){
                used = 0;
            }
        }
        for (int i = 0; i < 4; i++){
            m_used[i] = memory.pp_used[i];
        }
        //  Without a team that fights, the story uses this place of its own list
        //  only to clear it when the party is healed.
        memory.team_hp[NURSE_MARK] = 1;
    }

    //  The battles of the story with a Pokemon that only learns along: who comes
    //  in, and who is who when a move is to be learned.
    void set_battles(){
        const TrainerMember& weak = m_team.members[0];
        const TrainerMember& helper = m_team.members[(size_t)m_team.helper];
        const AutoStoryDex::SpeciesInfo* info = find_species(helper.species);
        StoryBattleSettings& battle = m_rt.battle;
        battle.share_position = m_team.helper;
        battle.share_species = info;
        battle.share_type1 = info != nullptr ? info->type1 : AutoStoryDex::Type::NORMAL;
        battle.share_type2 = info != nullptr ? info->type2 : AutoStoryDex::Type::NORMAL;
        battle.share_level = std::max(0, helper.level);
        battle.share_members = learner_words(weak.species);
        const bool clear = learner_is_clear(weak.species, m_nickname, helper.species);
        if (!clear && !battle.never_learn){
            m_rt.console.log(
                "The text of a new move would not tell which of the two learns it (a nickname, the same family, or a "
                "name that was not read): new moves are only learned in an empty place.",
                COLOR_ORANGE
            );
        }
        battle.never_learn = !clear;
    }

    //  look(), but only for the list: without it when that does not work.
    void look_if_possible(const std::vector<int>& places){
        try{
            look(places);
        }catch (OperationFailedException& e){
            m_rt.console.log("The list of the team stops here: " + e.message(), COLOR_RED);
            m_list = false;
            m_team = TrainerTeam();
            pbf_mash_button(m_rt.context, BUTTON_B, 3000ms);
            m_rt.context.wait_for_all_requests();
            story_back_to_overworld(m_rt, "party menu");
        }
    }

    //  The party menu: the HP of everyone. And the summary of the party slots in
    //  "places" (0 to 5, in order): the species, the level, the moves.
    void look(const std::vector<int>& places){
        ConsoleHandle& console = m_rt.console;
        ProControllerContext& context = m_rt.context;
        open_party_menu_from_overworld(console, context);
        std::array<double, 6> hp;
        hp.fill(-1);
        VideoSnapshot party;
        for (int attempt = 0; attempt < 4 && hp[0] < 0; attempt++){
            pbf_wait(context, 700ms);
            context.wait_for_all_requests();
            party = console.video().snapshot();
            for (int place = 0; place < 6 && party; place++){
                hp[(size_t)place] = read_party_menu_hp(party, place);
            }
        }
        m_since_look = 0;
        if (hp[0] < 0){
            console.log("The HP bar of party slot 1 was not found on the party menu.", COLOR_ORANGE);
            m_team.members[0].hp = -1;
        }else{
            const std::string now = clock_time();
            for (size_t place = 0; place < 6; place++){
                TrainerMember& member = m_team.members[place];
                if (hp[place] < 0){
                    member = TrainerMember();
                    continue;
                }
                member.here = true;
                member.hp = hp[place];
                member.hp_time = now;
            }
            if (!places.empty()){
                read_summaries(places, hp);
                m_nickname = !party_menu_shows_species(console.logger(), party, 0, m_team.members[0].species);
            }
        }
        pbf_mash_button(context, BUTTON_B, places.empty() ? 2000ms : 3000ms);
        context.wait_for_all_requests();
        story_back_to_overworld(m_rt, "party menu");
    }

    //  On the party menu. Ends on a summary.
    void read_summaries(const std::vector<int>& places, const std::array<double, 6>& hp){
        ConsoleHandle& console = m_rt.console;
        ProControllerContext& context = m_rt.context;
        //  LEFT: party slot 1. A: its actions, SUMMARY is the first. A: that.
        pbf_press_dpad(context, DPAD_LEFT, 160ms, 500ms);
        pbf_press_button(context, BUTTON_A, 160ms, 800ms);
        pbf_press_button(context, BUTTON_A, 160ms, 500ms);
        context.wait_for_all_requests();
        SummaryWatcher first_page(COLOR_RED);
        if (wait_until(console, context, 6000ms, { first_page }) != 0){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT, "Level Trainer: the summary did not open.", console
            );
        }
        int at = 0;
        for (int place : places){
            if (hp[(size_t)place] < 0){
                continue;       //  Nobody, or an egg.
            }
            if (at > 0 || place > 0){
                turn_page<SummaryWatcher>(DPAD_LEFT, "first");
            }
            for (; at < place; at++){
                //  Two eggs look alike.
                next_summary(hp[(size_t)at] < 0 && hp[(size_t)at + 1] < 0);
            }
            pbf_wait(context, 700ms);
            context.wait_for_all_requests();
            read_first_page(place);
            turn_page<SummaryPage3Watcher>(DPAD_RIGHT, "moves");
            pbf_wait(context, 700ms);
            context.wait_for_all_requests();
            read_moves_page(place);
        }
    }

    //  LEFT on the first page and RIGHT on the last one do nothing.
    template <typename PageWatcher>
    void turn_page(DpadPosition direction, const std::string& page){
        PageWatcher watcher(COLOR_RED);
        const int ret = run_until<ProControllerContext>(
            m_rt.console, m_rt.context,
            [direction](ProControllerContext& context){
                pbf_wait(context, 300ms);
                for (int i = 0; i < 5; i++){
                    pbf_press_dpad(context, direction, 200ms, 1300ms);
                }
            },
            { watcher }
        );
        if (ret != 0){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "Level Trainer: the " + page + " page of the summary did not come.",
                m_rt.console
            );
        }
    }

    //  On the first page: DOWN, the next one of the party (eggs too).
    void next_summary(bool may_look_alike){
        ConsoleHandle& console = m_rt.console;
        ProControllerContext& context = m_rt.context;
        VideoSnapshot before = console.video().snapshot();
        for (int attempt = 0; attempt < 2; attempt++){
            pbf_press_dpad(context, DPAD_DOWN, 160ms, 1340ms);
            context.wait_for_all_requests();
            if (may_look_alike){
                return;
            }
            for (int look = 0; look < 3; look++){
                VideoSnapshot after = console.video().snapshot();
                if (before && after && screen_difference(before, after) > 0.001){
                    pbf_wait(context, 600ms);
                    context.wait_for_all_requests();
                    return;
                }
                pbf_wait(context, 400ms);
                context.wait_for_all_requests();
            }
        }
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "Level Trainer: the summary of the next Pokemon did not come.",
            console
        );
    }

    void read_first_page(int place){
        ConsoleHandle& console = m_rt.console;
        ProControllerContext& context = m_rt.context;
        TrainerMember& member = m_team.members[(size_t)place];
        PokemonFRLG_Stats stats;
        for (int attempt = 0; attempt < 2 && (stats.name.empty() || !stats.level.has_value()); attempt++){
            if (attempt > 0){
                pbf_wait(context, 500ms);
                context.wait_for_all_requests();
            }
            VideoSnapshot screen = console.video().snapshot();
            if (screen){
                StatsReader(COLOR_RED).read_page1(console.logger(), Language::English, screen, stats);
            }
        }
        if (!stats.name.empty()){
            member.species = stats.name;
        }
        if (stats.level.has_value()){
            member.level = (int)*stats.level;
        }
    }

    void read_moves_page(int place){
        ConsoleHandle& console = m_rt.console;
        ProControllerContext& context = m_rt.context;
        TrainerMember& member = m_team.members[(size_t)place];
        std::vector<TrainerMove> moves;
        bool all = false;
        for (int attempt = 0; attempt < 2 && !all; attempt++){
            if (attempt > 0){
                pbf_wait(context, 500ms);
                context.wait_for_all_requests();
            }
            VideoSnapshot screen = console.video().snapshot();
            if (!screen){
                continue;
            }
            const std::vector<SummaryMove> rows = read_summary_moves(console.logger(), Language::English, screen);
            moves.clear();
            all = !rows.empty();
            for (size_t row = 0; row < rows.size(); row++){
                //  The name with all the moves of the game to choose from (the
                //  other reader has a part of them).
                const ImageFloatBox name(0.675, (19.0 + 28.0 * (double)row) / 160.0, 0.310, 0.100);
                const TrainerMove move = trainer_move_read(
                    read_story_text(console, name, false), rows[row].move, rows[row].pp, rows[row].max_pp
                );
                all &= move.move >= 0 && move.left >= 0 && move.full >= 0;
                moves.push_back(move);
            }
        }
        if (moves.empty()){
            console.log("The moves of party slot " + std::to_string(place + 1) + " were not read.", COLOR_ORANGE);
            return;
        }
        member.moves = moves;
        member.pp_time = clock_time();
        member.counted = false;
    }

    //  The list: on the page, and the lines that changed ("all": every line) in
    //  the log and in the log on the video.
    void show(bool all){
        m_page.set_text(trainer_team_page(m_team, true));
        for (int place = 0; place < 6; place++){
            const std::string line = trainer_team_line(m_team, place, false);
            if (!line.empty() && (all || line != m_shown[(size_t)place])){
                const std::string text = trainer_team_line(m_team, place);
                m_rt.console.log("Party slot " + text);
                story_note(m_rt, text);
            }
            m_shown[(size_t)place] = line;
        }
    }


private:
    //  StoryBattleMemory::team_hp: a place that nobody is in here.
    static constexpr size_t NURSE_MARK = 5;

    StoryRuntime& m_rt;
    StaticTextOption& m_page;
    bool m_list;
    LearnAlongRules m_rules;
    TrainerTeam m_team;
    std::array<std::string, 6> m_shown;
    bool m_nickname = false;
    bool m_in_grass = false;
    bool m_fainted = false;     //  Somebody, in the last battle.
    int m_since_look = 0;
    LearnAlong m_next = LearnAlong::GO_ON;
    uint64_t m_faints = 0;
    uint64_t m_level_ups = 0;
    uint8_t m_used[4] = {0, 0, 0, 0};
};


//  As story_train_at(), for a weak Pokemon that learns along: from the nurse to
//  the grass of the story's step, battles until one of the two has to be healed,
//  and back. Starts and ends in front of the nurse, healed. Returns how it ended.
std::string train_along_at(
    StoryRuntime& rt, const StoryScript& script, const StoryStep& step, int target, TeamWatch& team
){
    ConsoleHandle& console = rt.console;
    const std::string where = step.label;
    auto summary = [&](const std::string& text){
        return text + " " + std::to_string(rt.wild_battles) + " battles at " + where +
            ". The player is in front of the nurse, healed.";
    };
    if (team.level() >= target){
        return summary("Level " + std::to_string(team.level()) + " was reached already.");
    }

    const std::vector<int32_t> to_grass = script.leg_list(step.legs_a);
    const std::vector<int32_t> to_nurse = script.leg_list(step.legs_b);
    const std::vector<int32_t> to_grass_again = script.leg_list(step.legs_c);
    auto walk = [&](const std::vector<int32_t>& legs){
        for (int32_t leg : legs){
            if (leg == StoryScript::LEG_SURF){
                story_talk_answer(rt, true, "Surf");
                story_cutscene(rt, 0ms, 60000ms, false, "Surf");
                pbf_wait(rt.context, 2000ms);
                rt.context.wait_for_all_requests();
                continue;
            }
            walk_leg(rt, script, leg);
        }
    };

    StoryTrainHere options;
    options.forth = step.dir;
    options.length = std::max(2, (int)(step.p4 & 0xff));
    options.level = target;
    options.stop_hp = 0.5;
    //  The last way to the grass is on the map of the grass.
    options.run = !to_grass.empty() && to_grass.back() >= 0 && (size_t)to_grass.back() < script.leg_count &&
        script.legs[(size_t)to_grass.back()].run;

    int level = team.level();
    int short_rounds = 0;
    uint64_t battles_level_unknown = 0;
    bool first = true;
    while (true){
        walk(first ? to_grass : to_grass_again);
        first = false;

        const uint64_t before = rt.wild_battles;
        StoryTrainEnd end = StoryTrainEnd::LEAD_FAINTED;
        if (team.fit_for_battle()){
            options.max_battles = team.counts_pp() ? 60 : 20;
            team.in_the_grass(true);
            end = story_train_here(rt, options, level);
            team.in_the_grass(false);
        }
        const uint64_t battles = rt.wild_battles - before;

        if (end == StoryTrainEnd::WHITED_OUT){
            //  Back at the Pokemon Center in front of the nurse, healed.
            console.log("The party fainted while training. Back to the grass.", COLOR_ORANGE);
            if (rt.save_after_heal){
                story_save_and_note(rt, rt.step_index, rt.has_dex);
                rt.facing = DPAD_UP;
            }
        }else{
            walk(to_nurse);
            story_heal(rt, where, true);
        }
        team.healed();
        if (end == StoryTrainEnd::LEVEL_REACHED){
            return summary("Level " + std::to_string(level) + " is reached.");
        }
        if (level < 0){
            battles_level_unknown += battles;
            if (battles_level_unknown >= 40){
                return summary("Stopped: the level of the Pokemon in party slot 1 cannot be read.");
            }
        }
        short_rounds = learn_along_short_rounds(short_rounds, battles, end == StoryTrainEnd::WHITED_OUT);
        if (short_rounds >= LEARN_ALONG_MAX_SHORT_ROUNDS){
            return summary(
                "Stopped: " + std::to_string(short_rounds) + " times in a row the party had to be healed after hardly "
                "any battle. The wild Pokemon here are too strong for it."
            );
        }
    }
}

}   //  namespace



LevelTrainer::LevelTrainer()
    : SETUP_TEXT(
        "<b>Experimental:</b> this program is new and has not been tested on a console yet. Watch its first "
        "runs, and save the game by hand before you start it.<br>"
        "<b>Setup:</b> as for the Auto Story. In the game options: Text Speed: Fast. Battle Scene: Off. "
        "Battle Style: Set. Button Mode: not L=A. The game in English (battle text and move names are read "
        "with English OCR). The Pokemon to train is the first of the party; it picks the move that does the "
        "most damage each turn and decides itself which new moves to learn.<br>"
        "<b>Where to start:</b> for \"where the player stands\", on a tile with wild Pokemon, with a "
        "straight line of such tiles the way the options say. For a training place, <b>in front of the "
        "nurse of that Pokemon Center, facing her</b>: the program first heals there (a whiteout then "
        "brings the player back to this nurse), walks to the grass, trains, and comes back to heal."
    )
    , TEAM(trainer_team_page(TrainerTeam()))
    , PLACE(
        "<b>Where to train:</b><br>The training places are those of the Auto Story, with its routes from "
        "the nurse to the grass. They are made for a save that is past them in the story: the trainers "
        "on the way must be beaten already.",
        {
            {Place::HERE,                "here",                "Where the player stands (no nurse: stops when low on HP)"},
            {Place::VIRIDIAN_ROUTE2,     "viridian-route2",     "Viridian City: Route 2, south end (wild level 2 to 5)"},
            {Place::PEWTER_ROUTE2,       "pewter-route2",       "Pewter City: Route 2, north end (wild level 2 to 5)"},
            {Place::CERULEAN_ROUTE4,     "cerulean-route4",     "Cerulean City: Route 4 (wild level 6 to 12)"},
            {Place::CERULEAN_ROUTE24,    "cerulean-route24",    "Cerulean City: Route 24, over the Nugget Bridge (wild level 7 to 14)"},
            {Place::VERMILION_ROUTE11,   "vermilion-route11",   "Vermilion City: Route 11 (wild level 11 to 17)"},
            {Place::CELADON_ROUTE7,      "celadon-route7",      "Celadon City: Route 7 (wild level 17 to 22)"},
            {Place::FUCHSIA_ROUTE15,     "fuchsia-route15",     "Fuchsia City: Route 15 (wild level 22 to 30)"},
            {Place::CINNABAR_MANSION,    "cinnabar-mansion",    "Cinnabar Island: Pokemon Mansion 1F (wild level 26 to 36)"},
            {Place::INDIGO_VICTORY_ROAD, "indigo-victory-road", "Indigo Plateau: Victory Road 2F (wild level 34 to 48)"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Place::HERE
    )
    , LEVEL(
        "<b>Train to level:</b><br>The program stops once the first Pokemon of the party has this level. "
        "Its level is read from its summary at the start and after each level-up.",
        LockMode::LOCK_WHILE_RUNNING,
        50, 2, 100
    )
    , LINE(
        "<b>Where the player stands: the line goes:</b><br>The program walks back and forth along a "
        "straight line of tiles with wild Pokemon, from the tile the player stands on.",
        {
            {Line::UP,    "up",    "Up"},
            {Line::DOWN,  "down",  "Down"},
            {Line::LEFT,  "left",  "Left"},
            {Line::RIGHT, "right", "Right"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Line::UP
    )
    , LINE_LENGTH(
        "<b>Where the player stands: tiles in the line:</b><br>The player's tile included. All of them "
        "free to walk on and with wild Pokemon (tall grass, a cave floor, water while surfing).",
        LockMode::LOCK_WHILE_RUNNING,
        3, 2, 5
    )
    , STOP_HP(
        "<b>Where the player stands: stop below HP (%):</b><br>There is no nurse on the way: the program "
        "stops when the HP bar of the one that fights is below this after a battle. It also stops when "
        "every move it read is out of PP, and when the Pokemon faints. 0: only then.",
        LockMode::LOCK_WHILE_RUNNING,
        35, 0, 90
    )
    , MAX_BATTLES(
        "<b>Where the player stands: stop after battles:</b><br>0: no limit.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 100000
    )
    , HELPER(
        "<b>Let a weak Pokemon learn along (experimental):</b><br>In each battle the first Pokemon of the party is "
        "switched at once for the strong one you choose here. That one wins the battle, and both get experience. "
        "The level to reach is that of the first one. The switch costs a turn, in which the wild Pokemon hits the "
        "one that comes in: choose one that can take it. On the way to a training place and back, the program runs "
        "from wild Pokemon.",
        {
            {Helper::OFF,    "off",    "Off: the first Pokemon fights itself"},
            {Helper::SLOT_2, "slot-2", "The Pokemon in party slot 2 comes in"},
            {Helper::SLOT_3, "slot-3", "The Pokemon in party slot 3 comes in"},
            {Helper::SLOT_4, "slot-4", "The Pokemon in party slot 4 comes in"},
            {Helper::SLOT_5, "slot-5", "The Pokemon in party slot 5 comes in"},
            {Helper::SLOT_6, "slot-6", "The Pokemon in party slot 6 comes in"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Helper::OFF
    )
    , WEAK_HP(
        "<b>Learning along: no battle below HP (%):</b><br>When the weak one has less HP than this, or fainted, the "
        "program goes to the nurse first; where the player stands it stops. The same when the strong one has few "
        "attacks left, or is low on HP: below half at a training place, below \"stop below HP\" where the player "
        "stands.",
        LockMode::LOCK_WHILE_RUNNING,
        60, 0, 95
    )
    , LOOK_EVERY(
        "<b>Learning along: look at the party every so many battles:</b><br>The HP of the weak one are only on the "
        "party menu, and a look takes some 7 seconds. The program also looks when somebody fainted, when the weak one "
        "had to fight, and after a level-up. 0: only then.",
        LockMode::LOCK_WHILE_RUNNING,
        3, 0, 50
    )
    , TEAM_LIST(
        "<b>List of the team, HP and PP (experimental):</b><br>At the start, read the HP, the level and the moves of the whole "
        "party (up to a minute), and keep a list of them: at the top of this page and, with \"Progress on the "
        "video\", in the log on the video. PP are only on each one's own summary, so the list says when they were "
        "read. After a level-up, the summary of those in the battles is read again; that of the others is not.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , CATCH_SHINIES(
        "<b>Catch shiny Pokemon:</b><br>When a wild Pokemon is shiny (its shiny sound plays as it "
        "appears), throw the best ball in the bag at it (Ultra, Great, then Poke Ball; never the "
        "Master Ball) until it is caught or gets away, then go on training. No balls left, or 60 of them did not "
        "catch it: the program stops in the battle and sends a message with a picture, so that you can go on by "
        "hand. Off: shiny Pokemon are not noticed, and fought like the others. "
        "<b>Needs the game's sound:</b> set the audio input of the capture card, game volume on.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , SAVE(
        "<b>Save the game:</b><br>At a training place: after every heal at the nurse. Where the player "
        "stands: once, when the program stops (not after a whiteout). Needs the POKeDEX in the start menu.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , FAST_BATTLES(
        "<b>Faster battles (experimental):</b><br>Notice the end of a battle by the screen fading to black, "
        "instead of waiting 6 seconds for nothing of a battle to show any more: about 5 seconds less per "
        "battle. See the same option of the Auto Story. Off: the battles end as in the Auto Story's test runs.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , SHORT_GRASS_LOOKS(
        "<b>Shorter looks in the grass (experimental):</b><br>End the look for a wild battle after a walk along "
        "the line as soon as the screen has not changed for 0.3 seconds, instead of after the whole \"Grass step "
        "check\": about one second less for each walk without a battle. See the same option of the Auto Story.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , RUNNING(
        "<b>Running (experimental):</b><br>Hold B along the line, twice as fast. Needs the Running Shoes, "
        "and a map that allows running. See the same option of the Auto Story.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , OVERLAY_NOTES(
        "<b>Progress on the video:</b><br>Show each battle's result and HP, the level, heals and saves in "
        "the log on the video (turn on \"Log\" above the video).",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , GRASS_STEP_CHECK_MS(
        "<b>Grass step check (ms):</b><br>After each walk along the line, how long to watch for a wild "
        "battle that starts at the last step. Too short and a battle can start after the next walk was "
        "already counted.",
        LockMode::LOCK_WHILE_RUNNING,
        1500, 600, 5000
    )
    , GO_HOME_WHEN_DONE(false)
    , NOTIFICATION_SHINY("Shiny found", true, true, ImageAttachmentMode::JPG, {"Notifs", "Showcase"})
    , NOTIFICATIONS({
        &NOTIFICATION_SHINY,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(SETUP_TEXT);
    PA_ADD_STATIC(TEAM);
    PA_ADD_OPTION(PLACE);
    PA_ADD_OPTION(LEVEL);
    PA_ADD_OPTION(LINE);
    PA_ADD_OPTION(LINE_LENGTH);
    PA_ADD_OPTION(STOP_HP);
    PA_ADD_OPTION(MAX_BATTLES);
    PA_ADD_OPTION(HELPER);
    PA_ADD_OPTION(WEAK_HP);
    PA_ADD_OPTION(LOOK_EVERY);
    PA_ADD_OPTION(TEAM_LIST);
    PA_ADD_OPTION(CATCH_SHINIES);
    PA_ADD_OPTION(SAVE);
    PA_ADD_OPTION(FAST_BATTLES);
    PA_ADD_OPTION(SHORT_GRASS_LOOKS);
    PA_ADD_OPTION(RUNNING);
    PA_ADD_OPTION(OVERLAY_NOTES);
    PA_ADD_OPTION(GRASS_STEP_CHECK_MS);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}


void LevelTrainer::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    LevelTrainer_Descriptor::Stats& stats = env.current_stats<LevelTrainer_Descriptor::Stats>();

    env.log(PROGRAM_NAME + " build " + PROGRAM_BUILD + " (FRLG Level Trainer, experimental)", COLOR_BLUE);

    const Place place = PLACE;
    const int target = (int)(uint16_t)LEVEL;

    StoryRuntime rt(env.console, context);
    rt.standalone = true;
    //  The English game (the AutoStory's words in English; a run of the
    //  AutoStory before may have set another language).
    story_set_language(Language::English);
    rt.segment_id = "Level Trainer";
    rt.has_dex = true;
    rt.encounter_check = Milliseconds((int64_t)(uint16_t)GRASS_STEP_CHECK_MS);
    rt.trainer_check = rt.encounter_check + 1000ms;
    //  The walks are checked on the video: that is how the program knows
    //  where on the line a battle stopped the player.
    rt.verify_walking = true;
    rt.running = RUNNING;
    rt.save_after_heal = SAVE;
    rt.catch_shinies = CATCH_SHINIES;
    //  No team whose party slots have to be kept free.
    rt.party_order_final = true;
    rt.battle.fast_end = FAST_BATTLES;
    rt.short_grass_look = SHORT_GRASS_LOOKS && rt.verify_walking;
    rt.overlay_notes = OVERLAY_NOTES;
    std::optional<AIPlaysAll::ShinyClipScope> shiny_clip;
    if (CATCH_SHINIES){
        //  A shiny goes to Discord with its picture (tag Showcase).
        story_shiny_messages(rt, env, NOTIFICATION_SHINY, "LevelTrainer");
        //  Enough pictures a second for the clip of it.
        shiny_clip.emplace(env.console);
        rt.shiny_watch.reset(new StoryShinyWatch(env.console, context));
        rt.battle.shiny_stop = true;
        env.log("Listening for the shiny sound: shiny Pokemon are caught.", COLOR_BLUE);
    }
    if (FAST_BATTLES){
        env.log("\"Faster battles\" is on (experimental): the end of a battle is looked for at the fade to black.", COLOR_BLUE);
    }

    //  The numbers under the video follow the battles.
    uint64_t battles_shown = 0;
    uint64_t level_ups_shown = 0;
    uint64_t shinies_shown = 0;
    auto show = [&](){
        stats.battles += rt.wild_battles + rt.trainer_battles - battles_shown;
        stats.level_ups += rt.memory.level_ups - level_ups_shown;
        stats.shinies += rt.shinies - shinies_shown;
        battles_shown = rt.wild_battles + rt.trainer_battles;
        level_ups_shown = rt.memory.level_ups;
        shinies_shown = rt.shinies;
        env.update_stats();
    };
    LearnAlongRules rules;
    rules.nurse = place != Place::HERE;
    rules.weak_hp = (double)(uint16_t)WEAK_HP / 100.0;
    rules.helper_hp = rules.nurse ? 0.5 : (double)(uint16_t)STOP_HP / 100.0;
    rules.look_every = (int)(uint16_t)LOOK_EVERY;
    TeamWatch team(rt, TEAM, TEAM_LIST, (int)(Helper)HELPER, rules);
    rt.on_battle = [&]{
        show();
        team.after_battle();
    };

    story_check_memory_at_start(rt);
    story_memory_reset();
    home_black_border_check(env.console, context);

    std::string summary;
    try{
        if (place == Place::HERE){
            StoryTrainHere options;
            switch ((Line)LINE){
            case Line::UP:      options.forth = DPAD_UP; break;
            case Line::DOWN:    options.forth = DPAD_DOWN; break;
            case Line::LEFT:    options.forth = DPAD_LEFT; break;
            case Line::RIGHT:   options.forth = DPAD_RIGHT; break;
            }
            options.length = (int)(uint16_t)LINE_LENGTH;
            options.level = target;
            options.stop_hp = (double)(uint16_t)STOP_HP / 100.0;
            options.max_battles = (uint64_t)(uint32_t)MAX_BATTLES;
            options.run = RUNNING;

            team.start();
            int level = team.level();
            StoryTrainEnd end = StoryTrainEnd::LEAD_FAINTED;
            std::string why;
            if (team.fit_for_battle()){
                team.in_the_grass(true);
                end = story_train_here(rt, options, level);
                team.in_the_grass(false);
                show();
            }
            if (end == StoryTrainEnd::WHITED_OUT){
                team.healed();
            }else if (end != StoryTrainEnd::LEVEL_REACHED && end != StoryTrainEnd::BATTLE_LIMIT){
                why = team.why();
            }
            summary = (why.empty() ? std::string(end_text(end)) : "Stopped: " + why + ". Heal the party and start again.") +
                " Level " + (level < 0 ? std::string("not read") : std::to_string(level)) + " after " +
                std::to_string(rt.wild_battles) + " battles.";
            if (SAVE && end != StoryTrainEnd::WHITED_OUT){
                story_save(rt, rt.has_dex);
                story_saved(rt, 0);
            }
        }else{
            const StoryScript& script = autostory_routes();
            const std::string label = place_label(place);
            const StoryStep* step = find_place(script, label);
            if (step == nullptr){
                throw InternalProgramError(
                    &env.logger(), PA_CURRENT_FUNCTION,
                    "The story has no training place " + label + "."
                );
            }
            env.log(
                "Training place " + label + ": the routes start in front of the nurse. Healing there first.",
                COLOR_BLUE
            );
            //  In front of the nurse, facing her. A heal first: a whiteout then
            //  comes back to this nurse, where the routes start.
            rt.facing = DPAD_UP;
            story_heal(rt, label, true);
            team.start();
            if (team.along()){
                rt.battle.foe_level = place_top_level(place);
                summary = train_along_at(rt, script, *step, target, team);
            }else{
                story_train_at(rt, script, *step, target);
                summary = "Training at " + label + " done after " + std::to_string(rt.wild_battles) +
                    " battles. The player is in front of the nurse, healed.";
                team.healed();
            }
            show();
        }
    }catch (const StoryShinyLeft& left){
        //  The battle is still on, at its battle menu: nothing in the game is
        //  pressed any more, and nothing is saved.
        rt.wild_battles++;
        rt.shinies++;
        show();
        const std::string name = left.species.empty() ? "Pokemon" : AIPlaysAll::shiny_species_text(left.species);
        const std::string what = left.why + " The battle is still on: catch it by hand, then save the game.";
        summary = "Stopped in the battle with a shiny " + name + ". " + what;
        send_program_notification(
            env, NOTIFICATION_SHINY,
            COLOR_YELLOW,
            "The shiny is still in the battle",
            AIPlaysAll::shiny_found_fields(left.species, {{"What happens:", what}}),
            "",
            env.console.video().snapshot(),
            true
        );
    }

    env.log(summary, COLOR_BLUE);
    story_note(rt, summary, COLOR_GREEN);
    if (rt.battle.fast_end){
        env.log(story_fast_end_summary(rt), COLOR_BLUE);
    }
    if (rt.short_grass_look){
        env.log(story_grass_look_summary(rt), COLOR_BLUE);
    }
    story_log_memory(rt, true);

    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, summary);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}


}
}
}

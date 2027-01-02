/*  AIPlaysAll Auto Story of the DS games: plays the story
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stddef.h>
#include <stdint.h>
#include <algorithm>
#include <map>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "DsStory_BattleData.h"
#include "DsStory_Runner.h"
#include "DsStory_StepPlayer.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DsStory{

namespace{


//  After so many losses against the same opponent more levels are needed.
const uint32_t LOSSES_UNTIL_TRAINING = 2;
const int LEVELS_MORE = 3;
//  A training that was for so many levels less than the fighter has now takes hours.
const int TOO_WEAK = 12;
//  How often a story goes back for that before the same checkpoint.
const uint32_t MOST_TRAININGS = 4;


//  The game remembers something else than the story file says.
class WrongState : public StepError{
public:
    using StepError::StepError;
};


class Runner{
public:
    Runner(DsConsole& console, const StoryFile& story, const StorySettings& settings, StoryHost& host)
        : m_console(console)
        , m_story(story)
        , m_settings(settings)
        , m_host(host)
        , m_player(
            console, story, settings, m_progress,
            [this](const std::string& text){ m_host.log(text); },
            [this]{ report(); }
        )
    {
        m_progress.checkpoint_count = story.checkpoints.size();
    }

    StoryEnd run(){
        try{
            size_t next = start();
            const int stop = m_settings.stop_after.empty() ? -1 : m_story.index_of(m_settings.stop_after);
            if (!m_settings.stop_after.empty() && stop < 0){
                throw StoryError("The story file has no checkpoint " + m_settings.stop_after + " to stop after.", "");
            }
            while (next < m_story.checkpoints.size()){
                const size_t done = next;
                next = play_checkpoint(done);
                if (next == m_story.checkpoints.size() && m_story.complete){
                    break;
                }
                if (next == done + 1 && stop >= 0 && done >= (size_t)stop){
                    m_host.log("Stopped after checkpoint " + m_story.checkpoints[done].id + ", as you wanted.");
                    return StoryEnd::STOPPED_AFTER;
                }
            }
            m_host.log(m_story.complete ? "The story is over: you are in the Hall of Fame." : "The story file ends here.");
            return m_story.complete ? StoryEnd::HALL_OF_FAME : StoryEnd::STOPPED_AFTER;
        }catch (const ShinyLeftOpen&){
            return StoryEnd::LEFT_OPEN_SHINY;
        }
    }

private:
    const GameMemory& memory() const{ return m_player.memory(); }

    void report(){
        m_player.look_at_party();
        m_host.progress(m_progress);
    }

    std::string name_of_state(size_t index) const{
        const std::string id = index < m_story.checkpoints.size() ? m_story.checkpoints[index].id : "end";
        return m_story.game + "-" + std::to_string(m_settings.starter) + "-before-" + id;
    }


    //
    //  Start
    //

    //  The checkpoint to play first. The player stands where it starts.
    size_t start(){
        if (m_story.checkpoints.empty()){
            throw StoryError("The story file is empty.", "");
        }
        if (m_settings.start_new_game){
            m_host.log("A new game.");
            return 0;
        }

        //  Errors here are mostly a press that got lost.
        for (uint32_t c = 1;; c++){
            try{
                if (!is_in_the_field()){
                    if (!m_player.menus().has_save()){
                        throw StoryError(
                            "There is no saved game in this cartridge. Choose a new game, or the cartridge with your save.", m_player.look()
                        );
                    }
                    m_player.menus().continue_game();
                }
                m_player.calm_down();
                m_trainer = memory().player().value_or(PlayerState()).trainer_id;
                break;
            }catch (const MenuError& error){
                start_again(c, error.what(), error.state());
            }catch (const BattleError& error){
                start_again(c, error.what(), error.state());
            }catch (const StepError& error){
                start_again(c, error.what(), error.state());
            }
        }

        size_t index = 0;
        bool at_its_start = true;
        if (!m_settings.start_at.empty()){
            const int wanted = m_story.index_of(m_settings.start_at);
            if (wanted < 0){
                throw StoryError("The story file has no checkpoint " + m_settings.start_at + " to start at.", "");
            }
            index = (size_t)wanted;
            at_its_start = m_player.stands_on(m_story.checkpoints[index].start);
        }else{
            const StoryPosition position = find_position(memory(), m_story, m_settings);
            m_host.log(position.text);
            if (!position.done){
                throw StoryError(position.text, m_player.look());
            }
            index = *position.done;
            at_its_start = position.at_its_end;
        }
        if (index < m_story.checkpoints.size()){
            if (!at_its_start){
                walk_to_start(m_story.checkpoints[index]);
            }
            //  What a failure goes back to.
            m_host.log("Goes on with checkpoint " + m_story.checkpoints[index].id + ": " + m_story.checkpoints[index].title + ".");
            keep(index);
        }
        return index;
    }

    bool is_in_the_field() const{
        if (!memory().ready()){
            return false;
        }
        const SceneInfo scene = memory().scene();
        return scene.scene == Scene::BATTLE || (scene.below == Scene::FIELD && memory().field());
    }

    void start_again(uint32_t tries, const std::string& problem, const std::string& state){
        if (tries >= std::max<uint32_t>(m_settings.tries, 1)){
            throw StoryError("The saved game can't be started. " + problem, state);
        }
        m_host.failed(problem, state);
        m_console.reset();
    }

    void walk_to_start(const StoryCheckpoint& checkpoint){
        const StorySpot& spot = checkpoint.start;
        const std::string place = m_story.map_name(spot.map) + " at (" + std::to_string(spot.x) + ", " + std::to_string(spot.z) + ")";
        m_host.log("Walks to " + place + ", where checkpoint " + checkpoint.id + " starts.");
        std::string problem;
        std::string state;
        try{
            m_player.begin((size_t)m_story.index_of(checkpoint.id));
            m_player.go_to(spot);
            return;
        }catch (const StepError& error){
            problem = error.what();
            state = error.state();
        }catch (const MenuError& error){
            problem = error.what();
            state = error.state();
        }catch (const BattleError& error){
            problem = error.what();
            state = error.state();
        }
        throw StoryError(
            "Auto Story knows how far the story is, but not the way from here. Walk to " + place +
            " (checkpoint " + checkpoint.id + ", " + checkpoint.title + "), save there and start again. " + problem,
            state
        );
    }


    //
    //  Keeping and going back
    //

    //  Saves in the game, and keeps the DS as it is.
    void keep(size_t index){
        if (!m_settings.new_game.with_another_save || !m_settings.start_new_game){
            m_player.menus().save();
            m_progress.saves++;
            m_saved_at = index;
        }
        const std::vector<uint8_t> state = m_console.save_state();
        if (!state.empty()){
            m_host.keep_state(name_of_state(index), state);
            m_states[index] = state;
        }

        //  Of the older ones only the one before the last training is of use.
        size_t training = m_story.checkpoints.size();
        for (size_t c = index; c > 0 && training == m_story.checkpoints.size(); c--){
            if (has_training(m_story.checkpoints[c - 1])){
                training = c - 1;
            }
        }
        for (auto iter = m_states.begin(); iter != m_states.end();){
            if (iter->first == index || iter->first == training){
                ++iter;
                continue;
            }
            m_host.keep_state(name_of_state(iter->first), {});
            iter = m_states.erase(iter);
        }
    }

    static bool has_training(const StoryCheckpoint& checkpoint){
        return std::any_of(checkpoint.steps.begin(), checkpoint.steps.end(), [](const StoryStep& step){
            return step.kind == StepKind::TRAIN;
        });
    }

    bool load(const std::vector<uint8_t>& state){
        if (state.empty() || !m_console.load_state(state)){
            return false;
        }
        m_console.frame();
        //  A state that the disk still had from another game is worth nothing.
        const std::optional<PlayerState> player = memory().player();
        return memory().ready() && player && (!m_trainer || player->trainer_id == *m_trainer);
    }

    //  Back to where this checkpoint starts. False: there is no way.
    bool go_back(size_t index){
        m_progress.resets++;
        const auto known = m_states.find(index);
        if (load(known != m_states.end() ? known->second : m_host.kept_state(name_of_state(index)))){
            return true;
        }
        if (m_saved_at && *m_saved_at == index){
            m_console.reset();
            m_player.menus().continue_game();
            return true;
        }
        if (index == 0 && m_settings.start_new_game){
            m_console.reset();
            return true;
        }
        return false;
    }

    //  The same pictures give the same luck. So some others.
    void change_luck(uint32_t tries){
        m_random.seed((uint32_t)m_console.frames() * 31 + tries * 7919 + 17);
        const uint32_t pictures = 20 + (uint32_t)(m_random() % 400);
        for (uint32_t c = 0; c < pictures; c++){
            m_console.frame();
        }
    }


    //
    //  Checkpoints
    //

    //  In the middle of a checkpoint: after a nurse.
    struct Rest{
        size_t step = 0;
        bool in_training = false;
        std::vector<uint8_t> state;
        uint32_t used = 0;
    };

    //  Returns the next one to play, which is an earlier one when more training
    //  is needed.
    size_t play_checkpoint(size_t index){
        const StoryCheckpoint& checkpoint = m_story.checkpoints[index];
        m_progress.checkpoint = checkpoint.id;
        m_progress.title = checkpoint.title;
        m_progress.checkpoint_index = index;
        m_progress.step_count = checkpoint.steps.size();
        m_host.log("Checkpoint " + checkpoint.id + ": " + checkpoint.title + ".");

        const uint64_t started = m_console.frames();
        std::map<std::string, uint32_t> losses;
        std::string wrong_before;
        uint32_t failures = 0;
        m_rest = Rest();
        size_t farthest = 0;
        size_t first = 0;
        bool in_training = false;
        while (true){
            std::string problem;
            std::string state;
            std::string opponent;
            bool wrong = false;
            m_player.be_careful(m_lost_at.contains(index));
            try{
                play_steps(index, first, in_training);
                check(checkpoint, wrong_before);
                keep(index + 1);
                m_host.log("Checkpoint " + checkpoint.id + " is done after " + time_text(m_console.frames() - started) + ".");
                return index + 1;
            }catch (const StoryIsOver&){
                m_host.log("Checkpoint " + checkpoint.id + " is done after " + time_text(m_console.frames() - started) + ".");
                return m_story.checkpoints.size();
            }catch (const LostBattle& error){
                problem = error.what();
                state = error.state();
                opponent = error.opponent();
                m_lost_at.insert(index);
            }catch (const WrongState& error){
                problem = error.what();
                state = error.state();
                wrong = true;
                wrong_before = problem;
            }catch (const StepError& error){
                problem = error.what();
                state = error.state();
            }catch (const MenuError& error){
                problem = error.what();
                state = error.state() + "\n" + m_player.look();
            }catch (const BattleError& error){
                problem = error.what();
                state = error.state() + "\n" + m_player.look();
            }

            //  A try that got further than all before it starts the count anew.
            if (m_rest.step > farthest){
                farthest = m_rest.step;
                failures = 0;
            }
            failures++;
            m_host.log(
                "Checkpoint " + checkpoint.id + ", step " + std::to_string(m_progress.step_index + 1) + " (" + m_progress.step + ") went wrong: " + problem
            );
            m_host.failed(problem, state);

            size_t from = index;
            bool has_trained = false;
            if (!opponent.empty() && ++losses[opponent] % LOSSES_UNTIL_TRAINING == 0){
                from = get_stronger(index, has_trained);
                if (from != index){
                    return from;
                }
            }
            //  Luck decides about a battle, and there may be no training for it.
            const uint32_t most = std::max<uint32_t>(m_settings.tries, 1) * (opponent.empty() ? 1 : 2);
            if (failures >= most && !has_trained){
                give_up(checkpoint, problem, state, !opponent.empty(), failures);
            }

            first = 0;
            in_training = false;
            if (has_trained){
                failures = 0;
                m_rest = Rest();
                continue;
            }
            //  From the last rest twice, and then from the start of the checkpoint.
            if (!wrong && m_rest.used < 2 && load(m_rest.state)){
                m_rest.used++;
                m_progress.resets++;
                first = m_rest.step;
                in_training = m_rest.in_training;
                m_host.log("Goes on from step " + std::to_string(first + 1) + " again (try " + std::to_string(failures + 1) + ").");
            }else{
                m_rest = Rest();
                back_to_start(checkpoint, index, problem, state);
                m_host.log("Starts checkpoint " + checkpoint.id + " again (try " + std::to_string(failures + 1) + ").");
            }
            change_luck(failures);
        }
    }

    void back_to_start(const StoryCheckpoint& checkpoint, size_t index, const std::string& problem, const std::string& state){
        bool is_back = false;
        try{
            is_back = go_back(index);
        }catch (const MenuError& error){
            throw StoryError("The saved game can't be loaded any more. " + std::string(error.what()), error.state());
        }
        if (!is_back){
            throw StoryError(
                "Checkpoint " + checkpoint.id + " went wrong, and there is no way back to its start: " + problem, state
            );
        }
    }

    [[noreturn]] void give_up(const StoryCheckpoint& checkpoint, const std::string& problem, const std::string& state, bool lost, uint32_t tries){
        const StorySpot& end = checkpoint.end;
        std::string text =
            "Checkpoint " + checkpoint.id + " (" + checkpoint.title + ") didn't work out after " + std::to_string(tries) +
            (tries == 1 ? " try." : " tries.") + " The last time it was step " + std::to_string(m_progress.step_index + 1) + ", " +
            m_progress.step + ": " + problem;
        text += lost ?
            " You can set more levels for the training and start again, or win this battle by hand and" :
            " You can start again, or play this part by hand and";
        text +=
            " save at (" + std::to_string(end.x) + ", " + std::to_string(end.z) + ") of " + m_story.map_name(end.map) +
            ", where the next checkpoint starts.";
        throw StoryError(text, state);
    }

    void play_steps(size_t index, size_t first, bool in_training){
        const StoryCheckpoint& checkpoint = m_story.checkpoints[index];
        m_player.begin(index);
        const int more = m_more_levels.contains(index) ? m_more_levels[index] : 0;
        for (size_t c = first; c < checkpoint.steps.size(); c++){
            const StoryStep& step = checkpoint.steps[c];
            m_progress.step_index = c;
            m_progress.step = step.text;
            report();
            const uint64_t started = m_console.frames();
            m_player.play(c, more, in_training && c == first, [&](bool trains){
                const std::vector<uint8_t> state = m_console.save_state();
                if (!state.empty()){
                    m_rest = Rest{trains ? c : c + 1, trains, state, 0};
                }
            });
            m_host.log(
                checkpoint.id + ", " + std::to_string(c + 1) + " of " + std::to_string(checkpoint.steps.size()) + ": " +
                step.text + " (" + time_text(m_console.frames() - started) + ")."
            );
            if (step.kind == StepKind::NEW_GAME){
                m_trainer = memory().player().value_or(PlayerState()).trainer_id;
            }
        }
    }

    //  What the game remembers must be what the story file says.
    void check(const StoryCheckpoint& checkpoint, const std::string& wrong_before){
        const std::vector<std::string> wrong = differences(memory(), checkpoint.change, checkpoint.perhaps);
        if (wrong.empty()){
            return;
        }
        std::string text = "All steps are done, but the game remembers something else than it should:";
        for (size_t c = 0; c < wrong.size() && c < 8; c++){
            text += (c == 0 ? " " : ", ") + wrong[c];
        }
        text += wrong.size() > 8 ? " and " + std::to_string(wrong.size() - 8) + " more." : ".";
        if (m_settings.go_on_with_other_state && text == wrong_before){
            m_host.log(text + " It goes on all the same, as you wanted.");
            return;
        }
        throw WrongState(text, m_player.look());
    }


    //
    //  More levels
    //

    //  Returns the checkpoint to go on with. "has_trained": this one, from its
    //  start, and the fighter is stronger now.
    size_t get_stronger(size_t index, bool& has_trained){
        const StoryCheckpoint& checkpoint = m_story.checkpoints[index];
        if (++m_trainings[index] > MOST_TRAININGS){
            return index;
        }

        //  A training of this checkpoint comes again anyway.
        for (size_t c = 0; c < checkpoint.steps.size() && c < m_progress.step_index; c++){
            if (checkpoint.steps[c].kind == StepKind::TRAIN){
                m_more_levels[index] += LEVELS_MORE;
                m_rest = Rest();
                m_host.log("The same battle was lost twice. This time the training goes on for " + std::to_string(m_more_levels[index]) + " levels more.");
                return index;
            }
        }

        //  Else in the grass of the last one that is near to this nurse, unless the
        //  wild Pokemon there bring nothing any more.
        for (size_t c = index; c > 0; c--){
            const StoryCheckpoint& earlier = m_story.checkpoints[c - 1];
            for (size_t s = earlier.steps.size(); s > 0; s--){
                const StoryStep& step = earlier.steps[s - 1];
                if (step.kind != StepKind::TRAIN || !passes(step, checkpoint.start) || step.level + TOO_WEAK < m_progress.level){
                    continue;
                }
                try{
                    if (!go_back(index)){
                        return index;
                    }
                    m_host.log("The same battle was lost twice. First a training of " + std::to_string(LEVELS_MORE) + " levels more.");
                    m_player.begin(index);
                    if (m_player.train_again(step, checkpoint.start, LEVELS_MORE)){
                        keep(index);
                        has_trained = true;
                        return index;
                    }
                }catch (const StepError& error){
                    detail(error.what());
                }catch (const MenuError& error){
                    detail(error.what());
                }catch (const BattleError& error){
                    detail(error.what());
                }
                return index;
            }
        }

        //  Else back to before the last one.
        for (size_t c = index; c > 0; c--){
            if (!has_training(m_story.checkpoints[c - 1])){
                continue;
            }
            bool is_back = false;
            try{
                is_back = go_back(c - 1);
            }catch (const MenuError& error){
                detail(error.what());
            }
            if (is_back){
                m_more_levels[c - 1] += LEVELS_MORE;
                m_host.log(
                    "The same battle was lost twice. Back to checkpoint " + m_story.checkpoints[c - 1].id +
                    ", for a training of " + std::to_string(m_more_levels[c - 1]) + " levels more."
                );
                return c - 1;
            }
            break;
        }
        return index;
    }
    void detail(const std::string& problem){
        m_host.log("The training didn't work out: " + problem);
    }
    //  The way from the nurse to its grass leads past here.
    static bool passes(const StoryStep& step, const StorySpot& spot){
        PathCursor cursor{step.to, WorldSide::FLOOR};
        for (const PathEntry& entry : step.heal){
            advance(cursor, entry);
        }
        for (const Leg& leg : legs_of(step.back, cursor.spot)){
            if (leg.from == spot){
                return true;
            }
        }
        return false;
    }

private:
    DsConsole& m_console;
    const StoryFile& m_story;
    const StorySettings& m_settings;
    StoryHost& m_host;
    StoryProgress m_progress;
    StepPlayer m_player;

    std::optional<uint32_t> m_trainer;          //  the number of the player whose game it is
    std::map<size_t, std::vector<uint8_t>> m_states;    //  by the checkpoint that they start
    std::optional<size_t> m_saved_at;           //  the same for the save in the cartridge
    Rest m_rest;
    std::map<size_t, int> m_more_levels;
    std::set<size_t> m_lost_at;                 //  checkpoints with a battle that was lost
    std::map<size_t, uint32_t> m_trainings;
    std::minstd_rand m_random;
};


//
//  Where in the story
//

//  Whether the party is as far as this checkpoint leaves it. Two of them can
//  look the same to the game when all that happens between them is training.
bool party_fits(const std::vector<Pokemon>& party, const StoryCheckpoint& checkpoint, uint16_t starter){
    int level = 0;
    for (const StoryStep& step : checkpoint.steps){
        level = step.kind == StepKind::TRAIN ? std::max(level, step.level) : level;
    }
    const int slot = fighter_slot(party, starter);
    if (slot >= 0 && party[(size_t)slot].level < level){
        return false;
    }
    if (party.size() < checkpoint.party.size()){
        return false;
    }
    for (const StoryMember& member : checkpoint.party){
        for (uint16_t move : member.taught){
            const bool known = std::any_of(party.begin(), party.end(), [&](const Pokemon& pokemon){
                return std::any_of(pokemon.moves.begin(), pokemon.moves.end(), [&](const MoveSlot& slot_of_move){ return slot_of_move.id == move; });
            });
            if (!known){
                return false;
            }
        }
    }
    return true;
}

//  A checkpoint that only trains and shops leaves no mark in the game but the
//  levels and the bag, and HeartGold's fighter can have the levels before. Half
//  of it will do: some was used. What there is no money for isn't missed.
bool has_shopped(const Bag& bag, uint32_t money, const StoryCheckpoint& checkpoint){
    const StoryState& change = checkpoint.change;
    if (!change.vars.empty() || !change.flags.empty() || !change.beaten.empty()){
        return true;
    }
    for (const StoryStep& step : checkpoint.steps){
        if (step.kind != StepKind::BUY){
            continue;
        }
        for (const StoryPurchase& purchase : step.list){
            if (bag.count(purchase.item.item) * 2 < purchase.item.count && money >= purchase.price){
                return false;
            }
        }
    }
    return true;
}

//  A checkpoint mostly ends in front of a Pokemon Center, and the player may
//  have saved inside.
bool ends_near(const StoryCheckpoint& checkpoint, uint16_t map){
    for (size_t c = checkpoint.steps.size(), count = 0; c > 0 && count < 3; c--, count++){
        if (checkpoint.steps[c - 1].from.map == map || checkpoint.steps[c - 1].to.map == map){
            return true;
        }
    }
    return false;
}

//  A variable that already has the value that only the next checkpoint gives
//  it: the player is in the middle of that one.
bool has_begun(const GameMemory& memory, const StoryCheckpoint& next, const StoryState& now){
    for (const auto& [id, value] : next.change.vars){
        const auto before = now.vars.find(id);
        const uint16_t old_value = before == now.vars.end() ? (uint16_t)0 : before->second;
        if (value != old_value && memory.var(id).value_or(0) == value){
            return true;
        }
    }
    return false;
}


}



const char* to_string(StoryEnd end){
    switch (end){
    case StoryEnd::HALL_OF_FAME:    return "in the Hall of Fame";
    case StoryEnd::STOPPED_AFTER:   return "stopped after the checkpoint";
    case StoryEnd::LEFT_OPEN_SHINY: return "a shiny Pokemon is left to the player";
    }
    return "?";
}

StoryError::StoryError(const std::string& problem, std::string state)
    : std::runtime_error(problem)
    , m_state(std::move(state))
{}


StoryPosition find_position(const GameMemory& memory, const StoryFile& story, const StorySettings& settings){
    StoryPosition ret;
    const std::optional<PlayerState> player = memory.player();
    if (!memory.ready() || !player){
        ret.text = "No game runs yet.";
        return ret;
    }
    const std::vector<Pokemon> party = memory.party().value_or(std::vector<Pokemon>());
    const Bag bag = memory.bag().value_or(Bag());
    if (player->starter != 0 && !same_line(player->starter, settings.starter)){
        ret.text =
            std::string("This game was started with ") + species_name(player->starter) + ", and the story is set to " +
            species_name(settings.starter) + ". Choose the right starter.";
        return ret;
    }

    struct Candidate{
        size_t index;
        bool at_its_end;
        bool is_near;
        bool party;
    };
    std::vector<Candidate> fits;
    size_t closest = 0;
    std::vector<std::string> least;
    bool has_least = false;
    for (size_t c = 0; c < story.checkpoints.size(); c++){
        const StoryCheckpoint& checkpoint = story.checkpoints[c];
        std::set<uint16_t> perhaps;
        for (size_t p = 0; p <= c; p++){
            perhaps.insert(story.checkpoints[p].perhaps.begin(), story.checkpoints[p].perhaps.end());
        }
        std::vector<std::string> wrong = differences(memory, checkpoint.state, perhaps);
        if (wrong.empty()){
            if (c + 1 < story.checkpoints.size() && has_begun(memory, story.checkpoints[c + 1], checkpoint.state)){
                wrong.emplace_back("a part of checkpoint " + story.checkpoints[c + 1].id + " (" + story.checkpoints[c + 1].title + ") is done already");
            }else{
                const StorySpot& end = checkpoint.end;
                const bool same_map = end.map == player->place.map;
                fits.emplace_back(Candidate{
                    c, same_map && end.x == player->place.x && end.z == player->place.z,
                    same_map || ends_near(checkpoint, player->place.map),
                    party_fits(party, checkpoint, settings.starter) && has_shopped(bag, player->money, checkpoint)
                });
            }
        }
        //  Of two that are as close the later one.
        if (!has_least || wrong.size() <= least.size()){
            closest = c;
            least = std::move(wrong);
            has_least = true;
        }
    }

    const Candidate* best = nullptr;
    const auto rank = [](const Candidate& candidate){
        return (candidate.at_its_end ? 4 : 0) + (candidate.is_near ? 2 : 0) + (candidate.party ? 1 : 0);
    };
    for (const Candidate& candidate : fits){
        //  Where the party isn't as far, the earlier one: a training that comes
        //  again does no harm.
        if (best == nullptr || rank(candidate) > rank(*best) || (rank(candidate) == rank(*best) && candidate.party)){
            best = &candidate;
        }
    }
    if (best == nullptr){
        const StoryCheckpoint& checkpoint = story.checkpoints[closest];
        ret.text = "Auto Story can't tell how far this game is. Checkpoint " + checkpoint.id + " (" + checkpoint.title + ") comes closest, but ";
        for (size_t c = 0; c < least.size() && c < 6; c++){
            ret.text += (c == 0 ? "" : ", ") + least[c];
        }
        ret.text += least.size() > 6 ? " and " + std::to_string(least.size() - 6) + " more." : ".";
        ret.text +=
            " Play by hand until the end of that part, save at (" + std::to_string(checkpoint.end.x) + ", " + std::to_string(checkpoint.end.z) +
            ") of " + story.map_name(checkpoint.end.map) + " and start again.";
        return ret;
    }
    const StoryCheckpoint& checkpoint = story.checkpoints[best->index];
    ret.done = best->index + 1;
    ret.at_its_end = best->at_its_end;
    ret.text = "This game is after checkpoint " + checkpoint.id + " (" + checkpoint.title + ")";
    ret.text += best->at_its_end ? "." : ", and the player isn't where it ended.";
    return ret;
}


StoryEnd play_story(DsConsole& console, const StoryFile& story, const StorySettings& settings, StoryHost& host){
    const BattleRules rules(battle_game(story.game));
    return Runner(console, story, settings, host).run();
}


}
}
}

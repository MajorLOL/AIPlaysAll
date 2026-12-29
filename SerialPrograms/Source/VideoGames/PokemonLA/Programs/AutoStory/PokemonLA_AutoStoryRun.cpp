/*  Pokemon Legends: Arceus - AutoStory, from step to step
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include "PokemonLA_AutoStoryRun.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLA{

using AutoStoryData::Segment;
using AutoStoryData::Step;
using AutoStoryData::StepType;


bool is_preparation(StepType type){
    switch (type){
    case StepType::TRAIN:
    case StepType::BALLS:
    case StepType::REST:
    case StepType::SAVE:
        return true;
    default:
        return false;
    }
}


namespace{

//  So many times the same words on the map, whatever was done: stuck.
constexpr int SAME_WORDS = 5;
//  So many times back to an earlier step: it goes round in circles.
constexpr int WAYS_BACK = 6;
constexpr int RESEARCH_ROUNDS = 80;

class Player{
public:
    Player(StoryGame& game, StoryPlace& place, const StoryRules& rules, const StoryEvents& events)
        : m_game(game)
        , m_place(place)
        , m_rules(rules)
        , m_events(events)
        , m_segments(AutoStoryData::all_segments())
    {
        //  What was trained for before this place: after a battle that is lost,
        //  the training goes on there.
        for (StoryPlace at; at < m_place && at.segment < m_segments.size();){
            if (at.step >= m_segments[at.segment].steps.size()){
                at = StoryPlace{at.segment + 1, 0};
                continue;
            }
            const Step& step = step_at(at);
            if (step.type == StepType::TRAIN){
                m_training = step;
                m_level = step.number + m_rules.extra_levels;
            }
            at.step++;
        }
    }

    void play(){
        while (m_place.segment < m_segments.size() && m_place.segment <= m_rules.last_segment){
            const Segment& segment = m_segments[m_place.segment];
            if (m_place.step >= segment.steps.size()){
                if (m_events.segment_done){
                    m_events.segment_done(m_place.segment);
                }
                m_place = StoryPlace{m_place.segment + 1, 0};
                continue;
            }
            const Step& step = segment.steps[m_place.step];
            if (m_events.step){
                m_events.step(m_place);
            }
            if (is_preparation(step.type)){
                prepare(step);
                m_place.step++;
            }else{
                story(step);
            }
        }
    }

private:
    const Step& step_at(const StoryPlace& place) const{
        return m_segments[place.segment].steps[place.step];
    }

    //  Not "again and again": the game says no more than that.
    void insist(const Step& step, const std::function<StoryEnd()>& action){
        for (int tries = 0;; tries++){
            switch (action()){
            case StoryEnd::DONE:
                return;
            case StoryEnd::LOST:
                lost(step);
                break;
            case StoryEnd::AGAIN:
                if (tries >= 3){
                    m_game.fail(std::string("This does not work: ") + step.label, false);
                }
                break;
            }
        }
    }

    void prepare(const Step& step){
        switch (step.type){
        case StepType::TRAIN:
            m_level = std::max(m_level, step.number + m_rules.extra_levels);
            m_training = step;
            insist(step, [&]{ return m_game.train(step, m_level); });
            break;
        case StepType::BALLS:
            insist(step, [&]{ return m_game.balls(step); });
            break;
        case StepType::REST:
            insist(step, [&]{ return m_game.rest(step); });
            break;
        case StepType::SAVE:
            save(StoryPlace{m_place.segment, m_place.step + 1});
            break;
        default:
            break;
        }
    }

    void save(StoryPlace next){
        if (next.step >= m_segments[next.segment].steps.size()){
            next = StoryPlace{next.segment + 1, 0};
        }
        m_game.save();
        if (m_events.saved){
            m_events.saved(next);
        }
    }

    //  After a battle that was lost: a few levels more, and try again.
    void lost(const Step& step){
        m_losses++;
        if (m_losses > m_rules.losses){
            m_game.fail(std::string("Lost too often: ") + step.label, true);
        }
        m_game.log("Lost (" + std::to_string(m_losses) + "): " + step.label);
        if (m_training.type != StepType::TRAIN){
            return;     //  Before the first training there is nothing to train on.
        }
        m_level = std::min(m_level + 2, 100);
        for (int tries = 0; tries < 3; tries++){
            if (m_game.train(m_training, m_level) == StoryEnd::DONE){
                return;
            }
        }
    }

    //  Nothing of the story comes after it in its segment.
    bool at_the_end(StoryPlace place) const{
        const std::vector<Step>& steps = m_segments[place.segment].steps;
        return std::all_of(steps.begin() + (ptrdiff_t)place.step, steps.end(), [](const Step& step){
            return is_preparation(step.type);
        });
    }

    //  On to where the game says the story is. What gets the player ready is not
    //  passed over within a segment, and neither is that at the end of the one
    //  before it: the save, and a training for what comes next.
    void go_to(const StoryPlace& target){
        if (target < m_place){
            m_ways_back++;
            if (m_ways_back > WAYS_BACK){
                m_game.fail(std::string("The story goes round in circles at: ") + step_at(target).label, false);
            }
            m_game.log(std::string("The game is not that far yet, back to: ") + step_at(target).label);
            m_place = target;
            fresh();
            return;
        }
        StoryPlace next = m_place;
        next.step++;
        if (target.segment > m_place.segment + 1){
            m_game.log("The game is further on: " + std::string(m_segments[target.segment].id) + ".");
            next = StoryPlace{target.segment, 0};
        }
        while (next < target){
            if (next.step >= m_segments[next.segment].steps.size()){
                break;      //  This segment is done.
            }
            if (is_preparation(step_at(next).type) && (next.segment == target.segment || at_the_end(next))){
                break;
            }
            next.step++;
        }
        m_place = next;
        fresh();
    }

    void next_step(){
        m_place.step++;
        fresh();
    }
    void fresh(){
        m_same = 0;
        m_changes = 0;
        m_rounds = 0;
        m_known = false;
        m_done = false;
        m_words.clear();
        m_unknown_mission = 0;
    }

    void story(const Step& step){
        const StorySight sight = m_game.look();
        const std::string words = sight.title + "\n" + sight.objective;
        if (AutoStoryData::mission_of(sight.title) == 0){
            //  Nothing to read: a scene that was not over, or a request that is
            //  followed in the place of the mission.
            m_unknown_mission++;
            m_game.log("The map shows no mission of the story: \"" + sight.title + "\".");
            if (m_unknown_mission >= 4){
                m_game.fail(
                    "The map shows no mission of the story (\"" + sight.title + "\"). When a request is followed there: open the "
                    "map, press Y, and choose the mission that is under way.", false
                );
            }
        }else{
            m_unknown_mission = 0;
            const AutoStoryData::Position found = AutoStoryData::find_position(
                AutoStoryData::Position{m_place.segment, m_place.step, false}, sight.title, sight.objective
            );
            const StoryPlace target{found.segment, found.step};
            if (found.sure && !(target == m_place)){
                go_to(target);
                return;
            }
            m_known = found.sure;
        }

        if (words == m_words){
            m_same++;
            if (m_same >= SAME_WORDS && step.type != StepType::RANK){
                m_game.fail(
                    std::string("The story does not go on at: ") + step.label + " (the map says \"" + sight.objective + "\").", false
                );
            }
        }else{
            if (!m_words.empty()){
                m_changes++;
            }
            m_same = 0;
            m_words = words;
        }
        //  The game says other things now than what this step is known by, as often
        //  as it should: the next one.
        if (!m_known && m_changes > 0 && m_changes >= std::max(step.number, 1) && step.type == StepType::FOLLOW){
            next_step();
            return;
        }
        //  What is there to do once was done, and the game goes on about something
        //  else.
        if (!m_known && m_changes > 0 && m_done){
            next_step();
            return;
        }

        StoryEnd end = StoryEnd::DONE;
        bool once = false;
        switch (step.type){
        case StepType::FOLLOW:
            end = m_game.follow(step);
            break;
        case StepType::STARTER:
            end = m_game.choose_starter(step);
            once = true;
            break;
        case StepType::CATCH:
            end = m_game.catch_pokemon(step);
            once = true;
            break;
        case StepType::NOBLE:
            end = m_game.noble(step);
            once = true;
            break;
        case StepType::SPECIAL:
            end = m_game.special(step);
            once = true;
            break;
        case StepType::TRAVEL:
        case StepType::WALK:
            end = m_game.travel(step);
            if (end == StoryEnd::DONE){
                next_step();
                return;
            }
            break;
        case StepType::RANK:
            research(step);
            return;
        default:
            break;
        }
        if (end == StoryEnd::LOST){
            lost(step);
            m_words.clear();
            return;
        }
        //  One thing to do, and it is done. When the map still says so, it is not:
        //  that is seen before the next step.
        if (once && end == StoryEnd::DONE){
            if (m_known){
                m_done = true;
            }else{
                next_step();
            }
        }
    }

    void research(const Step& step){
        if (!m_known && m_changes > 0){
            next_step();
            return;
        }
        m_rounds++;
        if (m_rounds > RESEARCH_ROUNDS){
            m_game.fail("No new star after " + std::to_string(RESEARCH_ROUNDS) + " rounds of research.", false);
        }
        bool ready = false;
        const StoryEnd end = m_game.research(step, ready);
        if (end == StoryEnd::LOST){
            lost(step);
            return;
        }
        if (ready){
            //  Captain Cyllene gives the star: the mark leads to her.
            if (m_game.follow(step) == StoryEnd::LOST){
                lost(step);
            }
            m_stars_asked++;
            const StorySight sight = m_game.look();
            if (sight.title + "\n" + sight.objective != m_words || m_stars_asked >= 3){
                m_stars_asked = 0;
                next_step();
            }
        }else if (m_rounds % 5 == 0){
            save(m_place);
        }
    }

private:
    StoryGame& m_game;
    StoryPlace& m_place;
    const StoryRules m_rules;
    const StoryEvents& m_events;
    const std::vector<Segment>& m_segments;

    int m_level = 0;
    Step m_training{StepType::SAVE, "", "", "", 0, ""};
    int m_losses = 0;
    int m_ways_back = 0;

    //  Of the step that is under way.
    std::string m_words;
    bool m_known = false;
    bool m_done = false;
    int m_same = 0;
    int m_changes = 0;
    int m_rounds = 0;
    int m_stars_asked = 0;
    int m_unknown_mission = 0;
};

}


void play_story(StoryGame& game, StoryPlace& place, const StoryRules& rules, const StoryEvents& events){
    Player(game, place, rules, events).play();
}


}
}
}

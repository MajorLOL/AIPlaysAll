/*  PokemonSwSh AutoStory: training for the battles ahead
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <format>
#include <iterator>
#include <numbers>
#include "PokemonSwSh_AutoStoryMenus.h"
#include "PokemonSwSh_AutoStoryTraining.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;
using Pokemon::StoryFailure;


//
//  The first of the party
//

namespace{

struct StoryLead{
    std::optional<size_t> level = std::nullopt;
    //  0 to 1. Negative: not read.
    double hp = -1;
};

//  From the overworld to the list of the party, and back.
StoryResult look_at_lead(SwShStoryBackend& backend, StoryLead& lead){
    lead = StoryLead();
    if (StoryResult failure = go_to_story_menu_tile(backend, X_MENU_POKEMON)){
        return failure;
    }
    backend.tap(BUTTON_A, 1400ms);
    //  The same twice: the list slides in.
    std::optional<size_t> before;
    backend.wait_for(4s, [&]{
        const std::optional<size_t> now = backend.read_lead_level();
        if (now && now == before){
            lead.level = now;
        }
        before = now;
        return lead.level.has_value();
    });
    lead.hp = backend.read_battle().party_hp[0];

    for (size_t presses = 0; !backend.read_screen().main_menu; presses++){
        if (presses >= 6){
            return StoryFailure{.code = "party_not_closed", .detail = "B did not go back from the party to the menu"};
        }
        backend.tap(BUTTON_B, 700ms);
        backend.wait_for_screen(700ms, [](const StoryScreen& screen){ return screen.main_menu; });
    }
    return close_story_menu(backend);
}

}   //  namespace

std::optional<size_t> look_at_story_lead_level(SwShStoryBackend& backend){
    StoryLead lead;
    return look_at_lead(backend, lead) ? std::nullopt : lead.level;
}

StoryResult skip_if_story_level(SwShStoryBackend& backend, size_t level, const std::string& to){
    StoryLead lead;
    if (StoryResult failure = look_at_lead(backend, lead)){
        return failure;
    }
    if (lead.level.value_or(0) < level){
        return std::nullopt;
    }
    return StoryFailure{
        .code = "level_is_there",
        .detail = std::format("the first Pokemon is at level {} already", *lead.level),
        .resume_at_action = to,
    };
}

StoryResult skip_if_story_hp_full(SwShStoryBackend& backend, const std::string& to){
    constexpr double FULL = 0.95;
    StoryLead lead;
    if (StoryResult failure = look_at_lead(backend, lead)){
        return failure;
    }
    if (lead.hp < FULL){
        return std::nullopt;
    }
    return StoryFailure{.code = "hp_is_full", .detail = "the first Pokemon has all its HP", .resume_at_action = to};
}


//
//  Training
//

namespace{

//  A look takes about as long as walking to the next battle.
constexpr size_t BATTLES_BETWEEN_LOOKS = 3;
//  Of the first one, to go on with. Hail takes some in every battle too.
constexpr double LEAST_HP = 0.35;
//  Levels between two looks at most. More: a digit was misread.
constexpr size_t MOST_LEVELS = 5;
//  Of one second each, before the grass is looked for elsewhere.
constexpr size_t LEGS_FOR_A_BATTLE = 18;

//  Where to walk to and fro next when no wild Pokemon comes: nobody measured where
//  the grass is. In steps, from the place that "enter" leads to, in its direction
//  and to the right of that.
struct GrassSpot{
    double ahead;
    double right;
};
constexpr GrassSpot SPOTS[] = {{0, 0}, {1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {2, 0}, {-1, 0}};
constexpr double SPOT_STEP_MS = 2500;

class StoryGrassSearch{
public:
    StoryGrassSearch(const StoryGrass& grass)
        : m_grass(grass)
    {
        m_grass.battles = 1;
        m_grass.max_legs = LEGS_FOR_A_BATTLE;
    }
    StoryResult next_battle(SwShStoryBackend& backend){
        while (true){
            StoryResult failure = battle_in_grass(backend, m_grass, &m_place);
            if (!failure || failure->code != "no_battle" || m_spot + 1 >= std::size(SPOTS)){
                return failure;
            }
            m_spot++;
            backend.log_detail(std::format("Training: no wild Pokemon here. Trying place {} of {}.", m_spot + 1, std::size(SPOTS)));
            move_on(SPOTS[m_spot - 1], SPOTS[m_spot]);
        }
    }

private:
    void move_on(const GrassSpot& from, const GrassSpot& to){
        const double radians = m_grass.enter.degrees * std::numbers::pi / 180;
        const double ahead = (to.ahead - from.ahead) * SPOT_STEP_MS;
        const double right = (to.right - from.right) * SPOT_STEP_MS;
        m_place.east -= std::sin(radians) * ahead + std::cos(radians) * right;
        m_place.north -= std::cos(radians) * ahead - std::sin(radians) * right;
        //  The sweep alone may not lead there.
        for (const double degrees : {0., 90., 180., 270.}){
            if (std::find(m_grass.sweep.begin(), m_grass.sweep.end(), degrees) == m_grass.sweep.end()){
                m_grass.sweep.push_back(degrees);
            }
        }
    }

private:
    StoryGrass m_grass;
    StoryGrassPlace m_place;
    size_t m_spot = 0;
};

}   //  namespace

StoryResult train_in_story_grass(SwShStoryBackend& backend, const StoryTraining& training){
    StoryLead lead;
    if (StoryResult failure = look_at_lead(backend, lead)){
        return failure;
    }
    std::optional<size_t> level = lead.level;
    if (!level){
        backend.log(std::format("Training: the level cannot be read. {} battles then.", training.max_battles));
    }else if (*level >= training.level){
        backend.log(std::format("Training: the first one is at level {} already.", *level));
        return std::nullopt;
    }else{
        backend.log(std::format("Training: from level {} to {}, at most {} battles.", *level, training.level, training.max_battles));
    }

    StoryGrassSearch grass(training.grass);
    //  The last one that did not fit.
    std::optional<size_t> doubted;
    const char* why = "that was the last battle";
    size_t won = 0;
    while (won < training.max_battles){
        backend.move_refused = false;
        if (StoryResult failure = grass.next_battle(backend)){
            //  What was won so far is worth a save.
            if (failure->code != "no_battle" || won == 0){
                //  Maybe there is grass at another place of the taxi.
                backend.last_taxi_bad = failure->code == "no_battle";
                return failure;
            }
            why = "no more wild Pokemon come";
            break;
        }
        won++;
        if (backend.move_refused){
            why = "a move has no PP left";
            break;
        }
        if (won % BATTLES_BETWEEN_LOOKS != 0 || won == training.max_battles){
            continue;
        }
        if (StoryResult failure = look_at_lead(backend, lead)){
            return failure;
        }
        const auto follows = [&](const std::optional<size_t>& earlier){
            return earlier && *lead.level >= *earlier && *lead.level <= *earlier + MOST_LEVELS;
        };
        if (lead.level && level && !follows(level) && !follows(doubted)){
            backend.log_detail(std::format("Training: level {} after {} is not right.", *lead.level, *level));
            doubted = lead.level;
        }else if (lead.level){
            //  Two looks that fit each other are right, and the one before them was not.
            level = lead.level;
            doubted.reset();
        }
        if (level && *level >= training.level){
            why = "the level is reached";
            break;
        }
        if (lead.hp >= 0 && lead.hp < LEAST_HP){
            why = "the first one has little HP left";
            break;
        }
    }
    backend.log(std::format(
        "Training: {} battles won, {}: {}.", won, level ? std::format("level {}", *level) : "level not read", why
    ));
    return std::nullopt;
}



}
}
}

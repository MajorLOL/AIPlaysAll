/*  Pokemon FRLG Autostory Shown
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll/AIPlaysAll_StoryProgress.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStory.h"
#include "PokemonFRLG_AutoStory.h"
#include "PokemonFRLG_AutoStoryShown.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


std::string step_for_viewers(const StoryStep& step){
    const std::string label = step.label == nullptr ? std::string() : std::string(step.label);
    const bool readable = label.find(' ') != std::string::npos && label.find('_') == std::string::npos;
    switch (step.type){
    case StepType::WALK:
    case StepType::WAIT:
    case StepType::OSCILLATE:
        return "On the way";
    case StepType::SAVE:
        return "Saving the game";
    case StepType::HEAL:
        return "Healing at the Pokemon Center";
    case StepType::BATTLE:
    case StepType::SCRIPTED_BATTLE:
        return readable ? "Battle: " + label : "Battle";
    case StepType::GRIND:
        return "Training";
    case StepType::CATCH:
        return "Catching Pokemon";
    case StepType::PUSH:
        return "Pushing a boulder";
    case StepType::TALK:
    case StepType::TALK_YES:
    case StepType::TALK_NO:
        if (label.rfind("Pick up item", 0) == 0){
            return "Picking up an item";
        }
        return readable ? label : "Talking";
    case StepType::CUTSCENE:
        return readable ? label : "Cutscene";
    default:
        return readable ? label : "";
    }
}


size_t StoryBadges::before(size_t segment) const{
    size_t had = 0;
    while (had < segments.size() && segments[had] < segment){
        had++;
    }
    return had;
}

StoryBadges story_badges(const StoryScript& script){
    StoryBadges ret;
    for (size_t c = 0; c < script.segment_count; c++){
        const std::string badge = AIPlaysAll::badge_of_title(script.segments[c].title);
        if (!badge.empty() && std::find(ret.names.begin(), ret.names.end(), badge) == ret.names.end()){
            ret.names.push_back(badge);
            ret.segments.push_back(c);
        }
    }
    return ret;
}

std::string badge_won_in(const StorySegment& segment, const StoryStep& step){
    if (step.type != StepType::CUTSCENE || step.label == nullptr){
        return "";
    }
    const std::string badge = AIPlaysAll::badge_of_title(step.label);
    return badge == AIPlaysAll::badge_of_title(segment.title) ? badge : "";
}


namespace{

class Test_StoryBadges : public UnitTest{
public:
    Test_StoryBadges(std::string game, const StoryScript& script, std::vector<std::string> badges)
        : UnitTest("PokemonFRLG::AutoStory - the badges of " + game)
        , m_script(script)
        , m_badges(std::move(badges))
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const StoryBadges badges = story_badges(m_script);
        if (badges.names != m_badges){
            std::string got;
            for (const std::string& name : badges.names){
                got += name + ", ";
            }
            return "the badges are " + got;
        }
        if (badges.before(0) != 0 || badges.before(m_script.segment_count) != m_badges.size()){
            return "the badges at the start or the end";
        }
        for (size_t c = 0; c < badges.names.size(); c++){
            const size_t part = badges.segments[c];
            const StorySegment& segment = m_script.segments[part];
            if (badges.before(part) != c || badges.before(part + 1) != c + 1){
                return "the badges before and after " + badges.names[c];
            }
            //  The stream shows a badge when the leader hands it over: once.
            size_t won = 0;
            for (size_t s = 0; s < segment.step_count; s++){
                won += badge_won_in(segment, m_script.step(segment, s)) == badges.names[c];
            }
            if (won != 1){
                return std::to_string(won) + " steps win the badge " + badges.names[c];
            }
        }
        for (size_t c = 0; c < m_script.segment_count; c++){
            const StorySegment& segment = m_script.segments[c];
            for (size_t s = 0; s < segment.step_count; s++){
                const std::string shown = step_for_viewers(m_script.step(segment, s));
                if (shown.find('_') != std::string::npos){
                    return std::string("a name of the route's data is shown in ") + segment.id + ": " + shown;
                }
            }
        }
        return true;
    }
private:
    const StoryScript& m_script;
    const std::vector<std::string> m_badges;
};

}   //  namespace

void add_tests_auto_story_shown(UnitTestDatabase& database){
    database.add<Test_StoryBadges>(
        "FireRed", autostory_routes(),
        std::vector<std::string>{"Boulder", "Cascade", "Thunder", "Rainbow", "Soul", "Marsh", "Volcano", "Earth"}
    );
    const std::vector<std::string> hoenn{"Stone", "Knuckle", "Dynamo", "Heat", "Balance"};
    using Game = PokemonRSE::AutoStory::Game;
    using Starter = PokemonRSE::AutoStory::Starter;
    for (Game game : {Game::EMERALD, Game::RUBY, Game::SAPPHIRE}){
        const std::string name = game == Game::EMERALD ? "Emerald" : game == Game::RUBY ? "Ruby" : "Sapphire";
        database.add<Test_StoryBadges>(name + " with Treecko", PokemonRSE::autostory_routes(game, Starter::TREECKO), hoenn);
        database.add<Test_StoryBadges>(name + " with Torchic", PokemonRSE::autostory_routes(game, Starter::TORCHIC), hoenn);
        database.add<Test_StoryBadges>(name + " with Mudkip", PokemonRSE::autostory_routes(game, Starter::MUDKIP), hoenn);
    }
}


}
}
}

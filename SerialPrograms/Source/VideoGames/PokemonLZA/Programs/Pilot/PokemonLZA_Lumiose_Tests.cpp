/*  PokemonLZA - Lumiose City Tests
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  The pilot plays missions of the plan in a made-up game with the real city
 *  (PokemonLZA_PilotLumiose). All of them one after the other take minutes, so
 *  here is one of each kind: SerialPrograms/Tools/LZAStoryGen checks the rest
 *  of the plan.
 *
 */

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "PokemonLZA_LumioseMap.h"
#include "PokemonLZA_Lumiose_Tests.h"
#include "PokemonLZA_PilotLumiose.h"
#include "PokemonLZA_PortalConsole.h"
#include "PokemonLZA_StoryGuide.h"
#include "PokemonLZA_StoryPilot.h"
#include "PokemonLZA_StoryPlan.h"
#include "PokemonLZA_WayWalk.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;


namespace{

PilotHooks hooks_of(PilotLumioseGame& game){
    return PilotHooks{
        .minimap = [&](const ScreenObservation&){ return game.minimap(); },
        .marker = [](const ScreenObservation&){ return std::optional<double>(); },
        .attack = [&]{ return game.attack(); },
        .turn_on_guidance = []{ return Guidance::IS_ON; },
        .fly_to_center = [&](bool){ return game.fly_to_center(); },
        .fly_to_battle_zone = [&]{ return game.fly_to_battle_zone(); },
        .catch_pokemon = [&](bool wild){ return game.catch_pokemon(wild); },
        .ways = {
            .glide = [&](double degrees, Milliseconds duration){ game.glide(degrees, duration); },
            .strike = [&]{ game.strike(); },
        },
        .portals = {
            .make_donuts = [&](const PlanDonuts& donuts){ return game.make_donuts(donuts); },
            .find_distortions = [&](const CityPoint&, const PlanDonuts&){ return std::optional(game.find_distortions()); },
            .in_hyperspace = [&](const ScreenObservation&){ return game.in_hyperspace(); },
            .survey = [&](bool){ return game.survey(); },
            .arena = [&](const PlanDonuts&){ return game.arena(); },
        },
    };
}

struct Chapter{
    int mission;
    //  What there is to it.
    std::string name;
    bool scaffolds = false;
    //  The part to begin with; empty = the first.
    std::string from = "";
    //  Battles lost to the Pokemon to catch there.
    size_t losses = 0;
    bool balls = true;
    size_t false_catches = 0;
    //  The story is over already.
    bool nothing_left = false;
    //  Of the plan of Mega Dimension; its missions are counted from 1.
    bool mega_dimension = false;
    //  The bag has berries for so many donuts.
    size_t berries = 1000;
    //  The arenas are up to so many metres from where the plan has them.
    double arenas_off = 0;
    //  Which of the many ways it may go.
    uint32_t seed = 1;
    //  It is done in so many minutes of the game; 0 = some hours.
    int minutes = 0;
    //  So many arenas look won and are not.
    size_t false_arenas = 0;
    //  The missions that come before or after it in any order are done.
    bool others_done = false;
    //  Ansha makes every special donut, needed or not.
    bool any_donut = false;
    //  The bag has so many others, which stand before the right ones.
    size_t other_donuts = 0;
    bool list_closes = false;
    //  The goal of the survey loses a digit, which makes it an earlier one's.
    bool goal_misread = false;
    //  What it ends with; empty: it gets to the end.
    std::string ends_with = "";
};

class ChapterTest : public UnitTest{
public:
    explicit ChapterTest(Chapter chapter)
        : UnitTest(std::format(
            "PokemonLZA::Lumiose - {} {}: {}",
            chapter.mega_dimension ? "Mega Dimension" : "Main Mission", chapter.mission, chapter.name
        ))
        , m_chapter(std::move(chapter))
    {}
    virtual UnitTestResult run(Logger&, CancellableScope& scope) const override{
        const LumioseMap& city = LumioseMap::instance();
        const StoryPlan& plan = m_chapter.mega_dimension ? StoryPlan::mega_dimension() : StoryPlan::instance();
        const PlanMission* const mission = plan.mission(m_chapter.mission);
        if (!mission){
            return "the plan does not have it";
        }
        size_t begin = mission->begin;
        while (!m_chapter.from.empty() && begin < mission->end && plan.parts()[begin].name != m_chapter.from){
            begin++;
        }
        PilotLumioseGame game(city, plan, {
            .seed = m_chapter.seed,
            .begin = m_chapter.nothing_left ? mission->end : begin,
            .end = mission->end,
            .berries = m_chapter.berries,
            .balls = m_chapter.balls,
            .losses = m_chapter.losses,
            .false_catches = m_chapter.false_catches,
            .false_arenas = m_chapter.false_arenas,
            .any_donut = m_chapter.any_donut,
            .other_donuts = m_chapter.other_donuts,
            .list_closes = m_chapter.list_closes,
            .goal_misread = m_chapter.goal_misread,
            .arenas_off = m_chapter.arenas_off,
            .survey_percent = 120,
            .goes_on_after = m_chapter.nothing_left,
            .start = plan.parts()[begin].place,
            .scaffolds = m_chapter.scaffolds,
            .limit = m_chapter.minutes > 0 ? std::chrono::minutes(m_chapter.minutes) : m_chapter.mega_dimension ? 8h : 2h,
        }, scope);
        StoryPilot pilot(hooks_of(game), PilotStory{
            .city = &city, .plan = &plan, .mission = m_chapter.mission,
            .just_begun = m_chapter.from.empty() && !m_chapter.nothing_left,
            .loads_save = true,
            .others_done = m_chapter.others_done,
        });
        //  A start goes on at the mission that was told last.
        int earliest = m_chapter.mission;
        pilot.on_progress([&](const PilotProgress& now){
            earliest = now.main_mission == 0 ? earliest : std::min(earliest, now.main_mission);
        });
        const Pokemon::StoryFailure ended = pilot.play(game);
        if (m_chapter.goal_misread && earliest < m_chapter.mission){
            return std::format("it went back to mission {}", earliest);
        }
        if (!m_chapter.ends_with.empty()){
            return ended.code == m_chapter.ends_with ? UnitTestResult(true) : UnitTestResult(std::format("it ends with {}", ended));
        }
        //  An arena ends in other ways than a lost battle too.
        if (!m_chapter.mega_dimension && pilot.progress().losses != m_chapter.losses){
            return std::format("{} battles lost instead of {}", pilot.progress().losses, m_chapter.losses);
        }
        if (game.part() < mission->end){
            return std::format(
                "ended at \"{}\", the player at ({:.0f}, {:.0f}): {}",
                plan.parts()[game.part()].name, game.player().east, game.player().south, ended
            );
        }
        //  The berries of a special one are hard to get.
        if (m_chapter.other_donuts > 0 && game.specials_made() > 1){
            return std::format("{} special donuts instead of one", game.specials_made());
        }
        return true;
    }
private:
    const Chapter m_chapter;
};

//  The city shows no marker, and nothing of the plan is there. The save is loaded
//  before the night that the plan waits for after it. But not when the program
//  was started without the number of the mission: the story may wait for points.
class NoMarkerTest : public UnitTest{
public:
    NoMarkerTest(int mission, bool waits)
        : UnitTest(std::format("PokemonLZA::Lumiose - no marker, {}", mission == 0 ? "the mission not told" : std::format("in Main Mission {}", mission)))
        , m_mission(mission)
        , m_waits(waits)
    {}
    virtual UnitTestResult run(Logger&, CancellableScope& scope) const override{
        constexpr Milliseconds DAY = 16min;
        const LumioseMap& city = LumioseMap::instance();
        const StoryPlan& plan = StoryPlan::instance();
        PilotLumioseGame game(city, plan, {
            .begin = 0, .end = 0, .goes_on_after = true, .start = CityPoint{666, 881}, .limit = 4h,
        }, scope);
        StoryPilot pilot(hooks_of(game), PilotStory{.city = &city, .plan = &plan, .mission = m_mission, .loads_save = true});
        const Pokemon::StoryFailure ended = pilot.play(game);
        if (ended.code != "no_mission_marker" || ended.repeats || (game.time() > DAY) != m_waits){
            return std::format("after {} minutes: {}{}", game.time() / 1min, ended, ended.repeats ? ", which a load does not help" : "");
        }
        return true;
    }
private:
    const int m_mission;
    const bool m_waits;
};

class LumioseTest : public UnitTest{
public:
    using Check = UnitTestResult (*)();
    LumioseTest(const std::string& name, Check check)
        : UnitTest("PokemonLZA::Lumiose - " + name)
        , m_check(check)
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        return m_check();
    }
private:
    const Check m_check;
};


//  What the minimap shows around a place in the city.
MinimapView view_at(const LumioseMap& city, int east, int south){
    MinimapView view;
    for (int down = -MinimapView::RADIUS; down <= MinimapView::RADIUS; down++){
        for (int right = -MinimapView::RADIUS; right <= MinimapView::RADIUS; right++){
            if (std::hypot(right, down) <= MinimapView::RADIUS){
                view.ground[(size_t)(down + MinimapView::RADIUS) * MinimapView::SIDE + (size_t)(right + MinimapView::RADIUS)] =
                    city.ground(east + right, south + down);
            }
        }
    }
    return view;
}

UnitTestResult where_the_player_is(){
    const LumioseMap& city = LumioseMap::instance();
    size_t certain = 0;
    for (const LumioseMap::FlyPoint& point : city.fly_points()){
        const int east = (int)std::lround(point.place.east);
        const int south = (int)std::lround(point.place.south);
        const std::optional<LumioseMap::Located> located = city.locate(view_at(city, east, south));
        if (!located || distance(located->place, {(double)east, (double)south}) > 1.5){
            return located
                ? std::format("{} at ({:.0f}, {:.0f}), fit {:.2f}, next {:.2f}, not at ({}, {})",
                    point.name, located->place.east, located->place.south, located->fit, located->next_fit, east, south)
                : point.name + " is not found";
        }
        certain += located->certain();
    }
    //  At the edge of the city most of the minimap is empty.
    if (certain + 3 < city.fly_points().size()){
        return std::format("certain at only {} of {} places", certain, city.fly_points().size());
    }
    return true;
}

UnitTestResult yards_and_lanes(){
    const LumioseMap& city = LumioseMap::instance();
    const std::vector<Lane> lanes = lanes_of(StoryPlan::instance(), city);
    size_t yards = 0;
    for (const Lane& lane : lanes){
        const std::optional<LumioseMap::Yard> yard = city.yard(lane.back());
        yards += yard.has_value();
        if (city.yard(lane.front())){
            return std::format("the lane at ({:.0f}, {:.0f}) does not begin in the streets", lane.front().east, lane.front().south);
        }
        if (yard && (!yard->has(lane.back()) || yard->has(lane.front()))){
            return std::format("the yard at ({:.0f}, {:.0f})", lane.back().east, lane.back().south);
        }
    }
    if (yards < 4 || lanes.size() - yards < 1){
        return std::format("{} lanes, {} of them into a yard", lanes.size(), yards);
    }
    return true;
}

//  The program finds a ladder near every roof that the marker can stand on.
UnitTestResult ways_up(){
    const LumioseMap& city = LumioseMap::instance();
    //  The Pangoro of Main Mission 40.
    const std::vector<PlanWay> ways = ways_over_roofs(city, {67.0, 611.0}, 3);
    if (ways.empty() || ways[0].front().kind != PlanStep::Kind::CLIMB || distance(ways[0].front().place, {66.9, 601.0}) > 5){
        return "no ladder to the roof of the Pangoro";
    }
    if (!ways_over_roofs(city, {666, 881}, 3).empty()){
        return "a way up to the street in front of Hotel Z";
    }
    return true;
}


const StoryPlan& small_plan(){
    static const StoryPlan plan(R"json({"missions": [
        {"mission": 4, "title": "One", "level": 9, "parts": [
            {"name": "a", "at": [100, 100]},
            {"name": "b", "at": [200, 100], "marker": false},
            {"name": "c", "at": [300, 100]},
            {"name": "d", "kind": "points"},
            {"name": "e", "at": [100, 100]}
        ]},
        {"mission": 5, "title": "Two", "level": 11, "parts": [
            {"name": "f", "at": [500, 100]},
            {"name": "g", "at": [502, 100]}
        ]}
    ]})json");
    return plan;
}

std::string name_of(const PlanPart* part){
    return part ? part->name : "none";
}

UnitTestResult guide_follows_the_marker(){
    const std::vector<PlanPart>& parts = small_plan().parts();
    StoryGuide guide(small_plan(), /*mission=*/4, /*just_begun=*/true);
    std::string names = name_of(guide.next());
    guide.happened(parts[0]);                       //  The marker does not lead to b.
    names += " " + name_of(guide.on_its_own());
    guide.happened(parts[1]);
    names += " " + name_of(guide.on_its_own()) + " " + name_of(guide.next());
    guide.happened(parts[2]);
    guide.no_marker();
    names += " " + name_of(guide.next());
    names += " " + name_of(guide.marker_at({101, 99})); //  The last part, not the first.
    guide.mission_complete();
    names += " " + name_of(guide.next());
    guide.happened(parts[5]);                       //  g is at the same place.
    names += " " + name_of(guide.next()) + " " + name_of(guide.marker_at({900, 900}));
    if (names != "a b none c d e f g none"){
        return "the parts " + names;
    }
    return true;
}

UnitTestResult guide_finds_its_place(){
    const std::vector<PlanPart>& parts = small_plan().parts();
    //  Nobody told which mission it is.
    StoryGuide guide(small_plan());
    if (guide.next() || guide.mission()){
        return "it knows the mission before the first marker";
    }
    if (name_of(guide.marker_at({303, 102})) != "c" || !guide.mission() || guide.mission()->number != 4){
        return "the marker at c";
    }
    //  Nothing there: b may not have been done.
    if (!guide.go_back_from(parts[2]) || name_of(guide.on_its_own()) != "b"){
        return "not back to b";
    }
    guide.done(parts[1]);
    if (guide.go_back_from(parts[2])){
        return "back to b again";
    }
    //  At a place where the story comes twice.
    if (!guide.go_on_from(parts[0]) || name_of(guide.next()) != "e"){
        return "not on to e";
    }
    return true;
}

//  The number of the first part that the guide does not lead to, played as the
//  story does. None: it leads through them all.
std::optional<size_t> guide_loses(const std::vector<size_t>& order, bool with_marker, bool with_cards = true){
    const StoryPlan& plan = StoryPlan::instance();
    const std::vector<PlanPart>& parts = plan.parts();
    StoryGuide guide(plan, plan.missions().front().number, /*just_begun=*/true);
    for (const size_t number : order){
        const PlanPart& part = parts[number];
        guide.no_marker();
        if (!with_cards){
            guide.no_marker();
        }
        if (!part.marker && with_marker && guide.mission_number() != part.mission){
            //  The marker leads to a later part, where nothing works yet.
            const auto later = std::find_if(parts.begin() + number, parts.end(), [](const PlanPart& other){ return other.marker; });
            guide.go_back_from(*guide.marker_at(*later->place));
        }
        const PlanPart* const at = with_marker && part.marker && part.place ? guide.marker_at(*part.place) : guide.next();
        if (at != &part){
            return number;
        }
        guide.happened(part);
        if (with_marker && part.marker && part.place){
            guide.marker_at(*part.place);   //  It has not moved on yet.
            guide.happened(part);
        }
        if (with_cards && number + 1 == plan.mission(part.mission)->end){
            guide.mission_complete();
        }
    }
    if (!with_cards){
        guide.no_marker();
        guide.no_marker();
    }
    return guide.over() ? std::nullopt : std::optional<size_t>(order.size());
}

UnitTestResult guide_keeps_the_order(){
    const StoryPlan& plan = StoryPlan::instance();
    const std::vector<PlanPart>& parts = plan.parts();
    std::vector<int> missions;
    for (const size_t number : plan.order()){
        if (missions.empty() || missions.back() != parts[number].mission){
            missions.push_back(parts[number].mission);
        }
    }
    const std::vector<int> begin(missions.begin(), missions.begin() + std::min<size_t>(missions.size(), 14));
    if (begin != std::vector<int>{3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 10, 14, 15}){
        return "Main Mission 10 waits for 11, 12 and 13";
    }
    if (const std::optional<size_t> lost = guide_loses(plan.order(), /*with_marker=*/false)){
        return std::format("without a marker it is lost at part {}", *lost);
    }
    if (const std::optional<size_t> lost = guide_loses(plan.order(), /*with_marker=*/false, /*with_cards=*/false)){
        return std::format("with nothing to tell it is lost at part {}", *lost);
    }
    if (const std::optional<size_t> lost = guide_loses(plan.order(), /*with_marker=*/true)){
        return std::format("with the marker it is lost at part {}", *lost);
    }
    //  Those that come in any order, the last one first.
    std::vector<size_t> other = plan.order();
    for (const PlanPart& part : parts){
        const auto one_of_them = [&](size_t number){
            return std::find(part.after.begin(), part.after.end(), parts[number].mission) != part.after.end();
        };
        const auto first = std::find_if(other.begin(), other.end(), one_of_them);
        std::stable_sort(first, std::find_if_not(first, other.end(), one_of_them), [&](size_t a, size_t b){
            return parts[a].mission > parts[b].mission;
        });
    }
    if (const std::optional<size_t> lost = guide_loses(other, /*with_marker=*/true)){
        return std::format("in another order it is lost at part {}", *lost);
    }
    return true;
}

//  Nobody told which mission it is: sooner or later it tries the right part.
UnitTestResult guide_tries_them_all(){
    const std::vector<PlanPart>& parts = StoryPlan::instance().parts();
    for (const PlanPart& part : parts){
        if (!part.marker || !part.place){
            continue;
        }
        StoryGuide guide(StoryPlan::instance());
        size_t tries = 0;
        while (true){
            const PlanPart* const at = guide.marker_at(*part.place);
            if (at == &part || (at && at->kind == part.kind && at->ways.empty() && part.ways.empty())){
                break;
            }
            if (!at || ++tries > 10 || !(guide.try_another(*at) || guide.go_on_from(*at))){
                return std::format("Main Mission {}, \"{}\": {} tries", part.mission, part.name, tries);
            }
        }
    }
    return true;
}

UnitTestResult guide_goes_back_after_a_loss(){
    const std::vector<PlanPart>& parts = small_plan().parts();
    StoryGuide guide(small_plan(), /*mission=*/4, /*just_begun=*/true);
    guide.done(parts[0]);
    guide.done(parts[1]);
    std::string names = name_of(guide.next());
    guide.not_done(parts[1]);
    names += " " + name_of(guide.on_its_own());
    guide.skip(parts[1]);
    names += " " + name_of(guide.next());
    //  What was skipped comes back once.
    for (size_t c = 0; c < 2; c++){
        names += guide.go_back_from(parts[2]) ? " back to " + name_of(guide.next()) : " stays";
        guide.skip(parts[1]);
    }
    if (names != "c b c back to b stays"){
        return "the parts " + names;
    }
    return true;
}

const PlanPart& part_named(int mission, std::string_view name){
    const std::vector<PlanPart>& parts = StoryPlan::instance().parts();
    const auto part = std::find_if(parts.begin(), parts.end(), [&](const PlanPart& other){
        return other.mission == mission && other.name.starts_with(name);
    });
    if (part == parts.end()){
        throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, std::format("No part \"{}\" in Main Mission {}.", name, mission));
    }
    return *part;
}

//  Places that the story comes back to, with a marker that stays there for a
//  while or that leads there again.
UnitTestResult guide_stays_near(){
    const StoryPlan& plan = StoryPlan::instance();
    const std::vector<PlanPart>& parts = plan.parts();
    for (const size_t number : plan.order()){
        const PlanPart& part = parts[number];
        if (!part.marker || !part.place){
            continue;
        }
        //  Whoever filled in the mission was one off.
        for (const int mission : {part.mission, part.mission + 1}){
            StoryGuide guide(plan, mission);
            const PlanPart* const at = guide.marker_at(*part.place);
            if (!at || at->mission > part.mission + 2){
                return std::format("Main Mission {}, \"{}\", with {} given: to {}", part.mission, part.name, mission, at ? at->mission : 0);
            }
        }
        //  Nothing moves on at once.
        StoryGuide guide(plan, part.mission);
        guide.marker_at(*part.place);
        guide.happened(part);
        for (size_t c = 0; c < 2; c++){
            guide.marker_at(*part.place);
        }
        const size_t begin = plan.mission(part.mission)->begin;
        for (size_t other = begin; other <= number; other++){
            guide.done(parts[other]);
        }
        guide.marker_at(*part.place);
        const PlanPart* const next = guide.next();
        const size_t turn = plan.turn_of(number);
        if (next && turn + 1 < parts.size() && plan.turn_of((size_t)(next - parts.data())) > turn + 3){
            return std::format("after Main Mission {}, \"{}\" comes Main Mission {}, \"{}\"", part.mission, part.name, next->mission, next->name);
        }
    }
    return true;
}

//  The last mission begins where Main Mission 39 ends.
UnitTestResult guide_does_not_end_too_soon(){
    const StoryPlan& plan = StoryPlan::instance();
    const PlanPart& lobby = part_named(39, "to L in the lobby");
    const PlanPart& courtyard = part_named(42, "to L in the courtyard");
    //  One too high.
    StoryGuide guide(plan, 40);
    if (guide.marker_at(*lobby.place) != &lobby){
        return std::format("with 40 given not to the lobby, and to Main Mission {}", guide.mission_number());
    }
    guide.happened(lobby);
    guide.mission_complete();
    //  The marker stays for a moment.
    guide.marker_at(*lobby.place);
    if (guide.over() || guide.mission_number() != 40){
        return std::format("after Main Mission 39 comes {}", guide.mission_number());
    }
    //  Both that it waits for, without the game's word for it.
    for (const PlanPart& part : plan.parts()){
        if (part.mission == 40 || part.mission == 41){
            if (part.marker){
                guide.marker_at(*part.place);
            }
            guide.happened(part);
        }
    }
    if (guide.marker_at(*courtyard.place) != &courtyard || guide.mission_number() != 42){
        return std::format("after Main Mission 41 comes {}", guide.mission_number());
    }
    //  One too low.
    StoryGuide low(plan, 41);
    if (low.marker_at(*courtyard.place) != &courtyard || low.mission_number() != 42){
        return std::format("with 41 given to Main Mission {}", low.mission_number());
    }
    return true;
}

UnitTestResult guide_takes_back_what_it_left(){
    const StoryPlan& plan = StoryPlan::instance();
    //  One of those in any order was passed over, and then the marker leads there.
    StoryGuide guide(plan, 32);
    const PlanPart& first = plan.parts()[plan.mission(32)->begin];
    guide.marker_at(*first.place);
    guide.done(first);
    guide.marker_at(*plan.parts()[plan.mission(33)->begin].place);
    guide.mission_complete();
    guide.marker_at(*plan.parts()[plan.mission(34)->begin].place);
    guide.mission_complete();
    guide.marker_at(*first.place);
    if (guide.mission_number() != 32){
        return std::format("the marker at Main Mission 32 leaves it at {}", guide.mission_number());
    }

    //  Points for a ticket in between, and the same place after them.
    StoryGuide points(plan, 10);
    const PlanPart& court = part_named(10, "to the battle court");
    points.marker_at(*court.place);
    points.happened(court);
    points.no_marker();
    if (points.go_on_from(court)){
        return "past the points that the story waits for";
    }
    points.done(*points.next());
    if (const PlanPart* const after = points.marker_at(*court.place); !after || after == &court){
        return "after the points back to the battle court";
    }
    StoryGuide enough(plan, 10);
    enough.marker_at(*court.place);
    enough.done(court);
    enough.done(*enough.next());
    if (!enough.go_on_from(court) || enough.marker_at(*court.place) == &court){
        return "with enough points on from the battle court to the battle court";
    }

    //  The points also come first when nothing could be done there at first.
    for (const auto& [mission, name] : std::vector<std::pair<int, std::string>>{
        {7, "to Naveen in the courtyard"}, {10, "to the battle court"}, {14, "to Naveen in the courtyard"},
    }){
        StoryGuide early(plan, mission);
        const PlanPart& before = part_named(mission, name);
        early.marker_at(*before.place);
        const PlanPart* const later = early.go_on_from(before) ? early.next() : nullptr;
        if (!later || later->kind == PlanPart::Kind::POINTS){
            return std::format("not on to the later part of Main Mission {}", mission);
        }
        early.happened(*later);
        early.no_marker();
        if (!early.next() || early.next()->kind != PlanPart::Kind::POINTS){
            return std::format("past the points of Main Mission {}", mission);
        }
    }

    //  The wrong one was caught, and only behind the door that shows.
    StoryGuide ice(plan, 19);
    const PlanPart& fountain = part_named(19, "to the Clawitzer fountain");
    const PlanPart& vanillite = part_named(19, "a Vanillite");
    const PlanPart* at = ice.marker_at(*fountain.place);
    while (at && ice.go_on_from(*at)){
        at = ice.next();
    }
    if (!at || at != &part_named(19, "sewers: after the Chandelure")){
        return "not on from the fountain to Gwynn";
    }
    while (ice.next() != &vanillite){
        if (const PlanPart* const before = ice.go_back_from(*at) ? ice.next() : nullptr; !before){
            return "not back from Gwynn to the Vanillite";
        }else if (before != &vanillite){
            ice.skip(*before);
        }
    }
    ice.done(vanillite);
    if (ice.marker_at(*fountain.place) != &fountain){
        return "not from the Vanillite back to the fountain";
    }

    //  Tried too early, when the story was not there yet.
    StoryGuide dojo(plan, 19);
    const PlanPart& first_visit = part_named(19, "to the Justice Dojo");
    const PlanPart& ivor = part_named(19, "to Ivor in the Justice Dojo");
    const PlanPart& man = part_named(19, "to the man who saw Gwynn");
    dojo.marker_at(*first_visit.place);
    if (!dojo.go_on_from(first_visit) || dojo.next() != &ivor || !dojo.go_back_from(ivor) || dojo.next() != &man){
        return "not from the Dojo to the man who saw Gwynn";
    }
    dojo.skip(man);
    dojo.marker_at(*first_visit.place);
    dojo.marker_at(*part_named(19, "to the Looker Bureau").place);
    const PlanPart& bureau = part_named(19, "to Emma and Ivor");
    dojo.marker_at(*bureau.place);
    dojo.happened(bureau);
    if (dojo.next() != &man){
        return "past the man who saw Gwynn";
    }

    //  Parts of a later mission that were tried while the story waited for points.
    StoryGuide early(plan, 25);
    for (const PlanPart& part : plan.parts()){
        if (part.mission >= 25 && part.mission <= 27){
            early.no_marker();
            early.skip(part);
        }
    }
    early.marker_at(*part_named(24, "to Hotel Z, after the battle").place);
    early.marker_at(*plan.parts()[plan.mission(25)->begin].place);
    if (early.mission_number() != 25 || early.next() != &plan.parts()[plan.mission(25)->begin]){
        return std::format("from the points of Main Mission 24 to {}", early.mission_number());
    }

    //  Behind a door the next part may have to wait for the one to catch.
    StoryGuide sewers(plan, 19);
    const PlanPart& klefki = part_named(19, "sewers: the Klefki");
    sewers.marker_at(*klefki.place);
    sewers.done(klefki);
    const PlanPart* const gwynn = sewers.next();
    if (!gwynn || sewers.go_back_to_catch(*gwynn) != &klefki || sewers.next() != &klefki){
        return "not back to the Klefki";
    }
    if (!sewers.go_on_from(klefki) || sewers.next() != gwynn || sewers.go_back_to_catch(*gwynn)){
        return "not on from a Klefki that is nowhere";
    }

    //  The wild ones of Main Mission 40 may have been others.
    StoryGuide wild(plan, 40);
    const PlanPart& steelix = part_named(40, "the big Steelix");
    const PlanPart& mable = part_named(40, "back to Mable");
    const auto do_them_all = [&]{
        for (const PlanPart& part : plan.parts()){
            if (part.mission == 40 && &part < &mable){
                wild.done(part);
            }
        }
    };
    for (size_t c = 0; c < 2; c++){
        do_them_all();
        if (!wild.go_back_from(mable) || wild.next() != &steelix){
            return "not back to the Steelix";
        }
    }
    do_them_all();
    if (wild.go_back_from(mable)){
        return "back to the Steelix for ever";
    }
    return true;
}

//  At Mable's in Main Mission 35 or 40, and the marker is gone for a while.
UnitTestResult guide_drops_a_guess(){
    const StoryPlan& plan = StoryPlan::instance();
    const PlanPart& mable = part_named(35, "to Mable");
    StoryGuide guide(plan);
    guide.marker_at(*mable.place);
    guide.no_marker();
    if (name_of(guide.on_its_own()) != part_named(40, "the big Steelix").name){
        return "without a marker to " + name_of(guide.on_its_own());
    }
    const PlanPart* next = &mable + 1;
    while (!next->marker || !next->place || distance(*next->place, *mable.place) < 20){
        next++;
    }
    if (const PlanPart* const at = guide.marker_at(*next->place); at != next || guide.mission_number() != 35){
        return std::format("the marker at \"{}\" is taken for \"{}\" of Main Mission {}", next->name, name_of(at), guide.mission_number());
    }
    return true;
}

//  Nobody told which mission it is, and the story comes to one place after the
//  other: from each on it knows the mission after some of them.
UnitTestResult guide_finds_the_mission(){
    constexpr size_t MOST_PLACES = 6;
    const StoryPlan& plan = StoryPlan::instance();
    const std::vector<PlanPart>& parts = plan.parts();
    for (size_t start = 0; start + 1 < parts.size(); start++){
        StoryGuide guide(plan);
        size_t places = 0;
        for (size_t turn = start; turn < parts.size() && guide.mission_number() == 0; turn++){
            const PlanPart& part = parts[plan.order()[turn]];
            if (part.marker && part.place){
                places++;
                guide.marker_at(*part.place);
                if (guide.mission_number() != 0 && guide.mission_number() != part.mission){
                    return std::format("Main Mission {}, \"{}\", is taken for {}", part.mission, part.name, guide.mission_number());
                }
            }else if (places > 0){
                guide.no_marker();
                if (guide.mission_number() != 0 && guide.next() != &part){
                    return std::format("Main Mission {}, \"{}\", without a marker: {}", part.mission, part.name, name_of(guide.next()));
                }
            }
        }
        if (places > MOST_PLACES){
            const PlanPart& from = parts[plan.order()[start]];
            return std::format("from Main Mission {}, \"{}\", it takes {} places", from.mission, from.name, places);
        }
    }
    return true;
}

UnitTestResult plan_is_whole(){
    const LumioseMap& city = LumioseMap::instance();
    const StoryPlan& plan = StoryPlan::instance();
    int number = 3;
    for (const PlanMission& mission : plan.missions()){
        if (mission.number != number++){
            return std::format("Main Mission {} instead of {}", mission.number, number - 1);
        }
        if (mission.begin >= mission.end){
            return std::format("Main Mission {} has no parts", mission.number);
        }
    }
    if (number != 43){
        return std::format("the last one is Main Mission {}", number - 1);
    }
    for (const PlanPart& part : plan.parts()){
        const std::string who = std::format("Main Mission {}, \"{}\"", part.mission, part.name);
        if (!part.place != (part.kind == PlanPart::Kind::POINTS)){
            return who + ": its place";
        }
        if (part.place && city.ground((int)std::lround(part.place->east), (int)std::lround(part.place->south)) == MinimapGround::OUTSIDE){
            return who + " is not in the city";
        }
        if (std::any_of(part.ways.begin(), part.ways.end(), [](const PlanWay& way){ return way.empty(); })){
            return who + " has an empty way";
        }
    }
    return true;
}

UnitTestResult mega_dimension_is_whole(){
    const LumioseMap& city = LumioseMap::instance();
    const StoryPlan& plan = StoryPlan::mega_dimension();
    int number = 1;
    for (const PlanMission& mission : plan.missions()){
        const std::string name = number == 1 ? "Side Mission 120" : std::format("Hyperspace Mission {}", number - 1);
        if (mission.number != number || mission.name != name || mission.title.empty() || mission.begin >= mission.end){
            return std::format("number {} is {}, \"{}\"", number, mission.name, mission.title);
        }
        number++;
    }
    if (number != 16){
        return std::format("{} missions", number - 1);
    }
    using Kind = PlanPart::Kind;
    const PlanPart* survey = nullptr;
    for (const PlanPart& part : plan.parts()){
        const std::string who = std::format("{}, \"{}\"", plan.mission(part.mission)->name, part.name);
        if (part.kind == Kind::POINTS || (part.kind == Kind::SURVEY) != (part.points > 0) || !part.place != (part.kind == Kind::SURVEY)){
            return who + ": its kind";
        }
        const bool donuts = part.kind == Kind::DONUTS || part.kind == Kind::SURVEY || part.kind == Kind::ARENA;
        if (donuts != part.donuts.has_value()){
            return who + ": its donuts";
        }
        if (donuts && (part.donuts->berries < 3 || part.donuts->berries > 8 || part.donuts->count < 1)){
            return who + ": how many berries";
        }
        if (part.place && city.ground((int)std::lround(part.place->east), (int)std::lround(part.place->south)) == MinimapGround::OUTSIDE){
            return who + " is not in the city";
        }
        if (part.kind == Kind::SURVEY){
            if (survey && part.points <= survey->points){
                return who + " wants fewer points than the one before it";
            }
            survey = &part;
            StoryGuide guide(plan, 1);
            if (guide.survey_of(part.points) != &part){
                return who + " is not found by its points";
            }
        }
    }
    return true;
}

//  Groudon and Kyogre come in any order, and the last mission waits for both.
UnitTestResult missions_in_any_order(){
    const StoryPlan& plan = StoryPlan::mega_dimension();
    using Missions = std::vector<int>;
    if (plan.others_of(13) != Missions{14, 15} || plan.others_of(14) != Missions{15} || plan.others_of(15) != Missions{14} ||
        !plan.others_of(12).empty()
    ){
        return "the missions that come in any order";
    }
    const auto donuts_of = [&](int mission, const std::string& special) -> const PlanPart*{
        for (const PlanPart& part : plan.parts()){
            if (part.mission == mission && part.kind == PlanPart::Kind::DONUTS && part.donuts->special == special){
                return &part;
            }
        }
        return nullptr;
    };
    const PlanPart* const omega = donuts_of(14, "omega");
    const PlanPart* const alpha = donuts_of(15, "alpha");
    const PlanPart* const delta = donuts_of(13, "delta");
    if (!omega || !alpha || !delta){
        return "the three Old-Fashioned Donuts";
    }
    using Names = std::vector<std::string>;
    const auto sorted = [](Names names){
        std::sort(names.begin(), names.end());
        return names;
    };
    StoryGuide first(plan, 14);
    StoryGuide second(plan, 15, /*just_begun=*/false, /*others_done=*/true);
    StoryGuide last(plan, 13, /*just_begun=*/false, /*others_done=*/true);
    if (sorted(first.donuts_to_come(*omega)) != Names{"alpha", "delta"} || second.donuts_to_come(*alpha) != Names{"delta"} ||
        !last.donuts_to_come(*delta).empty()
    ){
        return "the donuts still to come";
    }
    if (!last.next() || last.next()->after != Missions{14, 15} || !last.others_done() || first.others_done()){
        return "the last mission does not go on after Groudon and Kyogre";
    }
    //  The portal is not where the plan has it, and the Rust Syndicate Office is nearer to the marker.
    second.done(*alpha);
    if (const PlanPart* const portal = second.marker_at({334, 592}); !portal || portal->kind != PlanPart::Kind::ARENA || portal->mission != 15){
        return "the marker of Kyogre's portal is taken for that of another part";
    }
    //  Darkrai's may be right beside a place of the next mission.
    StoryGuide dark(plan, 12);
    const PlanPart* const cruller = donuts_of(12, "bad-dreams");
    const PlanMission& greatest_gift = *plan.mission(13);
    const auto cafe = std::find_if(
        plan.parts().begin() + (ptrdiff_t)greatest_gift.begin, plan.parts().begin() + (ptrdiff_t)greatest_gift.end,
        [&](const PlanPart& part){ return cruller && part.place && distance(*part.place, {543, 587}) <= 12; }
    );
    if (!cruller || cafe->mission != 13 || !cafe->place){
        return "the cafe beside Centrico Plaza";
    }
    dark.marker_at(*cruller->place);
    dark.happened(*cruller);
    const PlanPart* const portal = dark.marker_at(*cafe->place);
    if (!portal || portal->kind != PlanPart::Kind::ARENA || portal->mission != 12){
        return "the marker of Darkrai's portal is taken for that of the next mission";
    }
    //  Once it was fought there, the story is further on.
    dark.happened(*portal);
    if (const PlanPart* const later = dark.marker_at(*cafe->place); !later || later->mission != 13){
        return "the marker stays at Darkrai's portal";
    }
    return true;
}

UnitTestResult arena_menu(){
    //  "Retry", "Keep HP", "Give Up"; or without the one in the middle.
    const bool good =
        row_to_try_again(3, TryAgain::AGAIN) == 0 && row_to_try_again(3, TryAgain::KEEP_HP) == 1 && row_to_try_again(3, TryAgain::GIVE_UP) == 2 &&
        row_to_try_again(2, TryAgain::KEEP_HP) == 0 && row_to_try_again(2, TryAgain::GIVE_UP) == 1 && row_to_try_again(0, TryAgain::GIVE_UP) == 0;
    return good ? UnitTestResult(true) : UnitTestResult("another row");
}

} // namespace


void add_tests_Lumiose(UnitTestDatabase& database){
    database.add<LumioseTest>("where the player is, by the minimap", where_the_player_is);
    database.add<LumioseTest>("the plan is whole", plan_is_whole);
    database.add<LumioseTest>("the plan of Mega Dimension is whole", mega_dimension_is_whole);
    database.add<LumioseTest>("the missions of Mega Dimension in any order", missions_in_any_order);
    database.add<LumioseTest>("the menu after a lost arena", arena_menu);
    database.add<LumioseTest>("yards and the lanes into them", yards_and_lanes);
    database.add<LumioseTest>("ladders near a roof", ways_up);
    database.add<LumioseTest>("the guide follows the marker", guide_follows_the_marker);
    database.add<LumioseTest>("the guide finds its place", guide_finds_its_place);
    database.add<LumioseTest>("the guide keeps the order of the story", guide_keeps_the_order);
    database.add<LumioseTest>("the guide tries all that is there", guide_tries_them_all);
    database.add<LumioseTest>("the guide goes back after a loss", guide_goes_back_after_a_loss);
    database.add<LumioseTest>("the guide stays near", guide_stays_near);
    database.add<LumioseTest>("the guide takes back what it left", guide_takes_back_what_it_left);
    database.add<LumioseTest>("the guide does not end too soon", guide_does_not_end_too_soon);
    database.add<LumioseTest>("the guide finds the mission", guide_finds_the_mission);
    database.add<LumioseTest>("the guide drops a guess", guide_drops_a_guess);
    database.add<ChapterTest>(Chapter{8, "a yard and points"});
    database.add<ChapterTest>(Chapter{12, "a scaffold", /*scaffolds=*/true});
    database.add<ChapterTest>(Chapter{17, "a Holovator and roofs"});
    database.add<ChapterTest>(Chapter{.mission = 19, .name = "one to catch behind a door", .from = "sewers: the Klefki with the keys"});
    database.add<ChapterTest>(Chapter{.mission = 19, .name = "one that only looked caught", .from = "sewers: the Klefki with the keys", .false_catches = 1});
    database.add<ChapterTest>(Chapter{22, "a tunnel closed by sludge"});
    database.add<ChapterTest>(Chapter{23, "a jump to a lower roof"});
    database.add<ChapterTest>(Chapter{37, "glides"});
    database.add<ChapterTest>(Chapter{.mission = 40, .name = "one to catch, after three losses", .from = "Xerneas", .losses = 3});
    database.add<ChapterTest>(Chapter{
        .mission = 40, .name = "one to catch without balls", .from = "Xerneas", .balls = false, .ends_with = "not_caught"
    });
    database.add<ChapterTest>(Chapter{.mission = 42, .name = "nothing left", .nothing_left = true, .ends_with = "no_mission_left"});
    database.add<ChapterTest>(Chapter{.mission = 2, .name = "a survey and an arena", .mega_dimension = true, .arenas_off = 70});
    database.add<ChapterTest>(Chapter{
        .mission = 10, .name = "a portal far beside its place", .from = "to the portal behind the boulders in Wild Zone 9: Mega Heatran",
        .mega_dimension = true, .arenas_off = 70, .seed = 16, .minutes = 18
    });
    database.add<ChapterTest>(Chapter{
        .mission = 12, .name = "a start at a portal that lies nearer to another mission's place",
        .from = "to Corbeau in Centrico Plaza, and to Darkrai", .mega_dimension = true, .arenas_off = 70, .seed = 2, .minutes = 18
    });
    database.add<ChapterTest>(Chapter{
        .mission = 2, .name = "no berries", .from = "the survey: 7,000 points", .mega_dimension = true, .berries = 0, .ends_with = "no_donut"
    });
    database.add<ChapterTest>(Chapter{
        .mission = 14, .name = "an arena lost twice", .from = "to Hotel Z, for the Omega Old-Fashioned Donut",
        .losses = 2, .mega_dimension = true
    });
    database.add<ChapterTest>(Chapter{
        .mission = 14, .name = "an arena that only looked won", .from = "to Hotel Z, for the Omega Old-Fashioned Donut",
        .mega_dimension = true, .false_arenas = 1
    });
    database.add<ChapterTest>(Chapter{
        .mission = 14, .name = "an arena that is never won", .from = "to Hotel Z, for the Omega Old-Fashioned Donut",
        .mega_dimension = true, .false_arenas = 100, .ends_with = "not_caught"
    });
    database.add<ChapterTest>(Chapter{
        .mission = 14, .name = "the right donut behind twelve others", .from = "to Hotel Z, for the Omega Old-Fashioned Donut",
        .mega_dimension = true, .other_donuts = 12
    });
    database.add<ChapterTest>(Chapter{
        .mission = 14, .name = "the right donut behind seven others, and a list that closes",
        .from = "to Hotel Z, for the Omega Old-Fashioned Donut", .mega_dimension = true, .other_donuts = 7, .list_closes = true
    });
    database.add<ChapterTest>(Chapter{
        .mission = 2, .name = "a survey with two other donuts in the bag", .from = "the survey: 7,000 points",
        .mega_dimension = true, .other_donuts = 2
    });
    database.add<ChapterTest>(Chapter{
        .mission = 13, .name = "a survey whose goal is misread", .from = "the survey: 100,000 points",
        .mega_dimension = true, .others_done = true, .goal_misread = true
    });
    database.add<ChapterTest>(Chapter{
        .mission = 13, .name = "the end, after Groudon and Kyogre", .from = "to Hotel Z, for the Delta Old-Fashioned Donut",
        .mega_dimension = true, .others_done = true
    });
    database.add<ChapterTest>(Chapter{
        .mission = 13, .name = "the end, and nobody told that the others are done",
        .from = "to Korrina on the roof of Hotel Z, and to Rayquaza", .mega_dimension = true, .any_donut = true
    });
    database.add<ChapterTest>(Chapter{
        .mission = 15, .name = "nothing left", .nothing_left = true, .mega_dimension = true, .ends_with = "no_mission_left"
    });
    database.add<NoMarkerTest>(3, /*waits=*/false);
    database.add<NoMarkerTest>(4, /*waits=*/false);
    database.add<NoMarkerTest>(0, /*waits=*/true);
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation

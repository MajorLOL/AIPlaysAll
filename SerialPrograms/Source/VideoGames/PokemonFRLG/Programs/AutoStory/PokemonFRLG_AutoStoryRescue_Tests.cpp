/*  FRLG AutoStory Rescue Tests
 *
 *  AIPlaysAll's own. The step that the AI is given when the AutoStory is stuck,
 *  for every step of the three stories.
 *
 */

#include <map>
#include <set>
#include <tuple>
#include "PokemonFRLG_AutoStoryData.h"
#include "PokemonFRLG_AutoStoryRescue.h"
#include "PokemonFRLG_AutoStoryTools.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

namespace{

bool holds(const std::string& text, const std::string& part){
    return text.find(part) != std::string::npos;
}

//  The screen as the map data has it with the player on a tile.
bool screen_from(AutoStoryScroll::Screen& screen, const StoryTile& tile){
    int16_t cells[AutoStoryPlace::CELLS_X * AutoStoryPlace::CELLS_Y];
    if (!AutoStoryPlace::view_from(cells, tile.map, tile.x, tile.y)){
        return false;
    }
    for (int y = 0; y < AutoStoryScroll::SCREEN_HEIGHT; y++){
        for (int x = 0; x < AutoStoryScroll::SCREEN_WIDTH; x++){
            const int16_t cell = cells[
                y / AutoStoryPlace::CELL_PIXELS * AutoStoryPlace::CELLS_X + x / AutoStoryPlace::CELL_PIXELS
            ];
            screen.pixels[y * AutoStoryScroll::SCREEN_WIDTH + x] = cell < 0 ? 0 : (uint8_t)cell;
        }
    }
    return true;
}

//  The name of a map over that screen: a white box with a dark line around it
//  (pokefirered, src/map_name_popup.c: 16 x 3 cells).
void draw_map_name(AutoStoryScroll::Screen& screen){
    for (int y = 0; y < 24; y++){
        for (int x = 0; x < 128; x++){
            const bool letter = y >= 5 && y < 15 && x >= 30 && x < 98 && x % 3 == 0;
            screen.pixels[y * AutoStoryScroll::SCREEN_WIDTH + x] = y >= 21 || x < 3 || x >= 125 || letter ? 90 : 250;
        }
    }
}

}   //  namespace


std::vector<std::string> test_story_rescue(size_t& plans){
    std::vector<std::string> failed;
    plans = 0;
    const StoryScript* const stories[] = {
        &AutoStoryData::story_BULBASAUR(), &AutoStoryData::story_SQUIRTLE(), &AutoStoryData::story_CHARMANDER(),
    };
    size_t looks = 0;
    for (const StoryScript* story : stories){
        const StoryScript& script = *story;
        size_t walks = 0;
        size_t walks_for_the_ai = 0;
        for (size_t s = 0; s < script.segment_count; s++){
            const StorySegment& segment = script.segments[s];
            size_t first = 0;       //  the save a retry starts from
            for (size_t k = 0; k < segment.step_count; k++){
                const StoryStep& step = script.step(segment, k);
                const auto check = [&](bool good, const std::string& what){
                    if (!good && failed.size() < 20){
                        failed.push_back(std::string(segment.id) + " step " + std::to_string(k + 1) + ": " + what);
                    }
                };
                const StoryRescuePlan plan = story_rescue_plan(script, segment, k, first);
                walks += step.type == StepType::WALK ? 1 : 0;
                walks_for_the_ai += step.type == StepType::WALK && plan.possible() ? 1 : 0;
                switch (step.type){
                case StepType::SAVE:
                case StepType::BUY:
                case StepType::GRIND:
                case StepType::CATCH:
                case StepType::DEX:
                    check(!plan.possible(), "saving, buying, training and catching are not for the AI");
                    break;
                default:
                    break;
                }
                if (plan.possible()){
                    plans++;
                    check(plan.from >= first && plan.from <= k && plan.until > k && plan.until <= segment.step_count, "the steps");
                    //  Before and after it the player walks free.
                    check(!StoryRescueDetail::goes_on(script.step(segment, plan.from)), "it starts in a scene");
                    check(
                        plan.until >= segment.step_count || !StoryRescueDetail::goes_on(script.step(segment, plan.until)),
                        "it ends in a scene"
                    );
                    const std::string task = story_rescue_task(script, segment, plan);
                    check(holds(task, "Do no more than that"), "the end of the task");
                    check(!plan.start.known || holds(task, plan.start.words()), "the start is in the task");
                    check(!plan.end.known || holds(task, "stands on " + plan.end.words()), "the end is in the task");
                    check(task.size() < 4000, "the task is short");
                    //  Where a walk starts is known, and where it ends by its
                    //  moves is where the next one starts (a scene at its end
                    //  may move the player).
                    if (const StoryLeg* leg = story_step_leg(script, step)){
                        const StoryTile moved = story_leg_end_tile(script, *leg);
                        check(plan.start.known, "where the walk starts");
                        check(
                            !moved.known || plan.until > k + 1 || moved.map != plan.end.map ||
                            (moved.x == plan.end.x && moved.y == plan.end.y),
                            "the walk ends on " + moved.words() + ", the next one starts on " + plan.end.words()
                        );
                        check((leg->end == LegEnd::INTERACT) == (plan.face != DPAD_NONE), "the way to face");
                    }
                    if (step.type == StepType::FIELD_MOVE){
                        check(!plan.moves && !plan.save, "standing there does not show that CUT was used");
                        check(holds(task, "START, POKeMON"), "how to use " + std::string(step.text));
                    }
                    if (step.type == StepType::FLY){
                        check(plan.moves == plan.end.known, "where FLY lands shows that it is done");
                        check(holds(task, "fly to ") && !holds(task, "MAP_") && !holds(task, "fly to  "), "where to fly to");
                    }
                    if (plan.save){
                        check(plan.moves, "a save where the video cannot tell whether the step is done");
                        const StoryLeg* next = story_step_leg(script, script.step(segment, plan.until));
                        check(
                            next != nullptr && !next->dark && story_leg_start_tile(script, *next).words() == plan.end.words() &&
                            plan.face == DPAD_NONE && !story_in_league_rooms(script, segment, k),
                            "a save where the next walk does not start"
                        );
                        check(!holds(plan.end.map, "Safari Zone"), "a save in the Safari Zone, whose menu has none");
                        check(!holds(segment.id, "C0_01"), "a save before the first Pokemon");
                    }
                    //  A scene that starts at the end of a walk is played with it.
                    const StoryLeg* last = story_step_leg(script, script.step(segment, plan.until - 1));
                    check(last == nullptr || last->end != LegEnd::TRIGGER, "it ends where a scene starts");
                    check(holds(task, "checks that on the video") == (plan.end.known && !plan.end.dark), "the check in the dark");
                    //  The place finder knows the tile it ends on (a few:
                    //  each look takes a while).
                    AutoStoryScroll::Screen screen;
                    if (plan.end.known && plans % 1500 == 0 && screen_from(screen, plan.end)){
                        looks++;
                        const AutoStoryPlace::Place place = AutoStoryPlace::find_place(
                            screen, plan.end.map, plan.end.x, plan.end.y, 6
                        );
                        check(place.best > 0.99 && !story_not_the_place(place), "the place on the video: " + place.summary());
                    }
                }
                if (step.type == StepType::SAVE){
                    first = k + 1;
                }
            }
        }
        if (walks_for_the_ai * 100 < walks * 95){
            failed.push_back("only " + std::to_string(walks_for_the_ai) + " of " + std::to_string(walks) + " walks");
        }
    }
    if (looks == 0){
        failed.push_back("no place on the video was looked at");
    }

    //  The AI says that it is through.
    const auto expect = [&](bool good, const std::string& what){
        if (!good){
            failed.push_back(what);
        }
    };
    StoryTile end;
    end.known = true;
    end.map = "Route 3";
    end.x = 15;
    end.y = 6;
    AutoStoryPlace::Place place;
    expect(!story_rescue_not_there(end, true, place, 0).empty(), "done without an action");
    expect(story_rescue_not_there(end, true, place, 1).empty(), "a place that the video does not tell is taken as it comes");
    place.known = true;
    place.best = 0.95;
    place.clear = true;
    expect(story_rescue_not_there(end, true, place, 0).empty(), "on the tile");
    expect(!story_rescue_not_there(end, false, place, 0).empty(), "on the tile it starts from, and nothing done");
    expect(story_rescue_not_there(end, false, place, 3).empty(), "on the tile it starts from, after a talk");
    place.x = 2;
    place.y = -1;
    const std::string words = story_rescue_not_there(end, true, place, 5);
    expect(
        holds(words, "Route 3 (15, 6)") && holds(words, "(17, 5)") && holds(words, "2 left and 1 down"),
        "two tiles beside it: " + words
    );
    place.clear = false;
    expect(story_rescue_not_there(end, true, place, 5).empty(), "a picture that is not clear is taken as it comes");
    place.best = 0.4;
    expect(holds(story_rescue_not_there(end, true, place, 5), "does not look like Route 3 (15, 6)"), "another place");
    for (const auto& [map, name] : std::map<std::string, std::string>{
        {"MAP_VERMILION_CITY", "Vermilion City"}, {"MAP_ROUTE10", "Route 10"}, {"MAP_ROUTE4", "Route 4"},
        {"MAP_INDIGO_PLATEAU_EXTERIOR", "Indigo Plateau"},
    }){
        expect(story_fly_words(map) == name, "fly to \"" + story_fly_words(map) + "\", expected \"" + name + "\"");
    }
    return failed;
}


std::vector<std::string> test_training_slots(size_t& boxes, size_t& members){
    std::vector<std::string> failed;
    boxes = 0;
    members = 0;
    const StoryScript* const stories[] = {
        &AutoStoryData::story_BULBASAUR(), &AutoStoryData::story_SQUIRTLE(), &AutoStoryData::story_CHARMANDER(),
    };
    for (const StoryScript* story : stories){
        const StoryScript& script = *story;
        for (size_t s = 0; s < script.segment_count; s++){
            const StorySegment& segment = script.segments[s];
            for (size_t k = 0; k < segment.step_count; k++){
                const StoryStep& step = script.step(segment, k);
                const int slot = story_training_slot(step);
                bool good = slot == 0;
                if (step.type == StepType::RAISE){
                    boxes++;
                    good = slot == 6;
                }else if (step.type == StepType::GRIND && !story_species_list(step.text).empty()){
                    members++;
                    good = slot > 1 && slot <= 6;
                }
                if (!good && failed.size() < 20){
                    failed.push_back(
                        std::string(segment.id) + " step " + std::to_string(k + 1) + ": party slot " + std::to_string(slot)
                    );
                }
            }
        }
    }
    return failed;
}


std::vector<std::string> test_automatic_fossil(size_t& starts){
    std::vector<std::string> failed;
    starts = 0;
    const auto expect = [&](bool good, const std::string& what){
        if (!good && failed.size() < 20){
            failed.push_back(what);
        }
    };
    struct Story{
        std::string starter;
        const StoryScript* script;
        StoryFossil now;        //  a game that has none yet
        StoryFossil before;     //  what builds of before 28 December 2026 took
    };
    const Story stories[] = {
        {"Bulbasaur", &AutoStoryData::story_BULBASAUR(), StoryFossil::HELIX, StoryFossil::HELIX},
        {"Squirtle", &AutoStoryData::story_SQUIRTLE(), StoryFossil::DOME, StoryFossil::HELIX},
        {"Charmander", &AutoStoryData::story_CHARMANDER(), StoryFossil::DOME, StoryFossil::DOME},
    };
    for (const Story& story : stories){
        const StoryScript& script = *story.script;
        //  The species that a run from this step revives in the Cinnabar Lab,
        //  and the fossil whose steps it plays in Mt. Moon ("" past them).
        const auto played = [&](size_t segment, size_t step, StoryFossil fossil){
            std::string ret;
            for (size_t s = segment; s < script.segment_count; s++){
                const StorySegment& part = script.segments[s];
                for (size_t k = s == segment ? step : 0; k < part.step_count; k++){
                    const StoryStep& check = script.step(part, k);
                    const bool mt_moon = check.type == StepType::SKIP_UNLESS_FOSSIL;
                    const bool lab = std::string(part.id).rfind("C20_21_", 0) == 0 && check.type == StepType::SKIP_IF_OWNED;
                    if ((mt_moon || lab) && !story_other_fossil(check, fossil)){
                        ret += (ret.empty() ? "" : " ") + std::string(check.text);
                    }
                }
            }
            return ret;
        };
        const auto name = [](StoryFossil fossil){
            return std::string(fossil == StoryFossil::DOME ? "kabuto" : "omanyte");
        };
        bool taken = false;
        for (size_t s = 0; s < script.segment_count; s++){
            const StorySegment& segment = script.segments[s];
            for (size_t k = 0; k < segment.step_count; k++){
                const std::string where = story.starter + ", " + segment.id + " step " + std::to_string(k + 1);
                const bool behind = story_fossil_taken(script, s, k);
                expect(behind == taken, where + ": is Mt. Moon behind it?");
                starts++;
                if (script.step(segment, k).type == StepType::SKIP_UNLESS_FOSSIL){
                    //  A save in front of the two fossils takes the starter's,
                    //  whatever an earlier game noted, and revives that one.
                    if (!taken){
                        for (const char* noted : {"", " DOME\n", " HELIX\n"}){
                            const StoryFossil fossil = story_automatic_fossil(
                                story.starter, behind, noted[0] == 0 ? "" : story.starter + noted
                            );
                            const std::string species = played(s, k, fossil);
                            expect(
                                fossil == story.now &&
                                species == std::string(story_fossil_name(story.now)) + " " + name(story.now),
                                where + ": a run plays " + species
                            );
                        }
                    }
                    taken = true;
                }
            }
        }
        expect(taken, story.starter + ": no fossil in the story");
        //  Behind it: the one of the save.
        size_t after = 0;
        while (after < script.segment_count && std::string(script.segments[after].id).rfind("C20_21_", 0) != 0){
            after++;
        }
        const auto revived = [&](const std::string& noted){
            return played(after, 0, story_automatic_fossil(story.starter, story_fossil_taken(script, after, 0), noted));
        };
        expect(revived(story.starter + " DOME\n") == "kabuto", story.starter + ": a save with the DOME FOSSIL");
        expect(revived(story.starter + " HELIX\n") == "omanyte", story.starter + ": a save with the HELIX FOSSIL");
        expect(revived("") == name(story.before), story.starter + ": a save of an older build");
        for (const Story& other : stories){
            if (other.starter != story.starter){
                expect(
                    revived(other.starter + " DOME\n") == name(story.before) &&
                    revived(other.starter + " HELIX\n") == name(story.before),
                    story.starter + ": the note of a game with " + other.starter
                );
            }
        }
    }
    return failed;
}


std::vector<std::string> test_places_on_runs(size_t& runs){
    using AutoStoryPlace::Place;
    std::vector<std::string> failed;
    runs = 0;
    size_t looks = 0;
    size_t clear = 0;
    size_t clear_with_name = 0;
    std::set<std::tuple<std::string, int, int, int, int, int>> seen;
    const StoryScript* const stories[] = {
        &AutoStoryData::story_BULBASAUR(), &AutoStoryData::story_SQUIRTLE(), &AutoStoryData::story_CHARMANDER(),
    };
    for (const StoryScript* story : stories){
        const StoryScript& script = *story;
        for (size_t l = 0; l < script.leg_count; l++){
            const StoryLeg& leg = script.legs[l];
            if (leg.dark || leg.start_map >= script.map_name_count){
                continue;
            }
            StoryTile at;
            at.map = script.map_names[leg.start_map];
            at.x = leg.start_x;
            at.y = leg.start_y;
            for (size_t r = 0; r < leg.run_count; r++){
                const StoryRun& run = script.leg_runs(leg)[r];
                //  (From there on the tiles are not counted.)
                if (run.kind == RunKind::SPIN || run.kind == RunKind::SURF_BUMP){
                    break;
                }
                const int count = run.count;
                const int dx = run.direction == DPAD_LEFT ? -1 : (run.direction == DPAD_RIGHT ? 1 : 0);
                const int dy = run.direction == DPAD_UP ? -1 : (run.direction == DPAD_DOWN ? 1 : 0);
                const int tiles = run.kind == RunKind::JUMP ? 2 * count : count;
                StoryTile end = at;
                end.x += dx * tiles;
                end.y += dy * tiles;
                if ((run.kind == RunKind::WALK || run.kind == RunKind::CHECKED) && count > AutoStoryPlace::DEFAULT_REACH &&
                    seen.emplace(at.map, at.x, at.y, dx, dy, count).second
                ){
                    runs++;
                    //  At its end and counted as not started, and the other way
                    //  around.
                    for (const bool at_end : {true, false}){
                        const StoryTile& stands = at_end ? end : at;
                        const StoryTile& counted = at_end ? at : end;
                        AutoStoryScroll::Screen screen;
                        if (!screen_from(screen, stands)){
                            continue;
                        }
                        looks++;
                        //  And with the name of a map still on the screen.
                        for (const bool with_name : {false, true}){
                            if (with_name){
                                draw_map_name(screen);
                            }
                            const Place place = AutoStoryPlace::find_place_on_run(
                                screen, counted.map, counted.x, counted.y, dx, dy, at_end ? 0 : count, at_end ? count : 0
                            );
                            (with_name ? clear_with_name : clear) += place.clear ? 1 : 0;
                            if (place.clear && (counted.x + place.x != stands.x || counted.y + place.y != stands.y) && failed.size() < 20){
                                failed.push_back(
                                    stands.words() + (with_name ? " with a name on the screen" : "") + " taken for (" +
                                    std::to_string(counted.x + place.x) + ", " +
                                    std::to_string(counted.y + place.y) + "): " + place.summary()
                                );
                            }
                        }
                    }
                }
                at = end;
            }
        }
    }
    if (looks == 0 || clear * 100 < looks * 97){
        failed.push_back("only " + std::to_string(clear) + " of " + std::to_string(looks) + " places are clear");
    }
    if (clear_with_name * 100 < looks * 95){
        failed.push_back(
            "only " + std::to_string(clear_with_name) + " of " + std::to_string(looks) +
            " places are clear with a name on the screen"
        );
    }

    //  The pillars of the Indigo Plateau, 27 December 2026: too far from the
    //  tile that was counted for a look around that one.
    StoryTile stands;
    stands.map = "Indigo Plateau Exterior";
    stands.x = 15;
    stands.y = 31;
    AutoStoryScroll::Screen screen;
    if (!screen_from(screen, stands)){
        failed.push_back("no map of the Indigo Plateau");
        return failed;
    }
    const Place around = AutoStoryPlace::find_place(screen, stands.map, 15, 22);
    const Place on_run = AutoStoryPlace::find_place_on_run(screen, stands.map, 15, 22, 0, 1, 0, 9);
    if (around.clear || !on_run.clear || on_run.x != 0 || on_run.y != 9){
        failed.push_back("the Indigo Plateau: around the tile " + around.summary() + ", on the run " + on_run.summary());
    }

    //  From Route 13 onto Route 12 over the water, 2 January 2027: 22 tiles up
    //  were counted, a REPEL that wore off took the time of 5 of them, and the
    //  name of Route 12 was on the screen.
    stands.map = "Route 13";
    stands.x = 66;
    stands.y = -3;
    if (!screen_from(screen, stands)){
        failed.push_back("no map of Route 13");
        return failed;
    }
    draw_map_name(screen);
    const Place short_of_it = AutoStoryPlace::find_place_on_run(screen, stands.map, 66, -8, 0, -1, 22, 0);
    if (!short_of_it.clear || short_of_it.x != 0 || short_of_it.y != 5){
        failed.push_back("Route 12 with its name on the screen: " + short_of_it.summary());
    }
    //  The 5 tiles that this left: further beside the next runs than the usual
    //  look goes, and the name is gone.
    stands.map = "Route 12";
    stands.x = 15;
    stands.y = 97;
    if (!screen_from(screen, stands)){
        failed.push_back("no map of Route 12");
        return failed;
    }
    const Place near_it = AutoStoryPlace::find_place_on_run(screen, stands.map, 15, 92, 1, 0, 0, 2);
    const Place wider = AutoStoryPlace::find_place_on_run(
        screen, stands.map, 15, 92, 1, 0, 0, 2, 2 * AutoStoryPlace::DEFAULT_REACH
    );
    if (near_it.clear || !wider.clear || wider.x != 0 || wider.y != 5){
        failed.push_back("5 tiles beside the run on Route 12: " + near_it.summary() + ", further around " + wider.summary());
    }
    //  More to go than the whole run: the expected tile is looked at all the same.
    const Place before_it = AutoStoryPlace::find_place_on_run(screen, stands.map, 15, 97, 1, 0, -6, 8);
    if (!before_it.clear || before_it.x != 0 || before_it.y != 0){
        failed.push_back("6 tiles before the run on Route 12: " + before_it.summary());
    }

    //  In front of a nurse or not (story_heal()): the three kinds of Pokemon
    //  Center, the house where a story once took someone else for her, and
    //  the places of the game that look most like one.
    struct Spot{
        const char* map;
        int x;
        int y;
        bool nurse;
    };
    for (const Spot& spot : {
        Spot{"Fuchsia City Pokemon Center 1F", 7, 4, true},
        Spot{"Indigo Plateau Pokemon Center 1F", 13, 12, true},
        Spot{"One Island Pokemon Center 1F", 5, 4, true},
        Spot{"Fuchsia City Pokemon Center 1F", 7, 5, false},
        Spot{"Fuchsia City House 1", 3, 2, false},
        Spot{"Fuchsia City Pokemon Center 2F", 7, 4, false},
        Spot{"SS Anne 1F Corridor", 13, 15, false},
        Spot{"Trainer Tower Lobby", 4, 11, true},
        Spot{"Trainer Tower Lobby", 9, 11, false},
    }){
        stands.map = spot.map;
        stands.x = spot.x;
        stands.y = spot.y;
        if (!screen_from(screen, stands)){
            failed.push_back("no map of " + std::string(spot.map));
            continue;
        }
        const double fit = AutoStoryPlace::nurse_fit(screen);
        if ((fit >= AutoStoryPlace::MIN_NURSE_FIT) != spot.nurse){
            failed.push_back(
                std::string(spot.map) + (spot.nurse ? ": not taken for a nurse's" : ": taken for a nurse's") +
                " spot, fit " + std::to_string(fit)
            );
        }
    }
    return failed;
}


}
}
}

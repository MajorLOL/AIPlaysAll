/*  FRLG AutoStory Rescue
 *
 *  AIPlaysAll's own (experimental: not tested on a console yet).
 *
 *  A part of the story fails again and again. The AI gets the one step that
 *  fails, not the whole part: the AutoStory goes from the save up to that step
 *  by itself, the AI does the step from there, and the AutoStory goes on after
 *  it. (Before 25 December 2026 the AI played from the save: up to 30 steps,
 *  43 to 53 actions of the 60 it has for half of them. A single walk is 3.)
 *
 *  Which step that is, what the AI is told of it, and where the player has to
 *  stand afterwards (checked on the video with AutoStoryPlace). No console
 *  here, so that it can be tested over the whole story.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_AutoStoryRescue_H
#define PokemonAutomation_PokemonFRLG_AutoStoryRescue_H

#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>
#include "PokemonFRLG_AutoStoryPlace.h"
#include "PokemonFRLG_AutoStoryScript.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


//  A tile: its map as the story has it, and x and y from that map's top left.
struct StoryTile{
    bool known = false;
    std::string map;
    int x = 0;
    int y = 0;
    //  A cave without FLASH: the video shows a small circle, too little to
    //  know the place by.
    bool dark = false;

    std::string words() const{
        return map + " (" + std::to_string(x) + ", " + std::to_string(y) + ")";
    }
};

struct StoryRescuePlan{
    //  Not empty: the step is not one for the AI, and why.
    std::string why_not;
    //  The AI takes over in front of the step "from" of the part; the
    //  AutoStory goes on with the step "until" (the step count: the next part).
    size_t from = 0;
    size_t until = 0;
    //  Where the player stands then, and where they have to stand afterwards.
    StoryTile start;
    StoryTile end;
    //  Those are two places: standing on "end" shows that the step is done. (A
    //  talk, a nurse, an elevator: the player was there already.)
    bool moves = false;
    //  The AutoStory turns the player this way afterwards (DPAD_NONE: no need).
    DpadPosition face = DPAD_NONE;
    //  The game may be saved there, once the video shows the player on "end".
    bool save = false;
    //  What went wrong at this step, in the program's words. (By the time the
    //  AI gets it, the last failure may be another step's.)
    std::string failure;

    bool possible() const{ return why_not.empty(); }
};


inline StoryTile story_leg_start_tile(const StoryScript& script, const StoryLeg& leg){
    StoryTile tile;
    if (leg.start_map < script.map_name_count){
        tile.known = true;
        tile.map = script.map_names[leg.start_map];
        tile.x = leg.start_x;
        tile.y = leg.start_y;
        tile.dark = leg.dark;
    }
    return tile;
}

//  Where a leg ends, counted from its start. Not known through a door, or
//  where the tiles of a run are not counted (a spinner around corners, over
//  the water until the way is shut).
inline StoryTile story_leg_end_tile(const StoryScript& script, const StoryLeg& leg){
    StoryTile tile = story_leg_start_tile(script, leg);
    if (leg.end == LegEnd::WARP_PUSH || leg.end == LegEnd::WARP_STEP){
        tile.known = false;
    }
    const StoryRun* runs = script.leg_runs(leg);
    for (uint16_t r = 0; r < leg.run_count; r++){
        const StoryRun& run = runs[r];
        if (run.kind == RunKind::SPIN || run.kind == RunKind::SURF_BUMP){
            tile.known = false;
        }
        const int tiles = run.kind == RunKind::JUMP ? 2 * (int)run.count : (int)run.count;
        switch (run.direction){
        case DPAD_UP:       tile.y -= tiles; break;
        case DPAD_DOWN:     tile.y += tiles; break;
        case DPAD_LEFT:     tile.x -= tiles; break;
        case DPAD_RIGHT:    tile.x += tiles; break;
        default:            break;
        }
    }
    return tile;
}

inline const StoryLeg* story_step_leg(const StoryScript& script, const StoryStep& step){
    return step.type == StepType::WALK && step.leg >= 0 && (size_t)step.leg < script.leg_count
        ? &script.leg(step.leg) : nullptr;
}

//  The player stands on the same tile before and after the step.
inline bool story_step_stays(const StoryStep& step){
    switch (step.type){
    case StepType::TALK:
    case StepType::TALK_YES:
    case StepType::TALK_NO:{
        //  (SURF, asked for at the shore: one tile on, onto the water. Up a
        //  waterfall the same way.)
        const std::string label = step.label != nullptr ? step.label : "";
        return label.compare(0, 4, "Surf") != 0 && label.compare(0, 9, "Waterfall") != 0;
    }
    case StepType::BATTLE:
    case StepType::SAVE:
    case StepType::GOT:
    case StepType::WAIT:
    case StepType::TEACH_HM:
    case StepType::HEAL_ITEMS:
    case StepType::USE_ITEM:
    case StepType::TEAM:
    case StepType::BUY:
    case StepType::SKIP_IF_ITEM:
    case StepType::SKIP_IF_OWNED:
        return true;
    //  (Not SKIP_UNLESS_FOSSIL: the walk behind it may be the one of the other
    //  fossil, which starts somewhere else.)
    default:
        return false;
    }
}

//  Where the player stands in front of step "index" of a part: where the next
//  walk starts, if nothing before it moves the player. "at_once": that walk is
//  the step itself. (Past the end of the part: the next part.)
inline StoryTile story_tile_before(
    const StoryScript& script, const StorySegment& segment, size_t index, bool* at_once = nullptr
){
    const size_t first = segment.first_step + index;
    for (size_t k = first; k < script.step_count && k < first + 5; k++){
        const StoryStep& step = script.steps[k];
        if (const StoryLeg* leg = story_step_leg(script, step)){
            if (at_once != nullptr){
                *at_once = k == first;
            }
            return story_leg_start_tile(script, *leg);
        }
        if (!story_step_stays(step)){
            break;
        }
    }
    return StoryTile();
}
//  The same from the steps before it: where the last walk ended.
inline StoryTile story_tile_after(const StoryScript& script, const StorySegment& segment, size_t index){
    for (size_t k = index; k-- > 0 && k + 5 >= index;){
        const StoryStep& step = script.step(segment, k);
        if (const StoryLeg* leg = story_step_leg(script, step)){
            return story_leg_end_tile(script, *leg);
        }
        if (!story_step_stays(step)){
            break;
        }
    }
    return StoryTile();
}

namespace StoryRescueDetail{

//  The steps the AI may do. Not: buying, training, catching, the boxes,
//  trades, the Day Care, saving (its rules forbid some, others take hours), and
//  the steps that only decide what comes next.
inline bool for_the_ai(const StoryStep& step){
    switch (step.type){
    case StepType::WALK:
    case StepType::TALK:
    case StepType::TALK_YES:
    case StepType::TALK_NO:
    case StepType::HEAL:
    case StepType::WAIT:
    case StepType::PUZZLE:
    case StepType::PRESS:
    case StepType::ELEVATOR:
    case StepType::PUSH:
    case StepType::FIELD_MOVE:
    case StepType::FLY:
        return true;
    case StepType::CUTSCENE:
        return step.p4 != 1;    //  (A Pokemon is handed over: the program reads which.)
    case StepType::BATTLE:
        return step.p1 != 2;    //  (A legendary Pokemon: to be caught.)
    default:
        return false;
    }
}
//  What goes on from the step before it, without the player walking free in
//  between.
inline bool goes_on(const StoryStep& step){
    return step.type == StepType::CUTSCENE || step.type == StepType::BATTLE ||
        step.type == StepType::SCRIPTED_BATTLE;
}
inline bool boulders(const StoryStep& step){
    return step.type == StepType::PUSH ||
        (step.label != nullptr && std::string(step.label).find("Strength") != std::string::npos);
}

}   //  namespace

//  The plan for a rescue at step "failed" of a part. "first": the step the
//  retry starts from (the save).
inline StoryRescuePlan story_rescue_plan(
    const StoryScript& script, const StorySegment& segment, size_t failed, size_t first
){
    namespace Detail = StoryRescueDetail;
    StoryRescuePlan plan;
    auto no = [&](const std::string& why){
        plan.why_not = why;
        return plan;
    };
    if (failed >= segment.step_count || failed < first){
        return no("the step that failed is not known");
    }
    for (size_t k = 0; k < failed; k++){
        const StoryStep& step = script.step(segment, k);
        if (step.type == StepType::DEX && step.p2 > 0 && (step.p2 & 8) != 0 && k + (size_t)std::max(0, (int)step.p4) >= failed){
            return no("the step is one of the laps for the POKeDEX");
        }
    }

    //  A scene or a battle starts with the step before it: from there.
    plan.from = failed;
    while (Detail::goes_on(script.step(segment, plan.from))){
        if (plan.from <= first){
            return no("the step is in the middle of a scene");
        }
        plan.from--;
    }
    //  And up to where the player walks free again.
    plan.until = failed + 1;
    while (plan.until < segment.step_count && Detail::goes_on(script.step(segment, plan.until))){
        plan.until++;
    }
    bool battle = false;
    for (size_t k = plan.from; k < plan.until; k++){
        const StoryStep& step = script.step(segment, k);
        if (!Detail::for_the_ai(step)){
            return no(
                std::string("\"") + (step.label != nullptr ? step.label : "") + "\" is not a step for the AI (buying, "
                "training, catching, a gift, the boxes and saving are not)"
            );
        }
        battle = battle || step.type == StepType::BATTLE;
    }
    if (battle && story_in_league_rooms(script, segment, failed)){
        return no("the battles of the League are for the program");
    }
    for (size_t k = plan.from; k < plan.until; k++){
        const StoryLeg* leg = story_step_leg(script, script.step(segment, k));
        if (leg == nullptr){
            continue;
        }
        if (leg->end == LegEnd::TRIGGER && k + 1 == plan.until){
            //  (The sailor of the SEAGALLOP: a step of its own that waits for
            //  his words.)
            return no("a scene starts at the end of this walk, and the step after it has to see it start");
        }
        const StoryRun* runs = script.leg_runs(*leg);
        for (uint16_t r = 0; r < leg->run_count; r++){
            if (runs[r].kind == RunKind::APPROACH){
                return no("a trainer may come up to the player on this walk, and the way back counts on how far");
            }
        }
    }

    plan.start = story_tile_before(script, segment, plan.from);
    if (!plan.start.known){
        plan.start = story_tile_after(script, segment, plan.from);
    }
    bool at_once = false;
    plan.end = story_tile_before(script, segment, plan.until, &at_once);
    const StoryStep& last = script.step(segment, plan.until - 1);
    if (const StoryLeg* leg = story_step_leg(script, last)){
        if (!plan.end.known){
            plan.end = story_leg_end_tile(script, *leg);
        }
        if (leg->end == LegEnd::INTERACT){
            plan.face = leg->face;
        }
    }

    //  Not CUT and the like: the player stays where he is, and the tile may only
    //  have two names, one of each map it lies on. After FLY the player stands
    //  where it lands, from wherever that was.
    const StepType kind = script.step(segment, plan.from).type;
    plan.moves = plan.end.known && kind != StepType::FIELD_MOVE && (
        (kind == StepType::FLY && plan.until == plan.from + 1) || (plan.start.known && (
            plan.start.map != plan.end.map || plan.start.x != plan.end.x || plan.start.y != plan.end.y
        ))
    );

    //  A save only where the next walk starts on land, on that very tile, and
    //  where standing there shows that the step is done. Not
    //  between boulders (what STRENGTH does is over when the game is loaded),
    //  not in the rooms of the League, and not where the start menu is another
    //  one: in the Safari Zone (no SAVE in it) and before the first Pokemon.
    const std::string id = segment.id;
    plan.save = plan.moves && at_once && plan.until < segment.step_count && plan.face == DPAD_NONE &&
        !story_in_league_rooms(script, segment, failed) &&
        plan.end.map.find("Safari Zone") == std::string::npos &&
        id.compare(0, 5, "C0_01") != 0 && id.compare(0, 5, "C0_02") != 0;
    if (plan.save){
        const StoryLeg& next = *story_step_leg(script, script.steps[segment.first_step + plan.until]);
        const StoryRun* runs = script.leg_runs(next);
        plan.save = !next.dark && next.run_count > 0 && (
            runs[0].kind == RunKind::WALK || runs[0].kind == RunKind::CHECKED || runs[0].kind == RunKind::JUMP
        );
    }
    for (size_t k = plan.from > 6 ? plan.from - 6 : 0; k < segment.step_count && k < plan.until + 6; k++){
        if (Detail::boulders(script.step(segment, k))){
            plan.save = false;
        }
    }
    return plan;
}


//  The video surely does not show the place that find_place() was asked for:
//  another place, or something in front of it (a text box, a menu).
inline bool story_not_the_place(const AutoStoryPlace::Place& place){
    return place.known && !place.clear && place.best < 0.65;
}

//  The AI says that its step is done. Why that is not taken ("end": where the
//  step ends, "moves": it starts somewhere else, "place": what the video shows
//  there), in words for the AI. Empty: it is taken, also where the video does
//  not tell.
inline std::string story_rescue_not_there(
    const StoryTile& end, bool moves, const AutoStoryPlace::Place& place, uint64_t actions
){
    const bool on_the_tile = place.clear && place.x == 0 && place.y == 0;
    if (on_the_tile && moves){
        return "";
    }
    if (place.clear && !on_the_tile){
        std::string way;
        if (place.x != 0){
            way = std::to_string(std::abs(place.x)) + (place.x > 0 ? " left" : " right");
        }
        if (place.y != 0){
            way += (way.empty() ? "" : " and ") + std::to_string(std::abs(place.y)) + (place.y > 0 ? " up" : " down");
        }
        return "Not yet: the program looked at the video, and the player does not stand on " + end.words() + " but on (" +
            std::to_string(end.x + place.x) + ", " + std::to_string(end.y + place.y) + "). Go there (it is " + way +
            " from here), then call done again. If it cannot be done, call done with reached=false.";
    }
    if (story_not_the_place(place)){
        return "Not yet: the program looked at the video, and it does not look like " + end.words() + ". Look at the "
            "screen: a text or a menu may still be open (go through it, or close it with B), or the player is somewhere "
            "else. Then call done again. If it cannot be done, call done with reached=false.";
    }
    if (actions == 0){
        return "Not yet: nothing was done. Look at the screen first, do the step, then call done. If it cannot be done, "
            "call done with reached=false.";
    }
    return "";
}


//  The place of a FLY step ("MAP_VERMILION_CITY") as the game's map names it.
inline std::string story_fly_words(const std::string& map){
    std::string words;
    char before = '_';
    for (size_t k = map.compare(0, 4, "MAP_") == 0 ? 4 : 0; k < map.size(); k++){
        const char ch = map[k];
        const bool digit = ch >= '0' && ch <= '9';
        const bool digit_before = before >= '0' && before <= '9';
        if (ch == '_' || (digit && !digit_before && before != '_')){
            words += ' ';
        }
        if (ch != '_'){
            words += before == '_' || digit || ch < 'A' || ch > 'Z' ? ch : (char)(ch - 'A' + 'a');
        }
        before = ch;
    }
    const size_t outside = words.find(" Exterior");
    return outside == std::string::npos ? words : words.substr(0, outside);
}

//  A step in words for the AI, with its tools.
inline std::string story_rescue_step(const StoryScript& script, const StoryStep& step){
    const std::string text = step.text != nullptr ? step.text : "";
    switch (step.type){
    case StepType::WALK:{
        const StoryLeg* leg = story_step_leg(script, step);
        if (leg == nullptr){
            return "walk on";
        }
        return "walk: " + story_leg_moves(script, *leg, false) +
            (leg->end == LegEnd::TRIGGER ? "; on the last tile a scene starts" : "");
    }
    case StepType::TALK:
        return "press A in front of it (a person, a sign or a thing) and go through the text to its end (advance_text)";
    case StepType::TALK_YES:
        return "press A in front of it, and answer YES (advance_text with answer yes)";
    case StepType::TALK_NO:
        return "press A in front of it, and answer NO (advance_text with answer no)";
    case StepType::HEAL:
        return "have the nurse heal the party (heal_at_nurse)";
    case StepType::WAIT:
        return "wait " + std::to_string((step.p0 + 999) / 1000) + " seconds";
    case StepType::PUZZLE:
        return "solve the puzzle of this room (" + text + ")";
    case StepType::PRESS:
        return "press " + text + (step.p0 > 1 ? " " + std::to_string(step.p0) + " times" : std::string());
    case StepType::ELEVATOR:{
        const int rows = (int)step.p1 - (int)step.p0;
        return std::string("press A on the panel of the elevator and pick the floor (") +
            (rows == 0 ? std::string("the cursor is on it already")
                : std::to_string(std::abs(rows)) + (rows > 0 ? " times DOWN" : " times UP") + " from where the cursor opens") +
            "). By hand, not with the tool elevator: that one walks out as well, and the player has to stay inside";
    }
    case StepType::PUSH:
        return std::string("push the boulder ") + story_dpad_word(step.dir) + " one tile: push_boulder " +
            story_dpad_word(step.dir) + ", tiles 1 (it uses STRENGTH where that is not on yet, and the player stays on "
            "its tile). Not with walk: that one also steps after it";
    case StepType::FIELD_MOVE:
        return "use " + text + ": face " + story_dpad_word(step.dir) + ", then START, POKeMON, the one that knows " + text +
            ", " + text + " (pressing A there does not ask for it)";
    case StepType::FLY:
        return "fly to " + story_fly_words(text) + " (START, POKeMON, the one that knows FLY, FLY, then its place on the "
            "map)";
    case StepType::CUTSCENE:
        return "go through the scene that plays (advance_text" + std::string(text == "YES" ? " with answer yes" : "") + ")" +
            (step.p2 > 0 ? ", and fight the battle that comes in it (battle, kind trainer)" : "");
    case StepType::BATTLE:
        return step.p1 == 1
            ? "a wild Pokemon: run from it (battle, kind wild, run true)"
            : "a trainer: fight the battle (battle, kind trainer)";
    default:
        return "";
    }
}

//  What the AI is told of its step: where the player stands, what to do, and
//  where to end. "seen": where the video shows the player, if that is not the
//  tile the step starts from. "elsewhere": the video does not look like that
//  place at all.
inline std::string story_rescue_task(
    const StoryScript& script, const StorySegment& segment, const StoryRescuePlan& plan,
    const StoryTile& seen = StoryTile(), bool elsewhere = false
){
    std::string out;
    if (plan.start.known && elsewhere && !seen.known){
        out += "The step starts from " + plan.start.words() + " (x, y: tiles from the top left corner of that map). "
            "The program expects the player there, but the video does not look like that place. Look first: find "
            "out where the player is, and go there.\n";
    }else if (plan.start.known){
        out += std::string(STORY_WHERE_NOW) + ", from the game's own map data (exact; trust it over your memory of the game): " +
            (seen.known ? seen : plan.start).words() + " (x, y: tiles from the top left corner of that map).\n";
        if (seen.known){
            out += "The step below starts from " + plan.start.words() + ": go there first.\n";
        }
    }
    out += plan.until == plan.from + 1 ? "The step:\n" : "The step, in its parts:\n";
    std::vector<int32_t> legs;
    std::vector<std::string> then{std::string()};
    for (size_t k = plan.from; k < plan.until; k++){
        const StoryStep& step = script.step(segment, k);
        const std::string label = step.label != nullptr ? step.label : "";
        out += "- " + story_rescue_step(script, step) + (label.empty() ? "" : " [the program's name for it: " + label + "]") + "\n";
        if (step.type == StepType::WALK){
            legs.push_back(step.leg);
        }else{
            then.back() += label + "; ";
        }
    }
    if (!legs.empty()){
        then.resize(legs.size());
        out += "(One move is one tile. The same way went wrong for the program, so check it on a picture: someone "
            "or something may stand in the way, then go around and end on the same tile.)\n";
    }
    out += story_way_notes(script, legs, then);
    if (plan.end.known){
        out += "It is done when the player stands on " + plan.end.words() + ", free to walk" +
            (plan.face != DPAD_NONE
                ? std::string(" (the program turns the player ") + story_dpad_word(plan.face) + " there itself)" : std::string()) +
            (plan.end.dark ? ". (It is dark there: count the tiles.)\n" : ". The program checks that on the video.\n");
    }else{
        out += "It is done when that is through and the player is free to walk.\n";
    }
    std::string next;
    for (size_t k = plan.until; k < segment.step_count && next.empty(); k++){
        const StoryStep& step = script.step(segment, k);
        if (step.type != StepType::SAVE && step.label != nullptr){
            next = step.label;
        }
    }
    out += "Do no more than that: the program goes on from there by itself" +
        (next.empty() ? std::string() : " (its next step: " + next + ")") + ".\n";
    return out;
}

//  For the test: every step of the three stories. What is wrong, a line each;
//  "plans": how many steps the AI can be given.
std::vector<std::string> test_story_rescue(size_t& plans);

//  For the test: AutoStoryPlace on every run of more than 4 tiles of the three
//  stories, with the player at the other end of it than the count says. What
//  is wrong, a line each; "runs": how many there are.
std::vector<std::string> test_places_on_runs(size_t& runs);

//  For the test: story_training_slot() of every step of the three stories. What
//  is wrong, a line each; "boxes" and "members": the steps that train a Pokemon
//  of the boxes and a team member in front of the party.
std::vector<std::string> test_training_slots(size_t& boxes, size_t& members);

//  For the test: the fossil that "Automatic" takes, for a start at every step of
//  the three stories. What is wrong, a line each; "starts": how many there are.
std::vector<std::string> test_automatic_fossil(size_t& starts);


}
}
}
#endif

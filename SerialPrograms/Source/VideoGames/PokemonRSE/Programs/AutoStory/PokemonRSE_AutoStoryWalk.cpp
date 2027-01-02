/*  Pokemon RSE AutoStory Walk
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdlib>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryPlace.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryWalkTracker.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Settings.h"
#include "PokemonRSE_AutoStoryMapsData.h"
#include "PokemonRSE_AutoStoryWalk.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{

using PokemonFRLG::LegEnd;
using PokemonFRLG::RunKind;
using PokemonFRLG::StoryLeg;
using PokemonFRLG::StoryRun;
using PokemonFRLG::WalkTracker;
namespace AutoStoryMaps = PokemonFRLG::AutoStoryMaps;
namespace AutoStoryPlace = PokemonFRLG::AutoStoryPlace;


namespace{


//  GBA frames of the moves (pokeemerald, src/field_player_avatar.c).
constexpr double TURN_FRAMES = 8;
constexpr double WALK_FRAMES = 16;
constexpr double RUN_FRAMES = 8;        //  Running Shoes: B held.
constexpr double JUMP_FRAMES = 32;      //  Over a ledge: two tiles.
constexpr double SURF_FRAMES = 8;       //  As fast as running, without B.

//  In the grass at most this many tiles at once: a battle stops the walk
//  anywhere, and the count up to it must not be far off.
constexpr int GRASS_TILES = 8;
//  ... where the picture does not tell the tile.
constexpr int BLIND_TILES = 3;


StoryTile moved(const StoryTile& from, DpadPosition d, int tiles){
    return StoryTile{from.map, from.x + dpad_x(d) * tiles, from.y + dpad_y(d) * tiles};
}
//  The two directions beside "d".
DpadPosition left_of(DpadPosition d){
    return d == DPAD_UP || d == DPAD_DOWN ? DPAD_LEFT : DPAD_UP;
}


//  --------------------------------------------------------------- the picture

//  Sees a fade start and end.
class FadeWatcher : public VisualInferenceCallback{
public:
    //  "until_over": stops when the new picture is up; else when the old one
    //  is gone.
    FadeWatcher(bool until_over)
        : VisualInferenceCallback("FadeWatcher")
        , m_until_over(until_over)
    {}
    virtual void make_overlays(VideoOverlaySet&) const override{}
    using VisualInferenceCallback::process_frame;
    virtual bool process_frame(const VideoSnapshot& frame) override{
        if (!frame || frame.timestamp == m_last){
            return false;
        }
        m_last = frame.timestamp;
        const bool now = faded(sample_game(*frame.frame));
        m_seen = m_seen || now;
        return m_until_over ? m_seen && !now : now;
    }
    bool seen() const{ return m_seen; }

private:
    const bool m_until_over;
    bool m_seen = false;
    WallClock m_last = WallClock::min();
};


//  Counts the tiles of a run, and stops it when the picture is not the map any
//  more. Not at once: with a poisoned Pokemon the map is drawn in blocks for 9
//  frames every 4 steps (fldeff_misc.c, Task_FieldPoisonEffect), and the player
//  walks on. The blocks keep the contrast of the map; the flashes before a
//  battle and the fade of a warp do not.
class RunTracker : public WalkTracker{
public:
    //  "spread": how much the brightness varies in the picture before the run.
    RunTracker(DpadPosition d, double frames_per_tile, double spread)
        : WalkTracker(d, frames_per_tile, (ImageFloatBox)GameSettings::instance().GAME_BOX)
        , m_spread(spread)
    {}
    using WalkTracker::process_frame;
    virtual bool process_frame(const VideoSnapshot& frame) override{
        if (WalkTracker::process_frame(frame)){
            return true;
        }
        if (!frame || !tracker().lost()){
            m_lost_since = WallClock::max();
            return false;
        }
        m_lost_since = std::min(m_lost_since, frame.timestamp);
        return frame.timestamp - m_lost_since >= 250ms ||
            AutoStoryScroll::screen_spread(sample_game(*frame.frame)) < 0.4 * m_spread;
    }

private:
    const double m_spread;
    WallClock m_lost_since = WallClock::max();
};


//  The words are those of a call on the PokeNav: the green around its window is
//  paler than that around someone's words, (106, 238, 180) and (0, 248, 152).
bool call_shown(const ImageViewRGB32& frame){
    const FloatPixel edge = image_stats(game_part(frame, gba_box(31, 115.4, 168, 1.2))).average;
    return edge.r >= 0.2 * edge.g;
}

//  The brightness of the maps of the story's game.
const AutoStoryMaps::MapSet& maps_of(const Story& story){
    return story.maps == nullptr ? AutoStoryMapsData::MAP_SET : *story.maps;
}

//  How well the picture fits the map with the player on "tile", 1 at most.
//  "words": a text box covers the bottom, which is left out.
double fit_on_tile(const Story& story, const AutoStoryScroll::Screen& screen, const StoryTile& tile, bool words){
    constexpr int ABOVE_THE_WORDS = 112 / AutoStoryPlace::CELL_PIXELS;
    return AutoStoryPlace::find_place(
        maps_of(story), screen, story.script.map_names[tile.map], tile.x, tile.y, 0,
        words ? ABOVE_THE_WORDS : AutoStoryPlace::CELLS_Y
    ).best;
}


//  The circle that is lit in a cave without Flash: 24 pixels around the
//  middle of the player's tile (field_screen_effect.c, sFlashLevelToRadius),
//  the player's own sprite left out.
constexpr int LIT_X = 120;
constexpr int LIT_Y = 80;
bool in_ring(int x, int y){
    const int dx = x - LIT_X;
    const int dy = y - LIT_Y;
    return dx * dx + dy * dy <= 21 * 21 && !(std::abs(dx) <= 10 && dy >= -20 && dy <= 11);
}
double ring_difference(const AutoStoryScroll::Screen& a, const AutoStoryScroll::Screen& b){
    int64_t sum = 0;
    int64_t count = 0;
    for (int y = LIT_Y - 21; y <= LIT_Y + 21; y++){
        for (int x = LIT_X - 21; x <= LIT_X + 21; x++){
            if (in_ring(x, y)){
                sum += std::abs((int)a.at(x, y) - (int)b.at(x, y));
                count++;
            }
        }
    }
    return (double)sum / (double)count;
}
//  How bright the picture is far from the middle, and how much that varies
//  there: black all over in the dark.
struct Outside{
    double brightness = 0;
    double spread = 0;
};
Outside outside(const AutoStoryScroll::Screen& screen){
    int64_t shades[256] = {};
    int64_t count = 0;
    for (int y = 2; y < AutoStoryScroll::SCREEN_HEIGHT; y += 4){
        for (int x = 2; x < AutoStoryScroll::SCREEN_WIDTH; x += 4){
            const int dx = x - LIT_X;
            const int dy = y - LIT_Y;
            if (dx * dx + dy * dy >= 80 * 80){
                shades[screen.at(x, y)]++;
                count++;
            }
        }
    }
    Outside ret;
    for (int c = 0; c < 256; c++){
        ret.brightness += (double)(c * shades[c]) / (double)count;
    }
    for (int c = 0; c < 256; c++){
        ret.spread += std::abs(c - ret.brightness) * (double)shades[c] / (double)count;
    }
    return ret;
}
//  Black is not 0 on every capture card: many give 16. This much at most.
constexpr double BLACK_AT_MOST = 40;
//  Something lights up the outer part of a dark picture.
constexpr double LIT_ABOVE_BLACK = 10;
//  The outer part of the screen is black where the map is not: no Flash.
bool dark_picture(const Story& story, const AutoStoryScroll::Screen& screen, const StoryTile& tile){
    const Outside outer = outside(screen);
    if (!tile.known() || outer.brightness > BLACK_AT_MOST || outer.spread > 4 || faded(screen)){
        return false;
    }
    int16_t cells[AutoStoryPlace::CELLS_X * AutoStoryPlace::CELLS_Y];
    if (!AutoStoryPlace::view_from(
        maps_of(story), cells, story.script.map_names[tile.map], tile.x, tile.y
    )){
        return false;
    }
    int bright = 0;
    for (int y = 0; y < AutoStoryPlace::CELLS_Y; y++){
        for (int x = 0; x < AutoStoryPlace::CELLS_X; x++){
            const int dx = x * 8 + 4 - LIT_X;
            const int dy = y * 8 + 4 - LIT_Y;
            bright += dx * dx + dy * dy >= 80 * 80 && cells[y * AutoStoryPlace::CELLS_X + x] >= 50 ? 1 : 0;
        }
    }
    return bright >= 20;
}

//  In the dark: whether the ground in the lit circle moves, and whether the
//  rest of the picture lights up (a battle, a text box).
class DarkStepWatcher : public VisualInferenceCallback{
public:
    //  "black": how bright the dark part of the picture is.
    DarkStepWatcher(const AutoStoryScroll::Screen& before, double black)
        : VisualInferenceCallback("DarkStepWatcher")
        , m_before(before)
        , m_black(black)
    {}
    virtual void make_overlays(VideoOverlaySet&) const override{}
    using VisualInferenceCallback::process_frame;
    virtual bool process_frame(const VideoSnapshot& frame) override{
        if (!frame || frame.timestamp == m_last){
            return false;
        }
        m_last = frame.timestamp;
        const AutoStoryScroll::Screen now = sample_game(*frame.frame);
        m_lit = outside(now).brightness > m_black + LIT_ABOVE_BLACK;
        if (!m_lit){
            m_moved = std::max(m_moved, ring_difference(m_before, now));
        }
        return m_lit;
    }
    double moved() const{ return m_moved; }
    bool lit() const{ return m_lit; }

private:
    const AutoStoryScroll::Screen& m_before;
    const double m_black;
    double m_moved = 0;
    bool m_lit = false;
    WallClock m_last = WallClock::min();
};
//  How much the ground in the circle would change on a step from "tile": the
//  map data tells it for quarters of tiles.
double ring_contrast(const Story& story, const StoryTile& tile, DpadPosition d){
    int16_t from[AutoStoryPlace::CELLS_X * AutoStoryPlace::CELLS_Y];
    if (!AutoStoryPlace::view_from(
        maps_of(story), from, story.script.map_names[tile.map], tile.x, tile.y
    )){
        return 0;
    }
    double sum = 0;
    int count = 0;
    for (int y = 8; y < 12; y++){
        for (int x : {13, 16}){
            const int a = from[y * AutoStoryPlace::CELLS_X + x];
            const int b = from[(y + dpad_y(d)) * AutoStoryPlace::CELLS_X + x + dpad_x(d)];
            if (a >= 0 && b >= 0){
                sum += std::abs(a - b);
                count++;
            }
        }
    }
    return count == 0 ? 0 : sum / count;
}



//  ----------------------------------------------------------------- the walk

class Walker{
public:
    //  "train": wild Pokemon are fought, not run away from.
    Walker(Story& p_story, const char* p_where, bool p_train = false)
        : story(p_story), where(p_where), train(p_train)
    {}

    enum class Result{
        THERE,          //  On the tile, or as near as someone in the way lets.
        SCENE,          //  A scene started at the end of the walk.
        WARPED,         //  The door or cave at the end of the walk took the player.
        BATTLE,         //  A battle was fought (only with stop_after_battle).
    };
    struct Goal{
        StoryTile tile;
        DpadPosition direction = DPAD_NONE;
        RunKind kind = RunKind::WALK;
        bool may_run = false;
        //  The last run of a leg with a scene / a warp at its end.
        bool scene_at_end = false;
        bool warp_at_end = false;
        //  The direction of the run after it (someone may stand on "tile").
        DpadPosition next = DPAD_NONE;
        bool stop_after_battle = false;
    };

    void arrive(const StoryTile& expected, bool dark);
    Result walk(const Goal& goal, bool dark);
    void jump(const StoryTile& target, DpadPosition d, bool dark);
    void dismount(const StoryTile& target, DpadPosition d);
    void step_onto_warp(DpadPosition d, bool dark);
    void push_into_warp(DpadPosition d, bool dark);
    void face(DpadPosition d);

    //  The player is on the water.
    bool surfing = false;

private:
    struct Move{
        int tiles = 0;              //  made, as counted
        bool counted = false;       //  the video counted them
        bool changed = false;       //  the picture changed completely
        bool finished = false;      //  the input was held to its end
        std::string video;
        AutoStoryScroll::Screen before;
    };
    Move move(DpadPosition d, int tiles, bool run);
    Move step_in_the_dark(DpadPosition d);
    void look(const StoryTile& from, DpadPosition d, int wanted, const Move& made);

    enum class Event{ NOTHING, BATTLE, WORDS, WARP };
    Event what_happened(bool changed, bool warp_possible);
    //  The picture is another map than the one around "tile".
    bool elsewhere(const AutoStoryScroll::Screen& screen, const StoryTile& tile) const;
    bool scene_began(const Goal& goal, Event event) const;
    bool deal_with(Event event);
    bool walk_around(const Goal& goal, int along);

    [[noreturn]] void stuck(DpadPosition d, const StoryTile& to){
        story.fail(
            std::string("The player does not move: ") + where + " (" + dpad_name(d) + ", from " +
            story.tile_name(story.at) + " to " + story.tile_name(to) + ")."
        );
    }

    Story& story;
    const char* where;
    const bool train;
    //  How bright black is in the dark, on this capture card.
    double dark_level = BLACK_AT_MOST;
    //  what_happened() saw a black picture.
    bool went_black = false;
};


//  At the start of the walks the right tile fits 0.77 and more (with two
//  MACHOKE in the picture) where it is not dark. Another map of the story fits
//  less than 0.5 in 87 of 100 places, half of them less than 0.31.
bool Walker::elsewhere(const AutoStoryScroll::Screen& screen, const StoryTile& tile) const{
    VideoSnapshot frame = story.snapshot();
    if (!frame || battle_shown(*frame.frame, story.game) || words_shown(*frame.frame, story.game) ||
        dark_picture(story, screen, tile)
    ){
        return false;
    }
    const AutoStoryPlace::Place place = AutoStoryPlace::find_place(
        maps_of(story), screen, story.script.map_names[tile.map], tile.x, tile.y, 5
    );
    return place.known && place.best < 0.5;
}


//  See where the player stands at the start of a walk. After a warp the
//  player may still be walking out of the door: until the picture shows the
//  tile the route starts from, a few seconds at most.
void Walker::arrive(const StoryTile& expected, bool dark){
    if (story.at == expected && story.just_seen){
        return;
    }
    const StoryTile believed = story.at.known() && story.at.map == expected.map ? story.at : expected;
    if (dark){
        if (!story.at.known()){
            //  (Out of a door: Task_ExitDoor, field_screen_effect.c.)
            story.wait(1500ms);
        }
        story.at = believed;
        story.seen_clearly = false;
        return;
    }
    const WallClock deadline = current_time() + (story.at.known() ? 1500ms : 4000ms);
    AutoStoryScroll::Screen screen;
    AutoStoryPlace::Place place;
    StoryTile last;
    bool fitted = false;
    while (true){
        still_picture(story, screen, 1500ms);
        place = AutoStoryPlace::find_place(
            maps_of(story), screen, story.script.map_names[expected.map], expected.x, expected.y, 5
        );
        if (place.clear){
            const StoryTile seen{expected.map, expected.x + place.x, expected.y + place.y};
            if (seen == expected || seen == last){
                story.at = seen;
                story.seen_clearly = true;
                story.just_seen = true;
                if (seen != expected){
                    story.log(
                        std::string("The walk ") + where + " starts from " + story.tile_name(expected) +
                        ", but the player stands on " + story.tile_name(seen) + ": " + place.summary(),
                        COLOR_ORANGE
                    );
                }
                return;
            }
            last = seen;
        }
        //  Where the rooms are alike (Petalburg's Gym) or much is in the way,
        //  waiting makes it no clearer: twice the best place is the right one.
        //  (Never another one than that: among rooms that are alike, one five
        //  tiles beside the player has fitted best.)
        const bool fits = believed == expected && place.x == 0 && place.y == 0 && place.best >= 0.7;
        if (current_time() >= deadline || (fits && fitted)){
            break;
        }
        fitted = fits;
        story.wait(300ms);
    }
    story.log(std::string("The picture does not tell the tile at the start of ") + where + ": " + place.summary());
    if (elsewhere(screen, believed) && story.began_elsewhere.insert(where).second){
        story.fail(
            std::string("The player is not at the start of ") + where + ", " + story.tile_name(believed) +
            ", but on another map."
        );
    }
    story.at = believed;
    story.seen_clearly = false;
}


//  One held input of "tiles" steps, from a standstill, counted by the
//  scrolling of the map.
Walker::Move Walker::move(DpadPosition d, int tiles, bool run){
    Move ret;
    if (!story.just_seen){
        still_picture(story, ret.before, 1000ms);
    }else if (VideoSnapshot frame = story.snapshot()){
        ret.before = sample_game(*frame.frame);
    }
    //  Single steps are walked: their presses are timed for walking.
    run = run && tiles > 1 && !surfing;
    const double frames = surfing ? SURF_FRAMES : run ? RUN_FRAMES : WALK_FRAMES;
    RunTracker tracker(d, frames, AutoStoryScroll::screen_spread(ret.before));
    tracker.plan(tiles * AutoStoryScroll::TILE_PIXELS);
    int stopped = run_until<ProControllerContext>(
        story.console, story.context,
        [&](ProControllerContext& context){
            if (tiles == 1){
                //  Long enough to turn and start the step, too short for a
                //  second one.
                //  (Surfing, not knowing which way they face: short enough
                //  for one step, so it can end with the turn.)
                const double press = surfing
                    ? story.facing == DPAD_NONE || story.facing == d ? 5 : 12
                    : story.facing == DPAD_NONE ? 12 : (story.facing == d ? 10 : 14);
                pbf_press_dpad(context, d, frames_to_ms(press), frames_to_ms(TURN_FRAMES + frames + 6 - press));
                return;
            }
            //  Released halfway through the last step: the player finishes
            //  it and stops. Not knowing which way they face: half a turn.
            const double turn = story.facing == d ? 0 : (story.facing == DPAD_NONE ? TURN_FRAMES / 2 : TURN_FRAMES);
            const double hold = turn + frames * (tiles - 1) + frames / 2;
            if (run){
                pbf_controller_state(context, BUTTON_B, d, {0, 0}, {0, 0}, frames_to_ms(hold));
                pbf_wait(context, frames_to_ms(frames / 2 + 6));
            }else{
                pbf_press_dpad(context, d, frames_to_ms(hold), frames_to_ms(frames / 2 + 6));
            }
        },
        {tracker}
    );
    story.facing = d;
    story.just_seen = false;
    if (stopped < 0 && !tracker.tracker().lost()){
        //  The video is a little behind the game: until the player is seen
        //  to stand.
        tracker.stop_when_still(120ms);
        wait_until(story.console, story.context, 700ms, {tracker});
    }
    const AutoStoryScroll::Tracker& t = tracker.tracker();
    ret.finished = stopped < 0;
    ret.changed = t.lost();
    ret.video = t.summary();
    ret.counted = t.lost() ? t.reliable() : AutoStoryScroll::counts_run(t.lost(), t.reliable(), t.flashes());
    ret.tiles = t.lost() ? t.tiles_up_to_change() : (ret.counted ? t.tiles() : tiles);
    ret.tiles = std::clamp(ret.tiles, 0, tiles + 1);
    return ret;
}


//  One step without Flash. The turn on its own first: a wild battle can
//  start after a turn in place too (field_control_avatar.c), and only the
//  step after it counts.
Walker::Move Walker::step_in_the_dark(DpadPosition d){
    Move ret;
    still_picture(story, ret.before, 800ms);
    dark_level = std::min(dark_level, outside(ret.before).brightness);
    //  (Not knowing which way they face, a tap could be a step: the press
    //  below is long enough for both, and too short for a second step.)
    const bool unknown = story.facing == DPAD_NONE;
    if (story.facing != d && !unknown){
        DarkStepWatcher turned(ret.before, dark_level);
        run_until<ProControllerContext>(
            story.console, story.context,
            [&](ProControllerContext& context){
                pbf_press_dpad(context, d, frames_to_ms(4), frames_to_ms(TURN_FRAMES + 6 - 4));
                pbf_wait(context, 350ms);
            },
            {turned}
        );
        story.facing = d;
        if (turned.lit()){
            ret.changed = true;
            ret.counted = true;
            return ret;
        }
    }
    DarkStepWatcher step(ret.before, dark_level);
    run_until<ProControllerContext>(
        story.console, story.context,
        [&](ProControllerContext& context){
            const double press = unknown ? 12 : 10;
            pbf_press_dpad(context, d, frames_to_ms(press), frames_to_ms(WALK_FRAMES + 6 - press));
            //  A battle shows a moment after the step.
            pbf_wait(context, 450ms);
        },
        {step}
    );
    story.facing = d;
    story.just_seen = false;
    ret.changed = step.lit();
    //  The ground in the circle would have moved by this much; the noise of
    //  a capture card is about 2.
    const double contrast = ring_contrast(story, story.at, d);
    ret.counted = step.moved() >= 5 || contrast >= 12;
    ret.tiles = step.moved() >= 5 || !ret.counted ? 1 : 0;
    ret.video = "ground in the lit circle changed by " + std::to_string((int)step.moved()) +
        " (the map says " + std::to_string((int)contrast) + ")";
    return ret;
}


//  Where the player stands after a move from "from".
void Walker::look(const StoryTile& from, DpadPosition d, int wanted, const Move& made){
    const StoryTile counted = moved(from, d, made.tiles);
    story.at = counted;
    story.seen_clearly = false;
    AutoStoryScroll::Screen screen;
    if (!still_picture(story, screen, 800ms)){
        return;
    }
    AutoStoryPlace::Place place = AutoStoryPlace::find_place(
        maps_of(story), screen, story.script.map_names[from.map], counted.x, counted.y
    );
    StoryTile around = counted;
    if (!place.clear && !made.counted){
        //  Not where the input should have ended: someone in the way may have
        //  stopped the run anywhere.
        double best = place.best;
        //  (To the end of the run, the likeliest place when the count was lost.)
        constexpr int SPAN = 2 * AutoStoryPlace::DEFAULT_REACH;
        for (int tiles = 0; tiles < wanted + SPAN; tiles += SPAN){
            const StoryTile tile = moved(from, d, std::min(tiles, wanted));
            const AutoStoryPlace::Place other = AutoStoryPlace::find_place(
                maps_of(story), screen, story.script.map_names[from.map], tile.x, tile.y
            );
            if (other.clear && other.best > best){
                place = other;
                best = other.best;
                around = tile;
            }
        }
    }
    if (place.clear){
        story.at = StoryTile{from.map, around.x + place.x, around.y + place.y};
        story.seen_clearly = true;
        story.just_seen = true;
        if (story.at != counted){
            story.log(
                std::string("Counted ") + std::to_string(made.tiles) + " of " + std::to_string(wanted) +
                " " + dpad_name(d) + " in " + where + ", but the picture shows " + story.tile_name(story.at) + ": " +
                place.summary() + " - " + made.video,
                COLOR_ORANGE
            );
        }
        return;
    }
    constexpr int COMPARED = 8;
    if (!made.counted || (made.changed && made.tiles < COMPARED)){
        //  Compared with the picture before the move.
        const AutoStoryScroll::TileOffset offset = AutoStoryScroll::tile_offset_along(
            made.before, screen, dpad_x(d), dpad_y(d), std::min(wanted + 1, COMPARED)
        );
        if (offset.clear){
            story.at = moved(from, d, offset.x * dpad_x(d) + offset.y * dpad_y(d));
        }
    }
    story.just_seen = made.counted;
}


//  The player stands where they should not, or the picture changed: a
//  battle, someone's words, or the door that the walk goes to?
Walker::Event Walker::what_happened(bool changed, bool warp_possible){
    const WallClock deadline = current_time() + (changed ? 8000ms : 1500ms);
    WallClock map_since = WallClock::min();
    bool& black = went_black;
    black = false;
    AutoStoryScroll::Screen now;
    while (current_time() < deadline){
        VideoSnapshot frame = story.snapshot();
        if (!frame){
            story.wait(100ms);
            continue;
        }
        if (battle_shown(*frame.frame, story.game)){
            return Event::BATTLE;
        }
        if (words_shown(*frame.frame, story.game)){
            return Event::WORDS;
        }
        const bool still = still_picture(story, now, STILL_AT_SEA);
        if (faded(now)){
            black = true;
            map_since = WallClock::min();
        }else if (!still){
            map_since = WallClock::min();
        }else if (map_since == WallClock::min()){
            map_since = current_time();
        }else if (changed && current_time() - map_since >= 1500ms){
            //  A new map that is up and still for a while: no battle. (The
            //  battle's text box is up as soon as its picture is.)
            return black && warp_possible ? Event::WARP : Event::NOTHING;
        }else if (changed && !black && story.at.known() && current_time() - map_since >= 300ms &&
            AutoStoryPlace::find_place(
                maps_of(story), now, story.script.map_names[story.at.map], story.at.x, story.at.y
            ).clear
        ){
            //  The same map is back, without a fade: a poisoned Pokemon.
            return Event::NOTHING;
        }
    }
    return Event::NOTHING;
}


//  What came up on the last tiles before a scene is the scene, unless it is a
//  wild battle or a call on the PokeNav, or the picture shows that the player
//  is not on the tile yet where the scene starts.
bool Walker::scene_began(const Goal& goal, Event event) const{
    if (event == Event::BATTLE){
        return false;
    }
    VideoSnapshot frame = story.snapshot();
    if (!frame){
        return true;
    }
    const bool words = event == Event::WORDS;
    if (words && story.game == StoryGame::EMERALD && call_shown(*frame.frame)){
        return false;
    }
    const AutoStoryScroll::Screen screen = sample_game(*frame.frame);
    const double there = fit_on_tile(story, screen, goal.tile, words);
    for (int back = 1; back <= 2; back++){
        const double before = fit_on_tile(story, screen, moved(goal.tile, goal.direction, -back), words);
        if (before >= 0.8 && before - there >= 0.02 && 1 - there >= 1.4 * (1 - before)){
            return false;
        }
    }
    return true;
}


//  Fights the battle, or reads the words and fights the battle after them.
//  False: there was no battle.
bool Walker::deal_with(Event event){
    const bool words = event == Event::WORDS;
    if (event != Event::BATTLE && (!words || read_words(story, where))){
        return false;
    }
    story.fight(where, train);
    if (words){
        //  A trainer, who may have come from the side: the player was turned
        //  to them (trainer_see.c, PlayerFaceApproachingTrainer).
        story.facing = DPAD_NONE;
        story.battled_on_way = true;
    }
    return true;
}


//  Someone stands in the way and does not go: a step aside, past them, and
//  the walk goes on from there (it steps back into line by itself).
bool Walker::walk_around(const Goal& goal, int along){
    const StoryTile from = story.at;
    DpadPosition sides[2] = {left_of(goal.direction), opposite(left_of(goal.direction))};
    if (goal.next == sides[1]){
        std::swap(sides[0], sides[1]);
    }
    for (DpadPosition side : sides){
        if (along < 2 && side != goal.next){
            continue;
        }
        Move aside = move(side, 1, false);
        look(from, side, 1, aside);
        if (aside.changed || !(story.at == moved(from, side, 1))){
            if (!(story.at == from)){
                return true;
            }
            continue;
        }
        const int past = std::min(along, 2);
        Move ahead = move(goal.direction, past, false);
        look(moved(from, side, 1), goal.direction, past, ahead);
        const int made = (story.at.x - from.x) * dpad_x(goal.direction) + (story.at.y - from.y) * dpad_y(goal.direction);
        if (made >= past){
            story.log(
                std::string("Walked around someone in the way: ") + dpad_name(side) + ", then " +
                dpad_name(goal.direction) + " (" + where + ").",
                COLOR_ORANGE
            );
            return true;
        }
        //  Not that way.
        while (!(story.at == from)){
            const int back = (from.x - story.at.x) * dpad_x(goal.direction) + (from.y - story.at.y) * dpad_y(goal.direction);
            const StoryTile start = story.at;
            const DpadPosition d = back < 0 ? opposite(goal.direction) : opposite(side);
            Move home = move(d, 1, false);
            look(start, d, 1, home);
            if (story.at == start){
                return false;
            }
        }
    }
    return false;
}


Walker::Result Walker::walk(const Goal& goal, bool dark){
    const DpadPosition d = goal.direction;
    int misses = 0;
    //  Rounds, and talks without a battle, since the player was last nearer to
    //  the tile. Someone's words are no miss, but a script can send the player
    //  back each time (the desk of the Oceanic Museum, after a NO) or not let
    //  go at all (the menu of the POKeNAV's tutorial).
    int nearest = INT_MAX;
    int rounds = 0;
    int talks = 0;
    while (true){
        const StoryTile from = story.at;
        const int vx = goal.tile.x - from.x;
        const int vy = goal.tile.y - from.y;
        const int along = vx * dpad_x(d) + vy * dpad_y(d);
        const int beside = dpad_x(d) != 0 ? vy : vx;
        const int distance = std::abs(vx) + std::abs(vy);
        if (distance < nearest){
            nearest = distance;
            rounds = 0;
            talks = 0;
        }else if (++rounds >= 60 || talks >= 5){
            stuck(d, goal.tile);
        }
        if (along == 0 && beside == 0){
            if (!goal.scene_at_end || story.seen_clearly){
                return Result::THERE;
            }
            //  Something covers the map: the scene, or a call on the tile
            //  before it, with the run taken as made to its end.
            const Event event = what_happened(false, false);
            if (event == Event::NOTHING){
                return Result::THERE;
            }
            if (scene_began(goal, event)){
                return Result::SCENE;
            }
            talks += deal_with(event) ? 0 : 1;
            look(from, d, 0, Move());
            if (story.at == from){
                return Result::THERE;
            }
            continue;
        }
        //  Back into line first; from too far, back.
        DpadPosition way = d;
        int tiles = along;
        if (beside != 0){
            way = dpad_x(d) != 0 ? (beside > 0 ? DPAD_DOWN : DPAD_UP) : (beside > 0 ? DPAD_RIGHT : DPAD_LEFT);
            tiles = 1;
            if (misses % 2 == 1 && along > 0){
                //  Not from here: a tile on.
                way = d;
            }
        }else if (along < 0){
            way = opposite(d);
            tiles = 1;
        }
        if (dark){
            tiles = 1;
        }else if (goal.kind != RunKind::WALK){
            tiles = std::min(tiles, story.seen_clearly ? GRASS_TILES : BLIND_TILES);
        }
        if ((goal.may_run || surfing) && story.facing == DPAD_NONE){
            //  A turn takes as long as a tile when running: one step first,
            //  whose press is right with and without a turn.
            tiles = 1;
        }

        const Move made = dark ? step_in_the_dark(way) : move(way, tiles, goal.may_run && way == d);
        if (made.changed){
            story.at = moved(from, way, std::min(made.tiles, tiles));
            story.just_seen = false;
            story.seen_clearly = false;
            const bool near_end = way == d && made.tiles >= along - 1;
            const Event event = what_happened(true, goal.warp_at_end && near_end);
            if (event == Event::WARP){
                return Result::WARPED;
            }
            AutoStoryScroll::Screen now;
            if (event == Event::NOTHING && went_black && !dark &&
                still_picture(story, now, 1000ms) && elsewhere(now, story.at)
            ){
                //  A door or a hole that the count did not expect yet, or not
                //  at all.
                if (goal.warp_at_end){
                    return Result::WARPED;
                }
                if (goal.scene_at_end){
                    return Result::SCENE;
                }
                story.fail(std::string("The player was taken to another map in ") + where + ": " + made.video);
            }
            if (event == Event::NOTHING){
                story.log(
                    std::string("The picture changed in ") + where + ", and the map is back: " + made.video + ".",
                    COLOR_ORANGE
                );
            }
            if (goal.scene_at_end && near_end && scene_began(goal, event)){
                return Result::SCENE;
            }
            const bool battle = deal_with(event);
            talks += event == Event::WORDS && !battle ? 1 : 0;
            if (!dark){
                //  (The count up to the change can be a tile off.)
                Move rest = made;
                if (event == Event::NOTHING){
                    //  The player walked on under it.
                    rest.tiles = made.finished ? tiles : made.tiles;
                    rest.counted = false;
                }
                look(from, way, tiles, rest);
            }
            if (battle && event == Event::WORDS && goal.kind == RunKind::APPROACH){
                story.battled_on_approach = true;
                return Result::THERE;
            }
            if (battle && goal.stop_after_battle){
                return Result::BATTLE;
            }
            misses = event != Event::NOTHING || !(story.at == from) ? 0 : misses + 1;
            if (misses >= 7){
                stuck(way, goal.tile);
            }
            continue;
        }

        if (dark){
            story.at = moved(from, way, made.tiles);
        }else{
            look(from, way, tiles, made);
        }
        if (story.at == moved(from, way, tiles)){
            misses = 0;
            continue;
        }

        //  Short, too far, or not moved at all.
        const int got = (story.at.x - from.x) * dpad_x(way) + (story.at.y - from.y) * dpad_y(way);
        misses = got > 0 ? 0 : misses + 1;
        story.log(
            std::string("Made ") + std::to_string(got) + " of " + std::to_string(tiles) + " " + dpad_name(way) +
            " in " + where + ", now on " + story.tile_name(story.at) + " (" + made.video + ").",
            COLOR_ORANGE
        );
        //  A trainer who saw the player comes up first, then talks.
        const bool near_end = goal.scene_at_end && way == d && along - got <= 1;
        Event event = what_happened(false, false);
        if (event == Event::NOTHING && near_end){
            //  A scene can take longer to begin.
            event = what_happened(false, false);
        }
        if (event != Event::NOTHING){
            if (near_end && scene_began(goal, event)){
                return Result::SCENE;
            }
            story.just_seen = false;
            const bool battle = deal_with(event);
            talks += event == Event::WORDS && !battle ? 1 : 0;
            if (battle && event == Event::WORDS && goal.kind == RunKind::APPROACH){
                story.battled_on_approach = true;
                return Result::THERE;
            }
            if (battle && goal.stop_after_battle){
                return Result::BATTLE;
            }
            misses = 0;
            continue;
        }
        if (misses == 0){
            continue;
        }
        if (misses >= 7){
            stuck(way, goal.tile);
        }
        if (misses >= 3 && !dark && way == d && beside == 0 && walk_around(goal, along)){
            if (along < 2){
                //  Past the one who stands on the tile itself: the next run
                //  goes on from here.
                return Result::THERE;
            }
            misses = 0;
            continue;
        }
        //  (A box that no detector knows, a menu.)
        if (misses >= 2){
            story.press(BUTTON_B, 100ms, 400ms);
        }
        //  Someone who walks around is gone in a moment.
        story.wait(700ms);
    }
}


//  Over a ledge: one input, two tiles.
void Walker::jump(const StoryTile& target, DpadPosition d, bool dark){
    for (int attempt = 0; attempt < 4; attempt++){
        const StoryTile from = story.at;
        const double turn = story.facing == d ? 0 : TURN_FRAMES;
        Move made;
        const bool stood = still_picture(story, made.before, 800ms) && !faded(made.before);
        story.dpad(d, frames_to_ms(turn + 8), frames_to_ms(JUMP_FRAMES + 10));
        story.facing = d;
        made.tiles = 2;
        if (dark){
            story.at = target;
            return;
        }
        look(from, d, 2, made);
        if (story.at == target && story.seen_clearly){
            return;
        }
        const Event event = what_happened(false, false);
        if (event != Event::NOTHING){
            //  It came with the landing, or with the step before the jump: then
            //  the picture did not stand still before the press.
            deal_with(event);
            made.tiles = stood ? 2 : 0;
            look(from, d, 2, made);
        }
        if (story.at == target){
            return;
        }
        story.log(
            std::string("The jump did not end on ") + story.tile_name(target) + " but on " + story.tile_name(story.at) +
            " (" + where + ").", COLOR_ORANGE
        );
        const int along = (target.x - story.at.x) * dpad_x(d) + (target.y - story.at.y) * dpad_y(d);
        if (along < 2){
            //  Jumped, and more: the next run takes it from here.
            return;
        }
        if (along > 2){
            Goal back;
            back.tile = moved(target, d, -2);
            back.direction = d;
            walk(back, dark);
        }
    }
    stuck(d, target);
}


//  From the water onto the land: a jump of one tile, which the game does by
//  itself when the player goes on.
void Walker::dismount(const StoryTile& target, DpadPosition d){
    for (int attempt = 0; attempt < 4; attempt++){
        const StoryTile from = story.at;
        Move made;
        still_picture(story, made.before, 800ms);
        const double press = TURN_FRAMES + 6;
        story.dpad(d, frames_to_ms(press), frames_to_ms(WALK_FRAMES + JUMP_FRAMES + 10 - press));
        story.facing = d;
        made.tiles = 1;
        look(from, d, 1, made);
        if (story.at == target && story.seen_clearly){
            return;
        }
        const Event event = what_happened(false, false);
        if (event != Event::NOTHING){
            deal_with(event);
            look(from, d, 1, made);
        }
        if (story.at == target){
            return;
        }
        story.log(
            std::string("Not on land on ") + story.tile_name(target) + " but on " + story.tile_name(story.at) +
            " (" + where + ").", COLOR_ORANGE
        );
        if ((target.x - story.at.x) * dpad_x(d) + (target.y - story.at.y) * dpad_y(d) < 0){
            //  On land, and further: the next run takes it from here.
            return;
        }
        if (!(story.at == from)){
            Goal back;
            back.tile = moved(target, d, -1);
            back.direction = d;
            walk(back, false);
        }
    }
    stuck(d, target);
}


//  The last step, onto the warp tile (cave entrance, ladder, hole).
void Walker::step_onto_warp(DpadPosition d, bool dark){
    for (int attempt = 0; attempt < 4; attempt++){
        const StoryTile from = story.at;
        FadeWatcher fade(false);
        story.context.wait_for_all_requests();
        const int ret = run_until<ProControllerContext>(
            story.console, story.context,
            [&](ProControllerContext& context){
                const double press = story.facing == DPAD_NONE ? 12 : (story.facing == d ? 10 : 14);
                pbf_press_dpad(context, d, frames_to_ms(press), frames_to_ms(TURN_FRAMES + WALK_FRAMES + 6 - press));
                pbf_wait(context, 2500ms);
            },
            {fade}
        );
        story.facing = d;
        story.just_seen = false;
        if (ret == 0){
            //  A wild battle starts with a black screen too.
            const Event event = what_happened(true, true);
            if (event != Event::BATTLE){
                return;
            }
            deal_with(event);
        }else{
            deal_with(what_happened(false, false));
        }
        story.log(std::string("No warp after the last step of ") + where + ", trying again.", COLOR_ORANGE);
        if (!dark){
            Move none;
            none.tiles = 0;
            look(from, d, 1, none);
            Goal again;
            again.tile = from;
            again.direction = d;
            walk(again, dark);
        }
    }
    story.fail(std::string("Stepping onto the warp did not warp: ") + where +
        ". The player is probably not where the route expects.");
}


//  A door, a mat or stairs: held toward it until the picture fades. Then let
//  go: held on, the player would walk back out.
void Walker::push_into_warp(DpadPosition d, bool dark){
    for (int attempt = 0; attempt < 4; attempt++){
        FadeWatcher fade(false);
        story.context.wait_for_all_requests();
        const int ret = run_until<ProControllerContext>(
            story.console, story.context,
            [&](ProControllerContext& context){
                pbf_press_dpad(context, d, 2000ms, 0ms);
            },
            {fade}
        );
        story.facing = d;
        story.just_seen = false;
        if (ret == 0){
            const Event event = what_happened(true, true);
            if (event != Event::BATTLE){
                return;
            }
            deal_with(event);
            continue;
        }
        deal_with(what_happened(false, false));
        story.log(std::string("No warp at the end of ") + where + ", trying again.", COLOR_ORANGE);
        story.press(BUTTON_B, 100ms, 500ms);
        if (!dark){
            //  Not in front of it after all?
            const StoryTile from = story.at;
            Move none;
            look(from, d, 0, none);
            if (!(story.at == from)){
                Goal again;
                again.tile = from;
                again.direction = d;
                walk(again, dark);
            }
        }
    }
    story.fail(std::string("No warp at the end of ") + where +
        ": the player is probably not where the route expects (someone in the way?).");
}


//  A tap turns without a step.
void Walker::face(DpadPosition d){
    if (story.facing != d){
        story.dpad(d, frames_to_ms(3), 300ms);
        story.facing = d;
    }
}


}   //  namespace



bool wait_fade(Story& story, Milliseconds start){
    FadeWatcher begins(false);
    if (wait_until(story.console, story.context, start, {begins}) < 0){
        return false;
    }
    FadeWatcher over(true);
    wait_until(story.console, story.context, 10000ms, {over});
    story.place_unknown();
    return true;
}


bool read_words(Story& story, const char* where){
    story.log(std::string("Someone talks on the way: ") + where, COLOR_BLUE);
    const WallClock deadline = current_time() + 60000ms;
    WallClock last_words = current_time();
    WallClock last_change = last_words;
    AutoStoryScroll::Screen now;
    //  No battle after the words. A black picture of a second or more in
    //  between: the starter fainted from poison, and the player is in front of
    //  the last nurse now (field_poison.c; overworld.c, CB2_WhiteOut: 120
    //  frames). Nobody who talks on the way takes the player elsewhere.
    WallClock black_since = WallClock::max();
    Milliseconds longest_black = 0ms;
    auto no_battle = [&]{
        if (longest_black >= 1000ms){
            story.battle_lost = true;
            story.fail(std::string("The starter fainted from poison (whited out) in: ") + where);
        }
        return true;
    };
    while (current_time() < deadline){
        VideoSnapshot frame = story.snapshot();
        if (!frame){
            story.wait(100ms);
            continue;
        }
        if (battle_shown(*frame.frame, story.game)){
            return false;
        }
        if (words_shown(*frame.frame, story.game)){
            story.press(BUTTON_B, 100ms, 250ms);
            last_words = last_change = current_time();
            continue;
        }
        //  Between the words and the text box of a battle: flashes, a
        //  transition and a black picture, 3 to 5 seconds together. No battle:
        //  the map stands still. (Not where ash falls. In the dark, a
        //  transition is not seen until it reaches the lit circle.)
        const bool still = still_picture(story, now, STILL_AT_SEA);
        const bool black = faded(now);
        if (black){
            black_since = std::min(black_since, current_time());
            longest_black = std::max(
                longest_black, std::chrono::duration_cast<Milliseconds>(current_time() - black_since)
            );
        }else{
            black_since = WallClock::max();
        }
        const Milliseconds enough = outside(now).brightness > BLACK_AT_MOST ? 1500ms : 3500ms;
        if (!still || black){
            last_change = current_time();
        }
        if (current_time() - last_change >= enough || (!black && current_time() - last_words >= 6000ms)){
            return no_battle();
        }
    }
    return no_battle();
}


StoryTile walk_leg(Story& story, int32_t index){
    const PokemonFRLG::StoryScript& script = story.script;
    const StoryLeg& leg = script.leg(index);
    const StoryRun* runs = script.leg_runs(leg);
    story.log(std::string("Walk: ") + leg.name + " from " + script.leg_start(leg));

    Walker walker(story, leg.name);
    const StoryTile start{leg.start_map, leg.start_x, leg.start_y};
    if (leg.start_facing != DPAD_NONE && story.facing == DPAD_NONE && !story.at.known()){
        //  (Not after a trainer, who may have come from any side: the route
        //  only has the direction of the walk to them.)
        story.facing = leg.start_facing;
    }
    story.battled_on_way = false;
    story.battled_on_approach = false;
    if (!(start == story.planned)){
        story.at = StoryTile();
        story.just_seen = false;
    }
    story.planned = start;
    for (uint16_t r = 0; r < leg.run_count; r++){
        story.planned = moved(story.planned, runs[r].direction, runs[r].count * (runs[r].kind == RunKind::JUMP ? 2 : 1));
    }
    bool dark = leg.dark;
    walker.arrive(start, dark);
    if (!dark && !story.seen_clearly){
        //  Gyms can be dark too (Dewford), and light up on the way.
        AutoStoryScroll::Screen screen;
        still_picture(story, screen, 500ms);
        dark = dark_picture(story, screen, story.at);
        if (dark){
            story.log(std::string("It is dark here: one step at a time. ") + leg.name);
        }
    }

    StoryTile tile = start;
    for (uint16_t r = 0; r < leg.run_count; r++){
        const StoryRun& run = runs[r];
        const bool last = r + 1 == leg.run_count;
        switch (run.kind){
        case RunKind::JUMP:
            for (int k = 0; k < run.count; k++){
                tile = moved(tile, run.direction, 2);
                walker.jump(tile, run.direction, dark);
            }
            continue;
        case RunKind::WALK:
        case RunKind::CHECKED:
        case RunKind::CHECKED_TRAINER:
        case RunKind::APPROACH:
        case RunKind::BACK:
            walker.surfing = false;
            break;
        case RunKind::SURF:
        case RunKind::SURF_CHECKED:
            walker.surfing = true;
            break;
        case RunKind::DISMOUNT:
            tile = moved(tile, run.direction, 1);
            walker.dismount(tile, run.direction);
            walker.surfing = false;
            continue;
        default:
            story.fail(std::string("The program does not do this in this game yet: ") + leg.name);
        }
        const bool onto_warp = last && leg.end == LegEnd::WARP_STEP;
        tile = moved(tile, run.direction, run.count);
        Walker::Goal goal;
        goal.tile = onto_warp ? moved(tile, run.direction, -1) : tile;
        goal.direction = run.direction;
        goal.kind = run.kind;
        goal.may_run = leg.run && !dark;
        goal.scene_at_end = last && leg.end == LegEnd::TRIGGER;
        goal.warp_at_end = last && (leg.end == LegEnd::WARP_PUSH || leg.end == LegEnd::WARP_STEP);
        goal.next = last ? DPAD_NONE : runs[r + 1].direction;
        const Walker::Result result = walker.walk(goal, dark);
        if (result == Walker::Result::WARPED || result == Walker::Result::SCENE){
            story.place_unknown();
            return StoryTile();
        }
        if (story.battled_on_approach){
            //  The trainer came up and stands in the way: the next walk goes
            //  on from here.
            return story.at;
        }
        if (onto_warp){
            walker.step_onto_warp(run.direction, dark);
            story.place_unknown();
            return StoryTile();
        }
    }

    switch (leg.end){
    case LegEnd::WARP_PUSH:
        walker.push_into_warp(leg.push, dark);
        story.place_unknown();
        return StoryTile();
    case LegEnd::TRIGGER:
        story.place_unknown();
        return StoryTile();
    case LegEnd::INTERACT:
        walker.face(leg.face);
        break;
    case LegEnd::STOP:
        if (leg.run_count > 0 && runs[leg.run_count - 1].kind == RunKind::CHECKED_TRAINER){
            //  The trainer comes up now, and the player is turned to them.
            story.facing = DPAD_NONE;
        }
        break;
    case LegEnd::WARP_STEP:
        break;
    }
    return tile;
}


void walk_until_battle(
    Story& story, const StoryTile& first, DpadPosition direction, int tiles, const char* where
){
    Walker walker(story, where, true);
    if (!story.at.known()){
        walker.arrive(first, false);
    }
    const StoryTile end = moved(first, direction, tiles - 1);
    for (int lap = 0; lap < 100; lap++){
        const bool out = lap % 2 == (story.at == end ? 1 : 0);
        Walker::Goal goal;
        goal.tile = out ? end : first;
        goal.direction = out ? direction : opposite(direction);
        goal.kind = RunKind::CHECKED;
        goal.stop_after_battle = true;
        if (walker.walk(goal, false) == Walker::Result::BATTLE){
            return;
        }
    }
    story.fail(std::string("No wild Pokemon came in 100 walks through the grass: ") + where);
}

void walk_line_to(Story& story, const StoryTile& tile, const char* where, bool train){
    Walker walker(story, where, train);
    if (!story.at.known()){
        walker.arrive(tile, false);
    }
    Walker::Goal goal;
    goal.tile = tile;
    const int dx = tile.x - story.at.x;
    const int dy = tile.y - story.at.y;
    if (dx == 0 && dy == 0){
        return;
    }
    goal.direction = std::abs(dx) >= std::abs(dy) ? (dx > 0 ? DPAD_RIGHT : DPAD_LEFT) : (dy > 0 ? DPAD_DOWN : DPAD_UP);
    goal.kind = RunKind::CHECKED;
    walker.walk(goal, false);
}


}
}
}

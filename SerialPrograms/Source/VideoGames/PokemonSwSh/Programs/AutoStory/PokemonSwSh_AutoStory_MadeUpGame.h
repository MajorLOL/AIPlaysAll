/*  PokemonSwSh AutoStory: a made-up game for the tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A flat world with walls, texts, doors and battles, and the X menu. Its clock
 *  only runs while the steps press or wait.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStory_MadeUpGame_H
#define PokemonAutomation_PokemonSwSh_AutoStory_MadeUpGame_H

#include <functional>
#include <map>
#include <string>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Tests/ImageUnitTest.h"
#include "PokemonSwSh_AutoStoryBackend.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{
namespace StoryTests{


enum class Showing{
    TITLE,
    WORLD,
    X_MENU,
    OPTIONS,
    //  Another tile of the X menu.
    PAGE,
    SAVE_PROMPT,
    SAVING,
    TEXT,
    FADE,
    WHITE_FADE,
    BATTLE,
    MOVES,
    //  Nothing that the readers know.
    UNKNOWN,
};

//  Something happens where the player walks into it.
struct Trigger{
    double x0, y0, x1, y1;
    Showing what;
    //  Of a text.
    size_t boxes = 1;
    //  Turns of a battle that is fought, or 0: it lets the player run.
    size_t turns = 0;
    bool used = false;
};
struct Wall{
    double x0, y0, x1, y1;
};
//  Its banner shows for 4 seconds, half a second after the player comes in.
struct Area{
    double x0, y0, x1, y1;
    std::string name;
};

class MadeUpGame : public SwShStoryBackend{
public:
    MadeUpGame(CancellableScope& scope)
        : m_scope(scope)
    {}

    //  The world, in milliseconds of walking: x to the east, y to the north.
    double x = 0;
    double y = 0;
    //  The way the player looks, clockwise from north. 150 ms of the stick
    //  or less only turns them.
    double facing = 0;
    //  The way the camera looks. "Up" of the stick goes there.
    double camera = 0;
    //  Battles leave the camera behind the player.
    bool free_camera = false;
    std::vector<Wall> walls;
    std::vector<Trigger> triggers;
    std::vector<Area> areas;

    //  How a walk shows on a console: a frame every so often, that much later
    //  than it happened, and none in the last moment of a hold.
    Milliseconds frame_gap = Milliseconds(60);
    Milliseconds frame_delay = Milliseconds(0);
    Milliseconds unseen_end = Milliseconds(0);
    void like_a_console(){
        frame_gap = Milliseconds(66);
        frame_delay = Milliseconds(100);
        unseen_end = Milliseconds(130);
    }

    Showing showing = Showing::WORLD;
    size_t boxes = 0;
    size_t turns = 0;
    size_t slot = 0;
    size_t move = 0;
    //  A move without PP.
    std::optional<size_t> empty_move;
    //  Whether the cursor in the list of moves can be read.
    bool reads_moves = true;
    //  What shows after the last move of a battle: the empty bar of the one who
    //  lost it, and the texts that say so. Or nothing of it.
    bool loses = false;
    bool shows_bars = true;
    bool shows_texts = false;
    size_t end_boxes = 2;
    //  After a battle that was fought, once the player can walk.
    std::function<void(bool lost)> battle_over;
    //  What the player has to do next. Empty: the X menu does not say it.
    std::string goal;
    //  What the save screen calls the place of the player. Empty: it cannot be
    //  read.
    std::string place;
    //  What A does in front of the player.
    std::function<void()> talk;

    //  The first of the party, in the list that Pokemon of the X menu opens. The
    //  level 0 cannot be read.
    size_t lead_level = 0;
    double lead_hp = 1;

    size_t tile = 0;
    size_t options_tile = 7;
    size_t option_row = 0;
    std::map<size_t, StoryOptionsColumn> options;

    bool on_bike = false;
    //  Times the speed of walking.
    double bike_speed = 1;
    size_t saves = 0;
    //  The game takes no button for this long after a save.
    Milliseconds deaf_after_save = Milliseconds(900);
    size_t fled = 0;
    std::vector<size_t> moves_used;
    std::vector<std::string> lines;

    //  For the walks without a route: after each step of the player in the world.
    std::function<void()> on_step;
    //  The picture moves by itself until then: the player climbs.
    Milliseconds climbs_until = Milliseconds(0);
    //  0 to 1: how much a walk and the way it shows differ from the stick.
    double noise = 0;
    uint32_t seed = 1;
    //  0 to 1.
    double random();

    //  The save is loaded, so the banner of the area shows again.
    void load();
    void start(const Trigger& trigger);
    //  A text of so many boxes, anywhere.
    void start_text(size_t text_boxes);
    //  A battle of so many turns, or 0: it lets the player run.
    void start_battle(size_t battle_turns);

    virtual void press(Button button, Milliseconds hold, Milliseconds release) override;
    virtual void dpad(DpadPosition direction, Milliseconds hold, Milliseconds release) override;
    virtual void stick(double degrees, Milliseconds duration, Milliseconds release, Pokemon::StoryPace) override;
    virtual void wait(Milliseconds duration) override;
    virtual ScreenObservation observe() override{
        return {};
    }
    virtual VideoSnapshot read_frame() override{
        return {};
    }
    virtual StoryScreen read_screen() override;
    virtual StoryNewGameScreen read_new_game_screen() override{
        return {};
    }
    virtual bool hold_stick(
        double degrees, Milliseconds duration,
        const std::function<bool(const StoryWalkFrame& frame)>& stop
    ) override;
    virtual bool watch(Milliseconds duration, const std::function<bool(const StoryWalkFrame& frame)>& stop) override;
    virtual void turn_camera(double x, Milliseconds hold, Milliseconds release) override;
    virtual std::optional<size_t> read_move_slot() override;
    virtual BattleView read_battle() override;
    virtual std::string read_text_box() override;
    virtual StoryGoal read_goal() override;
    virtual std::string read_save_place() override{
        return showing == Showing::SAVE_PROMPT ? place : "";
    }
    virtual std::vector<std::string> read_map_places() override{
        return {};
    }
    virtual std::optional<size_t> read_lead_level() override;
    virtual std::optional<StoryAreaBanner> read_area_banner() override;
    virtual std::string read_area_name() override;
    virtual WallClock now() override{
        return WallClock::min() + m_now;
    }
    virtual void log(std::string_view line) override{
        lines.emplace_back(line);
    }
    virtual CancellableScope& scope() override{
        return m_scope;
    }

protected:
    //  Of the game's clock.
    Milliseconds time() const{
        return m_now;
    }
    virtual void pass(Milliseconds duration);

private:
    bool blocked(double at_x, double at_y) const;
    void walk(double dx, double dy);
    //  Moves the player for one step of the clock.
    void step(double degrees, double ms);
    void on_button(Button button);

    CancellableScope& m_scope;
    Milliseconds m_now = Milliseconds(0);
    Milliseconds m_shown_at = Milliseconds(0);
    Milliseconds m_deaf_until = Milliseconds(0);
    bool m_back_to_moves = false;
    //  The last move of a battle was made, and its texts show.
    bool m_battle_ends = false;
    //  The area that the player is in, and since when.
    std::string m_area;
    Milliseconds m_area_since = Milliseconds(0);
};


std::string text_of(const StoryResult& result);
std::string code_of(const StoryResult& result);

//  Its name in the list of tests: "PokemonSwSh::AutoStory - <name>".
class Test : public UnitTest{
public:
    using Check = std::function<UnitTestResult(CancellableScope& scope)>;
    Test(const std::string& name, Check check)
        : UnitTest("PokemonSwSh::AutoStory - " + name)
        , m_check(std::move(check))
    {}
    //  Its pictures also in the colors of other capture cards.
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        return run_with_test_image_distortions(logger, scope, name(), [&]{ return m_check(scope); });
    }
private:
    Check m_check;
};

//  Where the CI puts dayfine's frames of a Switch (GamePilot, MIT), with its
//  last slash: "menus", "pens", ... For load_test_image(). None: they are not
//  there.
std::optional<std::string> frames_folder(const std::string& name);
//  The names of the files in it.
std::vector<std::string> files_in(const std::string& folder);



}
}
}
}
#endif

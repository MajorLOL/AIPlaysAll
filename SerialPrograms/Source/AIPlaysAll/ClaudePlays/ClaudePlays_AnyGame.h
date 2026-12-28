/*  AIPlaysAll AI Plays: any game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The tools for a game the program has no routines for: Claude looks at
 *  the screen, has text read from it, and works the controller.
 *
 *  -   "look" sends a picture of the screen or of a part of it, "read_text"
 *      the text the program reads there (the OCR of the other programs):
 *      text costs a fraction of a picture's tokens, and reads better than
 *      small print in a small picture.
 *
 *  -   "press", "hold" and "mash" work the controller, "wait" waits for a
 *      time, until the picture is still, or until it changes.
 *
 *  -   Every result ends with what the program sees without help: how much
 *      of the picture changed through the action, and whether it still
 *      moves. That tells whether a press did anything, for a few tokens.
 *      An action that leaves the same screen as it was again and again is
 *      told too (ClaudePlays_Tries.h), and so are the same actions round
 *      and round (ClaudePlays_Rounds.h).
 *
 *  -   Where the game's other programs have a routine to save the game, and
 *      the user allows saving, it is a tool too.
 *
 *  The console is behind an interface (PlayConsole), so that all of this
 *  runs in a test with a made-up console.
 *
 *  No Qt in this header: programs of the games include it.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_AnyGame_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_AnyGame_H

#include <stdint.h>
#include <chrono>
#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "Common/Cpp/Time.h"
#include "ClaudePlays_Engine.h"
#include "ClaudePlays_Games.h"
#include "ClaudePlays_Consoles.h"

namespace PokemonAutomation{

class ImageViewRGB32;
struct ProgramInfo;
class VideoStream;
enum class Language;
template <typename ControllerType> class ControllerContext;
namespace NintendoSwitch{
    class ProController;
}

namespace AIPlaysAll{
namespace ClaudePlays{

class GameBus;
class GameExpert;


//  The controller of a session, as Claude knows it.
struct PadLayout{
    //  For Claude: "a Nintendo Switch Pro Controller".
    std::string name;
    //  Its buttons by the names Claude uses, UP, DOWN, LEFT and RIGHT
    //  included. Without HOME.
    std::vector<std::string> buttons;
    //  What "hold" calls its sticks: "left_stick" and "right_stick", or one
    //  "stick".
    std::vector<std::string> sticks;
    //  UP, DOWN, LEFT and RIGHT are a short push of the (first) stick: the
    //  controller has no d-pad.
    bool directions_are_stick = false;
    //  For Claude: the console it plays on, "a real Nintendo Switch".
    std::string console = "a real Nintendo Switch";
    //  For Claude: which button is usually yes and which no.
    std::string yes_no = "On a Switch, A is usually yes and B usually no or back.";
    //  It has a button for the console's menu (HOME; on a PlayStation the
    //  PS button). The original Xbox has none.
    bool has_home = true;
    //  For the AI: how the program sees the game.
    std::string seen_by = "sees the console's screen through a capture card";

    bool has_button(const std::string& button) const;
};
const PadLayout& pro_controller_layout();
const PadLayout& right_joycon_layout();
//  A PlayStation 3 controller: CROSS, CIRCLE, SQUARE, TRIANGLE, L1 to R3,
//  START, SELECT and the d-pad. HOME is its PS button.
const PadLayout& ps3_controller_layout();
//  An original Xbox controller: A, B, X, Y, WHITE, BLACK, LT, RT, START,
//  BACK, LSTICK, RSTICK and the d-pad. No HOME.
const PadLayout& xbox_controller_layout();
//  The pads of the retro consoles, through a BlueRetro adapter, by their own
//  names. None has HOME. The PlayStation and the PlayStation 2: those of the
//  PlayStation 3. The GameCube: A, B, X, Y, Z, L, R, START, the stick and the
//  C stick. The Nintendo 64: A, B, Z, L, R, START, C_UP to C_RIGHT and one
//  stick. The Dreamcast: A, B, X, Y, L, R, START and one stick.
const PadLayout& ps1_controller_layout();
const PadLayout& ps2_controller_layout();
const PadLayout& gamecube_controller_layout();
const PadLayout& n64_controller_layout();
const PadLayout& dreamcast_controller_layout();
//  An Xbox 360 controller: A, B, X, Y, LB, RB, LT, RT, START, BACK, the
//  sticks and the d-pad; HOME is its Guide button.
const PadLayout& xbox360_controller_layout();
//  A PlayStation 4 or 5 controller: as the PlayStation 3's, with OPTIONS and
//  SHARE for START and SELECT; HOME is the PS button. No touchpad.
const PadLayout& ps4_controller_layout();
//  An Xbox One or Series controller: as the Xbox 360's, with MENU and VIEW
//  for START and BACK. No HOME (Remote Play does not pass it on).
const PadLayout& xboxone_controller_layout();
//  A keyboard for an iPhone with Full Keyboard Access: TAB, SHIFT_TAB,
//  SPACE, ENTER, ESCAPE, BACKSPACE and the arrow keys; no sticks. HOME is
//  Command-H, which goes to the home screen.
const PadLayout& iphone_keyboard_layout();
//  The PlayStation Classic's pad: CROSS, CIRCLE, SQUARE, TRIANGLE, L1, R1,
//  L2, R2, START, SELECT and the d-pad. No sticks, no HOME.
const PadLayout& psclassic_controller_layout();
//  The Game Boy that the built-in mGBA plays: A, B, START, SELECT and the
//  d-pad. No console and no capture card, no sticks and no HOME.
const PadLayout& game_boy_layout();
//  The same for a Game Boy Advance: with L and R.
const PadLayout& game_boy_advance_layout();
//  A Nintendo DS in an emulator: with X and Y too. The touch screen is no part of
//  it (ClaudePlays_DualScreen.h).
const PadLayout& nintendo_ds_layout();
//  The layout of a kind of pad.
const PadLayout& pad_layout(PadKind pad);


//  What is held on the controller at one moment.
struct PadInput{
    //  Held together, by the names of PadLayout::buttons (or HOME). With a
    //  d-pad: at most two of its directions, next to each other.
    std::vector<std::string> buttons;
    //  -1 to 1: x to the right, y up. 0, 0: the stick is let go. "stick"
    //  is the first stick of the layout, "stick2" its second.
    double stick_x = 0;
    double stick_y = 0;
    double stick2_x = 0;
    double stick2_y = 0;
};


//  What the routines of a game's other programs work with, on a console with a
//  Pro Controller (PlayConsole::run_routine()).
struct RoutineTools{
    const ProgramInfo& info;
    VideoStream& stream;
    ControllerContext<NintendoSwitch::ProController>& context;
    //  Of the text on the screen.
    Language language;
};


//  The console of a session.
class PlayConsole{
public:
    virtual ~PlayConsole() = default;

    virtual const PadLayout& layout() const = 0;

    //  Holds "input" for "duration", then lets go.
    virtual void hold(const PadInput& input, std::chrono::milliseconds duration) = 0;
    //  Presses one button again and again for "duration".
    virtual void mash(const std::string& button, std::chrono::milliseconds duration) = 0;
    //  Nothing held for "duration".
    virtual void wait(std::chrono::milliseconds duration) = 0;

    //  The picture on the screen once all of the above has been done on the
    //  console: "use" is called with it. False if no video comes in.
    virtual bool screen(const std::function<void(const ImageViewRGB32&)>& use) = 0;
    //  The last screen() gave a picture that came in after it was called. False:
    //  the stream stands still and it was the one of before, so that nobody can
    //  tell what an action did. (Only where a console knows it.)
    virtual bool picture_is_new() const{ return true; }
    //  For measuring (ClaudePlays_Measure.h), on a console that takes a press
    //  ahead of time (a board): the picture as it is now, also while a press
    //  still lasts, and "duration" passing here without a word to the
    //  console. Elsewhere hold() returns once the press is over, and they are
    //  screen() and wait().
    virtual bool screen_now(const std::function<void(const ImageViewRGB32&)>& use){
        return screen(use);
    }
    virtual void let_pass(std::chrono::milliseconds duration){
        wait(duration);
    }
    //  The text in a picture as the program reads it, its lines from top to
    //  bottom.
    virtual std::string read_text(const ImageViewRGB32& picture) = 0;
    //  What the game's own picture readers recognize in a picture, as the end
    //  of "The program sees ...": "the main menu". Empty: nothing, or the
    //  game has no readers. They are a hint beside the picture: they say only
    //  what they know, and can be wrong.
    virtual std::string sees(const ImageViewRGB32& picture){
        (void)picture;
        return std::string();
    }

    //  The game's other programs have a routine that saves the game.
    virtual bool can_save() const{ return false; }
    //  Saves the game with it, and says what came of it.
    virtual PlayResult save_game(){ return PlayResult(); }

    //  Runs "routine", which works the controller by itself and watches the
    //  screen: a battle, a flight (ClaudePlays_ScarletViolet.h). It is stopped
    //  after "limit". A routine that gives up, or that takes too long, is an
    //  error result that says so. Here: this console has none.
    virtual PlayResult run_routine(
        std::chrono::milliseconds limit, const std::function<PlayResult(RoutineTools&)>& routine
    );

    //  What the AI may not do in this game (ClaudePlays_GameRules.h). Whether
    //  the screen has to be read before "button" is pressed, and then why it
    //  may not be pressed on the screen as it is now, as the end of "because
    //  ..." (empty: it may).
    virtual bool checks_button(const std::string& button) const{ (void)button; return false; }
    virtual std::string why_not(const std::string& button){ (void)button; return std::string(); }

    //  Runs "action" (presses, holds, waits, looks) so that the player can
    //  stop it by taking the controller (ClaudePlays_Takeover.h). False
    //  when it was stopped that way, or not started because the player has
    //  the controller: what it held is let go then. A console without a
    //  player who can take over just runs it.
    virtual bool interruptible(const std::function<void()>& action){
        action();
        return true;
    }

    //  Until everything held and pressed so far has been done on the console.
    virtual void settle(){
        screen([](const ImageViewRGB32&){});
    }

    //  An emulator that follows this program. The game's memory
    //  (ClaudePlays_Expert.h). Null: a console, which gives none.
    virtual GameBus* bus(){ return nullptr; }
    //  The game stands still from now on, until the next hold(), mash() or
    //  wait(): the AI thinks as long as it likes, and the enemies wait. False:
    //  this console cannot (a real one).
    virtual bool stand_still(){ return false; }
    //  It goes on by itself again (at the end of a session).
    virtual void run_on(){}
    //  Whether keep_place() and go_back() work here (a built-in emulator).
    virtual bool can_go_back() const{ return false; }
    //  Keeps the game as it is now in place number "slot" (0 to
    //  PLACES - 1), or puts the game back to what was kept there. False: that
    //  did not work.
    static constexpr size_t PLACES = 8;
    virtual bool keep_place(size_t slot){ (void)slot; return false; }
    virtual bool go_back(size_t slot){ (void)slot; return false; }
};


//  What Claude is told about the game.
struct GameFacts{
    //  "Pokemon Scarlet or Violet". Empty: the program does not know which
    //  game is on the screen.
    std::string name;
    //  Its controls and what else helps, as the program knows them.
    std::string notes;
    //  From the user, about the game or this session.
    std::string user_notes;
    //  The language of the text on the screen when it is not English ("Japanese"):
    //  Claude is told, and the program reads text in it (PlayConsole::read_text()).
    //  Empty: English.
    std::string text_language;
    //  Which button is yes and which no, when it is not what the controller
    //  usually has (PadLayout::yes_no): a Japanese PlayStation game
    //  (japanese_yes_no()). Empty: the controller's.
    std::string yes_no;
    //  What the expert of the game says (GameExpert::instructions(), filled in
    //  by AnyGame), and whether it reads the game's memory.
    std::string expert_notes;
    bool expert_reads_memory = false;
};

struct AnyGameOptions{
    //  How large a picture of the whole screen is. A part of the screen is
    //  shown at twice the detail.
    int picture_width = 640;
    int picture_height = 360;
    //  The user lets Claude save the game.
    bool allow_save = false;
    //  The user lets Claude press HOME.
    bool allow_home = false;
    //  The AI that plays is one the user runs (Claude Code or Codex, through
    //  the program's MCP server), not the program's own conversation: it has the
    //  goal from the user already, and nobody starts its conversation over.
    bool external = false;
    //  The console's readers say what they recognize on the screen
    //  (PlayConsole::sees()): Claude is told how much that is worth.
    bool readers = false;
    //  The game stands still while the AI thinks, and goes on for as long as an
    //  action lasts (PlayConsole::stand_still(): only an emulator can).
    bool stand_still = false;
    //  The AI may take its last actions back: before each of them the program
    //  keeps the place (PlayConsole::can_go_back()).
    bool go_back = false;
    //  What the AI may not do, as lines of its instructions
    //  (game_rule_instructions()). Empty: nothing in particular.
    std::string rules;
    //  How presses are played on the console, and how late its picture
    //  comes (ClaudePlays_Consoles.h).
    InputTiming timing;
    //  The shapes the game's picture can have inside the capture besides
    //  filling it: the black around it is left out of what Claude sees.
    //  Empty: the whole capture, always.
    std::vector<double> picture_aspects;
};

//  The tools and the instructions for a controller and these options.
//  "save_routine": the game has a routine to save (PlayConsole::can_save()).
std::vector<PlayTool> any_game_tools(
    const PadLayout& layout, const AnyGameOptions& options, bool save_routine
);
std::string any_game_instructions(
    const PadLayout& layout, const AnyGameOptions& options, const GameFacts& facts, bool save_routine
);

//  How many tokens a picture of this size costs.
int picture_tokens(int width, int height);


//  (Below.)
struct ScreenThumb;
struct ScreenSight;
class Tries;
class Rounds;

class AnyGame : public Game{
public:
    //  "expert": what the program knows of this very game (ClaudePlays_Expert.h).
    //  Null: nothing.
    AnyGame(
        PlayConsole& console, GameFacts facts, AnyGameOptions options,
        std::shared_ptr<GameExpert> expert = nullptr
    );

    virtual std::vector<PlayTool> tools() const override;
    virtual std::string instructions() const override;
    virtual std::string screen() override;
    virtual void ai_thinks() override;
    virtual PlayResult run(const PlayCall& call) override;
    virtual void player_played() override;
    virtual std::string tried() const override;
    virtual std::string advice() const override;
    //  An action that is not one of these tools was done on the console (a
    //  touch): whether it changed anything shows in the next picture.
    void done(const PlayCall& call);

private:
    PlayConsole& m_console;
    GameFacts m_facts;
    AnyGameOptions m_options;
    //  What was tried and changed nothing.
    std::shared_ptr<Tries> m_tries;
    //  The same actions round and round.
    std::shared_ptr<Rounds> m_rounds;
    //  Where the game is in the capture (content_box()).
    PictureBox m_box;
    std::shared_ptr<GameExpert> m_expert;
    //  The AI was told that the memory cannot be read.
    bool m_told_no_memory = false;

    //  A place that was kept before an action of the AI's (its words).
    struct Place{
        size_t slot;
        std::string action;
    };
    //  The oldest first.
    std::deque<Place> m_places;
    size_t m_next_place = 0;

    //  The small picture of the screen, of the game's part of it; and with
    //  it the box looked for again.
    ScreenThumb look_at_screen();
    //  run(), inside PlayConsole::interruptible().
    PlayResult run_on_console(const PlayCall& call);

    //  What the expert says of the game as it is now, as the end of a result.
    //  Empty: nothing.
    std::string knows();
    //  Runs one of the expert's tools.
    PlayResult ask_expert(const PlayCall& call);
    //  The game stands still from here on, if it can and the user wants it to.
    bool stand_still();
    //  The place in front of an action is kept, or not after all: nothing was
    //  done.
    void keep_place(const std::string& action);
    void drop_place();
    //  Puts the game back to before the last "actions" actions, and says what
    //  came of it. False: that did not work.
    bool go_back(size_t actions, std::string& text);
};



//  The screen in small, to tell one picture from another: the average
//  color of each cell of a grid.
struct ScreenThumb{
    static const int WIDTH = 64;
    static const int HEIGHT = 36;
    //  Red, green, blue of each cell, row by row. Empty: no picture.
    std::vector<uint8_t> cells;

    bool valid() const{ return !cells.empty(); }
};
ScreenThumb screen_thumb(const ImageViewRGB32& picture);
//  The part of the cells that differ, 0 to 1. (The noise of a capture card
//  does not make a cell differ.) 1 if one of the two has no picture.
double thumb_difference(const ScreenThumb& first, const ScreenThumb& second);
//  A black screen: a fade, or a scene loading.
bool thumb_is_black(const ScreenThumb& thumb);

//  The screen in more detail, to be sure that it is the same one: a cell of
//  ScreenThumb hides a digit of a number that changed, or the light behind
//  another line of a menu.
struct ScreenSight{
    static const int WIDTH = 256;
    static const int HEIGHT = 144;
    ScreenThumb thumb;
    //  How bright each cell is, row by row. (Fewer cells than pixels: a picture
    //  smaller than this grid has one for each pixel.)
    std::vector<uint8_t> cells;

    bool valid() const{ return thumb.valid() && !cells.empty(); }
};
ScreenSight screen_sight(const ImageViewRGB32& picture);
//  Two pictures of the same screen: no cell differs by more than the video's
//  noise. False if one of the two has no picture.
bool same_sight(const ScreenSight& first, const ScreenSight& second);

//  The screen after an action is the one of before it. "after" and "later": two
//  pictures after it, a moment apart. (Not of a black screen, or without video:
//  there is nothing to see. Nor where something moves by itself.)
bool screen_stayed(const ScreenSight& before, const ScreenSight& after, const ScreenSight& later);
//  A picture of a capture card, by the time it came in, is one of now. The
//  program keeps the last one while the card stands still.
bool is_recent(WallClock taken);

//  What the program says of the screen at the end of a result: "Screen: 22%
//  of the picture differs from before the action; still now." A change of
//  less than a hundredth is said to be small and where it is (the cursor of a
//  menu that moved, a number), not left out: the AI goes by this line to tell
//  whether a press did anything. "before": before the action. "after" and
//  "later": two pictures after it, a moment apart. "acted": something was
//  pressed. "stopped": the game stands still since "later" ("after" can be
//  without a picture then: nobody knows whether anything moved).
std::string screen_line(
    const ScreenThumb& before, const ScreenThumb& after, const ScreenThumb& later, bool acted,
    bool stopped = false
);



}
}
}
#endif

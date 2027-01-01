/*  AIPlaysAll Pokemon Colosseum and Pokemon XD: what is on the screen
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Pokemon Colosseum and Pokemon XD: Gale of Darkness, the two GameCube games
 *  in Orre. Their battles and the desks of their colosseums look alike:
 *  nearly everything is said in a box at the bottom of the picture. So the
 *  programs read that box (OCR) and go by its words. Only which of the four
 *  entries of a menu is chosen comes from the picture itself: the red mark to
 *  the left of it.
 *
 *  The places were measured in videos of both games (December 2026, English),
 *  as parts of the 4:3 picture of the game: OrreView knows where that is in
 *  the picture of the capture card.
 *
 *  OrreRound decides what to press from what was read, for one round of a
 *  colosseum: from the desk through its four battles. It has no controller and
 *  no video, so a test can play a round with it (add_tests_PokemonOrreScreen()).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonOrreScreen_H
#define PokemonAutomation_AIPlaysAll_PokemonOrreScreen_H

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"

namespace PokemonAutomation{
    class ImageViewRGB32;
namespace AIPlaysAll{

struct DqWords;
struct XdEeveeSeen;


enum class OrreGame{
    COLOSSEUM,
    XD,
};

//  What the game runs on: it decides the buttons and where the picture is.
enum class OrreConsole{
    //  "Nintendo GameCube - Nintendo Classics" on the Switch 2.
    GAMECUBE_APP,
    //  A GameCube, with a BlueRetro adapter.
    GAMECUBE,
};


//
//  Where things are
//

class OrreView{
public:
    OrreView(OrreGame game, OrreConsole console);

    //  A capture card shows a GameCube with black borders, or without. Call it
    //  for every picture: what was black in all of them is not the game.
    void look_for_borders(const ImageViewRGB32& screen);

    //  A box of the game's picture (0 to 1), in the picture of the capture card.
    ImageFloatBox box(double x, double y, double width, double height) const;

    ImageFloatBox game() const;             //  All of it.
    ImageFloatBox text() const;             //  The lower part, with the text box and the menus of a battle.
    ImageFloatBox field_menu() const;       //  Pokemon XD: the menu of X, at the right.
    ImageFloatBox move(size_t index) const; //  The moves: top left, top right, bottom left, bottom right.
    ImageFloatBox pp() const;

    //  Which of the four entries of FIGHT / ITEM / POKEMON / CALL or of the
    //  four moves has the red mark. -1: none.
    int chosen(const ImageViewRGB32& screen) const;

private:
    OrreGame m_game;
    double m_left = 0;
    double m_right = 0;
    double m_top = 0;
    double m_bottom = 0;
    bool m_measured = false;
    bool m_fixed = false;
};

//  The Suspend Menu of the GameCube app: which of its six rows is chosen
//  (0: Continue, 1: Load Suspend Point, 2: Create Suspend Point). -1: it is not
//  there. In the whole picture of the Switch.
int suspend_menu_row(const ImageViewRGB32& screen);
//  The list of suspend points next to it is open, and the first one is chosen.
bool suspend_menu_first_slot(const ImageViewRGB32& screen);


//
//  What it says
//

enum class OrreScreen{
    NOTHING,            //  No text.
    OTHER_TEXT,
    COMMAND,            //  FIGHT, ITEM, POKEMON, CALL
    MOVES,              //  The four moves, or whom to use one on: the same text.
    CHOOSE_POKEMON,     //  "Choose a POKEMON."
    SHIFT_MENU,         //  "Do what with ...?" SHIFT, SUMMARY, CANCEL
    DELETE_MOVE,        //  "Delete a move to make room for ...?"
    STOP_LEARNING,      //  "Stop learning ...?"
    EVOLVING,
    DESK,               //  "Would you like to enter the knockout challenge?"
    WON,                //  At the desk, after the last battle.
    LOST,
};
OrreScreen orre_screen(const std::string& text);
//  Only a few letters: that can also be a pattern in the scenery that looks like
//  them. (No text that matters is this short.)
bool orre_is_short(const std::string& text);

//  "phrase" is somewhere in "text", a wrong letter now and then aside.
bool orre_says(const std::string& text, const std::string& phrase);

//  "PP 10/ 15": 10. -1: not there.
int read_orre_pp(const std::string& text);

//  The summary of Pokemon XD, page 1 (ID No. and nature) or page 2 (the
//  stats): fills in what is there.
void read_xd_summary(const std::string& text, XdEeveeSeen& seen);


//
//  What to do
//

enum class OrrePress{
    NOTHING,
    A,
    B,
    UP,
    DOWN,
    LEFT,
    RIGHT,
};
//  Press this, and look again after "wait_ms".
struct OrreStep{
    OrrePress press = OrrePress::NOTHING;
    uint32_t wait_ms = 300;
};

//  What a look at the screen gave.
struct OrreLook{
    std::string text;
    //  Of COMMAND and MOVES.
    int chosen = -1;
    //  Of MOVES.
    std::array<std::string, 4> moves;
    int pp = -1;
};


class OrreRound{
public:
    enum class State{
        AT_THE_DESK,
        FIGHTING,
        WON,
        LOST,
        //  It does not go on: "problem" says what.
        STUCK,
    };

    //  "favourites": the moves to use, the best one first. Of a Pokemon that has
    //  none of them, the move that is chosen already.
    OrreRound(std::vector<DqWords> favourites, WallClock now);
    ~OrreRound();
    //  Without the desk: a battle that begins by itself.
    void begin_fighting(WallClock now);

    OrreStep step(const OrreLook& look, WallClock now);

    State state() const{ return m_state; }
    const std::string& problem() const{ return m_problem; }
    //  How many times a Pokemon was told what to do.
    uint64_t commands() const{ return m_commands; }

private:
    OrreStep command(const OrreLook& look);
    OrreStep moves(const OrreLook& look, WallClock now);
    OrreStep choose_pokemon();
    OrreStep nothing(WallClock now);
    int pick_move(const OrreLook& look) const;
    OrreStep towards(int from, int to);

    std::vector<DqWords> m_favourites;
    State m_state = State::AT_THE_DESK;
    std::string m_problem;
    std::string m_last_text;
    int m_same_text = 0;
    int m_waited = 0;           //  Looks at a text that was not there before.
    uint64_t m_commands = 0;

    WallClock m_since;          //  This state.
    WallClock m_last_progress;
    WallClock m_last_menu_at;
    WallClock m_last_text_at;
    //  A menu of the battle was the last thing that was read.
    bool m_after_menu = false;
    int m_quiet_presses = 0;

    //  The menu with the moves that is open now.
    bool m_picked = false;
    int m_presses = 0;
    int m_directions = 0;
    std::array<bool, 4> m_useless{};
    //  When a Pokemon (by its name) last got this move.
    std::map<std::pair<std::string, int>, WallClock> m_given;

    //  The party, when one has to be sent out.
    int m_choices = 0;
    bool m_moved = false;
    bool m_sent = false;        //  SHIFT was pressed, and not refused.
    bool m_second = false;      //  The other one of the two needs one as well.
    std::optional<WallClock> m_evolving;
};


//  One battle that has begun already, up to and with the words after it. (Of a
//  round of a colosseum the desk says how it ended; of a trainer the battle.)
class OrreBattle{
public:
    enum class State{
        FIGHTING,
        WON,
        LOST,
        //  It is over, and what was read does not say how it ended.
        OVER,
        //  It does not go on: "problem" says what.
        STUCK,
    };

    OrreBattle(std::vector<DqWords> favourites, WallClock now);

    OrreStep step(const OrreLook& look, WallClock now);

    State state() const{ return m_state; }
    //  The words after it have begun.
    bool ended() const{ return m_ended; }
    //  What is on the screen now is not about the battle any more: it is over.
    //  "otherwise": how, when nothing was read about that before.
    void finish(State otherwise);

    const std::string& problem() const{ return m_round.problem(); }
    uint64_t commands() const{ return m_round.commands(); }

private:
    OrreRound m_round;
    State m_state = State::FIGHTING;
    //  What the texts said about the end.
    State m_said = State::OVER;
    bool m_ended = false;
    //  Its text can go away before the end, and a press would stop it.
    bool m_evolving = false;
    WallClock m_last_text_at;
};

//  "TURO grew to Lv. 31!": who, and which level. 0: the text says something else.
int read_orre_level(const std::string& text, std::string& name);


void add_tests_PokemonOrreScreen(UnitTestDatabase& database);



}
}
#endif

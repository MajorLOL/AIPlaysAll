/*  AIPlaysAll Pokemon Colosseum and Pokemon XD: looks and presses
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  OrrePlayer is what the programs of the two GameCube games have in common: it
 *  takes the picture, reads it (OrreView and orre_screen(),
 *  AIPlaysAll_PokemonOrreScreen.h) and presses the buttons of the GameCube
 *  controller, each on its place on the board's controller.
 *
 *  It can also bring the mark of a menu to one of its lines without knowing
 *  what that menu looks like (OrreMenu, AIPlaysAll_PokemonOrreMenu.h).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonOrrePlayer_H
#define PokemonAutomation_AIPlaysAll_PokemonOrrePlayer_H

#include <functional>
#include <string>
#include <vector>
#include "Common/Cpp/Time.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/OCR/OCR_RawTesseractOCR.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "AIPlaysAll_PokemonOrreMenu.h"
#include "AIPlaysAll_PokemonOrreScreen.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
    class SingleSwitchProgramEnvironment;
}
namespace AIPlaysAll{


//  "Pokemon XD" and "Pokemon Colosseum", as in the names of the tiles.
const std::string& orre_game_name(OrreGame game);
//  Without the ends of the lines.
std::string orre_one_line(std::string text);
//  A line with only these words, and the number of them maybe. -1: none.
int orre_line_with(const std::vector<OrreLine>& lines, const std::string& words);
//  The same for a ball in the bag. The name of its pocket, POKe BALLS, is no ball.
int orre_line_of_ball(const std::vector<OrreLine>& lines, const std::string& ball);


class OrrePlayer{
public:
    using Context = NintendoSwitch::ProControllerContext;

    OrrePlayer(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, Context& context,
        OrreGame game, OrreConsole console
    );

    const OrreView& view() const{ return m_view; }
    const VideoSnapshot& screen() const{ return m_screen; }
    OrreGame game() const{ return m_game; }
    NintendoSwitch::SingleSwitchProgramEnvironment& env() const{ return m_env; }
    Context& context() const{ return m_context; }

    //  Takes a new picture.
    bool snapshot();
    //  The text in a part of the last picture.
    std::string read(const ImageFloatBox& box, OCR::PageSegMode mode = OCR::PageSegMode::AUTO) const;
    //  The lines of text in a part of the last picture, each with its place in
    //  the whole picture.
    std::vector<OrreLine> read_lines(const ImageFloatBox& box) const;
    //  Red, green and blue of the game together, 0 (black) to 765.
    double brightness() const;

    //  A new picture, and what the battle says and shows in it.
    OrreLook look();
    //  Takes a new picture: the text of the last look is not there any more.
    bool text_is_gone();

    void do_step(const OrreStep& step, int chosen_before);

    //  Presses it, and is back after "wait" from the moment it is released.
    void press(OrrePress button, Milliseconds wait);
    void press(NintendoSwitch::Button button, Milliseconds wait);
    //  START, and the button that opens the menu of the field (X).
    void press_start(Milliseconds wait);
    void press_menu(Milliseconds wait);
    //  Walks in this direction (y: +1 is away from the player), then presses A.
    void walk(double x, double y, Milliseconds time, Milliseconds wait);
    void use_other_direction(){ m_stick = !m_stick; }

    //  Brings the mark of the menu that is open to a line of it: "pick" says to
    //  which one, or -1. It is there when this is true: the program saw the mark
    //  arrive. It never presses A or B.
    using PickLine = std::function<int(const std::vector<OrreLine>& lines)>;
    bool choose_line(const PickLine& pick, int max_presses = 30);
    //  To the line with these words (orre_line_with()).
    bool choose_words(const std::string& words, int max_presses = 30);

    //  In a battle: the names of the Pokemon, above the text box.
    std::string names_above() const;
    //  ITEM is chosen in the menu of a battle: throws the first of these balls
    //  that is in the bag, at the second opponent if "second_target". What went
    //  wrong, or nothing.
    std::string throw_ball(const std::vector<std::string>& balls, bool second_target, std::string& thrown);

    //  In the GameCube app of the Switch 2: opens the Suspend Menu and brings the
    //  mark to its first suspend point: A loads it then. What went wrong, or
    //  nothing.
    std::string choose_first_suspend_point();

    //  Stops the program when a move to keep was typed wrong, and new moves may
    //  be learned.
    void check_names(const OrreMoveGuard& guard) const;
    //  On "Delete a move to make room for ...?": says yes, and forgets a move
    //  that "guard" lets go. False: nothing was forgotten, and the answer is no.
    bool learn_move(OrreMoveGuard& guard, const std::string& question);

private:
    void direction(NintendoSwitch::DpadPosition dpad, double x, double y, Milliseconds wait);
    int suspend_row();

private:
    NintendoSwitch::SingleSwitchProgramEnvironment& m_env;
    Context& m_context;
    OrreGame m_game;
    OrreConsole m_console;
    OrreView m_view;
    VideoSnapshot m_screen;
    std::string m_last_text;
    bool m_stick = false;
    //  How often the ball that is chosen in the bag could not be seen.
    int m_ball_not_chosen = 0;
    //  The last move that was learned, and when.
    std::string m_learned;
    WallClock m_learned_at;
};



}
}
#endif

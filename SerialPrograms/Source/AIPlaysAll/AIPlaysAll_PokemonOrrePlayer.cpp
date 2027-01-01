/*  AIPlaysAll Pokemon Colosseum and Pokemon XD: looks and presses
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Language.h"
#include "CommonTools/OCR/OCR_PaddleOCR.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "ML/Inference/ML_PaddleOCRPipeline.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "Pokemon/Pokemon_Strings.h"
#include "AIPlaysAll_PokemonOrrePlayer.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;
using namespace Pokemon;
using namespace std::chrono_literals;


namespace{

//  These games run at 30 pictures a second: shorter presses can get lost.
constexpr Milliseconds PRESS(120);

//  The same question so soon after a move was learned: it was not learned.
constexpr auto ASKS_AGAIN = 20s;

}   //  namespace


const std::string& orre_game_name(OrreGame game){
    static const std::string XD = STRING_POKEMON + " XD";
    static const std::string COLOSSEUM = STRING_POKEMON + " Colosseum";
    return game == OrreGame::XD ? XD : COLOSSEUM;
}

std::string orre_one_line(std::string text){
    std::replace(text.begin(), text.end(), '\n', ' ');
    return text;
}

int orre_line_with(const std::vector<OrreLine>& lines, const std::string& words){
    for (size_t c = 0; c < lines.size(); c++){
        std::string letters;
        for (char ch : lines[c].text){
            if (ch < '0' || ch > '9'){
                letters += ch;
            }
        }
        if (letters.size() <= words.size() + 4 && orre_says(letters, words)){
            return (int)c;
        }
    }
    return -1;
}
int orre_line_of_ball(const std::vector<OrreLine>& lines, const std::string& ball){
    for (size_t c = 0; c < lines.size(); c++){
        std::string letters;
        bool number = false;
        for (char ch : lines[c].text){
            number |= ch >= '0' && ch <= '9';
            if (ch >= 'a' && ch <= 'z'){
                letters += (char)(ch - 'a' + 'A');
            }else if (ch >= 'A' && ch <= 'Z'){
                letters += ch;
            }
        }
        if (!number && letters.ends_with("BALLS")){
            continue;
        }
        if (orre_line_with({lines[c]}, ball) >= 0){
            return (int)c;
        }
    }
    return -1;
}


OrrePlayer::OrrePlayer(
    SingleSwitchProgramEnvironment& env, Context& context,
    OrreGame game, OrreConsole console
)
    : m_env(env)
    , m_context(context)
    , m_game(game)
    , m_console(console)
    , m_view(game, console)
{
    if (!snapshot()){
        throw UserSetupError(env.logger(), "There is no picture of the console: check the capture card.");
    }
    //  The first text takes the longest: the model is loaded.
    OCR::ensure_ocr_instances(Language::English, 1);
    read(m_view.text());
}

bool OrrePlayer::snapshot(){
    VideoSnapshot now = m_env.console.video().snapshot();
    if (!now){
        return false;
    }
    m_screen = std::move(now);
    m_view.look_for_borders(*m_screen.frame);
    return true;
}
std::string OrrePlayer::read(const ImageFloatBox& box, OCR::PageSegMode mode) const{
    return OCR::ocr_read(Language::English, extract_box_reference(*m_screen.frame, box), mode);
}
std::vector<OrreLine> OrrePlayer::read_lines(const ImageFloatBox& box) const{
    const ImageViewRGB32 image = extract_box_reference(*m_screen.frame, box);
    const double width = (double)std::max<size_t>(image.width(), 1);
    const double height = (double)std::max<size_t>(image.height(), 1);

    std::vector<OrreLine> ret;
    ML::PaddleOCRPipeline& reader = OCR::ensure_paddle_ocr_instance(Language::English);
    for (const ML::PaddleOCRTextResult& result : reader.detect_and_recognize(Language::English, image)){
        const ImagePixelBox place = result.box.pixel_box(image.width(), image.height());
        ret.emplace_back(OrreLine{
            result.text,
            ImageFloatBox(
                box.x + (double)place.min_x / width * box.width,
                box.y + (double)place.min_y / height * box.height,
                (double)(place.max_x - place.min_x) / width * box.width,
                (double)(place.max_y - place.min_y) / height * box.height
            )
        });
    }
    return ret;
}
double OrrePlayer::brightness() const{
    return image_stats(extract_box_reference(*m_screen.frame, m_view.game())).average.sum();
}

OrreLook OrrePlayer::look(){
    snapshot();
    OrreLook ret;
    ret.text = read(m_view.text());
    const OrreScreen screen = orre_screen(ret.text);
    if (screen == OrreScreen::COMMAND || screen == OrreScreen::MOVES){
        ret.chosen = m_view.chosen(*m_screen.frame);
    }
    if (screen == OrreScreen::MOVES){
        for (size_t c = 0; c < ret.moves.size(); c++){
            ret.moves[c] = orre_one_line(read(m_view.move(c), OCR::PageSegMode::SINGLE_LINE));
        }
        ret.pp = read_orre_pp(read(m_view.pp(), OCR::PageSegMode::SINGLE_LINE));
        if (ret.pp < 0){
            ret.pp = read_orre_pp(ret.text);
        }
    }
    if (screen != OrreScreen::NOTHING && ret.text != m_last_text){
        m_last_text = ret.text;
        m_env.log("On the screen: " + orre_one_line(ret.text));
    }
    return ret;
}

bool OrrePlayer::text_is_gone(){
    const VideoSnapshot before = m_screen;
    //  The lower half: the box itself, and not the arena above it.
    const ImageFloatBox all = m_view.text();
    const ImageFloatBox box(all.x, all.y + 0.5 * all.height, all.width, 0.5 * all.height);
    return before && snapshot() && orre_text_changed(*before.frame, *m_screen.frame, box);
}

void OrrePlayer::do_step(const OrreStep& step, int chosen_before){
    press(step.press, Milliseconds(step.wait_ms));
    //  The mark did not move: some games only take one of the two.
    const bool is_direction =
        step.press == OrrePress::UP || step.press == OrrePress::DOWN ||
        step.press == OrrePress::LEFT || step.press == OrrePress::RIGHT;
    if (is_direction && chosen_before >= 0 && snapshot() && m_view.chosen(*m_screen.frame) == chosen_before){
        m_stick = !m_stick;
    }
}

void OrrePlayer::press(OrrePress button, Milliseconds wait){
    const bool app = m_console == OrreConsole::GAMECUBE_APP;
    switch (button){
    case OrrePress::NOTHING:    m_context.wait_for(wait); return;
    //  A BlueRetro adapter goes by the places of the buttons.
    case OrrePress::A:          press(app ? BUTTON_A : BUTTON_B, wait); return;
    case OrrePress::B:          press(app ? BUTTON_B : BUTTON_Y, wait); return;
    case OrrePress::UP:         direction(DPAD_UP, 0, +1, wait); return;
    case OrrePress::DOWN:       direction(DPAD_DOWN, 0, -1, wait); return;
    case OrrePress::LEFT:       direction(DPAD_LEFT, -1, 0, wait); return;
    case OrrePress::RIGHT:      direction(DPAD_RIGHT, +1, 0, wait); return;
    }
}
void OrrePlayer::press(Button button, Milliseconds wait){
    pbf_press_button(m_context, button, PRESS, wait);
    m_context.wait_for_all_requests();
}
void OrrePlayer::press_start(Milliseconds wait){
    press(BUTTON_PLUS, wait);
}
void OrrePlayer::press_menu(Milliseconds wait){
    press(m_console == OrreConsole::GAMECUBE_APP ? BUTTON_X : BUTTON_A, wait);
}
void OrrePlayer::walk(double x, double y, Milliseconds time, Milliseconds wait){
    pbf_move_left_joystick(m_context, {x, y}, time, 50ms);
    press(OrrePress::A, wait);
}
void OrrePlayer::direction(DpadPosition dpad, double x, double y, Milliseconds wait){
    if (m_stick){
        pbf_move_left_joystick(m_context, {x, y}, PRESS, wait);
    }else{
        pbf_press_dpad(m_context, dpad, PRESS, wait);
    }
    m_context.wait_for_all_requests();
}


bool OrrePlayer::choose_line(const PickLine& pick, int max_presses){
    if (!snapshot()){
        return false;
    }
    OrreMenu menu(read_lines(m_view.game()));
    int useless = 0;
    int missing = 0;
    for (int presses = 0; presses <= max_presses; presses++){
        const int line = pick(menu.lines());
        if (line < 0){
            if (++missing >= 3){
                return false;
            }
            press(OrrePress::NOTHING, 400ms);
            snapshot();
            menu = OrreMenu(read_lines(m_view.game()));
            continue;
        }
        missing = 0;
        const int chosen = menu.chosen();
        if (chosen == line){
            return true;
        }
        const VideoSnapshot before = m_screen;
        const OrrePress button = menu.towards((size_t)line);
        press(button, 350ms);
        if (!snapshot()){
            return false;
        }
        menu.pressed(button, *before.frame, *m_screen.frame, read_lines(m_view.game()));
        if (menu.chosen() < 0 || menu.chosen() == chosen){
            //  Some menus only take one of the two.
            if (++useless % 4 == 0){
                m_stick = !m_stick;
            }
        }else{
            useless = 0;
        }
    }
    return false;
}


bool OrrePlayer::choose_words(const std::string& words, int max_presses){
    return choose_line(
        [&](const std::vector<OrreLine>& lines){ return orre_line_with(lines, words); }, max_presses
    );
}

std::string OrrePlayer::names_above() const{
    std::string ret;
    for (const OrreLine& line : read_lines(m_view.box(0, 0, 1, 0.70))){
        ret += line.text + "\n";
    }
    return ret;
}

std::string OrrePlayer::throw_ball(const std::vector<std::string>& balls, bool second_target, std::string& thrown){
    press(OrrePress::A, 1200ms);
    std::vector<OrreLine> lines;
    auto line_of_ball = [&]{
        snapshot();
        lines = read_lines(m_view.game());
        for (const std::string& ball : balls){
            const int line = orre_line_of_ball(lines, ball);
            if (line >= 0){
                thrown = ball;
                return line;
            }
        }
        return -1;
    };
    auto leave = [&]{
        for (int c = 0; c < 3; c++){
            press(OrrePress::B, 700ms);
        }
    };
    int line = line_of_ball();
    for (int pockets = 0; line < 0 && pockets < 7; pockets++){
        press(OrrePress::RIGHT, 700ms);
        line = line_of_ball();
    }
    if (line < 0){
        leave();
        std::string all;
        for (const std::string& ball : balls){
            all += (all.empty() ? "" : ", ") + ball;
        }
        return all + " was not found in the bag";
    }
    //  The mark is at the top of a pocket that was not opened before.
    const ImageFloatBox place = lines[(size_t)line].box;
    const bool first = std::none_of(lines.begin(), lines.end(), [&](const OrreLine& x){
        return x.box.y < place.y - 0.02 && std::abs(x.box.x - place.x) < 0.03;
    });
    const auto pick = [&](const std::vector<OrreLine>& now){ return orre_line_of_ball(now, thrown); };
    if (!first && !choose_line(pick) && ++m_ball_not_chosen < 2){
        leave();
        return "the program could not see which line of the bag is chosen";
    }
    //  (The second time it takes what is chosen.)

    //  Some menus ask once more if it should be used.
    for (int c = 0; c < 4; c++){
        press(OrrePress::A, 900ms);
        if (line_of_ball() < 0){
            break;
        }
    }
    if (orre_screen(read(m_view.text())) == OrreScreen::COMMAND){
        return "";
    }
    //  At whom.
    if (second_target){
        press(OrrePress::RIGHT, 500ms);
    }
    press(OrrePress::A, 900ms);
    return "";
}


int OrrePlayer::suspend_row(){
    return snapshot() ? suspend_menu_row(*m_screen.frame) : -1;
}

std::string OrrePlayer::choose_first_suspend_point(){
    //  Never A before the right row and the right suspend point are seen: the
    //  row below it saves over one.
    int row = -1;
    for (int c = 0; c < 4 && row < 0; c++){
        press(BUTTON_MINUS, 1500ms);
        row = suspend_row();
        if (row < 0){
            m_context.wait_for(1000ms);
            row = suspend_row();
        }
    }
    if (row < 0){
        return "the Suspend Menu did not open";
    }
    for (int c = 0; c < 10 && row != 1; c++){
        press(row < 1 ? OrrePress::DOWN : OrrePress::UP, 400ms);
        row = suspend_row();
    }
    if (row != 1){
        return "\"Load Suspend Point\" could not be chosen";
    }
    press(BUTTON_A, 1200ms);
    bool first = false;
    for (int c = 0; c < 5 && !first; c++){
        first = snapshot() && suspend_menu_first_slot(*m_screen.frame);
        if (!first){
            press(OrrePress::UP, 500ms);
        }
    }
    if (!first){
        press(BUTTON_B, 500ms);
        return "the first suspend point could not be chosen";
    }
    return "";
}


void OrrePlayer::check_names(const OrreMoveGuard& guard) const{
    const std::string wrong = guard.not_a_move();
    if (!wrong.empty()){
        throw UserSetupError(
            m_env.logger(),
            "\"" + wrong + "\" is not a move. Write the moves to use and to keep as the game does: otherwise the program "
            "could forget one of them."
        );
    }
}
bool OrrePlayer::learn_move(OrreMoveGuard& guard, const std::string& question){
    auto still_asks = [&]{ return orre_screen(read(m_view.text())) == OrreScreen::DELETE_MOVE; };
    auto give_up = [&](const std::string& why){
        m_env.log("No move is forgotten: " + why + ".", COLOR_ORANGE);
        guard.did_not_work(question);
        //  Back, until it asks again (or if it should stop learning).
        for (int c = 0; c < 4; c++){
            snapshot();
            const OrreScreen screen = orre_screen(read(m_view.text()));
            if (screen == OrreScreen::DELETE_MOVE || screen == OrreScreen::STOP_LEARNING){
                break;
            }
            press(OrrePress::B, 900ms);
        }
        return false;
    };

    const std::string wanted = OrreMoveGuard::new_move(question);
    if (wanted == m_learned && current_time() - m_learned_at < ASKS_AGAIN){
        //  (The move that was chosen is one that the game does not let go.)
        return give_up("the game did not take the last choice");
    }

    //  YES is the first one.
    std::vector<OrreLine> lines;
    int presses = 0;
    //  The question can still be there next to the list, and of the list not
    //  every line was read: A would forget the first move of it.
    auto list_is_open = [&]{
        return std::any_of(lines.begin(), lines.end(), [&](const OrreLine& line){
            const std::string name = orre_move_in(line.text);
            return !name.empty() && name != wanted;
        });
    };
    auto yes_is_there = [&]{
        return std::any_of(lines.begin(), lines.end(), [](const OrreLine& line){ return orre_same_words(line.text, "YES"); });
    };
    for (int c = 0; c < 10; c++){
        snapshot();
        lines = read_lines(m_view.game());
        if (!orre_move_list(lines).empty()){
            break;
        }
        if (still_asks() && !list_is_open() && (presses == 0 || yes_is_there())){
            if (++presses > 2){
                return give_up("the question stays");
            }
            press(OrrePress::A, 900ms);
        }else{
            press(OrrePress::NOTHING, 400ms);
        }
    }
    if (orre_move_list(lines).empty()){
        return give_up("the list of the moves could not be read");
    }

    auto pick = [&](const std::vector<OrreLine>& now){ return guard.expendable(now, question); };
    if (pick(lines) < 0){
        return give_up("every move is one to keep, or one of them could not be read");
    }
    std::string move;
    const bool found = choose_line([&](const std::vector<OrreLine>& now){
        const int line = pick(now);
        move = line < 0 ? "" : orre_move_in(now[(size_t)line].text);
        return line;
    });
    if (!found || move.empty() || guard.keeps(move)){
        return give_up("the program could not see which move is chosen");
    }
    m_env.log("Forgets " + move + ".", COLOR_BLUE);
    press(OrrePress::A, 900ms);

    //  Some games ask once more, with the name of the move.
    for (int c = 0; c < 3; c++){
        snapshot();
        const std::string text = read(m_view.text());
        const OrreScreen screen = orre_screen(text);
        if (screen == OrreScreen::DELETE_MOVE || screen == OrreScreen::STOP_LEARNING){
            //  Not taken.
            guard.did_not_work(question);
            return false;
        }
        if (text.find('?') == std::string::npos){
            break;
        }
        if (guard.names_a_kept_move(text, question)){
            return give_up("the game asks about another move: " + orre_one_line(text));
        }
        press(OrrePress::A, 900ms);
    }
    m_learned = wanted;
    m_learned_at = current_time();
    return true;
}



}
}

/*  AIPlaysAll Pokémon on the Nintendo 3DS: the hunts themselves
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <utility>
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "ClaudePlays/ClaudePlays_AnyGame.h"
#include "AIPlaysAll_3DSPokemonHunt.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ThreeDS{
namespace Hunts{

using ClaudePlays::ScreenThumb;


//
//  The buttons as text
//

namespace{

std::string trimmed_upper(const std::string& text){
    size_t from = 0;
    size_t to = text.size();
    while (from < to && std::isspace((unsigned char)text[from])){
        from++;
    }
    while (to > from && std::isspace((unsigned char)text[to - 1])){
        to--;
    }
    std::string out = text.substr(from, to - from);
    for (char& c : out){
        c = (char)std::toupper((unsigned char)c);
    }
    return out;
}

//  A number of digits only, 0 to "most"; -1: it is not.
int number_of(const std::string& text, int most){
    if (text.empty() || text.size() > 6){
        return -1;
    }
    int value = 0;
    for (char c : text){
        if (c < '0' || c > '9'){
            return -1;
        }
        value = value * 10 + (c - '0');
    }
    return value <= most ? value : -1;
}

}

std::string parse_keys(const std::string& text, std::vector<KeyStep>& steps){
    static const char* const BUTTONS[] = {
        "A", "B", "X", "Y", "L", "R", "ZL", "ZR", "START", "SELECT", "UP", "DOWN", "LEFT", "RIGHT",
    };
    steps.clear();
    std::string item;
    for (size_t c = 0; c <= text.size(); c++){
        if (c < text.size() && text[c] != ',' && text[c] != ';' && text[c] != '\n' && text[c] != '\r'){
            item += text[c];
            continue;
        }
        const std::string typed = trimmed_upper(item);
        item.clear();
        if (typed.empty()){
            continue;
        }
        const std::string wrong = "\"" + typed + "\" is not a button. ";

        KeyStep step;
        step.name = typed;
        std::string what = typed;
        std::string after;
        const size_t colon = what.find(':');
        if (colon != std::string::npos){
            after = trimmed_upper(what.substr(colon + 1));
            what = trimmed_upper(what.substr(0, colon));
        }
        if (what == "WAIT"){
            step.hold_ms = number_of(after, 600000);
            if (step.hold_ms < 0){
                steps.clear();
                return wrong + "Write a wait as WAIT:1500 (in ms).";
            }
            steps.push_back(std::move(step));
            continue;
        }
        if (what == "TOUCH"){
            const size_t slash = after.find('/');
            const int x = slash == std::string::npos ? -1 : number_of(trimmed_upper(after.substr(0, slash)), BOTTOM_WIDTH - 1);
            const int y = slash == std::string::npos ? -1 : number_of(trimmed_upper(after.substr(slash + 1)), BOTTOM_HEIGHT - 1);
            if (x < 0 || y < 0){
                steps.clear();
                return wrong + "Write a touch as TOUCH:160/120 (from the left and from the top of the lower screen, 320 x 240).";
            }
            step.state.touch_x = x;
            step.state.touch_y = y;
            steps.push_back(std::move(step));
            continue;
        }
        if (!after.empty() || colon != std::string::npos){
            step.hold_ms = number_of(after, 600000);
            if (step.hold_ms < 10){
                steps.clear();
                return wrong + "Write a button that is held as LEFT:2000 (in ms).";
            }
        }
        int times = 1;
        const size_t star = what.find('*');
        if (star != std::string::npos){
            times = number_of(trimmed_upper(what.substr(star + 1)), 99);
            what = trimmed_upper(what.substr(0, star));
            if (times < 1){
                steps.clear();
                return wrong + "Write several presses as A*3.";
            }
        }
        for (size_t from = 0; from <= what.size();){
            const size_t plus = std::min(what.find('+', from), what.size());
            const std::string name = trimmed_upper(what.substr(from, plus - from));
            from = plus + 1;
            if (name == "C-LEFT"){
                step.state.circle_x = -1;
            }else if (name == "C-RIGHT"){
                step.state.circle_x = 1;
            }else if (name == "C-UP"){
                step.state.circle_y = 1;
            }else if (name == "C-DOWN"){
                step.state.circle_y = -1;
            }else if (std::find(std::begin(BUTTONS), std::end(BUTTONS), name) != std::end(BUTTONS)){
                step.state.buttons.push_back(name);
            }else{
                steps.clear();
                return wrong + "Known are A, B, X, Y, L, R, ZL, ZR, START, SELECT, UP, DOWN, LEFT, RIGHT, C-LEFT, C-RIGHT, "
                    "C-UP, C-DOWN, WAIT:1500 and TOUCH:160/120, with commas between them.";
            }
        }
        if (step.state.buttons.size() == 4 &&
            typed.find("START") != std::string::npos && typed.find("SELECT") != std::string::npos
        ){
            steps.clear();
            return wrong + "That resets the game; the program does that itself.";
        }
        step.name = typed.substr(0, typed.find('*'));
        for (int t = 0; t < times; t++){
            steps.push_back(step);
        }
    }
    return std::string();
}


//
//  The gifts
//

const std::vector<GiftInfo>& gifts(){
    static const std::vector<GiftInfo> GIFTS{
        {"xy-lapras", GiftGame::XY, "Lapras", true},
        {"xy-fossil", GiftGame::XY, "A fossil", false},
        {"xy-first", GiftGame::XY, "Chespin, Fennekin or Froakie", false},
        {"xy-kanto", GiftGame::XY, "Bulbasaur, Charmander or Squirtle", false},
        {"usum-poipole", GiftGame::USUM, "Poipole", false},
        {"usum-null", GiftGame::USUM, "Type: Null", false},
        {"usum-aerodactyl", GiftGame::USUM, "Aerodactyl", false},
        {"usum-porygon", GiftGame::USUM, "Porygon", false},
        {"usum-pikachu", GiftGame::USUM, "Pikachu that knows Surf", false},
        {"usum-fossil", GiftGame::USUM, "A fossil", false},
    };
    return GIFTS;
}

//  (Whole texts, as the languages translate a text as a whole.)
const char* gift_places(GiftGame game){
    return game == GiftGame::XY
        ? "<b>Where to save:</b>"
          "<br>- <b>Lapras:</b> Route 12, in front of the man near the gate who gives his Lapras away."
          "<br>- <b>A fossil:</b> the Fossil Lab in Ambrette Town, in front of the scientist who wakes fossils, with one fossil in the bag."
          "<br>- <b>Chespin, Fennekin or Froakie:</b> Aquacorde Town, at the table with your friends, just before you pick one. The battle "
          "right after it comes before the menu: open the summary in that battle (POKEMON)."
          "<br>- <b>Bulbasaur, Charmander or Squirtle:</b> Professor Sycamore's lab in Lumiose City, at the last place where the game lets "
          "you save. A battle with him can come first."
        : "<b>Where to save:</b>"
          "<br>- <b>Poipole:</b> in front of the member of the Ultra Recon Squad who offers it (Megalo Tower, or Ultra Megalopolis later)."
          "<br>- <b>Type: Null:</b> in front of the person who gives it (Ancient Poni Path, or Aether Paradise)."
          "<br>- <b>Aerodactyl:</b> Seafolk Village, in front of the Ace Trainer on the Huntail boat."
          "<br>- <b>Porygon:</b> the Aether House on Route 15, in front of the employee in the back room."
          "<br>- <b>Pikachu that knows Surf:</b> the Surfing Association in Heahea City, in front of the man, after the best scores on all four beaches."
          "<br>- <b>A fossil:</b> the Fossil Restoration Center on Route 8, in front of the person who wakes fossils, with one fossil in the bag.";
}

std::vector<const GiftInfo*> gifts_of(GiftGame game){
    std::vector<const GiftInfo*> out;
    for (const GiftInfo& gift : gifts()){
        if (gift.game == game){
            out.push_back(&gift);
        }
    }
    return out;
}


//
//  What the hunts decide
//

RideWatch::Action RideWatch::next(int64_t now_ms, double moved){
    if (moved >= MOVING){
        m_still_since = -1;
        if (m_moving_since < 0){
            m_moving_since = now_ms;
        }
        //  Eggs that hatch right after each other are one long stop, in which
        //  the picture moves now and then.
        if (now_ms - m_moving_since >= 1500){
            m_stuck_since = now_ms;
        }
        if (m_stop_since >= 0 && now_ms - m_moving_since >= OVER_MS){
            m_stop_since = -1;
            m_stops++;
        }
    }else{
        if (m_still_since < 0){
            m_still_since = now_ms;
        }
        //  (A turn takes a moment.)
        if (now_ms - m_still_since >= 1000){
            m_moving_since = -1;
        }
    }
    if (m_stop_since < 0){
        if (m_still_since < 0 || now_ms - m_still_since < STILL_MS){
            return Action::RIDE;
        }
        m_stop_since = now_ms;
        m_stuck_since = now_ms;
        m_moving_since = -1;
        return Action::PRESS_B;
    }
    if (now_ms - m_stuck_since >= STUCK_MS){
        return Action::STUCK;
    }
    return m_still_since >= 0 ? Action::PRESS_B : Action::RIDE;
}

namespace{

ScreenThumb thumb_of(const QImage& picture){
    return picture.isNull() ? ScreenThumb() : ClaudePlays::screen_thumb(QImage_to_ImageRGB32(picture));
}

std::string percent_of(double part){
    return std::to_string((int)(part * 100 + 0.5)) + "%";
}

}

double party_change(const std::vector<QImage>& before, const std::vector<QImage>& now){
    double least = 1;
    for (const QImage& first : before){
        const ScreenThumb one = thumb_of(first);
        for (const QImage& second : now){
            least = std::min(least, ClaudePlays::thumb_difference(one, thumb_of(second)));
        }
    }
    return before.empty() || now.empty() ? 0 : least;
}

std::string keys_to_summary(int slot){
    std::string keys;
    for (int row = 0; row < (slot - 1) / 2; row++){
        keys += "DOWN, ";
    }
    if (slot % 2 == 0){
        keys += "RIGHT, ";
    }
    return keys + "A, A";
}


//
//  The hunts
//

namespace{

//  Ends a hunt from wherever it is.
struct HuntStop{
    HuntResult result;
};


class Hunter{
public:
    Hunter(Handheld& handheld, HuntHost& host, NormalSummaries& normal, const HuntTiming& timing)
        : m_3ds(handheld)
        , m_host(host)
        , m_normal(normal)
        , m_timing(timing)
    {}

    HuntResult result(HuntEnd end, const std::string& text, const SummaryPictures& summary = SummaryPictures()){
        if (summary.valid()){
            return HuntResult{end, text, both_screens(summary.top.back(), summary.bottom.back()), summary};
        }
        const Shot now = m_3ds.latest();
        return HuntResult{end, text, both_screens(now.top, now.bottom), summary};
    }
    [[noreturn]] void stop(HuntEnd end, const std::string& text, const SummaryPictures& summary = SummaryPictures()){
        throw HuntStop{result(end, text, summary)};
    }

    //  The pictures, once both came after "after_ms" and are not old. Nothing
    //  is pressed until then. Stops the hunt when they stay away.
    Shot fresh(int64_t after_ms){
        const int64_t since = m_3ds.now_ms();
        bool told = false;
        for (;;){
            const Shot now = m_3ds.latest();
            const int64_t clock = m_3ds.now_ms();
            const auto good = [&](int64_t came){
                return came > after_ms && !picture_too_old(came < 0 ? -1 : clock - came);
            };
            if (good(now.top_ms) && good(now.bottom_ms)){
                if (told){
                    m_host.log("The picture is back.", COLOR_BLUE);
                }
                return now;
            }
            if (clock - since >= NO_PICTURE_MS){
                const std::string trouble = m_3ds.trouble();
                stop(
                    HuntEnd::TROUBLE,
                    "No new picture of both screens came from the 3DS for " + std::to_string(NO_PICTURE_MS / 1000) + " seconds" +
                    (trouble.empty() ? std::string() : " (" + trouble + ")") +
                    ". The hunt stopped where it was, so that it does not reset a shiny it cannot see. Look at the 3DS first."
                );
            }
            if (!told && clock - since > PICTURE_OLD_MS){
                told = true;
                m_3ds.release();
                m_host.log("No new picture from the 3DS: nothing is pressed until one comes.", COLOR_ORANGE);
            }
            m_3ds.wait(20);
        }
    }

    //  Not only a wait.
    static bool presses(const KeyStep& step){
        return !step.state.buttons.empty() || step.state.touch_x >= 0 ||
            step.state.circle_x != 0 || step.state.circle_y != 0;
    }
    void press(const KeyStep& step){
        if (!presses(step)){
            m_3ds.wait(step.hold_ms);
            return;
        }
        (void)fresh(-1);
        m_3ds.keep(step.state, step.hold_ms);
        m_3ds.release();
        m_3ds.wait(m_timing.press_gap_ms);
    }
    //  "part": the name of the pictures, when each step is saved.
    void press_all(const std::vector<KeyStep>& steps, const std::string& part, bool save){
        int number = 0;
        for (const KeyStep& step : steps){
            press(step);
            if (save){
                number++;
                char name[16];
                std::snprintf(name, sizeof(name), "%02d", number);
                const Shot now = fresh(-1);
                std::string key = step.name;
                for (char& c : key){
                    c = std::isalnum((unsigned char)c) || c == '-' ? c : '_';
                }
                (void)m_host.save(both_screens(now.top, now.bottom), part + "-" + name + "-" + key);
            }
        }
    }
    void press_named(const std::string& keys){
        std::vector<KeyStep> steps;
        (void)parse_keys(keys, steps);
        press_all(steps, std::string(), false);
    }

    SummaryPictures look(int pictures){
        SummaryPictures out;
        const int64_t since = m_3ds.now_ms();
        for (int c = 0; c < pictures; c++){
            const Shot now = fresh(since);
            out.top.push_back(now.top.copy());
            out.bottom.push_back(now.bottom.copy());
            m_3ds.wait(m_timing.look_every_ms);
        }
        return out;
    }

    //  Resets the game and waits for its title. What was on the screens has to
    //  go: else the buttons do not arrive.
    void reset_game(){
        PadState combo;
        combo.buttons = {"L", "R", "START", "SELECT"};
        for (int attempt = 0; attempt < 2; attempt++){
            const Shot before = fresh(-1);
            const ScreenThumb top = thumb_of(before.top);
            const ScreenThumb bottom = thumb_of(before.bottom);
            const auto gone = [&](const Shot& now){
                return
                    ClaudePlays::thumb_difference(top, thumb_of(now.top)) > 0.30 ||
                    ClaudePlays::thumb_difference(bottom, thumb_of(now.bottom)) > 0.30;
            };
            m_3ds.before_reset();
            m_3ds.keep(combo, 600);
            m_3ds.release();
            const int64_t released = m_3ds.now_ms();
            bool is_gone = false;
            while (m_3ds.now_ms() - released < m_timing.title_ms){
                m_3ds.wait(250);
                if (!is_gone){
                    const Shot now = m_3ds.latest();
                    is_gone = now.top_ms > released && now.bottom_ms > released && gone(now);
                }
            }
            if (is_gone || gone(fresh(released))){
                return;
            }
            m_host.log("The screens are still the same after the reset: it is done once more.", COLOR_ORANGE);
        }
        stop(
            HuntEnd::TROUBLE,
            "The screens are still the same after two resets (L + R + START + SELECT): the buttons do not arrive at the 3DS. "
            "Over Wi-Fi: turn InputRedirection off and on again in the Rosalina menu (L, DOWN and SELECT, then Misc. "
            "settings). With a control board: look at its USB cable, and at the board and the port in the options. Then start again."
        );
    }

    //  Resets, and goes on to where the player stands in the world. The first
    //  time is what the later ones are compared with; the time of the day
    //  changes the light, so each time replaces the one before.
    //  Until here nothing was received: it may be reset again.
    Shot to_world(const std::vector<KeyStep>& keys, bool save){
        for (int attempt = 0; attempt < 3; attempt++){
            reset_game();
            press_all(keys, "1-start", save);
            const int64_t since = m_3ds.now_ms();
            for (;;){
                const Shot now = fresh(-1);
                const ScreenThumb top = thumb_of(now.top);
                const ScreenThumb bottom = thumb_of(now.bottom);
                const bool same =
                    ClaudePlays::thumb_difference(top, m_world_top) <= 0.35 ||
                    (!ClaudePlays::thumb_is_black(bottom) && ClaudePlays::thumb_difference(bottom, m_world_bottom) <= 0.12);
                if (!m_world_top.valid() || same){
                    m_world_top = top;
                    m_world_bottom = bottom;
                    return now;
                }
                if (m_3ds.now_ms() - since > 15000){
                    break;
                }
                m_3ds.wait(300);
            }
            m_host.log("The game is not where it was after the resets before this one: reset again (nothing was received yet).", COLOR_ORANGE);
        }
        stop(
            HuntEnd::TROUBLE,
            "After three resets in a row the game did not come back to the place where it was saved. Make the wait for the "
            "title longer, or change the buttons to the game."
        );
    }

    //  The summary that was asked about the last time is still on the screens.
    void stop_if_still_there(const SummaryPictures& asked){
        const SummaryPictures now = look(3);
        if (asked.valid()){
            NormalSummaries last;
            last.learn(asked);
            if (last.judge(now).answer == SummaryAnswer::NORMAL){
                stop(
                    HuntEnd::LOOK,
                    "The screen at which the hunt stopped the last time is still there, so nothing was pressed. Look at the "
                    "Pokémon first. To go on without it, open another screen yourself, such as the title of the game, and start again.",
                    asked
                );
            }
        }
        if (m_normal.count() > 0){
            const SummaryJudgement judged = m_normal.judge(now);
            if (judged.answer == SummaryAnswer::SHINY || judged.answer == SummaryAnswer::DIFFERENT){
                stop(
                    HuntEnd::LOOK,
                    "A summary is on the screen that is not like the normal ones (" + judged.why + "), so nothing was pressed. "
                    "Look at it, and close it before you start the hunt.",
                    now
                );
            }
        }
    }

    //  Remembers a normal one. (After many of them another one adds nothing.)
    void remember(const SummaryPictures& pictures, bool by_person){
        if (by_person || m_normal.count() < 40){
            m_normal.learn(pictures);
            m_host.keep_normal(pictures, by_person);
        }
        m_normal.set_last(pictures);
    }

    Handheld& m_3ds;
    HuntHost& m_host;
    NormalSummaries& m_normal;
    const HuntTiming m_timing;
    ScreenThumb m_world_top;
    ScreenThumb m_world_bottom;
};


class GiftHunter : public Hunter{
public:
    GiftHunter(Handheld& handheld, HuntHost& host, NormalSummaries& normal, const GiftHunt& hunt)
        : Hunter(handheld, host, normal, hunt.timing)
        , m_hunt(hunt)
    {}

    HuntResult run(const SummaryPictures& asked){
        if (m_hunt.this_one_is_normal){
            const SummaryPictures now = look(m_timing.looks);
            //  The normal ones say best what a summary looks like: where the
            //  hunt stopped can be another screen, when the summary did not open.
            if (m_normal.count() > 0){
                const double layout = m_normal.layout(now);
                if (layout < NormalSummaries::LAYOUT_SAME){
                    stop(
                        HuntEnd::TROUBLE,
                        "The screens do not show the summary of a Pokémon like the ones before (only " + percent_of(layout) +
                        " of it is there), so nothing was learned and nothing was pressed. Open the summary of the Pokémon on "
                        "the same page as before, choose \"The summary of a Pokémon that is not shiny\" again, and start."
                    );
                }
            }else if (asked.valid()){
                NormalSummaries last;
                last.learn(asked);
                const double layout = last.layout(now);
                if (layout < NormalSummaries::LAYOUT_SAME){
                    stop(
                        HuntEnd::TROUBLE,
                        "The screens do not show the summary at which the hunt stopped (only " + percent_of(layout) + " of it is "
                        "there), so nothing was learned and nothing was pressed. Open that summary, choose \"The summary of a "
                        "Pokémon that is not shiny\" again, and start. Or start with the game saved in front of the gift."
                    );
                }
            }
            remember(now, true);
            m_host.log("This summary is remembered as a normal one (" + std::to_string(m_normal.count()) + " so far).", COLOR_BLUE);
        }else{
            stop_if_still_there(asked);
        }

        uint32_t alike = 0;
        for (uint32_t reset = 0; m_hunt.resets == 0 || reset < m_hunt.resets; reset++){
            const std::string name = "Reset " + std::to_string(reset + 1) + ": ";
            const bool save = m_hunt.save_every_step || m_normal.count() == 0;
            m_host.count(HuntCount::RESET);
            (void)to_world(m_hunt.to_world, save);
            press_all(m_hunt.take, "2-gift", save);
            press_all(m_hunt.to_summary, "3-summary", save);
            m_3ds.wait(m_timing.summary_ms);
            SummaryPictures now = look(m_timing.looks);

            if (m_normal.count() == 0){
                const std::string file = m_host.save(both_screens(now.top.back(), now.bottom.back()), "4-first");
                stop(
                    HuntEnd::FIRST,
                    "This is the first one, and there is nothing to compare it with yet. Look at the 3DS: is this the summary of "
                    "the Pokémon you received, on the page with its picture and its stats? Not shiny: start again with \"a Pokémon "
                    "that is not shiny\" chosen under \"What is on the 3DS now\". Another screen: the pictures of every button are "
                    "in the folder 3DS; change the buttons." + (file.empty() ? std::string() : " Picture: " + file),
                    now
                );
            }

            SummaryJudgement judged = m_normal.judge(now);
            for (int c = 0; c < 2 && judged.answer == SummaryAnswer::OTHER_SCREEN; c++){
                m_host.log(name + judged.why + ". Closing it and opening the summary again.", COLOR_ORANGE);
                press_named("B*6");
                m_3ds.wait(2000);
                press_all(m_hunt.to_summary, "3-summary-again", save);
                m_3ds.wait(m_timing.summary_ms);
                now = look(m_timing.looks);
                judged = m_normal.judge(now);
            }
            switch (judged.answer){
            case SummaryAnswer::NORMAL:
                break;
            case SummaryAnswer::SHINY:
                m_host.count(HuntCount::SHINY);
                stop(HuntEnd::SHINY, name + judged.why + ".", now);
            case SummaryAnswer::DIFFERENT:
                stop(HuntEnd::LOOK, name + judged.why + ".", now);
            case SummaryAnswer::OTHER_SCREEN:
                stop(
                    HuntEnd::LOOK,
                    name + "the summary did not open (" + judged.why + "). The Pokémon can be there and shiny, so the game was not "
                    "reset. Open its summary yourself, on the same page as before, and look at it.",
                    now
                );
            }

            m_host.count(HuntCount::NORMAL);
            alike = judged.same_as_last ? alike + 1 : 0;
            m_host.log(name + judged.why + ".", COLOR_BLUE);
            if (m_hunt.alike > 0 && alike >= m_hunt.alike){
                stop(
                    HuntEnd::TROUBLE,
                    "The last " + std::to_string(alike + 1) + " summaries were the same to the last digit, so this is not a new "
                    "Pokémon each time. Is the party full, so that the gift went to a box? Do the buttons to the summary open "
                    "the Pokémon you receive, on the page with its stats? (Other pages look alike for every one.)",
                    now
                );
            }
            remember(now, false);
        }
        return result(HuntEnd::FINISHED, "The resets are over, without a shiny.");
    }

private:
    const GiftHunt& m_hunt;
};


class EggHunter : public Hunter{
public:
    EggHunter(Handheld& handheld, HuntHost& host, NormalSummaries& normal, const EggHunt& hunt)
        : Hunter(handheld, host, normal, hunt.timing)
        , m_hunt(hunt)
    {}

    HuntResult run(const SummaryPictures& asked){
        if (m_normal.count() == 0){
            stop(
                HuntEnd::TROUBLE,
                "The program does not know yet what a normal one looks like. Hatch one egg yourself, open its summary, and run "
                "\"Remember a normal one\" once."
            );
        }
        stop_if_still_there(asked);
        const int eggs = std::clamp(m_hunt.eggs, 1, 5);
        if (m_hunt.only_hatch){
            //  Some of them can have hatched before this start: a hunt stops at
            //  the first odd one, before it looks at the others.
            m_stopped_on_the_way = true;
            std::vector<Egg> nest = look_at_eggs(eggs);
            hatch(nest);
            return result(HuntEnd::FINISHED, "All " + std::to_string(eggs) + " eggs have hatched, and none of them is shiny.");
        }

        for (uint32_t round = 0; m_hunt.rounds == 0 || round < m_hunt.rounds; round++){
            m_round = "Round " + std::to_string(round + 1) + ": ";
            const bool save = m_hunt.save_every_step && round == 0;
            m_host.count(HuntCount::RESET);
            const Shot home = to_world(m_hunt.to_world, save);
            const int got = collect(home.top.copy(), eggs, save);
            m_host.log(m_round + std::to_string(got) + (got == 1 ? " egg." : " eggs.") + " Riding until they hatch.", COLOR_BLUE);
            std::vector<Egg> nest = look_at_eggs(got);
            press_all(m_hunt.to_ride, "4-to-ride", save);
            hatch(nest);
        }
        return result(HuntEnd::FINISHED, "The rounds are over, without a shiny.");
    }

private:
    //  With other words an egg still has this part of its page.
    static constexpr double EGG_LAYOUT = 0.35;

    struct Egg{
        int slot = 0;
        NormalSummaries page;       //  what its summary looks like as an egg
    };

    //  Whether this is still the page of that egg. Its words change when it is
    //  near hatching, so a good part of the page can be other words; but no
    //  colour is new on it, and it is not the page of a Pokémon ("judged": what
    //  the normal ones say of it), which has the stats.
    static bool is_egg_page(const Egg& egg, const SummaryPictures& now, const SummaryJudgement& judged){
        if (judged.answer == SummaryAnswer::NORMAL){
            return false;
        }
        const SummaryJudgement as_egg = egg.page.judge(now);
        return as_egg.answer == SummaryAnswer::NORMAL || (
            judged.answer == SummaryAnswer::OTHER_SCREEN &&
            as_egg.new_colours < NormalSummaries::NEW_COLOURS && as_egg.mark.isNull() &&
            as_egg.layout >= EGG_LAYOUT && as_egg.layout > judged.layout
        );
    }

    //  The other way.
    static PadState back_from(const PadState& state){
        PadState back = state;
        for (std::string& button : back.buttons){
            button = button == "LEFT" ? "RIGHT" : button == "RIGHT" ? "LEFT" : button == "UP" ? "DOWN" : button == "DOWN" ? "UP" : button;
        }
        back.circle_x = -back.circle_x;
        back.circle_y = -back.circle_y;
        return back;
    }

    static int64_t length_of(const std::vector<KeyStep>& ride){
        int64_t ms = 0;
        for (const KeyStep& step : ride){
            ms += step.hold_ms;
        }
        return ms;
    }

    //  Rides on from "at" (ms from the start of the ride) to its end. When
    //  something comes in between, the ride goes on from where it was then, so
    //  that a ride to and fro stays on its place. "until_stop": comes back as
    //  soon as such a stop is over. False: the ride does not go on.
    bool ride(const std::vector<KeyStep>& ride, RideWatch& watch, int64_t& at, bool until_stop){
        const uint32_t stops = watch.stops();
        bool stopped = false;
        bool forward = false;
        while (!until_stop || watch.stops() == stops){
            size_t c = 0;
            int64_t left = -at;
            while (c < ride.size() && left + ride[c].hold_ms <= 0){
                left += ride[c].hold_ms;
                c++;
            }
            if (c >= ride.size()){
                break;
            }
            left += ride[c].hold_ms;
            const PadState& way = ride[c].state;

            const Shot now = fresh(-1);
            const ScreenThumb seen = thumb_of(now.top);
            const double moved = m_ride_seen.valid() ? ClaudePlays::thumb_difference(m_ride_seen, seen) : 1.0;
            m_ride_seen = seen;
            const RideWatch::Action action = watch.next(m_3ds.now_ms(), moved);
            if (action == RideWatch::Action::STUCK){
                m_3ds.release();
                return false;
            }
            //  B goes through what came in between, and the way is tried, as the
            //  picture moves again when it is over. To and fro, so that the
            //  player stays where he is.
            if (watch.in_stop()){
                if (!stopped){
                    stopped = true;
                    at -= RideWatch::STILL_MS;
                    if (at < 0 && m_rode_before){
                        //  It began at the end of the ride before this one.
                        at += length_of(ride);
                    }
                    at = std::max<int64_t>(0, at);
                }
                if (action == RideWatch::Action::PRESS_B){
                    m_3ds.release();
                    PadState b;
                    b.buttons = {"B"};
                    m_3ds.keep(b, 100);
                    m_3ds.release();
                    m_3ds.wait(500);
                }
                forward = !forward;
                m_3ds.keep(forward ? way : back_from(way), 400);
                continue;
            }
            stopped = false;
            const int part = (int)std::min<int64_t>(left, 700);
            if (presses(ride[c])){
                m_3ds.keep(way, part);
            }else{
                m_3ds.wait(part);
            }
            at += part;
        }
        return true;
    }

    //  Goes back to exactly where the player stood, by the picture: the ride
    //  ends a little beside it each time. "patience_ms": how long it may be
    //  somewhere else, or behind words.
    bool go_home(const QImage& home, int patience_ms){
        PadState b;
        b.buttons = {"B"};
        int64_t lost_since = -1;
        int still = 0;
        SceneShift last;
        for (int step_count = 0; step_count < 40;){
            m_3ds.wait(350);
            const Shot now = fresh(m_3ds.now_ms());
            const SceneShift shift = scene_shift(home, now.top);
            const int64_t clock = m_3ds.now_ms();
            if (!shift.sure){
                last = SceneShift();
                if (lost_since < 0){
                    lost_since = clock;
                }
                if (clock - lost_since > patience_ms){
                    return false;
                }
                //  An egg hatches here, or somebody talks.
                if (clock - lost_since > 1500){
                    m_3ds.keep(b, 100);
                    m_3ds.release();
                    m_3ds.wait(500);
                }
                continue;
            }
            if (lost_since >= 0){
                m_stopped_on_the_way |= clock - lost_since > 3000;
                lost_since = -1;
            }
            const bool x_fits = std::abs(shift.x) <= 6;
            const bool y_fits = std::abs(shift.y) <= 8;
            if (x_fits && y_fits){
                return true;
            }
            //  The buttons do not move the player: words wait for B.
            still = last.sure && shift.x == last.x && shift.y == last.y ? still + 1 : 0;
            last = shift;
            if (still >= 2){
                still = 0;
                m_3ds.keep(b, 100);
                m_3ds.release();
                step_count++;
                continue;
            }
            //  What is seen went to the right: the player is too far left.
            PadState step;
            step.buttons = {!x_fits ? (shift.x > 0 ? "RIGHT" : "LEFT") : (shift.y > 0 ? "DOWN" : "UP")};
            const int away = !x_fits ? std::abs(shift.x) : std::abs(shift.y);
            m_3ds.keep(step, away > 60 ? 260 : 90);
            m_3ds.release();
            step_count++;
        }
        return false;
    }

    //  The first button of the way to the party opens the menu, and that has
    //  to be seen before the A after it is pressed: while an egg hatches the
    //  menu does not open, and that A would say yes to a nickname. The first
    //  time (nothing hatches then) it is a screen that changes; after that it
    //  has to be that same screen.
    bool is_menu(const Shot& before, const Shot& now){
        if (m_menu.valid()){
            return ClaudePlays::thumb_difference(m_menu, thumb_of(m_menu_on_top ? now.top : now.bottom)) <= 0.15;
        }
        const ScreenThumb top = thumb_of(now.top);
        const ScreenThumb bottom = thumb_of(now.bottom);
        if (ClaudePlays::thumb_difference(thumb_of(before.bottom), bottom) >= 0.20){
            m_menu = bottom;
            m_menu_on_top = false;
        }else if (ClaudePlays::thumb_difference(thumb_of(before.top), top) >= 0.20){
            m_menu = top;
            m_menu_on_top = true;
        }
        return m_menu.valid();
    }
    void open_party(bool save){
        size_t first = 0;
        while (first < m_hunt.to_party.size() && !presses(m_hunt.to_party[first])){
            first++;
        }
        if (first < m_hunt.to_party.size()){
            const std::vector<KeyStep> menu(m_hunt.to_party.begin(), m_hunt.to_party.begin() + (std::ptrdiff_t)first + 1);
            const std::vector<KeyStep> rest(m_hunt.to_party.begin() + (std::ptrdiff_t)first + 1, m_hunt.to_party.end());
            for (int attempt = 0; attempt < 20; attempt++){
                const Shot before = fresh(-1);
                press_all(menu, "3-menu", save && attempt == 0);
                if (is_menu(before, fresh(m_3ds.now_ms()))){
                    press_all(rest, "3-party", save);
                    return;
                }
                press_named("B");
                m_3ds.wait(1500);
            }
        }
        stop(
            HuntEnd::LOOK,
            m_round + "the menu does not open, so the Pokémon could not be looked at and nothing was reset. Look at the 3DS."
        );
    }
    std::vector<QImage> party(bool save){
        open_party(save);
        m_3ds.wait(m_timing.press_gap_ms);
        const SummaryPictures now = look(3);
        press_named("B*3");
        m_3ds.wait(m_timing.press_gap_ms);
        return now.bottom;
    }

    //  Returns how many eggs the party has.
    int collect(const QImage& home, int eggs, bool save){
        m_stopped_on_the_way = false;
        std::vector<QImage> before = party(save);
        RideWatch watch;
        int got = 0;
        int lost = 0;
        for (uint32_t lap = 0; lap < m_hunt.laps && got < eggs; lap++){
            m_ride_seen = ScreenThumb();
            m_rode_before = false;
            int64_t at = 0;
            if (!ride(m_hunt.lap, watch, at, false)){
                stop(HuntEnd::TROUBLE, m_round + "the ride does not go on, also not with B. Did a battle start? Look at the 3DS.");
            }
            m_3ds.release();
            if (!go_home(home, 30000)){
                if (++lost < 3){
                    m_host.log(m_round + "the place in front of the man was not found back: another lap.", COLOR_ORANGE);
                    continue;
                }
                if (got > 0){
                    m_host.log(m_round + "the place in front of the man was not found back: going on with the eggs that are there.", COLOR_ORANGE);
                    break;
                }
                stop(
                    HuntEnd::TROUBLE,
                    m_round + "the place in front of the man was not found back after three laps. Choose a lap on an open road that ends "
                    "closer to him."
                );
            }
            lost = 0;
            press_all(m_hunt.ask, "2-ask", save && lap == 0);
            const std::vector<QImage> now = party(false);
            const double changed = party_change(before, now);
            if (changed >= PARTY_GREW){
                got++;
                m_host.count(HuntCount::EGG);
                m_host.log(
                    m_round + "an egg after lap " + std::to_string(lap + 1) + " (" + std::to_string(got) + " of " + std::to_string(eggs) +
                    "; the party's screen changed by " + percent_of(changed) + ").",
                    COLOR_BLUE
                );
            }
            before = now;
        }
        m_stopped_on_the_way |= watch.stopped();
        if (got == 0){
            stop(
                HuntEnd::TROUBLE,
                m_round + "no egg came in " + std::to_string(m_hunt.laps) + " laps. Do the two in the Day Care fit together, does the "
                "party have room, and does A talk to the man from where you saved?"
            );
        }
        return got;
    }

    //  Goes through what is still going on (the film of an egg that hatches,
    //  the words after it) before the menu is opened: the A of the menu would
    //  choose "yes" at a nickname.
    void settle(){
        const int64_t since = m_3ds.now_ms();
        PadState b;
        b.buttons = {"B"};
        ScreenThumb seen = thumb_of(fresh(-1).top);
        for (int still = 0; still < 3 && m_3ds.now_ms() - since < 40000;){
            m_3ds.keep(b, 100);
            m_3ds.release();
            m_3ds.wait(900);
            const ScreenThumb now = thumb_of(fresh(-1).top);
            const bool moves = ClaudePlays::thumb_difference(seen, now) >= 0.03 || ClaudePlays::thumb_is_black(now);
            still = moves ? 0 : still + 1;
            seen = now;
        }
    }
    SummaryPictures open_summary(int slot, int pictures){
        open_party(false);
        press_named(keys_to_summary(slot));
        m_3ds.wait(m_timing.summary_ms);
        return look(pictures);
    }
    void close_menus(){
        press_named("B*6");
    }

    std::vector<Egg> look_at_eggs(int eggs){
        settle();
        std::vector<Egg> nest;
        for (int c = 0; c < eggs; c++){
            Egg egg;
            egg.slot = c + 2;
            const SummaryPictures now = open_summary(egg.slot, 4);
            egg.page.learn(now);
            //  One that hatched on the way is looked at right away.
            const SummaryJudgement judged = m_normal.judge(now);
            if (judged.answer == SummaryAnswer::NORMAL){
                close_menus();
                hatched(egg.slot);
                continue;
            }
            if (m_stopped_on_the_way && judged.answer != SummaryAnswer::OTHER_SCREEN){
                m_host.count(HuntCount::HATCHED);
                if (judged.answer == SummaryAnswer::SHINY){
                    m_host.count(HuntCount::SHINY);
                }
                stop(
                    judged.answer == SummaryAnswer::SHINY ? HuntEnd::SHINY : HuntEnd::LOOK,
                    m_round + "Pokémon " + std::to_string(egg.slot) + " of the party has " + judged.why + ".",
                    now
                );
            }
            if (!nest.empty() && !is_egg_page(nest.front(), now, judged)){
                stop(
                    HuntEnd::LOOK,
                    m_round + "Pokémon " + std::to_string(egg.slot) + " of the party is not an egg like the one before it. It can have "
                    "hatched, and be shiny, so nothing was reset. Look at it.",
                    now
                );
            }
            close_menus();
            nest.push_back(std::move(egg));
        }
        return nest;
    }

    void hatched(int slot){
        m_host.count(HuntCount::HATCHED);
        m_host.count(HuntCount::NORMAL);
        m_host.log(m_round + "Pokémon " + std::to_string(slot) + " of the party has hatched: like the normal ones.", COLOR_BLUE);
    }

    //  Looks at the eggs that had not hatched yet; those that have are taken
    //  out. Stops at one that is not clearly normal.
    void check(std::vector<Egg>& nest){
        settle();
        for (size_t c = 0; c < nest.size();){
            const int slot = nest[c].slot;
            const std::string who = m_round + "Pokémon " + std::to_string(slot) + " of the party";
            SummaryPictures now;
            SummaryJudgement judged;
            bool is_egg = false;
            for (int attempt = 0;; attempt++){
                now = open_summary(slot, m_timing.looks);
                judged = m_normal.judge(now);
                is_egg = is_egg_page(nest[c], now, judged);
                if (is_egg || judged.answer != SummaryAnswer::OTHER_SCREEN || attempt >= 3){
                    break;
                }
                m_host.log(who + ": " + judged.why + ". Once more.", COLOR_ORANGE);
                close_menus();
                settle();
            }
            if (is_egg){
                close_menus();
                c++;
                continue;
            }
            switch (judged.answer){
            case SummaryAnswer::NORMAL:
                close_menus();
                hatched(slot);
                remember(now, false);
                nest.erase(nest.begin() + (std::ptrdiff_t)c);
                break;
            case SummaryAnswer::SHINY:
                m_host.count(HuntCount::HATCHED);
                m_host.count(HuntCount::SHINY);
                stop(HuntEnd::SHINY, who + " has " + judged.why + ".", now);
            case SummaryAnswer::DIFFERENT:
                stop(HuntEnd::LOOK, who + " has " + judged.why + ".", now);
            case SummaryAnswer::OTHER_SCREEN:
                stop(
                    HuntEnd::LOOK,
                    who + ": its summary did not open (" + judged.why + "). It can have hatched, and be shiny, so nothing was reset. "
                    "Look at it.",
                    now
                );
            }
        }
    }

    void hatch(std::vector<Egg>& nest){
        const int64_t started = m_3ds.now_ms();
        const int64_t length = length_of(m_hunt.ride);
        int64_t checked = started;
        int64_t at = 0;
        RideWatch watch;
        m_ride_seen = ScreenThumb();
        m_rode_before = false;
        m_3ds.wait(1000);
        const QImage home = fresh(m_3ds.now_ms()).top.copy();
        while (!nest.empty()){
            if (length <= 0 || m_3ds.now_ms() - started > (int64_t)m_hunt.hatch_minutes * 60000){
                m_3ds.release();
                m_3ds.wait(1500);
                check(nest);
                if (nest.empty()){
                    return;
                }
                stop(
                    HuntEnd::TROUBLE,
                    m_round + std::to_string(nest.size()) + (nest.size() == 1 ? " egg has" : " eggs have") + " not hatched after " +
                    std::to_string(m_hunt.hatch_minutes) + " minutes of riding. Does the player really ride with the buttons of "
                    "the ride?"
                );
            }
            const uint32_t stops = watch.stops();
            if (!ride(m_hunt.ride, watch, at, true)){
                stop(HuntEnd::TROUBLE, m_round + "the ride does not go on, also not with B. Did a battle start? Look at the 3DS.");
            }
            if (at >= length){
                at = 0;
                m_rode_before = true;
            }
            //  Something came in between (an egg that hatched), or it is time to
            //  look anyway.
            if (watch.stops() == stops && m_3ds.now_ms() - checked <= 5 * 60000){
                continue;
            }
            m_3ds.release();
            m_3ds.wait(1500);
            check(nest);
            checked = m_3ds.now_ms();
            m_ride_seen = ScreenThumb();
            //  Each stop can make the way a little longer. Back to where the
            //  ride began, when that is in sight.
            if (!nest.empty() && go_home(home, 4000)){
                at = 0;
                m_rode_before = false;
            }
        }
        m_3ds.release();
    }

    const EggHunt& m_hunt;
    std::string m_round;
    //  An egg can have hatched before the first look at it.
    bool m_stopped_on_the_way = false;
    ScreenThumb m_ride_seen;
    //  This ride went on from another one, without a stop in between.
    bool m_rode_before = false;
    ScreenThumb m_menu;
    bool m_menu_on_top = false;
};


}


HuntResult run_gift_hunt(
    Handheld& handheld, HuntHost& host, NormalSummaries& normal, const GiftHunt& hunt, const SummaryPictures& asked
){
    try{
        return GiftHunter(handheld, host, normal, hunt).run(asked);
    }catch (HuntStop& stop){
        handheld.release();
        return std::move(stop.result);
    }
}

HuntResult run_egg_hunt(
    Handheld& handheld, HuntHost& host, NormalSummaries& normal, const EggHunt& hunt, const SummaryPictures& asked
){
    try{
        return EggHunter(handheld, host, normal, hunt).run(asked);
    }catch (HuntStop& stop){
        handheld.release();
        return std::move(stop.result);
    }
}

HuntResult learn_normal(Handheld& handheld, HuntHost& host, NormalSummaries& normal, const HuntTiming& timing){
    try{
        Hunter hunter(handheld, host, normal, timing);
        const SummaryPictures now = hunter.look(timing.looks);
        if (normal.count() > 0){
            const double layout = normal.layout(now);
            if (layout < NormalSummaries::LAYOUT_SAME){
                hunter.stop(
                    HuntEnd::TROUBLE,
                    "The screens do not show the same page as the summaries that were remembered before (only " + percent_of(layout) +
                    " of it is there), so nothing was learned. For another kind of Pokémon, choose \"Forget the old ones first\"."
                );
            }
        }
        hunter.remember(now, true);
        return hunter.result(HuntEnd::FINISHED, "This summary is remembered as a normal one (" + std::to_string(normal.count()) + " so far).");
    }catch (HuntStop& stop){
        handheld.release();
        return std::move(stop.result);
    }
}


}
}
}
}

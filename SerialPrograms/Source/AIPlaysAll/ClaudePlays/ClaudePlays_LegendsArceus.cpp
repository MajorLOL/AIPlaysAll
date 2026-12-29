/*  AIPlaysAll AI Plays: what the program does for the AI in Legends: Arceus
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Each tool looks first whether the screen is the one it is for, does its
 *  steps with the readers and routines of Pokemon Automation's programs, and
 *  says in words where that ended. What a routine throws, and what takes too
 *  long, is told to the AI by PlayConsole::run_routine().
 *
 *  Many routines of those programs want a ProgramEnvironment, which there is
 *  not here (RoutineTools): going to the camp, back to the village and to the
 *  flag. Their steps are taken again here, with the same buttons and boxes.
 *
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <QJsonArray>
#include <QJsonObject>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/Images/SolidColorTest.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_Superscalar.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "Tests/TestUtils.h"    //  DummyVideoOverlay
#include "VideoGames/PokemonLA/Inference/Battles/PokemonLA_BattleMenuDetector.h"
#include "VideoGames/PokemonLA/Inference/Battles/PokemonLA_BattlePokemonSwitchDetector.h"
#include "VideoGames/PokemonLA/Inference/Map/PokemonLA_MapDetector.h"
#include "VideoGames/PokemonLA/Inference/Map/PokemonLA_MapZoomLevelReader.h"
#include "VideoGames/PokemonLA/Inference/Objects/PokemonLA_ArcPhoneDetector.h"
#include "VideoGames/PokemonLA/Inference/Objects/PokemonLA_ButtonDetector.h"
#include "VideoGames/PokemonLA/Inference/Objects/PokemonLA_DialogYellowArrowDetector.h"
#include "VideoGames/PokemonLA/Inference/Objects/PokemonLA_FlagTracker.h"
#include "VideoGames/PokemonLA/Inference/PokemonLA_BlackOutDetector.h"
#include "VideoGames/PokemonLA/Inference/PokemonLA_DialogDetector.h"
#include "VideoGames/PokemonLA/Inference/PokemonLA_MountDetector.h"
#include "VideoGames/PokemonLA/Inference/PokemonLA_WildPokemonFocusDetector.h"
#include "VideoGames/PokemonLA/Options/PokemonLA_BattlePokemonActionTable.h"
#include "VideoGames/PokemonLA/PokemonLA_Locations.h"
#include "VideoGames/PokemonLA/PokemonLA_WeatherAndTime.h"
#include "VideoGames/PokemonLA/Programs/General/PokemonLA_ArceusFight.h"
#include "VideoGames/PokemonLA/Programs/PokemonLA_BattleRoutines.h"
#include "VideoGames/PokemonLA/Programs/PokemonLA_RegionNavigation.h"
#include "VideoGames/PokemonLA/Programs/PokemonLA_TimeOfDayChange.h"
#include "ClaudePlays_AnyGame.h"
#include "ClaudePlays_RoutineHelp.h"
#include "ClaudePlays_LegendsArceus.h"
#include "ClaudePlays_LegendsArceusHands.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


namespace LegendsArceus{

namespace{

//  The readers of this game log the buttons they find: not for a look at one
//  picture.
class QuietLogger final : public Logger{
public:
    using Logger::log;
    virtual void log(const std::string&, Color, LogLevel) override{}
};

bool shows_button(
    Logger& logger, VideoOverlay& overlay, const ImageViewRGB32& frame,
    NintendoSwitch::PokemonLA::ButtonType button, const ImageFloatBox& box
){
    using namespace NintendoSwitch::PokemonLA;
    ButtonDetector detector(logger, overlay, button, box, std::chrono::milliseconds(0), true);
    return detector.process_frame(frame, current_time());
}

}

Screen screen_of(const ImageViewRGB32& frame){
    using namespace NintendoSwitch::PokemonLA;
    QuietLogger logger;
    DummyVideoOverlay overlay;
    //  (The readers keep state, so there is a new one for each picture; the
    //  time is asked anew each time, because a reader wants one after it was
    //  made.)
    if (BattleMenuDetector(logger, overlay, true).process_frame(frame, current_time())){
        return Screen::BATTLE;
    }
    if (BattlePokemonSwitchDetector(logger, overlay, true).process_frame(frame, current_time())){
        return Screen::NEXT_POKEMON;
    }
    //  The yellow arrow is in all kinds of dialog boxes, also in those without
    //  a name, which NormalDialogDetector does not see. It is there once the
    //  whole text is.
    if (DialogYellowArrowDetector(logger, overlay, true).process_frame(frame, current_time())){
        //  Answers stand to the right, over the box, with an (A) beside the
        //  chosen one. (Looked for in all of the screen above the box: one
        //  that is not of an answer only makes the program careful.)
        if (shows_button(logger, overlay, frame, ButtonType::ButtonA, {0.05, 0.05, 0.90, 0.70})){
            return Screen::QUESTION;
        }
        if (BlackOutDetector(logger, overlay).process_frame(frame, current_time())){
            return Screen::BLACKED_OUT;
        }
        return Screen::TEXT;
    }
    if (ArcPhoneDetector(logger, overlay, std::chrono::milliseconds(0), true).process_frame(frame, current_time())){
        return Screen::WORLD;
    }
    //  (MapDetector alone also answers on a Pokemon's status.)
    if (MapDetector().process_frame(frame, current_time()) && read_map_zoom_level(frame) >= 0){
        return Screen::MAP;
    }
    return Screen::OTHER;
}

bool asks_nothing(const ImageViewRGB32& frame){
    switch (screen_of(frame)){
    case Screen::BATTLE:
    case Screen::BLACKED_OUT:
    case Screen::TEXT:
    case Screen::WORLD:
        return true;
    default:
        return false;
    }
}

bool shows_main_menu(const ImageViewRGB32& frame){
    //  Never: with the main menu in sight the rules let the word "save" pass,
    //  and in this game A on the menu's page for saving saves at once.
    (void)frame;
    return false;
}

int selected_move(const ImageViewRGB32& frame){
    //  The places of BattleMoveSelectionDetector: the chosen move stands on
    //  white.
    const ImageFloatBox PLACES[4] = {
        {0.800, 0.6220, 0.02, 0.032},
        {0.779, 0.6875, 0.02, 0.032},
        {0.758, 0.7530, 0.02, 0.032},
        {0.737, 0.8185, 0.02, 0.032},
    };
    int found = -1;
    for (int c = 0; c < 4; c++){
        if (!is_white(image_stats(extract_box_reference(frame, PLACES[c])))){
            continue;
        }
        if (found >= 0){
            return -1;
        }
        found = c;
    }
    return found;
}

bool item_in_hand(const ImageViewRGB32& frame){
    //  An item has its number on a cream band, a Pokemon its level on a dark
    //  one. The cream one is (205, 204, 178) on a card with true colors, and
    //  down to (169, 166, 149) on the ones that make it darker; the dark one
    //  stays below 115 in red.
    const ImageStats band = image_stats(extract_box_reference(frame, ImageFloatBox(0.849, 0.884, 0.010, 0.012)));
    return band.average.r > 150 && band.average.g > 150 && band.average.b > 135 &&
        band.average.r > band.average.b && band.stddev.sum() < 60;
}

std::string letters_of(const std::string& text){
    std::string letters;
    for (size_t c = 0; c < text.size(); c++){
        const char x = text[c];
        if (x >= 'a' && x <= 'z'){
            letters += x;
        }else if (x >= 'A' && x <= 'Z'){
            letters += (char)(x - 'A' + 'a');
        }else if (x == '\xc3' && c + 1 < text.size() && text[c + 1] == '\xa9'){
            letters += 'e';     //  The one in "Poke".
            c++;
        }
    }
    return letters;
}

namespace{

//  "a" can be made "b" with one letter changed, added or left out, or is it.
bool one_letter_off(const std::string& a, const std::string& b){
    size_t start = 0;
    while (start < a.size() && start < b.size() && a[start] == b[start]){
        start++;
    }
    size_t end = 0;
    while (end < a.size() - start && end < b.size() - start && a[a.size() - 1 - end] == b[b.size() - 1 - end]){
        end++;
    }
    return a.size() - start - end <= 1 && b.size() - start - end <= 1;
}

}

bool is_name(const std::string& read, const std::string& wanted){
    const std::string is = letters_of(read);
    const std::string name = letters_of(wanted);
    if (name.size() < 3){
        return false;
    }
    if (is == name || is == name + "s"){
        return true;
    }
    return name.size() > 5 && (one_letter_off(is, name) || one_letter_off(is, name + "s"));
}

const std::vector<std::string>& balls(){
    //  (Not the Origin Ball: the story needs it.)
    static const std::vector<std::string> BALLS = {
        "poke-ball", "great-ball", "ultra-ball", "heavy-ball", "leaden-ball", "gigaton-ball",
        "feather-ball", "wing-ball", "jet-ball",
    };
    return BALLS;
}

const std::vector<std::string>& regions(){
    static const std::vector<std::string> REGIONS = {
        "obsidian-fieldlands", "crimson-mirelands", "cobalt-coastlands", "coronet-highlands", "alabaster-icelands",
    };
    return REGIONS;
}

int region_of(const std::string& title){
    const std::string letters = letters_of(title);
    const char* const WORDS[] = {"fieldlands", "mirelands", "coastlands", "highlands", "icelands"};
    int index = 0;
    for (const char* word : WORDS){
        if (letters.find(word) != std::string::npos){
            return index;
        }
        index++;
    }
    return -1;
}

int answer_with(const std::vector<std::string>& answers, const std::string& word){
    int index = 0;
    for (const std::string& answer : answers){
        if (letters_of(answer).find(word) != std::string::npos){
            return index;
        }
        index++;
    }
    return -1;
}

int camera_push(double x){
    //  FlagNavigationAir pushes the stick 640 ms for the width of the screen.
    //  A little less here: the player walks on, and the picture is late.
    const double off = std::min(std::max(x - 0.5, -0.5), 0.5);
    if (std::abs(off) < 0.05){
        return 0;
    }
    return (int)(480 * off);
}

}   //  namespace LegendsArceus


namespace{

using namespace NintendoSwitch;
using namespace NintendoSwitch::PokemonLA;
using namespace LegendsArceus;
using namespace RoutineHelp;
using std::chrono::seconds;
using std::chrono::minutes;

//  Where the texts are: the name over a light box, its text, that of a dark box
//  and that of a see-through one, and the answers.
const ImageFloatBox SPEAKER(0.255, 0.705, 0.145, 0.060);
const ImageFloatBox LIGHT_TEXT(0.270, 0.780, 0.450, 0.120);
const ImageFloatBox DARK_TEXT(0.262, 0.750, 0.462, 0.155);
const ImageFloatBox SEE_THROUGH_TEXT(0.200, 0.720, 0.600, 0.210);
const ImageFloatBox ANSWERS(0.645, 0.300, 0.250, 0.420);
//  What is in the hand, and the tab of the Pokemon that ZL locks on to.
const ImageFloatBox HAND_NAME(0.815, 0.920, 0.130, 0.038);
const ImageFloatBox HAND_NUMBER(0.860, 0.873, 0.045, 0.036);
const ImageFloatBox LOCKED_ON(0.108, 0.862, 0.240, 0.088);
const ImageFloatBox MAP_TITLE(0.050, 0.065, 0.240, 0.055);


const char* const IN_A_BATTLE = "A battle is going on: fight, run_away or catch_pokemon.";
const char* const LOOK = " Look at the screen.";


//
//  Looking.
//

//  Stops as soon as one of "wanted" is on the screen, for a moment.
class ScreenWatcher final : public VisualInferenceCallback{
public:
    ScreenWatcher(std::vector<Screen> wanted)
        : VisualInferenceCallback("LegendsArceusScreen")
        , m_wanted(std::move(wanted))
        , m_seen(Screen::OTHER)
        , m_since(WallClock::min())
    {}

    Screen seen() const{ return m_seen.load(std::memory_order_acquire); }

    virtual void make_overlays(VideoOverlaySet&) const override{}

    using VisualInferenceCallback::process_frame;
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock timestamp) override{
        if (m_stopped){
            //  More pictures come until the session is gone: seen() stays what
            //  it stopped at.
            return true;
        }
        const Screen screen = screen_of(frame);
        if (screen != seen() || m_since == WallClock::min()){
            m_seen.store(screen, std::memory_order_release);
            m_since = timestamp;
        }
        m_stopped = timestamp - m_since >= std::chrono::milliseconds(100) &&
            std::find(m_wanted.begin(), m_wanted.end(), screen) != m_wanted.end();
        return m_stopped;
    }

private:
    const std::vector<Screen> m_wanted;
    std::atomic<Screen> m_seen;
    WallClock m_since;
    bool m_stopped = false;
};

//  Every screen the readers know.
const std::vector<Screen>& known_screens(){
    static const std::vector<Screen> KNOWN = {
        Screen::BATTLE, Screen::NEXT_POKEMON, Screen::BLACKED_OUT, Screen::QUESTION, Screen::TEXT, Screen::WORLD, Screen::MAP,
    };
    return KNOWN;
}

//  The first of "wanted" that comes. OTHER: none in that time.
Screen wait_for(RoutineTools& tools, std::chrono::milliseconds limit, const std::vector<Screen>& wanted){
    ScreenWatcher watcher(wanted);
    tools.context.wait_for_all_requests();
    return wait_until(tools.stream, tools.context, limit, {watcher}) == 0 ? watcher.seen() : Screen::OTHER;
}

Screen screen_now(RoutineTools& tools){
    tools.context.wait_for_all_requests();
    const VideoSnapshot snapshot = tools.stream.video().snapshot();
    return snapshot ? screen_of(snapshot) : Screen::OTHER;
}

//  "V" and "Y": the yellow arrow at the end of a text, read as a letter.
std::string without_arrow(std::string text){
    if (text.size() >= 2 && text[text.size() - 2] == ' ' && std::string("VvYy").find(text.back()) != std::string::npos){
        text.resize(text.size() - 2);
    }
    return text;
}

//  What is said, with who says it in front.
std::string read_dialog(RoutineTools& tools, PlayConsole& console){
    const VideoSnapshot snapshot = tools.stream.video().snapshot();
    if (!snapshot){
        return "";
    }
    NormalDialogDetector light(tools.stream.logger(), tools.stream.overlay(), true);
    if (!light.process_frame(snapshot, current_time())){
        EventDialogDetector dark(tools.stream.logger(), tools.stream.overlay(), true);
        const ImageFloatBox& box = dark.process_frame(snapshot, current_time()) ? DARK_TEXT : SEE_THROUGH_TEXT;
        return without_arrow(on_one_line(console.read_text(extract_box_reference(snapshot, box))));
    }
    const std::string name = on_one_line(console.read_text(extract_box_reference(snapshot, SPEAKER)));
    const std::string text = without_arrow(on_one_line(console.read_text(extract_box_reference(snapshot, LIGHT_TEXT))));
    return name.empty() ? text : name + ": " + text;
}

//  The answers of a question, from the top.
std::vector<std::string> read_answers(RoutineTools& tools, PlayConsole& console){
    std::vector<std::string> answers;
    const VideoSnapshot snapshot = tools.stream.video().snapshot();
    if (!snapshot){
        return answers;
    }
    const std::string lines = console.read_text(extract_box_reference(snapshot, ANSWERS)) + "\n";
    size_t start = 0;
    for (size_t end = lines.find('\n'); end != std::string::npos; end = lines.find('\n', start)){
        const std::string line = on_one_line(lines.substr(start, end - start));
        start = end + 1;
        if (line.size() >= 2){
            answers.push_back(line);
        }
    }
    return answers;
}

std::string quoted(const std::vector<std::string>& words){
    std::string list;
    for (const std::string& word : words){
        list += (list.empty() ? "\"" : ", \"") + word + "\"";
    }
    return list;
}

std::string question_text(RoutineTools& tools, PlayConsole& console){
    //  (The answers slide in.)
    tools.context.wait_for(400ms);
    const std::string text = read_dialog(tools, console);
    const std::vector<std::string> answers = read_answers(tools, console);
    return "\"" + text + "\"." +
        (answers.empty() ? std::string() : " The answers, from the top: " + quoted(answers) + ".") +
        " Answer it with UP, DOWN and A (B declines).";
}

//  Before B goes on from a text that was read: its answers can come a moment
//  after it, and B would decline.
bool answers_came(RoutineTools& tools){
    tools.context.wait_for(200ms);
    return screen_now(tools) == Screen::QUESTION;
}


//
//  Back to where the player walks.
//

//  Empty: the player can walk. Else why not. "through": the map and menus are
//  closed, texts skipped and questions declined, all with B.
std::string to_overworld(RoutineTools& tools, bool through){
    const WallClock deadline = current_time() + seconds(60);
    while (current_time() < deadline){
        switch (wait_for(tools, seconds(5), known_screens())){
        case Screen::WORLD:
            return "";
        case Screen::BATTLE:
            return IN_A_BATTLE;
        case Screen::NEXT_POKEMON:
            return "A battle is going on, and the game asks for the next Pokemon: UP, DOWN and A, then fight.";
        case Screen::QUESTION:
            if (!through){
                return "The game asks a question: answer that first (read_text, or close_menus to decline).";
            }
            break;
        case Screen::TEXT:
        case Screen::BLACKED_OUT:
            if (!through){
                return "There is a text on the screen: read that first (next_text).";
            }
            break;
        case Screen::MAP:
            if (!through){
                return "The map is open: close it first (close_menus).";
            }
            break;
        default:
            if (!through){
                return
                    "The program does not see the Arc Phone at the lower left, so the player cannot walk: a menu, a scene, "
                    "or a place without it. close_menus closes menus.";
            }
            break;
        }
        pbf_press_button(tools.context, BUTTON_B, 160ms, 840ms);
    }
    return "After a minute of pressing B the player still cannot walk." + std::string(LOOK);
}

PlayResult close_menus(RoutineTools& tools){
    const std::string why = to_overworld(tools, true);
    return why.empty() ? says("Back in the world: the player can walk.") : refused(why);
}


//
//  Texts.
//

PlayResult next_text(RoutineTools& tools, PlayConsole& console, int64_t most){
    std::vector<std::string> texts;
    const auto stopped = [&](const std::string& where){
        return says(
            (texts.empty()
                ? std::string("There was no text to go on from. ")
                : "Went past " + std::to_string(texts.size()) + (texts.size() == 1 ? " text:" : " texts:") + numbered(texts) + "\n") +
            where
        );
    };
    size_t same = 0;
    while (true){
        const Screen screen = wait_for(tools, seconds(12), known_screens());
        switch (screen){
        case Screen::QUESTION:
            return stopped("Now a question, which was not answered: " + question_text(tools, console));
        case Screen::TEXT:
        case Screen::BLACKED_OUT:
            break;
        case Screen::BATTLE:
            return stopped("Now a battle: fight, run_away or catch_pokemon.");
        case Screen::NEXT_POKEMON:
            return stopped("Now the game asks for the next Pokemon of a battle: UP, DOWN and A, then fight.");
        case Screen::WORLD:
            return stopped("Nobody speaks any more: the player can walk.");
        case Screen::MAP:
            return stopped("Now the map is open.");
        default:
            return stopped(
                "No text came for 12 seconds: a scene may be playing (wait until it is still, then next_text), or this is "
                "another screen (look)."
            );
        }

        const std::string text = read_dialog(tools, console);
        if (answers_came(tools)){
            return stopped("Now a question, which was not answered: " + question_text(tools, console));
        }
        if (!texts.empty() && text == texts.back()){
            //  The press did not come through, or it takes a moment.
            same++;
            if (same >= 5){
                return stopped("This text stays, whatever is pressed." + std::string(LOOK));
            }
        }else{
            if ((int64_t)texts.size() >= most){
                return stopped("The next text is on the screen now, not yet gone past: \"" + text + "\".");
            }
            same = 0;
            texts.push_back(text);
        }
        //  (B goes on like A does, and when a question comes up in that moment
        //  it says no. A only where B did nothing.)
        const Button button = same >= 2 && screen_now(tools) == screen ? BUTTON_A : BUTTON_B;
        pbf_press_button(tools.context, button, 160ms, 500ms);
    }
}


//
//  Battles.
//

const char* const NO_BATTLE =
    "There is no battle menu (Fight, Run) on the screen. Nothing was done.";

struct Fight{
    //  Places in the list, from 0: one for each turn, the last from then on.
    std::vector<int> moves;
    MoveStyle style = MoveStyle::NoStyle;
    bool next = true;
    //  Instead of "moves": called with the list of moves on the screen, says
    //  which one it is this turn (0 to 3).
    std::function<size_t()> choose;
};

struct BattleReport{
    //  The screen it stopped at. OTHER: nothing known came for "patience".
    Screen end = Screen::OTHER;
    size_t turns = 0;
    size_t fainted = 0;
    //  What the AI should know besides.
    std::string notes;
    bool in_time = true;
    //  The moves did not open, or none of them could be used.
    bool no_move = false;
};

//  Another note only once.
void note(BattleReport& report, const std::string& text){
    if (report.notes.find(text) == std::string::npos){
        report.notes += " " + text;
    }
}

//  From the battle menu: this turn's move. "cursor": where it is in the list,
//  which the game remembers for each Pokemon.
bool use_this_turns_move(RoutineTools& tools, const Fight& how, size_t& cursor, BattleReport& report){
    for (size_t tries = 0; screen_now(tools) == Screen::BATTLE; tries++){
        if (tries >= 3){
            note(report, "The list of moves did not open.");
            return false;
        }
        pbf_press_button(tools.context, BUTTON_A, 160ms, 1000ms);
    }

    const size_t wanted = how.choose
        ? std::min<size_t>(how.choose(), 3)
        : (size_t)how.moves[std::min(report.turns, how.moves.size() - 1)];
    bool seen = false;
    for (size_t c = 0; c < 4; c++){
        tools.context.wait_for_all_requests();
        const VideoSnapshot snapshot = tools.stream.video().snapshot();
        const int place = snapshot ? selected_move(snapshot) : -1;
        if (place >= 0){
            cursor = (size_t)place;
        }
        seen = place >= 0;
        if (cursor == wanted){
            break;
        }
        pbf_press_dpad(tools.context, cursor < wanted ? DPAD_DOWN : DPAD_UP, 160ms, 640ms);
        cursor += cursor < wanted ? 1 : (size_t)-1;
    }
    tools.context.wait_for_all_requests();
    if (!seen){
        note(report, "The program could not see where the cursor was in the list of moves: check that the right ones were used.");
    }

    for (size_t c = 0; c < 4; c++){
        if (use_move(tools.stream, tools.context, 0, cursor, how.style, true)){
            return true;
        }
        note(report, "Move " + std::to_string(cursor + 1) + " could not be used (no PP left?), so the next one was.");
        pbf_press_dpad(tools.context, DPAD_DOWN, 160ms, 640ms);
        tools.context.wait_for_all_requests();
        cursor = (cursor + 1) % 4;
    }
    note(report, "None of the four moves could be used.");
    return false;
}

//  Turn after turn until something else than the battle is on the screen.
BattleReport battle(RoutineTools& tools, const Fight& how, WallClock deadline, seconds patience){
    BattleReport report;
    size_t cursor = 0;
    while (true){
        if (current_time() >= deadline){
            report.in_time = false;
            return report;
        }
        report.end = wait_for(tools, patience, known_screens());
        switch (report.end){
        case Screen::BATTLE:
            if (!use_this_turns_move(tools, how, cursor, report)){
                report.no_move = true;
                return report;
            }
            report.turns++;
            break;
        case Screen::NEXT_POKEMON:
            report.fainted++;
            if (!how.next || report.fainted >= 6){
                return report;
            }
            //  (From the top: it goes on past those that cannot fight, and
            //  throws when there is none.)
            if (!within(tools.context, seconds(90), [&](ProControllerContext& context){
                switch_pokemon(tools.stream, context, 0, 6);
            })){
                return report;
            }
            cursor = 0;
            break;
        default:
            return report;
        }
    }
}

std::string counted(size_t number, const char* one, const char* more){
    return std::to_string(number) + " " + (number == 1 ? one : more);
}

//  What happened in it, for the end of an answer.
std::string battle_text(const BattleReport& report){
    return
        " (" + counted(report.turns, "turn", "turns") +
        (report.fainted == 0 ? std::string() : ", " + std::to_string(report.fainted) + " of your Pokemon fainted") + ".)" +
        report.notes;
}

//  The battle menu is on the screen, or comes within 20 seconds. (Or, for
//  fight, the game asks for the next Pokemon.)
bool at_battle(RoutineTools& tools, bool or_next_pokemon){
    for (size_t c = 0; c < 2; c++){
        const Screen screen = wait_for(
            tools, seconds(10), {Screen::BATTLE, Screen::NEXT_POKEMON, Screen::WORLD, Screen::QUESTION, Screen::MAP}
        );
        if (screen == Screen::BATTLE || (or_next_pokemon && screen == Screen::NEXT_POKEMON)){
            return true;
        }
        if (screen != Screen::OTHER){
            return false;
        }
        //  Out of the list of moves, or on in a text.
        pbf_press_button(tools.context, BUTTON_B, 160ms, 840ms);
    }
    return false;
}

PlayResult fight(RoutineTools& tools, const Fight& how){
    if (!at_battle(tools, true)){
        return refused(NO_BATTLE);
    }
    const BattleReport report = battle(tools, how, current_time() + minutes(13), seconds(90));
    const std::string more = battle_text(report);
    if (!report.in_time){
        return refused("The battle still goes on after 13 minutes: call fight again." + more);
    }
    if (report.no_move){
        return refused("The battle goes on, but the program got no move used." + more + LOOK);
    }
    switch (report.end){
    case Screen::WORLD:
        return says("The battle is over, and the player is back in the world." + more);
    case Screen::BLACKED_OUT:
        return says(
            "Lost: \"Everything went black\". next_text goes on; the player wakes up at a camp, without a part of what the "
            "satchel held." + more
        );
    case Screen::TEXT:
        return says(
            "A text came up: the battle is won or lost, or somebody speaks in the middle of it. next_text reads it; call "
            "fight again when the battle goes on after it." + more
        );
    case Screen::QUESTION:
        return says("The game asks a question (next_text reads it)." + more);
    case Screen::NEXT_POKEMON:
        return says(
            "Your Pokemon fainted, and the game asks for the next one: pick it with UP, DOWN and A, then call fight again." +
            more
        );
    default:
        return refused("The program lost track of the battle: for 90 seconds there was no menu it knows." + more + LOOK);
    }
}

PlayResult run_away(RoutineTools& tools){
    if (!at_battle(tools, false)){
        return refused(NO_BATTLE);
    }
    for (size_t tries = 1; tries <= 5; tries++){
        pbf_press_button(tools.context, BUTTON_B, 160ms, 1640ms);
        //  Only when "Run" asked something: A on the battle menu would be
        //  "Fight".
        if (screen_now(tools) != Screen::BATTLE){
            pbf_press_button(tools.context, BUTTON_A, 160ms, 840ms);
            switch (wait_for(
                tools, seconds(30),
                {Screen::WORLD, Screen::BATTLE, Screen::NEXT_POKEMON, Screen::BLACKED_OUT}
            )){
            case Screen::WORLD:
                return says(
                    "Ran away (" + counted(tries, "try", "tries") + "). The wild Pokemon can still be near and angry: move on."
                );
            case Screen::BATTLE:
                break;
            case Screen::NEXT_POKEMON:
                return refused(
                    "Your Pokemon fainted before it got away, and the game asks for the next one: pick it with UP, DOWN and A."
                );
            case Screen::BLACKED_OUT:
                return refused("Everything went black before it got away: next_text goes on.");
            default:
                return refused("The program lost track of the battle while it ran away." + std::string(LOOK));
            }
        }
    }
    return refused("It did not work in 5 tries: nobody can run from a trainer. The battle goes on.");
}


//
//  What is in the hand, and throwing it.
//

struct Hand{
    bool item = false;
    std::string name;
};
Hand hand_of(RoutineTools& tools, PlayConsole& console){
    Hand hand;
    tools.context.wait_for_all_requests();
    const VideoSnapshot snapshot = tools.stream.video().snapshot();
    if (snapshot){
        hand.item = item_in_hand(snapshot);
        hand.name = on_one_line(console.read_text(extract_box_reference(snapshot, HAND_NAME)));
    }
    return hand;
}
//  X changes between the items and the Pokemon.
bool change_hand(RoutineTools& tools, bool item){
    for (size_t c = 0; c < 3; c++){
        tools.context.wait_for_all_requests();
        const VideoSnapshot snapshot = tools.stream.video().snapshot();
        if (snapshot && item_in_hand(snapshot) == item){
            return true;
        }
        pbf_press_button(tools.context, BUTTON_X, 160ms, 840ms);
    }
    return false;
}

//  Goes through the hand with R until "wanted" is in it. Empty: it is; else
//  why not.
std::string take(RoutineTools& tools, PlayConsole& console, bool item, const std::string& wanted){
    if (!change_hand(tools, item)){
        return item
            ? "The program cannot get the items into the hand (X changes between them and the Pokemon)."
            : "The program cannot get the Pokemon into the hand (X changes between them and the items).";
    }
    if (wanted.empty()){
        return "";
    }
    std::vector<std::string> names;
    const size_t most = item ? 40 : 6;
    for (size_t c = 0; c < most; c++){
        const Hand hand = hand_of(tools, console);
        if (is_name(hand.name, wanted)){
            return "";
        }
        if (names.size() > 1 && hand.name == names[0]){
            break;      //  All the way round.
        }
        names.push_back(hand.name);
        pbf_press_button(tools.context, BUTTON_R, 160ms, 440ms);
    }
    return "There is no \"" + wanted + "\" to throw. In the hand there can be: " + quoted(names) + ".";
}

//  Holds ZL. What the tab of the Pokemon it locks on to says, or empty. ZL is
//  still held when this comes back: what is pressed next has to hold it on.
std::string lock_on(RoutineTools& tools, PlayConsole& console){
    tools.context.wait_for_all_requests();
    pbf_press_button(tools.context, BUTTON_ZL, 2500ms, 0ms);
    tools.context.wait_for(1500ms);
    const VideoSnapshot snapshot = tools.stream.video().snapshot();
    if (!snapshot){
        return "";
    }
    WildPokemonFocusDetector focus(tools.stream.logger(), tools.stream.overlay());
    if (!focus.process_frame(snapshot, current_time())){
        return "";
    }
    const std::string who = on_one_line(console.read_text(extract_box_reference(snapshot, LOCKED_ON)));
    return who.empty() ? "a wild Pokemon" : who;
}
//  After lock_on(): holding ZR aims, letting go throws. (As in AutoMultiSpawn.)
void throw_at_it(RoutineTools& tools){
    pbf_press_button(tools.context, BUTTON_ZL, 600ms, 0ms);
    pbf_press_button(tools.context, BUTTON_ZL | BUTTON_ZR, 240ms, 0ms);
    pbf_press_button(tools.context, BUTTON_ZL, 400ms, 0ms);
    tools.context.wait_for_all_requests();
}

const char* const NOT_LOCKED =
    "ZL locks on to no wild Pokemon: it is too far away, behind something, or there is none. Turn the camera to it, go nearer "
    "(B crouches), and try again.";

//  The ride that is under the player, or beside the (+). NOTHING: there is no
//  sign for it (in the village, or none is known yet).
MountState mount_now(RoutineTools& tools){
    for (size_t c = 0; c < 6; c++){
        tools.context.wait_for_all_requests();
        const VideoSnapshot snapshot = tools.stream.video().snapshot();
        if (snapshot){
            const MountState state = MountDetector().detect(snapshot);
            if (state != MountState::NOTHING){
                return state;
            }
        }
        tools.context.wait_for(150ms);
    }
    return MountState::NOTHING;
}
//  (MountState: NOTHING, and then "off" and "on" of each.)
bool is_on(MountState state){
    return state != MountState::NOTHING && (int)state % 2 == 0;
}
int ride_of(MountState state){
    return state == MountState::NOTHING ? -1 : ((int)state - 1) / 2;
}

//  Empty: the player is in the open and on foot, or on Basculegion, the only
//  one to throw from.
std::string can_throw(RoutineTools& tools){
    const std::string why = to_overworld(tools, false);
    if (!why.empty()){
        return why;
    }
    //  (MountDetector can take Basculegion for Ursaluna.)
    const MountState state = mount_now(tools);
    if (is_on(state) && state != MountState::BASCULEGION_ON && state != MountState::URSALUNA_ON){
        return "Nothing can be thrown from this ride: get off first (ride with \"off\").";
    }
    return "";
}

PlayResult start_battle(RoutineTools& tools, PlayConsole& console, const std::string& pokemon){
    std::string why = can_throw(tools);
    if (!why.empty()){
        return refused(why);
    }
    why = take(tools, console, false, pokemon);
    if (!why.empty()){
        return refused(why);
    }
    const std::string sent = hand_of(tools, console).name;
    const std::string who = lock_on(tools, console);
    if (who.empty()){
        return refused(NOT_LOCKED);
    }
    throw_at_it(tools);
    switch (wait_for(tools, seconds(20), {Screen::BATTLE, Screen::NEXT_POKEMON, Screen::TEXT, Screen::QUESTION, Screen::BLACKED_OUT})){
    case Screen::BATTLE:
        return says(
            "Threw " + (sent.empty() ? std::string("the first Pokemon") : sent) + " at " + who + ", and the battle has begun. "
            "Look at the moves (A), then fight; or catch_pokemon."
        );
    case Screen::OTHER:
        return refused(
            "Threw " + (sent.empty() ? std::string("a Pokemon") : sent) + " at " + who + ", but no battle began in 20 seconds: "
            "it missed, or the wild one is gone." + LOOK
        );
    default:
        return refused("Something else came up than the battle menu: next_text reads it." + std::string(LOOK));
    }
}

PlayResult catch_pokemon(RoutineTools& tools, PlayConsole& console, const std::string& ball, int64_t most){
    bool in_battle = false;
    switch (wait_for(tools, seconds(10), known_screens())){
    case Screen::BATTLE:
        in_battle = true;
        break;
    case Screen::WORLD:{
        const std::string why = can_throw(tools);
        if (!why.empty()){
            return refused(why);
        }
        break;
    }
    default:
        return refused(
            "Balls are thrown in the open or from the battle menu, and the program sees neither. Nothing was done."
        );
    }

    if (ball != "in-hand"){
        if (tools.language != Language::English){
            return refused(
                "The program knows the names of the balls only in English. Get the right one into the hand yourself (X to the "
                "items, L and R), and say \"in-hand\"."
            );
        }
        const std::string why = take(tools, console, true, ball);
        if (!why.empty()){
            return refused(why);
        }
    }

    size_t thrown = 0;
    size_t missed = 0;
    const auto so_far = [&]{ return " (" + counted(thrown, "ball", "balls") + " thrown.)"; };
    std::string who;
    while (true){
        //  Before every throw: the last ball gone, something else is in the
        //  hand.
        const Hand hand = hand_of(tools, console);
        if (!hand.item){
            return refused("There is a Pokemon in the hand, not a ball (X changes that)." + so_far());
        }
        if (letters_of(hand.name).find("origin") != std::string::npos){
            return refused("The Origin Ball is for the end of the story only. Take another one." + so_far());
        }
        if (ball != "in-hand" && !is_name(hand.name, ball)){
            return refused("There are no more of these balls: now \"" + hand.name + "\" is in the hand." + so_far());
        }
        if ((int64_t)thrown >= most){
            return refused(
                "Not caught yet" + so_far() +
                (in_battle
                    ? " The battle goes on: make it weaker, without making it faint, or use a better ball."
                    : " Come from behind while it does not see you, use a better ball, or weaken it in a battle.")
            );
        }

        if (in_battle){
            pbf_press_button(tools.context, BUTTON_ZR, 240ms, 1500ms);
            const Screen after = screen_now(tools);
            if (after == Screen::BATTLE){
                if (++missed >= 3){
                    return refused("ZR throws nothing here: is it a trainer's Pokemon?" + so_far());
                }
                continue;
            }
            thrown++;
            if (after != Screen::WORLD){
                //  With "ZR Button Confirmation" in the settings the game asks
                //  first.
                pbf_press_button(tools.context, BUTTON_A, 160ms, 840ms);
            }
            switch (wait_for(
                tools, seconds(30),
                {Screen::BATTLE, Screen::WORLD, Screen::NEXT_POKEMON, Screen::TEXT, Screen::QUESTION, Screen::BLACKED_OUT}
            )){
            case Screen::BATTLE:
                continue;
            case Screen::WORLD:
                return says("The battle is over after the last throw: it is caught, unless it ran away." + so_far());
            case Screen::NEXT_POKEMON:
                return refused("Your Pokemon fainted, and the game asks for the next one: UP, DOWN and A." + so_far());
            case Screen::BLACKED_OUT:
                return refused("Everything went black: next_text goes on." + so_far());
            case Screen::OTHER:
                return refused("The program lost track of the battle." + so_far() + LOOK);
            default:
                return says("A text came up after the last throw: next_text reads it." + so_far());
            }
        }

        const std::string target = lock_on(tools, console);
        if (target.empty()){
            if (thrown == 0){
                return refused(NOT_LOCKED);
            }
            //  Let go of ZL, and look at what happened.
            tools.context.wait_for_all_requests();
            const Screen screen = wait_for(tools, seconds(5), known_screens());
            if (screen == Screen::BATTLE){
                return says("A battle began: fight, run_away or catch_pokemon." + so_far());
            }
            if (screen != Screen::WORLD){
                return refused("Something else came up: next_text, if it is a text." + so_far() + LOOK);
            }
            return says(
                "After the last throw ZL finds " + (who.empty() ? std::string("it") : who) + " no more: it is caught, or it "
                "got away. The Pokedex (DOWN) shows which." + so_far()
            );
        }
        who = target;
        throw_at_it(tools);
        thrown++;
        //  The ball shakes on the ground.
        if (wait_for(tools, seconds(7), {Screen::BATTLE, Screen::BLACKED_OUT, Screen::TEXT, Screen::QUESTION}) != Screen::OTHER){
            const Screen screen = screen_now(tools);
            return screen == Screen::BATTLE
                ? says("A battle began: fight, run_away or catch_pokemon." + so_far())
                : says("A text came up: next_text reads it." + so_far());
        }
    }
}


//
//  The ride Pokemon.
//

const char* const RIDES[] = {"wyrdeer", "ursaluna", "basculegion", "sneasler", "braviary"};

int ride_index(const std::string& name){
    int index = 0;
    for (const char* ride : RIDES){
        if (name == ride){
            return index;
        }
        index++;
    }
    return -1;
}

const char* const NO_RIDES =
    "The program sees no sign of a ride Pokemon beside the (+): the player is in the village or inside, has not got the first "
    "one (Wyrdeer) from the story yet, or something is over it.";
const char* const IN_THE_AIR =
    "The player hangs under Braviary in the air: getting off there is a fall. Y dives down, and it lets go on the ground.";

PlayResult get_off(RoutineTools& tools){
    for (size_t c = 0; c < 4; c++){
        const MountState state = mount_now(tools);
        if (state == MountState::NOTHING){
            return refused(NO_RIDES);
        }
        if (!is_on(state)){
            return says("On foot.");
        }
        if (state == MountState::BRAVIARY_ON){
            return refused(IN_THE_AIR);
        }
        pbf_press_button(tools.context, BUTTON_PLUS, 160ms, 1000ms);
    }
    return refused("PLUS does not get the player off." + std::string(LOOK));
}

//  "wanted": of RIDES.
PlayResult ride(RoutineTools& tools, int wanted){
    const std::string why = to_overworld(tools, false);
    if (!why.empty()){
        return refused(why);
    }
    if (wanted < 0){
        return get_off(tools);
    }
    //  The wheel, as in change_mount(): LEFT goes up in it, RIGHT down, and it
    //  is round. In the water Basculegion has Wyrdeer's place.
    const int WHEEL[] = {0, 1, 0, 2, 3};
    const int URSALUNA = 1;
    const int BASCULEGION = 2;
    const int BRAVIARY = 4;
    const auto one_of_two = [&](int ride){ return ride == URSALUNA || ride == BASCULEGION; };

    const std::string name = RIDES[wanted];
    size_t mounted = 0;
    int must_be = -1;       //  Ursaluna or Basculegion, when it can be told.
    std::vector<int> others;
    for (size_t c = 0; c < 12; c++){
        const MountState state = mount_now(tools);
        if (state == MountState::NOTHING){
            return refused(NO_RIDES);
        }
        int current = ride_of(state);
        if (is_on(state) && one_of_two(current)){
            //  (MountDetector takes Basculegion for Ursaluna when they are
            //  ridden.)
            if (must_be >= 0){
                current = must_be;
            }else if (one_of_two(wanted)){
                return says("The player rides already: in the water on basculegion, on land on ursaluna.");
            }
        }
        if (current == wanted && is_on(state)){
            return says("On " + name + ".");
        }
        if (state == MountState::BRAVIARY_ON){
            return refused(IN_THE_AIR);
        }
        if (current == wanted){
            if (mounted >= 3){
                return refused("PLUS does not get the player on " + name + " here: is there room for it?" + LOOK);
            }
            mounted++;
            must_be = current;
            pbf_press_button(tools.context, BUTTON_PLUS, 160ms, wanted == BRAVIARY ? 2240ms : 1200ms);
            continue;
        }
        if (WHEEL[current] == WHEEL[wanted]){
            return refused(
                "There is no " + name + " here: basculegion is there only when the player swims, and then in the place of "
                "wyrdeer."
            );
        }
        if (others.size() >= 5){
            break;
        }
        others.push_back(current);
        must_be = current == URSALUNA ? BASCULEGION : URSALUNA;
        //  Never past Braviary, which takes the player into the air when one
        //  is ridden.
        const bool right = wanted == BRAVIARY ? WHEEL[current] == 0 : WHEEL[wanted] < WHEEL[current];
        pbf_press_dpad(tools.context, right ? DPAD_RIGHT : DPAD_LEFT, 160ms, is_on(state) ? 1800ms : 600ms);
    }
    std::vector<std::string> known;
    for (int c = 0; c < 5; c++){
        if (std::find(others.begin(), others.end(), c) != others.end()){
            known.emplace_back(RIDES[c]);
        }
    }
    return refused(
        "There is no " + name + " to ride here. The program saw: " + quoted(known) + ". Each comes with the story."
    );
}


//
//  The camp, its tent, and the way back to the village.
//

enum class AtCamp{ STAY, REST, VILLAGE };

//  Away from what attacks: nobody can travel by the map before.
void get_away(RoutineTools& tools){
    const MountState state = mount_now(tools);
    Button dash = BUTTON_NONE;
    if (state != MountState::NOTHING){
        if (!is_on(state)){
            pbf_press_button(tools.context, BUTTON_PLUS, 160ms, 1200ms);
        }
        if (ride_of(state) != 3){
            dash = BUTTON_B;    //  (On Sneasler it is a jump.)
        }
    }
    pbf_controller_state(tools.context, dash, DPAD_NONE, {0, +1}, {0, 0}, 8000ms);
    tools.context.wait_for_all_requests();
}

//  Waits for the black screen between two places to be over, then for the world.
//  False without a black screen: the player can stand where he was, and walk.
bool arrive(RoutineTools& tools, seconds limit, bool press_on){
    BlackScreenOverWatcher top(COLOR_RED, {0.20, 0.02, 0.60, 0.05});
    BlackScreenOverWatcher bottom(COLOR_RED, {0.20, 0.93, 0.60, 0.05});
    //  Within a region, as in goto_camp_from_overworld().
    BlackScreenOverWatcher middle(COLOR_RED, {0.1, 0.1, 0.8, 0.6});
    std::vector<PeriodicInferenceCallback> over = {{top}, {bottom}};
    if (!press_on){
        over.emplace_back(middle);
    }
    tools.context.wait_for_all_requests();
    const int ret = run_until<ProControllerContext>(
        tools.stream, tools.context,
        [&](ProControllerContext& context){
            const WallClock deadline = current_time() + limit;
            while (current_time() < deadline){
                if (press_on){
                    //  Texts on the way.
                    pbf_press_button(context, BUTTON_B, 160ms, 840ms);
                }else{
                    pbf_wait(context, 1000ms);
                }
                context.wait_for_all_requests();
            }
        },
        over
    );
    if (ret < 0 || wait_for(tools, seconds(40), {Screen::WORLD}) != Screen::WORLD){
        return false;
    }
    tools.context.wait_for(1000ms);
    return true;
}

//  Empty: at the first camp of "region" (which is read from the map's title,
//  when it can be). Else why not.
std::string travel_to_camp(RoutineTools& tools, PlayConsole& console, int& region){
    for (size_t tries = 0; tries < 3; tries++){
        const std::string why = to_overworld(tools, tries > 0);
        if (!why.empty()){
            return why;
        }
        pbf_press_button(tools.context, BUTTON_MINUS, 160ms, 240ms);
        if (wait_for(tools, seconds(6), {Screen::MAP}) != Screen::MAP){
            continue;
        }
        tools.context.wait_for(500ms);
        const std::string title = read_part(console, tools.stream, MAP_TITLE);
        if (letters_of(title).find("jubilife") != std::string::npos){
            pbf_press_button(tools.context, BUTTON_B, 160ms, 840ms);
            return "The player is in Jubilife Village: the guard at the front gate opens the map of the regions (A on one goes there).";
        }
        const int read = region_of(title);
        if (read >= 0){
            region = read;
        }
        if (region < 0){
            pbf_press_button(tools.context, BUTTON_B, 160ms, 840ms);
            return "The program cannot read the name of the region on the map (\"" + title + "\"): say it with \"region\".";
        }

        //  "Choose Destination": the first camp is at the top.
        pbf_press_button(tools.context, BUTTON_X, 160ms, 240ms);
        ButtonDetector list(
            tools.stream.logger(), tools.stream.overlay(), ButtonType::ButtonA, {0.55, 0.40, 0.20, 0.40},
            std::chrono::milliseconds(200), true
        );
        tools.context.wait_for_all_requests();
        if (wait_until(tools.stream, tools.context, seconds(3), {list}) == 0){
            pbf_mash_button(tools.context, BUTTON_A, 1000ms);
            if (!arrive(tools, seconds(25), false)){
                return "The journey to the camp did not begin, or did not end where the player can walk." + std::string(LOOK);
            }
            return "";
        }
        //  Under attack there is no such list.
        pbf_mash_button(tools.context, BUTTON_B, 1000ms);
        if (wait_for(tools, seconds(3), {Screen::WORLD}) == Screen::WORLD){
            get_away(tools);
        }
    }
    return
        "The game does not let the player travel now: usually something is still attacking. Get away from it first (ride, or "
        "fight it), then try again.";
}

//  From the arrival spot of the camp: the professor, who brings the player back.
PlayResult to_village(RoutineTools& tools, PlayConsole& console, Camp camp){
    goto_professor(tools.stream.logger(), tools.context, camp);
    std::vector<std::string> texts;
    const auto ended = [&](const std::string& why){
        return refused(why + (texts.empty() ? std::string() : " What was said:" + numbered(texts)));
    };
    size_t asked = 0;
    size_t questions = 0;
    const WallClock deadline = current_time() + minutes(3);
    while (current_time() < deadline){
        switch (wait_for(tools, seconds(6), known_screens())){
        case Screen::WORLD:
            if (asked >= 4){
                return ended(
                    "At the camp, but the professor does not answer: he is not where the program looked for him, or he does not "
                    "bring the player back at this point of the story. Look for him near the crafting bench."
                );
            }
            asked++;
            pbf_press_button(tools.context, BUTTON_A, 160ms, 1200ms);
            break;
        case Screen::QUESTION:{
            tools.context.wait_for(400ms);
            const std::vector<std::string> answers = read_answers(tools, console);
            //  "Return to the village" is the second of three. Before that he
            //  may offer to look at the Pokedex: the first answer.
            int village = answer_with(answers, "village");
            if (village < 0 && tools.language != Language::English && answers.size() == 3){
                village = 1;
            }
            for (int c = 0; c < village; c++){
                pbf_press_dpad(tools.context, DPAD_DOWN, 160ms, 440ms);
            }
            if (village < 0 && ++questions > 3){
                return ended("At the camp, but the professor asks something else: " + question_text(tools, console));
            }
            pbf_press_button(tools.context, BUTTON_A, 160ms, 1000ms);
            if (village >= 0){
                return arrive(tools, seconds(60), true)
                    ? says(
                        "In Jubilife Village, at the front gate, with the back to it." +
                        (texts.empty() ? std::string() : " What the professor said:" + numbered(texts))
                    )
                    : ended("The way back to the village did not begin, or did not end where the player can walk." + std::string(LOOK));
            }
            break;
        }
        case Screen::TEXT:{
            const std::string text = read_dialog(tools, console);
            if (answers_came(tools)){
                break;
            }
            if (texts.size() < 15 && (texts.empty() || texts.back() != text)){
                texts.push_back(text);
            }
            pbf_press_button(tools.context, BUTTON_B, 160ms, 800ms);
            break;
        }
        case Screen::OTHER:
            //  The pages of the Pokedex, after a report.
            pbf_press_button(tools.context, BUTTON_B, 160ms, 1000ms);
            break;
        default:
            return ended("Something else came up at the camp." + std::string(LOOK));
        }
    }
    return ended("At the camp, but the talk with the professor did not end in 3 minutes." + std::string(LOOK));
}

//  "obsidian-fieldlands" -> "Obsidian Fieldlands"
std::string title_of(std::string region){
    bool first = true;
    for (char& c : region){
        if (first && c >= 'a' && c <= 'z'){
            c = (char)(c - 'a' + 'A');
        }
        first = c == '-';
        if (first){
            c = ' ';
        }
    }
    return region;
}

struct Journey{
    AtCamp then = AtCamp::STAY;
    TimeOfDay time = TimeOfDay::NONE;
    //  Of regions(), or -1: read it from the map.
    int region = -1;
};

PlayResult go_to_camp(RoutineTools& tools, PlayConsole& console, const Journey& how){
    int region = how.region;
    const std::string why = travel_to_camp(tools, console, region);
    if (!why.empty()){
        return refused(why);
    }
    const Camp camp = map_region_default_camp((MapRegion)((int)MapRegion::FIELDLANDS + region));
    const std::string where = "At the first camp of the " + title_of(regions()[(size_t)region]);
    switch (how.then){
    case AtCamp::STAY:
        return says(where + ": the tent (rest) is ahead on the left, the professor on the right.");
    case AtCamp::VILLAGE:
        return to_village(tools, console, camp);
    case AtCamp::REST:
        break;
    }
    if (!within(tools.context, seconds(100), [&](ProControllerContext& context){
        change_time_of_day_at_tent(tools.stream, context, how.time, camp);
    })){
        return refused(where + ", but the rest in the tent did not end in time." + LOOK);
    }
    const std::string stuck = to_overworld(tools, true);
    if (!stuck.empty()){
        return refused(where + ", after a rest in the tent. " + stuck);
    }
    return says(where + ". Rested in the tent: the team is healed.");
}


//
//  To the flag.
//

PlayResult go_to_marker(RoutineTools& tools, int64_t most){
    const std::string why = to_overworld(tools, false);
    if (!why.empty()){
        return refused(why);
    }
    const MountState state = mount_now(tools);
    //  (MountDetector can take Basculegion for Ursaluna, which does nothing with B.)
    const bool dash = state == MountState::WYRDEER_ON || state == MountState::BASCULEGION_ON || state == MountState::URSALUNA_ON;

    enum class End{ TIME, REACHED, NO_FLAG, GONE, STUCK };
    End end = End::TIME;
    double first = -1;
    double last = -1;
    ScreenWatcher event({
        Screen::BATTLE, Screen::NEXT_POKEMON, Screen::BLACKED_OUT, Screen::QUESTION, Screen::TEXT,
    });
    FlagTracker flag(tools.stream.logger(), tools.stream.overlay());
    const int ret = run_until<ProControllerContext>(
        tools.stream, tools.context,
        [&](ProControllerContext& context){
            const auto look = [&](double& distance, double& x){
                double y = 0;
                return flag.get(distance, x, y);
            };
            double distance = -1;
            double x = 0.5;
            //  All the way round, until it is in sight.
            context.wait_for(1000ms);
            for (size_t c = 0; !look(distance, x); c++){
                if (c >= 9){
                    end = End::NO_FLAG;
                    return;
                }
                pbf_move_right_joystick(context, {+1, 0}, 400ms, 0ms);
                context.wait_for_all_requests();
                context.wait_for(600ms);
            }

            const WallClock deadline = current_time() + seconds(most);
            WallClock seen = current_time();
            WallClock nearer = current_time();
            double best = 1e9;
            //  A little ahead of the clock, so that the stick is never let go.
            pbf_move_left_joystick(context, {0, +1}, 200ms, 0ms);
            while (current_time() < deadline){
                int push = 0;
                if (look(distance, x)){
                    seen = current_time();
                    push = camera_push(x);
                    if (distance >= 0){
                        first = first < 0 ? distance : first;
                        last = distance;
                        if (distance <= 6){
                            end = End::REACHED;
                            return;
                        }
                        if (distance < best - 2){
                            best = distance;
                            nearer = current_time();
                        }
                    }
                }else if (current_time() - seen > seconds(4)){
                    end = last >= 0 && last <= 20 ? End::REACHED : End::GONE;
                    return;
                }
                if (current_time() - nearer > seconds(10) && best < 1e9){
                    end = End::STUCK;
                    return;
                }
                const Button button = dash ? BUTTON_B : BUTTON_NONE;
                const Milliseconds turn(std::abs(push));
                if (push != 0){
                    pbf_controller_state(context, button, DPAD_NONE, {0, +1}, {push < 0 ? -1. : +1., 0}, turn);
                }
                pbf_controller_state(context, button, DPAD_NONE, {0, +1}, {0, 0}, 400ms - turn);
                context.wait_for(400ms);
            }
        },
        {event, flag}
    );
    const std::string way =
        first >= 0 && last >= 0
            ? " The flag was " + std::to_string((int)first) + " away, and is " + std::to_string((int)last) + " away now."
            : std::string();
    if (ret == 0){
        switch (event.seen()){
        case Screen::BATTLE:
        case Screen::NEXT_POKEMON:
            return says("A battle began on the way: fight, run_away or catch_pokemon, then call go_to_marker again." + way);
        case Screen::BLACKED_OUT:
            return refused("Everything went black on the way: next_text goes on." + way);
        default:
            return says("Somebody spoke on the way: next_text reads it." + way);
        }
    }
    switch (end){
    case End::REACHED:
        return says("The flag is reached." + way);
    case End::NO_FLAG:
        return refused(
            "There is no flag in sight, all the way round. Set one on the map first: MINUS, the cursor on the place, A, and the "
            "flag among the marks. (The yellow mark of the mission is not one.)"
        );
    case End::GONE:
        return says("The flag went out of sight on the way: call it again to look for it." + way);
    case End::STUCK:
        return says(
            "The player came no nearer for 10 seconds: a wall, water or a cliff is in the way. Go around it, or use another ride "
            "(sneasler climbs, basculegion swims, braviary glides), or set a flag nearer by." + way
        );
    default:
        return says("Not there yet after the time you gave: call it again, or look what is in the way." + way);
    }
}


//
//  The nobles.
//

//  What ArceusFight does on a console, with the texts and answers read.
class NobleFight final : public FightGame{
public:
    //  "balms": what is in the hand at the start.
    NobleFight(RoutineTools& tools, PlayConsole& console, const Fight& how, std::string balms)
        : m_tools(tools)
        , m_console(console)
        , m_how(how)
        , m_balms(std::move(balms))
        , m_start(current_time())
    {}

    //  Not empty: it was given up, because of this.
    const std::string& given_up() const{ return m_given_up; }
    const std::vector<std::string>& texts() const{ return m_texts; }

    virtual FightEvent attack(bool even) override{
        if (balms_are_gone()){
            return FightEvent::NONE;
        }
        const double side = even ? 1 : -1;
        return watched([side](ProControllerContext& context){
            //  Locked on, round the noble all the time: two balms, three rolls.
            const Milliseconds total = 2 * 600ms + 3 * 900ms + 200ms;
            ssf_press_button(context, BUTTON_ZL, 0ms, total);
            ssf_press_left_joystick(context, {side, 0}, 0ms, total);
            pbf_wait(context, 200ms);
            for (size_t c = 0; c < 2; c++){
                ssf_press_button(context, BUTTON_ZR, 600ms, 200ms);
            }
            for (size_t c = 0; c < 3; c++){
                ssf_press_button(context, BUTTON_Y, 900ms, 160ms);
            }
        });
    }
    virtual FightEvent throw_all() override{
        return watched([](ProControllerContext& context){
            ssf_press_button(context, BUTTON_ZL, 0ms, 10 * 600ms + 200ms);
            pbf_wait(context, 200ms);
            for (size_t c = 0; c < 10; c++){
                ssf_press_button(context, BUTTON_ZR, 600ms, 200ms);
            }
        });
    }
    virtual void pokemon_battle() override{
        const BattleReport report = battle(
            m_tools, m_how, current_time() + minutes(6), std::chrono::seconds(20)
        );
        if (!report.in_time || report.no_move || report.end == Screen::NEXT_POKEMON){
            m_given_up = "The battle of your own Pokemon with it did not go on" + battle_text(report);
        }
    }
    virtual void next_dialog() override{
        const std::string text = read_dialog(m_tools, m_console);
        if (answers_came(m_tools)){
            m_given_up = "The game asks: " + question_text(m_tools, m_console);
            return;
        }
        remember(text);
        pbf_press_button(m_tools.context, BUTTON_B, 160ms, 1200ms);
        m_tools.context.wait_for_all_requests();
    }
    //  "Restart battle", "Continue battle" (then: from the checkpoint, or from
    //  the start), "Admit defeat".
    virtual void continue_from_checkpoint() override{
        size_t questions = 0;
        const WallClock deadline = current_time() + std::chrono::seconds(90);
        while (current_time() < deadline){
            switch (wait_for(m_tools, std::chrono::seconds(10), {Screen::QUESTION, Screen::TEXT, Screen::BLACKED_OUT})){
            case Screen::TEXT:
            case Screen::BLACKED_OUT:
                remember(read_dialog(m_tools, m_console));
                if (answers_came(m_tools)){
                    break;
                }
                pbf_press_button(m_tools.context, BUTTON_B, 160ms, 1200ms);
                break;
            case Screen::QUESTION:{
                m_tools.context.wait_for(400ms);
                const std::vector<std::string> answers = read_answers(m_tools, m_console);
                int place = answer_with(answers, "checkpoint");
                if (place < 0){
                    place = answer_with(answers, "continue");
                }
                if (place < 0 && m_tools.language != Language::English && questions < 2){
                    place = questions == 0 ? 1 : 0;
                }
                if (place < 0 || questions >= 4){
                    m_given_up = "Knocked out, and the game asks: " + question_text(m_tools, m_console);
                    return;
                }
                questions++;
                for (int c = 0; c < place; c++){
                    pbf_press_dpad(m_tools.context, DPAD_DOWN, 160ms, 440ms);
                }
                pbf_press_button(m_tools.context, BUTTON_A, 160ms, 1500ms);
                break;
            }
            default:
                //  Nothing more is asked: it goes on, or it never asked.
                if (questions == 0){
                    m_given_up = "Knocked out, and the game did not ask how to go on";
                }
                return;
            }
        }
        m_given_up = "Knocked out, and the questions after it did not end";
    }
    virtual double seconds() override{
        return m_given_up.empty()
            ? std::chrono::duration<double>(current_time() - m_start).count()
            : 1e9;      //  The end for fight().
    }

private:
    bool can_be_balms(const Hand& hand) const{
        if (!letters_of(m_balms).empty()){
            return is_name(hand.name, m_balms);
        }
        //  They were not read at the start (without the Arc Phone in the
        //  picture that was not seen as the world): known by the word then.
        const std::string letters = letters_of(hand.name);
        return m_tools.language != Language::English || letters.size() < 5 || letters.find("balm") != std::string::npos;
    }
    //  When it is over (or was none), what the satchel holds is in the hand
    //  again: that is not for throwing away.
    bool balms_are_gone(){
        if (screen_now(m_tools) != Screen::WORLD){
            return false;
        }
        Hand hand = hand_of(m_tools, m_console);
        for (size_t c = 0; c < 2 && !can_be_balms(hand); c++){
            m_tools.context.wait_for(400ms);
            hand = hand_of(m_tools, m_console);
        }
        if (can_be_balms(hand)){
            m_others = 0;
            return false;
        }
        //  (A Pokemon can be in it for a while, when one can be sent in.)
        m_others++;
        if (!hand.item && m_others < 4){
            return false;
        }
        m_given_up =
            "The balms are gone from the hand (now: \"" + hand.name + "\"), so the battle with the noble is over, or the player "
            "is not in it any more. Look.";
        return true;
    }
    void remember(const std::string& text){
        if (m_texts.empty() || m_texts.back() != text){
            m_texts.push_back(text);
        }
        if (m_texts.size() > 8){
            m_texts.erase(m_texts.begin());
        }
    }
    FightEvent watched(std::function<void(ProControllerContext&)> commands){
        ScreenWatcher watcher({
            Screen::BLACKED_OUT, Screen::BATTLE, Screen::NEXT_POKEMON, Screen::TEXT, Screen::QUESTION,
        });
        const int ret = run_until<ProControllerContext>(
            m_tools.stream, m_tools.context,
            [&](ProControllerContext& context){
                commands(context);
                pbf_wait(context, 100ms);
                context.wait_for_all_requests();
            },
            {watcher}
        );
        if (ret != 0){
            return FightEvent::NONE;
        }
        switch (watcher.seen()){
        case Screen::BLACKED_OUT:
            return FightEvent::LOST;
        case Screen::BATTLE:
        case Screen::NEXT_POKEMON:
            return FightEvent::BATTLE;
        default:
            break;
        }
        //  The menu after a loss.
        const std::vector<std::string> answers = read_answers(m_tools, m_console);
        return watcher.seen() == Screen::QUESTION && answer_with(answers, "defeat") >= 0
            ? FightEvent::LOST : FightEvent::DIALOG;
    }

private:
    RoutineTools& m_tools;
    PlayConsole& m_console;
    const Fight m_how;
    const std::string m_balms;
    const WallClock m_start;
    size_t m_others = 0;
    std::string m_given_up;
    std::vector<std::string> m_texts;
};

PlayResult fight_noble(RoutineTools& tools, PlayConsole& console, const Fight& how, int64_t losses){
    const Screen screen = wait_for(tools, seconds(3), known_screens());
    Hand hand;
    switch (screen){
    case Screen::TEXT:
    case Screen::QUESTION:
    case Screen::BLACKED_OUT:
        return refused("There is a text on the screen: go through it first (next_text), until the player can move.");
    case Screen::MAP:
        return refused("The map is open: close it first (close_menus).");
    case Screen::WORLD:
        //  (Not to throw away the balls of the satchel somewhere in a field.)
        hand = hand_of(tools, console);
        if (tools.language == Language::English && letters_of(hand.name).size() >= 5 &&
            letters_of(hand.name).find("balm") == std::string::npos
        ){
            return refused(
                "This is not the battle with a noble: \"" + hand.name + "\" is in the hand, not its balms. Talk to the warden at "
                "the arena first."
            );
        }
        break;
    default:
        break;
    }

    FightRules rules;
    rules.max_losses = (size_t)losses;
    rules.max_seconds = 13 * 60;
    rules.dialogs_at_end = 6;
    NobleFight game(tools, console, how, hand.item ? hand.name : std::string());
    const FightResult result = PokemonLA::fight(game, rules);
    const std::string more =
        " (" + counted(result.battles, "battle", "battles") + " of your Pokemon with it, knocked out " +
        counted(result.losses, "time", "times") + ".)" +
        (game.texts().empty() ? std::string() : " The last texts:" + numbered(game.texts()));
    if (!game.given_up().empty()){
        return refused(game.given_up() + more);
    }
    switch (result.end){
    case FightResult::End::OVER:
        return says("One text came after the other, so it is probably over: next_text goes on, and look." + more);
    case FightResult::End::LOSSES:
        return refused(
            "Knocked out as often as you allowed. The game asks how to go on: continue (from the checkpoint) and call "
            "fight_noble again, or admit defeat and come back with a stronger team." + more
        );
    default:
        return refused("Not won in 13 minutes, and it goes on now: call fight_noble again at once." + more);
    }
}


//
//  The expert.
//

//  "moves" of fight and fight_noble, as places from 0. Empty: they are wrong.
std::vector<int> moves_of(const QJsonObject& input){
    std::vector<int> places;
    const QJsonArray moves = input.value("moves").toArray();
    for (const QJsonValue& move : moves){
        const int place = move.toInt(0);
        if (place < 1 || place > 4){
            return {};
        }
        if (places.size() < 50){
            places.push_back(place - 1);
        }
    }
    return places;
}
const char* const WRONG_MOVES =
    "The moves are the places 1 to 4 of the list of moves: \"moves\":[1] is the first one all the time. Nothing was done.";


class LegendsArceusExpert : public GameExpert{
public:
    virtual std::string name() const override{
        return "Pokemon Legends: Arceus (the routines of its programs)";
    }

    virtual std::string instructions() const override{
        return INSTRUCTIONS;
    }

    virtual std::vector<PlayTool> tools() const override{
        const char* const MOVES =
            R"("moves":{"type":"array","items":{"type":"integer","minimum":1,"maximum":4},"description":"The places of the )"
            R"(moves in the list, from the top: one for each turn. The last one is used from then on. [1] is the first move )"
            R"(all the time."})";
        const char* const STYLE =
            R"("style":{"type":"string","enum":["normal","agile","strong"],"description":"normal if left out. agile and strong )"
            R"(only work for a move that is mastered, and cost more PP."})";
        std::vector<PlayTool> tools;
        tools.push_back(tool_of(
            "fight",
            "Fights the battle on the screen to its end, turn after turn with the moves you give, against the foe that is "
            "chosen (ZL changes that). Look at the moves and the foe first, and choose moves that work well on it. Stops when "
            "the battle is over or somebody speaks. Can take many minutes.",
            std::string(MOVES) + "," + STYLE + "," +
            R"("send_next":{"type":"boolean","description":"When your Pokemon faints, send out the next one of the team and )"
            R"(go on with the same places. true if left out."})",
            R"("moves")"
        ));
        tools.push_back(tool_of(
            "run_away",
            "Runs from the wild battle on the screen, trying again until it works. Not from a trainer.",
            ""
        ));
        tools.push_back(tool_of(
            "start_battle",
            "In the open, on foot: locks on to the wild Pokemon in front of the player (ZL) and throws one of your own at it, "
            "which starts the battle. Stand near it, with the camera on it.",
            R"("pokemon":{"type":"string","description":"Which one of the team, by its name on the screen. The one that is in )"
            R"(the hand if left out."})"
        ));
        tools.push_back(tool_of(
            "catch_pokemon",
            "Throws balls at a wild Pokemon until it is caught: in the open at the one in front of the player (locks on with ZL), "
            "or from the battle menu at the foe.",
            R"("ball":{"type":"string","enum":)" + json_names(ball_names()) +
            R"(,"description":"in-hand: what is in the hand now."},)"
            R"("max_balls":{"type":"integer","description":"1 to 20. 5 if left out."})",
            R"("ball")"
        ));
        tools.push_back(tool_of(
            "next_text",
            "Reads what somebody says and goes on, text after text, and gives you all of it. Stops at a question "
            "(without answering it), a battle, or when nobody speaks any more.",
            R"("max_texts":{"type":"integer","description":"Stop after this many: 1 to 40. 15 if left out."})"
        ));
        tools.push_back(tool_of(
            "close_menus",
            "Presses B until the player can walk again: closes menus and the map, skips texts, declines questions.",
            ""
        ));
        tools.push_back(tool_of(
            "ride",
            "Gets on this ride Pokemon, or off, and checks that it worked.",
            R"("pokemon":{"type":"string","enum":["wyrdeer","ursaluna","basculegion","sneasler","braviary","off"]})",
            R"("pokemon")"
        ));
        tools.push_back(tool_of(
            "go_to_camp",
            "Travels to the first camp of the region the player is in, from anywhere outside in it, and does what you say there. "
            "Not from the village.",
            R"("then":{"type":"string","enum":["stay","rest","morning","midday","evening","midnight","village"],)"
            R"("description":"rest: in the tent, which heals the team. morning to midnight: the same, until then. village: the )"
            R"(professor takes the player back to Jubilife Village. stay if left out."},)"
            R"("region":{"type":"string","enum":)" + json_names(regions()) +
            R"(,"description":"Only when the game is not in English: the region the player is in."})"
        ));
        tools.push_back(tool_of(
            "go_to_marker",
            "Walks or rides straight toward the flag that you set on the map, and keeps the camera on it. It finds no way around "
            "anything.",
            R"("seconds":{"type":"integer","description":"At most this long, 10 to 180. 60 if left out."})"
        ));
        tools.push_back(tool_of(
            "fight_noble",
            "Experimental: the battle with a frenzied noble (or Origin Dialga or Palkia, or Arceus), which is too fast to play "
            "step by step. Call it as soon as the player can move in the arena. Locks on, throws balms, rolls, "
            "fights with your first Pokemon when the game lets it, and goes on from the checkpoint after a loss. It does not see "
            "the attacks.",
            std::string(MOVES) + "," + STYLE + "," +
            R"("max_losses":{"type":"integer","description":"Stop after more than this many: 0 to 20. 8 if left out."})",
            R"("moves")"
        ));
        return tools;
    }

    //  (There is no memory to say anything from. What the screen shows, the
    //  readers say: ClaudePlays_Sees.h.)
    virtual std::string sees() override{ return ""; }

    virtual PlayResult run(const PlayCall& call, PlayConsole& console) override{
        const QJsonObject input = input_of(call);

        if (call.name == "fight" || call.name == "fight_noble"){
            Fight how;
            how.moves = moves_of(input);
            if (how.moves.empty()){
                return refused(WRONG_MOVES);
            }
            const std::string style = text_of(input, "style");
            if (style == "agile"){
                how.style = MoveStyle::Agile;
            }else if (style == "strong"){
                how.style = MoveStyle::Strong;
            }else if (!style.empty() && style != "normal"){
                return refused("The style is normal, agile or strong. Nothing was done.");
            }
            how.next = input.value("send_next").toBool(true);
            if (call.name == "fight"){
                return console.run_routine(minutes(15), [how](RoutineTools& tools){ return fight(tools, how); });
            }
            const int64_t losses = number_of(input, "max_losses", 8, 0, 20);
            return console.run_routine(minutes(20), [how, losses, &console](RoutineTools& tools){
                return fight_noble(tools, console, how, losses);
            });
        }
        if (call.name == "run_away"){
            return console.run_routine(minutes(4), [](RoutineTools& tools){ return run_away(tools); });
        }
        if (call.name == "start_battle"){
            const std::string pokemon = text_of(input, "pokemon");
            return console.run_routine(minutes(2), [pokemon, &console](RoutineTools& tools){
                return start_battle(tools, console, pokemon);
            });
        }
        if (call.name == "catch_pokemon"){
            const std::string ball = text_of(input, "ball");
            const std::vector<std::string> names = ball_names();
            if (std::find(names.begin(), names.end(), ball) == names.end()){
                return refused("There is no such ball for this tool. Nothing was done.");
            }
            const int64_t most = number_of(input, "max_balls", 5, 1, 20);
            return console.run_routine(minutes(12), [ball, most, &console](RoutineTools& tools){
                return catch_pokemon(tools, console, ball, most);
            });
        }
        if (call.name == "next_text"){
            const int64_t most = number_of(input, "max_texts", 15, 1, 40);
            return console.run_routine(minutes(5), [most, &console](RoutineTools& tools){ return next_text(tools, console, most); });
        }
        if (call.name == "close_menus"){
            return console.run_routine(seconds(90), [](RoutineTools& tools){ return close_menus(tools); });
        }
        if (call.name == "ride"){
            const std::string pokemon = text_of(input, "pokemon");
            const int wanted = ride_index(pokemon);
            if (wanted < 0 && pokemon != "off"){
                return refused("There is no such ride: wyrdeer, ursaluna, basculegion, sneasler, braviary, or off. Nothing was done.");
            }
            return console.run_routine(minutes(2), [wanted](RoutineTools& tools){ return ride(tools, wanted); });
        }
        if (call.name == "go_to_camp"){
            Journey how;
            const std::string then = text_of(input, "then");
            const char* const TIMES[] = {"rest", "morning", "midday", "evening", "midnight"};
            int time = 0;
            for (const char* name : TIMES){
                if (then == name){
                    how.then = AtCamp::REST;
                    how.time = (TimeOfDay)((int)TimeOfDay::NONE + time);
                }
                time++;
            }
            if (then == "village"){
                how.then = AtCamp::VILLAGE;
            }else if (how.then == AtCamp::STAY && !then.empty() && then != "stay"){
                return refused("There is nothing of that name to do at the camp. Nothing was done.");
            }
            const std::string region = text_of(input, "region");
            if (!region.empty()){
                const auto found = std::find(regions().begin(), regions().end(), region);
                if (found == regions().end()){
                    return refused("There is no such region. Nothing was done.");
                }
                how.region = (int)(found - regions().begin());
            }
            return console.run_routine(minutes(9), [how, &console](RoutineTools& tools){ return go_to_camp(tools, console, how); });
        }
        if (call.name == "go_to_marker"){
            const int64_t most = number_of(input, "seconds", 60, 10, 180);
            return console.run_routine(minutes(5), [most](RoutineTools& tools){ return go_to_marker(tools, most); });
        }
        return refused("There is no such tool.");
    }

private:
    static std::vector<std::string> ball_names(){
        std::vector<std::string> names = {"in-hand"};
        names.insert(names.end(), balls().begin(), balls().end());
        return names;
    }
    static const char* const INSTRUCTIONS;
};

const char* const LegendsArceusExpert::INSTRUCTIONS =
    "- Prefer the tools of this game to pressing buttons yourself: fight, run_away, start_battle, catch_pokemon, "
    "next_text, close_menus, ride, go_to_camp, go_to_marker and fight_noble watch the screen, and one call does what "
    "takes you many. They say where they stopped. They can fail: then look, and do it by hand.\n"
    "- In the open: MINUS is the map, UP the menu with the satchel, DOWN the Pokedex. The left stick pressed in "
    "runs, B crouches (to come near unseen), Y rolls out of the way. X changes the hand between items and Pokemon, L "
    "and R pick one, ZL locks on, ZR held aims and throws when let go. The right stick pressed in hides the signs on "
    "the screen, which the program needs: press it again when they are gone. One of your Pokemon thrown at an ore, "
    "or at a tree with something in it, brings what is there.\n"
    "- Wild Pokemon attack the player himself, and he can fall off cliffs: too much of it and everything goes black. "
    "He wakes up at a camp without a part of what the satchel held. Keep away from alphas (large, with red eyes) "
    "until the team is strong.\n"
    "- Catching: throw from behind at one that has not seen the player, sleeps or eats. While it attacks, balls "
    "bounce off: battle it first (start_battle), make it weak, then catch_pokemon. Heavy, Leaden and Gigaton Balls "
    "are good for those that have not noticed the player, Feather, Wing and Jet Balls for flying ones. There is no "
    "Master Ball.\n"
    "- Battles: the list at the right shows who acts next; the same one can act twice in a row. A move that is "
    "mastered also has two styles, for 2 more PP: agile (L) is weaker and gets the next turn sooner, strong (R) hits "
    "harder and acts later. Several wild Pokemon can fight at once: ZL changes the target.\n"
    "- Healing: there are no Pokemon Centers. A rest in the tent of a camp is free (go_to_camp with rest). At a "
    "bench in a camp or the village: Poke Ball = Apricorn + Tumblestone, Potion = Oran Berry + Medicinal Leek, "
    "Revive = Vivichoke + 2 Medicinal Leeks.\n"
    "- The team: Pokemon evolve only when told to, in the menu (UP), where one that is ready has a mark. Moves are "
    "changed there too. At a camp the guard in red beside the professor swaps Pokemon with the pastures; in the "
    "village it is done at the pastures.\n"
    "- The stars of the Galaxy Team open the regions, and Pokemon obey for sure only up to level 10 without a star, "
    "then 20, 30, 40, 50, 65, 80, and 100 with seven. The stars take 500, 1800, 3500, 6000, 8500, 11000 and 15000 "
    "points, from research tasks (catch many kinds, and each several times). Report to Professor Laventon at a camp "
    "(go_to_camp with village talks to him), then see Cyllene in Galaxy Hall.\n"
    "- Rides: PLUS gets on and off, LEFT and RIGHT change. Wyrdeer runs (B dashes, Y jumps), Ursaluna finds buried "
    "things (Y digs), Basculegion swims (in the water it has the place of Wyrdeer), Sneasler climbs (A at a wall), "
    "Braviary glides (A in the air; Y dives).\n"
    "- The way: on the map A sets a mark, and the flag among the marks shows in the world with its distance, for "
    "go_to_marker. X there travels to a camp. In the village the guard at the front gate opens the map of the "
    "regions.\n"
    "- Nobles: frenzied Pokemon in an arena. Throw balms (ZR) until the bar is empty, and roll (Y) at the last "
    "moment. When the game says so, a Pokemon can be sent in; beating the noble with it stuns it, the time for many "
    "balms. After a loss \"Continue battle\" goes on from a checkpoint. fight_noble does all this.\n"
    "- The story goes region by region: Obsidian Fieldlands, Crimson Mirelands (needs 2 stars), Cobalt Coastlands "
    "(3), Coronet Highlands (4), Alabaster Icelands (5). After each noble report to Commander Kamado in Galaxy Hall. "
    "In brackets below: levels.\n"
    "- Fieldlands: catch Bidoof, Starly and Shinx, get the first star, Mai at the bridge (10), an alpha at Deertrack "
    "Heights, Lian (15), Wyrdeer, Irida (17), noble Kleavor (18, Bug and Rock).\n"
    "- Mirelands: Rei or Akari (20), Calaba at the Solaceon Ruins, Ursaluna (its nose leads to Arezu), noble "
    "Lilligant at Brava Arena (30, Grass and Fighting).\n"
    "- Coastlands: Palina at Veilstone Cape, Iscan at Aipom Hill, a Dusclops for him (Deadwood Haunt, at night), "
    "Basculegion, Firespit Island, noble Arcanine (36, Fire and Rock).\n"
    "- Highlands: follow Ingo, Melli (40), Ingo (42) for Sneasler, Melli (44), noble Electrode at Moonview Arena "
    "(46, Electric and Grass).\n"
    "- Icelands: Gaeric, Sabi, Snowpoint Temple (doors: Rock Steel Ice; Ice Rock Steel Rock Ice; Steel Ice Rock Ice "
    "Steel Rock), Braviary, Eternal Ice at Avalugg's Legacy, noble Avalugg (56, Ice and Rock).\n"
    "- Sent away from the village: Lian, Mai, then Volo leads to Cogita. Choose Adaman (Dialga comes first) or Irida "
    "(Palkia first). Three lakes, each with an alpha (58): at Lake Verity answer, at Lake Valor throw at Azelf and "
    "never give up, at Lake Acuity the answer is 60131.\n"
    "- Mount Coronet: Beni (60), Kamado (62), catch Dialga or Palkia (65). Then the other one (65) as with a noble, "
    "but no Pokemon can be sent in; at the end throw the Origin Ball.\n";

}   //  namespace


std::unique_ptr<GameExpert> make_legends_arceus_expert(){
    return std::make_unique<LegendsArceusExpert>();
}


//
//  The same for the program's own story (ClaudePlays_LegendsArceusHands.h).
//

namespace LegendsArceus{
namespace Hands{


Screen wait_for_screen(RoutineTools& tools, std::chrono::milliseconds limit, const std::vector<Screen>& wanted){
    return wait_for(tools, limit, wanted.empty() ? known_screens() : wanted);
}
Screen current_screen(RoutineTools& tools){
    return screen_now(tools);
}
Screen act_until(
    RoutineTools& tools, const std::vector<Screen>& wanted,
    const std::function<void(ProControllerContext& context)>& action,
    VisualInferenceCallback* beside
){
    ScreenWatcher watcher(wanted);
    std::vector<PeriodicInferenceCallback> watching = {{watcher}};
    if (beside != nullptr){
        watching.emplace_back(*beside);
    }
    const int ret = run_until<ProControllerContext>(
        tools.stream, tools.context,
        [&](ProControllerContext& context){ action(context); },
        watching
    );
    return ret == 0 ? watcher.seen() : Screen::OTHER;
}
std::string dialog(RoutineTools& tools, PlayConsole& console){
    return read_dialog(tools, console);
}
bool question_came(RoutineTools& tools){
    return answers_came(tools);
}
std::vector<std::string> answers(RoutineTools& tools, PlayConsole& console){
    return read_answers(tools, console);
}
BattleEnd battle(RoutineTools& tools, const std::function<size_t()>& choose, WallClock deadline){
    Fight how;
    how.choose = choose;
    const BattleReport report = ClaudePlays::battle(tools, how, deadline, seconds(60));
    BattleEnd ret;
    ret.screen = report.end;
    ret.turns = report.turns;
    ret.fainted = report.fainted;
    ret.in_time = report.in_time;
    ret.no_move = report.no_move;
    return ret;
}
PlayResult run_away(RoutineTools& tools){
    return ClaudePlays::run_away(tools);
}
PlayResult start_battle(RoutineTools& tools, PlayConsole& console, const std::string& pokemon){
    return ClaudePlays::start_battle(tools, console, pokemon);
}
PlayResult catch_pokemon(RoutineTools& tools, PlayConsole& console, const std::string& ball, int64_t most){
    return ClaudePlays::catch_pokemon(tools, console, ball, most);
}
std::string locked_on(RoutineTools& tools, PlayConsole& console){
    std::string who = lock_on(tools, console);
    tools.context.wait_for_all_requests();
    return who;
}
std::string in_hand(RoutineTools& tools, PlayConsole& console, bool& item){
    const Hand hand = hand_of(tools, console);
    item = hand.item;
    return hand.name;
}
bool take_in_hand(RoutineTools& tools, PlayConsole& console, bool item, const std::string& wanted){
    return take(tools, console, item, wanted).empty();
}
PlayResult ride(RoutineTools& tools, const std::string& pokemon){
    return ClaudePlays::ride(tools, ride_index(pokemon));
}
PlayResult first_camp(RoutineTools& tools, PlayConsole& console, int region, Then then, TimeOfDay time){
    Journey how;
    how.region = region;
    how.then = then == Then::REST ? AtCamp::REST : then == Then::VILLAGE ? AtCamp::VILLAGE : AtCamp::STAY;
    how.time = time;
    return go_to_camp(tools, console, how);
}
PlayResult fight_noble(RoutineTools& tools, PlayConsole& console, const std::function<size_t()>& choose, int64_t losses){
    Fight how;
    how.choose = choose;
    return ClaudePlays::fight_noble(tools, console, how, losses);
}


}
}


}
}
}

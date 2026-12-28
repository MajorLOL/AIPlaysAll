/*  AIPlaysAll AI Plays: what the program does for the AI in Legends: Z-A
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <iterator>
#include <numbers>
#include <utility>
#include <variant>
#include <QJsonArray>
#include <QJsonObject>
#include "Common/Cpp/Color.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/Async/InterruptableCommands.h"
#include "CommonTools/OCR/OCR_TextMatcher.h"
#include "CommonTools/ScreenEvents/ScreenEvents.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_Superscalar.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/Inference/NintendoSwitch_HomeMenuDetector.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "Pokemon/Inference/Pokemon_PokeballNameReader.h"
#include "VideoGames/PokemonLZA/Inference/Battles/PokemonLZA_BattleHudDetectors.h"
#include "VideoGames/PokemonLZA/Inference/Map/PokemonLZA_MinimapReader.h"
#include "VideoGames/PokemonLZA/Inference/Map/PokemonLZA_MissionMarkerReader.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_AlertEyeDetector.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_AutosaveDetector.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_ControlsHintDetector.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_DialogChoiceBox.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_MissionCompleteDetector.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_PartyBarDetector.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_StoryDialogDetector.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_TutorialCardDetector.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/Actions/PokemonLZA_AutoStoryWalks.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStoryScreenEvents.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStoryScreenPredicates.h"
#include "VideoGames/PokemonLZA/Programs/PokemonLZA_BasicNavigation.h"
#include "VideoGames/PokemonLZA/Programs/PokemonLZA_FastTravelNavigation.h"
#include "VideoGames/PokemonLZA/Resources/PokemonLZA_Locations.h"
#include "ClaudePlays_AnyGame.h"
#include "ClaudePlays_GameRules.h"
#include "ClaudePlays_RoutineHelp.h"
#include "ClaudePlays_LegendsZA.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


namespace{

using namespace NintendoSwitch;
using namespace NintendoSwitch::PokemonLZA;
using namespace RoutineHelp;
using Pokemon::PokeballNameReader;
using Pokemon::StoryFailure;
using Pokemon::StoryPace;
using std::chrono::seconds;
using std::chrono::minutes;

}


namespace LegendsZA{


bool asks_nothing(const ImageViewRGB32& frame){
    const ScreenEvents events = PlzaScreenObserver().read(frame);
    if (events.has(ScreenEvent::FADE_BLACK) || events.has(ScreenEvent::FADE_WHITE) ||
        events.has(ScreenEvent::CHOICE_BOX) || read_dialog_choice_rows(frame)
    ){
        return false;
    }
    const bool arrow = AdvanceArrowDetector().detect(frame);
    if (events.has(ScreenEvent::DIALOG_BOX)){
        //  Without the arrow the text is still being written, and the answers
        //  may open on top of it.
        return arrow;
    }
    //  (A card of the tutorial, about saving for instance: only A turns its pages.)
    return arrow ||
        events.has(ScreenEvent::BATTLE_STARTED) || events.has(ScreenEvent::PLAYER_CAN_MOVE) ||
        tutorial_card_shows(frame);
}


int move_index(const std::string& name){
    constexpr const char* PLACES[] = {"top", "left", "right", "bottom"};
    for (int index = 0; index < 4; index++){
        if (name == PLACES[index]){
            return index;
        }
    }
    return -1;
}

int pick_move(const MoveSymbols& symbols, const std::vector<int>& allowed, int last){
    int best = -1;
    for (int turn = 1; turn <= 4; turn++){
        const int index = (std::max(last, -1) + turn) % 4;
        const bool may = allowed.empty() || std::find(allowed.begin(), allowed.end(), index) != allowed.end();
        if (!may || symbols[(size_t)index] == MoveEffectivenessSymbol::None){
            continue;
        }
        if (best < 0 || symbols[(size_t)best] < symbols[(size_t)index]){
            best = index;
        }
    }
    for (int turn = 1; turn <= 4 && best < 0; turn++){
        const int index = (std::max(last, -1) + turn) % 4;
        if (std::find(allowed.begin(), allowed.end(), index) != allowed.end()){
            best = index;
        }
    }
    return best;
}


const std::vector<std::string>& balls(){
    static const std::vector<std::string> BALLS = {
        "poke-ball", "great-ball", "ultra-ball", "premier-ball", "quick-ball", "timer-ball", "dusk-ball",
        "net-ball", "nest-ball", "dive-ball", "repeat-ball", "heal-ball", "luxury-ball", "level-ball",
        "lure-ball", "moon-ball", "friend-ball", "love-ball", "heavy-ball", "fast-ball", "dream-ball",
        "safari-ball", "sport-ball", "beast-ball",
    };
    return BALLS;
}

namespace{

//  A line without the number of balls that may stand beside the name ("Ultra Ball x 12").
std::string without_count(const std::string& line){
    std::string words;
    std::string word;
    for (const char c : line + ' '){
        if (c != ' ' && c != '\r'){
            word += c;
            continue;
        }
        const bool count =
            word == "x" || word == "X" || word.compare(0, 2, "\xC3\x97") == 0 ||
            word.find_first_not_of("xX0123456789.,:/") == std::string::npos;
        if (!count){
            words += (words.empty() ? "" : " ") + word;
        }
        word.clear();
    }
    return words;
}

}

//  A whole line has to be the name, give or take a letter: of a longer text
//  "Pokemon" alone was taken for a Poke Ball, with the Master Ball in the hand.
std::string ball_in_text(const std::string& text, Language language){
    const char* const MASTER = "master-ball";
    std::string lower;
    for (const char c : text){
        lower += c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
    }
    if (lower.find("master") != std::string::npos){
        return MASTER;
    }
    const PokeballNameReader& reader = PokeballNameReader::instance();
    if (!reader.languages()[language]){
        return "";
    }
    const auto matches = [&reader, language](const std::string& words, double max_log10p){
        OCR::StringMatchResult result = reader.match_substring(language, words, PokeballNameReader::MAX_LOG10P_SPREAD);
        result.clear_beyond_log10p(max_log10p);
        return result.results;
    };
    size_t at = 0;
    std::vector<std::string> lines;
    while (at <= text.size()){
        const size_t end = std::min(text.find('\n', at), text.size());
        const std::string line = without_count(text.substr(at, end - at));
        if (!line.empty()){
            lines.push_back(line);
        }
        at = end + 1;
    }
    for (const std::string& line : lines){
        //  Anywhere in a line, also with two letters wrong (-4.1; "Explore both rooftops and waterways" is -1.5).
        for (const auto& match : matches(line, -3.0)){
            if (match.second.token == MASTER){
                return MASTER;
            }
        }
    }

    std::string exact;
    std::string close;
    size_t exact_ones = 0;
    size_t close_ones = 0;
    const auto add = [](std::string& ball, size_t& ones, const std::string& token){
        ones += ones == 0 || token != ball;
        ball = token;
    };
    for (const std::string& line : lines){
        for (const auto& match : matches(line, PokeballNameReader::MAX_LOG10P)){
            const std::u32string& name = match.second.target;
            const size_t off = OCR::levenshtein_distance(match.second.normalized_text, name);
            if (off == 0){
                add(exact, exact_ones, match.second.token);
            }else if (off <= name.size() / 8){
                add(close, close_ones, match.second.token);
            }
        }
    }
    if (exact_ones > 0){
        return exact_ones == 1 ? exact : "";
    }
    return close_ones == 1 ? close : "";
}


std::vector<std::string> places(){
    std::vector<std::string> list;
    for (const LocationItem& item : LOCATION_ENUM_MAPPINGS()){
        if (item.location != Location::HYPERSPACE_ENTRY_POINT && item.location != Location::WILD_ZONE_20_WITH_DISTORTION){
            list.push_back(item.slug);
        }
    }
    return list;
}


}   //  namespace LegendsZA


namespace{

using namespace LegendsZA;


constexpr Milliseconds POLL = 200ms;
constexpr Milliseconds PRESS_HOLD = 160ms;
constexpr Milliseconds PRESS_RELEASE = 440ms;

const char* const HOME_SHOWS =
    "The console's own HOME menu seems to be on the screen, not the game. Nothing was pressed there.";


//
//  What is on the screen.
//

enum class Screen{
    HOME,
    FADE,
    QUESTION,
    CARD,
    TEXT,
    BATTLE,
    FREE,
    OTHER,
};

Screen screen_of(const Hands& hands, const ScreenObservation& look){
    if (look.events.has(ScreenEvent::SWITCH_HOME_MENU)){
        return Screen::HOME;
    }
    if (FADE_SHOWS.matches(look)){
        return Screen::FADE;
    }
    if (look.events.has(ScreenEvent::CHOICE_BOX)){
        return Screen::QUESTION;
    }
    if (CARD_SHOWS.matches(look)){
        return Screen::CARD;
    }
    if (TEXT_SHOWS.matches(look)){
        return Screen::TEXT;
    }
    if (look.events.has(ScreenEvent::BATTLE_STARTED)){
        return Screen::BATTLE;
    }
    if (CONTROL_SHOWS.matches(look) || (hands.minimap && hands.minimap(look))){
        return Screen::FREE;
    }
    return Screen::OTHER;
}

struct Settled{
    Screen screen = Screen::OTHER;
    ScreenObservation look;
};

//  Looks until it is clear what shows: a text that is written out, answers that
//  are open, a player who has been free for a moment (the team's bar also shows
//  between two lines). A fade, a film and unknown screens last to the limit.
Settled settle(Hands& hands, Milliseconds limit){
    std::optional<WallClock> start;
    std::optional<WallClock> since;
    Settled now;
    size_t looks = 0;
    while (true){
        hands.game.scope().throw_if_cancelled();
        now.look = hands.game.observe();
        const Screen screen = screen_of(hands, now.look);
        const WallClock when = now.look.when;
        start = start.value_or(when);
        if (!since || screen != now.screen){
            now.screen = screen;
            since = when;
            looks = 0;
        }
        looks++;
        bool sure = false;
        switch (screen){
        case Screen::HOME:
            sure = true;
            break;
        case Screen::QUESTION:
            sure = looks >= 2 && (now.look.readings.contains(CHOICE_ROWS_READING) || when - *since >= 1500ms);
            break;
        case Screen::CARD:
        case Screen::BATTLE:
            sure = looks >= 2;
            break;
        case Screen::TEXT:
            sure = looks >= 2 && (now.look.readings.contains(ADVANCE_ARROW_READING) || when - *since >= 2500ms);
            break;
        case Screen::FREE:
            sure = when - *since >= 800ms;
            break;
        case Screen::FADE:
        case Screen::OTHER:
            break;
        }
        if (sure || when - *start >= limit){
            return now;
        }
        hands.game.wait(POLL);
    }
}

//  For the end of a tool: what shows, and what to do with it.
std::string what_now(Hands& hands, Screen screen){
    switch (screen){
    case Screen::HOME:
        return HOME_SHOWS;
    case Screen::QUESTION:
        return
            "Now a question, which was not answered: \"" + (hands.question ? hands.question() : std::string()) +
            "\". Answer it with UP, DOWN and A (B declines).";
    case Screen::CARD:
        return "Now a card, that explains something or says that a mission is complete: A turns its pages and closes it.";
    case Screen::TEXT:
        return "Somebody speaks now: next_text.";
    case Screen::BATTLE:
        return "Now a battle, and it does not wait: fight, or catch_pokemon for a wild Pokemon that you want.";
    case Screen::FREE:
        return "The player can walk.";
    case Screen::FADE:
    case Screen::OTHER:
        break;
    }
    return
        "The screen shows a film, a menu or something else that the program does not know: look. (A film: wait, or hold "
        "PLUS for 2 seconds to skip it.)";
}

bool walks_or_fights(Screen screen){
    return screen == Screen::FREE || screen == Screen::BATTLE;
}


//
//  Texts and menus.
//

//  Reads on, and says yes to the first "yeses" questions (their first row, where
//  no rule is against it), no to the others.
struct Talk{
    std::vector<std::string> texts;
    size_t answered = 0;
    std::string not_answered;       //  Why the first question got no yes.
    Screen end = Screen::OTHER;
};

//  The first row, as far as the rows can be read. (A menu opens on it.)
bool to_first_row(Hands& hands){
    for (size_t c = 0; c < 6; c++){
        const ScreenObservation look = hands.game.observe();
        if (!look.events.has(ScreenEvent::CHOICE_BOX)){
            return false;
        }
        const auto row = look.readings.find(CHOICE_SELECTED_READING);
        if (row == look.readings.end() || row->second == 0){
            return true;
        }
        hands.game.press(BUTTON_UP, PRESS_HOLD, 240ms);
    }
    return false;
}

Talk talk_through(Hands& hands, size_t yeses, Milliseconds limit){
    Talk talk;
    const WallClock start = hands.game.observe().when;
    while (true){
        const Settled now = settle(hands, seconds(5));
        talk.end = now.screen;
        if (walks_or_fights(now.screen) || now.screen == Screen::HOME || now.look.when - start >= limit){
            return talk;
        }
        switch (now.screen){
        case Screen::QUESTION:{
            const std::string question = hands.question();
            talk.texts.push_back(question);
            const std::string why = hands.why_not(question);
            if (talk.answered < yeses && why.empty() && to_first_row(hands)){
                talk.answered++;
                hands.game.press(BUTTON_A, PRESS_HOLD, PRESS_RELEASE);
                break;
            }
            if (talk.answered == 0 && talk.not_answered.empty()){
                talk.not_answered = why.empty() ? "its answers cannot be read" : why;
            }
            hands.game.press(BUTTON_B, PRESS_HOLD, PRESS_RELEASE);
            break;
        }
        case Screen::TEXT:{
            const std::string text = hands.speech();
            if (talk.texts.empty() || talk.texts.back() != text){
                talk.texts.push_back(text);
            }
            hands.game.press(BUTTON_B, PRESS_HOLD, PRESS_RELEASE);
            break;
        }
        case Screen::CARD:
            hands.game.press(BUTTON_A, PRESS_HOLD, PRESS_RELEASE);
            break;
        case Screen::OTHER:
            hands.game.press(BUTTON_B, PRESS_HOLD, PRESS_RELEASE);
            break;
        default:
            break;
        }
    }
}

}


namespace LegendsZA{


PlayResult next_text(Hands& hands, int64_t most){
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
        const Settled now = settle(hands, seconds(12));
        switch (now.screen){
        case Screen::HOME:
            return refused(HOME_SHOWS);
        case Screen::TEXT:
            break;
        case Screen::FREE:
            return stopped("Nobody speaks any more: the player can walk.");
        case Screen::QUESTION:
        case Screen::CARD:
        case Screen::BATTLE:
            return stopped(what_now(hands, now.screen));
        case Screen::FADE:
        case Screen::OTHER:
            return stopped("No text came for 12 seconds. " + what_now(hands, now.screen));
        }

        const std::string text = hands.speech();
        if (!texts.empty() && text == texts.back()){
            //  The press did not come through, or it takes a moment.
            same++;
            if (same >= 6){
                return stopped("This text stays, whatever is pressed. Look at the screen.");
            }
        }else{
            if ((int64_t)texts.size() >= most){
                return stopped("The next text is on the screen now, not yet gone past: \"" + text + "\".");
            }
            same = 0;
            texts.push_back(text);
        }
        //  (B goes on like A does. When a question comes up in that moment, it
        //  says no. A only for a text that B does not move.)
        hands.game.press(same >= 3 ? BUTTON_A : BUTTON_B, PRESS_HOLD, PRESS_RELEASE);
    }
}


PlayResult close_menus(Hands& hands){
    std::optional<WallClock> start;
    std::optional<WallClock> free_since;
    size_t battle = 0;
    while (true){
        hands.game.scope().throw_if_cancelled();
        const ScreenObservation look = hands.game.observe();
        start = start.value_or(look.when);
        const Screen screen = screen_of(hands, look);
        if (screen != Screen::FREE){
            free_since.reset();
        }
        battle = screen == Screen::BATTLE ? battle + 1 : 0;
        if (screen == Screen::HOME){
            return refused(HOME_SHOWS);
        }
        if (battle >= 2){
            return refused(what_now(hands, Screen::BATTLE));
        }
        if (screen == Screen::FREE){
            free_since = free_since.value_or(look.when);
            if (look.when - *free_since >= 800ms){
                return says("Back in the city: the player can walk.");
            }
        }
        if (look.when - *start >= seconds(60)){
            //  (In a few halls nothing on the screen tells that the player is free.)
            return refused("After a minute of pressing B there still is no sign that the player can walk. Look at the screen.");
        }
        switch (screen){
        case Screen::CARD:
            //  Only A turns the pages of a card.
            hands.game.press(BUTTON_A, PRESS_HOLD, PRESS_RELEASE);
            break;
        case Screen::QUESTION:
        case Screen::TEXT:
        case Screen::OTHER:
            hands.game.press(BUTTON_B, PRESS_HOLD, PRESS_RELEASE);
            break;
        default:
            hands.game.wait(POLL);
            break;
        }
    }
}


//
//  Battles.
//

namespace{

//  No sign of the battle for this long: it is over. The signs go away for a few
//  seconds when the camera swings, and for longer in a film.
constexpr Milliseconds BATTLE_OVER = 4s;
constexpr Milliseconds BATTLE_OVER_IN_A_FILM = 12s;
//  A tool may take 15 minutes (LegendsZAExpert::run()).
constexpr Milliseconds BATTLE_LIMIT = 13min;

//  Round the foe while the moves cool down, as the pilot of Follow the Story
//  does: standing still is hit by everything.
void step_aside(Hands& hands, size_t attacks){
    constexpr double STEPS_ASIDE[] = {80, 80, 280, 280, 100, 0, 260, 180};
    hands.game.stick(STEPS_ASIDE[attacks % std::size(STEPS_ASIDE)], 700ms, 60ms, StoryPace::RUN);
}

//  What to do after an attack that found nothing to lock on to.
struct Misses{
    size_t in_a_row = 0;
    size_t sent_out = 0;

    void another(Hands& hands){
        in_a_row++;
        if (in_a_row % 3 == 0){
            //  Nobody is out, or they fainted: the next one.
            if (sent_out % 2 == 1){
                hands.game.press(BUTTON_RIGHT, PRESS_HOLD, 240ms);
            }
            sent_out++;
            hands.game.press(BUTTON_UP, PRESS_HOLD, 600ms);
        }else if (in_a_row % 3 == 2){
            //  Nearer, and another way: the foe may be behind something.
            hands.game.stick(in_a_row % 2 == 0 ? 40 : 320, 900ms, 60ms, StoryPace::RUN);
        }
    }
};

std::string percent(double part){
    return std::to_string((int)std::lround(part * 100)) + "%";
}
std::string counted(size_t number, const char* one, const char* many){
    return std::to_string(number) + " " + (number == 1 ? one : many);
}

const char* const NO_FOE =
    "There is nothing to lock on to here, and no battle. Nothing was hit. Stand near the Pokemon or the trainer, with the "
    "camera on it, and your own Pokemon out (UP).";

}

PlayResult fight(Hands& hands, const FightPlan& plan){
    std::optional<WallClock> start;
    std::optional<WallClock> last_sign;
    std::optional<double> hp;
    Misses misses;
    size_t attacks = 0;
    bool battle = false;
    bool fade = false;
    Settled end;
    //  Before the battle counts as over: its signs may be back by now.
    const auto goes_on = [&]{
        end = settle(hands, seconds(8));
        if (end.screen != Screen::BATTLE){
            return false;
        }
        last_sign = end.look.when;
        return true;
    };
    while (true){
        hands.game.scope().throw_if_cancelled();
        const ScreenObservation look = hands.game.observe();
        start = start.value_or(look.when);
        last_sign = last_sign.value_or(look.when);
        const Screen screen = screen_of(hands, look);
        const bool began = battle || attacks > 0;
        if (screen == Screen::HOME){
            return refused(HOME_SHOWS);
        }
        if (hands.lead_hp){
            if (const std::optional<double> read = hands.lead_hp(look)){
                hp = read;
            }
        }
        //  A lost battle ends in black. White is a flash of the battle: a film of it.
        const bool flash = began && look.events.has(ScreenEvent::FADE_WHITE);
        if (!flash && (
            screen == Screen::FADE || screen == Screen::QUESTION || screen == Screen::TEXT || screen == Screen::CARD
        )){
            if (!began){
                const Settled now = settle(hands, seconds(5));
                if (walks_or_fights(now.screen)){
                    continue;
                }
                return refused("There is no battle to fight. " + what_now(hands, now.screen));
            }
            fade = look.events.has(ScreenEvent::FADE_BLACK);
            if (!fade && goes_on()){
                continue;   //  A line that went away by itself.
            }
            break;
        }
        const Milliseconds without = std::chrono::duration_cast<Milliseconds>(look.when - *last_sign);
        if (screen == Screen::BATTLE){
            battle = true;
            last_sign = look.when;
        }else if (screen == Screen::OTHER || flash){
            //  A film of the battle.
            if (without >= BATTLE_OVER_IN_A_FILM){
                if (!began){
                    //  A menu, the map: there was none.
                    return refused("There is no battle to fight. " + what_now(hands, screen));
                }
                if (goes_on()){
                    continue;
                }
                break;
            }
            hands.game.wait(POLL);
            continue;
        }else if (battle && without >= BATTLE_OVER){
            if (goes_on()){
                continue;
            }
            break;
        }else if (battle && without >= 1200ms){
            //  It may be over: an attack now would only wake up the next wild Pokemon.
            step_aside(hands, attacks);
            continue;
        }
        if (look.when - *start >= BATTLE_LIMIT){
            return says(
                "The battle still goes on after " + counted(attacks, "attack", "attacks") + ". Look, and call fight again."
            );
        }

        if (hands.attack(plan)){
            attacks++;
            misses.in_a_row = 0;
            if (!battle){
                //  Not every battle shows its signs: the foe itself is one.
                last_sign = look.when;
            }
            if (plan.mega && attacks % 3 == 0){
                //  Nothing happens when it is not ready.
                hands.game.press(BUTTON_RCLICK, 80ms, 200ms);
            }
            step_aside(hands, attacks);
            continue;
        }
        misses.another(hands);
        if (!battle && misses.in_a_row >= 5){
            if (attacks == 0){
                return refused(NO_FOE);
            }
            if (goes_on()){
                battle = true;
                continue;
            }
            break;
        }
        if (misses.in_a_row >= 15){
            return says(
                "The battle goes on, but there is nothing to lock on to any more (15 times in a row; " +
                counted(attacks, "attack", "attacks") + " before that). The foe may be far away or behind something, or "
                "your whole team fainted. Look, walk nearer and call fight again."
            );
        }
    }

    if (fade){
        end = settle(hands, seconds(8));
    }
    //  About a tenth of the bar.
    constexpr double NEAR_EMPTY = 0.1;
    std::string text = "The battle is over after " + counted(attacks, "attack", "attacks") + ".";
    if (hp){
        text += fade && *hp <= NEAR_EMPTY
            ? " It looks lost: the screen went black with the bar of your Pokemon almost empty."
            : " The bar of your Pokemon in front: about " + percent(*hp) + ".";
    }
    if (misses.sent_out > 0){
        text += " Another Pokemon was sent out " + counted(misses.sent_out, "time", "times") + ".";
    }
    return says(text + " " + what_now(hands, end.screen));
}


PlayResult catch_pokemon(Hands& hands, const CatchPlan& plan){
    const Settled first = settle(hands, seconds(5));
    if (!walks_or_fights(first.screen)){
        return refused("There is no wild Pokemon to throw a ball at. " + what_now(hands, first.screen));
    }
    const std::optional<int> team = hands.team ? hands.team(first.look) : std::nullopt;
    std::string messages;
    int64_t thrown = 0;
    size_t attacks = 0;
    const auto so_far = [&]{
        return
            std::string("Balls thrown: ") + std::to_string(thrown) + ", attacks before them: " + std::to_string(attacks) + "." +
            (messages.empty() ? std::string() : " Read on the screen after the last ball: \"" + messages + "\".");
    };

    while (thrown < plan.balls){
        size_t hits = 0;
        Misses misses;
        while (plan.weaken && hits < 25){
            const ScreenObservation look = hands.game.observe();
            const Screen screen = screen_of(hands, look);
            if (screen != Screen::BATTLE && screen != Screen::FREE && screen != Screen::OTHER){
                const Settled now = settle(hands, seconds(8));
                if (!walks_or_fights(now.screen)){
                    return says("Stopped in the middle of the battle. " + so_far() + " " + what_now(hands, now.screen));
                }
                continue;
            }
            if (hands.attack(plan.fight)){
                hits++;
                attacks++;
                misses.in_a_row = 0;
                step_aside(hands, hits);
                continue;
            }
            if (hits > 0){
                //  Down: it stays for a few seconds, and is easy to catch then.
                break;
            }
            misses.another(hands);
            if (misses.in_a_row >= 5){
                if (thrown == 0){
                    return refused(NO_FOE);
                }
                return says(
                    "There is nothing to lock on to any more: the wild Pokemon is caught, or it got away. " + so_far() +
                    " See the team or the Boxes (X)."
                );
            }
        }

        switch (hands.throw_ball(plan.ball)){
        case BallThrow::THROWN:
            break;
        case BallThrow::NOT_READ:
            return refused(
                "No ball was thrown now: the program could not read which one is in the hand, and it might be the Master Ball. "
                "Turn the camera to a plainer background and try once more; else tell the user. " + so_far()
            );
        case BallThrow::MASTER_BALL:
            return refused("No ball was thrown now: only the Master Ball came up, and that one is not to be used. " + so_far());
        case BallThrow::NOT_THERE:
            return refused("No ball was thrown now: this ball is not among those in the bag. Name another. " + so_far());
        }
        thrown++;

        //  It shakes for some seconds; the team's bar grows after about 6.
        bool battle = false;
        messages.clear();
        for (size_t c = 0; c < 9; c++){
            hands.game.wait(1000ms);
            const ScreenObservation look = hands.game.observe();
            const Screen screen = screen_of(hands, look);
            battle = screen == Screen::BATTLE;
            if (screen == Screen::TEXT || screen == Screen::CARD || screen == Screen::QUESTION){
                return says("After the ball a text came up. " + so_far() + " " + what_now(hands, screen));
            }
            const std::optional<int> now = hands.team ? hands.team(look) : std::nullopt;
            if (team && now && *now > *team){
                return says("Caught: the team has one Pokemon more. " + so_far());
            }
            if ((c == 2 || c == 5) && hands.messages){
                const std::string read = hands.messages();
                if (!read.empty()){
                    messages += (messages.empty() ? "" : " / ") + read;
                }
            }
        }
        if (!battle && !plan.weaken){
            return says(
                "The ball was thrown, and there is no battle: the wild Pokemon is caught, got away or did not notice. " + so_far() +
                " Look."
            );
        }
    }
    return says(so_far() + " Look whether the wild Pokemon is still there; the Boxes (X) show what was caught.");
}


//
//  Through the city.
//

namespace{

const char* const HOW_TO_GUIDE =
    "The minimap shows no mission to go to. Open the map (PLUS), then the mission list (X), A on the main mission and A on "
    "\"Turn On Guidance\", and B back to the city. When the story waits for points of the Z-A Royale there is none: win "
    "battles at night (find_battle).";

std::string advice(const StoryFailure& failure){
    if (failure.code == "no_way_to_mission"){
        return
            " There is no open way to it on the minimap: it may be on a roof or behind something. Look for a ladder, a "
            "Holovator or a door near it, or start from another side.";
    }
    if (failure.code == "nothing_at_mission"){
        return " The player stands at its place, but there is nothing to talk to: it may be higher up, or need the night or the day.";
    }
    if (failure.code == "lost_inside"){
        return " Inside a building there is no minimap: look for the door or the person yourself.";
    }
    return " Look at the screen.";
}

//  Walks on through gates and doors until something needs the AI. "step" does
//  one walk; an answer of it ends the tool.
PlayResult walk_on(Hands& hands, Milliseconds limit, const std::function<std::optional<PlayResult>()>& step){
    std::optional<WallClock> start;
    bool walked = false;
    while (true){
        const Settled now = settle(hands, seconds(12));
        start = start.value_or(now.look.when);
        if (now.screen != Screen::FREE){
            const std::string text = what_now(hands, now.screen);
            return walked && now.screen != Screen::HOME ? says("Stopped on the way. " + text) : refused("Nothing was walked. " + text);
        }
        if (walked && now.look.when - *start >= limit){
            return says("The time is over, and the player can walk. Call this again to go on.");
        }
        walked = true;
        if (std::optional<PlayResult> end = step()){
            return std::move(*end);
        }
    }
}

}

PlayResult go_to_mission(Hands& hands, Milliseconds limit){
    MissionWalk outside(hands.minimap);
    RoomWalk inside(hands.minimap, hands.marker);
    size_t talks = 0;
    const auto failed = [](const StoryFailure& failure){
        return refused("The walk to the mission stopped: " + failure.detail + "." + advice(failure));
    };
    return walk_on(hands, limit, [&]() -> std::optional<PlayResult>{
        bool in_a_room = false;
        WalkOutcome outcome = outside.walk(hands.game);
        if (outside.saw_map()){
            inside.start_over();
        }
        if (std::holds_alternative<WalkEnd>(outcome) && std::get<WalkEnd>(outcome) == WalkEnd::NO_MAP){
            in_a_room = true;
            outcome = inside.walk(hands.game);
        }else if (std::holds_alternative<WalkEnd>(outcome) && std::get<WalkEnd>(outcome) == WalkEnd::NO_MARKER){
            return refused(HOW_TO_GUIDE);
        }
        if (const StoryFailure* failure = std::get_if<StoryFailure>(&outcome)){
            return failed(*failure);
        }
        //  (Inside, that is a door or a person anywhere, not at the mission. RoomWalk gives up by itself.)
        if (!in_a_room && std::get<WalkEnd>(outcome) == WalkEnd::TALKED && ++talks >= 4){
            return says("At the mission, and A was pressed there 4 times, but the player can still walk. Look at the screen.");
        }
        return std::nullopt;
    });
}

PlayResult find_battle(Hands& hands, Milliseconds limit){
    MissionWalk walk(hands.minimap);
    std::optional<WallClock> start;
    return walk_on(hands, limit, [&]() -> std::optional<PlayResult>{
        std::optional<MinimapView> view;
        WallClock now;
        for (size_t c = 0; c < 5 && !view; c++){
            const ScreenObservation look = hands.game.observe();
            now = look.when;
            start = start.value_or(now);
            view = hands.minimap(look);
            if (!view){
                hands.game.wait(POLL);
            }
        }
        if (!view){
            return refused("There is no minimap here: go outside first.");
        }
        if (!view->night){
            return refused(
                "It is day: the Battle Zones of the Z-A Royale are only there at night. A day takes 16 minutes, a night 8; "
                "rest_on_bench makes it night at once."
            );
        }
        //  Only the time that is left: each gate of the zone ends a walk, and this starts another.
        const Milliseconds left = limit - std::chrono::duration_cast<Milliseconds>(now - *start);
        const WalkOutcome outcome = walk.roam(hands.game, MinimapGround::BATTLE, std::max(left, Milliseconds(1000)));
        if (const StoryFailure* failure = std::get_if<StoryFailure>(&outcome)){
            return refused("The walk stopped: " + failure->detail + "." + advice(*failure));
        }
        switch (std::get<WalkEnd>(outcome)){
        case WalkEnd::NOWHERE:
            return refused(
                "There is no Battle Zone (red on the map) in reach of the minimap: fast_travel to battle-zone-1, battle-zone-2 or "
                "battle-zone-3, or walk nearer."
            );
        case WalkEnd::TIME_OVER:
            return says("The time is over: no trainer came. The player is in or near the Battle Zone.");
        default:
            return std::nullopt;
        }
    });
}


//
//  Healing and resting.
//

namespace{

const char* const TO_THE_NURSE =
    "If that was not the nurse: walk up to her yourself, until \"A Talk\" shows, and call this again with \"fly\":false. ";

}

PlayResult heal_at_counter(Hands& hands){
    //  The flight ends in front of the counter: around it, for its prompt.
    constexpr double AROUND[] = {0, 0, 90, 180, 180, 270, 270, 0, 0, 0, 90, 90, 90, 180, 180, 180, 180};
    const Settled first = settle(hands, seconds(12));
    if (first.screen != Screen::FREE){
        return refused("The nurse was not asked. " + what_now(hands, first.screen));
    }
    for (const double degrees : AROUND){
        const ScreenObservation look = hands.game.observe();
        const Screen screen = screen_of(hands, look);
        if (screen == Screen::FREE && look.events.has(ScreenEvent::INTERACT_PROMPT)){
            press_through_prompt(hands.game);
            const Talk talk = talk_through(hands, 1, seconds(90));
            const std::string texts = talk.texts.empty() ? std::string() : " What was said:" + numbered(talk.texts) + "\n";
            if (!talk.not_answered.empty()){
                return refused(
                    "Somebody was asked, but the question got no yes: " + talk.not_answered + "." + texts + " " + TO_THE_NURSE +
                    what_now(hands, talk.end)
                );
            }
            const std::optional<double> hp = hands.lead_hp ? hands.lead_hp(hands.game.observe()) : std::nullopt;
            if (hp && *hp < 0.5){
                return refused(
                    "Somebody was asked, but the Pokemon in front is still hurt." + texts + " " + TO_THE_NURSE +
                    what_now(hands, talk.end)
                );
            }
            return says(
                (talk.answered > 0 ? "The nurse was asked, and got a yes." : "Somebody was spoken to, but asked nothing.") +
                (hp ? " The bar of the Pokemon in front: about " + percent(*hp) + "." : std::string()) + texts + " " +
                (talk.answered > 0 ? "" : TO_THE_NURSE) + what_now(hands, talk.end)
            );
        }
        if (screen != Screen::FREE && screen != Screen::OTHER){
            return refused("The nurse was not asked. " + what_now(hands, settle(hands, seconds(8)).screen));
        }
        hands.game.stick(degrees, 600ms, 200ms, StoryPace::WALK);
    }
    return refused(
        "No nurse was found at the place where the flight ends. Walk to the counter yourself, until \"A Talk\" shows, and "
        "call this again with \"fly\":false."
    );
}


PlayResult rest_on_bench(Hands& hands){
    const Settled first = settle(hands, seconds(8));
    const std::optional<MinimapView> before = hands.minimap(first.look);
    if (first.screen != Screen::FREE || !first.look.events.has(ScreenEvent::INTERACT_PROMPT)){
        return refused(
            first.screen == Screen::FREE
                ? "There is no A prompt here. Walk up to a bench (some stand beside a Pokemon Center) until its prompt shows."
                : "Nobody can rest now. " + what_now(hands, first.screen)
        );
    }
    press_through_prompt(hands.game);
    //  "Kill some time here", and then whether to wait until it is night.
    const Talk talk = talk_through(hands, 2, seconds(100));
    const std::string texts = talk.texts.empty() ? std::string() : " What was said:" + numbered(talk.texts) + "\n";
    if (!talk.not_answered.empty()){
        return refused("The question got no yes: " + talk.not_answered + "." + texts);
    }
    if (talk.end != Screen::FREE){
        return says("The rest ended in something else." + texts + " " + what_now(hands, talk.end));
    }
    //  The city can show for a moment before the picture goes black.
    std::optional<MinimapView> after;
    for (size_t c = 0; c < 6; c++){
        const Settled now = settle(hands, seconds(20));
        if (const std::optional<MinimapView> view = hands.minimap(now.look)){
            after = view;
        }
        if (now.screen != Screen::FREE){
            //  (What was seen of the day before that says nothing.)
            return says("The rest ended in something else." + texts + " " + what_now(hands, now.screen));
        }
        if (!before || (after && before->night != after->night)){
            break;
        }
        hands.game.wait(2000ms);
    }
    if (!before || !after){
        return says("Rested, but the minimap does not tell whether it is day or night now. Look." + texts);
    }
    if (before->night == after->night){
        return refused(
            std::string("It is still ") + (after->night ? "night" : "day") + ": this was no bench to rest on, or the story does not "
            "let the time go on yet." + texts
        );
    }
    return says(after->night
        ? "It is night now: the Battle Zones of the Z-A Royale are open."
        : "It is day now."
    );
}


}   //  namespace LegendsZA


namespace{


//
//  The game on the console.
//

const ImageRGB32* picture_of(const ScreenObservation& look){
    return look.frame && *look.frame ? look.frame->frame.get() : nullptr;
}

//  The buttons and the looks for the walks, as PlzaConsoleBackend does them for
//  Auto Story. (That one wants the environment of a program.)
class ConsoleGame final : public PlzaBackend{
public:
    ConsoleGame(ConsoleHandle& console, ProControllerContext& context)
        : m_console(console)
        , m_context(context)
        , m_home(console, COLOR_RED)
    {}

    virtual void press(Button button, Milliseconds hold, Milliseconds release) override{
        m_run_end.reset();
        pbf_press_button(m_context, button, hold, release);
    }
    virtual void stick(double degrees, Milliseconds duration, Milliseconds release, StoryPace pace) override{
        //  A run is this much faster than a walk (measured for Auto Story).
        constexpr double RUN_SPEEDUP = 1.65;
        const double radians = degrees * std::numbers::pi / 180.0;
        const JoystickPosition position{std::sin(radians), std::cos(radians)};
        if (pace != StoryPace::RUN){
            m_run_end.reset();
            pbf_move_left_joystick(m_context, position, duration, release);
            return;
        }
        const Milliseconds run((Milliseconds::rep)((double)duration.count() / RUN_SPEEDUP));
        const WallClock now = current_time();
        const WallClock start = m_run_end && *m_run_end > now ? *m_run_end : now;
        pbf_controller_state(m_context, BUTTON_B, DPAD_NONE, position, {}, run);
        if (release > 0ms){
            pbf_wait(m_context, release);
            m_run_end.reset();
        }else{
            m_run_end = start + run;
        }
    }
    virtual void wait(Milliseconds duration) override{
        m_context.wait_for_all_requests();
        m_run_end.reset();
        m_context.wait_for(duration);
    }

    virtual ScreenObservation observe() override{
        wait_for_inputs();
        VideoSnapshot frame = m_console.video().snapshot();
        bool home = frame && m_home.detect(*frame.frame);
        //  A single frame of the game can read as HOME.
        for (size_t c = 0; home && c < 2; c++){
            m_context.wait_for(250ms);
            frame = m_console.video().snapshot();
            home = frame && m_home.detect(*frame.frame);
        }
        ScreenObservation look;
        if (home){
            look.events.set(ScreenEvent::SWITCH_HOME_MENU, true);
        }else if (frame){
            read(look, *frame.frame);
            if (same_screen(m_previous, frame)){
                look.events.set(ScreenEvent::SCREEN_STILL, true);
            }
        }
        look.when = current_time();
        m_previous = frame;
        look.frame = std::move(frame);
        return look;
    }

    virtual void log(std::string_view line) override{
        m_console.log(std::string(line), COLOR_BLUE);
        m_console.overlay().add_log(std::string(line));
    }
    virtual void log_detail(std::string_view line) override{
        m_console.log(std::string(line), COLOR_BLUE);
    }
    virtual CancellableScope& scope() override{
        return m_context;
    }

private:
    void wait_for_inputs(){
        //  Look before the queued run ends, with time left to queue the next one.
        if (m_run_end && *m_run_end - 80ms > current_time()){
            m_context.wait_until(*m_run_end - 80ms);
        }else if (!m_run_end || *m_run_end <= current_time()){
            m_context.wait_for_all_requests();
            m_run_end.reset();
        }
    }

    void read(ScreenObservation& look, const ImageViewRGB32& frame){
        look.events = m_observer.read(frame);
        const auto reading = [&look](std::string_view name, bool shows){
            if (shows){
                look.readings[std::string(name)] = 1;
            }
        };
        reading(AUTOSAVE_READING, m_autosave.detect(frame));
        reading(CONTROLS_HINT_READING, m_controls_hint.detect(frame));
        reading(ADVANCE_ARROW_READING, m_advance_arrow.detect(frame));
        reading(MISSION_COMPLETE_READING, m_mission_complete.detect(frame));
        reading(TUTORIAL_CARD_READING, tutorial_card_shows(frame));
        if (look.events.has(ScreenEvent::CHOICE_BOX)){
            look.events.set(ScreenEvent::DIALOG_BOX, true);
            if (const std::optional<DialogChoiceRows> rows = read_dialog_choice_rows(frame)){
                look.readings[std::string(CHOICE_ROWS_READING)] = (int)rows->count;
                look.readings[std::string(CHOICE_SELECTED_READING)] = (int)rows->selected;
            }
        }
        //  A wild Pokemon that attacks before anybody is out.
        if (m_alert.detect(frame)){
            look.events.set(ScreenEvent::BATTLE_STARTED, true);
        }
    }

    ConsoleHandle& m_console;
    ProControllerContext& m_context;
    HomeMenuDetector m_home;
    PlzaScreenObserver m_observer;
    AutosaveDetector m_autosave;
    ControlsHintDetector m_controls_hint;
    AdvanceArrowDetector m_advance_arrow;
    MissionCompleteDetector m_mission_complete;
    AlertEyeDetector m_alert{COLOR_RED, nullptr};
    VideoSnapshot m_previous;
    //  When the run that is queued ends.
    std::optional<WallClock> m_run_end;
};


//  Locks on and attacks once, as TrainerBattleState::attempt_one_attack() does,
//  but with the moves that the AI wants. (That one wants the environment of a
//  program.)
class Attacker{
public:
    Attacker(ConsoleHandle& console, ProControllerContext& context)
        : m_console(console)
        , m_context(context)
    {}

    bool attack(const FightPlan& plan){
        m_context.wait_for_all_requests();
        AsyncCommandSession<ProController> command(m_context, m_console.logger(), m_context);
        MoveEffectivenessSymbolWatcher shown(COLOR_RED, &m_console.overlay(), 20ms);
        command.dispatch([](ProControllerContext& scope){
            pbf_press_button(scope, BUTTON_ZL, 5000ms, 0ms);
        });
        const int ret = wait_until(m_console, m_context, 1000ms, {shown});
        const int move = ret == 0
            ? pick_move({shown[0], shown[1], shown[2], shown[3]}, plan.moves, m_last)
            : -1;
        if (move < 0){
            command.stop_session_and_rethrow();
            m_context.wait_for(250ms);
            if (++m_misses % 3 == 0){
                //  The foe may be behind the camera.
                ssf_press_right_joystick(m_context, {-1, 0}, 0ms, 1000ms, 0ms);
                pbf_mash_button(m_context, BUTTON_ZL, 1000ms);
                m_context.wait_for_all_requests();
            }
            return false;
        }
        constexpr Button BUTTONS[] = {BUTTON_X, BUTTON_Y, BUTTON_A, BUTTON_B};
        const Button button = BUTTONS[move];
        const bool plus = plan.plus;
        command.dispatch([button, plus](ProControllerContext& scope){
            ssf_press_button(scope, BUTTON_ZL, 0ms, 800ms, 200ms);
            if (plus){
                ssf_press_button(scope, BUTTON_PLUS, 320ms, 840ms);
            }
            pbf_press_button(scope, button, 160ms, 320ms);
        });
        command.wait();
        command.stop_session_and_rethrow();
        m_last = move;
        m_misses = 0;
        return true;
    }

private:
    ConsoleHandle& m_console;
    ProControllerContext& m_context;
    int m_last = -1;
    size_t m_misses = 0;
};


//  Aims (ZL and ZR held), goes through the balls with RIGHT until the right one
//  is in the hand, and lets go of ZR, which throws it. Without a name that can be
//  read nothing is thrown (B), so that it is never the Master Ball.
BallThrow throw_ball_by_name(
    ConsoleHandle& console, ProControllerContext& context, PlayConsole& reader, Language language, const std::string& ball
){
    constexpr Button AIM = BUTTON_ZL | BUTTON_ZR;
    //  Longer than the text takes to read. B at its end: a late answer throws nothing.
    const auto hold = [](ProControllerContext& scope){
        pbf_controller_state(scope, AIM, DPAD_NONE, {0, 0}, {0, 0}, 20000ms);
        pbf_controller_state(scope, AIM | BUTTON_B, DPAD_NONE, {0, 0}, {0, 0}, 300ms);
    };
    context.wait_for_all_requests();
    AsyncCommandSession<ProController> command(context, console.logger(), context);
    command.dispatch([&hold](ProControllerContext& scope){
        pbf_controller_state(scope, BUTTON_ZL, DPAD_NONE, {0, 0}, {0, 0}, 500ms);
        hold(scope);
    });
    context.wait_for(1500ms);

    std::vector<std::string> seen;
    BallThrow result = BallThrow::NOT_READ;
    size_t not_read = 0;
    while (seen.size() < 30){
        const VideoSnapshot frame = console.video().snapshot();
        const std::string name = frame ? ball_in_text(reader.read_text(frame), language) : std::string();
        if (name.empty()){
            if (++not_read >= 3){
                result = BallThrow::NOT_READ;
                break;
            }
            context.wait_for(300ms);
            continue;
        }
        not_read = 0;
        if (name != "master-ball" && (ball.empty() || name == ball)){
            result = BallThrow::THROWN;
            break;
        }
        if (!seen.empty() && name == seen.front()){
            //  All the way round.
            result = seen.size() == 1 && name == "master-ball" ? BallThrow::MASTER_BALL : BallThrow::NOT_THERE;
            break;
        }
        seen.push_back(name);
        command.dispatch([&hold](ProControllerContext& scope){
            pbf_controller_state(scope, AIM, DPAD_RIGHT, {0, 0}, {0, 0}, 120ms);
            hold(scope);
        });
        context.wait_for(700ms);
    }
    if (result == BallThrow::THROWN){
        command.dispatch([](ProControllerContext& scope){
            pbf_wait(scope, 200ms);
        });
    }else{
        command.dispatch([](ProControllerContext& scope){
            pbf_controller_state(scope, AIM | BUTTON_B, DPAD_NONE, {0, 0}, {0, 0}, 300ms);
            pbf_wait(scope, 300ms);
        });
    }
    command.wait();
    command.stop_session_and_rethrow();
    return result;
}


//  Empty: the player is there. Else why not.
std::string fly_to(RoutineTools& tools, ConsoleHandle& console, Location place, bool& pursued){
    pursued = false;
    switch (open_map_and_fly_to(console, tools.context, tools.language, place, true)){
    case FastTravelState::SUCCESS:
        tools.context.wait_for(500ms);
        return "";
    case FastTravelState::PURSUED:
        pursued = true;
        map_to_overworld(console, tools.context);
        return
            "No fast travel now: a wild Pokemon is after the player (get away from it first), or the map offers no flight here "
            "(inside, or before Main Mission 4).";
    case FastTravelState::NOT_AT_FLY_SPOT:
    case FastTravelState::NOT_FOUND:
        break;
    }
    map_to_overworld(console, tools.context);
    return
        "The list of travel spots does not have " + get_location_item_from_enum(place).slug + ": not been there yet, or a filter is "
        "on (map: PLUS, Y). A Battle Zone is only there at night.";
}


//  The dialog box with the name of who speaks, the same with the answers over
//  it, and the messages of a battle at the right.
const ImageFloatBox SPEECH_TEXT(0.215, 0.735, 0.570, 0.235);
const ImageFloatBox QUESTION_TEXT(0.215, 0.460, 0.740, 0.510);
const ImageFloatBox BATTLE_MESSAGES(0.680, 0.160, 0.320, 0.420);

//  Runs "tool" with the hands of the real console.
PlayResult with_hands(
    PlayConsole& console, std::chrono::milliseconds limit,
    const std::function<PlayResult(Hands& hands, RoutineTools& tools, ConsoleHandle& handle)>& tool
){
    return console.run_routine(limit, [&console, tool](RoutineTools& tools){
        ConsoleHandle* const handle = dynamic_cast<ConsoleHandle*>(&tools.stream);
        if (handle == nullptr){
            return refused("This tool needs a Switch with a Pro Controller. Nothing was done.");
        }
        ConsoleGame game(*handle, tools.context);
        Attacker attacker(*handle, tools.context);
        const Language language = tools.language;
        ProControllerContext& context = tools.context;
        Hands hands{
            .game = game,
            .minimap = [](const ScreenObservation& look){
                const ImageRGB32* const picture = picture_of(look);
                return picture != nullptr ? read_minimap(*picture) : std::nullopt;
            },
            .marker = [](const ScreenObservation& look) -> std::optional<double>{
                const ImageRGB32* const picture = picture_of(look);
                if (picture == nullptr){
                    return std::nullopt;
                }
                const std::optional<MissionMarker> marker = read_mission_marker(*picture, true);
                return marker ? std::optional<double>(marker->turn) : std::nullopt;
            },
            .attack = [&attacker](const FightPlan& plan){ return attacker.attack(plan); },
            .throw_ball = [handle, &context, &console, language](const std::string& ball){
                return throw_ball_by_name(*handle, context, console, language, ball);
            },
            .lead_hp = [](const ScreenObservation& look){
                const ImageRGB32* const picture = picture_of(look);
                return picture != nullptr ? read_lead_hp(*picture) : std::nullopt;
            },
            .team = [](const ScreenObservation& look) -> std::optional<int>{
                const ImageRGB32* const picture = picture_of(look);
                PartyBarDetector bar;
                return picture != nullptr && bar.detect(*picture) ? std::optional<int>(bar.filled_slots()) : std::nullopt;
            },
            .speech = [&console, handle]{ return read_part(console, *handle, SPEECH_TEXT); },
            .question = [&console, handle]{ return read_part(console, *handle, QUESTION_TEXT); },
            .messages = [&console, handle]{ return read_part(console, *handle, BATTLE_MESSAGES); },
            .why_not = [language](const std::string& text){
                return game_rule_refusal(GameId::LEGENDS_ZA, GameRules::all(GameId::LEGENDS_ZA), text, language);
            },
        };
        PlayResult result = tool(hands, tools, *handle);
        context.wait_for_all_requests();
        return result;
    });
}


constexpr const char* CENTERS[] = {
    "vert-pokemon-center", "bleu-pokemon-center", "vernal-pokemon-center", "centrico-pokemon-center",
    "magenta-pokemon-center", "magenta-plaza-pokemon-center", "rouge-pokemon-center", "jaune-pokemon-center",
    "hibernal-pokemon-center",
};


//
//  The expert.
//

class LegendsZAExpert : public GameExpert{
public:
    virtual std::string name() const override{
        return "Pokemon Legends: Z-A (the routines of its programs)";
    }

    virtual std::string instructions() const override{
        return
            "- The battles are in real time and do not wait while you think, so prefer the tools of this game: fight, "
            "catch_pokemon, go_to_mission, find_battle, fast_travel, heal_at_pokemon_center, rest_on_bench, next_text and "
            "close_menus are routines that watch the screen. They say where they stopped. They can fail: then look, and do "
            "it by hand.\n"
            "- Controls: left stick walks, B runs, Y rolls out of the way, the left stick pressed in sneaks, L puts the "
            "camera behind the player. LEFT and RIGHT choose a Pokemon, UP sends it out, DOWN calls it back. X main menu, "
            "PLUS map (there X: mission list, Y: travel spots).\n"
            "- By hand in a battle: hold ZL to lock on, and with it X, Y, A or B for the move at that place. Moves have no "
            "PP but need seconds to come back. PLUS with ZL readies a Plus Move (Mega Power). The right stick pressed in "
            "Mega Evolves when the gauge is full. There is no Run: move far away to escape.\n"
            "- Catching: ZR held aims, LEFT and RIGHT change the ball, letting go of ZR throws it. By hand you do not see "
            "which ball goes, and it must not be the Master Ball: use catch_pokemon, which reads the name first. A Pokemon "
            "that has not noticed the player, from behind, is easier. At 0 HP a wild one stays dazed for a few seconds: one "
            "throw with a much better chance, then it is gone.\n"
            "- Wild Pokemon and the foe's moves hurt the player too. Too much of it is a blackout: back at a Pokemon Center. "
            "Alphas (much bigger) are about 10 levels above the others of their zone.\n"
            "- Healing: the nurse of a Pokemon Center, free; or medicine: X, Satchel, also in the middle of a battle.\n"
            "- A mission shows on the minimap as a marker; go_to_mission follows it. In the options \"Minimap Rotation\" "
            "must be \"Fixed\" for that, which only the user can set. No marker: map, X, A on the main mission, A on \"Turn "
            "On Guidance\". Fast travel works from Main Mission 4 on, outside, and not while a wild Pokemon is after the "
            "player.\n"
            "- Z-A Royale: rank Z up to A. Only at night (day 16 minutes, night 8) there are Battle Zones, red on the map. "
            "Trainers there attack on sight; sneak up on them for the first hit. Wins and bonus cards give Ticket Points; "
            "with enough of them comes the Challenger's Ticket and then the promotion match, which is a main mission. "
            "Benches outside Pokemon Centers (\"Kill some time here\") turn day into night and back, from about Main Mission "
            "8 on.\n"
            "- A caught or traded Pokemon above the level cap of the rank does not obey: Z 20, Y 25, X 30, W 35, V 40, F 60, "
            "E 65, D 70, C 75, B 80, A any.\n"
            "- Rogue Mega Pokemon: the team is healed first. Roll through its attacks, pick up the glowing orbs it drops "
            "(Mega Power), Mega Evolve and hit with Plus Moves (fight with \"plus\":true); other moves do little. After a "
            "blackout take \"Continue\": the damage stays done and the team is healed.\n"
            "- The story (main missions, levels about): 1 travel bag. 2 first Battle Zone. 3 Hotel Z, catch 5 kinds in Wild "
            "Zone 1. 4 first promotion, Zach 9 (rank Y). 5 side missions 1 to 3. 6 Yvon 15 (X). 7 Xavi 21 (W). 8 Rintaro 24 "
            "(V). 9 Rogue Mega Absol 25. 10 the Mega Ring, then Vinnie 32 (F). 11 to 13 any order: Slowbro 34 (Bug, Grass, "
            "Electric), Camerupt (Water), Victreebel (Fire, Ice, Psychic). 14 Canari's quiz and Canari 39, Electric (E). 15 "
            "to 18: Beedrill 41 (Fire, Flying), Hawlucha (Electric, Ice), Banette (Ghost, Dark). 19 sewers, Ivor 47, "
            "Fighting (D). 20 to 23: Mawile 48 (Fire, Ground), Barbaracle (Grass), Ampharos (Ground, Ice). 24 Corbeau 52, "
            "Poison (C). 25 a battle court. 26 to 29: Froslass 53 (Fire, Rock), Altaria (Ice, Steel), Venusaur (Fire, "
            "Flying). 30 Jacinthe 59, Fairy (B). 31 to 34: Dragonite 59 (Ice), Tyranitar (Fighting), Starmie (Grass, "
            "Electric). 35 Grisham 63, Mega Charizard X (A). 36 and 37 Prism Tower: the end. In brackets: what works on it.\n"
            "- Mission 14 asks for a Lumiose Galette that has to be bought: when buying is not allowed, tell the user. The "
            "Rogue Mega Pokemon of missions 27 (Froslass) and 34 (Starmie) stand where only the Holovator gets you: side "
            "mission 61 first.\n"
            "- In the main menu R saves and L opens the options: stay away from both unless you may. The game saves by "
            "itself, too.\n";
    }

    virtual std::vector<PlayTool> tools() const override{
        const std::string moves =
            R"("moves":{"type":"array","items":{"type":"string","enum":["top","left","right","bottom"]},"description":)"
            R"("Only these moves, by their place around the lock-on (top X, left Y, right A, bottom B). Of them the one that )"
            R"(works best on the foe is used, and in turn those that work as well. All four if left out."},)"
            R"("plus":{"type":"boolean","description":"Plus Moves, that use up Mega Power: for a Rogue Mega Pokemon or a )"
            R"(strong foe. false if left out."})";
        std::vector<PlayTool> tools;
        tools.push_back(tool_of(
            "fight",
            "Fights the battle that is going on, or starts one with the wild Pokemon in front of the player: locks on, attacks, "
            "moves around, Mega Evolves when it can and sends out the next Pokemon when one faints, until the battle is over, a "
            "text comes up or 13 minutes are gone. At full strength: a wild Pokemon you want is for catch_pokemon.",
            moves + R"(,"mega":{"type":"boolean","description":"Mega Evolve when the gauge is full. true if left out."})"
        ));
        tools.push_back(tool_of(
            "catch_pokemon",
            "Catches the wild Pokemon in front of the player: attacks it until it is down and throws a ball in the few seconds "
            "that it is dazed. It reads the name of the ball in the hand and never throws the Master Ball. Look afterwards: "
            "whether it was caught cannot always be told.",
            R"("ball":{"type":"string","enum":)" + json_names(balls()) + R"(,"description":"The one in the hand if left out."},)"
            R"("max_balls":{"type":"integer","description":"1 to 10. 3 if left out."},)"
            R"("weaken":{"type":"boolean","description":"false: throw at once, at one that has not noticed the player. )"
            R"(true if left out."},)" +
            moves
        ));
        tools.push_back(tool_of(
            "next_text",
            "Reads what somebody says and goes on, text after text, and gives you all of it. Stops at a question "
            "(without answering it), a battle, a card, or when nobody speaks any more.",
            R"("max_texts":{"type":"integer","description":"Stop after this many: 1 to 40. 15 if left out."})"
        ));
        tools.push_back(tool_of(
            "close_menus",
            "Presses B until the player can walk again: closes menus and the map, skips texts, declines questions.",
            ""
        ));
        tools.push_back(tool_of(
            "go_to_mission",
            "Walks to the mission that the minimap shows, by the streets, through gates and doors, and talks there. Stops when "
            "somebody speaks, a question or a battle comes, or it finds no way: call it again after that.",
            R"("minutes":{"type":"integer","description":"At most this long, 1 to 15. 10 if left out."})"
        ));
        tools.push_back(tool_of(
            "find_battle",
            "At night: walks through the Battle Zone of the Z-A Royale near the player until a trainer comes. Then: fight.",
            R"("minutes":{"type":"integer","description":"At most this long, 1 to 10. 5 if left out."})"
        ));
        tools.push_back(tool_of(
            "fast_travel",
            "Flies to a place that the player has been to, over the list on the map. The three Battle Zones are other ones each "
            "night. From outside, not in a battle.",
            R"("place":{"type":"string","enum":)" + json_names(places()) + "}",
            R"("place")"
        ));
        tools.push_back(tool_of(
            "heal_at_pokemon_center",
            "Flies to a Pokemon Center and has the nurse heal the team.",
            R"("center":{"type":"string","enum":)" + json_names({std::begin(CENTERS), std::end(CENTERS)}) +
            R"(,"description":"The first ones of the story are tried if left out."},)"
            R"("fly":{"type":"boolean","description":"false: the player stands at the counter already. true if left out."})"
        ));
        tools.push_back(tool_of(
            "rest_on_bench",
            "Sits down on the bench in front of the player (its A prompt shows) until it is night, or day again.",
            ""
        ));
        return tools;
    }

    //  (There is no memory to say anything from. What the screen shows, the
    //  readers say: ClaudePlays_Sees.h.)
    virtual std::string sees() override{ return ""; }

    virtual PlayResult run(const PlayCall& call, PlayConsole& console) override{
        const QJsonObject input = input_of(call);

        if (call.name == "fight"){
            FightPlan plan;
            if (!read_plan(input, plan)){
                return refused(WHICH_MOVES);
            }
            return with_hands(console, minutes(16), [plan](Hands& hands, RoutineTools&, ConsoleHandle&){
                return fight(hands, plan);
            });
        }
        if (call.name == "catch_pokemon"){
            CatchPlan plan;
            plan.ball = text_of(input, "ball");
            if (!plan.ball.empty() && std::find(balls().begin(), balls().end(), plan.ball) == balls().end()){
                return refused("There is no such ball for this tool. Nothing was done.");
            }
            if (!read_plan(input, plan.fight)){
                return refused(WHICH_MOVES);
            }
            plan.balls = number_of(input, "max_balls", 3, 1, 10);
            plan.weaken = input.value("weaken").toBool(true);
            return with_hands(console, minutes(16), [plan, &console](Hands& hands, RoutineTools& tools, ConsoleHandle&){
                const VideoSnapshot before = tools.stream.video().snapshot();
                if (before && !ball_in_text(console.read_text(before), tools.language).empty()){
                    //  It would be taken for the ball in the hand.
                    return refused(
                        "The name of a ball is on the screen already. Close that, or turn the camera away from it, first."
                    );
                }
                return catch_pokemon(hands, plan);
            });
        }
        if (call.name == "next_text"){
            const int64_t most = number_of(input, "max_texts", 15, 1, 40);
            return with_hands(console, minutes(6), [most](Hands& hands, RoutineTools&, ConsoleHandle&){
                return next_text(hands, most);
            });
        }
        if (call.name == "close_menus"){
            return with_hands(console, seconds(90), [](Hands& hands, RoutineTools&, ConsoleHandle&){
                return close_menus(hands);
            });
        }
        if (call.name == "go_to_mission"){
            const minutes most(number_of(input, "minutes", 10, 1, 15));
            return with_hands(console, most + minutes(4), [most](Hands& hands, RoutineTools&, ConsoleHandle&){
                return go_to_mission(hands, most);
            });
        }
        if (call.name == "find_battle"){
            const minutes most(number_of(input, "minutes", 5, 1, 10));
            return with_hands(console, most + minutes(3), [most](Hands& hands, RoutineTools&, ConsoleHandle&){
                return find_battle(hands, most);
            });
        }
        if (call.name == "fast_travel"){
            const std::string place = text_of(input, "place");
            const std::vector<std::string> known = places();
            if (std::find(known.begin(), known.end(), place) == known.end()){
                return refused("There is no such place for this tool. Nothing was done.");
            }
            return with_hands(console, minutes(6), [place](Hands& hands, RoutineTools& tools, ConsoleHandle& handle){
                return travel(hands, tools, handle, place);
            });
        }
        if (call.name == "heal_at_pokemon_center"){
            const std::string center = text_of(input, "center");
            if (!center.empty() && std::find(std::begin(CENTERS), std::end(CENTERS), center) == std::end(CENTERS)){
                return refused("There is no such Pokemon Center. Nothing was done.");
            }
            const bool fly = input.value("fly").toBool(true);
            return with_hands(console, minutes(12), [center, fly](Hands& hands, RoutineTools& tools, ConsoleHandle& handle){
                return heal(hands, tools, handle, center, fly);
            });
        }
        if (call.name == "rest_on_bench"){
            return with_hands(console, minutes(5), [](Hands& hands, RoutineTools&, ConsoleHandle&){
                return rest_on_bench(hands);
            });
        }
        return refused("There is no such tool.");
    }

private:
    static constexpr const char* WHICH_MOVES =
        "The moves are \"top\", \"left\", \"right\" and \"bottom\"; leave them out for all four. Nothing was done.";

    //  False: a move that there is not.
    static bool read_plan(const QJsonObject& input, FightPlan& plan){
        const QJsonValue moves = input.value("moves");
        if (!moves.isUndefined() && !moves.isNull() && !moves.isArray()){
            return false;
        }
        const QJsonArray list = moves.toArray();
        for (const QJsonValue& move : list){
            const int index = move_index(move.toString().trimmed().toLower().toStdString());
            if (index < 0){
                return false;
            }
            plan.moves.push_back(index);
        }
        plan.plus = input.value("plus").toBool(false);
        plan.mega = input.value("mega").toBool(true);
        return true;
    }

    static std::string not_free(Hands& hands){
        const Settled now = settle(hands, seconds(8));
        return now.screen == Screen::FREE ? std::string() : "The player cannot travel now. " + what_now(hands, now.screen);
    }

    static PlayResult travel(Hands& hands, RoutineTools& tools, ConsoleHandle& handle, const std::string& place){
        const std::string busy = not_free(hands);
        if (!busy.empty()){
            return refused(busy);
        }
        bool pursued = false;
        const std::string why = fly_to(tools, handle, get_location_item_from_slug(place).location, pursued);
        return why.empty() ? says("Arrived at " + place + ".") : refused(why);
    }

    static PlayResult heal(Hands& hands, RoutineTools& tools, ConsoleHandle& handle, const std::string& center, bool fly){
        if (!fly){
            return heal_at_counter(hands);
        }
        const std::string busy = not_free(hands);
        if (!busy.empty()){
            return refused(busy);
        }
        //  The search through the list of places takes up to a minute for each.
        constexpr size_t MOST = 3;
        std::string why;
        for (size_t c = 0; c < (center.empty() ? MOST : 1); c++){
            bool pursued = false;
            why = fly_to(tools, handle, get_location_item_from_slug(center.empty() ? CENTERS[c] : center).location, pursued);
            if (why.empty()){
                return heal_at_counter(hands);
            }
            if (pursued){
                break;
            }
        }
        return refused("No flight to a Pokemon Center. " + why);
    }
};


}   //  namespace


std::unique_ptr<GameExpert> make_legends_za_expert(){
    return std::make_unique<LegendsZAExpert>();
}


}
}
}

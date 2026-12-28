/*  AIPlaysAll AI Plays: what the program does for the AI in Ruby, Sapphire and Emerald
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The readers and the walking are those of Emerald's AutoStory and of the Level
 *  Trainer (PokemonRSE). In a battle the AI chooses the moves, so the turns are
 *  played here. Where the player stands is looked up in the picture each time,
 *  on the maps that the AutoStory has: nothing is taken from what was before.
 *
 *  Experimental: tried in a made-up Emerald with drawn screens, not yet on a
 *  Switch.
 *
 */

#include <algorithm>
#include <array>
#include <chrono>
#include <climits>
#include <functional>
#include <cmath>
#include <iterator>
#include <map>
#include <mutex>
#include <queue>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include <QJsonArray>
#include <QJsonObject>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/Images/ImageFilter.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryMaps.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryScroll.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryWalkTracker.h"
#include "VideoGames/PokemonRSE/Inference/Menus/PokemonRSE_BerryPocketReader.h"
#include "VideoGames/PokemonRSE/PokemonRSE_FieldSteps.h"
#include "VideoGames/PokemonRSE/PokemonRSE_LeaveBattle.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Settings.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryBattle.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryData.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryMapsData.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryRuntime.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryScenes.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryWalk.h"
#include "VideoGames/PokemonRSE/Programs/Farming/PokemonRSE_LevelTrainerDataRS.h"
#include "VideoGames/PokemonRSE/Programs/Farming/PokemonRSE_LevelTrainerMapsDataRS.h"
#include "ClaudePlays_AnyGame.h"
#include "ClaudePlays_RoutineHelp.h"
#include "ClaudePlays_RubySapphireEmerald.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


namespace{

using namespace NintendoSwitch;
using namespace NintendoSwitch::PokemonRSE;
using namespace RoutineHelp;
using std::chrono::seconds;
using std::chrono::minutes;
using PokemonFRLG::AutoStoryMaps::MapSet;
using PokemonFRLG::LegEnd;
using PokemonFRLG::RunKind;
using PokemonFRLG::StepType;
using PokemonFRLG::StoryLeg;
using PokemonFRLG::StoryRun;
using PokemonFRLG::StoryScript;
using StoryBattleScreen::Letters;
using StoryBattleScreen::Picture;
using StoryBattleScreen::Screen;
using StoryBattleText::Kind;


////////////////////////////////////////////////////////////////////////////////
//  What the screen shows.

//  The readers look at a few rows of a battle's text box. A stairway can have its
//  color there, and plain grass is nearly the same: this is all of the box.
bool mostly_teal(const ImageViewRGB32& frame){
    const ImageViewRGB32 box = game_part(frame, gba_box(12, 119, 214, 34));
    size_t teal = 0;
    size_t all = 0;
    for (size_t y = 0; y < box.height(); y += 3){
        for (size_t x = 0; x < box.width(); x += 3){
            const Color color(box.pixel(x, y));
            all++;
            const int red = color.red();
            const int green = color.green();
            const int blue = color.blue();
            teal += green - red >= 25 && blue - red >= 25 && std::abs(green - blue) <= 28 ? 1 : 0;
        }
    }
    return all > 0 && teal * 2 >= all;
}

//  The screen of a battle or a white text box. The menus are drawn in another
//  way in Ruby and Sapphire, and their cursor is only seen by the reader of the
//  right game: that tells which game this is, and "game" is put right.
Picture read_screen(const ImageViewRGB32& frame, StoryGame& game){
    const Picture likely = StoryBattleScreen::read_picture(frame, game);
    if (likely.cursor >= 0 || likely.screen == Screen::BLACK){
        return likely;
    }
    const StoryGame other = game == StoryGame::EMERALD ? StoryGame::RUBY_SAPPHIRE : StoryGame::EMERALD;
    const Picture unlikely = StoryBattleScreen::read_picture(frame, other);
    if (unlikely.cursor >= 0){
        game = other;
        return unlikely;
    }
    const Picture seen = likely.screen != Screen::OTHER ? likely : unlikely;
    return seen.screen != Screen::TEXT || mostly_teal(frame) ? seen : Picture();
}

bool of_a_battle(Screen screen){
    switch (screen){
    case Screen::TEXT:
    case Screen::ACTION_MENU:
    case Screen::FIGHT_MENU:
    case Screen::YES_NO:
    case Screen::STATS:
    case Screen::MOVE_LIST:
        return true;
    default:
        return false;
    }
}

//  The START menu of either game. (Emerald's first: Ruby's reader takes that
//  one too, Emerald's does not take Ruby's.)
bool any_start_menu(const ImageViewRGB32& frame, StoryGame& game){
    for (const StoryGame which : {StoryGame::EMERALD, StoryGame::RUBY_SAPPHIRE}){
        if (start_menu_shown(frame, which)){
            game = which;
            return true;
        }
    }
    return false;
}

//  The text box of the field in either game, and a call on Emerald's PokeNav.
bool any_words(const ImageViewRGB32& frame, StoryGame& game){
    for (const StoryGame which : {StoryGame::EMERALD, StoryGame::RUBY_SAPPHIRE}){
        if (words_shown(frame, which)){
            game = which;
            return true;
        }
    }
    return false;
}

//  The floor of a Pokemon Center has the colors of the bag's list. That one has
//  a name beside its cursor, and goes on below.
bool bag_open(const ImageViewRGB32& frame){
    const int row = bag_list_shown(frame) ? bag_list_cursor(frame) : -1;
    return row >= 0 && dark_part(frame, gba_box(112, 104, 120, 40)) <= 0.4 &&
        dark_part(frame, gba_box(119, 18 + 16 * row, 88, 12)) >= 0.03;
}

enum class Shown{
    NOTHING,
    BATTLE,
    WORDS,
    QUESTION,
};
Shown what_is_shown(const ImageViewRGB32& frame, StoryGame& game){
    const Picture picture = read_screen(frame, game);
    if (of_a_battle(picture.screen)){
        return Shown::BATTLE;
    }
    if (picture.screen == Screen::WHITE_YES_NO){
        return Shown::QUESTION;
    }
    if (picture.screen != Screen::BLACK && any_words(frame, game)){
        return question_shown(frame, game) ? Shown::QUESTION : Shown::WORDS;
    }
    return Shown::NOTHING;
}


}   //  namespace



namespace RubySapphireEmerald{


bool asks_nothing(const ImageViewRGB32& frame){
    StoryGame game = StoryGame::EMERALD;
    const Picture picture = read_screen(frame, game);
    switch (picture.screen){
    case Screen::ACTION_MENU:
    case Screen::FIGHT_MENU:
        return picture.cursor >= 0;
    case Screen::TEXT:
    case Screen::WHITE_TEXT:
        //  A text that ends in a question or a list of answers has no arrow.
        return picture.arrow;
    default:
        return false;
    }
}

std::vector<std::string> sees(const ImageViewRGB32& frame){
    StoryGame game = StoryGame::EMERALD;
    const Picture picture = read_screen(frame, game);
    static const char* const ACTIONS[] = {"FIGHT", "BAG", "POKEMON", "RUN"};
    switch (picture.screen){
    case Screen::BLACK:
        return {"a black screen"};
    case Screen::ACTION_MENU:
        return {
            picture.cursor < 0
                ? std::string("the battle menu")
                : std::string("the battle menu (the cursor is on ") + ACTIONS[picture.cursor] + ")"
        };
    case Screen::FIGHT_MENU:
        return {
            picture.cursor < 0
                ? std::string("the moves of a battle")
                : "the moves of a battle (the cursor is on move " + std::to_string(picture.cursor + 1) + ")"
        };
    case Screen::TEXT:
        return {picture.arrow ? "a text of a battle that waits for A" : "a text of a battle"};
    case Screen::YES_NO:
        return {"a question with YES and NO in a battle"};
    case Screen::STATS:
        return {"the numbers of a new level"};
    case Screen::MOVE_LIST:
        return {"the list of moves, one of which is to be forgotten"};
    case Screen::WHITE_YES_NO:
        return {"a text box with a question, YES and NO"};
    case Screen::WHITE_TEXT:
        return {picture.arrow ? "a text box that waits for A" : "a text box"};
    case Screen::OTHER:
        break;
    }
    if (any_start_menu(frame, game)){
        return {"the START menu"};
    }
    if (any_words(frame, game)){
        return {question_shown(frame, game) ? "a text box with a question, YES and NO" : "a text box"};
    }
    if (bag_open(frame)){
        return {"the bag"};
    }
    if (read_battle_screen(frame) == BattleScreen::PARTY){
        return {"the list of your Pokemon"};
    }
    return {};
}

bool shows_main_menu(const ImageViewRGB32& frame){
    StoryGame game = StoryGame::EMERALD;
    return any_start_menu(frame, game);
}


bool has_phrase(const std::string& text, const std::string& phrase, size_t wrong){
    const auto letters = [](const std::string& from){
        std::string ret;
        for (const char c : lower_case(from)){
            if (c >= 'a' && c <= 'z'){
                ret += c;
            }
        }
        return ret;
    };
    const std::string in = letters(text);
    const std::string what = letters(phrase);
    //  The fewest letters that are wrong, missing or too many, at the place in
    //  the text where that is the least.
    std::vector<size_t> row(in.size() + 1, 0);
    for (size_t i = 1; i <= what.size(); i++){
        std::vector<size_t> next(row.size(), i);
        for (size_t j = 1; j < row.size(); j++){
            next[j] = std::min({row[j - 1] + (what[i - 1] == in[j - 1] ? 0 : 1), row[j] + 1, next[j - 1] + 1});
        }
        row = std::move(next);
    }
    return *std::min_element(row.begin(), row.end()) <= wrong;
}


const std::vector<std::string>& balls(){
    static const std::vector<std::string> BALLS = {
        "poke-ball", "great-ball", "ultra-ball", "net-ball", "dive-ball", "nest-ball", "repeat-ball", "timer-ball",
        "luxury-ball", "premier-ball",
    };
    return BALLS;
}
std::string ball_of_line(const std::string& text){
    //  All that the bag can show there, so that a line is taken for the nearest
    //  of them, and the MASTER BALL never for another ball.
    static const std::vector<std::string> LINES = {
        "POKE BALL", "GREAT BALL", "ULTRA BALL", "NET BALL", "DIVE BALL", "NEST BALL", "REPEAT BALL", "TIMER BALL",
        "LUXURY BALL", "PREMIER BALL", "MASTER BALL", "SAFARI BALL", "CLOSE BAG", "CANCEL", "SMOKE BALL", "LIGHT BALL",
        "IRON BALL",
    };
    if (has_phrase(text, "master", 2)){
        return "master-ball";
    }
    const int line = nearest_name(text, LINES, true);
    if (line < 0){
        return "";
    }
    if ((size_t)line < balls().size()){
        return balls()[(size_t)line];
    }
    return LINES[(size_t)line] == "SAFARI BALL" ? "safari-ball" : "";
}


}   //  namespace RubySapphireEmerald


namespace{

using namespace RubySapphireEmerald;

const char* const IN_A_BATTLE = "A battle is going on: fight, run_away or catch_pokemon.";
const char* const SOMEBODY_SPEAKS = "Somebody speaks: read that first (next_text).";

//  Thrown out of a walk: the battle is the AI's.
struct BattleBegan{};


////////////////////////////////////////////////////////////////////////////////
//  One call of a tool.

//  The AutoStory's player on this console, with a story of no steps: only what
//  it knows of the screens and of walking is used.
class Player{
public:
    Player(RoutineTools& tools, PlayConsole& console, ConsoleHandle& handle, StoryGame& game)
        : m_tools(tools)
        , m_console(console)
        , m_game(game)
        , m_script{}
        , m_story{handle, tools.context, m_script, AutoStory::Starter::MUDKIP, 5, 0}
    {
        m_story.game = game;
        m_story.fight = [](const std::string&, bool){ throw BattleBegan(); };
        m_story.watch_battle = [](const std::string&){ throw BattleBegan(); };
    }
    ~Player(){
        m_game = m_story.game;
    }
    Player(const Player&) = delete;
    void operator=(const Player&) = delete;

    Story& story(){ return m_story; }
    StoryGame& game(){ return m_story.game; }
    void wait(Milliseconds time){ m_story.wait(time); }
    void press(Button button, Milliseconds after = 250ms){ m_story.press(button, 100ms, after); }

    //  The picture now, never an empty one.
    VideoSnapshot look(){
        const WallClock deadline = current_time() + seconds(20);
        while (true){
            VideoSnapshot frame = m_story.snapshot();
            if (frame){
                return frame;
            }
            if (current_time() >= deadline){
                m_story.fail("No picture from the game.");
            }
            m_story.wait(200ms);
        }
    }
    Shown shown(){
        const VideoSnapshot frame = look();
        return what_is_shown(*frame.frame, m_story.game);
    }

    //  The words in the white text box.
    std::string words(const ImageViewRGB32& frame){
        if (m_tools.language == Language::English || m_tools.language == Language::None){
            std::string text = on_one_line(StoryBattleScreen::read_letters(frame, Letters::WHITE_BOX_TEXT, m_story.game));
            //  The reader's sign for one that it does not know. Inside a word
            //  that is an apostrophe.
            for (size_t c = 1; c + 1 < text.size(); c++){
                if (text[c] == '?' && std::isalpha((unsigned char)text[c - 1]) && std::isalpha((unsigned char)text[c + 1])){
                    text[c] = '\'';
                }
            }
            return text;
        }
        return read_part(
            m_console, m_tools.stream,
            GameSettings::instance().GAME_BOX.inner_to_outer(gba_box(8, 120, 224, 33))
        );
    }

private:
    RoutineTools& m_tools;
    PlayConsole& m_console;
    StoryGame& m_game;
    const StoryScript m_script;
    Story m_story;
};


size_t differences(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b){
    if (a.size() != b.size()){
        return std::max(a.size(), b.size());
    }
    size_t count = 0;
    for (size_t c = 0; c < a.size(); c++){
        count += a[c] != b[c] ? 1 : 0;
    }
    return count;
}

std::string percent(double share){
    return share < 0 ? std::string("?") : std::to_string((int)(share * 100 + 0.5)) + "%";
}


//  START opens the menu, and B closes it again: the player can walk. In a scene
//  START does nothing. The menu also tells which game this is.
bool start_opens(Player& player){
    player.press(BUTTON_PLUS, 150ms);
    const WallClock deadline = current_time() + 700ms;
    while (true){
        const VideoSnapshot frame = player.look();
        if (any_start_menu(*frame.frame, player.game())){
            break;
        }
        if (current_time() >= deadline){
            return false;
        }
        player.wait(50ms);
    }
    for (size_t c = 0; c < 5; c++){
        player.press(BUTTON_B);
        const VideoSnapshot frame = player.look();
        StoryGame game = player.game();
        if (!any_start_menu(*frame.frame, game)){
            return true;
        }
    }
    return true;
}

//  Empty: the player can walk. Else why not.
std::string why_not_free(Player& player){
    for (size_t c = 0; c < 4; c++){
        const VideoSnapshot frame = player.look();
        switch (what_is_shown(*frame.frame, player.game())){
        case Shown::BATTLE:
            return IN_A_BATTLE;
        case Shown::WORDS:
            return SOMEBODY_SPEAKS;
        case Shown::QUESTION:
            return "The game asks a question: answer that first (UP, DOWN and A; B declines).";
        case Shown::NOTHING:
            break;
        }
        if (any_start_menu(*frame.frame, player.game())){
            player.press(BUTTON_B, 400ms);
            continue;
        }
        //  START first: some floors (upstairs in a Pokemon Center) look like the
        //  bag, and in the bag START does nothing.
        if (start_opens(player)){
            return "";
        }
        if (bag_open(*frame.frame)){
            return "The bag is open: close_menus first.";
        }
        player.wait(800ms);
    }
    return
        "The player cannot walk now: START does not open the menu. A menu is open (close_menus), or a scene is playing "
        "(wait until it is still, then next_text).";
}

PlayResult close_menus(Player& player){
    if (player.shown() == Shown::BATTLE){
        return refused(IN_A_BATTLE);
    }
    //  In the POKeDEX START opens a menu of its own, which the next B only closes:
    //  two presses of B between two tries, or the POKeDEX stays open. (What looks
    //  like the bag is tried too: some floors do, and in the bag START does nothing.)
    size_t closed = 2;
    const WallClock deadline = current_time() + seconds(60);
    while (current_time() < deadline){
        const VideoSnapshot frame = player.look();
        const Shown shown = what_is_shown(*frame.frame, player.game());
        if (shown == Shown::BATTLE){
            return refused(IN_A_BATTLE);
        }
        if (closed >= 2 && shown == Shown::NOTHING && !any_start_menu(*frame.frame, player.game())){
            if (start_opens(player)){
                return says("Back in the world: the player can walk.");
            }
            closed = 0;
        }
        player.press(BUTTON_B, 700ms);
        closed++;
    }
    return refused("After a minute of pressing B the player still cannot walk. Look at the screen.");
}


////////////////////////////////////////////////////////////////////////////////
//  Texts.

struct Texts{
    enum class End{
        FREE,           //  Nobody speaks any more, and the player can walk.
        BATTLE,
        QUESTION,       //  YES and NO.
        WINDOW,         //  Something opened beside the text: maybe a list of answers.
        STAYS,          //  The text does not go.
        ENOUGH,
        SCENE,          //  No text for a long time, and the player cannot walk.
        NONE,           //  There was no text.
    };
    std::vector<std::string> read;
    std::string now;            //  The question, or the text that is still there.
    End end = End::NONE;
};

//  How many pixels over the text box are as white as a window.
int white_over_the_box(const ImageViewRGB32& frame){
    const AutoStoryScroll::Screen screen = sample_game(frame);
    int count = 0;
    for (int y = 0; y < 110; y++){
        for (int x = 0; x < AutoStoryScroll::SCREEN_WIDTH; x++){
            count += screen.at(x, y) >= 235 ? 1 : 0;
        }
    }
    return count;
}

//  Reads and closes text after text with B, which goes on like A does and says
//  no to a question that comes up in that moment. "first": how long to wait for
//  the first one.
Texts read_on(Player& player, size_t most, Milliseconds first){
    //  A text is complete when no letter came for this long: at the slowest
    //  speed there are 8 frames from one to the next (134 ms).
    constexpr Milliseconds STILL = 450ms;
    //  A window of answers is at least about 5 x 3 tiles.
    constexpr int WINDOW_PIXELS = 700;

    Texts ret;
    const WallClock start = current_time();
    WallClock last_words = start;
    WallClock next_test = start;
    WallClock still_since = start;
    WallClock page_since = start;
    std::vector<uint8_t> letters;
    std::vector<uint8_t> closed;        //  The text that B was pressed for.
    size_t presses = 0;
    int white = -1;
    bool seen = false;
    while (true){
        const VideoSnapshot snapshot = player.look();
        const ImageViewRGB32 frame = *snapshot.frame;
        const Shown shown = what_is_shown(frame, player.game());
        const WallClock now = current_time();

        if (shown == Shown::BATTLE){
            ret.end = Texts::End::BATTLE;
            return ret;
        }
        if (shown == Shown::NOTHING){
            white = -1;
            letters.clear();
            if (!seen){
                if (now - start >= first){
                    ret.end = Texts::End::NONE;
                    return ret;
                }
                player.wait(80ms);
                continue;
            }
            closed.clear();
            presses = 0;
            //  A trainer's battle comes a few seconds after the words: START
            //  does nothing in between.
            if (now - last_words >= 1500ms && now >= next_test && !faded(sample_game(frame))){
                if (start_opens(player)){
                    ret.end = Texts::End::FREE;
                    return ret;
                }
                next_test = current_time() + 1500ms;
            }
            if (current_time() - last_words >= seconds(25)){
                ret.end = Texts::End::SCENE;
                return ret;
            }
            player.wait(80ms);
            continue;
        }

        last_words = now;
        std::vector<uint8_t> look = StoryBattleScreen::letters_look(frame, Letters::WHITE_BOX_TEXT, player.game());
        if (!seen || differences(look, letters) >= 8){
            still_since = now;
        }
        letters = std::move(look);
        seen = true;
        if (shown == Shown::QUESTION){
            if (now - still_since < STILL){
                player.wait(80ms);
                continue;
            }
            ret.now = player.words(frame);
            ret.end = Texts::End::QUESTION;
            return ret;
        }
        const int now_white = white_over_the_box(frame);
        if (white < 0){
            page_since = now;
        }
        white = white < 0 ? now_white : std::min(white, now_white);

        //  (Its arrow moves, so the letters look a little different each time.)
        const bool arrow = StoryBattleScreen::read_picture(frame, player.game()).arrow;
        if (now - still_since < (arrow ? 100ms : STILL)){
            player.wait(60ms);
            continue;
        }
        if (!arrow && now_white >= white + WINDOW_PIXELS){
            ret.now = player.words(frame);
            ret.end = Texts::End::WINDOW;
            return ret;
        }
        if (!closed.empty() && differences(letters, closed) < 16){
            //  The press did not come through, or the text goes by itself.
            if (presses >= 4 && now - page_since >= seconds(10)){
                ret.now = ret.read.empty() ? std::string() : ret.read.back();
                ret.end = Texts::End::STAYS;
                return ret;
            }
        }else{
            const std::string text = player.words(frame);
            if (ret.read.size() >= most){
                ret.now = text;
                ret.end = Texts::End::ENOUGH;
                return ret;
            }
            if (!text.empty()){
                ret.read.emplace_back(text);
            }
            closed = letters;
            presses = 0;
            page_since = now;
        }
        presses++;
        player.press(BUTTON_B, 200ms);
    }
}

std::string went_past(const std::vector<std::string>& texts){
    return texts.empty()
        ? std::string()
        : "Went past " + std::to_string(texts.size()) + (texts.size() == 1 ? " text:" : " texts:") + numbered(texts) + "\n";
}

std::string where_texts_end(const Texts& texts){
    switch (texts.end){
    case Texts::End::FREE:
        return "Nobody speaks any more: the player can walk.";
    case Texts::End::BATTLE:
        return "Now a battle: fight, run_away or catch_pokemon. (fight also tells what a question of a battle asks.)";
    case Texts::End::QUESTION:
        return "Now a question, which was not answered: \"" + texts.now + "\". Answer it with UP, DOWN and A (B declines).";
    case Texts::End::WINDOW:
        return
            "A window opened beside this text, which was not closed: \"" + texts.now + "\". Look: it may be a list of "
            "answers (UP, DOWN and A). When there is nothing to choose, next_text goes on.";
    case Texts::End::STAYS:
        return "This text stays, whatever is pressed. Look at the screen.";
    case Texts::End::ENOUGH:
        return "The next text is on the screen now, not yet gone past: \"" + texts.now + "\".";
    case Texts::End::SCENE:
        return
            "No text came for 25 seconds, and the player cannot walk: a scene is playing (wait until it is still, then "
            "next_text), or this is another screen (look).";
    case Texts::End::NONE:
        break;
    }
    return "There is no text on the screen. Nothing was done.";
}

PlayResult next_text(Player& player, size_t most){
    const Texts texts = read_on(player, most, seconds(5));
    if (texts.end == Texts::End::NONE){
        return refused(where_texts_end(texts));
    }
    return says(went_past(texts.read) + where_texts_end(texts));
}


////////////////////////////////////////////////////////////////////////////////
//  Battles.

const char* const NO_BATTLE_CAME =
    "There is no battle on the screen, and none came in 8 seconds. Nothing was done.";

//  One battle, from where it is to where the tool ends. What is pressed at
//  which screen is what the AutoStory's battles do (PokemonRSE_AutoStoryBattle.cpp),
//  but the AI chooses, and there can be more than one Pokemon.
class Battle{
public:
    enum class Plan{ FIGHT, RUN, CATCH };
    enum class End{
        GOES_ON,
        NO_BATTLE,
        OVER,
        TURNS,          //  As many turns as wanted: the battle menu is there.
        NO_MOVE,        //  None of the moves can be used.
        NO_DAMAGE,      //  They can, but the HP of the foe stays as it is.
        NEXT_POKEMON,   //  The own one fainted, and the AI picks the next.
        QUESTION,       //  One that the AI has to answer.
        MOVE_LIST,      //  ... with a move to forget.
        NO_ESCAPE,
        NO_BALL,        //  That one is not in the bag.
        NOT_CAUGHT,     //  As many balls as wanted.
        NOT_WILD,       //  Nobody takes the Pokemon of a trainer.
    };
    static constexpr size_t TURNS_FOR_NOTHING = 10;
    struct Settings{
        Plan plan = Plan::FIGHT;
        std::vector<int> moves;     //  0 to 3, the last one from then on
        size_t turns = 0;           //  0: to the end
        bool send_next = true;
        std::string ball;
        size_t balls = 0;
    };

    Battle(Player& player, const Settings& settings)
        : m_player(player)
        , m_story(player.story())
        , m_set(settings)
    {}

    End play(){
        const WallClock start = current_time();
        m_change = start;
        m_nothing_since = start;
        while (true){
            const VideoSnapshot snapshot = m_player.look();
            const ImageViewRGB32 frame = *snapshot.frame;
            const Picture picture = read_screen(frame, m_story.game);
            const WallClock now = current_time();
            if (picture.screen != m_screen){
                m_screen = picture.screen;
                m_change = now;
                m_screen_since = now;
                if (!of_a_battle(m_screen)){
                    m_nothing_since = now;
                }
            }
            if (now - m_change > seconds(60)){
                m_story.fail(
                    std::string("The battle does not go on: ") + StoryBattleScreen::screen_name(m_screen) +
                    (m_text.empty() ? std::string() : ", with the text \"" + m_text + "\"")
                );
            }
            if (of_a_battle(picture.screen)){
                m_seen = true;
                m_black = false;
                m_tried_b = false;
                look_at_hp(frame);
            }

            End end = End::GOES_ON;
            switch (picture.screen){
            case Screen::ACTION_MENU:
                end = on_action_menu(frame);
                break;
            case Screen::FIGHT_MENU:
                end = on_fight_menu(frame);
                break;
            case Screen::TEXT:
                read_new_text(frame);
                if (m_not_wild){
                    end = m_set.plan == Plan::CATCH ? End::NOT_WILD : End::GOES_ON;
                    m_not_wild = false;
                }
                press_on(picture.arrow);
                break;
            case Screen::YES_NO:
                end = on_question(frame);
                break;
            case Screen::STATS:
                m_player.press(BUTTON_A);
                break;
            case Screen::MOVE_LIST:
                end = End::MOVE_LIST;
                break;
            case Screen::BLACK:
                m_black |= m_seen;
                if (m_lost && now - m_screen_since > seconds(15)){
                    end = End::OVER;
                }
                break;
            case Screen::OTHER:
            case Screen::WHITE_TEXT:
            case Screen::WHITE_YES_NO:
                end = on_nothing(frame, picture.screen, now);
                break;
            }
            if (end != End::GOES_ON){
                return end;
            }
            m_player.wait(50ms);
        }
    }

    //  What happened, for the AI: how it stands and the last texts.
    std::string report() const{
        std::string ret;
        if (!m_foe.empty() || m_foe_hp >= 0){
            ret += " Foe: " + fighter(m_foe, m_foe_level, m_foe_hp) + ". Yours: " + fighter(m_own, m_own_level, m_own_hp) + ".";
        }
        if (!m_texts.empty()){
            ret += " The last texts:" + numbered(m_texts);
        }
        return ret;
    }
    bool won() const{ return m_beaten; }
    bool lost() const{ return m_lost; }
    bool escaped() const{ return m_escaped; }
    bool caught() const{ return m_caught; }
    bool foe_down() const{ return m_foe_down; }
    size_t fainted() const{ return m_fainted; }
    size_t thrown() const{ return m_thrown; }
    size_t turns() const{ return m_turns; }
    const std::string& text() const{ return m_text; }
    const std::string& why() const{ return m_why; }


private:
    static std::string fighter(const std::string& name, int level, double hp){
        return
            (name.empty() ? std::string("(name not read)") : name) + (level > 0 ? " Lv. " + std::to_string(level) : std::string()) +
            ", " + percent(hp) + " HP";
    }

    void look_at_hp(const ImageViewRGB32& frame){
        const double foe = StoryBattleScreen::read_foe_hp(frame);
        const double own = StoryBattleScreen::read_own_hp(frame);
        m_foe_hp = foe >= 0 ? foe : m_foe_hp;
        m_own_hp = own >= 0 ? own : m_own_hp;
    }
    void look_at_names(const ImageViewRGB32& frame){
        const std::vector<uint8_t> foe = StoryBattleScreen::letters_look(frame, Letters::FOE_NAME, m_story.game);
        if (differences(foe, m_foe_look) > 6){
            m_foe_look = foe;
            m_foe = name_of(frame, Letters::FOE_NAME);
            m_foe_down = false;
        }
        const std::vector<uint8_t> own = StoryBattleScreen::letters_look(frame, Letters::OWN_NAME, m_story.game);
        if (differences(own, m_own_look) > 6){
            m_own_look = own;
            m_own = name_of(frame, Letters::OWN_NAME);
        }
        const int foe_level = StoryBattleScreen::read_foe_level(frame, m_story.game);
        const int own_level = StoryBattleScreen::read_own_level(frame, m_story.game);
        m_foe_level = foe_level > 0 ? foe_level : m_foe_level;
        m_own_level = own_level > 0 ? own_level : m_own_level;
    }
    //  Its species, or a nickname as it was read.
    std::string name_of(const ImageViewRGB32& frame, Letters what) const{
        const std::string read = on_one_line(StoryBattleScreen::read_letters(frame, what, m_story.game));
        const std::string species = StoryBattleText::closest_species(read);
        return species.empty() ? read : species;
    }


    //  ----------------------------------------------------------------- texts
    //  Reads the text in the box once it is complete.
    void read_new_text(const ImageViewRGB32& frame){
        std::vector<uint8_t> look = StoryBattleScreen::letters_look(frame, Letters::BATTLE_TEXT, m_story.game);
        const WallClock now = current_time();
        const size_t change = differences(look, m_look);
        m_look = std::move(look);
        if (change > 3){
            m_look_since = now;
            return;
        }
        if (now - m_look_since < 90ms || differences(m_look, m_read_look) <= 3){
            return;
        }
        m_read_look = m_look;
        if (std::count(m_look.begin(), m_look.end(), (uint8_t)1) < 8){
            m_text.clear();
            m_kind = Kind::OTHER;
            return;
        }
        m_text = on_one_line(StoryBattleScreen::read_letters(frame, Letters::BATTLE_TEXT, m_story.game));
        m_change = now;
        if (!m_text.empty()){
            m_texts.emplace_back(m_text);
            if (m_texts.size() > 8){
                m_texts.erase(m_texts.begin());
            }
        }
        understand();
    }
    void forget_text(){
        m_read_look.clear();
        m_text.clear();
        m_kind = Kind::OTHER;
        m_change = current_time();
    }
    void understand(){
        const StoryBattleText::Message message = StoryBattleText::understand(
            m_text, m_own.empty() ? std::vector<std::string>() : std::vector<std::string>{m_own}
        );
        m_kind = message.kind;
        switch (message.kind){
        case Kind::ESCAPED:
            m_escaped = true;
            break;
        case Kind::TRAINER_NO_RUN:
        case Kind::TRAPPED:
            m_no_escape = true;
            break;
        case Kind::NO_PP:
        case Kind::REFUSED:
        case Kind::REFUSED_ONCE:
            if (m_last_slot >= 0){
                block(m_last_slot, message.kind == Kind::NO_PP ? "has no PP left" : "cannot be used now");
                m_turns -= m_turns > 0 ? 1 : 0;
            }
            break;
        case Kind::FAINTED:
            if (message.who == StoryBattleText::Who::FOE){
                m_foe_down = true;
            }else{
                m_fainted++;
            }
            break;
        case Kind::OUT_OF_POKEMON:
            m_lost = true;
            break;
        case Kind::TRAINER_BEATEN:
            m_beaten = true;
            break;
        default:
            break;
        }
        if (m_set.plan == Plan::CATCH){
            //  ("It appeared to be caught!" is a miss.)
            m_caught |= has_phrase(m_text, "gotcha", 1) || has_phrase(m_text, "was caught", 1);
            m_not_wild |= has_phrase(m_text, "blocked the ball", 2) || has_phrase(m_text, "be a thief", 1);
        }
    }
    void block(int slot, const char* why){
        m_blocked[slot] = true;
        m_why = "Move " + std::to_string(slot + 1) + " " + why + ".";
        m_last_slot = -1;
    }
    //  A, never B: B stops an evolution.
    void press_on(bool arrow){
        const WallClock now = current_time();
        const bool read = differences(m_look, m_read_look) <= 3;
        const bool waits = m_kind == Kind::WHICH_MOVE || m_kind == Kind::NOT_LEARNED ||
            m_kind == Kind::OUT_OF_POKEMON || m_kind == Kind::HM_KEPT;
        if (now - m_last_press >= 350ms &&
            ((arrow && read) || (waits && read && now - m_look_since > 700ms) || now - m_look_since > 3500ms)
        ){
            m_last_press = now;
            m_player.press(BUTTON_A, 150ms);
        }
    }


    //  ------------------------------------------------------------- questions
    End on_question(const ImageViewRGB32& frame){
        read_new_text(frame);
        if (m_text.empty() || differences(m_look, m_read_look) > 3){
            return current_time() - m_screen_since > seconds(6) ? End::QUESTION : End::GOES_ON;
        }
        //  After a catch only the nickname is asked for.
        if (m_caught || has_phrase(m_text, "nickname", 1) || m_kind == Kind::CHANGE_QUESTION){
            answer(false);
            return End::GOES_ON;
        }
        if (has_phrase(m_text, "use next pok", 2)){
            if (m_set.plan == Plan::RUN){
                //  NO tries to run.
                answer(false);
                return End::GOES_ON;
            }
            if (!m_set.send_next){
                return End::NEXT_POKEMON;
            }
            answer(true);
            return End::GOES_ON;
        }
        if (m_kind == Kind::DELETE_QUESTION || m_kind == Kind::STOP_QUESTION || current_time() - m_screen_since > 1500ms){
            return End::QUESTION;
        }
        //  Maybe it was read too early.
        m_read_look.clear();
        return End::GOES_ON;
    }
    void answer(bool yes){
        const int want = yes ? 0 : 1;
        for (size_t c = 0; c < 20; c++){
            const VideoSnapshot frame = m_player.look();
            const Picture picture = read_screen(*frame.frame, m_story.game);
            if (picture.screen != Screen::YES_NO){
                break;
            }
            if (picture.cursor < 0){
                m_player.wait(100ms);
                continue;
            }
            if (picture.cursor != want){
                m_story.dpad(want == 0 ? DPAD_UP : DPAD_DOWN, 100ms, 200ms);
                continue;
            }
            m_player.press(BUTTON_A);
            wait_until_gone(Screen::YES_NO, 1500ms);
        }
        forget_text();
        m_screen_since = current_time();
    }


    //  ----------------------------------------------------------------- menus
    bool wait_until_gone(Screen screen, Milliseconds longest){
        const WallClock deadline = current_time() + longest;
        while (current_time() < deadline){
            const VideoSnapshot frame = m_player.look();
            if (read_screen(*frame.frame, m_story.game).screen != screen){
                return true;
            }
            m_player.wait(60ms);
        }
        return false;
    }
    //  The cursor of a menu to "place" (0 1 / 2 3), and seen there. False: the
    //  menu went away, or does not react.
    bool choose(Screen menu, int place){
        for (size_t c = 0; c < 16; c++){
            const VideoSnapshot frame = m_player.look();
            const Picture picture = read_screen(*frame.frame, m_story.game);
            if (picture.screen != menu){
                return false;
            }
            if (picture.cursor < 0){
                m_player.wait(80ms);
            }else if ((picture.cursor & 1) != (place & 1)){
                m_story.dpad(place & 1 ? DPAD_RIGHT : DPAD_LEFT, 100ms, 200ms);
            }else if ((picture.cursor & 2) != (place & 2)){
                m_story.dpad(place & 2 ? DPAD_DOWN : DPAD_UP, 100ms, 200ms);
            }else{
                return true;
            }
        }
        return false;
    }

    End on_action_menu(const ImageViewRGB32& frame){
        look_at_names(frame);
        m_sent = 0;     //  One is out. (Each next one lies further down the party: more tries.)
        if (m_set.plan == Plan::RUN && m_no_escape){
            return End::NO_ESCAPE;
        }
        if (m_set.plan == Plan::RUN && m_tries >= 10){
            return End::NO_ESCAPE;
        }
        if (m_set.plan == Plan::CATCH && m_thrown >= m_set.balls){
            return End::NOT_CAUGHT;
        }
        if (m_set.plan == Plan::FIGHT && m_set.turns > 0 && m_turns >= m_set.turns){
            return End::TURNS;
        }
        if (std::abs(m_foe_hp - m_foe_hp_before) > 0.01){
            m_foe_hp_before = m_foe_hp;
            m_turn_of_damage = m_turns;
        }
        if (m_set.plan == Plan::FIGHT && m_turns >= m_turn_of_damage + TURNS_FOR_NOTHING){
            return End::NO_DAMAGE;
        }
        const int place = m_set.plan == Plan::RUN ? 3 : m_set.plan == Plan::CATCH ? 1 : 0;
        if (!choose(Screen::ACTION_MENU, place)){
            return End::GOES_ON;
        }
        m_player.press(BUTTON_A, 100ms);
        if (!wait_until_gone(Screen::ACTION_MENU, 1500ms)){
            return End::GOES_ON;        //  The press got lost: once more.
        }
        forget_text();
        m_last_slot = -1;
        if (m_set.plan == Plan::RUN){
            m_tries++;
        }
        return m_set.plan == Plan::CATCH ? throw_ball() : End::GOES_ON;
    }

    End on_fight_menu(const ImageViewRGB32& frame){
        if (m_set.plan != Plan::FIGHT){
            m_player.press(BUTTON_B);
            return End::GOES_ON;
        }
        //  The one for this turn, or the next of them that can be used.
        const size_t turn = std::min(m_turns, m_set.moves.size() - 1);
        int slot = -1;
        for (size_t c = 0; c < m_set.moves.size() && slot < 0; c++){
            const int move = m_set.moves[(turn + c) % m_set.moves.size()];
            if (!m_blocked[move]){
                slot = move;
            }
        }
        if (slot < 0){
            return End::NO_MOVE;
        }
        static const Letters PLACES[] = {Letters::MOVE_1, Letters::MOVE_2, Letters::MOVE_3, Letters::MOVE_4};
        const std::vector<uint8_t> name = StoryBattleScreen::letters_look(frame, PLACES[slot], m_story.game);
        if (std::count(name.begin(), name.end(), (uint8_t)1) < 12){
            block(slot, "is not there: that place is empty");
            return End::GOES_ON;
        }
        if (!choose(Screen::FIGHT_MENU, slot)){
            return End::GOES_ON;
        }
        const VideoSnapshot chosen = m_player.look();
        int left = 0;
        int most = 0;
        if (StoryBattleScreen::read_pp_color(*chosen.frame) == StoryBattleScreen::PpColor::EMPTY &&
            m_story.game == StoryGame::EMERALD
        ){
            block(slot, "has no PP left");
            return End::GOES_ON;
        }
        if (m_story.game == StoryGame::RUBY_SAPPHIRE &&
            StoryBattleScreen::read_pp_numbers(*chosen.frame, left, most) && left == 0
        ){
            block(slot, "has no PP left");
            return End::GOES_ON;
        }
        m_player.press(BUTTON_A, 100ms);
        if (!wait_until_gone(Screen::FIGHT_MENU, 1500ms)){
            //  A lost press, or a double battle asks which foe: A once more
            //  takes the one that it points at.
            return End::GOES_ON;
        }
        forget_text();
        m_last_slot = slot;
        m_turns++;
        return End::GOES_ON;
    }


    //  ------------------------------------------------------------------- bag
    std::string bag_line(const ImageViewRGB32& frame, int row) const{
        const bool emerald = m_story.game == StoryGame::EMERALD;
        //  Dark letters in Emerald, white ones in Ruby and Sapphire. The number
        //  of them is right of the name.
        const ImageViewRGB32 part = game_part(
            frame, emerald ? gba_box(119, 16 + 16 * row, 88, 16) : gba_box(114, 16 + 16 * row, 94, 16)
        );
        const ImageRGB32 letters = emerald
            ? to_blackwhite_rgb32_range(part, true, combine_rgb(0, 0, 0), combine_rgb(150, 150, 150))
            : to_blackwhite_rgb32_range(part, true, combine_rgb(225, 225, 214), combine_rgb(255, 255, 255));
        return on_one_line(OCR::ocr_read(Language::English, letters, OCR::PageSegMode::SINGLE_LINE));
    }
    bool wait_for_bag(bool open, Milliseconds longest){
        const WallClock deadline = current_time() + longest;
        while (true){
            const VideoSnapshot frame = m_player.look();
            if (bag_list_shown(*frame.frame) == open){
                return true;
            }
            if (current_time() >= deadline){
                return false;
            }
            m_player.wait(60ms);
        }
    }
    End leave_bag(End end){
        for (size_t c = 0; c < 6; c++){
            const VideoSnapshot frame = m_player.look();
            if (read_screen(*frame.frame, m_story.game).screen == Screen::ACTION_MENU){
                break;
            }
            m_player.press(BUTTON_B, 900ms);
        }
        return end;
    }

    //  The bag is opening: to the wanted ball by its name, and USE.
    End throw_ball(){
        if (!wait_for_bag(true, seconds(5))){
            //  The menu was perhaps not ready for the A.
            if (++m_no_bag < 3){
                return End::GOES_ON;
            }
            m_why = "The bag was not seen to open.";
            return leave_bag(End::NO_BALL);
        }
        m_no_bag = 0;
        m_player.wait(400ms);

        //  The pocket of the balls: the bag opens where it was the last time.
        std::vector<std::string> lines;
        std::vector<std::string> there;     //  Every ball seen in the list.
        const auto read_lines = [&]{
            const VideoSnapshot frame = m_player.look();
            lines.clear();
            for (int row = 0; row < BAG_LIST_ROWS; row++){
                lines.emplace_back(ball_of_line(bag_line(*frame.frame, row)));
                if (!lines.back().empty() && std::find(there.begin(), there.end(), lines.back()) == there.end()){
                    there.emplace_back(lines.back());
                }
                if (row == 1 && lines[0].empty() && lines[1].empty()){
                    return false;
                }
            }
            return true;
        };
        bool found = read_lines();
        for (size_t c = 0; c < 6 && !found; c++){
            m_story.dpad(DPAD_RIGHT, 100ms, 700ms);
            found = read_lines();
        }
        if (!found){
            m_why = "No balls were seen in the bag.";
            return leave_bag(End::NO_BALL);
        }

        //  To its line. A list longer than the screen moves under the cursor (in
        //  Emerald the cursor stays in the middle then): the lines are read again
        //  after each press. One that is not seen is looked for down to the last
        //  line (CLOSE BAG), then up to the first.
        bool up = false;
        for (size_t c = 0; c < 40; c++){
            const VideoSnapshot frame = m_player.look();
            const int row = bag_list_cursor(*frame.frame);
            if (row < 0){
                m_player.wait(150ms);
                continue;
            }
            const auto line = std::find(lines.begin(), lines.end(), m_set.ball);
            if (line == lines.end()){
                up |= lines.back().empty();
                const std::vector<std::string> before = lines;
                m_story.dpad(up ? DPAD_UP : DPAD_DOWN, 100ms, 250ms);
                read_lines();
                if (up && row == 0 && lines == before){
                    break;
                }
                continue;
            }
            const int want = (int)(line - lines.begin());
            if (row != want){
                m_story.dpad(row < want ? DPAD_DOWN : DPAD_UP, 100ms, 250ms);
                read_lines();
                continue;
            }
            //  Its name once more, from the line that A takes.
            if (ball_of_line(bag_line(*frame.frame, row)) != m_set.ball){
                break;
            }
            m_player.press(BUTTON_A, 500ms);
            m_player.press(BUTTON_A, 500ms);        //  USE is the first of its small menu.
            if (wait_for_bag(false, seconds(4))){
                m_thrown++;
                forget_text();
                //  The game draws the battle menu once more before the text of
                //  the ball, and takes nothing there.
                const WallClock deadline = current_time() + seconds(3);
                while (current_time() < deadline){
                    const VideoSnapshot battle = m_player.look();
                    if (read_screen(*battle.frame, m_story.game).screen == Screen::TEXT){
                        break;
                    }
                    m_player.wait(60ms);
                }
                return End::GOES_ON;
            }
            m_why = "The bag stayed open.";
            return leave_bag(End::NO_BALL);
        }
        m_why = "It is not in the bag. The balls there:";
        std::string names;
        for (const std::string& ball : there){
            names += (names.empty() ? " " : ", ") + ball;
        }
        m_why += names.empty() ? std::string(" none.") : names + ".";
        return leave_bag(End::NO_BALL);
    }


    //  ------------------------------------------- the party, and after a battle
    End on_nothing(const ImageViewRGB32& frame, Screen screen, WallClock now){
        const WallDuration shown = now - m_nothing_since;
        if (!m_seen){
            if (shown > 1500ms && (screen != Screen::OTHER || read_battle_screen(frame) == BattleScreen::PARTY)){
                return End::NO_BATTLE;
            }
            return now - m_change > seconds(8) ? End::NO_BATTLE : End::GOES_ON;
        }
        if (shown > 400ms && read_battle_screen(frame) == BattleScreen::PARTY){
            //  The own one fainted. (Before the white text box: the party has one.)
            if (!m_set.send_next && m_set.plan == Plan::FIGHT){
                return End::NEXT_POKEMON;
            }
            if (++m_sent > 12){
                m_story.fail("The party does not send out another Pokemon");
            }
            //  B closes what the one before this answered ("no energy left").
            m_player.press(BUTTON_B, 640ms);
            m_story.dpad(DPAD_DOWN, 160ms, 320ms);
            m_player.press(BUTTON_A, 640ms);
            m_player.press(BUTTON_A, 1500ms);
            m_change = current_time();
            m_nothing_since = m_change;
            m_black = false;
            std::fill(std::begin(m_blocked), std::end(m_blocked), false);
            return End::GOES_ON;
        }
        if (screen == Screen::WHITE_TEXT || screen == Screen::WHITE_YES_NO){
            //  Somebody speaks: the field is back.
            return shown > 500ms ? End::OVER : End::GOES_ON;
        }
        //  Black after the battle, then a picture without the text box: the
        //  field. (After a catch the page of the POKeDEX comes, and the question
        //  for a name: START tells the field.)
        if (m_black && !m_caught){
            return shown > 1200ms ? End::OVER : End::GOES_ON;
        }
        if (m_caught){
            if (shown > 2500ms){
                if (start_opens(m_player)){
                    return End::OVER;
                }
                m_player.press(BUTTON_B, 400ms);
                m_nothing_since = current_time();
            }
            return End::GOES_ON;
        }
        //  The black was not seen, or a button that went wrong opened the bag or
        //  the party: B leaves those, and does nothing in the field.
        if (shown > 4000ms && !m_tried_b){
            m_tried_b = true;
            m_player.press(BUTTON_B);
            m_nothing_since = current_time();
            return End::GOES_ON;
        }
        return m_tried_b && shown > 2500ms ? End::OVER : End::GOES_ON;
    }


private:
    Player& m_player;
    Story& m_story;
    const Settings m_set;

    Screen m_screen = Screen::OTHER;
    WallClock m_change;             //  the last time that something went on
    WallClock m_screen_since;
    WallClock m_nothing_since;      //  no part of a battle since then
    WallClock m_last_press;
    bool m_seen = false;
    bool m_black = false;
    bool m_tried_b = false;

    std::vector<uint8_t> m_look;
    std::vector<uint8_t> m_read_look;
    WallClock m_look_since;
    std::string m_text;
    Kind m_kind = Kind::OTHER;
    std::vector<std::string> m_texts;

    std::string m_foe;
    std::string m_own;
    std::vector<uint8_t> m_foe_look;
    std::vector<uint8_t> m_own_look;
    int m_foe_level = 0;
    int m_own_level = 0;
    double m_foe_hp = -1;
    double m_foe_hp_before = -1;
    size_t m_turn_of_damage = 0;
    double m_own_hp = -1;

    size_t m_turns = 0;
    int m_last_slot = -1;
    bool m_blocked[4] = {false, false, false, false};
    std::string m_why;
    size_t m_tries = 0;
    size_t m_thrown = 0;
    size_t m_no_bag = 0;
    size_t m_fainted = 0;
    size_t m_sent = 0;              //  tries to send out the next one
    bool m_no_escape = false;
    bool m_not_wild = false;
    bool m_escaped = false;
    bool m_foe_down = false;
    bool m_beaten = false;
    bool m_lost = false;
    bool m_caught = false;
};


//  Empty: this was a battle. Else why nothing was done.
std::string why_no_battle(Player& player){
    const VideoSnapshot frame = player.look();
    if (read_battle_screen(*frame.frame) == BattleScreen::PARTY){
        return
            "The list of your Pokemon is on the screen. When one fainted, pick the next one by hand (UP, DOWN and A, then "
            "SEND OUT), then call this again.";
    }
    switch (what_is_shown(*frame.frame, player.game())){
    case Shown::WORDS:
        return "Somebody speaks, and no battle came yet: next_text goes on to it.";
    case Shown::QUESTION:
        return "The game asks a question first: answer it (UP, DOWN and A; B declines).";
    default:
        return NO_BATTLE_CAME;
    }
}
std::string fainted_text(const Battle& battle){
    return battle.fainted() == 0
        ? std::string()
        : " " + std::to_string(battle.fainted()) + " of your Pokemon fainted.";
}
//  The battle is over: how, and what is there now.
std::string over_text(Player& player, const Battle& battle){
    std::string ret;
    if (battle.lost()){
        ret = "The battle is lost: no Pokemon is left. The player wakes up at the last Pokemon Center, or at home, and half of the money is gone.";
    }else if (battle.caught()){
        ret = "Caught it (" + std::to_string(battle.thrown()) + (battle.thrown() == 1 ? " ball" : " balls") + " thrown). It got no nickname.";
    }else if (battle.escaped()){
        ret = "The battle is over: somebody got away.";
    }else if (battle.won() || battle.foe_down()){
        ret = "The battle is won.";
    }else{
        ret = "The battle is over.";
    }
    ret += fainted_text(battle);
    switch (player.shown()){
    case Shown::WORDS:
    case Shown::QUESTION:
        return ret + " Somebody speaks now: next_text.";
    case Shown::BATTLE:
        return ret + " The next battle has begun already.";
    default:
        return ret;
    }
}
//  Where the AI has to go on by itself.
std::string battle_waits(const Battle& battle, Battle::End end){
    switch (end){
    case Battle::End::NEXT_POKEMON:
        return
            "Your Pokemon fainted. The game asks for the next one (in a wild battle first with YES and NO: NO tries to run): "
            "pick it with UP, DOWN and A, then SEND OUT.";
    case Battle::End::QUESTION:
        return
            "The game asks: \"" + battle.text() + "\". It was not answered: UP, DOWN and A, or B for NO. For a new move, YES "
            "leads to the list of moves, and A there forgets the one with the cursor for good; NO asks whether to stop "
            "learning it. Then go on with the same tool.";
    case Battle::End::MOVE_LIST:
        return
            "The list of moves is open: UP and DOWN go to the move to forget for good, A takes it. B gives up the new move "
            "(the last one of the list). Then go on with the same tool.";
    case Battle::End::NO_ESCAPE:
        return "There is no way out of this battle: a trainer's, or this Pokemon does not let go. Fight it, or catch it when it is wild.";
    default:
        break;
    }
    return "The battle goes on.";
}

PlayResult fight(Player& player, const Battle::Settings& how){
    Battle battle(player, how);
    const Battle::End end = battle.play();
    switch (end){
    case Battle::End::NO_BATTLE:
        return refused(why_no_battle(player));
    case Battle::End::OVER:
        return says(over_text(player, battle) + battle.report());
    case Battle::End::TURNS:
        return says(
            "Played " + std::to_string(battle.turns()) + (battle.turns() == 1 ? " turn" : " turns") +
            ". The battle menu is on the screen." + fainted_text(battle) + battle.report()
        );
    case Battle::End::NO_MOVE:
        return refused(
            "None of these moves can be used. " + battle.why() + " The list of moves is on the screen: call fight with "
            "other places, or B leads back to the battle menu." + battle.report()
        );
    case Battle::End::NO_DAMAGE:
        return refused(
            "The HP of the foe did not change for " + std::to_string(Battle::TURNS_FOR_NOTHING) + " turns: these moves do "
            "not hurt it. The battle menu is on the screen: call fight with others, or change the Pokemon." + battle.report()
        );
    default:
        return says(battle_waits(battle, end) + battle.report());
    }
}

PlayResult run_away(Player& player){
    Battle::Settings how;
    how.plan = Battle::Plan::RUN;
    Battle battle(player, how);
    const Battle::End end = battle.play();
    switch (end){
    case Battle::End::NO_BATTLE:
        return refused(why_no_battle(player));
    case Battle::End::OVER:
        return says(over_text(player, battle));
    case Battle::End::NO_ESCAPE:
        return refused(battle_waits(battle, end) + battle.report());
    default:
        return says(battle_waits(battle, end) + battle.report());
    }
}

PlayResult catch_pokemon(Player& player, const std::string& ball, size_t most){
    Battle::Settings how;
    how.plan = Battle::Plan::CATCH;
    how.ball = ball;
    how.balls = most;
    Battle battle(player, how);
    const Battle::End end = battle.play();
    const std::string thrown =
        " (" + std::to_string(battle.thrown()) + (battle.thrown() == 1 ? " ball" : " balls") + " thrown).";
    switch (end){
    case Battle::End::NO_BATTLE:
        return refused(why_no_battle(player));
    case Battle::End::OVER:
        return battle.caught()
            ? says(over_text(player, battle))
            : refused("Not caught" + thrown + " " + over_text(player, battle) + battle.report());
    case Battle::End::NO_BALL:
        return refused("No " + ball + " was thrown now" + thrown + " " + battle.why() + " The battle goes on." + battle.report());
    case Battle::End::NOT_CAUGHT:
        return refused("Not caught yet" + thrown + " The battle goes on." + battle.report());
    case Battle::End::NOT_WILD:
        return refused("This Pokemon belongs to a trainer: it cannot be caught. Fight.");
    default:
        return says(battle_waits(battle, end) + thrown + battle.report());
    }
}


////////////////////////////////////////////////////////////////////////////////
//  Walking.

StoryTile beside(const StoryTile& tile, DpadPosition direction, int tiles = 1){
    return StoryTile{tile.map, tile.x + dpad_x(direction) * tiles, tile.y + dpad_y(direction) * tiles};
}

//  Where the AutoStories walk, from the steps of their stories: which tile can be
//  reached from which one. A StoryTile's map is here the one of the map data.
class Roads{
public:
    struct Road{
        int from = -1;
        int to = -1;
        DpadPosition direction = DPAD_NONE;
        RunKind kind = RunKind::WALK;
        bool warp = false;      //  A door, stairs or a cave: "end" says how.
        LegEnd end = LegEnd::STOP;
    };

    Roads(const MapSet& maps, const std::vector<const StoryScript*>& scripts)
        : m_maps(maps)
    {
        for (const StoryScript* script : scripts){
            add(*script);
        }
        add_ways_out();
        for (size_t c = 0; c < m_maps.map_count; c++){
            m_around.emplace_back((size_t)m_maps.maps[c].width * m_maps.maps[c].height, false);
        }
        for (const StoryTile& tile : m_tiles){
            const PokemonFRLG::AutoStoryMaps::Map& map = m_maps.maps[tile.map];
            for (int y = std::max(tile.y - AROUND, 0); y <= std::min(tile.y + AROUND, (int)map.height - 1); y++){
                for (int x = std::max(tile.x - AROUND, 0); x <= std::min(tile.x + AROUND, (int)map.width - 1); x++){
                    m_around[(size_t)tile.map][(size_t)(y * (int)map.width + x)] = true;
                }
            }
        }
    }

    const MapSet& maps() const{ return m_maps; }
    const char* map_name(int map) const{ return m_maps.maps[map].name; }
    int map_of(const std::string& name) const{
        for (size_t c = 0; c < m_maps.map_count; c++){
            if (name == m_maps.maps[c].name){
                return (int)c;
            }
        }
        return -1;
    }
    //  A tile over the border of its map: on the map that joins on there.
    //  Unknown if none does.
    StoryTile on_its_map(const StoryTile& tile) const{
        if (inside(tile)){
            return tile;
        }
        const PokemonFRLG::AutoStoryMaps::Map& map = m_maps.maps[tile.map];
        for (size_t c = 0; c < map.neighbors; c++){
            const PokemonFRLG::AutoStoryMaps::Neighbor& next = m_maps.neighbors[map.first_neighbor + c];
            const StoryTile there{next.map, tile.x - next.x, tile.y - next.y};
            if (inside(there)){
                return there;
            }
        }
        return StoryTile();
    }

    size_t size() const{ return m_tiles.size(); }
    size_t road_count() const{ return m_road_count; }
    size_t warp_count() const{ return m_warp_count; }
    const StoryTile& tile(int index) const{ return m_tiles[(size_t)index]; }
    int find(const StoryTile& tile) const{
        const auto place = m_index.find(key(tile));
        return place == m_index.end() ? -1 : place->second;
    }
    //  Not further away from the ways than that: all of a room, but not the sea and
    //  the rock at the end of a map, where nobody stands.
    bool around(const StoryTile& tile) const{
        return m_around[(size_t)tile.map][(size_t)(tile.y * (int)m_maps.maps[tile.map].width + tile.x)];
    }
    //  From here to the nearest tile of its map on the ways, counted as walked.
    int distance(const StoryTile& from, int* nearest = nullptr) const{
        int least = INT_MAX;
        for (size_t c = 0; c < m_tiles.size(); c++){
            const int tiles = std::abs(m_tiles[c].x - from.x) + std::abs(m_tiles[c].y - from.y);
            if (m_tiles[c].map == from.map && tiles < least){
                least = tiles;
                if (nearest != nullptr){
                    *nearest = (int)c;
                }
            }
        }
        return least;
    }
    bool has_map(int map) const{
        return std::any_of(m_tiles.begin(), m_tiles.end(), [map](const StoryTile& tile){ return tile.map == map; });
    }

    //  The shortest way to one of the tiles that "there" takes. Empty: none, or
    //  "from" is one.
    std::vector<Road> way(int from, const std::function<bool(const StoryTile&)>& there) const{
        //  A tile that takes away who steps on it can only be left by that
        //  warp, unless the player came out there: two states for each tile.
        const size_t states = 2 * m_tiles.size();
        std::vector<int> cost(states, INT_MAX);
        std::vector<Road> came(states);
        std::vector<int> before(states, -1);
        using Entry = std::pair<int, int>;
        std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
        const int start = 2 * from + 1;
        cost[(size_t)start] = 0;
        open.emplace(0, start);
        while (!open.empty()){
            const Entry entry = open.top();
            open.pop();
            const int state = entry.second;
            if (entry.first > cost[(size_t)state]){
                continue;
            }
            const int at = state / 2;
            const bool came_out = state % 2 == 1;
            if (at != from && there(tile(at))){
                std::vector<Road> ret;
                for (int c = state; before[(size_t)c] >= 0; c = before[(size_t)c]){
                    ret.emplace_back(came[(size_t)c]);
                }
                std::reverse(ret.begin(), ret.end());
                return ret;
            }
            for (const Road& road : m_roads[(size_t)at]){
                if (!came_out && !road.warp && m_takes_away[(size_t)at]){
                    continue;
                }
                const int next = 2 * road.to + (road.warp ? 1 : 0);
                const int price = entry.first + (
                    road.warp ? 5 : road.kind == RunKind::JUMP ? 2 : road.kind == RunKind::CHECKED ? 3 : 1
                ) + (rock_at(tile(road.to)) ? 30 : 0);
                if (price < cost[(size_t)next]){
                    cost[(size_t)next] = price;
                    came[(size_t)next] = road;
                    before[(size_t)next] = state;
                    open.emplace(price, next);
                }
            }
        }
        return {};
    }

    //  A rock that ROCK SMASH breaks: it is back each time the player comes in.
    bool rock_at(const StoryTile& tile) const{
        const std::string map = map_name(tile.map);
        return (map == "Rusturf Tunnel" && tile.x == 24 && tile.y == 5) || (map == "Route 111" && tile.x == 19 && tile.y == 100);
    }

private:
    bool inside(const StoryTile& tile) const{
        return tile.known() && tile.x >= 0 && tile.y >= 0 &&
            tile.x < m_maps.maps[tile.map].width && tile.y < m_maps.maps[tile.map].height;
    }
    static uint32_t key(const StoryTile& tile){
        return ((uint32_t)tile.map << 20) | ((uint32_t)tile.x << 10) | (uint32_t)tile.y;
    }
    int index_of(const StoryTile& tile){
        const auto result = m_index.emplace(key(tile), (int)m_tiles.size());
        if (result.second){
            m_tiles.emplace_back(tile);
            m_roads.emplace_back();
            m_takes_away.emplace_back(false);
        }
        return result.first->second;
    }
    void join(const Road& road){
        for (const Road& known : m_roads[(size_t)road.from]){
            if (known.warp == road.warp && known.direction == road.direction && (known.to == road.to || road.warp)){
                return;
            }
        }
        m_roads[(size_t)road.from].emplace_back(road);
        (road.warp ? m_warp_count : m_road_count)++;
    }

    void add(const StoryScript& script){
        //  The maps by the numbers of this story.
        std::vector<int> maps;
        for (size_t c = 0; c < script.map_name_count; c++){
            maps.emplace_back(map_of(script.map_names[c]));
        }
        const auto start_of = [&](const StoryLeg& leg){
            const int map = leg.start_map < maps.size() ? maps[leg.start_map] : -1;
            return map < 0 ? StoryTile() : on_its_map(StoryTile{map, leg.start_x, leg.start_y});
        };

        std::vector<StoryTile> ends(script.leg_count);
        for (size_t c = 0; c < script.leg_count; c++){
            const StoryLeg& leg = script.legs[c];
            StoryTile at = start_of(leg);
            for (uint16_t r = 0; r < leg.run_count && at.known(); r++){
                const StoryRun& run = script.leg_runs(leg)[r];
                const bool jump = run.kind == RunKind::JUMP;
                for (uint16_t k = 0; k < run.count && at.known(); k++){
                    const StoryTile next = on_its_map(beside(at, run.direction, jump ? 2 : 1));
                    if (next.known()){
                        Road road;
                        road.from = index_of(at);
                        road.to = index_of(next);
                        road.direction = run.direction;
                        road.kind = jump ? RunKind::JUMP : run.kind == RunKind::CHECKED ? RunKind::CHECKED : RunKind::WALK;
                        join(road);
                        if (!jump){
                            std::swap(road.from, road.to);
                            road.direction = opposite(run.direction);
                            join(road);
                        }
                    }
                    at = next;
                }
            }
            ends[c] = at;
        }

        //  Where a warp comes out: where the walk right after it starts.
        const PokemonFRLG::StoryStep* before = nullptr;
        for (size_t s = 0; s < script.segment_count; s++){
            for (size_t c = 0; c < script.segments[s].step_count; c++){
                const PokemonFRLG::StoryStep& step = script.step(script.segments[s], c);
                if (before != nullptr && step.type == StepType::WALK){
                    const StoryLeg& leg = script.leg(before->leg);
                    const StoryTile from = ends[(size_t)before->leg];
                    const StoryTile to = start_of(script.leg(step.leg));
                    if ((leg.end == LegEnd::WARP_PUSH || leg.end == LegEnd::WARP_STEP) && from.known() && to.known()){
                        Road road;
                        road.from = index_of(from);
                        road.to = index_of(to);
                        road.direction = leg.end == LegEnd::WARP_PUSH
                            ? leg.push : script.leg_runs(leg)[leg.run_count - 1].direction;
                        road.warp = true;
                        road.end = leg.end;
                        join(road);
                        if (leg.end == LegEnd::WARP_STEP){
                            m_takes_away[(size_t)road.from] = true;
                        }
                    }
                }
                before = step.type == StepType::WALK ? &step : nullptr;
            }
        }
    }

    //  Doors that the stories take in one direction only, or with a scene behind
    //  them (warp_events in data/maps/*/map.json of pret/pokeemerald).
    void add_ways_out(){
        struct Door{
            const char* from;
            int x;
            int y;
            DpadPosition direction;
            const char* to;
            int to_x;
            int to_y;
        };
        static const Door DOORS[] = {
            {"Rusturf Tunnel",                          29, 16, DPAD_DOWN,  "Verdanturf Town",                          8, 2},
            {"Rustboro City Devon Corp 1F",             5, 8,   DPAD_DOWN,  "Rustboro City",                            11, 17},
            {"Route 104 Mr Brineys House",              5, 8,   DPAD_DOWN,  "Route 104",                                17, 51},
            {"Slateport City Oceanic Museum 1F",        9, 8,   DPAD_DOWN,  "Slateport City",                           30, 27},
            {"Route 112 Cable Car Station",             6, 11,  DPAD_DOWN,  "Route 112",                                28, 28},
            {"Lavaridge Town Gym 1F",                   13, 18, DPAD_DOWN,  "Lavaridge Town",                           5, 16},
            {"Littleroot Town Brendans House 2F",       7, 2,   DPAD_UP,    "Littleroot Town Brendans House 1F",        8, 3},
            {"Littleroot Town",                         5, 9,   DPAD_UP,    "Littleroot Town Brendans House 1F",        8, 8},
            {"Littleroot Town",                         14, 9,  DPAD_UP,    "Littleroot Town Mays House 1F",            2, 8},
            {"Littleroot Town",                         7, 17,  DPAD_UP,    "Littleroot Town Professor Birchs Lab",     6, 12},
            {"Petalburg City",                          7, 6,   DPAD_UP,    "Petalburg City Wallys House",              3, 7},
        };
        for (const Door& door : DOORS){
            Road road;
            const int from = map_of(door.from);
            const int to = map_of(door.to);
            road.from = from < 0 ? -1 : find(StoryTile{from, door.x, door.y});
            road.to = to < 0 ? -1 : find(StoryTile{to, door.to_x, door.to_y});
            if (road.from < 0 || road.to < 0){
                continue;       //  (Ruby and Sapphire: only the training places.)
            }
            road.direction = door.direction;
            road.warp = true;
            road.end = LegEnd::WARP_PUSH;
            join(road);
        }
    }

private:
    static constexpr int AROUND = 10;
    const MapSet& m_maps;
    std::vector<StoryTile> m_tiles;
    std::vector<std::vector<bool>> m_around;
    std::vector<std::vector<Road>> m_roads;
    std::vector<bool> m_takes_away;
    std::unordered_map<uint32_t, int> m_index;
    size_t m_road_count = 0;
    size_t m_warp_count = 0;
};

const Roads& roads_of(StoryGame game){
    if (game == StoryGame::RUBY_SAPPHIRE){
        static const Roads RUBY_SAPPHIRE(LevelTrainerMapsDataRS::MAP_SET, {&LevelTrainerDataRS::story_RS()});
        return RUBY_SAPPHIRE;
    }
    static const Roads EMERALD(
        AutoStoryMapsData::MAP_SET,
        {&AutoStoryData::story_TREECKO(), &AutoStoryData::story_TORCHIC(), &AutoStoryData::story_MUDKIP()}
    );
    return EMERALD;
}


//  Where the nurse is asked, in every Pokemon Center: under the counter.
constexpr int NURSE_X = 7;
constexpr int NURSE_Y = 4;
bool is_center(const std::string& map){
    static const std::string END = "Pokemon Center 1F";
    return map.size() > END.size() && map.compare(map.size() - END.size(), END.size(), END) == 0;
}


//  A way through the roads as legs of a story, one for each map.
struct Route{
    std::vector<StoryRun> runs;
    std::vector<StoryLeg> legs;
    size_t steps = 0;
    //  A rock stops it: smash it first, in this direction.
    DpadPosition rock = DPAD_NONE;
};
Route route_of(const Roads& roads, const std::vector<Roads::Road>& way){
    Route ret;
    bool new_leg = true;
    StoryTile at;
    for (size_t c = 0; c < way.size(); c++){
        const Roads::Road& road = way[c];
        if (new_leg){
            at = roads.tile(road.from);
            StoryLeg leg{};
            leg.name = roads.map_name(at.map);
            leg.first_run = (uint32_t)ret.runs.size();
            leg.start_facing = DPAD_NONE;
            leg.push = DPAD_NONE;
            leg.face = DPAD_NONE;
            leg.end = LegEnd::STOP;
            leg.start_map = (uint16_t)at.map;
            leg.start_x = (uint8_t)at.x;
            leg.start_y = (uint8_t)at.y;
            ret.legs.emplace_back(leg);
            new_leg = false;
        }
        StoryLeg& leg = ret.legs.back();
        if (road.warp){
            leg.end = road.end;
            leg.push = road.direction;
            new_leg = true;
            continue;
        }
        //  (Right in front of the player it was smashed before this, or the walk
        //  will say that it does not go on.)
        if (c > 0 && roads.rock_at(roads.tile(road.to))){
            ret.rock = road.direction;
            break;
        }
        if (leg.run_count > 0 && ret.runs.back().direction == road.direction && ret.runs.back().kind == road.kind){
            ret.runs.back().count++;
        }else{
            StoryRun run{};
            run.direction = road.direction;
            run.count = 1;
            run.kind = road.kind;
            ret.runs.emplace_back(run);
            leg.run_count++;
        }
        ret.steps += road.kind == RunKind::JUMP ? 2 : 1;
        //  Over the border: a new leg, counted on the map that joins on.
        new_leg = roads.tile(road.to).map != at.map;
    }
    return ret;
}


//  So many tiles beside the ways that are known, the player is walked to them.
constexpr int NEAR_ENOUGH = 6;

//  Where the player stands, from the picture alone: compared with every tile of
//  the maps. (PokemonFRLG_AutoStoryPlace.h does this around an expected tile. For
//  all of them, what is beyond the end of a map counts too: a corner of a small
//  room would fit nearly every picture.)

//  The brightness of a map and of what joins on to it, in cells of 8 x 8 pixels,
//  four for a tile, with half a screen around it. Below 0: not known.
class Shades{
public:
    //  The player's tile is column 7 of the 15 on the screen, row 5 of the 11, the
    //  first of which is half on it.
    static constexpr int LEFT = 7;
    static constexpr int UP = 5;
    static constexpr int COLUMNS = 30;
    static constexpr int ROWS = 20;
    using Seen = std::array<int, (size_t)COLUMNS * ROWS>;

    Shades(const MapSet& maps, size_t map)
        : m_width(((int)maps.maps[map].width + 2 * LEFT) * 2)
        , m_room(room(maps.maps[map]))
        , m_cells((size_t)m_width * ((size_t)maps.maps[map].height + 2 * UP) * 2, -1)
    {
        struct Placed{
            size_t map;
            int x;
            int y;
        };
        std::vector<bool> placed(maps.map_count, false);
        std::vector<Placed> all{{map, 0, 0}};
        placed[map] = true;
        const int height = (int)(m_cells.size() / (size_t)m_width);
        for (size_t c = 0; c < all.size(); c++){
            const Placed at = all[c];
            const PokemonFRLG::AutoStoryMaps::Map& from = maps.maps[at.map];
            for (int y = 0; y < (int)from.height; y++){
                for (int x = 0; x < (int)from.width; x++){
                    const int cell_x = (at.x + x + LEFT) * 2;
                    const int cell_y = (at.y + y + UP) * 2;
                    if (cell_x < 0 || cell_x >= m_width || cell_y < 0 || cell_y >= height){
                        continue;
                    }
                    const size_t tile = maps.tiles[from.first_tile + (size_t)(y * (int)from.width + x)];
                    for (int k = 0; k < 4; k++){
                        int16_t& cell = m_cells[(size_t)((cell_y + k / 2) * m_width + cell_x + k % 2)];
                        if (c == 0 || cell < 0){
                            cell = maps.shades[tile][k];
                        }
                    }
                }
            }
            for (size_t n = 0; n < from.neighbors; n++){
                const PokemonFRLG::AutoStoryMaps::Neighbor& next = maps.neighbors[from.first_neighbor + n];
                if (!placed[next.map]){
                    placed[next.map] = true;
                    all.push_back({next.map, at.x + next.x, at.y + next.y});
                }
            }
        }
    }

    //  How well the screen fits with the player on (x, y): the correlation of the
    //  two, which does not mind a capture card that is brighter. -1: not enough.
    double fit(const Seen& seen, int x, int y) const{
        Sums known;
        Sums beyond;
        for (int row = 0; row < ROWS; row++){
            const int16_t* cells = &m_cells[(size_t)((2 * y + row + 1) * m_width + 2 * x)];
            const int* screen = &seen[(size_t)(row * COLUMNS)];
            for (int column = 0; column < COLUMNS; column++){
                if (screen[column] >= 0){
                    (cells[column] < 0 ? beyond : known).add(screen[column], std::max<int>(cells[column], 0));
                }
            }
        }
        if (known.n < COLUMNS * ROWS * (m_room ? 1 : 2) / 5){
            return -1;
        }
        const double ret = known.correlation();
        if (!m_room){
            //  Rock, trees or water, but never black.
            return beyond.n >= 60 && beyond.a < 24 * beyond.n ? -1 : ret;
        }
        //  Black around it as well. (Both: small rooms are much alike in black.)
        known += beyond;
        return std::min(ret, known.correlation());
    }

    //  The same without the cells that fit worst, 3 of 20: people stand there.
    double fit_without_people(const Seen& seen, int x, int y) const{
        std::vector<Cell> known;
        std::vector<Cell> all;
        for (size_t c = 0; c < seen.size(); c++){
            const int shade = m_cells[(size_t)((2 * y + (int)c / COLUMNS + 1) * m_width + 2 * x + (int)c % COLUMNS)];
            if (seen[c] >= 0 && shade >= 0){
                known.push_back({seen[c], shade});
            }
            if (seen[c] >= 0 && (shade >= 0 || m_room)){
                all.push_back({seen[c], std::max(shade, 0)});
            }
        }
        const double ret = without_worst(std::move(known));
        return m_room ? std::min(ret, without_worst(std::move(all))) : ret;
    }

    //  Black around it: a building. The caves and Petalburg Woods go on with rock
    //  and trees, and the other maps with something that is not known.
    static bool room(const PokemonFRLG::AutoStoryMaps::Map& map){
        static const char* const OTHERS[] = {
            "Granite Cave", "Fiery Path", "Jagged Pass", "Rusturf Tunnel", "Petalburg Woods", "Meteor Falls",
        };
        const std::string name = map.name;
        return map.neighbors == 0 && name != "Mt Chimney" && std::none_of(
            std::begin(OTHERS), std::end(OTHERS), [&](const char* other){ return name.find(other) == 0; }
        );
    }

    static Seen cells_of(const AutoStoryScroll::Screen& screen){
        constexpr int PIXELS = AutoStoryScroll::SCREEN_WIDTH / COLUMNS;
        Seen ret{};
        for (int row = 0; row < ROWS; row++){
            for (int column = 0; column < COLUMNS; column++){
                int sum = 0;
                for (int k = 0; k < PIXELS * PIXELS; k++){
                    sum += screen.at(column * PIXELS + k % PIXELS, row * PIXELS + k / PIXELS);
                }
                //  Not the player, two cells wide and four high, and a little more.
                const bool player = column >= 13 && column < 17 && row >= 6 && row < 11;
                ret[(size_t)(row * COLUMNS + column)] = player ? -1 : sum / (PIXELS * PIXELS);
            }
        }
        return ret;
    }

private:
    struct Sums{
        int n = 0;
        int a = 0;
        int b = 0;
        int aa = 0;
        int bb = 0;
        int ab = 0;
        void add(int pixel, int shade){
            n++;
            a += pixel;
            b += shade;
            aa += pixel * pixel;
            bb += shade * shade;
            ab += pixel * shade;
        }
        void operator+=(const Sums& more){
            n += more.n;
            a += more.a;
            b += more.b;
            aa += more.aa;
            bb += more.bb;
            ab += more.ab;
        }
        double correlation() const{
            const double va = aa - (double)a * a / n;
            const double vb = bb - (double)b * b / n;
            return va < 4 * n || vb < 4 * n ? -1 : (ab - (double)a * b / n) / std::sqrt(va * vb);
        }
        //  The pixel that belongs to this shade.
        double expected(int shade) const{
            const double vb = bb - (double)b * b / n;
            const double slope = vb < 1 ? 0 : (ab - (double)a * b / n) / vb;
            return (double)a / n + slope * (shade - (double)b / n);
        }
    };
    struct Cell{
        int pixel;
        int shade;
        double off = 0;
    };
    static double without_worst(std::vector<Cell> cells){
        const size_t kept = cells.size() * 17 / 20;
        Sums sums;
        for (const Cell& cell : cells){
            sums.add(cell.pixel, cell.shade);
        }
        for (int c = 0; c < 2 && kept > 0; c++){
            for (Cell& cell : cells){
                cell.off = std::abs(cell.pixel - sums.expected(cell.shade));
            }
            std::nth_element(cells.begin(), cells.begin() + (ptrdiff_t)kept, cells.end(), [](const Cell& x, const Cell& y){
                return x.off < y.off;
            });
            sums = Sums();
            for (size_t k = 0; k < kept; k++){
                sums.add(cells[k].pixel, cells[k].shade);
            }
        }
        return kept > 0 ? sums.correlation() : -1;
    }

    int m_width;
    bool m_room;
    std::vector<int16_t> m_cells;
};
const std::vector<Shades>& shades_of(const MapSet& maps){
    static std::mutex lock;
    static std::map<const MapSet*, std::vector<Shades>> all;
    std::lock_guard<std::mutex> lg(lock);
    std::vector<Shades>& ret = all[&maps];
    for (size_t c = ret.size(); c < maps.map_count; c++){
        ret.emplace_back(maps, c);
    }
    return ret;
}

struct Where{
    StoryTile tile;
    //  In a Pokemon Center or a house that looks the same in more than one town:
    //  this is only one of those that it can be.
    bool alike = false;
};
Where where_on(const AutoStoryScroll::Screen& screen, const Roads& roads, bool centers_only){
    //  Tried with drawn pictures only: of 638 tiles on the ways 619 were known (fewer
    //  with four people on the screen), and of 3400 places all over Emerald, with
    //  noise and people, 1 was taken for another one.
    constexpr double SURE = 0.985;
    constexpr double SURE_ON_THE_WAY = 0.97;
    constexpr double POSSIBLE = 0.70;
    constexpr double LIKELY = 0.78;
    struct Fit{
        StoryTile tile;
        double fit = -1;
        double all = -1;
    };

    const MapSet& maps = roads.maps();
    const std::vector<Shades>& shades = shades_of(maps);
    const Shades::Seen seen = Shades::cells_of(screen);
    std::vector<Fit> fits;
    Fit best;
    for (size_t c = 0; c < maps.map_count; c++){
        if (centers_only && !is_center(maps.maps[c].name)){
            continue;
        }
        for (int y = 0; y < (int)maps.maps[c].height; y++){
            for (int x = 0; x < (int)maps.maps[c].width; x++){
                const StoryTile tile{(int)c, x, y};
                const double all = roads.around(tile) ? shades[c].fit(seen, x, y) : -1;
                if (all >= POSSIBLE){
                    fits.push_back(Fit{tile, shades[c].fit_without_people(seen, x, y), all});
                    if (fits.back().fit > best.fit){
                        best = fits.back();
                    }
                }
            }
        }
    }
    Where ret;
    if (!best.tile.known() || best.all < LIKELY || best.fit < (roads.distance(best.tile) <= NEAR_ENOUGH ? SURE_ON_THE_WAY : SURE)){
        return ret;
    }
    ret.tile = best.tile;
    //  (The old lady's house has copies in towns, which are not on these maps.)
    const std::string name = roads.map_name(ret.tile.map);
    ret.alike = is_center(name) || name == "Route 111 Old Ladys Rest Stop";
    for (const Fit& other : fits){
        //  No other tile may fit nearly as well, but for the same one in a room
        //  that looks the same.
        const bool as_good = 1 - other.fit < 3 * (1 - best.fit) + 0.004 && 1 - other.all < 2 * (1 - best.all) + 0.02;
        if (!as_good || other.tile == ret.tile){
            continue;
        }
        if (other.tile.x != ret.tile.x || other.tile.y != ret.tile.y ||
            !Shades::room(maps.maps[other.tile.map]) || !Shades::room(maps.maps[ret.tile.map])
        ){
            return Where();
        }
        ret.alike = true;
    }
    return ret;
}
Where where_is(Player& player, const Roads& roads, bool centers_only){
    AutoStoryScroll::Screen screen;
    still_picture(player.story(), screen, 3000ms);
    return where_on(screen, roads, centers_only);
}


//  Walks a route on these maps. Throws BattleBegan when a battle comes, and
//  OperationFailedException when the player does not get on. "reached": the last
//  tile that is known.
void walk_route(Player& player, const Roads& roads, const Route& route, StoryTile start, StoryTile& reached){
    std::vector<const char*> names;
    for (size_t c = 0; c < roads.maps().map_count; c++){
        names.emplace_back(roads.maps().maps[c].name);
    }
    StoryScript script{};
    script.runs = route.runs.data();
    script.run_count = route.runs.size();
    script.legs = route.legs.data();
    script.leg_count = route.legs.size();
    script.map_names = names.data();
    script.map_name_count = names.size();

    Story& own = player.story();
    Story story{own.console, own.context, script, own.starter, 5, 0};
    story.game = own.game;
    story.fight = own.fight;
    story.watch_battle = own.watch_battle;
    story.maps = &roads.maps();
    story.at = start;
    struct Remember{
        const Roads& roads;
        const Story& story;
        StoryTile& reached;
        ~Remember(){
            if (story.at.known()){
                const StoryTile tile = roads.on_its_map(story.at);
                reached = tile.known() ? tile : reached;
            }
        }
    } remember{roads, story, reached};
    for (size_t c = 0; c < route.legs.size(); c++){
        const StoryLeg& leg = route.legs[c];
        const StoryTile first{leg.start_map, leg.start_x, leg.start_y};
        if (story.at.known()){
            //  Over the border of a map without a warp: the same tile, counted
            //  on the new one.
            story.at = roads.on_its_map(story.at);
            story.planned = first;
        }
        reached = first;
        walk_leg(story, (int32_t)c);
    }
}

std::string place_text(const Roads& roads, const StoryTile& tile){
    return tile.known()
        ? std::string(roads.map_name(tile.map)) + " (tile " + std::to_string(tile.x) + ", " + std::to_string(tile.y) + ")"
        : std::string("a place that the program does not know");
}


//  The tile next to the roads, when the player stands beside them: walked to in
//  a straight line. Empty: on them now ("at" is the tile).
std::string onto_the_roads(Player& player, const Roads& roads, StoryTile& at){
    for (size_t c = 0; c < 2; c++){
        if (roads.find(at) >= 0){
            return "";
        }
        int nearest = -1;
        const int least = roads.distance(at, &nearest);
        if (nearest < 0){
            return "No way is known from " + place_text(roads, at) + ". Walk to the next place yourself.";
        }
        const StoryTile to = roads.tile(nearest);
        if (least > NEAR_ENOUGH || c > 0){
            const int x = to.x - at.x;
            const int y = to.y - at.y;
            return
                "The player stands on " + place_text(roads, at) + ", beside the ways that the program knows. The nearest "
                "tile of them is " + std::to_string(std::abs(x)) + (x < 0 ? " to the left and " : " to the right and ") +
                std::to_string(std::abs(y)) + (y < 0 ? " up" : " down") + ": walk there, and call it again.";
        }
        Route straight;
        const int dx = to.x - at.x;
        const int dy = to.y - at.y;
        StoryLeg leg{};
        leg.name = "to the way";
        leg.start_facing = DPAD_NONE;
        leg.push = DPAD_NONE;
        leg.face = DPAD_NONE;
        leg.end = LegEnd::STOP;
        leg.start_map = (uint16_t)at.map;
        leg.start_x = (uint8_t)at.x;
        leg.start_y = (uint8_t)at.y;
        for (const bool sideways : {std::abs(dx) >= std::abs(dy), std::abs(dx) < std::abs(dy)}){
            const int tiles = sideways ? dx : dy;
            if (tiles != 0){
                StoryRun run{};
                run.direction = sideways ? (tiles > 0 ? DPAD_RIGHT : DPAD_LEFT) : (tiles > 0 ? DPAD_DOWN : DPAD_UP);
                run.count = (uint16_t)std::abs(tiles);
                run.kind = RunKind::CHECKED;
                straight.runs.emplace_back(run);
                leg.run_count++;
            }
        }
        straight.legs.emplace_back(leg);
        StoryTile reached = at;
        walk_route(player, roads, straight, at, reached);
        at = reached;
    }
    return "";
}

const char* const NOT_FOUND =
    "The program cannot tell where the player stands. It knows the places of Emerald's story up to the fifth badge, not in "
    "the dark, and some of them look alike. Walk on a few steps (walk) and call it again, or go by yourself.";

//  What a walk says when it does not get to its end.
std::string stopped_text(const Roads& roads, const StoryTile& reached, std::string why){
    while (!why.empty() && why.back() == '.'){
        why.pop_back();
    }
    return
        "The player came as far as " + place_text(roads, reached) + ", and does not get on (" + why + "). Look: somebody or "
        "something may be in the way (people who let nobody pass yet, a tree, a rock, an open text). If there is room, go "
        "all the way around it with walk, then call this again.";
}

//  Walks to one of the tiles that "there" takes. Returns the answer when the
//  walk ended before it, else "arrived" is true.
PlayResult walk_until(
    Player& player, const std::string& what, const std::function<bool(const StoryTile&)>& there, bool& arrived
){
    const Roads& roads = roads_of(player.game());
    arrived = false;
    StoryTile reached;
    std::string passed;
    try{
        for (size_t c = 0; c < 4; c++){
            const Where where = where_is(player, roads, false);
            if (!where.tile.known()){
                return refused(NOT_FOUND);
            }
            StoryTile at = where.tile;
            reached = at;
            const std::string problem = onto_the_roads(player, roads, at);
            if (!problem.empty()){
                return refused(problem);
            }
            reached = at;
            if (!where.alike && there(at)){
                arrived = true;
                return says("");
            }
            //  Out of a room that others look like first: outside the picture
            //  tells which town this is.
            const bool out_first = where.alike;
            const int from = roads.find(at);
            const std::vector<Roads::Road> way = out_first
                ? roads.way(from, [&](const StoryTile& tile){ return tile.map != at.map; })
                : roads.way(from, there);
            if (way.empty()){
                return refused(
                    "The program knows no way on foot from " + place_text(roads, at) + " to " + what + ". (Boats, the cable "
                    "car and ways over water are yours.)"
                );
            }
            const Route route = route_of(roads, way);
            if (!route.legs.empty()){
                walk_route(player, roads, route, at, reached);
            }
            if (route.rock != DPAD_NONE){
                return says(
                    "The player stands at " + place_text(roads, reached) + ", in front of a rock: use_hm with \"rock-smash\" and \"" +
                    dpad_name(route.rock) + "\" breaks it, then call this again."
                );
            }
            if (!out_first){
                reached = roads.tile(way.back().to);
                arrived = true;
                return says("");
            }
            player.wait(1500ms);
        }
    }catch (BattleBegan&){
        return says(
            "A battle began on the way, near " + place_text(roads, reached) + ": fight, run_away or catch_pokemon. Then call "
            "this again."
        );
    }catch (OperationFailedException& e){
        return refused(stopped_text(roads, reached, e.message()));
    }
    return refused(NOT_FOUND);
}


std::string only_emerald(const char* what){
    return
        std::string("This is Ruby or Sapphire. ") + what + " knows the maps of Emerald only, which differ. Use walk, and "
        "go by what you see.";
}

PlayResult walk_to(Player& player, const std::string& place){
    const std::string why = why_not_free(player);
    if (!why.empty()){
        return refused(why);
    }
    if (player.game() != StoryGame::EMERALD){
        return refused(only_emerald("walk_to"));
    }
    const Roads& roads = roads_of(StoryGame::EMERALD);
    const int map = roads.map_of(place);
    bool arrived = false;
    const PlayResult result = walk_until(player, place, [map](const StoryTile& tile){ return tile.map == map; }, arrived);
    return arrived ? says("The player is in " + place + ". Texts on the way were closed with B.") : result;
}

PlayResult heal_at_nurse(Player& player){
    const std::string why = why_not_free(player);
    if (!why.empty()){
        return refused(why);
    }
    const auto in_front = [](const Roads& roads){
        return [&roads](const StoryTile& tile){
            return tile.x == NURSE_X && tile.y == NURSE_Y && is_center(roads.map_name(tile.map));
        };
    };
    const Roads& roads = roads_of(player.game());

    //  In a Pokemon Center it does not matter which one it is.
    Where where = where_is(player, roads, true);
    if (!where.tile.known()){
        if (player.game() != StoryGame::EMERALD){
            return refused(
                "The player is not in a Pokemon Center (the house with the red roof). In Ruby and Sapphire the program does "
                "not find the way there: walk in first."
            );
        }
        bool arrived = false;
        const PlayResult result = walk_until(player, "a Pokemon Center", in_front(roads), arrived);
        if (!arrived){
            return result;
        }
        player.wait(500ms);
        where = where_is(player, roads, true);
    }
    StoryTile at = where.tile;
    StoryTile reached = at;
    try{
        if (!at.known()){
            return refused("The way to the nurse ended, but this is no Pokemon Center. Look at the screen.");
        }
        const std::string problem = onto_the_roads(player, roads, at);
        if (!problem.empty()){
            return refused(problem);
        }
        if (!in_front(roads)(at)){
            const int map = at.map;
            const std::vector<Roads::Road> way = roads.way(roads.find(at), [map](const StoryTile& tile){
                return tile.map == map && tile.x == NURSE_X && tile.y == NURSE_Y;
            });
            if (way.empty()){
                return refused("The program does not find the way to the nurse from here. She stands behind the counter in the middle.");
            }
            walk_route(player, roads, route_of(roads, way), at, reached);
        }
        heal(player.story(), "the nurse");
    }catch (BattleBegan&){
        return says("A battle began: fight, run_away or catch_pokemon.");
    }catch (OperationFailedException& e){
        return refused(stopped_text(roads, reached, e.message()));
    }
    return says("The nurse healed the team. The player stands in front of her; the door is at the bottom.");
}


//
//  A few steps, on any map.
//

DpadPosition direction_of(const std::string& name){
    for (const DpadPosition direction : {DPAD_UP, DPAD_DOWN, DPAD_LEFT, DPAD_RIGHT}){
        if (name == dpad_name(direction)){
            return direction;
        }
    }
    return DPAD_NONE;
}

enum class Came{ NOTHING, BATTLE, WORDS, NEW_PLACE };
//  What came up while the player walked. "changed": the picture is not the map
//  any more, or not the same one.
Came what_came(Player& player, bool changed){
    const WallClock deadline = current_time() + (changed ? 8000ms : 1200ms);
    WallClock map_since;
    bool black = false;
    bool has_previous = false;
    AutoStoryScroll::Screen previous;
    while (current_time() < deadline){
        const VideoSnapshot frame = player.look();
        switch (what_is_shown(*frame.frame, player.game())){
        case Shown::BATTLE:
            return Came::BATTLE;
        case Shown::WORDS:
        case Shown::QUESTION:
            return Came::WORDS;
        case Shown::NOTHING:
            break;
        }
        AutoStoryScroll::Screen now = sample_game(*frame.frame);
        if (faded(now)){
            black = true;
            changed = true;
            has_previous = false;
        }else{
            const bool still = has_previous && AutoStoryScroll::screen_mismatch(previous, now, 0, 0) <= 2.5;
            previous = std::move(now);
            if (!still || !has_previous){
                map_since = current_time();
            }
            has_previous = true;
            if (changed && still && current_time() - map_since >= 1500ms){
                return black ? Came::NEW_PLACE : Came::NOTHING;
            }
        }
        player.wait(80ms);
    }
    return Came::NOTHING;
}

PlayResult walk(Player& player, DpadPosition direction, int steps, bool surfing){
    using PokemonFRLG::WalkTracker;
    //  GBA frames: a turn on the spot, a step on foot and on the water.
    constexpr double TURN = 8;
    const double STEP = surfing ? 8 : 16;

    const std::string why = why_not_free(player);
    if (!why.empty()){
        return refused(why);
    }
    Story& story = player.story();
    int made = 0;
    bool counted = true;
    bool turned = false;
    size_t covered = 0;
    const std::string where = std::string(" ") + dpad_name(direction);
    const auto walked = [&]{
        return (counted ? std::string() : std::string("About ")) + std::to_string(made) + " of " + std::to_string(steps) +
            (steps == 1 ? " step" : " steps") + where + ".";
    };
    while (made < steps){
        //  The first step alone: nobody knows which way the player looks.
        const int part = made == 0 ? 1 : std::min(steps - made, 8);
        WalkTracker tracker(direction, STEP, (ImageFloatBox)GameSettings::instance().GAME_BOX);
        tracker.plan(part * AutoStoryScroll::TILE_PIXELS);
        tracker.stop_when_lost();
        const int stopped = run_until<ProControllerContext>(
            story.console, story.context,
            [&](ProControllerContext& context){
                if (part == 1 && made == 0){
                    //  Long enough to turn and begin the step, too short for a
                    //  second one. On the water a step takes no longer than the
                    //  turn, so no press does both: this one turns, or makes the
                    //  step when the player looks that way.
                    const double press = surfing ? 4 : 12;
                    pbf_press_dpad(context, direction, frames_to_ms(press), frames_to_ms(TURN + STEP + 6 - press));
                }else{
                    //  Let go halfway through the last step.
                    pbf_press_dpad(context, direction, frames_to_ms(STEP * (part - 1) + STEP / 2), frames_to_ms(STEP / 2 + 6));
                }
            },
            {tracker}
        );
        story.just_seen = false;
        if (stopped < 0 && !tracker.tracker().lost()){
            tracker.stop_when_still(120ms);
            wait_until(story.console, story.context, 700ms, {tracker});
        }
        const AutoStoryScroll::Tracker& seen = tracker.tracker();
        const bool reliable = seen.lost() ? seen.reliable() : AutoStoryScroll::counts_run(false, seen.reliable(), seen.flashes());
        const int tiles = std::clamp(seen.lost() ? seen.tiles_up_to_change() : reliable ? seen.tiles() : part, 0, part);
        counted &= reliable;
        made += tiles;
        if (!seen.lost() && tiles == part && made < steps){
            continue;
        }
        if (surfing && !turned && made == 0 && !seen.lost()){
            turned = true;
            continue;
        }
        switch (what_came(player, seen.lost())){
        case Came::BATTLE:
            return says("Walked " + walked() + " A battle began: fight, run_away or catch_pokemon.");
        case Came::WORDS:
            return says("Walked " + walked() + " Somebody speaks: next_text.");
        case Came::NEW_PLACE:
            return says("Walked " + walked() + " The player came to another place there (a door, stairs or a cave).");
        case Came::NOTHING:
            break;
        }
        if (seen.lost()){
            //  Something covered the map for a moment (a poisoned Pokemon).
            if (++covered > 5){
                return says("Walked " + walked() + " The picture changes too much to count the steps. Look at the screen.");
            }
            continue;
        }
        if (tiles < part){
            return says("Walked " + walked() + " Something is in the way there. Look, then go around it.");
        }
    }
    return says("Walked " + walked());
}


//
//  A field move on what is in front of the player.
//

struct FieldMove{
    const char* name;
    //  What the game asks: "Would you like to CUT it?"
    const char* words;
    const char* on;
};
const FieldMove FIELD_MOVES[] = {
    {"cut",         "to cut it",           "a thin tree"},
    {"rock-smash",  "rock smash",       "a cracked rock"},
    {"strength",    "strength",         "a round boulder"},
    {"surf",        "to surf",          "the edge of the water"},
    {"waterfall",   "use waterfall",    "a waterfall, from the water below it"},
    {"dive",        "use dive",         "dark deep water"},     //  (The player is on it.)
};

PlayResult use_hm(Player& player, const FieldMove& move, DpadPosition direction){
    const std::string why = why_not_free(player);
    if (!why.empty()){
        return refused(why);
    }
    Story& story = player.story();
    const bool dive = std::string(move.name) == "dive";
    if (!dive){
        //  A tap this short turns the player without a step. (DIVE goes by the
        //  water the player is on, and there a tap can be a step off it.)
        story.dpad(direction, frames_to_ms(3), 350ms);
    }
    player.press(BUTTON_A, 300ms);
    Texts asked = read_on(player, 4, 2500ms);
    if (asked.end == Texts::End::NONE && dive){
        //  Under water it is B that asks to go up.
        player.press(BUTTON_B, 300ms);
        asked = read_on(player, 4, 2500ms);
    }
    if (asked.end == Texts::End::NONE && std::string(move.name) == "waterfall"){
        //  A player who looked at the waterfall already went onto it with the tap,
        //  and it pushed them back and turned them around: now the tap only turns.
        story.dpad(direction, frames_to_ms(3), 350ms);
        player.press(BUTTON_A, 300ms);
        asked = read_on(player, 4, 2500ms);
    }
    switch (asked.end){
    case Texts::End::NONE:
        if (dive){
            return refused(
                "The game does not offer dive there: the player has to be on the dark deep water itself, not beside it, "
                "and under water where light comes down."
            );
        }
        return refused(
            std::string("Nothing answers to A there: the player has to stand right in front of ") + move.on + " and look at it."
        );
    case Texts::End::QUESTION:
        break;
    default:
        return refused(
            went_past(asked.read) + "The game does not offer " + move.name + ": the badge for it is missing, no Pokemon of the "
            "team knows it, or this is something else. " + where_texts_end(asked)
        );
    }
    if (!has_phrase(asked.now, move.words, 1)){
        return refused(went_past(asked.read) + "That is another question. " + where_texts_end(asked));
    }
    answer_question(story, true);
    const Texts after = read_on(player, 6, seconds(6));
    switch (after.end){
    case Texts::End::FREE:
    case Texts::End::NONE:
        return says(std::string("Used ") + move.name + ". " + went_past(after.read) + "The player can go on.");
    case Texts::End::QUESTION:
        return refused(went_past(after.read) + "The game still asks. " + where_texts_end(after));
    default:
        return says(std::string("Used ") + move.name + ". " + went_past(after.read) + where_texts_end(after));
    }
}


}   //  namespace


namespace RubySapphireEmerald{

const std::vector<std::string>& places(){
    static const std::vector<std::string> PLACES = []{
        std::vector<std::string> ret;
        const Roads& roads = roads_of(StoryGame::EMERALD);
        for (size_t c = 0; c < roads.maps().map_count; c++){
            if (roads.has_map((int)c)){
                ret.emplace_back(roads.map_name((int)c));
            }
        }
        return ret;
    }();
    return PLACES;
}

std::string place_seen(const ImageViewRGB32& frame, bool emerald){
    const Roads& roads = roads_of(emerald ? StoryGame::EMERALD : StoryGame::RUBY_SAPPHIRE);
    const Where where = where_on(sample_game(frame), roads, !emerald);
    const std::string name = where.tile.known() ? roads.map_name(where.tile.map) : "";
    return name.empty() ? "" : where.alike
        ? (is_center(name) ? "a Pokemon Center, " : "a house, ") + std::to_string(where.tile.x) + " " + std::to_string(where.tile.y)
        : name + ", " + std::to_string(where.tile.x) + " " + std::to_string(where.tile.y);
}

std::string way_between(const std::string& from, int x, int y, const std::string& to){
    const Roads& roads = roads_of(StoryGame::EMERALD);
    const int start_map = roads.map_of(from);
    const int start = start_map < 0 ? -1 : roads.find(StoryTile{start_map, x, y});
    const int map = roads.map_of(to);
    if (start < 0 || map < 0){
        return "";
    }
    const std::vector<Roads::Road> way = roads.way(start, [map](const StoryTile& tile){ return tile.map == map; });
    if (way.empty()){
        return "";
    }
    const Route route = route_of(roads, way);
    std::string ret = std::to_string(route.steps) + " steps";
    for (const StoryLeg& leg : route.legs){
        ret += std::string(", ") + leg.name;
    }
    if (route.rock != DPAD_NONE){
        return ret + ", rock " + dpad_name(route.rock);
    }
    return ret + ", " + to;
}

}   //  namespace RubySapphireEmerald


namespace{


////////////////////////////////////////////////////////////////////////////////
//  The expert.

class RubySapphireEmeraldExpert : public GameExpert{
public:
    virtual std::string name() const override{
        return "Pokemon Ruby, Sapphire and Emerald (the routines of its programs)";
    }

    virtual std::string instructions() const override{
        return
            "- A Game Boy Advance game on the Switch: PLUS is START (the menu), MINUS is SELECT (the KEY ITEM that is "
            "registered), the D-pad walks one tile at a time, A talks and uses, B goes back. A short press to another side "
            "only turns the player. Holding B while walking runs, once the player has the Running Shoes (outside only).\n"
            "- Prefer the tools of this game to pressing buttons yourself: fight, run_away, catch_pokemon, next_text, "
            "close_menus, walk, walk_to, heal_at_nurse and use_hm watch the screen, and one call does what takes you many. "
            "They say where they stopped. They were tried in a made-up copy of the game only: when one fails, look, and do it "
            "by hand. They need the English game.\n"
            "- walk_to and the way to the nurse know Emerald's maps, up to the fifth badge. Ruby and Sapphire differ from it: "
            "there use walk, and heal_at_nurse inside a Pokemon Center.\n"
            "- Battles: read the moves first, then name their places to fight. When the first Pokemon is weak against the "
            "foe, change it by hand (POKEMON in the battle menu). A Pokemon that faints does not come back before a "
            "Pokemon Center or a REVIVE. When all have fainted, the player wakes up at the last Pokemon Center with half "
            "the money. Poison goes on hurting with each few steps.\n"
            "- Catching: bring the HP down with fight and \"turns\":1, then catch_pokemon. Sleep and paralysis help.\n"
            "- Four moves at most. A new one asks which to forget, and that is for good. HM moves cannot be forgotten this way.\n"
            "- Field moves need the badge and a Pokemon that knows the move: CUT 1st badge, FLASH 2nd, ROCK SMASH 3rd, "
            "STRENGTH 4th, SURF 5th, FLY 6th, DIVE 7th, WATERFALL 8th. FLY and FLASH are chosen on the Pokemon in the "
            "POKEMON menu, the others with use_hm.\n"
            "- Where the HMs are: CUT, the cutter's house in Rustboro; FLASH, a hiker in Granite Cave; ROCK SMASH, a house in "
            "Mauville; STRENGTH, Rusturf Tunnel once its rocks are smashed; SURF, Wally's father in Petalburg after the 5th "
            "badge; FLY, the rival on Route 119; DIVE, Steven's house in Mossdeep; WATERFALL, in Sootopolis at the end of the "
            "legendary Pokemon's story (Ruby and Sapphire: in the Cave of Origin).\n"
            "- Your own Pokemon always obey. Traded ones do up to level 10 without a badge, 30 with two, 50 with four, 70 "
            "with six, all with eight.\n"
            "- The gyms in Emerald (the leader's highest level): 1 Rustboro, Roxanne, Rock 15; 2 Dewford, Brawly, Fighting 19; 3 "
            "Mauville, Wattson, Electric 24; 4 Lavaridge, Flannery, Fire 29; 5 Petalburg, Norman, Normal 31; 6 Fortree, Winona, "
            "Flying 33; 7 Mossdeep, Tate and Liza, Psychic 42, a double battle; 8 Sootopolis, Juan, Water 46. League: "
            "Sidney Dark 49, Phoebe Ghost 51, Glacia Ice 53, Drake Dragon 55, Wallace Water 58. In Ruby and Sapphire about the "
            "same, but Wallace (43) is the 8th leader and Steven, Steel 58, the Champion.\n"
            "- The story up to the 5th badge: Littleroot, Oldale, the rival on Route 103, back to the lab. Petalburg, Petalburg "
            "Woods, Rustboro (1). Take the stolen goods back in Rusturf Tunnel (Route 116). Mr. Briney's boat, from his house "
            "on Route 104 to Dewford (2); the letter to Steven deep in Granite Cave; the boat to Slateport, the goods to Capt. "
            "Stern in the museum. Route 110 to Mauville (3). Route 111, 112, Fiery Path, 113, Fallarbor, 114, Meteor Falls; "
            "the cable car to Mt. Chimney (Maxie, 25); Jagged Pass down to Lavaridge (4). Back to Petalburg (5): "
            "Norman takes nobody with fewer than 4 badges.\n"
            "- After it, in Emerald: over the water east of Mauville to Route 118 and 119, the Weather Institute, the rival (FLY). "
            "Fortree: Steven on Route 120 gives the Devon Scope that clears the way into the gym (6). Mt. Pyre (Route 122); the Magma "
            "Hideout in Jagged Pass; the harbor of Slateport; the Aqua Hideout in Lilycove; Mossdeep (7); the Space "
            "Center, DIVE. The Seafloor Cavern under Route 128; Sootopolis, reached by diving on Route 126; Sky Pillar (Route 131); "
            "Sootopolis again (8). Ever Grande up the waterfall, Victory Road, the League.\n"
            "- In Ruby the enemy is Team Magma, in Sapphire Team Aqua: one hideout, in Lilycove, no Space Center battle, and the "
            "legendary Pokemon waits in the Cave of Origin before the 8th gym.\n";
    }

    virtual std::vector<PlayTool> tools() const override{
        static const std::string DIRECTION = R"("direction":{"type":"string","enum":["up","down","left","right"]})";
        std::vector<PlayTool> tools;
        tools.push_back(tool_of(
            "fight",
            "Fights the battle on the screen: turn after turn with the moves you give, to the end or for a number of turns. "
            "Look at the moves and the foe first. Tells how it stands and the last texts. Stops when a new move is offered "
            "(you decide), and when none of your moves can be used. In a double battle it aims where the game points. Can take "
            "many minutes.",
            R"("moves":{"type":"array","items":{"type":"integer","minimum":1,"maximum":4},"description":"The places of the )"
            R"(moves (1 and 2 above, 3 and 4 below): one for each turn. The last one is used from then on, so )"
            R"(let it do damage. [1] is the first move all the time. Without PP the next of them is taken."},)"
            R"("turns":{"type":"integer","description":"Stop at the battle menu after this many turns, 1 to 50. To the end if left out."},)"
            R"("send_next":{"type":"boolean","description":"When your Pokemon faints, send out the next one and go on with the )"
            R"(same places. true if left out."})",
            R"("moves")"
        ));
        tools.push_back(tool_of(
            "run_away",
            "Runs from the wild battle on the screen, trying again until it works. Not from a trainer.",
            ""
        ));
        tools.push_back(tool_of(
            "catch_pokemon",
            "Throws balls at the wild Pokemon of the battle on the screen until it is caught. Make it weak first, without "
            "making it faint. Finds the ball in the bag by its name. The Master Ball is not among them. No nickname is given.",
            R"("ball":{"type":"string","enum":)" + json_names(balls()) + R"(},)"
            R"("max_balls":{"type":"integer","description":"1 to 50. 10 if left out."})",
            R"("ball")"
        ));
        tools.push_back(tool_of(
            "next_text",
            "Reads what somebody says and goes on, text after text, and gives you all of it. Stops at a question (without "
            "answering it), at a list of answers, at a battle, or when nobody speaks any more.",
            R"("max_texts":{"type":"integer","description":"Stop after this many: 1 to 40. 15 if left out."})"
        ));
        tools.push_back(tool_of(
            "close_menus",
            "Presses B until the player can walk again: closes menus, skips texts, declines questions. Checks it with START.",
            ""
        ));
        tools.push_back(tool_of(
            "walk",
            "Walks some tiles in one direction, on foot, and counts them in the picture. Stops when something is in the way, a "
            "battle begins, somebody speaks, or a door or cave takes the player to another place. Works everywhere.",
            DIRECTION + R"(,"steps":{"type":"integer","description":"1 to 30."},)"
            R"("surfing":{"type":"boolean","description":"true on the water. false if left out."})",
            R"("direction","steps")"
        ));
        tools.push_back(tool_of(
            "walk_to",
            "Emerald only: finds where the player stands and walks to another place on foot, through towns, routes, caves and doors, as "
            "far as the story goes up to the fifth badge. Ends at the tile where the way comes into that place. Closes texts "
            "on the way with B. Stops at a battle: call it again after it. Does not know which ways are still shut.",
            R"("place":{"type":"string","enum":)" + json_names(places()) + "}",
            R"("place")"
        ));
        tools.push_back(tool_of(
            "heal_at_nurse",
            "Heals the team: walks to the nurse of the Pokemon Center and answers her. In Emerald it also walks to the nearest "
            "Pokemon Center first, where walk_to knows the way. In Ruby and Sapphire be inside one.",
            ""
        ));
        tools.push_back(tool_of(
            "use_hm",
            "Uses a field move on what is right in front of the player: turns to it, presses A and says YES when the game "
            "offers that move. Not for FLY and FLASH. \"dive\" is for the dark water the player is on, whatever the direction; "
            "under water it goes up.",
            R"("move":{"type":"string","enum":["cut","rock-smash","strength","surf","waterfall","dive"]},)" + DIRECTION,
            R"("move","direction")"
        ));
        return tools;
    }

    //  (What the screen shows, the readers say: ClaudePlays_Sees.h.)
    virtual std::string sees() override{ return ""; }

    virtual PlayResult run(const PlayCall& call, PlayConsole& console) override{
        const QJsonObject input = input_of(call);

        if (call.name == "fight"){
            Battle::Settings how;
            for (const QJsonValue& move : input.value("moves").toArray()){
                const int place = move.toInt(0);
                if (place < 1 || place > 4){
                    return refused("The moves are the places 1 to 4 of the list of moves. Nothing was done.");
                }
                how.moves.push_back(place - 1);
            }
            if (how.moves.empty()){
                return refused("Say which moves to use: \"moves\":[1] is the first one all the time. Nothing was done.");
            }
            how.turns = (size_t)number_of(input, "turns", 0, 0, 50);
            how.send_next = input.value("send_next").toBool(true);
            return play(console, minutes(15), true, [how](Player& player){ return fight(player, how); });
        }
        if (call.name == "run_away"){
            return play(console, minutes(4), true, [](Player& player){ return run_away(player); });
        }
        if (call.name == "catch_pokemon"){
            const std::string ball = text_of(input, "ball");
            if (std::find(balls().begin(), balls().end(), ball) == balls().end()){
                return refused("There is no such ball for this tool. Nothing was done.");
            }
            const size_t most = (size_t)number_of(input, "max_balls", 10, 1, 50);
            return play(console, minutes(20), true, [ball, most](Player& player){ return catch_pokemon(player, ball, most); });
        }
        if (call.name == "next_text"){
            const size_t most = (size_t)number_of(input, "max_texts", 15, 1, 40);
            return play(console, minutes(5), false, [most](Player& player){ return next_text(player, most); });
        }
        if (call.name == "close_menus"){
            return play(console, seconds(90), false, [](Player& player){ return close_menus(player); });
        }
        if (call.name == "walk"){
            const DpadPosition direction = direction_of(text_of(input, "direction"));
            if (direction == DPAD_NONE){
                return refused("The directions are up, down, left and right. Nothing was done.");
            }
            const int steps = (int)number_of(input, "steps", 1, 1, 30);
            const bool surfing = input.value("surfing").toBool(false);
            return play(console, minutes(3), false, [direction, steps, surfing](Player& player){
                return walk(player, direction, steps, surfing);
            });
        }
        if (call.name == "walk_to"){
            const std::string wanted = text_of(input, "place");
            for (const std::string& place : places()){
                if (lower_case(place) == wanted){
                    return play(console, minutes(12), false, [place](Player& player){ return walk_to(player, place); });
                }
            }
            return refused("There is no such place for this tool. Nothing was done.");
        }
        if (call.name == "heal_at_nurse"){
            return play(console, minutes(12), false, [](Player& player){ return heal_at_nurse(player); });
        }
        if (call.name == "use_hm"){
            const std::string wanted = text_of(input, "move");
            const DpadPosition direction = direction_of(text_of(input, "direction"));
            for (const FieldMove& move : FIELD_MOVES){
                if (wanted == move.name){
                    if (direction == DPAD_NONE){
                        return refused("Say on which side of the player it is: up, down, left or right. Nothing was done.");
                    }
                    return play(console, minutes(3), true, [&move, direction](Player& player){
                        return use_hm(player, move, direction);
                    });
                }
            }
            return refused("There is no such move for this tool. (FLY and FLASH are in the POKEMON menu.) Nothing was done.");
        }
        return refused("There is no such tool.");
    }

private:
    PlayResult play(
        PlayConsole& console, std::chrono::milliseconds limit, bool english, const std::function<PlayResult(Player&)>& tool
    ){
        return console.run_routine(limit, [&](RoutineTools& tools){
            ConsoleHandle* handle = dynamic_cast<ConsoleHandle*>(&tools.stream);
            if (handle == nullptr){
                return refused("This tool needs a Switch. Nothing was done.");
            }
            if (english && tools.language != Language::English && tools.language != Language::None){
                return refused("This tool goes by the game's English texts. Play this by the buttons. Nothing was done.");
            }
            Player player(tools, console, *handle, m_game);
            return tool(player);
        });
    }

    //  Which of the games it is, as the screens showed it the last time.
    StoryGame m_game = StoryGame::EMERALD;
};

}   //  namespace


std::unique_ptr<GameExpert> make_ruby_sapphire_emerald_expert(){
    return std::make_unique<RubySapphireEmeraldExpert>();
}


}
}
}

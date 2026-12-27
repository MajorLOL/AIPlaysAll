/*  AIPlaysAll AI Plays: one button to start a Game Boy game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The games of a Game Boy, a Game Boy Color and a Game Boy Advance run in the
 *  emulator that is built into the program (AIPlaysAll_MgbaBuiltIn.h). For that
 *  the user had to know that the emulator is a "Video Input", that its buttons
 *  are a "controller" of their own, and to set both. This option is one button
 *  at the top of the page: it asks for the file of the game and sets the two by
 *  itself, so that the picture of the game is there at once and Start works.
 *  Under it, in one line, what is set, or what went wrong.
 *
 *  The user brings the game: the program has none, and never fetches one.
 *
 *  The same option is on two pages:
 *
 *  -   the page of the program itself. It has a console session: the button
 *      sets its video and its controller, and the page keeps those two as it
 *      always did, so the game is there again the next time;
 *
 *  -   the options next to the list of programs (the setup's page, made without
 *      a console, SetupChoicesOff). There the button starts the emulator, whose
 *      picture that page shows (easy_start_picture()), and what was chosen is
 *      kept with the options. The program sets its video and controller by that
 *      once it is opened.
 *
 *  Its widget is ClaudePlays_EasyStartWidget.h. No Qt in this header.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_EasyStart_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_EasyStart_H

#include <stdint.h>
#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/Options/ConfigOption.h"
#include "ClaudePlays_Games.h"

class QImage;
class QSize;

namespace PokemonAutomation{

class CancellableScope;
class IntegerEnumDropdownCell;
class UnitTestDatabase;

namespace GameConsole{
    class ConsoleSystemSession;
}

namespace AIPlaysAll{

class MgbaBuiltIn;

namespace ClaudePlays{


//  What a file is, by the header of the cartridge in it.
struct GameFile{
    enum class Kind{
        NOT_A_GAME,
        GAME_BOY,
        GAME_BOY_COLOR,
        GAME_BOY_ADVANCE,
    };
    Kind kind = Kind::NOT_A_GAME;
    //  "POKEMON RED", without what comes after it.
    std::string title;
    //  "AAUE", "BPRE"; empty: it has none.
    std::string code;
    //  "Pokemon Red" (with the accent). Empty: the program does not know it by
    //  name.
    std::string name;
    //  The tile where it is at home (OTHER_GAMES: that of FireRed and LeafGreen).
    GameId tile = GameId::GAME_BOY;
};
//  "start": the first bytes of the file (GAME_FILE_START, or all of a smaller
//  one).
constexpr size_t GAME_FILE_START = 0x150;
GameFile read_game_file(const std::vector<uint8_t>& start);


//  Whether this program was built with the emulator.
bool has_built_in_emulator();

//  The buttons of the game that runs in the built-in emulator: a Game Boy's, or
//  a Game Boy Advance's with L and R. None runs, or the game is not one of the
//  emulator's: those of the profile.
PadKind pad_that_runs(const GameProfile& profile);

//  The emulator needs a moment after the page is opened before it gives a
//  picture and takes buttons: waits for both, at most "timeout_ms". Only for the
//  controller of an mGBA; returns at once for any other.
void wait_for_the_game(
    CancellableScope& scope, GameConsole::ConsoleSystemSession& console, int64_t timeout_ms = 10000
);


class EasyStartOption : public UiState<EasyStartOption, ConfigOption>{
public:
    //  "console": what the button sets. "known_game": the option "Which game"
    //  of the page, set to the game in the file when it is one of
    //  "known_games(game)" (null: there is no such option).
    EasyStartOption(
        GameId game, GameConsole::ConsoleSystemSession& console,
        IntegerEnumDropdownCell* known_game = nullptr
    );
    ~EasyStartOption();

    //  What the button does with the file that the user picked. False: it is
    //  not set, status() says why. On the main thread.
    bool choose(const std::string& path);

    //  The file of the game that is set now. Empty: none.
    std::string file() const;
    //  What the header of that file says.
    GameFile game_file() const;

    struct Status{
        enum class Kind{
            NOTHING,    //  no game yet: what to do
            READY,
            WARNING,    //  set, but look at this
            FAILED,
        };
        Kind kind = Kind::NOTHING;
        //  For the user, in the language of the program.
        std::string text;

        bool operator==(const Status& x) const{
            return kind == x.kind && text == x.text;
        }
    };
    Status status() const;

    //  The page has the console too, not only the options.
    bool has_console() const{
        return !m_only_options;
    }

    //  A program runs: nothing can be chosen.
    bool running() const{
        return m_running.load(std::memory_order_relaxed);
    }

    //  The emulator with the game that is set, for a page that has only the
    //  options and shows its picture: starts it if no game runs yet
    //  ("started"). Null: none is set, it does not start, or another game runs
    //  (that one is not ended without being asked).
    std::shared_ptr<MgbaBuiltIn> emulator(bool& started);

public:
    //  Start without a game: what to do first.
    virtual std::string check_validity() const override;
    virtual JsonValue to_json() const override;
    virtual void load_json(const JsonValue& json) override;
    virtual void report_program_state(bool program_is_running) override;

private:
    void set_console(const std::string& path);
    //  What the header of this file says (read once for each file).
    GameFile look_at(const std::string& path) const;
    void pick_known_game(const GameFile& game);
    bool fail(const std::string& path, const std::string& text);

private:
    const GameId m_game;
    GameConsole::ConsoleSystemSession& m_console;
    IntegerEnumDropdownCell* const m_known_game;
    //  Only the options are shown, without the console.
    const bool m_only_options;
    std::atomic<bool> m_running;

    mutable Mutex m_lock;
    //  Without the console: the file that was chosen, and that the program still
    //  has to set its video and controller by it.
    std::string m_file;
    bool m_to_set = false;
    //  Why the last choice failed, and the file that was set then.
    std::string m_failure;
    std::string m_failure_file;
    //  look_at().
    mutable std::string m_seen_path;
    mutable GameFile m_seen;
    //  A game that did not start is not tried again by emulator().
    std::string m_does_not_start;
    //  The button started the emulator with this game, and nothing has shown it
    //  yet.
    std::string m_started;
};


//  The picture of the game that the button of these options set, for a page
//  that has only the options: the newest one, at most "width" wide, 16:9 with
//  black beside the game, as the video of the program has it; null when there is
//  no new one. "fps": how many come in a second, "full": its size as a video.
//  Empty: there is no such button, or no game is set. A game that was started
//  for this picture only ends with it.
std::function<QImage(double& fps, int width, QSize& full)> easy_start_picture(ConfigOption& options);


void add_tests_EasyStart(UnitTestDatabase& database);


}
}
}
#endif

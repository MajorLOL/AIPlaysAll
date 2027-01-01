/*  AIPlaysAll AI Plays: the program
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  "AI Plays" as it stands in the list of every game, and in the list
 *  "Other Games" for whatever else is on the screen (experimental: not
 *  tested on a console yet, and not against the real Claude API).
 *
 *  The user writes down a goal. Claude gets it with the tools of
 *  ClaudePlays_AnyGame.h (look, read_text, press, hold, mash, wait), what
 *  ClaudePlays_Games.h knows about the game, and, where the game's other
 *  programs have one and the user allows it, their routine to save the game.
 *  The session itself is ClaudePlays_Engine.h.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_Program_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_Program_H

#include <stdint.h>
#include <memory>
#include <string>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/FloatingPointOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/TextEditOption.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonFramework/Panels/PanelList.h"
#include "NintendoSwitch/Controllers/NintendoSwitch_ControllerButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "ClaudePlays_EasyStart.h"
#include "ClaudePlays_Engine.h"
#include "ClaudePlays_External.h"
#include "ClaudePlays_GameRules.h"
#include "ClaudePlays_Games.h"
#include "ClaudePlays_KeyboardTakeover.h"
#include "ClaudePlays_Orders.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


//  The Switch button that a button of the pad of a game is played with, by
//  the names of that pad ("CROSS" on a PlayStation 3 is B). False: the pad
//  has no button by that name (and the iPhone's keyboard has none at all).
bool button_of_pad(PadKind pad, const std::string& name, NintendoSwitch::Button& button);

//  The program "AI Plays" for the list of a game.
std::unique_ptr<PanelDescriptor> make_claude_plays(GameId game);


//  Why play_game_rescue() cannot play now (no AI is connected), or
//  empty.
std::string why_no_game_rescue(CancellableScope& scope);

//  What came of play_game_rescue().
struct GameRescueResult{
    //  The AI says that the goal is reached.
    bool reached = false;
    uint64_t actions = 0;
    double cost_usd = 0;
    //  How it ended, for the user.
    std::string note;
};
//  For a program that is stuck in a Switch game with a Pro Controller, or in a
//  GameCube game (its pad is another one, see the profile of the game): the AI
//  of the AI Assistant (Haiku, or another one that is chosen) plays toward "goal" with
//  the tools of AI Plays. It does not save and does not press HOME, and is
//  stopped wherever it is after "limit_ms".
GameRescueResult play_game_rescue(
    NintendoSwitch::SingleSwitchProgramEnvironment& env,
    NintendoSwitch::ProControllerContext& context,
    GameId game, Language text_language, const std::string& goal,
    double max_cost, uint64_t max_actions, int64_t limit_ms,
    const std::string& title
);


class GameProgram_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    explicit GameProgram_Descriptor(GameId game);

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;

private:
    const GameId m_game;
};


//  (ClaudePlays_DualScreen.h)
enum class ScreensLayout;

class GameProgram : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    GameProgram(GameId game, GameConsole::ConsoleSystemSession& system);

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;
    //  Whatever is on the screen is played, borders and all.
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

    //  How large the pictures are that go to Claude.
    enum class Picture{
        SMALL,
        NORMAL,
        LARGE,
    };

private:
    const GameId m_game;

    StaticTextOption SETUP_TEXT;
    //  Only shown in Other Games: which of the games that have no list of
    //  their own it is (see has_only_claude_plays()).
    EnumDropdownOption<GameId> GAME;
    //  Only shown in the list of a console that has well-known games
    //  (ClaudePlays_KnownGames.h): which of them it is, if one. 0: another.
    IntegerEnumDropdownOption KNOWN_GAME;
    //  Only for the games of the built-in emulator, at the top: the button that
    //  asks for the file of the game (null for the others).
    std::unique_ptr<EasyStartOption> EASY_START;
    //  Only shown for the games of a Nintendo DS: how the emulator's window shows
    //  the two screens.
    EnumDropdownOption<ScreensLayout> SCREENS;
    //  Who plays: the program asks Claude, or another AI program does.

    WhoPlays WHO;
    TextEditOption GOAL;
    TextEditOption ABOUT;
    //  The language of the text that read_text reads (OCR), and that Claude is
    //  told the screen is in.
    OCR::LanguageOCROption TEXT_LANGUAGE;
    EnumDropdownOption<Model> MODEL;
    SimpleIntegerOption<uint32_t> MAX_ACTIONS;
    FloatingPointOption MAX_COST;
    EnumDropdownOption<Picture> PICTURE;
    BooleanCheckBoxOption ALLOW_SAVE;
    //  Only shown for a game whose words the program knows
    //  (ClaudePlays_GameRules.h): what the AI may not do there.
    GameRulesOption RULES;
    BooleanCheckBoxOption ALLOW_HOME;
    //  Only shown for the games of the built-in mGBA: what an emulator can do
    //  and a console cannot (ClaudePlays_Emulator.h).
    BooleanCheckBoxOption STAND_STILL;
    BooleanCheckBoxOption READ_MEMORY;
    BooleanCheckBoxOption GO_BACK;
    BooleanCheckBoxOption OVERLAY_NOTES;
    //  The player tells the AI something, a voice that reads it out, the vote of
    //  the viewers (ClaudePlays_Orders.h).
    PlayerOptions TELL;
    //  The user takes over with the keyboard (ClaudePlays_Takeover.h).
    TakeoverOptions TAKEOVER;
    //  The timing of the console (ClaudePlays_Consoles.h), measured first or
    //  set by hand (ClaudePlays_Calibrate.h).
    BooleanCheckBoxOption MEASURE_TIMING;
    //  The stricter test: 100 presses, none missed, a steady picture.
    BooleanCheckBoxOption STEADINESS_TEST;
    SimpleIntegerOption<uint32_t> PRESS_MS;
    SimpleIntegerOption<uint32_t> VIDEO_DELAY_MS;

    EventNotificationsOption NOTIFICATIONS;
};


//  The list of a game that has no program of its own yet (see
//  has_only_claude_plays()): a section with AI Plays and nothing else,
//  under a card that the program draws (ClaudePlays_GameCard.h). Splatoon 3
//  has one too, with its own program between them (AIPlaysAll_SplatoonPost.h). A game that
//  gets programs gets a list of its own in VideoGames/ and the AI Plays
//  stays on top of it, as in every other list.
class GameOnlyList : public PanelListDescriptor{
public:
    explicit GameOnlyList(GameId game);

protected:
    virtual std::vector<PanelEntry> make_panels() const override;

private:
    const GameId m_game;
};


//  The list of games "Other Games": AI Plays for a game that has no
//  list of its own.
class OtherGamesList : public PanelListDescriptor{
public:
    OtherGamesList();

protected:
    virtual std::vector<PanelEntry> make_panels() const override;
};



}
}
}
#endif

/*  Pokemon FRLG AI Plays
 *
 *  AIPlaysAll's own program (experimental: not tested on a console yet,
 *  and not against the real Claude API).
 *
 *  Claude, the AI model of Anthropic, plays toward a goal the user writes
 *  down, on the user's own API key (the one of the panel "Claude").
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_ClaudePlays_H
#define PokemonAutomation_PokemonFRLG_ClaudePlays_H

#include <functional>
#include <string>
#include <vector>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/FloatingPointOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/TextEditOption.h"
#include "CommonFramework/Language.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "AIPlaysAll/Assistant/Assistant_Play.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_KeyboardTakeover.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_Engine.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_External.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_Orders.h"
#include "PokemonFRLG_ClaudeChallenge.h"
#include "PokemonFRLG_ClaudeRules.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Twitch{
    class Stream;
    class TwitchStreamOption;
}
}
namespace NintendoSwitch{
namespace PokemonFRLG{


//  What Claude gets in this program: its tools (with the session's own two,
//  "note" and "done") and its instructions. "allow_save": the user lets
//  Claude save the game. "external": the Claude is the user's own (Claude
//  Code, through the program's server), whose conversation the program
//  does not start over. (Here for the test of the interface as well, which
//  checks that they are what the API takes.)
std::vector<AIPlaysAll::Assistant::PlayTool> claude_plays_tools(bool allow_save);
//  "rules": what Claude may not do (PokemonFRLG_ClaudeRules.h). "language":
//  the game's (English, Spanish, French, German, Italian or Japanese).
//  "emulator": the game runs in mGBA, not on a Switch.
std::string claude_plays_instructions(
    bool allow_save, bool external = false,
    const ClaudeRules& rules = ClaudeRules::all(),
    Language language = Language::English,
    bool emulator = false
);
//  What Claude is told about the game itself (part of the instructions
//  above): the moves to get past things, the menus, what comes back when
//  the player leaves a map, the towns and routes of Kanto.
std::string frlg_game_knowledge();


//  A deviation of a Twitch stream (AIPlaysAll_TwitchStream.h), from a program
//  with an auto play (the AutoStory): if the chat's vote has a winner, Claude
//  plays it from where the player is, with this program's tools, without
//  saving, until it is done, its time is up or a moderator ends it. The
//  caller then goes back to its path (the AutoStory loads its save). Throws
//  as "context" does once the program is stopped.
struct ChatDeviationResult{
    //  Something was played: the game is not where the path left it.
    bool played = false;
    //  Played to its end with not one button pressed, by Claude or the
    //  streamer: the game is still where the path left it, and needs no
    //  reset to its save (a refused idea, say).
    bool untouched = false;
    bool reached = false;
    bool timed_out = false;
    //  A moderator ended it.
    bool stopped = false;
    //  For the chat and the overlay, in a sentence.
    std::string note;
    //  What ran, in order (the last 40 calls: "walk up 3; press A"), for
    //  the way back (story_trail_words()).
    std::string trail;
};
//  The last calls of a detour in one line, the oldest left out ("(...)") where
//  they are more than 40, or than the goal of the way back has room for: the
//  newest ones say where the player is now.
std::string story_trail_words(const std::vector<std::string>& calls);
struct StoryRuntime;

//  The AI takes over in the middle of the AutoStory, in front of one step of it.
struct StoryTakeOver{
    //  The AutoStory's state. What it knows for the battles (the team, the
    //  moves, who fainted) goes along and comes back.
    StoryRuntime* story = nullptr;
    //  The AI says that the step is done, after "actions" actions: empty, or why
    //  that is not taken, in words for the AI. "rt": the AI's own state.
    std::function<std::string(StoryRuntime& rt, uint64_t actions)> check;
};

//  "rescue": the goal of a rescue mission (Twitch::rescue_goal() without
//  the limit, which this adds); empty: the chat's detour.
ChatDeviationResult play_chat_deviation(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    AIPlaysAll::Twitch::Stream& stream, const AIPlaysAll::Twitch::TwitchStreamOption& option,
    const std::function<std::string(int64_t limit_ms)>& rescue_goal = nullptr,
    //  The program's options for taking the controller with the keyboard
    //  (ClaudePlays_KeyboardTakeover.h). Null: the streamer cannot.
    AIPlaysAll::ClaudePlays::TakeoverOptions* takeover_options = nullptr,
    //  For the chat's detour: where the player is and the way since the
    //  last Pokemon Center (story_where_for_claude()), or empty.
    const std::string& where = "",
    //  A rescue mission: the step the AI takes over at. Null: not known.
    const StoryTakeOver* take_over = nullptr
);


//  The AI as the AutoStory's rescuer (an option of the AutoStory,
//  experimental, off by default): one step of the story fails again and again,
//  its own recoveries and a retry from the save did not get past it. In front
//  of that step the AI gets a small budget (a cost, a time, a number of
//  actions) to do it, with this program's tools, without saving. Reached: the
//  AutoStory goes on after the step. Throws as "context" does once the program
//  is stopped.
struct StoryRescueResult{
    //  Something was played: the game is not where the save left it.
    bool played = false;
    //  Played to its end with not one button pressed, by Claude or the
    //  streamer: the game is still where the path left it, and needs no
    //  reset to its save (a refused idea, say).
    bool untouched = false;
    bool reached = false;
    bool timed_out = false;
    //  What it cost (estimated from the public prices), and what it counts for
    //  in a budget (Assistant_Play.h).
    double cost_usd = 0;
    bool cost_known = true;
    double for_budget = 0;
    //  For the log, in a sentence.
    std::string note;
};
//  What the AI is told: "where" the part, "task" its step (story_rescue_task()),
//  "failure" what went wrong the last time.
std::string story_rescue_goal(
    const std::string& where, const std::string& task, const std::string& failure, int64_t limit_ms
);
StoryRescueResult play_story_rescue(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    const std::string& goal, double max_cost, uint32_t max_actions, int64_t limit_ms,
    //  The program's options for taking the controller with the keyboard
    //  (ClaudePlays_KeyboardTakeover.h). Null: the user cannot.
    AIPlaysAll::ClaudePlays::TakeoverOptions* takeover_options = nullptr,
    //  What the video's log calls it.
    const std::string& title = "AI rescue",
    //  The step the AI takes over at. Null: not in front of a step.
    const StoryTakeOver* take_over = nullptr,
    //  It belongs to something that viewers of the stream started.
    bool viewers = false
);

//  After a chat's detour that the AutoStory paused in the middle of a step:
//  the goal for Claude to walk the player back to where the detour started
//  ("place": where that is, from the route's map data; "facing": the way
//  the player faced there, a word; "trail": ChatDeviationResult::trail),
//  played with play_story_rescue().
std::string story_detour_return_goal(
    const std::string& place, const std::string& facing, const std::string& trail, int64_t limit_ms
);


class ClaudePlays_Descriptor : public SingleSwitchProgramDescriptor{
public:
    ClaudePlays_Descriptor();
    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class ClaudePlays : public SingleSwitchProgramInstance{
public:
    using Descriptor = ClaudePlays_Descriptor;
    ClaudePlays();
    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

    using Model = AIPlaysAll::ClaudePlays::Model;

    //  The game's language: found on the screen, or one of its six. The
    //  slugs are the languages' codes (as the earlier choice saved them).
    enum class GameLanguage{
        AUTOMATIC,
        ENGLISH,
        SPANISH,
        FRENCH,
        GERMAN,
        ITALIAN,
        JAPANESE,
    };

    //  How large the pictures are that go to Claude.
    enum class Picture{
        SMALL,
        NORMAL,
        LARGE,
    };

private:
    StaticTextOption SETUP_TEXT;
    //  Who plays: the program asks Claude, or another AI program does.
    AIPlaysAll::ClaudePlays::WhoPlays WHO;
    //  The game's language: the program reads the screen in it for the
    //  rules, and Claude is told.
    EnumDropdownOption<GameLanguage> GAME_LANGUAGE;
    TextEditOption GOAL;
    EnumDropdownOption<Model> MODEL;
    SimpleIntegerOption<uint32_t> MAX_ACTIONS;
    FloatingPointOption MAX_COST;
    EnumDropdownOption<Picture> PICTURE;
    BooleanCheckBoxOption ALLOW_SAVE;
    ClaudeRulesOption RULES;
    //  A Nuzlocke, a solo run: what the player's challenge forbids.
    ClaudeChallengeOption CHALLENGE;
    BooleanCheckBoxOption OVERLAY_NOTES;
    //  The player tells the AI something, a voice reads it out, viewers vote.
    AIPlaysAll::ClaudePlays::PlayerOptions TELL;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;
    //  The user takes over with the keyboard.
    AIPlaysAll::ClaudePlays::TakeoverOptions TAKEOVER;

    EventNotificationsOption NOTIFICATIONS;
};


}
}
}
#endif

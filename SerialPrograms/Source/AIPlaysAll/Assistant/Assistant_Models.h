/*  AIPlaysAll Assistant: Models
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The one place with the Claude models the program knows: their ids as the
 *  API names them, their names, their prices and what each is good for.
 *  The chat (Assistant_Claude), its default (Assistant_Settings), AI Plays
 *  (ClaudePlays_Engine) and the watch (Assistant_Watch) all take them from
 *  here. A new model: change this file, and the names in the option "Model"
 *  of the AI Plays programs and the Twitch commentary. (The table of the AI
 *  comparison, ClaudePlays_TrialsTable, takes the names of this file.) (The tests in
 *  Assistant_SelfTest.cpp name a few ids on purpose: they check the prices.)
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Assistant_Models_H
#define PokemonAutomation_AIPlaysAll_Assistant_Models_H

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Assistant{
namespace Models{


//  The ids, as the API names them.
inline constexpr const char* HAIKU  = "claude-haiku-5-5";
inline constexpr const char* SONNET = "claude-sonnet-5-6";
inline constexpr const char* OPUS   = "claude-opus-5-6";
inline constexpr const char* FABLE  = "claude-fable-5-2";

//  What uses which, unless the user chose another.
inline constexpr const char* CHAT_DEFAULT = SONNET;     //  the chat of the panel
inline constexpr const char* PLAY_DEFAULT = HAIKU;      //  AI Plays
inline constexpr const char* WATCH        = HAIKU;      //  the look at a running program

//  With OpenAI, until the user chooses another one: OpenAI made it for looking
//  at screens, and it is one of the cheaper ones.
inline constexpr const char* OPENAI_DEFAULT = "gpt-6.1-terra";


struct Spec{
    const char* id;
    const char* name;           //  "Claude Sonnet 5.6"
    const char* line;           //  "sonnet": also matches other versions of the line ("claude-sonnet-...")
    const char* also_line;      //  another line with the same hint ("mythos"), or nullptr
    //  US dollars for a million tokens: input, output, and what a read from
    //  the cache costs compared to input. Writing to the cache (kept for 5
    //  minutes) is 1.25 times input for all of them.
    double input;
    double output;
    double cache_read_factor;
    //  A request that sends more than this many tokens costs "long_factor"
    //  times as much (0: no such rule).
    long long long_tokens;
    double long_factor;
    //  One line on what it is good for here (English; translated where shown).
    const char* hint;
};

//  In the order the panel offers them.
//  (Prices: https://platform.claude.com/docs/en/about-claude/pricing, December 2026.)
inline constexpr Spec ALL[] = {
    {SONNET, "Claude Sonnet 5.6", "sonnet", nullptr,  2.00, 10.00, 0.05,  0,      1.0,
        "Balanced: questions, and most changes to programs."},
    {OPUS,   "Claude Opus 5.6",   "opus",   nullptr,  4.00, 20.00, 0.05,  0,      1.0,
        "The strongest for building and fixing programs. Twice the price of Sonnet."},
    {HAIKU,  "Claude Haiku 5.5",  "haiku",  nullptr,  0.10, 0.50,  0.10,  100000, 5.0,
        "The fastest and by far the cheapest: questions, and playing."},
    {FABLE,  "Claude Fable 5.2",  "fable",  "mythos", 8.00, 40.00, 0.025, 0,      1.0,
        "For the hardest, longest work. Twice the price of Opus."},
};


//  The versions before these, which the API still takes: the settings of an
//  earlier build name them, and the API's own list has them. Each costs the
//  same as the version of now in its line.
struct Earlier{
    const char* id;
    const char* now;
};
inline constexpr Earlier EARLIER[] = {
    {"claude-sonnet-5-5", SONNET},
    {"claude-opus-5-5",   OPUS},
};

//  Older versions that the API still takes at a price of their own. The API's
//  list of models has them, so the chat can be set to one. (Any other version
//  counts at the price of its line, see estimate_cost().)
struct OlderPrice{
    const char* id;     //  without the date that some have after it
    double input;
    double output;
    double cache_read_factor;
};
inline constexpr OlderPrice OLDER[] = {
    {"claude-haiku-4-5",  1.00,  5.00,  0.10},
    {"claude-sonnet-5",   2.00,  10.00, 0.10},
    {"claude-sonnet-4-5", 3.00,  15.00, 0.10},
    {"claude-sonnet-4-6", 3.00,  15.00, 0.10},
    {"claude-opus-4-5",   5.00,  25.00, 0.10},
    {"claude-opus-4-6",   5.00,  25.00, 0.10},
    {"claude-opus-4-7",   5.00,  25.00, 0.10},
    {"claude-opus-4-8",   5.00,  25.00, 0.10},
    {"claude-opus-5",     5.00,  25.00, 0.10},
    {"claude-fable-5",    10.00, 50.00, 0.10},
    {"claude-mythos-5",   10.00, 50.00, 0.10},
    {"claude-fable-5-1",  10.00, 50.00, 0.025},
    {"claude-mythos-5-1", 10.00, 50.00, 0.025},
};


//  What Claude notes between two tool calls ("The door is locked, so I look for
//  the key.") is text of the answer, but with these models most of it comes as
//  a thinking block. That block is empty unless the request asks for the notes.
//  (https://platform.claude.com/docs/en/build-with-claude/thinking/progress-updates)
inline constexpr const char* NOTES_IN_THINKING[] = {
    "claude-sonnet-5-5", "claude-sonnet-5-6",
    "claude-opus-5-5",   "claude-opus-5-6",
    "claude-fable-5",    "claude-mythos-5",     //  5, 5.1 and 5.2
};

//  Saved with the settings: which of these lists the model was chosen from.
//  A choice from an earlier list moves along to the version of now, once.
//  A new model above: change this too.
inline constexpr const char* LIST = "2026-12";



}
}
}
}
#endif

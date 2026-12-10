/*  AIPlaysAll Assistant: Models
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The one place with the Claude models the program knows: their ids as the
 *  API names them, their names, their prices and what each is good for.
 *  The chat (Assistant_Claude), its default (Assistant_Settings), AI Plays
 *  (ClaudePlays_Engine) and the watch (Assistant_Watch) all take them from
 *  here. A new model: change this file only. (The tests in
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
inline constexpr const char* SONNET = "claude-sonnet-5-5";
inline constexpr const char* OPUS   = "claude-opus-5-5";
inline constexpr const char* FABLE  = "claude-fable-5-2";

//  What uses which, unless the user chose another.
inline constexpr const char* CHAT_DEFAULT = SONNET;     //  the chat of the panel
inline constexpr const char* PLAY_DEFAULT = HAIKU;      //  AI Plays
inline constexpr const char* WATCH        = HAIKU;      //  the look at a running program


struct Spec{
    const char* id;
    const char* name;           //  "Claude Sonnet 5.5"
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
//  (Prices: https://platform.claude.com/docs/en/about-claude/pricing, November 2026.)
inline constexpr Spec ALL[] = {
    {SONNET, "Claude Sonnet 5.5", "sonnet", nullptr,  2.00, 10.00, 0.05,  0,      1.0,
        "Balanced: questions, and most changes to programs."},
    {OPUS,   "Claude Opus 5.5",   "opus",   nullptr,  4.00, 20.00, 0.05,  0,      1.0,
        "The strongest for building and fixing programs. Twice the price of Sonnet."},
    {HAIKU,  "Claude Haiku 5.5",  "haiku",  nullptr,  0.10, 0.50,  0.10,  100000, 5.0,
        "The fastest and by far the cheapest: questions, and playing."},
    {FABLE,  "Claude Fable 5.2",  "fable",  "mythos", 8.00, 40.00, 0.025, 0,      1.0,
        "For the hardest, longest work. Twice the price of Opus."},
};



}
}
}
}
#endif

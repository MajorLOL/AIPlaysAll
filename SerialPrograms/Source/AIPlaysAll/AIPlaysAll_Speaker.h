/*  AIPlaysAll: says a sentence aloud on this computer
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  For a player who sees little or nothing (AI Plays, "Say aloud what the AI
 *  sees and does"). The voice is the computer's own:
 *
 *    - Windows: its default voice (SAPI);
 *    - macOS: the program "say";
 *    - Linux: "spd-say" (speech-dispatcher, with the user's own voice), or else
 *      "espeak-ng" or "espeak".
 *
 *  Nothing goes to the internet. A text goes to such a program as an argument or
 *  through its standard input, never through a shell: what an AI says is only
 *  read out.
 *
 *  say() returns at once: a thread speaks. A remark that waits is replaced by a
 *  newer one, so the voice never runs behind the game; what matters (a message
 *  or a question to the player) waits its turn. When the Speaker ends, the voice
 *  stops in the middle of a word.
 *
 *  (The commentator of the stream, AIPlaysAll_Commentary.h, has SAPI write its
 *  lines into the sound of the stream instead: another way out, and only there.)
 *
 *  No Qt in this header: programs of the games include it.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Speaker_H
#define PokemonAutomation_AIPlaysAll_Speaker_H

#include <stddef.h>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include "AIPlaysAll_PoolThread.h"

namespace PokemonAutomation{

class CancellableScope;
class UnitTestDatabase;

namespace AIPlaysAll{


//  Something that speaks. (A test has one that writes down what it is given.)
class Voice{
public:
    virtual ~Voice() = default;
    //  "important": it waits its turn. Not: a remark, that a newer one replaces.
    virtual void say(const std::string& text, bool important) = 0;
    //  Until everything is said, or "longest" went by. Throws as "scope" does
    //  once the program is stopped.
    virtual void wait_until_said(CancellableScope& scope, std::chrono::milliseconds longest) = 0;
};


//  What a voice can read out: without the marks of a formatted text (* # ` | _),
//  without links, and on one line.
std::string speakable(const std::string& text);
//  Of that, whole sentences from the start, at most "limit" bytes; a first
//  sentence longer than that is cut between two words.
std::string first_sentences(const std::string& text, size_t limit);


//  What waits to be said.
class SpeechQueue{
public:
    static constexpr size_t MOST_WAITING = 4;

    void add(const std::string& text, bool important);
    //  The next. False: none.
    bool take(std::string& text);
    void clear(){ m_waiting.clear(); }
    size_t size() const{ return m_waiting.size(); }

private:
    struct Item{
        std::string text;
        bool important;
    };
    std::deque<Item> m_waiting;
};


class Speaker final : public Voice{
public:
    //  "log": a line for the log ("problem": orange). Called on the thread.
    explicit Speaker(std::function<void(const std::string& text, bool problem)> log);
    //  Quiet at once.
    virtual ~Speaker();
    Speaker(const Speaker&) = delete;
    void operator=(const Speaker&) = delete;

    virtual void say(const std::string& text, bool important) override;
    virtual void wait_until_said(CancellableScope& scope, std::chrono::milliseconds longest) override;

    //  Why this computer cannot speak and what to do about it, for the user, in
    //  the language of the program. Empty: it can, as far as is known (Windows
    //  only says so once something is to be said).
    static std::string why_silent();

private:
    void run();

private:
    const std::function<void(const std::string& text, bool problem)> m_log;
    std::mutex m_lock;
    std::condition_variable m_cv;
    SpeechQueue m_queue;
    bool m_speaking = false;
    bool m_stopping = false;
    PoolThread m_thread;
};


void add_tests_Speaker(UnitTestDatabase& database);


}
}
#endif

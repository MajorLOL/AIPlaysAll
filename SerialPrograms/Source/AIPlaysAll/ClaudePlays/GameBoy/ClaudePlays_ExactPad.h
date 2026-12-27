/*  AIPlaysAll AI Plays: the pad of an emulator, frame by frame
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the game experts of the Game Boy have in common: buttons held for an
 *  exact number of the game's frames, and the input of a tool read without
 *  every file having its own way of it.
 *
 *  No Qt in this header.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_ExactPad_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_ExactPad_H

#include <stdint.h>
#include <chrono>
#include <string>
#include <vector>
#include "../ClaudePlays_Engine.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{

class PlayConsole;


//  Buttons held together ("RIGHT", "B"; none: the pad is let go) for a number
//  of frames.
struct PadStep{
    std::vector<std::string> buttons;
    int frames = 0;
};
//  How long that many frames of a Game Boy last, for PlayConsole::hold().
std::chrono::milliseconds frames_time(int frames);

class ExactPad{
public:
    explicit ExactPad(PlayConsole& console) : m_console(console){}

    //  Plays the steps one right after the other (nothing is let go for a
    //  frame between two that hold the same button), waits until they are over
    //  and has the game stand still again: the memory then shows what came of
    //  them.
    void play(const std::vector<PadStep>& steps);
    void hold(const std::vector<std::string>& buttons, int frames);
    //  Presses a button for "frames", then nothing for "after".
    void press(const std::string& button, int frames = 6, int after = 10);
    void wait(int frames);

    //  The frames that all of the above took, for a tool that has to come back.
    int frames() const{ return m_frames; }

private:
    PlayConsole& m_console;
    int m_frames = 0;
};


//  The input of a call: an object with numbers, words, yes or no, and lists.
class ToolInput{
public:
    explicit ToolInput(const PlayCall& call);

    bool has(const std::string& name) const;
    int integer(const std::string& name, int fallback, int lowest, int highest) const;
    //  In small letters, without the white space around it. Empty: not given.
    std::string word(const std::string& name) const;
    //  As it was written.
    std::string text(const std::string& name) const;
    bool yes(const std::string& name, bool fallback) const;
    //  A list of steps: [{"buttons": ["RIGHT", "A"], "frames": 20}, ...]. What
    //  is wrong with it in "problem" (empty: nothing). Buttons are a Game
    //  Boy's.
    std::vector<PadStep> steps(const std::string& name, int most_steps, int most_frames, std::string& problem) const;
    //  A list of words or a single word.
    std::vector<std::string> words(const std::string& name) const;

private:
    struct Value{
        std::string name;
        enum class Kind{ NUMBER, WORD, YES_NO, WORDS, STEPS, OTHER } kind = Kind::OTHER;
        double number = 0;
        std::string word;
        bool yes = false;
        std::vector<std::string> words;
        std::vector<PadStep> steps;
    };
    std::vector<Value> m_values;
    const Value* find(const std::string& name) const;
};


//  A result of a tool.
PlayResult tool_result(std::string text);
PlayResult tool_error(std::string text);

//  "3 tiles", "1 tile"
std::string count_words(int count, const std::string& one, const std::string& more);
//  Two digits a byte, as the old games count: 0x42 is 42.
int from_bcd(uint8_t value);


}
}
}
#endif

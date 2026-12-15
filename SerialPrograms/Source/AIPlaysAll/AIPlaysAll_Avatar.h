/*  AIPlaysAll: the avatar of the commentator on the stream
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A small figure of AIPlaysAll's own (no picture files: drawn here with
 *  QPainter) in a corner of the game on the stream without OBS. It looks
 *  calm, and while the commentator speaks its mouth moves with the voice;
 *  its face follows what happened: happy at a badge, sad at a lost battle,
 *  surprised at a shiny. (MajorLOL, 15 December 2026.)
 *
 *  An original figure: not Claude's or Anthropic's logo, not a character of
 *  a game.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Avatar_H
#define PokemonAutomation_AIPlaysAll_Avatar_H

#include <stdint.h>
#include <cmath>
#include <string>
#include <QImage>
#include "AIPlaysAll_Commentary.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Avatar{


enum class Style{
    ROBOT,          //  a small robot with a screen for a face
    CONTROLLER,     //  a gamepad with a face
    BLOB,           //  a round blue figure with a play button
};
constexpr int STYLE_COUNT = 3;
//  "Robot", for the option and the log.
const char* style_name(Style style);

enum class Mood{
    CALM,
    HAPPY,
    SAD,
    SURPRISED,
    //  (MajorLOL, 15 December 2026: more faces.)
    THINKING,       //  the chat votes
    SLEEPY,         //  training (grinding)
    LOVE,           //  a sub, bits or a raid
};
constexpr int MOOD_COUNT = 7;
const char* mood_name(Mood mood);


//  The figure, "size" pixels square (transparent around it).
//  "mouth": 0 closed to 1 wide open. "blink": the eyes are closed.
//  "look": where the eyes look, -1 left to 1 right (and up a little).
QImage draw(Style style, Mood mood, double mouth, bool blink, int size, double look = 0);


//  ---- What the stream asks each picture ----

//  How the figure looks at "now" (ms): the mood of the commentator's line
//  while it shows, the mouth with the spoken voice (or, without a voice,
//  moving while the line is read), a blink every few seconds.
struct Pose{
    Mood mood = Mood::CALM;
    double mouth = 0;
    bool blink = false;
    double look = 0;    //  -1 to 1 (draw())
    double grow = 1;    //  how much bigger than its size it is drawn
    bool operator==(const Pose& other) const{
        return mood == other.mood && blink == other.blink
            && (int)(mouth * 4 + 0.5) == (int)(other.mouth * 4 + 0.5)
            && (int)std::lround(look * 4) == (int)std::lround(other.look * 4)
            && (int)std::lround(grow * 40) == (int)std::lround(other.grow * 40);
    }
};

//  What goes on while no line shows: the face it makes then.
enum class Idle{
    NONE,
    VOTING,     //  the chat votes: thinking
    DETOUR,     //  the AI plays a detour: it looks at the game
    TRAINING,   //  grinding: sleepy
    STARTLED,   //  a wild Pokemon jumped out (Commentary::startled())
};
//  "line": a line of the commentator shows ("event": what it is about,
//  "line_age_ms": since it came, "line_chars": its length); "voice_level":
//  how loud the spoken voice is now (0-1), below 0 when nothing is spoken.
//  "idle": what goes on (the face without a line, and where it looks). A
//  new line of a badge or the Champion makes it bigger for a moment.
Pose pose_at(
    int64_t now,
    bool line, Commentary::Event event, int64_t line_age_ms, size_t line_chars,
    double voice_level, Idle idle = Idle::NONE
);
//  How long it is bigger after a badge.
constexpr int64_t GROW_MS = 1600;

//  The mood for an event of the commentator.
Mood mood_of(Commentary::Event event);


//  The checks of this file: empty if all is well.
std::string avatar_test_failures();


}
}
}
#endif

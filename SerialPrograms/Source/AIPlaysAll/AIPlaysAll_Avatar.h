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
};
const char* mood_name(Mood mood);


//  The figure, "size" pixels square (transparent around it).
//  "mouth": 0 closed to 1 wide open. "blink": the eyes are closed.
QImage draw(Style style, Mood mood, double mouth, bool blink, int size);


//  ---- What the stream asks each picture ----

//  How the figure looks at "now" (ms): the mood of the commentator's line
//  while it shows, the mouth with the spoken voice (or, without a voice,
//  moving while the line is read), a blink every few seconds.
struct Pose{
    Mood mood = Mood::CALM;
    double mouth = 0;
    bool blink = false;
    bool operator==(const Pose& other) const{
        return mood == other.mood && blink == other.blink
            && (int)(mouth * 4 + 0.5) == (int)(other.mouth * 4 + 0.5);
    }
};
//  "line": a line of the commentator shows ("event": what it is about,
//  "line_age_ms": since it came, "line_chars": its length); "voice_level":
//  how loud the spoken voice is now (0-1), below 0 when nothing is spoken.
Pose pose_at(
    int64_t now,
    bool line, Commentary::Event event, int64_t line_age_ms, size_t line_chars,
    double voice_level
);

//  The mood for an event of the commentator.
Mood mood_of(Commentary::Event event);


//  The checks of this file: empty if all is well.
std::string avatar_test_failures();


}
}
}
#endif

/*  Audio Input Check
 *
 *  AIPlaysAll: for programs that listen to the game. A program that finds a
 *  shiny by its sound looks the same with and without sound: without this
 *  check it runs for hours and can never find anything.
 *
 *  "No sound" here means that no audio comes in at all: the audio input is
 *  "None", is not connected or does not start. A quiet game still sends audio,
 *  so silence is fine.
 *
 */

#ifndef PokemonAutomation_CommonTools_AudioInputCheck_H
#define PokemonAutomation_CommonTools_AudioInputCheck_H

#include <chrono>
#include <string>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"

namespace PokemonAutomation{

class AudioFeed;
class CancellableScope;
class Logger;


//  What the user can do when a program hears nothing at all.
std::string no_audio_message();

//  The audio input is "None": nothing will ever come in.
bool audio_input_is_none(const AudioFeed& audio);

//  Wait until new audio comes in. Returns at once when it does (about 0.05
//  seconds with a working audio input), and false after "timeout".
bool wait_for_audio(
    AudioFeed& audio, CancellableScope& scope,
    std::chrono::milliseconds timeout
);

//  For the start of a program that cannot do its work without sound: stops it
//  (UserSetupError) when no audio comes in. "extra" is added to the message.
//
//  The default timeout is for an audio input that starts late: AudioSession
//  resets one that gives nothing after 5 and 10 seconds, so it gets two more
//  tries. (Later it does that less often; this check makes it start over.)
void assert_audio_input(
    Logger& logger, AudioFeed& audio, CancellableScope& scope,
    const std::string& extra = "",
    std::chrono::milliseconds timeout = std::chrono::milliseconds(15000)
);

//  For the start of a program that also works without sound: one line in the
//  log when no audio comes in. "consequence" says what the program misses.
void warn_if_no_audio_input(
    Logger& logger, AudioFeed& audio, CancellableScope& scope,
    const std::string& consequence,
    std::chrono::milliseconds timeout = std::chrono::milliseconds(3000)
);


void add_tests_AudioInputCheck(UnitTestDatabase& database);



}
#endif

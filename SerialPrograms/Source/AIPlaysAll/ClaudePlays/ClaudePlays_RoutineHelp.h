/*  AIPlaysAll AI Plays: what the tools of a game on a console are made with
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The experts that run routines of a game's other programs for the AI
 *  (ClaudePlays_ScarletViolet.h, ClaudePlays_SwordShield.h and the others) take
 *  the same kind of input and answer in the same way. This is what they share.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_RoutineHelp_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_RoutineHelp_H

#include <stdint.h>
#include <chrono>
#include <functional>
#include <string>
#include <vector>
#include <QJsonObject>
#include "ClaudePlays_Engine.h"

namespace PokemonAutomation{

class VideoStream;
struct ImageFloatBox;
template <typename ControllerType> class ControllerContext;
namespace NintendoSwitch{
    class ProController;
}

namespace AIPlaysAll{
namespace ClaudePlays{

class PlayConsole;

namespace RoutineHelp{


//
//  What a tool answers.
//

//  It worked, or it stopped where the AI can go on.
PlayResult says(std::string text);
//  It did not. ("Nothing was done." at the end, when nothing was.)
PlayResult refused(std::string why);


//
//  What a tool is given.
//

QJsonObject input_of(const PlayCall& call);
//  A whole number, or "if_missing"; pulled into "low" to "high".
int64_t number_of(const QJsonObject& input, const char* name, int64_t if_missing, int64_t low, int64_t high);
//  A word, in lower case, without the spaces around it.
std::string text_of(const QJsonObject& input, const char* name);


//
//  How a tool is described.
//

//  ["a","b"], for an "enum".
std::string json_names(const std::vector<std::string>& names);
//  "properties": the inside of the schema's "properties" ("" for none).
//  "required": the names that have to be there, with their quotes.
PlayTool tool_of(const char* name, const char* description, const std::string& properties, const char* required = "");


//
//  Reading.
//

//  Without line breaks and double spaces.
std::string on_one_line(const std::string& text);
//  The text in a part of the screen as it is now. Empty: none, or no picture.
std::string read_part(PlayConsole& console, VideoStream& stream, const ImageFloatBox& box);
//  In small letters, and with one letter for those that are often read as each
//  other ("evoiving").
std::string plain_letters(const std::string& text);
//  A text that says that a Pokemon evolves: B would stop that.
bool is_about_evolving(const std::string& text);
//  "1. ...", "2. ...", each after a line break.
std::string numbered(const std::vector<std::string>& texts);


//
//  Time.
//

//  Runs "routine" for at most "limit". False: it took longer, and was stopped.
//  (Many routines of the programs try again without end. What they throw goes
//  on to PlayConsole::run_routine().)
bool within(
    ControllerContext<NintendoSwitch::ProController>& context, std::chrono::milliseconds limit,
    const std::function<void(ControllerContext<NintendoSwitch::ProController>&)>& routine
);


}
}
}
}
#endif

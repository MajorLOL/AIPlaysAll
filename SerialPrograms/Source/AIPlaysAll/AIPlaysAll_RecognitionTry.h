/*  Try a File of Repairs (AIPlaysAll)
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  "--recognition-try <file.json> [picture...]": what this build makes of a file of repairs for the screens of a game, and of pictures of that
 *  game with it (for who makes a repair, docs/RECOGNITION.md). It says so on the console and in <file.json>.txt (the Windows program has no
 *  console). The exit code is 0 when nothing of the file is left out.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_RecognitionTry_H
#define PokemonAutomation_AIPlaysAll_RecognitionTry_H

namespace PokemonAutomation{
namespace AIPlaysAll{


bool is_recognition_try(int argc, char** argv);
int run_recognition_try(int argc, char** argv);


}
}
#endif

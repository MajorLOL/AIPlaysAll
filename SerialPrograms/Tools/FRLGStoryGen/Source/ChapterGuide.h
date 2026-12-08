/*  FRLG Story Generator: the guide to the AutoStory's chapters (chapter_guide.py)
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_FRLGStoryGen_ChapterGuide_H
#define PokemonAutomation_FRLGStoryGen_ChapterGuide_H

#include <string>

namespace PokemonAutomation{
namespace FRLGStoryGen{


//  docs/FRLG-AUTOSTORY.md (CRLF) for the repository at repo: it reads
//  SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/START-POSITIONS.md and
//  looks for pictures in docs/images/frlg-autostory/.
std::string chapter_guide(const std::string& repo);



}
}
#endif

/*  PokemonLZA - Same Ratings
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#ifndef PokemonAutomation_PokemonLZA_SameRatings_H
#define PokemonAutomation_PokemonLZA_SameRatings_H

#include <stddef.h>
#include <string>
#include "Pokemon/Inference/Pokemon_IvJudgeReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


bool nothing_was_read(const Pokemon::IvJudgeReader::Results& ratings);


//  Notices that every reset gives the same Pokemon: its stats were set before the
//  backup save, or the backup save is from after the catch. With three IVs that
//  are always perfect, two in a row are alike about once in 500 times.
class SameRatings{
public:
    //  True once four in a row have the same six ratings.
    bool add(const Pokemon::IvJudgeReader::Results& ratings);

private:
    std::string m_last;
    size_t m_in_a_row = 0;
};



}
}
}
#endif

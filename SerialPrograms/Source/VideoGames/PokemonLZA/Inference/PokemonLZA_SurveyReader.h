/*  PokemonLZA - Survey reader
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Hyperspace (Mega Dimension) shows the survey at the top right: a bar with the
 *  points so far, and under it a row for each task. The dial at the top left
 *  counts down the calories. The numbers look the same in every language of the
 *  game, so they are matched with the shapes of its digits, without OCR.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_SurveyReader_H
#define PokemonAutomation_PokemonLZA_SurveyReader_H

#include <cstddef>
#include <optional>
#include <string>
#include <vector>
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"

namespace PokemonAutomation{
    class Logger;
namespace NintendoSwitch{
namespace PokemonLZA{


//  A task that is complete keeps its row.
struct SurveyTask{
    int done = 0;
    int need = 0;
    //  0: they can not be read now.
    int points = 0;
    //  0 is the top one.
    size_t row = 0;

    bool complete() const{
        return done >= need;
    }
};

struct SurveyStatus{
    //  The bar shows, and `share` is its colored part: 0 to 1.
    bool bar = false;
    double share = 0;
    //  All the points are there. The bar says "MAX" then, and has no numbers. `share` is 1 only now.
    bool full = false;
    //  Only when both were read and agree with the colored part. `have` runs up for a moment when
    //  points are added.
    std::optional<int> have;
    std::optional<int> need;
    //  The rows whose count can be read, from the top.
    std::vector<SurveyTask> tasks;
    //  How many rows show, also those that are not in `tasks`.
    size_t rows = 0;

    std::string to_str() const;
};

//  nullopt: neither the bar nor a task can be read.
std::optional<SurveyStatus> read_survey(Logger& logger, const ImageViewRGB32& screen);

//  The calories on the dial; nullopt: they can not be read.
std::optional<int> read_calories(const ImageViewRGB32& screen);

//  The dial shows. Menus and the full map hide it.
bool is_in_hyperspace(const ImageViewRGB32& screen);



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif

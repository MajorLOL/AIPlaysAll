/*  LGPE Story Generator: walks measured on pictures of the game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  There is no decompilation of Let's Go to read maps from, as there is of
 *  FireRed. So its walks are measured on a recording of someone who plays the
 *  story: how far each picture is from the one before it, and what the ground
 *  looks like there (GroundView: brightness, no picture).
 *
 */

#ifndef PokemonAutomation_LGPEStoryGen_Measure_H
#define PokemonAutomation_LGPEStoryGen_Measure_H

#include <map>
#include <string>
#include <vector>
#include "VideoGames/PokemonLGPE/Programs/AutoStory/PokemonLGPE_AutoStoryGround.h"
#include "Spec.h"

namespace PokemonAutomation{
namespace LGPEStoryGen{


using NintendoSwitch::PokemonLGPE::GroundPicture;
using NintendoSwitch::PokemonLGPE::GroundPoint;
using NintendoSwitch::PokemonLGPE::GroundView;


//  A place along a walk, seen from the first one.
struct Place{
    //  In hundredths of a tile, so that the data is the same on every system.
    int x = 0;
    int y = 0;
    std::string view;       //  GroundView::to_text().
    //  From here to the next place the floor moves the player.
    bool slide = false;
};
struct MeasuredWalk{
    std::string name;
    std::vector<Place> places;
};

//  Data/walks.txt.
std::vector<MeasuredWalk> read_walks(const std::string& path);
void write_walks(const std::string& path, const std::vector<MeasuredWalk>& walks);


//  The pictures of a recording: "<folder>/frames.bin", each 96 x 54 bytes, and
//  "<folder>/times.txt", a line with the second of each.
class Frames{
public:
    explicit Frames(const std::string& folder);
    size_t size() const{ return m_times.size(); }
    double second(size_t index) const{ return m_times[index]; }
    const GroundView& view(size_t index);

private:
    static constexpr size_t FRAME = GroundPicture::WIDTH * GroundPicture::HEIGHT;
    std::string m_data;
    std::vector<double> m_times;
    std::map<size_t, GroundView> m_views;
};

//  Measures the walk of these seconds (from and to, for each stretch).
//  "report": a line for each spot that is hard to follow.
MeasuredWalk measure(
    const WalkSource& source, Frames& frames,
    std::vector<std::string>& report
);


}
}
#endif

/*  Black Screen Detector
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_CommonTools_BlackBorderDetector_H
#define PokemonAutomation_CommonTools_BlackBorderDetector_H

#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonTools/VisualDetector.h"

namespace PokemonAutomation{


class BlackBorderDetector : public StaticScreenDetector{
public:
    BlackBorderDetector();

    virtual void make_overlays(VideoOverlaySet& items) const override;
    virtual bool detect(const ImageViewRGB32& screen) override;

private:
    ImageFloatBox m_top;
    ImageFloatBox m_bottom;
    ImageFloatBox m_left;
    ImageFloatBox m_right;
//    ImageFloatBox m_body;
};


//  AIPlaysAll: the whole picture is black, not only its edges: there is no
//  picture at all (the console is asleep, a game fades to black, ...). The
//  detector above says "black border" to that too. False for a dark scene, and
//  for a black screen with a line of text or a small icon on it. False for an
//  empty image.
bool is_black_all_over(const ImageViewRGB32& screen);


void add_tests_BlackBorderDetector(UnitTestDatabase& database);



}
#endif

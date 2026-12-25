/*  AIPlaysAll Mega Man: what the programs of both series share
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Used by AIPlaysAll_BattleNetwork5 and AIPlaysAll_StarForce, the programs
 *  of the two Mega Man collections on the Switch:
 *
 *    - PadPress: one press of a plan. The plans have no controller in them
 *      and are tested (add_tests_MegaMan()).
 *    - A plain screen: the moment that a part of the picture is only black
 *      or only white. Both series fade to one when a menu, a battle or a
 *      reward opens or closes. That is the same in every language, with
 *      every border and every wallpaper, so it is what the programs wait for.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_MegaMan_H
#define PokemonAutomation_AIPlaysAll_MegaMan_H

#include <chrono>
#include <cstdint>
#include <functional>
#include <vector>
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonTools/VisualDetector.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "NintendoSwitch/Controllers/NintendoSwitch_ControllerButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"

namespace PokemonAutomation{
    class VideoStream;
namespace AIPlaysAll{


//  One press: the buttons, the d-pad and the left stick together, held for
//  "hold_ms", then nothing for "wait_ms".
struct PadPress{
    NintendoSwitch::Button buttons = NintendoSwitch::BUTTON_NONE;
    NintendoSwitch::DpadPosition dpad = NintendoSwitch::DPAD_NONE;
    //  -1, 0 or 1. Up is 1, as the controllers have it.
    int stick_x = 0;
    int stick_y = 0;
    uint32_t hold_ms = 0;
    uint32_t wait_ms = 0;
};
using PadPlan = std::vector<PadPress>;

PadPress pad_button(NintendoSwitch::Button button, uint32_t hold_ms, uint32_t wait_ms);
PadPress pad_dpad(NintendoSwitch::DpadPosition dpad, uint32_t hold_ms, uint32_t wait_ms);
PadPress pad_stick(int x, int y, uint32_t hold_ms, uint32_t wait_ms);

//  "button" again and again, for about "duration_ms" (at least once).
PadPlan plan_mash(NintendoSwitch::Button button, uint32_t duration_ms, uint32_t hold_ms = 80, uint32_t wait_ms = 120);

uint64_t plan_ms(const PadPlan& plan);

//  Sends the presses of a plan. They go to the board ahead of time.
void press_plan(NintendoSwitch::ProControllerContext& context, const PadPlan& plan);



enum class PlainScreen{
    NO,
    BLACK,
    WHITE,
};
//  Whether this part of the picture is only black or only white.
PlainScreen read_plain_screen(const ImageViewRGB32& screen, const ImageFloatBox& box);

//  The middle of the picture: in the game with every layout, border and
//  wallpaper of the collections.
const ImageFloatBox& middle_of_the_screen();

class PlainScreenDetector : public StaticScreenDetector{
public:
    PlainScreenDetector(const ImageFloatBox& box, bool black, bool white);

    virtual void make_overlays(VideoOverlaySet& items) const override;
    virtual bool detect(const ImageViewRGB32& screen) override;

private:
    ImageFloatBox m_box;
    bool m_black;
    bool m_white;
};
using PlainScreenWatcher = DetectorToFinder<PlainScreenDetector>;

//  Presses "plan" until the middle of the picture is plain, and then until it
//  shows something again. False: the plan ended and it was never plain.
bool press_until_plain_screen(
    VideoStream& stream, NintendoSwitch::ProControllerContext& context,
    const PadPlan& plan, bool black = true, bool white = true
);


void add_tests_MegaMan(UnitTestDatabase& database);



}
}
#endif

/*  Three-Segment Dudunsparce Finder
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: Upstream left this unfinished. It evolves every Dunsparce of the
 *  boxes and keeps a picture of the 3D model of each. It does not recognize the
 *  form: the small pictures in the boxes are the same for both, and no picture
 *  of the two models was available to tell them apart. That look is left to the
 *  user. Upstream's TestDudunsparceFormDetector looks at the same view of the
 *  boxes, but its trained model is not in the repository.
 */

#ifndef PokemonAutomation_PokemonSV_ThreeSegmentDudunsparceFinder_H
#define PokemonAutomation_PokemonSV_ThreeSegmentDudunsparceFinder_H

#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "AIPlaysAll/AIPlaysAll_ResetPictures.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{


//  Everything from 0. The number of the picture: 1 to 30 are the first box, one
//  column after the other from top to bottom, 31 to 60 the second one.
uint64_t dudunsparce_picture_number(size_t box, size_t column, size_t row);

//  The box system shows the 3D model of the Pokemon under the cursor, instead of
//  its stats. The button for this is "+".
bool box_displays_pokemon(const ImageViewRGB32& screen);


class ThreeSegmentDudunsparceFinder_Descriptor : public SingleSwitchProgramDescriptor{
public:
    ThreeSegmentDudunsparceFinder_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};



class ThreeSegmentDudunsparceFinder : public SingleSwitchProgramInstance{
public:
    using Descriptor = ThreeSegmentDudunsparceFinder_Descriptor;
    ThreeSegmentDudunsparceFinder();
    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    class Run;

private:
    StaticTextOption INSTRUCTIONS;

    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    OCR::LanguageOCROption LANGUAGE;
    SimpleIntegerOption<uint8_t> BOXES;
    SimpleIntegerOption<uint16_t> LEVEL_CANDIES;
    SimpleIntegerOption<uint16_t> CANDIES;
    AIPlaysAll::ResetPicturesOption PICTURES;

    EventNotificationOption NOTIFICATION_EVOLVED;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};


void add_tests_ThreeSegmentDudunsparceFinder(UnitTestDatabase& database);


}
}
}
#endif

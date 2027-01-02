/*  Max Lair Enter Lobby
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <set>
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonTools/Images/ImageManip.h"
#include "CommonTools/Images/ImageFilter.h"
#include "CommonTools/Images/SolidColorTest.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/OCR/OCR_NumberReader.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "Tests/ImageUnitTest.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_SelectionArrowFinder.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_DialogBoxDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_YCommDetector.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_Internet.h"
#include "VideoGames/PokemonSwSh/MaxLair/Inference/PokemonSwSh_MaxLair_Detect_Lobby.h"
#include "PokemonSwSh_MaxLair_Run_EnterLobby.h"

//#include <iostream>
//using std::cout;
//using std::endl;

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{
namespace MaxLairInternal{



class GreyDialogDetector : public StaticScreenDetector{
public:
    GreyDialogDetector(Color color = COLOR_RED)
        : m_color(color)
        , m_box0(0.180, 0.815, 0.015, 0.030)
        , m_box1(0.785, 0.840, 0.030, 0.050)
    {}

    virtual void make_overlays(VideoOverlaySet& items) const override{
        items.add(m_color, m_box0);
        items.add(m_color, m_box1);
    }
    virtual bool detect(const ImageViewRGB32& screen) override{
        ImageStats stats0 = image_stats(extract_box_reference(screen, m_box0));
        if (!is_grey(stats0, 0, 200, 10)){
            return false;
        }
        ImageStats stats1 = image_stats(extract_box_reference(screen, m_box1));
        if (!is_grey(stats1, 0, 200, 10)){
            return false;
        }
        return true;
    }

private:
    Color m_color;
    ImageFloatBox m_box0;
    ImageFloatBox m_box1;
};
class GreyDialogWatcher : public DetectorToFinder<GreyDialogDetector>{
public:
    GreyDialogWatcher(Color color = COLOR_RED)
         : DetectorToFinder("GreyDialogWatcher", std::chrono::milliseconds(250), color)
    {}
};




const ImageFloatBox ORE_QUANTITY_BOX(0.945, 0.010, 0.0525, 0.050);

//  Returns the "xNNN" above the prompt to pay ore. Negative if it isn't readable.
int16_t read_ore(Logger& logger, const ImageViewRGB32& screen){
    ImageRGB32 image = to_blackwhite_rgb32_range(
        extract_box_reference(screen, ORE_QUANTITY_BOX),
        true,
        0xff808080, 0xffffffff
    );
    ImageRGB32 filtered = pad_image(image, 10, 0xffffffff);
    int ore = OCR::read_number(logger, filtered);
    return ore < 0 || ore > 999 ? (int16_t)-1 : (int16_t)ore;
}

//  AIPlaysAll: The program stops or changes what it does because of this number,
//  so don't trust it until it has read the same two times.
int16_t read_ore(VideoStream& stream, ProControllerContext& context){
    std::set<int16_t> seen;
    for (size_t c = 0; c < 5; c++){
        if (c != 0){
            context.wait_for(200ms);
        }
        int16_t ore = read_ore(stream.logger(), stream.video().snapshot());
        if (ore >= 0 && !seen.insert(ore).second){
            return ore;
        }
    }
    stream.log("Unable to read the ore.", COLOR_RED);
    return -1;
}


std::shared_ptr<const ImageRGB32> enter_lobby(
    const ProgramInfo& info,
    VideoStream& stream, ProControllerContext& context,
    size_t boss_slot, bool connect_to_internet,
    OreKeeper& ore,
    bool save_entrance
){
    pbf_mash_button(context, BUTTON_B, 2000ms);

    if (connect_to_internet){
        connect_to_internet_with_inference(info, stream, context);
    }

//    VideoOverlaySet boxes(stream.overlay());

//    arrow_detector.make_overlays(boxes);
//    dialog_detector.make_overlays(boxes);

//    OverlayBoxScope ore_box(stream.overlay(), {0.900, 0.015, 0.020, 0.040});
    //  The top of the ore bar sits just below the "xNNN" ore counter. Start the box 2 px below the
    //  counter: on some capture cards the block-compression ringing of the digits bleeds into the
    //  first two rows, pushing the stddev sum right up against the is_solid limit so the prompt
    //  is missed (and then "Boss Slot" silently falls back to Slot 1, see issue #1925).
    OverlayBoxScope ore_box(stream.overlay(), {0.930, 0.052, 0.065, 0.008});
    OverlayBoxScope ore_quantity(stream.overlay(), ORE_QUANTITY_BOX);

    size_t arrow_count = 0;
    size_t ore_dialog_count = 0;
    VideoSnapshot entrance;
    WallClock deadline = current_time() + std::chrono::seconds(120);
    while (current_time() < deadline){
        YCommIconWatcher overworld(COLOR_CYAN);
        WhiteDialogBoxWatcher white_dialog(COLOR_RED);
        SelectionArrowWatcher arrow_detector(
            stream.overlay(),
            ImageFloatBox(0.350, 0.450, 0.500, 0.400)
        );
        GreyDialogWatcher big_dialog(COLOR_RED);
        LobbyWatcher lobby(COLOR_BLUE, false);
        context.wait_for_all_requests();
        int ret = wait_until(
            stream, context, std::chrono::seconds(30),
            {
                overworld,
                white_dialog,
                arrow_detector,
                big_dialog,
                lobby,
            }
        );
        context.wait_for(100ms);

        //  If we detected the dialog arrow, we need to disambiguate.
        while (ret == 2){
            stream.log("Detected selection arrow.");

            //  Wait for screen to settle.
            context.wait_for(250ms);
            VideoSnapshot screen = stream.video().snapshot();

            if (lobby.detect(screen)){
                ret = 4;
                break;
            }

            arrow_count++;
            ImageStats ore_stats = image_stats(extract_box_reference(screen, ore_box));
            if (is_solid(ore_stats, {0.594724, 0.405276, 0.})){
                stream.log("Need to pay ore.", COLOR_PURPLE);

                arrow_count = 0;
                bool was_earning = ore.earning();
                switch (ore.on_ask_to_pay(read_ore(stream, context))){
                case OreKeeper::Decision::PAY:
                    break;
                case OreKeeper::Decision::UNREADABLE:
                    OperationFailedExceptionWithScreenshot::fire(
                        ErrorReportMode::NO_ERROR_REPORT,
                        "Unable to read how much ore you have. Program stopped before paying.",
                        stream
                    );
                case OreKeeper::Decision::STOP:
                    if (ore.limits().keep == OreLimits().keep){
                        OperationFailedExceptionWithScreenshot::fire(
                            ErrorReportMode::NO_ERROR_REPORT,
                            "You have less than 20 ore. Program stopped. (Quantity: " + ore.last_seen().to_str() + ")",
                            stream
                        );
                    }
                    //  This is the player's own limit, so it's not an error.
                    //  Say no to paying. The caller stops all the Switches.
                    ore.set_stop_message(
                        "Stopped to keep " + std::to_string(ore.limits().keep) +
                        " Dynite Ore. (You have: " + ore.last_seen().to_str() + ")"
                    );
                    stream.log(ore.stop_message(), COLOR_PURPLE);
                    pbf_mash_button(context, BUTTON_B, 5000ms);
                    context.wait_for_all_requests();
                    return std::make_shared<ImageRGB32>();
                }
                if (!was_earning && ore.earning()){
                    stream.log("Low on ore. Finishing adventures until there is enough again.", COLOR_PURPLE);
                }

                ore_dialog_count++;
                if (ore_dialog_count >= 2){
                    OperationFailedExceptionWithScreenshot::fire(
                        ErrorReportMode::NO_ERROR_REPORT,
                        "Unable to start adventure. Are you out of ore? (Quantity: " + ore.last_seen().to_str() + ")",
                        stream
                    );
                }
            }else if (arrow_count == 2){
                //  Select a boss.
                stream.log("Detected boss selection.");
                //  Finishing an adventure can use up its path. So while earning ore,
                //  play against any boss to keep the path in the slot.
                if (boss_slot > 0 && !ore.earning()){
                    for (size_t c = 1; c < boss_slot; c++){
                        pbf_press_dpad(context, DPAD_DOWN, 160ms, 400ms);
                    }
                    pbf_press_button(context, BUTTON_A, 160ms, 1000ms);
                }else{
                    pbf_press_button(context, BUTTON_B, 160ms, 1000ms);
                }
            }

            pbf_press_button(context, BUTTON_A, 160ms, 840ms);
            break;
        }


        switch (ret){
        case 0:
            stream.log("Detected overworld.");
            pbf_press_button(context, BUTTON_A, 160ms, 840ms);
            continue;

        case 1:
            stream.log("Detected dialog prompt.");
            pbf_press_button(context, BUTTON_B, 160ms, 840ms);
            continue;

        case 2:
            continue;

        case 3:{
            stream.log("Detected save dialog.");
            context.wait_for_all_requests();
            entrance = stream.video().snapshot();
            if (save_entrance){
                static int c = 0;
                entrance->save("entrance-" + std::to_string(c++) + ".png");
            }
            pbf_press_button(context, BUTTON_A, 160ms, 5000ms);
            continue;
        }
        case 4:
            stream.log("Detected lobby.");
            return std::move(entrance.frame);

        default:
#if 0
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "enter_lobby(): No recognized state after 30 seconds.",
                stream
            );
#endif
            return std::make_shared<ImageRGB32>();
        }
    }

    return std::make_shared<ImageRGB32>();
}




//  The number of ore on that same prompt.
class Test_MaxLairEnterLobbyOreQuantity : public ImageUnitTest{
public:
    Test_MaxLairEnterLobbyOreQuantity(const std::string& image, int16_t expected)
        : ImageUnitTest("PokemonSwSh::MaxLairEnterLobbyOreQuantity - " + image, {image})
        , m_expected(expected)
    {}

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        int16_t ore = read_ore(logger, images[0]);
        if (ore == m_expected){
            return UnitTestResult(true);
        }
        return UnitTestResult(
            UnitTestResult::FAILED,
            "Expected " + std::to_string(m_expected) + ", got " + std::to_string(ore)
        );
    }

private:
    int16_t m_expected;
};


//  The ore-payment prompt check of enter_lobby(): the bar behind the "pay N ore?" dialog is a
//  solid warm color. Regression test for #1925: on captures where the "xNNN" ore counter above
//  the bar causes block-compression ringing, the check used to sit right at the is_solid stddev
//  limit, so the prompt was missed and "Boss Slot" silently fell back to Slot 1.
class Test_MaxLairEnterLobbyOrePrompt : public ImageUnitTest{
public:
    Test_MaxLairEnterLobbyOrePrompt(const std::string& image)
        : ImageUnitTest("PokemonSwSh::MaxLairEnterLobbyOrePrompt - " + image, {image})
        , m_check(0.930, 0.052, 0.065, 0.008, 0.594724, 0.405276, 0.)
    {}

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        const ImageRGB32& image = images[0];
        bool detected = m_check.check(image);
        if (detected){
            return UnitTestResult(true);
        }
        return UnitTestResult(UnitTestResult::FAILED, m_check.debug_string(image));
    }

private:
    ImageSolidCheck m_check;
};




void add_tests_MaxLairEnterLobbyOrePrompt(UnitTestDatabase& database){
    database.add<Test_MaxLairEnterLobbyOrePrompt>(
        "PokemonSwSh/MaxLair_EnterLobbyOrePrompt/MiraBox_macOS_Japanese_OrePaymentPrompt.png"
    );
    database.add<Test_MaxLairEnterLobbyOreQuantity>(
        "PokemonSwSh/MaxLair_EnterLobbyOrePrompt/MiraBox_macOS_Japanese_OrePaymentPrompt.png",
        (int16_t)379
    );
}
}
}
}
}

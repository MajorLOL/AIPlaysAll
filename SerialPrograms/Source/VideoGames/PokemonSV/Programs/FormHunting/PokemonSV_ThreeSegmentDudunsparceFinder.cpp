/*  Three-Segment Dudunsparce Finder
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <array>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/StartupChecks/VideoResolutionCheck.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Tests/ImageUnitTest.h"
#include "VideoGames/PokemonSV/Inference/PokemonSV_PokemonMovesReader.h"
#include "VideoGames/PokemonSV/Inference/Boxes/PokemonSV_BoxDetection.h"
#include "VideoGames/PokemonSV/Programs/Boxes/PokemonSV_BoxRoutines.h"
#include "VideoGames/PokemonSV/Programs/Boxes/PokemonSV_CandyRoutines.h"
#include "PokemonSV_RememberMove.h"
#include "PokemonSV_ThreeSegmentDudunsparceFinder.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

using namespace Pokemon;

ThreeSegmentDudunsparceFinder_Descriptor::ThreeSegmentDudunsparceFinder_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonSV:ThreeSegmentDudunsparceFinder",
        STRING_POKEMON + " SV", "Three-Segment Dudunsparce Finder",
        "",
        "Evolve boxes of Dunsparce and keep a picture of each Dudunsparce, to look for the Three-Segment Form.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}
struct ThreeSegmentDudunsparceFinder_Descriptor::Stats : public StatsTracker{
    Stats()
        : m_boxes(m_stats["Boxes"])
        , m_evolved(m_stats["Evolved"])
        , m_not_evolved(m_stats["Not Evolved"])
        , m_errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Boxes");
        m_display_order.emplace_back("Evolved");
        m_display_order.emplace_back("Not Evolved");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& m_boxes;
    std::atomic<uint64_t>& m_evolved;
    std::atomic<uint64_t>& m_not_evolved;
    std::atomic<uint64_t>& m_errors;
};
std::unique_ptr<StatsTracker> ThreeSegmentDudunsparceFinder_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}



ThreeSegmentDudunsparceFinder::ThreeSegmentDudunsparceFinder()
    : INSTRUCTIONS(
        "Fill the columns of the boxes with Dunsparce from the top, and keep one other " + STRING_POKEMON + " in your party. "
        "Open the first of these boxes last. Set \"Skip Move Learning\" to On in the options of the game, and save the game. "
        "Then open the bag from the main menu, put the cursor on the candy and start the program.<br>"
        "A Dunsparce evolves when it gains a level while it knows Hyper Drill. From level 32 on the program lets it remember that move. "
        "If it already has four moves, the first one makes room.<br>"
        "<b>The program does not recognize the form.</b> About 1 in 100 has three segments, and the small pictures in the boxes look the same for both. "
        "So look through the kept pictures of the 3D models before you release anything."
    )
    , GO_HOME_WHEN_DONE(false)
    , LANGUAGE(
        "<b>Game Language:</b>",
        PokemonMovesOCR::instance().languages(),
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , BOXES(
        "<b>Number of Boxes:</b><br>Starting with the box that you opened last and continuing to the right.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 32
    )
    , LEVEL_CANDIES(
        "<b>Candies to Reach Level 32:</b><br>Given first to every Dunsparce. 0 if all of them have that level. "
        "From level 1 this takes 2 Exp. Candy XL or 31 Rare Candy.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 100
    )
    , CANDIES(
        "<b>Candies to Evolve:</b><br>Given once it knows Hyper Drill. It has to gain at least one level from them.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 100
    )
    , PICTURES(
        "<b>Picture of Every Dudunsparce:</b><br>How many pictures to keep. The oldest go first; 0 keeps none. They are in "
        "Screenshots/ResetPictures, with a page (index.html) that shows them all. The number is the place: 1 to 5 are the first "
        "column of the first box from top to bottom, 6 to 10 the second column, and 31 is the start of the second box."
    )
    , NOTIFICATION_EVOLVED("Evolved", true, false, ImageAttachmentMode::JPG)
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_EVOLVED,
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_OPTION(INSTRUCTIONS);
    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(BOXES);
    PA_ADD_OPTION(LEVEL_CANDIES);
    PA_ADD_OPTION(CANDIES);
    PA_ADD_OPTION(PICTURES);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}



uint64_t dudunsparce_picture_number(size_t box, size_t column, size_t row){
    return (uint64_t)(box * 30 + column * 5 + row + 1);
}


namespace{

//  The right side of the box system with the 3D model on it. Measured on
//  BoxPokemonInfoDetector/Magnemite_False_3.png of the test pictures.
const ImageFloatBox DISPLAY_BOX(0.652, 0.224, 0.347, 0.552);

}

bool box_displays_pokemon(const ImageViewRGB32& screen){
    if (!SomethingInBoxSlotDetector(COLOR_RED).detect(screen)){
        return false;
    }
    //  The other views have the number and the name of the species here. An egg
    //  has nothing here in any view.
    if (image_stats(extract_box_reference(screen, ImageFloatBox(0.66, 0.08, 0.33, 0.04))).stddev.sum() > 50){
        return false;
    }
    //  The model stands on a dark area.
    const double above = image_stats(extract_box_reference(screen, ImageFloatBox(0.66, 0.15, 0.02, 0.05))).average.sum();
    const double inside = image_stats(extract_box_reference(screen, ImageFloatBox(0.66, 0.24, 0.02, 0.05))).average.sum();
    return inside < 0.8 * above;
}



class ThreeSegmentDudunsparceFinder::Run{
public:
    Run(ThreeSegmentDudunsparceFinder& options, SingleSwitchProgramEnvironment& env, ProControllerContext& context)
        : m_options(options)
        , m_env(env)
        , m_context(context)
        , m_stats(env.current_stats<ThreeSegmentDudunsparceFinder_Descriptor::Stats>())
        , m_candies(env.program_info(), env.console, context)
        , m_pictures(env.logger(), "Dudunsparce", options.PICTURES)
        , m_last_number(0)
        , m_display_works(true)
        , m_candies_left(true)
        , m_any_with_move(false)
    {}
    ~Run(){
        //  After an error: keep the pictures of the evolutions.
        for (const Evolved& evolved : m_evolved){
            add_picture(evolved, evolved.picture);
        }
    }

    //  Returns false if the candies ran out.
    bool run(){
        m_candies.remember_candy();
        m_candies.leave_bag();
        for_each_box_column(
            m_env, m_env.console, m_context, m_options.NOTIFICATION_ERROR_RECOVERABLE, m_options.BOXES,
            [&](uint8_t box, uint8_t column, uint8_t count){
                send_program_status_notification(m_env, m_options.NOTIFICATION_STATUS_UPDATE);
                evolve_column(box, column, count);
                return m_candies_left && m_any_with_move;
            },
            [&]{
                display_evolved();
                m_stats.m_boxes++;
                m_env.update_stats();
            }
        );
        //  Of a box that was not finished.
        display_evolved();

        if (m_candies_left && !m_any_with_move){
            throw UserSetupError(
                m_env.logger(),
                "Found no Dunsparce that knows Hyper Drill or can remember it. "
                "Is there one in the first box, do they have level 32, and is the game language right?"
            );
        }
        return m_candies_left;
    }

private:
    struct Evolved{
        size_t box;
        size_t column;
        size_t row;
        ImageRGB32 picture;     //  The last message of the evolution. Small, because there can be 30 of them.
    };

    //  From the main menu and back to it, with the column in the slots 1 to
    //  "count" of the party.
    void evolve_column(uint8_t box, uint8_t column, uint8_t count){
        std::array<bool, 6> evolved{};

        auto give = [&](const std::vector<uint8_t>& slots, uint16_t amount){
            if (slots.empty()){
                return;
            }
            m_candies_left = m_candies.enter_bag((size_t)count + 1);
            for (uint8_t slot : slots){
                if (!m_candies_left){
                    break;
                }
                const CandyUser::Result result = m_candies.use(slot, amount);
                m_candies_left = result.used;
                if (result.evolved){
                    evolved[slot] = true;
                    m_stats.m_evolved++;
                    m_env.update_stats();
                    m_evolved.emplace_back(Evolved{
                        box, column, (size_t)slot - 1,
                        result.picture->scale_to(960, 540)
                    });
                }
            }
            m_candies.leave_bag();
        };

        if (m_options.LEVEL_CANDIES > 0){
            std::vector<uint8_t> slots;
            for (uint8_t slot = 1; slot <= count; slot++){
                slots.emplace_back(slot);
            }
            give(slots, m_options.LEVEL_CANDIES);
        }

        //  One that evolved already does not need the move any more.
        std::vector<uint8_t> ready;
        for (uint8_t slot = 1; slot <= count && m_candies_left; slot++){
            if (evolved[slot]){
                m_any_with_move = true;
                continue;
            }
            const RememberMoveResult result = remember_move(
                m_env.program_info(), m_env.console, m_context,
                m_options.LANGUAGE, slot, "hyper-drill"
            );
            if (result == RememberMoveResult::NOT_IN_LIST){
                m_env.log("Slot " + std::to_string(slot) + " cannot remember Hyper Drill. It gets no candy.", COLOR_ORANGE);
                continue;
            }
            m_any_with_move = true;
            ready.emplace_back(slot);
        }
        if (m_candies_left){
            give(ready, m_options.CANDIES);
        }

        for (uint8_t slot = 1; slot <= count; slot++){
            if (!evolved[slot]){
                m_stats.m_not_evolved++;
            }
        }
        m_env.update_stats();
    }

    //  In the box system, with the box of these open: look at each once more.
    void display_evolved(){
        //  One that evolved while it gained its first levels can be out of order.
        std::sort(
            m_evolved.begin(), m_evolved.end(),
            [](const Evolved& a, const Evolved& b){
                return dudunsparce_picture_number(a.box, a.column, a.row) < dudunsparce_picture_number(b.box, b.column, b.row);
            }
        );
        while (!m_evolved.empty()){
            const ImageRGB32 display = display_pokemon(m_evolved.front());

            const Evolved evolved = std::move(m_evolved.front());
            m_evolved.erase(m_evolved.begin());

            const ImageViewRGB32& picture = display ? display : evolved.picture;
            add_picture(evolved, picture);
            send_program_notification(
                m_env, m_options.NOTIFICATION_EVOLVED,
                COLOR_GREEN, "A Dunsparce evolved",
                {
                    {
                        "Place",
                        "Box " + std::to_string(evolved.box + 1) +
                        ", column " + std::to_string(evolved.column + 1) +
                        ", row " + std::to_string(evolved.row + 1)
                    },
                    {"Form", "Not recognized. Count the segments on the picture."},
                }, "",
                picture
            );
        }
    }

    //  In the box system. The view with the 3D model is the only one that tells
    //  the forms apart.
    ImageRGB32 display_pokemon(const Evolved& evolved){
        if (!m_display_works){
            return ImageRGB32();
        }
        move_box_cursor(
            m_env.program_info(), m_env.console, m_context,
            BoxCursorLocation::SLOTS, (uint8_t)evolved.row, (uint8_t)evolved.column
        );
        //  "+" goes around the views: stats, judge, model.
        for (size_t c = 0; c < 5; c++){
            m_context.wait_for(std::chrono::milliseconds(500));
            if (box_displays_pokemon(m_env.console.video().snapshot())){
                //  A guess: how long it takes until the model is there.
                m_context.wait_for(std::chrono::milliseconds(3000));
                const VideoSnapshot screen = m_env.console.video().snapshot();
                return extract_box_reference(screen, DISPLAY_BOX).copy();
            }
            pbf_press_button(m_context, BUTTON_PLUS, 160ms, 840ms);
            m_context.wait_for_all_requests();
        }
        m_env.log("The box system does not display the " + STRING_POKEMON + ". Keeping pictures of the evolution instead.", COLOR_ORANGE);
        m_display_works = false;
        return ImageRGB32();
    }

    //  The number of a picture is the place in the boxes. So count the places
    //  without one as well.
    void add_picture(const Evolved& evolved, const ImageViewRGB32& picture){
        const uint64_t number = dudunsparce_picture_number(evolved.box, evolved.column, evolved.row);
        for (; m_last_number + 1 < number; m_last_number++){
            m_pictures.add(ImageViewRGB32());
        }
        m_pictures.add(picture);
        m_last_number++;
    }

private:
    ThreeSegmentDudunsparceFinder& m_options;
    SingleSwitchProgramEnvironment& m_env;
    ProControllerContext& m_context;
    ThreeSegmentDudunsparceFinder_Descriptor::Stats& m_stats;

    CandyUser m_candies;
    AIPlaysAll::ResetPictures m_pictures;
    uint64_t m_last_number;

    std::vector<Evolved> m_evolved;     //  Not displayed yet.
    bool m_display_works;
    bool m_candies_left;
    bool m_any_with_move;
};



void ThreeSegmentDudunsparceFinder::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    assert_16_9_720p_min(env.logger(), env.console);
    ThreeSegmentDudunsparceFinder_Descriptor::Stats& stats = env.current_stats<ThreeSegmentDudunsparceFinder_Descriptor::Stats>();

    //  Connect the controller. This does nothing in the bag.
    require_player(env.console, context, BUTTON_LCLICK);

    bool candies_left = true;
    try{
        candies_left = Run(*this, env, context).run();
    }catch (OperationFailedException&){
        stats.m_errors++;
        env.update_stats();
        throw;
    }

    env.update_stats();
    if (!candies_left){
        env.log("Stopped: the candies are used up, or no longer recognized in the bag.", COLOR_ORANGE);
    }
    GO_HOME_WHEN_DONE.run_end_of_program(context);
    send_program_finished_notification(
        env, NOTIFICATION_PROGRAM_FINISH,
        candies_left ? "" : "The candies are used up, or no longer recognized in the bag."
    );
}



namespace{

class Test_DudunsparcePictureNumber : public UnitTest{
public:
    Test_DudunsparcePictureNumber()
        : UnitTest("PokemonSV::dudunsparce_picture_number")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        if (dudunsparce_picture_number(0, 0, 0) != 1 || dudunsparce_picture_number(0, 0, 4) != 5){
            return "the first column";
        }
        if (dudunsparce_picture_number(0, 1, 0) != 6 || dudunsparce_picture_number(0, 5, 4) != 30){
            return "the other columns";
        }
        if (dudunsparce_picture_number(1, 0, 0) != 31){
            return "the second box";
        }
        return true;
    }
};

class Test_BoxDisplaysPokemon : public ImageUnitTest{
public:
    Test_BoxDisplaysPokemon(const std::string& image, bool expected)
        : ImageUnitTest("PokemonSV::box_displays_pokemon - " + image, {image})
        , m_expected(expected)
    {}
    virtual UnitTestResult run_on_images(
        Logger&, CancellableScope&,
        const std::vector<ImageRGB32>& images
    ) const override{
        return box_displays_pokemon(images[0]) == m_expected;
    }

private:
    bool m_expected;
};

}

void add_tests_ThreeSegmentDudunsparceFinder(UnitTestDatabase& database){
    database.add<Test_DudunsparcePictureNumber>();
    database.add<Test_BoxDisplaysPokemon>("PokemonSV/BoxPokemonInfoDetector/Magnemite_False_3.png", true);
    database.add<Test_BoxDisplaysPokemon>("PokemonSV/BoxPokemonInfoDetector/Deerling_True_1.png", false);
    database.add<Test_BoxDisplaysPokemon>("PokemonSV/BoxPokemonInfoDetector/Dragapult_2_False_2.png", false);
    database.add<Test_BoxDisplaysPokemon>("PokemonSV/BoxPokemonInfoDetector/Egg_False_3.png", false);
    database.add<Test_BoxDisplaysPokemon>("PokemonSV/BoxBottomButtonDetector/Empty_True_True.png", false);
}


}
}
}

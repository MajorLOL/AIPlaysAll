/*  Day Skipper: the Town Map at the end
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cstdlib>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/NintendoSwitch_Settings.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "VideoGames/PokemonSwSh/PokemonSwSh_Settings.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_SelectionArrowFinder.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_BoxHelpers.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_GameEntry.h"
#include "Tests/ImageUnitTest.h"
#include "PokemonSwSh_DaySkipperTownMap.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


OpenTownMapOption::OpenTownMapOption()
    : BooleanCheckBoxOption(
        "<b>Open the Town Map at the End:</b><br>"
        "After the last skip, go back to the game and open the Town Map, so that you see the dens right away. "
        "Off: stay in the settings of the Switch.<br>"
        "Without a capture card, open the Town Map once yourself before you start: "
        "the program can't see the menu, and its cursor must be on the Town Map.<br>"
        "The clock runs on in the game: at midnight of the new date the dens change again.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
{}



namespace{

//  The inside of the round icon of an app in the X menu.
ImageFloatBox app_icon_box(int index){
    return ImageFloatBox(
        0.0958 + 0.18333 * (index % 5),
        0.1611 + 0.33333 * (index / 5),
        0.0730, 0.1296
    );
}

}

int find_town_map_app(const ImageViewRGB32& screen){
    if (!screen){
        return -1;
    }

    int icons = 0;
    int best = -1;
    double best_green = 0;
    double next_green = 0;
    for (int index = 0; index < 10; index++){
        ImageViewRGB32 icon = extract_box_reference(screen, app_icon_box(index));
        size_t total = 0;
        size_t background = 0;
        size_t green = 0;
        for (size_t y = 0; y < icon.height(); y += 2){
            for (size_t x = 0; x < icon.width(); x += 2){
                Color pixel(icon.pixel(x, y));
                const int r = pixel.red();
                const int g = pixel.green();
                const int b = pixel.blue();
                const int max = std::max({r, g, b});
                const int min = std::min({r, g, b});
                total++;

                //  White, or black for the app under the cursor. White is 151 to 255: the least on
                //  a dark capture card (MYPIN) that also washes the colors out.
                if (max - min < 50 && (min > 140 || max < 80)){
                    background++;
                    continue;
                }

                //  The green of the Town Map, and not the blue green of "VS".
                const int range = max - min;
                if (range > 50 && g == max && 10*(b - r) < 3*range && 10*(b - r) > -6*range){
                    green++;
                }
            }
        }
        if (total == 0){
            return -1;
        }
        if (2 * background > total){
            icons++;
        }
        const double share = (double)green / (double)total;
        if (share > best_green){
            next_green = best_green;
            best_green = share;
            best = index;
        }else{
            next_green = std::max(next_green, share);
        }
    }

    //  Something may cover an icon or two, but most of them must be there.
    if (icons < 8 || best_green < 0.08 || next_green > 0.4 * best_green){
        return -1;
    }
    return best;
}



//  True once the menu is gone after opening the Town Map.
bool open_town_map(ConsoleHandle& console, ProControllerContext& context){
    const Milliseconds MENU_DELAY = GameSettings::instance().OVERWORLD_TO_MENU_DELAY0;

    if (!console.video().snapshot()){
        console.log("No video. Assuming that the cursor of the menu is on the Town Map.", COLOR_BLUE);
        pbf_press_button(context, BUTTON_X, 160ms, std::max<Milliseconds>(MENU_DELAY, 1000ms));
        pbf_press_button(context, BUTTON_A, 160ms, 3000ms);
        context.wait_for_all_requests();
        return true;
    }

    RotomPhoneMenuArrowFinder arrow(console.overlay());

    for (int attempt = 0; attempt < 5; attempt++){
        pbf_press_button(context, BUTTON_X, 160ms, MENU_DELAY);
        context.wait_for_all_requests();
        {
            RotomPhoneMenuArrowWatcher menu(console.overlay());
            if (wait_until(console, context, 3000ms, {menu}) < 0){
                console.log("The menu did not open. Closing what is in front of it...", COLOR_ORANGE);
                pbf_press_button(context, BUTTON_B, 160ms, 1500ms);
                context.wait_for_all_requests();
                continue;
            }
        }

        const int target = find_town_map_app(console.video().snapshot());
        if (target < 0){
            console.log("Can't tell where the Town Map is in the menu.", COLOR_RED);
            return false;
        }
        console.log("The Town Map is app " + std::to_string(target + 1) + " of the menu.");

        for (int moves = 0; moves < 4; moves++){
            const int current = arrow.detect_index(console.video().snapshot());
            if (current < 0){
                break;
            }
            if (current == target){
                pbf_press_button(context, BUTTON_A, 160ms, 2000ms);
                context.wait_for_all_requests();
                for (int c = 0; c < 10; c++){
                    if (arrow.detect_index(console.video().snapshot()) < 0){
                        return true;
                    }
                    context.wait_for(500ms);
                }
                console.log("The menu is still there. The Town Map did not open.", COLOR_RED);
                return false;
            }
            const int columns = target % 5 - current % 5;
            for (int c = 0; c < std::abs(columns); c++){
                box_scroll(context, columns > 0 ? DPAD_RIGHT : DPAD_LEFT);
            }
            if (target / 5 != current / 5){
                box_scroll(context, target > current ? DPAD_DOWN : DPAD_UP);
            }
            context.wait_for_all_requests();
            context.wait_for(500ms);
        }

        console.log("Lost the cursor of the menu. Trying again...", COLOR_ORANGE);
        pbf_press_button(context, BUTTON_B, 160ms, 1500ms);
        context.wait_for_all_requests();
    }

    return false;
}

void town_map_after_skips(ConsoleHandle& console, ProControllerContext& context){
    console.log("Skips done. Going back to the game to open the Town Map...", COLOR_PURPLE);

    //  Let the date window close first.
    pbf_wait(context, 2000ms);
    pbf_press_button(context, BUTTON_HOME, 160ms, ConsoleSettings::instance().SETTINGS_TO_HOME_DELAY0);
    resume_game_no_interact(
        console, context,
        ConsoleSettings::instance().TOLERATE_SYSTEM_UPDATE_MENU_SLOW
    );
    pbf_wait(context, 1000ms);
    context.wait_for_all_requests();

    if (open_town_map(console, context)){
        console.log("The Town Map is open. Stop the program to take over.", COLOR_BLUE);
    }else{
        console.log("The Town Map did not open. The skips are done: open the map yourself.", COLOR_RED);
    }

    //  Keep the Switch awake with a button that does nothing here: B would
    //  close the map and A would fly.
    while (true){
        pbf_press_button(context, BUTTON_RCLICK, 80ms, 15000ms);
        context.wait_for_all_requests();
    }
}




class Test_FindTownMapApp : public ImageUnitTest{
public:
    Test_FindTownMapApp(const std::string& image, int expected)
        : ImageUnitTest("PokemonSwSh::FindTownMapApp - " + image, {image})
        , m_expected(expected)
    {
        m_memory += MAX_TEST_IMAGE_RGB32_BYTES;
    }

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        const ImageRGB32& image = images[0];
        if (find_town_map_app(image) != m_expected){
            return "Found app " + std::to_string(find_town_map_app(image));
        }
        if (m_expected < 0){
            return true;
        }

        //  The player moved the Town Map: swap its icon with each other one.
        for (int other = 0; other < 10; other++){
            ImageRGB32 moved = image.copy();
            const ImagePixelBox a = floatbox_to_pixelbox(image.width(), image.height(), app_icon_box(m_expected));
            const ImagePixelBox b = floatbox_to_pixelbox(image.width(), image.height(), app_icon_box(other));
            const size_t width = std::min(a.width(), b.width());
            const size_t height = std::min(a.height(), b.height());
            for (size_t y = 0; y < height; y++){
                for (size_t x = 0; x < width; x++){
                    moved.pixel(b.min_x + x, b.min_y + y) = image.pixel(a.min_x + x, a.min_y + y);
                    moved.pixel(a.min_x + x, a.min_y + y) = image.pixel(b.min_x + x, b.min_y + y);
                }
            }
            if (find_town_map_app(moved) != other){
                return "Moved to app " + std::to_string(other) + ", found app " + std::to_string(find_town_map_app(moved));
            }

            //  A capture card with washed out colors.
            for (size_t y = 0; y < moved.height(); y++){
                for (size_t x = 0; x < moved.width(); x++){
                    const Color pixel(moved.pixel(x, y));
                    moved.pixel(x, y) = (uint32_t)Color(
                        (uint8_t)(16 + pixel.red() * 7 / 10),
                        (uint8_t)(16 + pixel.green() * 7 / 10),
                        (uint8_t)(26 + pixel.blue() * 7 / 10)
                    );
                }
            }
            if (find_town_map_app(moved) != other){
                return "Washed out: moved to app " + std::to_string(other) + ", found app " + std::to_string(find_town_map_app(moved));
            }
        }
        return true;
    }

private:
    int m_expected;
};

void add_tests_DaySkipperTownMap(UnitTestDatabase& database){
    database.add<Test_FindTownMapApp>("PokemonSwSh/RotomPhoneMenuArrowFinder/Map_5.png", 5);
    database.add<Test_FindTownMapApp>("PokemonSwSh/RotomPhoneMenuArrowFinder/Pokemon_1.png", 5);
    database.add<Test_FindTownMapApp>("PokemonSwSh/RotomPhoneMenuArrowFinder/macOS_bright/Pokedex_0.png", 5);
    database.add<Test_FindTownMapApp>("PokemonSwSh/RotomPhoneMenuArrowFinder/macOS_bright/Pokemon_1.png", 5);
    database.add<Test_FindTownMapApp>("PokemonSwSh/RotomPhoneMenuArrowFinder/macOS_bright/Town_Map_5.png", 5);
    database.add<Test_FindTownMapApp>("PokemonSwSh/YCommIconDetector/Front_Door_True.png", -1);
}


}
}
}

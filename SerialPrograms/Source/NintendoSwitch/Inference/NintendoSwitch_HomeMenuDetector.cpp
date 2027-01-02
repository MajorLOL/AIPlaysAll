/*  Home Menu Detector
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/Images/SolidColorTest.h"
#include "Tests/ImageUnitTest.h"
#include "GameConsole/Framework/ConsoleSystemSession.h"
#include "NintendoSwitch_HomeMenuDetector.h"

//#include <iostream>
//using std::cout;
//using std::endl;

namespace PokemonAutomation{
namespace NintendoSwitch{




HomeMenuDetector::HomeMenuDetector(ConsoleHandle& console, Color color)
    : m_color(color)
    , m_console_type(console, color)
    , m_top(0.510223, 0.019835, 0.441450, 0.034711)
//    , m_iconrow_left(0.02, 0.70, 0.13, 0.15)
    , m_iconrow_right(0.85, 0.70, 0.13, 0.15)
    , m_iconrow_icons(0.20, 0.70, 0.60, 0.15)
    , m_bottom_row(0.10, 0.92, 0.10, 0.05)
    , m_bottom_icons(0.70, 0.92, 0.28, 0.05)
    , m_user_icons(0.05, 0.05, 0.2, 0.08)
    , m_game_slot(0.08, 0.25, 0.10, 0.38)
    , m_close_game_top(0.226358, 0.272648, 0.407445, 0.033989)
{}
void HomeMenuDetector::make_overlays(VideoOverlaySet& items) const{
    m_console_type.make_overlays(items);
    items.add(m_color, m_top);
//    items.add(m_color, m_iconrow_left);
    items.add(m_color, m_iconrow_right);
    items.add(m_color, m_iconrow_icons);
    items.add(m_color, m_bottom_row);
    items.add(m_color, m_bottom_icons);
    items.add(m_color, m_user_icons);
    items.add(m_color, m_game_slot);
    items.add(m_color, m_close_game_top);
}

//
//  This miraculously works on both Switch 1 and Switch 2.
//
bool HomeMenuDetector::detect(const ImageViewRGB32& screen){
   return detect_only(screen);

#if 0
    if (!detect_only(screen)){
        return false;
    }
    try{
        m_console_type.commit_to_cache();
    }catch (UserSetupError&){
        screen.save("HomeMenuDetector-Failure.png");
        throw;
    }
    return true;
#endif
}
void HomeMenuDetector::commit_state(){
    m_console_type.commit_to_cache();
}

bool HomeMenuDetector::detect_only(const ImageViewRGB32& screen){
    //  AIPlaysAll: a watcher that waits until the HOME menu is gone calls commit_state() too.
    //  It then kept the type of the last picture with the menu, which is taken while the menu
    //  closes: when that moves, the row of icons is in the strip that is empty on a Switch 2,
    //  and that counts as a Switch 1 ("Conflicting Console Types").
    m_console_type.forget();

    ImageStats stats_close_game_top = image_stats(extract_box_reference(screen, m_close_game_top));  // the top portion of the Close game popup
    // ensure m_close_game_top is NOT uniform in color. If it is, then we likely are looking at the Close Game popup.
    if (stats_close_game_top.stddev.sum() < 50){
        return false;
    }

    ImageStats stats_bottom_row = image_stats(extract_box_reference(screen, m_bottom_row));
//    cout << stats_bottom_row.average << stats_bottom_row.stddev << endl;
    bool white;
//    cout << "stats_bottom_row.average.sum() = " << stats_bottom_row.average.sum() << endl;
    if (stats_bottom_row.average.sum() < 200){
        white = false;
    }else if (stats_bottom_row.average.sum() > 500){
        white = true;
    }else{
        return false;
    }

//    cout << "white: " << white << endl;

    ImageStats stats_top = image_stats(extract_box_reference(screen, m_top));
//    cout << stats_top.average << stats_top.stddev << endl;
    if (stats_top.stddev.sum() > 20){
        return false;
    }

    ImageStats stats_bottom_icons = image_stats(extract_box_reference(screen, m_bottom_icons));
//    cout << stats_bottom_icons.average << stats_bottom_icons.stddev << endl;
    if (stats_bottom_icons.stddev.sum() < 10){
        return false;
    }

//    ImageStats stats_bottom_left = image_stats(extract_box_reference(screen, m_bottom_row));
    ImageStats stats_bottom_right = image_stats(extract_box_reference(screen, m_iconrow_right));
//    cout << stats_bottom_left.average << stats_bottom_left.stddev << endl;
//    cout << stats_bottom_right.average << stats_bottom_right.stddev << endl;
    if (white){
        if (!is_white(stats_bottom_row) || !is_white(stats_bottom_right)){
//            cout << "asdf" << endl;
            return false;
        }
    }else{
        if (!is_grey(stats_bottom_row, 0, 200) || !is_grey(stats_bottom_right, 0, 200)){
//            cout << "qwer" << endl;
            return false;
        }
    }

    ImageStats stats_bottom_middle = image_stats(extract_box_reference(screen, m_iconrow_icons));
    if (stats_bottom_middle.stddev.sum() < 50){
        return false;
    }

//    cout << euclidean_distance(stats_bottom_row.average, stats_bottom_row.average) << endl;
    if (euclidean_distance(stats_bottom_row.average, stats_bottom_row.average) > 20){
//        cout << "qwer = " << euclidean_distance(stats_bottom_row.average, stats_bottom_row.average) << endl;
        return false;
    }
//    cout << euclidean_distance(stats_bottom_row.average, stats_bottom_right.average) << endl;
    if (euclidean_distance(stats_bottom_row.average, stats_bottom_right.average) > 20){
//        cout << "asdf" << endl;
        return false;
    }
//    cout << euclidean_distance(stats_bottom_row.average, stats_bottom_row.average) << endl;
    if (euclidean_distance(stats_bottom_row.average, stats_bottom_right.average) > 20){
//        cout << "zxcv" << endl;
        return false;
    }
//    cout << euclidean_distance(stats_top.average, stats_bottom_row.average) << endl;
    if (euclidean_distance(stats_top.average, stats_bottom_row.average) > 20){
//        cout << "xcvb" << endl;
        return false;
    }

    ImageStats stats_user_icons = image_stats(extract_box_reference(screen, m_user_icons));
//    cout << stats_user_icons.stddev << endl;
    if (stats_user_icons.stddev.sum() < 40){
        return false;
    }
    ImageStats stats_game_slot = image_stats(extract_box_reference(screen, m_game_slot));
//    cout << stats_game_slot.stddev << endl;
    if (stats_game_slot.stddev.sum() < 50){
        return false;
    }

    //  Read the console type only when we have confirmed the home menu.
    m_console_type.detect_only(screen);

    return true;
}





namespace{


//  The HOME menu as it closes: `zoom` times as large, around the middle of the screen.
ImageRGB32 zoomed(const ImageViewRGB32& screen, double zoom){
    ImageRGB32 ret(screen.width(), screen.height());
    const double left = (double)screen.width() * (1 - 1 / zoom) / 2;
    const double top = (double)screen.height() * (1 - 1 / zoom) / 2;
    for (size_t y = 0; y < ret.height(); y++){
        for (size_t x = 0; x < ret.width(); x++){
            ret.pixel(x, y) = screen.pixel(
                (size_t)(left + (double)x / zoom),
                (size_t)(top + (double)y / zoom)
            );
        }
    }
    return ret;
}


//  The console type is read from the HOME menu while it is there, not while it closes.
class Test_HomeMenuDetector_Closing : public ImageUnitTest{
public:
    Test_HomeMenuDetector_Closing(const std::string& image)
        : ImageUnitTest("NintendoSwitch::HomeMenuDetector - closing " + image, {image})
    {}

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        const ImageRGB32 home = images[0].scale_to(1280, 720);
        const ImageRGB32 closing = zoomed(home, 1.05);
        ImageRGB32 game(home.width(), home.height());
        game.fill(0xff000000);

        for (ConsoleType user : {
            ConsoleType::Unknown,
            ConsoleType::Switch2_Unknown,
            ConsoleType::Switch2_FW20_International,
        }){
            GameConsole::ConsoleSystemOption option(1);
            GameConsole::ConsoleSystemSession session(option, false, 0, {});
            ConsoleHandle console(session);
            console.state().set_console_type_user(user);

            //  Otherwise this tests nothing.
            if (!HomeMenuDetector(console, COLOR_RED).detect(closing) ||
                ConsoleTypeDetector_Home(console).detect_only(closing) != ConsoleType::Switch1
            ){
                return std::string("The closing menu is not read as the HOME menu of a Switch 1.");
            }

            try{
                HomeMenuWatcher gone(console, true, COLOR_RED, std::chrono::milliseconds(1000));
                const WallClock start = current_time();
                if (gone.process_frame(home, start) ||
                    gone.process_frame(closing, start + std::chrono::milliseconds(100)) ||
                    gone.process_frame(game, start + std::chrono::milliseconds(200)) ||
                    !gone.process_frame(game, start + std::chrono::milliseconds(1300))
                ){
                    return std::string("The HOME menu is not gone when it should be.");
                }
            }catch (UserSetupError& e){
                return "For " + ConsoleType_strings(user) + ": " + e.message();
            }
            if (console.state().console_type() != user){
                return "For " + ConsoleType_strings(user) + ": it became " +
                    ConsoleType_strings(console.state().console_type()) + ".";
            }
        }
        return true;
    }
};


//  The HOME menu of a Switch 1 still counts while it is there.
class Test_HomeMenuDetector_Switch1 : public ImageUnitTest{
public:
    Test_HomeMenuDetector_Switch1(const std::string& image)
        : ImageUnitTest("NintendoSwitch::HomeMenuDetector - Switch 1 " + image, {image})
    {}

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        for (ConsoleType user : {ConsoleType::Unknown, ConsoleType::Switch2_Unknown}){
            GameConsole::ConsoleSystemOption option(1);
            GameConsole::ConsoleSystemSession session(option, false, 0, {});
            ConsoleHandle console(session);
            console.state().set_console_type_user(user);

            bool conflict = false;
            try{
                HomeMenuWatcher home(console);
                const WallClock start = current_time();
                if (home.process_frame(images[0], start) ||
                    !home.process_frame(images[0], start + std::chrono::milliseconds(300))
                ){
                    return std::string("The HOME menu is not seen.");
                }
            }catch (UserSetupError&){
                conflict = true;
            }
            if (conflict != (user == ConsoleType::Switch2_Unknown)){
                return std::string("The chosen console type is not checked.");
            }
            if (!conflict && console.state().console_type() != ConsoleType::Switch1){
                return std::string("The Switch 1 is not recognized.");
            }
        }
        return true;
    }
};


}


void add_tests_HomeMenuDetector(UnitTestDatabase& database){
    database.add<Test_HomeMenuDetector_Closing>("NintendoSwitch/Switch2/ghostassassin/home_dark_4k.png");
    database.add<Test_HomeMenuDetector_Switch1>("NintendoSwitch/UpdateMenuDetector/Home_False.png");
}






}
}

/*  PokemonLZA - Tracked mission reader
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include "Common/Cpp/Color.h"
#include "PokemonLZA_TrackedMissionReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


namespace{

bool near(Color color, int red, int green, int blue, int most){
    return
        std::abs((int)color.red() - red) <= most &&
        std::abs((int)color.green() - green) <= most &&
        std::abs((int)color.blue() - blue) <= most;
}

} // namespace


bool map_header_shows(const ImageViewRGB32& screen){
    if (screen.width() < 1280 || screen.height() < 720){
        return false;
    }
    const auto at = [&](int x, int y){
        return Color(screen.pixel((size_t)x * screen.width() / 1920, (size_t)y * screen.height() / 1080));
    };
    //  The green stripe before the title.
    for (int y = 34; y < 70; y += 5){
        const Color color = at(63, y);
        if (color.green() <= 150 || color.green() <= color.blue() + 80 || color.green() + 10 <= color.red() || color.red() <= 100){
            return false;
        }
    }
    //  The dark blue around it.
    for (int x : {20, 40, 76}){
        for (int y : {20, 50, 80}){
            const Color color = at(x, y);
            if (std::max({color.red(), color.green(), color.blue()}) >= 175){
                return false;
            }
        }
    }
    return true;
}

const ImageFloatBox& TRACKED_MISSION_NAME_BOX(){
    static const ImageFloatBox box{66.0 / 1920, 170.0 / 1080, 330.0 / 1920, 42.0 / 1080};
    return box;
}

TrackedMission read_tracked_mission(const ImageViewRGB32& screen){
    if (screen.width() < 1280 || screen.height() < 720){
        return TrackedMission::NONE;
    }
    //  Along the top and the bottom edge of the bar, above and below the name.
    size_t looks = 0;
    size_t main = 0;
    size_t side = 0;
    size_t hyperspace = 0;
    for (int y : {175, 178, 205, 208}){
        for (int x = 16; x <= 316; x += 12){
            const Color color(screen.pixel((size_t)x * screen.width() / 1920, (size_t)y * screen.height() / 1080));
            looks++;
            const int r = color.red();
            const int g = color.green();
            const int b = color.blue();
            //  The hue, not the color itself: that differs from card to card.
            main += r > 205 && g > 150 && g < 228 && r > b + 100 && r > g + 20;
            side += near(color, 5, 224, 250, 30);
            //  From (90, 170, 220) at the left to (150, 145, 230).
            hyperspace += b > 195 && b > g + 25 && b > r + 40 && g > 105 && r > 50;
        }
    }
    const size_t most = looks * 7 / 10;
    return
        main >= most ? TrackedMission::MAIN :
        side >= most ? TrackedMission::SIDE :
        hyperspace >= most ? TrackedMission::HYPERSPACE :
        TrackedMission::NONE;
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation

/*  Own HP Reader
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Reads the HP of your own Pokemon in a battle: the "252/504" on the bar at the bottom left.
 *
 */

#ifndef PokemonAutomation_PokemonSV_OwnHpReader_H
#define PokemonAutomation_PokemonSV_OwnHpReader_H

#include <stdint.h>
#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/Color.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"

namespace PokemonAutomation{
    class ImageViewRGB32;
    class Logger;
    class UnitTestDatabase;
    class VideoOverlaySet;
namespace Kernels{
namespace Waterfill{
    class WaterfillObject;
}
}
namespace NintendoSwitch{
namespace PokemonSV{


//  The bar stands in one of two places.
enum class OwnHpPlace{
    MENU,       //  While you choose what to do.
    MESSAGE,    //  A bit lower, during a turn, when the HP goes up or down.
};

struct OwnHp{
    uint16_t current = 0;
    uint16_t max = 0;
    OwnHpPlace place = OwnHpPlace::MENU;

    bool operator==(const OwnHp& x) const = default;
    std::string to_str() const;
};


class OwnHpReader{
public:
    ~OwnHpReader();
    OwnHpReader(Color color = COLOR_RED);

    void make_overlays(VideoOverlaySet& items) const;

    //  Nothing if there is no bar, or if it can't be read with certainty.
    std::optional<OwnHp> read(const ImageViewRGB32& screen);

private:
    //  A digit that was read before. OCR takes about 20 ms per digit, and the bar is read many
    //  times per second.
    struct KnownDigit;

    std::optional<OwnHp> read_bar(const ImageViewRGB32& bar, uint8_t min_channel);
    int read_digit(
        const ImageViewRGB32& bar, uint8_t min_channel,
        const Kernels::Waterfill::WaterfillObject& object
    );

private:
    Color m_color;
    ImageFloatBox m_box_menu;
    ImageFloatBox m_box_message;
    std::vector<KnownDigit> m_known_digits;
};


void add_tests_OwnHpReader(UnitTestDatabase& database);


}
}
}
#endif

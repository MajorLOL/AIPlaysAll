/*  Box Cursor Finder
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: where the cursor (the "V" above a Pokemon) is in the boxes.
 */

#ifndef PokemonAutomation_PokemonSwSh_BoxCursorFinder_H
#define PokemonAutomation_PokemonSwSh_BoxCursorFinder_H

#include <optional>
#include <string>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"
#include "PokemonSwSh_BoxEggDetector.h"

namespace PokemonAutomation{
    class ImageViewRGB32;
namespace NintendoSwitch{
namespace PokemonSwSh{


//  A place in the box that is open, or in the party beside it (then "column" is 0).
struct BoxPlace{
    SlotLocation side = SlotLocation::BOX;
    uint8_t row = 0;
    uint8_t column = 0;

    bool operator==(const BoxPlace&) const = default;
    std::string to_str() const;
};

//  What A does. Y changes it.
enum class BoxSelectionMode{
    SELECT,         //  Red "V": a menu.
    MULTIPURPOSE,   //  Blue "V": picks up at once.
};

struct BoxCursor{
    BoxPlace place;
    BoxSelectionMode mode = BoxSelectionMode::SELECT;
};

//  Nothing if there is no cursor, or if there seem to be two.
std::optional<BoxCursor> find_box_cursor(const ImageViewRGB32& screen);


//  Stops when the cursor is there. Without a target it stops at any cursor.
class BoxCursorWatcher : public VisualInferenceCallback{
public:
    BoxCursorWatcher(std::optional<BoxPlace> target = std::nullopt);

    //  Only read this after the watcher stopped.
    const BoxCursor& cursor() const{ return m_cursor; }

    virtual void make_overlays(VideoOverlaySet& items) const override;
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock timestamp) override;

private:
    std::optional<BoxPlace> m_target;
    BoxCursor m_cursor;
};


void add_tests_BoxCursorFinder(UnitTestDatabase& database);


}
}
}
#endif

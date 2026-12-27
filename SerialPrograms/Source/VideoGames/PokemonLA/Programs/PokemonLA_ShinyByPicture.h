/*  Shiny by Picture
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A shiny of Legends: Arceus is heard: the hunts listen for its sound. This
 *  is the way without sound: at the spot of the hunt, on foot, the program
 *  holds ZL to lock on to a Pokemon. The game then shows the Pokemon in a dark
 *  tab at the bottom left, with the shiny symbol and the red alpha symbol in
 *  it. A goes to the next Pokemon. Then the player turns, and it starts again.
 *
 *  What the game shows is behind LookAroundGame, so that the search itself is
 *  tested without a console.
 *
 *  Experimental: not tried on a console yet.
 *
 */

#ifndef PokemonAutomation_PokemonLA_ShinyByPicture_H
#define PokemonAutomation_PokemonLA_ShinyByPicture_H

#include <stddef.h>
#include <atomic>
#include <functional>
#include <string>
#include <vector>
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/GroupOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"

namespace PokemonAutomation{
    class ImageViewRGB32;
    class ProgramEnvironment;
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonLA{

class OverworldShinyDetectedActionOption;


//  ---- What the tab of the focused Pokemon says

//  Where the shiny symbol is in the tab: SHINY_SYMBOL_BOX_BOTTOM with a little
//  room around it. Only here: the symbol of a mission or of the map elsewhere
//  on the screen looks like it.
extern const ImageFloatBox FOCUS_SHINY_BOX;

struct FocusReading{
    bool focused = false;       //  the tab is there
    bool can_change = false;    //  "A" is shown: there is another Pokemon to go to
    bool shiny = false;
    bool alpha = false;
};

//  Reads one picture.
FocusReading read_focus(VideoStream& stream, const ImageViewRGB32& frame);
FocusReading read_focus(Logger& logger, VideoOverlay& overlay, const ImageViewRGB32& frame);

//  What most of a few pictures say (of the pictures that show the tab). One
//  bright spot in one picture is then no shiny.
FocusReading combine_readings(const std::vector<FocusReading>& readings);


//  ---- Looking around

class LookAroundGame{
public:
    virtual ~LookAroundGame() = default;
    //  Hold ZL until release_focus().
    virtual void hold_focus() = 0;
    //  To the next Pokemon, with ZL held.
    virtual void next_focus() = 0;
    virtual void release_focus() = 0;
    //  Wait a moment for the tab and read it.
    virtual FocusReading read() = 0;
    //  Turn the player and the camera to the right.
    virtual void turn(double degrees) = 0;
};

struct LookAroundResult{
    bool found = false;
    FocusReading reading;       //  of the one that was found
    size_t looked_at = 0;       //  Pokemon (the same one can count twice)
    size_t directions = 0;
};

//  Looks in "directions" directions at up to "per_direction" Pokemon each,
//  until "wanted" says yes. ZL is always let go again.
LookAroundResult look_around(
    LookAroundGame& game,
    size_t directions, size_t per_direction,
    const std::function<bool(const FocusReading&)>& wanted
);

//  The same on the console. The player must stand on the ground, on foot.
LookAroundResult look_around_on_foot(
    VideoStream& stream, ProControllerContext& context,
    size_t directions, size_t per_direction,
    const std::function<bool(const FocusReading&)>& wanted
);

//  Get off whatever the player rides; from the air, in small falls.
void get_on_foot(VideoStream& stream, ProControllerContext& context);


//  ---- The option of the hunts

enum class ShinySign{
    SOUND,
    PICTURE,
    SOUND_AND_PICTURE,
};

class ShinySignOption : public GroupOption{
public:
    ShinySignOption();

    //  Without this the program must not mind that there is no sound.
    bool by_sound() const{ return SIGN != ShinySign::PICTURE; }
    bool by_picture() const{ return SIGN != ShinySign::SOUND; }

    //  At the spot of the hunt: when the picture is asked for, looks around
    //  and does what "action" says when there is a shiny (that throws
    //  ProgramFinishedException when the program has to stop). "shinies" is
    //  the program's counter. Throws UserSetupError when there was nothing to
    //  lock on to in MAX_EMPTY_VISITS visits in a row: then the hunt does
    //  nothing.
    void look_at_destination(
        ProgramEnvironment& env, VideoStream& stream, ProControllerContext& context,
        OverworldShinyDetectedActionOption& action, std::atomic<uint64_t>& shinies
    );

    static constexpr size_t MAX_EMPTY_VISITS = 10;

private:
    StaticTextOption DESCRIPTION;
    EnumDropdownOption<ShinySign> SIGN;
public:
    SimpleIntegerOption<uint8_t> DIRECTIONS;
    SimpleIntegerOption<uint8_t> PER_DIRECTION;
private:
    std::atomic<size_t> m_empty_visits;
};

//  Counts visits without any Pokemon: true when there were "limit" in a row
//  (and then starts again).
bool too_many_empty_visits(std::atomic<size_t>& empty_visits, size_t looked_at, size_t limit);


//  What on_shiny_sound() does for a sound, for a shiny that was seen.
void on_shiny_picture(
    ProgramEnvironment& env, VideoStream& stream, ProControllerContext& context,
    OverworldShinyDetectedActionOption& options,
    const FocusReading& reading
);


void add_tests_ShinyByPicture(UnitTestDatabase& database);



}
}
}
#endif

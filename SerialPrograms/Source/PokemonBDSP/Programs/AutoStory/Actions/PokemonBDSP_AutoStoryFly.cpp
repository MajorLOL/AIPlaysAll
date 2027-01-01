/*  BDSP AutoStory - Fly
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <cmath>
#include <cstdlib>
#include <format>
#include <string>
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "PokemonBDSP/Programs/AutoStory/Data/PokemonBDSP_AutoStoryTownMap.h"
#include "PokemonBDSP/Programs/AutoStory/Detect/PokemonBDSP_AutoStoryJourneyScreens.h"
#include "PokemonBDSP/Programs/AutoStory/Utils/PokemonBDSP_AutoStoryLanguage.h"
#include "PokemonBDSP/Programs/AutoStory/Utils/PokemonBDSP_AutoStoryLocation.h"
#include "PokemonBDSP/Programs/AutoStory/Utils/PokemonBDSP_AutoStoryLocationBannerWatcher.h"
#include "PokemonBDSP/Programs/AutoStory/Utils/PokemonBDSP_AutoStoryWalkResult.h"
#include "PokemonBDSP_AutoStoryMenuActions.h"
#include "PokemonBDSP_AutoStoryMenuSteps.h"
#include "PokemonBDSP_AutoStoryTalkOver.h"
#include "PokemonBDSP_AutoStoryTalks.h"
#include "PokemonBDSP_AutoStoryFly.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace std::chrono_literals;
using Pokemon::StoryFailure;


namespace{

//  Remembers whether the screen went black or white. Never stops the wait.
class FadeSeen : public VisualInferenceCallback{
public:
    FadeSeen() : VisualInferenceCallback("FadeSeen") {}
    virtual void make_overlays(VideoOverlaySet&) const override{}
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock) override{
        m_seen = m_seen || fade_of_screen(frame) != WarpFade::NONE;
        return false;
    }
    bool seen() const{
        return m_seen;
    }

private:
    bool m_seen = false;
};

bool open_town_map(VideoStream& stream, ProControllerContext& context){
    for (size_t attempt = 0; attempt < 2; attempt++){
        open_menu_from_overworld(stream, context);
        pbf_press_button(context, BUTTON_PLUS, 120ms, 500ms);
        context.wait_for_all_requests();
        TownMapWatcher map;
        if (wait_until(stream, context, 6s, {{map, 200ms}}) == 0){
            //  The cursor comes to the player's own place.
            pbf_wait(context, 1000ms);
            context.wait_for_all_requests();
            return true;
        }
        stream.log("[Fly] The Town Map did not open.", COLOR_ORANGE);
        pbf_mash_button(context, BUTTON_B, 3000ms);
    }
    return false;
}

void tap_cursor(ProControllerContext& context, DpadPosition direction, int times){
    for (int c = 0; c < std::abs(times); c++){
        pbf_press_dpad(context, direction, 110ms, 180ms);
    }
}

//  The cursor onto the town, by TownMapSearch.
bool cursor_to_town(
    VideoStream& stream, ProControllerContext& context,
    const Pokemon::GridPose& pose, const TownMapPlace& town
){
    TownMapSearch search(town_map_cell(pose), town);
    while (true){
        context.wait_for_all_requests();
        const VideoSnapshot frame = stream.video().snapshot();
        const std::string read = frame ? read_town_map_name(*frame.frame) : std::string();
        const TownMapSearch::Move move = search.next(read);
        switch (move.kind){
        case TownMapSearch::Move::Kind::ARRIVED:
            stream.log(std::format("[Fly] The cursor is on {} (\"{}\").", town.name, read), COLOR_BLUE);
            return true;
        case TownMapSearch::Move::Kind::GIVE_UP:
            stream.log(std::format("[Fly] {} was not found on the Town Map; the last name was \"{}\".", town.name, read), COLOR_RED);
            return false;
        case TownMapSearch::Move::Kind::GO:
            break;
        }
        stream.log(std::format("[Fly] \"{}\" under the cursor: {} right, {} down.", read, move.right, move.down));
        tap_cursor(context, move.right < 0 ? DPAD_LEFT : DPAD_RIGHT, move.right);
        tap_cursor(context, move.down < 0 ? DPAD_UP : DPAD_DOWN, move.down);
        pbf_wait(context, 350ms);
    }
}

}


std::optional<StoryFailure> fly_to(
    VideoStream& stream, ProControllerContext& context,
    const Pokemon::GridPose& pose, const std::string& to
){
    const TownMapPlace* town = town_map_place(to);
    if (town == nullptr){
        return StoryFailure{.code = "unknown_town", .detail = to, .repeats = true};
    }
    const std::string name(town->name);
    const std::string label = "Fly to " + name;
    if (!open_town_map(stream, context)){
        return StoryFailure{.code = "town_map_not_open", .detail = label};
    }
    if (!cursor_to_town(stream, context, pose, *town)){
        return StoryFailure{.code = "town_not_found", .detail = label};
    }

    //  "Would you like to use Fly to go to ...?"
    pbf_press_button(context, BUTTON_A, 120ms, 0ms);
    context.wait_for_all_requests();
    if (!wait_for_choice_menu(stream, context, label, {.limit = 6s, .lines = 1})){
        return StoryFailure{.code = "fly_no_prompt", .detail = label + ": the map does not ask whether to go there"};
    }
    if (std::optional<StoryFailure> failure = choose_entry(stream, context, label, 0)){
        return failure;
    }

    //  Off, over, and down again before the Pokemon Center: the banner of the
    //  town shows then.
    LocationBannerWatcher banner(name);
    HiddenMoveBandWatcher band;
    FadeSeen fade;
    const bool landed = wait_until(stream, context, 45s, {{banner}, {band}, {fade}}) == 0;
    stream.log(std::format(
        "[Fly] The Pokemon's band was {}, a fade was {}, and the banner of {} was {}.",
        band.seen() ? "seen" : "not seen", fade.seen() ? "seen" : "not seen", name, landed ? "read" : "not read"
    ));
    if (!landed && !fade.seen()){
        return StoryFailure{.code = "fly_failed", .detail = label + ": the screen never faded, so we did not leave"};
    }
    talk_over(stream, context, label, {.settle = settle_rule(SettleKind::TALK)});
    if (landed){
        return std::nullopt;
    }
    //  The banner can be missed. The save screen names the place as well.
    const std::string read = read_location_from_save_screen(stream, context);
    if (!location_banner_matches(read, name)){
        return StoryFailure{.code = "fly_wrong_town", .detail = std::format("{}: we are in \"{}\"", label, read)};
    }
    return std::nullopt;
}



}
}
}

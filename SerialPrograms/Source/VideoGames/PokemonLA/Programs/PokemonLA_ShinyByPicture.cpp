/*  Shiny by Picture
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <cmath>
#include <optional>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Exceptions/ProgramFinishedException.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/Tools/ProgramEnvironment.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/Async/InterruptableCommands.h"
#include "CommonTools/Images/ImageFilter.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "Pokemon/Pokemon_Notification.h"
#include "AIPlaysAll/AIPlaysAll_ShinyClip.h"
#include "VideoGames/PokemonLA/PokemonLA_Settings.h"
#include "VideoGames/PokemonLA/Inference/PokemonLA_MountDetector.h"
#include "VideoGames/PokemonLA/Inference/PokemonLA_WildPokemonFocusDetector.h"
#include "VideoGames/PokemonLA/Inference/Objects/PokemonLA_ShinySymbolDetector.h"
#include "VideoGames/PokemonLA/Options/PokemonLA_ShinyDetectedAction.h"
#include "PokemonLA_MountChange.h"
#include "PokemonLA_ShinyByPicture.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLA{



//  ---------------------------------------------------------------------
//  The tab
//  ---------------------------------------------------------------------

const ImageFloatBox FOCUS_SHINY_BOX(0.316, 0.862, 0.036, 0.054);

namespace{

//  The same place and red as read_focused_wild_pokemon_info(), which also
//  reads the name and for that needs the language of the game.
bool focus_is_alpha(const ImageViewRGB32& frame){
    const ImageStats stats = image_stats(filter_rgb32_range(
        extract_box_reference(frame, ImageFloatBox(0.307, 0.920, 0.016, 0.029)),
        combine_rgb(200, 0, 0), combine_rgb(255, 100, 100), Color(0), false
    ));
    return stats.count > 0
        && stats.average.r > 200.0
        && stats.average.r > stats.average.g + 100.0
        && stats.average.r > stats.average.b + 100.0;
}

}

FocusReading read_focus(Logger& logger, VideoOverlay& overlay, const ImageViewRGB32& frame){
    FocusReading reading;
    WildPokemonFocusDetector detector(logger, overlay);
    if (!detector.process_frame(frame, current_time())){
        return reading;
    }
    reading.focused = true;
    reading.can_change = detect_change_focus(logger, overlay, frame);
    reading.shiny = !find_shiny_symbols(extract_box_reference(frame, FOCUS_SHINY_BOX)).empty();
    reading.alpha = focus_is_alpha(frame);
    return reading;
}
FocusReading read_focus(VideoStream& stream, const ImageViewRGB32& frame){
    return read_focus(stream.logger(), stream.overlay(), frame);
}

FocusReading combine_readings(const std::vector<FocusReading>& readings){
    size_t focused = 0;
    size_t can_change = 0;
    size_t shiny = 0;
    size_t alpha = 0;
    for (const FocusReading& reading : readings){
        if (!reading.focused){
            continue;
        }
        focused++;
        can_change += reading.can_change;
        shiny += reading.shiny;
        alpha += reading.alpha;
    }
    FocusReading ret;
    ret.focused = focused > 0;
    ret.can_change = can_change > 0;
    ret.shiny = shiny * 2 > focused;
    ret.alpha = alpha * 2 > focused;
    return ret;
}



//  ---------------------------------------------------------------------
//  Looking around
//  ---------------------------------------------------------------------

LookAroundResult look_around(
    LookAroundGame& game,
    size_t directions, size_t per_direction,
    const std::function<bool(const FocusReading&)>& wanted
){
    LookAroundResult result;
    const double angle = directions == 0 ? 0. : 360. / (double)directions;
    for (size_t direction = 0; direction < directions; direction++){
        if (direction != 0){
            game.turn(angle);
        }
        result.directions++;
        game.hold_focus();
        for (size_t c = 0; c < per_direction; c++){
            if (c != 0){
                game.next_focus();
            }
            const FocusReading reading = game.read();
            if (!reading.focused){
                break;
            }
            result.looked_at++;
            if (wanted(reading)){
                result.found = true;
                result.reading = reading;
                break;
            }
            if (!reading.can_change){
                break;
            }
        }
        game.release_focus();
        if (result.found){
            break;
        }
    }
    return result;
}


namespace{

class LookAroundOnConsole : public LookAroundGame{
public:
    LookAroundOnConsole(VideoStream& stream, ProControllerContext& context)
        : m_stream(stream)
        , m_context(context)
    {}

    virtual void hold_focus() override{
        //  Nothing of this thread may still be on its way: from here on the
        //  session has the controller.
        m_context.wait_for_all_requests();
        m_session.emplace(m_context, m_stream.logger(), m_context.controller());
        m_session->dispatch([](ProControllerContext& context){
            pbf_press_button(context, BUTTON_ZL, 80000ms, 0ms);
        });
    }
    virtual void next_focus() override{
        m_session->dispatch([](ProControllerContext& context){
            pbf_press_button(context, BUTTON_ZL | BUTTON_A, 240ms, 0ms);
            pbf_press_button(context, BUTTON_ZL, 80000ms, 0ms);
        });
        m_context.wait_for(600ms);
    }
    virtual void release_focus() override{
        m_session->stop_session_and_rethrow();
        m_session.reset();
        m_context.wait_for(200ms);
    }
    virtual FocusReading read() override{
        WildPokemonFocusDetector detector(m_stream.logger(), m_stream.overlay());
        const int ret = wait_until(m_stream, m_context, std::chrono::milliseconds(1500), {{detector}});
        if (ret < 0){
            m_stream.log("No Pokemon to lock on to in this direction.");
            return FocusReading();
        }
        //  Until the tab is drawn whole.
        m_context.wait_for(300ms);
        std::vector<FocusReading> readings;
        for (size_t c = 0; c < 3; c++){
            if (c != 0){
                m_context.wait_for(100ms);
            }
            readings.emplace_back(read_focus(m_stream, m_stream.video().snapshot()));
        }
        const FocusReading reading = combine_readings(readings);
        m_stream.log(
            std::string("Locked on to a Pokemon: ") + (reading.shiny ? "shiny" : "not shiny") +
            (reading.alpha ? ", alpha" : "") + (reading.can_change ? ", there are more" : ""),
            reading.shiny ? COLOR_BLUE : COLOR_BLACK
        );
        return reading;
    }
    virtual void turn(double degrees) override{
        //  The camera is behind the player: a tap to the side turns the
        //  player, and ZL puts the camera behind him again.
        const double angle = degrees * 3.14159265358979323846 / 180.;
        pbf_move_left_joystick(m_context, {std::sin(angle), std::cos(angle)}, 80ms, 160ms);
        pbf_press_button(m_context, BUTTON_ZL, 160ms, 560ms);
        m_context.wait_for_all_requests();
    }

private:
    VideoStream& m_stream;
    ProControllerContext& m_context;
    std::optional<AsyncCommandSession<ProController>> m_session;
};

}


LookAroundResult look_around_on_foot(
    VideoStream& stream, ProControllerContext& context,
    size_t directions, size_t per_direction,
    const std::function<bool(const FocusReading&)>& wanted
){
    LookAroundOnConsole game(stream, context);
    return look_around(game, directions, per_direction, wanted);
}


void get_on_foot(VideoStream& stream, ProControllerContext& context){
    context.wait_for_all_requests();
    MountDetector detector;
    if (detector.detect(stream.video().snapshot()) == MountState::BRAVIARY_ON){
        //  In the air. Calling Braviary back stops the fall, so the player
        //  comes down in steps (as in Auto Multi-Spawn).
        for (int c = 0; c < 2; c++){
            change_mount(stream, context, MountState::BRAVIARY_OFF);
            context.wait_for(300ms);
            change_mount(stream, context, MountState::BRAVIARY_ON);
        }
    }
    dismount(stream, context);
    pbf_wait(context, 1000ms);
    context.wait_for_all_requests();
}



//  ---------------------------------------------------------------------
//  The option
//  ---------------------------------------------------------------------

ShinySignOption::ShinySignOption()
    : GroupOption("Shiny by Picture (experimental)", LockMode::LOCK_WHILE_RUNNING)
    , DESCRIPTION(
        "For a setup without sound. At the spot of the hunt the program gets off, holds ZL to lock on to the wild "
        "Pokémon around you one after the other, and looks for the shiny symbol in the tab at the bottom left. "
        "It only sees Pokémon that the game can lock on to from there, and none on the way: the sound finds "
        "more. Not tested on a console yet."
    )
    , SIGN(
        "<b>Recognize a Shiny by:</b>",
        {
            {ShinySign::SOUND,              "sound",            "Its sound"},
            {ShinySign::PICTURE,            "picture",          "The picture (no sound needed)"},
            {ShinySign::SOUND_AND_PICTURE,  "sound-picture",    "Its sound and the picture"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        ShinySign::SOUND
    )
    , DIRECTIONS(
        "<b>Directions to look in:</b><br>4 is a quarter turn each time.",
        LockMode::LOCK_WHILE_RUNNING,
        4, 1, 12
    )
    , PER_DIRECTION(
        "<b>Most Pokémon per direction:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        5, 1, 20
    )
    , m_empty_visits(0)
{
    PA_ADD_STATIC(DESCRIPTION);
    PA_ADD_OPTION(SIGN);
    PA_ADD_OPTION(DIRECTIONS);
    PA_ADD_OPTION(PER_DIRECTION);
}

bool too_many_empty_visits(std::atomic<size_t>& empty_visits, size_t looked_at, size_t limit){
    if (looked_at > 0){
        empty_visits = 0;
        return false;
    }
    if (++empty_visits < limit){
        return false;
    }
    empty_visits = 0;
    return true;
}

void ShinySignOption::look_at_destination(
    ProgramEnvironment& env, VideoStream& stream, ProControllerContext& context,
    OverworldShinyDetectedActionOption& action, std::atomic<uint64_t>& shinies
){
    if (!by_picture()){
        return;
    }
    stream.log("Looking for a shiny by picture...");
    AIPlaysAll::ShinyClipScope shiny_clip(stream.history());
    get_on_foot(stream, context);
    const LookAroundResult result = look_around_on_foot(
        stream, context, DIRECTIONS, PER_DIRECTION,
        [](const FocusReading& reading){ return reading.shiny; }
    );
    stream.log(
        "Locked on to a Pokemon " + std::to_string(result.looked_at) + " times in " +
        std::to_string(result.directions) + " directions."
    );
    if (result.found){
        m_empty_visits = 0;
        shinies++;
        on_shiny_picture(env, stream, context, action, result.reading);
        return;
    }
    if (too_many_empty_visits(m_empty_visits, result.looked_at, MAX_EMPTY_VISITS)){
        throw UserSetupError(
            stream.logger(),
            "Shiny by Picture: in the last " + std::to_string(MAX_EMPTY_VISITS) + " visits there was no Pokemon to "
            "lock on to. Check the spot, look in more directions, or use the sound."
        );
    }
}


void on_shiny_picture(
    ProgramEnvironment& env, VideoStream& stream, ProControllerContext& context,
    OverworldShinyDetectedActionOption& options,
    const FocusReading& reading
){
    stream.log(reading.alpha ? "Saw a shiny alpha!" : "Saw a shiny!", COLOR_BLUE);

    pbf_mash_button(context, BUTTON_ZL, options.SCREENSHOT_DELAY0);
    context.wait_for_all_requests();

    std::vector<std::pair<std::string, std::string>> embeds;
    embeds.emplace_back(
        "Detection Results:",
        reading.alpha ? "The shiny symbol and the alpha symbol, by picture." : "The shiny symbol, by picture."
    );
    send_program_notification(
        env, options.NOTIFICATIONS,
        Pokemon::COLOR_STAR_SHINY,
        "Saw a Shiny",
        embeds, "",
        stream.video().snapshot(), true
    );

    switch (options.ACTION){
    case OverworldShinyDetectedAction::IGNORE:
        stream.log("Ignoring shiny per user settings...", COLOR_RED);
        break;
    case OverworldShinyDetectedAction::STOP_PROGRAM:
        pbf_press_button(context, BUTTON_HOME, 160ms, GameSettings::instance().GAME_TO_HOME_DELAY0);
        context.wait_for_all_requests();
        AIPlaysAll::send_shiny_clip_once(env, stream, options.NOTIFICATIONS);
        throw ProgramFinishedException();
    case OverworldShinyDetectedAction::TAKE_VIDEO_STOP_PROGRAM:
        pbf_press_button(context, BUTTON_CAPTURE, 2000ms, 0ms);
        pbf_press_button(context, BUTTON_HOME, 160ms, GameSettings::instance().GAME_TO_HOME_DELAY0);
        context.wait_for_all_requests();
        AIPlaysAll::send_shiny_clip_once(env, stream, options.NOTIFICATIONS);
        throw ProgramFinishedException();
    }
}



}
}
}

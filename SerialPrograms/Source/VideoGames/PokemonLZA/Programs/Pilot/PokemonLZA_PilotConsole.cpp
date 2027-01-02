/*  PokemonLZA - Story pilot on the console
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <format>
#include <numbers>
#include <vector>
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_Superscalar.h"
#include "VideoGames/PokemonLZA/Inference/Battles/PokemonLZA_BattleHudDetectors.h"
#include "VideoGames/PokemonLZA/Inference/Map/PokemonLZA_MissionMarkerReader.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_DialogChoiceBox.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/Actions/PokemonLZA_AutoStoryCatches.h"
#include "VideoGames/PokemonLZA/Programs/PokemonLZA_BasicNavigation.h"
#include "VideoGames/PokemonLZA/Programs/PokemonLZA_CatchFight.h"
#include "PokemonLZA_PilotConsole.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;


namespace{

//  By how early the story comes past them.
constexpr Location CENTERS[] = {
    Location::VERT_POKEMON_CENTER,
    Location::BLEU_POKEMON_CENTER,
    Location::VERNAL_POKEMON_CENTER,
    Location::CENTRICO_POKEMON_CENTER,
    Location::MAGENTA_POKEMON_CENTER,
    Location::MAGENTA_PLAZA_POKEMON_CENTER,
    Location::ROUGE_POKEMON_CENTER,
    Location::JAUNE_POKEMON_CENTER,
    Location::HIBERNAL_POKEMON_CENTER,
};

constexpr Location BATTLE_ZONES[] = {
    Location::BATTLE_ZONE_1,
    Location::BATTLE_ZONE_2,
    Location::BATTLE_ZONE_3,
};

const ImageRGB32* picture_of(const ScreenObservation& look){
    return look.frame && *look.frame ? look.frame->frame.get() : nullptr;
}

//  The words of a menu as a coarse black and white picture: the same question
//  looks the same, another does not.
std::vector<bool> menu_picture(const ImageViewRGB32& screen){
    constexpr size_t COLUMNS = 72;
    constexpr size_t ROWS = 30;
    const ImageViewRGB32 box = extract_box_reference(screen, dialog_choice_box());
    std::vector<bool> picture;
    if (box.width() < COLUMNS * 2 || box.height() < ROWS * 2){
        return picture;
    }
    picture.reserve(COLUMNS * ROWS);
    for (size_t row = 0; row < ROWS; row++){
        for (size_t column = 0; column < COLUMNS; column++){
            //  A cell has letters when it has light and dark in it.
            int darkest = 765;
            int lightest = 0;
            for (size_t y = row * box.height() / ROWS; y < (row + 1) * box.height() / ROWS; y += 2){
                for (size_t x = column * box.width() / COLUMNS; x < (column + 1) * box.width() / COLUMNS; x += 2){
                    const Color color(box.pixel(x, y));
                    const int sum = color.red() + color.green() + color.blue();
                    darkest = std::min(darkest, sum);
                    lightest = std::max(lightest, sum);
                }
            }
            picture.push_back(lightest - darkest > 270);
        }
    }
    return picture;
}

} // namespace


PilotConsole::PilotConsole(StoryEnv& env, PlzaBackend& backend, const PilotConsoleOptions& options)
    : m_env(env)
    , m_backend(backend)
    , m_options(options)
    , m_battle(env.battle_ai)
{
    m_battle.set_alternate_ties(true);
}

PilotHooks PilotConsole::hooks(){
    PilotHooks hooks{
        .minimap = [this](const ScreenObservation& look){ return minimap(look); },
        .marker = [](const ScreenObservation& look) -> std::optional<double>{
            const ImageRGB32* picture = picture_of(look);
            if (picture == nullptr){
                return std::nullopt;
            }
            //  Never the one of the minimap, also where the map itself does not read.
            const std::optional<MissionMarker> marker = read_mission_marker(*picture, /*with_minimap=*/true);
            return marker ? std::optional<double>(marker->turn) : std::nullopt;
        },
        .attack = [this]{ return attack(); },
        .menu_picture = [](const ScreenObservation& look){
            const ImageRGB32* picture = picture_of(look);
            return picture != nullptr ? menu_picture(*picture) : std::vector<bool>();
        },
        .turn_on_guidance = [this]{ return turn_on_guidance(); },
        .fly_to_center = [this](bool another){ return fly_to_center(another); },
        .lead_hp = [](const ScreenObservation& look){
            const ImageRGB32* picture = picture_of(look);
            return picture != nullptr ? read_lead_hp(*picture) : std::nullopt;
        },
        .catch_pokemon = [this](bool wild){ return catch_pokemon(wild); },
        .ways = {
            .glide = [this](double degrees, Milliseconds duration){ glide(degrees, duration); },
            .strike = [this]{ strike(); },
        },
    };
    hooks.portals = m_options.portals;
    if (m_options.royale){
        hooks.fly_to_battle_zone = [this]{
            //  Shorter than a night: the next one has other zones.
            constexpr Milliseconds ASK_AGAIN = 8min;
            m_next_battle_zone = 0;
            if (fly_to_one_of(BATTLE_ZONES, m_next_battle_zone, ASK_AGAIN)){
                return true;
            }
            //  One of them is there every night: a name was read wrong.
            for (const Location place : BATTLE_ZONES){
                m_not_offered.erase(place);
            }
            return false;
        };
    }
    return hooks;
}


std::optional<MinimapView> PilotConsole::minimap(const ScreenObservation& look){
    if (m_minimap_when != look.when){
        const ImageRGB32* picture = picture_of(look);
        m_minimap = picture != nullptr ? read_minimap(*picture) : std::nullopt;
        m_minimap_when = look.when;
    }
    return m_minimap;
}

bool PilotConsole::attack(){
    m_env.cached_map_pin.reset();
    return m_battle.attempt_one_attack(m_env.env, m_env.env.console, m_env.context);
}

void PilotConsole::strike(){
    //  attack() waits for the names of moves that work on what is locked on to,
    //  and rocks have none. Which move breaks them the picture does not tell.
    m_env.cached_map_pin.reset();
    ProControllerContext& context = m_env.context;
    constexpr Button MOVES[] = {BUTTON_X, BUTTON_Y, BUTTON_A, BUTTON_B};
    constexpr size_t ROUNDS = 2;
    for (size_t round = 0; round < ROUNDS; round++){
        for (const Button move : MOVES){
            ssf_press_button(context, BUTTON_ZL, 240ms, 700ms, 80ms);
            pbf_press_button(context, move, 160ms, 1200ms);
        }
        if (round == 0){
            //  Nobody may have been out.
            pbf_press_dpad(context, DPAD_UP, 300ms, 1500ms);
        }
    }
    context.wait_for_all_requests();
}

void PilotConsole::glide(double degrees, Milliseconds duration){
    m_env.cached_map_pin.reset();
    ProControllerContext& context = m_env.context;
    context.wait_for_all_requests();
    const double radians = degrees * std::numbers::pi / 180.0;
    //  No B for the run up to the edge: it would end the glide again.
    ssf_press_left_joystick(context, {std::sin(radians), std::cos(radians)}, 0ms, duration, 0ms);
    ssf_mash1_button(context, BUTTON_A, duration);
    context.wait_for_all_requests();
}

CatchEnd PilotConsole::catch_pokemon(bool wild){
    //  The strongest of the story take some 10 minutes.
    constexpr Milliseconds LIMIT = 20min;
    constexpr size_t MISSES_BEFORE_BALL = 2;
    constexpr int THROWS_AT_A_WILD_ONE = 8;
    m_env.cached_map_pin.reset();
    if (wild){
        return catch_one_around(m_env, m_backend, THROWS_AT_A_WILD_ONE) ? CatchEnd::CAUGHT : CatchEnd::MISSED;
    }
    const FightEnd end = fight_and_catch(
        m_env.env, m_env.env.console, m_env.context, m_env.battle_ai,
        BallThrowOptions{.after_throw = 6s}, MISSES_BEFORE_BALL, LIMIT, /*whole_team=*/true
    );
    switch (end){
    case FightEnd::AFTER_BALL:  return CatchEnd::CAUGHT;
    case FightEnd::LOST:        return CatchEnd::LOST;
    case FightEnd::NEVER_BEGAN: return CatchEnd::NEVER_BEGAN;
    case FightEnd::TIME_UP:     return CatchEnd::TOO_LONG;
    case FightEnd::GONE:
    case FightEnd::STUCK:
        break;
    }
    return CatchEnd::MISSED;
}


//  Not open_map(): that waits for the button to fly, which the map does not
//  have before Main Mission 4.
std::optional<TrackedMission> PilotConsole::read_map(){
    constexpr size_t TRIES = 3;
    constexpr Milliseconds OPENS_IN = 5s;
    constexpr Milliseconds LOOK_EVERY = 250ms;
    //  The bar slides in with the map.
    constexpr Milliseconds MAP_SETTLE = 700ms;
    ProControllerContext& context = m_env.context;
    for (size_t c = 0; c < TRIES; c++){
        pbf_press_button(context, BUTTON_PLUS, 240ms, 300ms);
        context.wait_for_all_requests();
        for (Milliseconds waited = 0ms; waited < OPENS_IN; waited += LOOK_EVERY){
            const VideoSnapshot frame = m_env.env.console.video().snapshot();
            if (frame && map_header_shows(*frame.frame)){
                context.wait_for(MAP_SETTLE);
                const VideoSnapshot settled = m_env.env.console.video().snapshot();
                return settled ? std::optional<TrackedMission>(read_tracked_mission(*settled.frame)) : std::nullopt;
            }
            context.wait_for(LOOK_EVERY);
        }
    }
    m_backend.log("[Pilot] The map did not open.");
    return std::nullopt;
}

Guidance PilotConsole::turn_on_guidance(){
    m_env.cached_map_pin.reset();
    ConsoleHandle& console = m_env.env.console;
    ProControllerContext& context = m_env.context;
    try{
        //  How many tabs over from the one that the list opens on, right
        //  positive: this gets to them all, whether the list remembers its tab
        //  or not. The newest mission is the first of the list or the last, by
        //  the order that the player chose: up from the first is the last.
        struct Try{
            int tabs;
            bool last;
        };
        constexpr Try TRIES[] = {{0, false}, {1, false}, {1, false}, {2, false}, {-1, false}, {-2, false}, {0, true}, {1, true}, {1, true}};
        for (size_t tried = 0;; tried++){
            const std::optional<TrackedMission> tracked = read_map();
            if (!tracked){
                map_to_overworld(console, context);
                return Guidance::UNKNOWN;
            }
            if (*tracked == TrackedMission::MAIN || *tracked == TrackedMission::HYPERSPACE){
                map_to_overworld(console, context);
                m_backend.log(tried == 0
                    ? "[Pilot] The map: the game guides to a mission of the story."
                    : "[Pilot] The guidance of a mission of the story is on."
                );
                return tried == 0 ? Guidance::IS_ON : Guidance::TURNED_ON;
            }
            if (tried >= std::size(TRIES)){
                map_to_overworld(console, context);
                m_backend.log("[Pilot] The mission list has no mission of the story to guide to.");
                return Guidance::NO_MISSION;
            }
            m_backend.log(std::format(
                "[Pilot] The map: the game guides to {}. Into the mission list, try {}.",
                *tracked == TrackedMission::SIDE ? "a side mission" : "nothing", tried + 1
            ));
            pbf_press_button(context, BUTTON_X, 160ms, 1500ms);
            for (int over = std::abs(TRIES[tried].tabs); over > 0; over--){
                pbf_press_button(context, TRIES[tried].tabs > 0 ? BUTTON_R : BUTTON_L, 160ms, 800ms);
            }
            if (TRIES[tried].last){
                pbf_press_dpad(context, DPAD_UP, 160ms, 500ms);
            }
            //  The mission, then "Turn On Guidance".
            pbf_press_button(context, BUTTON_A, 160ms, 1000ms);
            pbf_press_button(context, BUTTON_A, 160ms, 1200ms);
            context.wait_for_all_requests();
            map_to_overworld(console, context);
        }
    }catch (OperationFailedException& e){
        m_backend.log(std::format("[Pilot] The mission list did not work: {}", e.message()));
        return Guidance::UNKNOWN;
    }
}


bool PilotConsole::fly_to(Location place){
    //  Zoomed out: open_map() tells by the icons whether a flight is possible,
    //  and close by there may be none in the picture.
    const std::optional<Pokemon::StoryFailure> failure = fast_travel_to(m_env, m_backend, place, /*zoom_to_max=*/true);
    m_no_flight_here = failure && failure->code != "fast_travel_not_found";     //  Pursued, or the map is closed here.
    if (!failure){
        m_not_offered.erase(place);
        return true;
    }
    m_backend.log(std::format("[Pilot] {}", *failure));
    if (!m_no_flight_here){
        m_not_offered[place] = current_time();
    }
    return false;
}

bool PilotConsole::fly_to_one_of(std::span<const Location> places, size_t& next, Milliseconds ask_again){
    //  The search through the list of places takes up to a minute for each.
    constexpr size_t MOST = 3;
    size_t asked = 0;
    for (size_t c = 0; c < places.size() && asked < MOST; c++){
        const Location place = places[next++ % places.size()];
        const auto not_offered = m_not_offered.find(place);
        if (not_offered != m_not_offered.end() && current_time() - not_offered->second < ask_again){
            continue;
        }
        asked++;
        if (fly_to(place)){
            return true;
        }
        if (m_no_flight_here){
            return false;
        }
    }
    return false;
}

bool PilotConsole::fly_to_center(bool another){
    constexpr Milliseconds ASK_AGAIN = 30min;
    if (!another && m_center){
        if (fly_to(*m_center)){
            return true;
        }
        if (m_no_flight_here){
            return false;
        }
    }
    m_no_flight_here = false;
    if (fly_to_one_of(CENTERS, m_next_center, ASK_AGAIN)){
        m_center = CENTERS[(m_next_center - 1) % std::size(CENTERS)];
        return true;
    }
    return another && m_center && !m_no_flight_here && fly_to(*m_center);
}


} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation

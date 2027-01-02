/*  PokemonLZA - Donuts, distortions and Hyperspace on the console
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <numbers>
#include <optional>
#include <string>
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "VideoGames/PokemonLZA/Inference/Map/PokemonLZA_DistortionReader.h"
#include "VideoGames/PokemonLZA/Inference/Map/PokemonLZA_MinimapReader.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_DialogChoiceBox.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_SurveyReader.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/Actions/PokemonLZA_AutoStoryNewGame.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/Actions/PokemonLZA_AutoStoryWalks.h"
#include "VideoGames/PokemonLZA/Programs/PokemonLZA_BasicNavigation.h"
#include "VideoGames/PokemonLZA/Programs/PokemonLZA_DonutMaking.h"
#include "PokemonLZA_HyperspaceConsole.h"
#include "PokemonLZA_PortalConsole.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;
using Pokemon::StoryPace;


bool add_portals_of_map(
    std::vector<PortalPlace>& portals, const ImageViewRGB32& screen, const CityPoint& player, int stars
){
    const std::optional<MapArrow> arrow = read_map_arrow(screen);
    const std::optional<MapZoom> zoom = read_map_zoom(screen);
    if (!arrow || !zoom){
        return false;
    }
    //  Two pictures show the same one some metres apart.
    constexpr double SAME_PORTAL = 15;
    for (const Distortion& distortion : read_distortions(screen)){
        //  None: something lies over them, so it may stay closed.
        if (distortion.kind == DistortionKind::ARENA || distortion.stars == 0 || distortion.stars > stars){
            continue;
        }
        const MapDistance way = distance_on_map(*arrow, distortion.x, distortion.y, *zoom);
        const CityPoint place{player.east + way.right, player.south + way.down};
        const bool known = std::any_of(portals.begin(), portals.end(), [&](const PortalPlace& portal){
            return distance(portal.place, place) < SAME_PORTAL;
        });
        if (!known){
            portals.push_back({.place = place, .battles = distortion.kind == DistortionKind::BATTLE});
        }
    }
    return true;
}

size_t row_to_try_again(size_t rows, TryAgain choice){
    switch (choice){
    case TryAgain::KEEP_HP:
        //  Between "Retry" and "Give up". It is not offered everywhere.
        return rows >= 3 ? 1 : 0;
    case TryAgain::GIVE_UP:
        return rows >= 2 ? rows - 1 : 0;
    case TryAgain::AGAIN:
        break;
    }
    return 0;
}


namespace{

class PortalConsole{
public:
    PortalConsole(StoryEnv& env, PlzaBackend& backend)
        : m_env(env)
        , m_backend(backend)
        , m_console(env.env.console)
        , m_context(env.context)
    {}

    AnshaVisit make_donuts(const PlanDonuts& donuts);
    std::optional<std::vector<PortalPlace>> find_distortions(const CityPoint& player, const PlanDonuts& donuts);
    SurveyVisit survey(bool battles);
    ArenaEnd arena(const PlanDonuts& donuts);

private:
    bool minimap_shows(const ScreenObservation& look) const;
    bool minimap_comes(Milliseconds limit);
    void leave_hotel();
    void choose_row(TryAgain choice);
    //  After a catch: through what the game says about it and out.
    void leave_arena();

    StoryEnv& m_env;
    PlzaBackend& m_backend;
    ConsoleHandle& m_console;
    ProControllerContext& m_context;
    //  Of the weakest donut that was made last.
    std::optional<int> m_stars;
};


std::optional<SpecialDonut> special_donut(const std::string& name){
    constexpr std::array<const char*, SPECIAL_DONUTS.size()> NAMES{"bad-dreams", "omega", "alpha", "delta"};
    const auto found = std::find(NAMES.begin(), NAMES.end(), name);
    return found == NAMES.end() ? std::nullopt : std::optional<SpecialDonut>(SPECIAL_DONUTS[found - NAMES.begin()]);
}

AnshaVisit PortalConsole::make_donuts(const PlanDonuts& donuts){
    m_env.cached_map_pin.reset();
    //  A survey wants some, and goes with weaker ones too: to portals with fewer
    //  stars. The portal of an arena does not open for them, unless it has only
    //  the one star that every donut is enough for.
    const bool for_survey = donuts.count > 1;
    DonutOrder order{.amount = (size_t)std::max(donuts.count, 1)};
    order.wish.max_berries = (uint8_t)std::clamp(donuts.berries, (int)MIN_DONUT_BERRIES, (int)MAX_DONUT_BERRIES);
    order.wish.stars = (uint8_t)std::clamp(donuts.stars, 0, 5);
    order.wish.weaker_is_fine = donuts.special.empty() && (for_survey || donuts.stars <= 1);
    order.wish.special = special_donut(donuts.special);
    for (const std::string& name : donuts.keep){
        if (const std::optional<SpecialDonut> special = special_donut(name)){
            order.wish.keep_for.push_back(*special);
        }
    }

    const DonutRun run = PokemonLZA::make_donuts(
        m_console, m_context, new_game_ocr_language(m_env.new_game.language), order
    );
    if (!run.message.empty()){
        m_backend.log("[Pilot] Ansha: " + run.message);
    }
    for (const MadeDonut& donut : run.donuts){
        //  What the card says can be misread as less.
        const int stars = std::max(donut.stars, donut.values.stars);
        m_backend.log(std::format("[Pilot] A donut with {} stars.", stars));
        if (!order.wish.special){
            m_stars = &donut == &run.donuts.front() ? stars : std::min(*m_stars, stars);
        }
    }
    if (run.in_overworld){
        leave_hotel();
    }
    if (!run.donuts.empty()){
        return {AnshaEnd::MADE, (int)run.donuts.size()};
    }
    switch (run.end){
    case DonutEnd::NOT_ENOUGH_BERRIES:
        return {AnshaEnd::TOO_FEW_BERRIES};
    case DonutEnd::RECIPE_NOT_OFFERED:
        return {AnshaEnd::NOT_OFFERED};
    default:
        return {AnshaEnd::FAILED};
    }
}


bool PortalConsole::minimap_shows(const ScreenObservation& look) const{
    return look.frame && *look.frame && read_minimap(*look.frame->frame);
}

bool PortalConsole::minimap_comes(Milliseconds limit){
    constexpr Milliseconds LOOK_EVERY = 300ms;
    const WallClock end = current_time() + limit;
    do{
        if (minimap_shows(m_backend.observe())){
            return true;
        }
        m_backend.wait(LOOK_EVERY);
    }while (current_time() < end);
    return false;
}

void PortalConsole::leave_hotel(){
    //  The player came in to the north, rolled on twice and went left to Ansha:
    //  the front door is behind and some steps to the left of a player who looks
    //  at Ansha. Every other try goes straight back.
    constexpr double TO_THE_DOOR[] = {-90, 180, -70, -110};
    constexpr Milliseconds SLICE = 400ms;
    constexpr size_t MOST_SLICES = 12;
    //  The prompt of Ansha shows at first.
    constexpr size_t AWAY_FROM_ANSHA = 2;
    //  The day may turn into night meanwhile.
    constexpr Milliseconds DOOR = 50s;
    if (minimap_shows(m_backend.observe())){
        return;
    }
    for (const double degrees : TO_THE_DOOR){
        m_backend.press(BUTTON_L, /*hold=*/160ms, /*release=*/400ms);
        m_backend.stick(degrees, /*duration=*/300ms, /*release=*/100ms, StoryPace::RUN);
        m_backend.press(BUTTON_L, /*hold=*/160ms, /*release=*/400ms);
        for (size_t slice = 0; slice < MOST_SLICES; slice++){
            m_backend.stick(0, SLICE, /*release=*/0ms, StoryPace::RUN);
            const ScreenObservation look = m_backend.observe();
            if (slice < AWAY_FROM_ANSHA || !look.events.has(ScreenEvent::INTERACT_PROMPT)){
                continue;
            }
            press_through_prompt(m_backend);
            if (minimap_comes(DOOR)){
                return;
            }
            //  Somebody in the lobby: without saying yes.
            pbf_mash_button(m_context, BUTTON_B, 3s);
            m_context.wait_for_all_requests();
            break;
        }
    }
    m_backend.log("[Pilot] The door of Hotel Z did not show. Looking for a way out.");
}


std::optional<std::vector<PortalPlace>> PortalConsole::find_distortions(const CityPoint& player, const PlanDonuts& donuts){
    //  The picture shows 1,200 by 675 m around the player: most of the city, but
    //  not all of it from its edge. So it is moved toward the middle as long as
    //  the blue arrow stays in it.
    constexpr CityPoint MIDDLE{500, 500};
    constexpr double IN_THE_MIDDLE = 150;
    constexpr size_t MOST_MOVES = 5;
    constexpr Milliseconds MOVE = 250ms;
    constexpr Milliseconds SETTLE = 500ms;
    constexpr size_t LOOKS = 3;
    m_env.cached_map_pin.reset();
    //  Every donut opens the portals of one star.
    const int stars = std::max(m_stars.value_or(donuts.stars), 1);
    try{
        open_map(m_console, m_context, /*zoom_to_max=*/true, /*require_icons=*/false);
        std::vector<PortalPlace> portals;
        const auto read = [&]{
            for (size_t c = 0; c < LOOKS; c++){
                m_context.wait_for(SETTLE);
                const VideoSnapshot frame = m_console.video().snapshot();
                if (frame && add_portals_of_map(portals, *frame.frame, player, stars)){
                    return true;
                }
            }
            return false;
        };
        const bool read_once = read();
        if (read_once && distance(player, MIDDLE) > IN_THE_MIDDLE){
            const double way = bearing(player, MIDDLE) * std::numbers::pi / 180.0;
            for (size_t c = 0; c < MOST_MOVES; c++){
                pbf_move_left_joystick(m_context, {std::sin(way), std::cos(way)}, MOVE, 100ms);
                m_context.wait_for_all_requests();
                if (!read()){
                    break;
                }
            }
        }
        map_to_overworld(m_console, m_context);
        if (!read_once){
            m_backend.log("[Pilot] The map does not show where the player is.");
            return std::nullopt;
        }
        return portals;
    }catch (OperationFailedException& e){
        m_backend.log(std::format("[Pilot] The map did not work: {}", e.message()));
        return std::nullopt;
    }
}


SurveyVisit PortalConsole::survey(bool battles){
    constexpr size_t MOST_TRIES = 3;
    m_env.cached_map_pin.reset();
    SurveyVisit ret;
    for (size_t c = 0; c < MOST_TRIES; c++){
        const HyperspaceVisit visit = survey_hyperspace(
            m_env.env, m_console, m_context, m_env.battle_ai, HyperspaceOptions{.battle_zone = battles}
        );
        m_backend.log(std::format(
            "[Pilot] Hyperspace: {}, with {} points, {} tasks, {} fights and {} balls.",
            to_string(visit.outcome), visit.points, visit.tasks_done, visit.fights, visit.balls_thrown
        ));
        ret.have = visit.have ? visit.have : ret.have;
        ret.need = visit.need ? visit.need : ret.need;
        ret.full |= visit.outcome == HyperspaceOutcome::SURVEY_FULL;
        ret.knocked_out = visit.outcome == HyperspaceOutcome::KNOCKED_OUT;
        if (visit.in_city){
            break;
        }
    }
    return ret;
}


void PortalConsole::choose_row(TryAgain choice){
    constexpr size_t MOST_LOOKS = 12;
    //  A press may get lost, and the next visit would take the menu for another.
    const size_t most_presses = choice == TryAgain::GIVE_UP ? 1 : 3;
    const auto read_rows = [&]{
        const VideoSnapshot frame = m_console.video().snapshot();
        return frame ? read_dialog_choice_rows(*frame.frame) : std::nullopt;
    };
    for (size_t press = 0; press < most_presses && (press == 0 || read_rows()); press++){
        for (size_t c = 0; c < MOST_LOOKS; c++){
            const std::optional<DialogChoiceRows> rows = read_rows();
            if (!rows){
                m_context.wait_for(400ms);
                continue;
            }
            const size_t row = row_to_try_again(rows->count, choice);
            if (rows->selected == row){
                break;
            }
            pbf_press_dpad(m_context, rows->selected < row ? DPAD_DOWN : DPAD_UP, 160ms, 340ms);
            m_context.wait_for_all_requests();
        }
        pbf_press_button(m_context, BUTTON_A, 160ms, 1500ms);
        m_context.wait_for_all_requests();
    }
}

void PortalConsole::leave_arena(){
    //  The film of the catch and what is registered after it.
    constexpr Milliseconds LIMIT = 2min;
    constexpr Milliseconds LOOK_EVERY = 500ms;
    constexpr size_t SURE = 4;
    const HyperspaceHooks hooks = make_hyperspace_hooks(m_env.env, m_console, m_context, m_env.battle_ai);
    const WallClock end = current_time() + LIMIT;
    size_t free = 0;
    while (current_time() < end){
        const HyperspaceLook look = hooks.look();
        if (look.screen == HyperspaceScreen::CITY){
            return;
        }
        if (look.screen == HyperspaceScreen::DIALOG){
            pbf_press_button(m_context, BUTTON_A, 160ms, 340ms);
        }
        free = look.screen == HyperspaceScreen::HYPERSPACE ? free + 1 : 0;
        if (free >= SURE){
            break;
        }
        m_context.wait_for(LOOK_EVERY);
    }
    if (free >= SURE && !hooks.leave()){
        m_backend.log("[Pilot] The way out of the arena did not work: the clock ends it.");
    }
}

ArenaEnd PortalConsole::arena(const PlanDonuts& donuts){
    //  Each try heals the party and fills the clock of the donut again. The
    //  berries of a special donut are hard to get, so that one is never given up.
    const bool special = !donuts.special.empty();
    const size_t MOST_TRIES = special ? 15 : 8;
    m_env.cached_map_pin.reset();
    for (size_t tries = 1;; tries++){
        const ArenaVisit visit = fight_in_arena(m_env.env, m_console, m_context, m_env.battle_ai);
        m_backend.log(std::format(
            "[Pilot] The arena: {}, with {} attacks and {} balls.", to_string(visit.outcome), visit.attacks, visit.balls_thrown
        ));
        if (visit.outcome == ArenaOutcome::CAUGHT){
            if (!visit.in_city && !visit.bonus_ball){
                m_backend.log("[Pilot] The golden ball after the catch may still be there.");
            }
            if (!visit.in_city){
                leave_arena();
            }
            return ArenaEnd::CAUGHT;
        }
        if (visit.try_again_shows){
            const bool give_up = tries >= MOST_TRIES;
            if (give_up && special){
                m_backend.log(std::format("[Pilot] Lost {} times. The game still asks: this donut is not given up.", tries));
                return ArenaEnd::STILL_ASKS;
            }
            m_backend.log(give_up ? "[Pilot] Lost: another time." : "[Pilot] Lost: once more.");
            choose_row(give_up ? TryAgain::GIVE_UP : TryAgain::KEEP_HP);
            if (!give_up){
                continue;
            }
        }
        switch (visit.outcome){
        case ArenaOutcome::NEVER_BEGAN:
            return ArenaEnd::NOBODY;
        case ArenaOutcome::STUCK:
        case ArenaOutcome::TIME_UP:
            return ArenaEnd::NOT_CAUGHT;
        default:
            return ArenaEnd::LOST;
        }
    }
}

} // namespace


PortalHooks make_portal_hooks(StoryEnv& env, PlzaBackend& backend){
    const auto game = std::make_shared<PortalConsole>(env, backend);
    return PortalHooks{
        .make_donuts = [game](const PlanDonuts& donuts){ return game->make_donuts(donuts); },
        .find_distortions = [game](const CityPoint& player, const PlanDonuts& donuts){
            return game->find_distortions(player, donuts);
        },
        .in_hyperspace = [](const ScreenObservation& look){
            return look.frame && *look.frame && is_in_hyperspace(*look.frame->frame);
        },
        .survey = [game](bool battles){ return game->survey(battles); },
        .arena = [game](const PlanDonuts& donuts){ return game->arena(donuts); },
    };
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation

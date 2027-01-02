/*  PokemonLZA - Hyperspace on the console
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  What the Hyperspace survey and the arena fight need of the game that is on
 *  the screen.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_HyperspaceConsole_H
#define PokemonAutomation_PokemonLZA_HyperspaceConsole_H

#include <cstdint>
#include <vector>
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "VideoGames/PokemonLZA/Programs/PokemonLZA_BallThrow.h"
#include "PokemonLZA_HyperspaceSurvey.h"

namespace PokemonAutomation{
    class Logger;
    class ProgramEnvironment;
namespace NintendoSwitch{

class ConsoleHandle;

namespace PokemonLZA{

class BattleAIOption;


//  What one picture shows.
HyperspaceLook read_hyperspace_look(Logger& logger, const ImageViewRGB32& screen);

//  The ground and the walls around the player in coarse gray, without the player
//  and what the game draws over them.
std::vector<uint8_t> coarse_view(const ImageViewRGB32& screen);
//  The part of it that changed, 0 to 1. Against a wall next to nothing does.
double changed_part(const std::vector<uint8_t>& before, const std::vector<uint8_t>& after);

//  A throw and the time the ball takes to shake.
constexpr BallThrowOptions HYPERSPACE_THROW{.after_throw = Milliseconds(4000)};


//  `env`, `console`, `context` and `battle_ai` have to outlive the hooks.
HyperspaceHooks make_hyperspace_hooks(
    ProgramEnvironment& env, ConsoleHandle& console, ProControllerContext& context,
    BattleAIOption& battle_ai, const BallThrowOptions& ball = HYPERSPACE_THROW
);
ArenaHooks make_arena_hooks(
    ProgramEnvironment& env, ConsoleHandle& console, ProControllerContext& context,
    BattleAIOption& battle_ai, const BallThrowOptions& ball = HYPERSPACE_THROW
);

//  Begins right after the arrival, beside the portal.
HyperspaceVisit survey_hyperspace(
    ProgramEnvironment& env, ConsoleHandle& console, ProControllerContext& context,
    BattleAIOption& battle_ai, const HyperspaceOptions& options = {}, const BallThrowOptions& ball = HYPERSPACE_THROW
);

//  Goes up to the Rogue Mega Pokemon of an arena, beats it and throws balls.
//  Begins right after the arrival there.
ArenaVisit fight_in_arena(
    ProgramEnvironment& env, ConsoleHandle& console, ProControllerContext& context,
    BattleAIOption& battle_ai, const ArenaOptions& options = {}, const BallThrowOptions& ball = HYPERSPACE_THROW
);



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif

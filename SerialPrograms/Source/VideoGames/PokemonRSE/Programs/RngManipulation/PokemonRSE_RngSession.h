/*  RSE RNG Session
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: the steps that the RNG programs of Ruby, Sapphire and Emerald share.
 *
 *  From the reset to the press that counts everything goes by the clock (PokemonRSE_RngTiming.h). After that time does
 *  not matter any more, and the program looks at the screen: the battle, the ball, the summary.
 *  Nothing here ever saves the game.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_RngSession_H
#define PokemonAutomation_PokemonRSE_RngSession_H

#include <functional>
#include <optional>
#include <set>
#include <string>
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/Language.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "Pokemon/Pokemon_AdvRng.h"
#include "VideoGames/PokemonRSE/Inference/Menus/PokemonRSE_StartMenuDetector.h"
#include "PokemonRSE_RngCore.h"
#include "PokemonRSE_RngTiming.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
    class ConsoleHandle;
    class ProController;
    using ProControllerContext = ControllerContext<ProController>;
namespace PokemonRSE{


//  A Pokemon as its summary shows it.
struct SummaryReading{
    uint8_t level = 0;
    Pokemon::AdvGender gender = Pokemon::AdvGender::Any;
    Pokemon::AdvNature nature = Pokemon::AdvNature::Any;
    Pokemon::StatReads stats;
    std::optional<uint16_t> trainer_id;
    bool shiny = false;
    //  Only when it was asked for and read.
    std::optional<HeldItem> item;
    VideoSnapshot screen;
};
std::string describe_reading(const SummaryReading& reading);

//  A wild Pokemon as the battle shows it. Empty, 0 and Any: not read.
struct FoeReading{
    std::string species;
    uint8_t level = 0;
    Pokemon::AdvGender gender = Pokemon::AdvGender::Any;
};

//  What the ball did.
enum class BallResult{
    CAUGHT,
    BROKE_FREE,
    //  Neither the battle menu nor the field came back.
    LOST,
};


class RngSession{
public:
    RngSession(ConsoleHandle& console, ProControllerContext& context, RseGame game, Language language);

    //  Pictures of the game in a second on this device, and between milliseconds after the reset and pictures.
    double pictures_per_second() const{ return m_pictures_per_second; }
    double to_ms(double pictures) const{ return pictures * 1000 / m_pictures_per_second; }
    double to_pictures(double ms) const{ return ms * m_pictures_per_second / 1000; }

    //  Reset once and look when the menu with CONTINUE is there, and whether the message about a dry battery comes
    //  first. Before the first row. Throws if there is no menu.
    void check_start();

    //  The row of presses from the reset until the game is loaded. After field_ms() the player can move.
    TimedPresses start_row() const;
    double field_ms() const;

    //  What a press at "picture" gives, as a first guess: "delay" is what the game still needs after it.
    double first_offset(double delay) const;


    ////////////////////////////////////////////////////////////////////////////////////////
    //  By looking. All of these say false or nothing when the screen does not come.

    //  B at every text until FIGHT, BAG, POKeMON, RUN.
    bool wait_for_battle_menu(Milliseconds timeout);

    //  At the battle menu. "species": the ones that can come here.
    FoeReading read_foe(const std::set<std::string>& species);

    //  At the battle menu: throws the ball at this place of the ball pocket (1 = the first), and again as long as it
    //  breaks free, up to "throws" times.
    BallResult catch_foe(int ball_position, int throws);
    //  Right after a throw, from the text in an English game: how often the ball shook, 0 to 3, or 4 for caught. -1: not read.
    int read_shakes(const std::string& species, Milliseconds timeout);
    //  After a throw: B until the battle menu or the field is back.
    BallResult finish_throw();

    //  At the battle menu: the summary of the Pokemon that fights. "only_one": it is the only one of the party.
    bool open_summary_in_battle(bool only_one = false);
    //  In the field: the START menu, with the cursor on this one.
    bool open_start_menu(StartMenuSlot slot = StartMenuSlot::POKEMON);
    //  In the field: the summary of the last Pokemon in the party.
    bool open_newest_summary();

    //  On the first page of a summary. "species": to read its item too.
    std::optional<SummaryReading> read_summary(const SpeciesFacts* species = nullptr);

    //  Resets, loads the game and reads the last Pokemon of the party as it was saved. A new one is known by being another
    //  one: a wild one can run away, and with a full party it goes to the PC. Throws if it cannot be read.
    SummaryReading read_saved_newest();

private:
    bool snapshot_menu(double menu_ms, bool& battery_message);
    bool wait_for_page(int page, Milliseconds timeout);

private:
    ConsoleHandle& m_console;
    ProControllerContext& m_context;
    const RseGame m_game;
    const Language m_language;
    double m_pictures_per_second;
    double m_menu_ms;
    bool m_battery_message = false;
};


//  Whether two readings are of one and the same Pokemon.
bool same_pokemon(const SummaryReading& a, const SummaryReading& b);


//  Some advances never come: what the game does just before jumps over them. Counts how often the target should have come.
class MissedTarget{
public:
    //  "chance": that of a press that was aimed at the target with a known offset, and did not give it.
    void add(double chance){ m_expected += chance; }
    void reset(){ m_expected = 0; }
    //  Whether to go on to the next target: by now this one would have come but for one time in a thousand. Never when the
    //  player gave it: then only the log says so.
    bool next_target(Logger& logger, bool players_own);
private:
    double m_expected = 0;
};


//  The ranges of the IVs that a reading leaves, for AdvRngFilters.
Pokemon::AdvRngFilters reading_to_filters(const SummaryReading& reading, const std::string& species);
int16_t gender_threshold_of(const std::string& species);

//  Puts one try into the estimator and says in the log what it was. "target": the advance that was meant.
//  Returns the advance that it most likely was, -1 if nothing fits.
OffsetEstimator::Likely learn_from_try(
    Logger& logger, OffsetEstimator& estimator, double picture, uint32_t target, const OffsetEstimator::Fit& fit
);


//  Whether the hunt is over after a Pokemon was read.
class RngJudge{
public:
    enum class Verdict{
        GO_ON,
        //  The target, as calculated.
        TARGET,
        //  Not the target, but one with everything that was asked for.
        AS_GOOD,
        //  Not what was asked for, but a shiny: not to be reset away.
        SHINY,
    };
    //  The calculated Pokemon at an advance.
    using PokemonAt = std::function<Pokemon::AdvPokemonResult(uint32_t advance)>;

    //  "only_target": the player gave the advance, so another one is never as good.
    RngJudge(ConsoleHandle& console, const RngFilters& filters, int16_t gender_threshold, bool only_target)
        : m_console(console)
        , m_filters(filters)
        , m_gender_threshold(gender_threshold)
        , m_only_target(only_target)
    {}

    //  Learns from the try. Throws when the IDs that the player gave cannot be right, and when what comes keeps fitting
    //  nothing: then the random numbers are not where the program thinks.
    Verdict judge(
        OffsetEstimator& estimator, double picture, uint32_t target,
        const OffsetEstimator::Fit& fit, const PokemonAt& pokemon_at, const SummaryReading& reading
    );

    //  For the player, when it is not GO_ON.
    std::string message(Verdict verdict, const Pokemon::AdvPokemonResult& target) const;

private:
    ConsoleHandle& m_console;
    const RngFilters m_filters;
    const int16_t m_gender_threshold;
    const bool m_only_target;
    int m_not_shiny = 0;
    int m_nothing_fits = 0;
};



}
}
}
#endif

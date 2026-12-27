/*  AIPlaysAll Legends: Arceus: Seed from Two Pokemon (the page)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the player saw of two Pokemon of one spot, made into the group seed
 *  of that spot. The arithmetic is in AIPlaysAll_LASeedCrack.cpp; the way of
 *  doing it is that of pla-reverse-gui (see the header).
 *
 */

#include <algorithm>
#include <atomic>
#include <mutex>
#include <thread>
#include <QElapsedTimer>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/GroupOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Globals.h"
#include "ComputerPrograms/ComputerProgram.h"
#include "Pokemon/Pokemon_Strings.h"
#include "AIPlaysAll_SysBot.h"
#include "AIPlaysAll_LASpawns.h"
#include "AIPlaysAll_LASeedCrack.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace LegendsArceus{



bool parse_exact_ivs(const std::string& text, int ivs[6]){
    const QStringList parts = QString::fromStdString(text).split(QRegularExpression("[\\s,/]+"), Qt::SkipEmptyParts);
    if (parts.size() != 6){
        return false;
    }
    int parsed[6];
    for (int c = 0; c < 6; c++){
        bool ok = false;
        parsed[c] = parts[c].toInt(&ok);
        if (!ok || parsed[c] < 0 || parsed[c] > 31){
            return false;
        }
    }
    std::copy(std::begin(parsed), std::end(parsed), ivs);
    return true;
}

//  "0,46 m", "35.0 lbs." or "1,460.0" as "0.46", "35.0" and "1460.0": a
//  decimal comma, as many languages write it, a comma between thousands next
//  to a decimal point, and a unit after the number.
std::string clean_shown_number(const std::string& text){
    QString cleaned = QString::fromStdString(text).trimmed();
    if (cleaned.contains('.')){
        cleaned.remove(',');
    }else{
        cleaned.replace(',', '.');
    }
    cleaned.remove(QRegularExpression("\\s*[A-Za-z]+\\.?$"));
    return cleaned.trimmed().toStdString();
}



namespace{

std::string minutes_text(double seconds){
    if (seconds < 90){
        return std::to_string((int)(seconds + 0.5)) + " s";
    }
    if (seconds < 90 * 60){
        return std::to_string((int)(seconds / 60 + 0.5)) + " min";
    }
    return QString::number(seconds / 3600, 'f', 1).toStdString() + " hours";
}


enum class Units{
    METRIC,
    IMPERIAL,
};

enum class AbilityChoice{
    FIRST,
    SECOND,
    EITHER,
};

const EnumDropdownDatabase<AbilityChoice>& ability_database(){
    static const EnumDropdownDatabase<AbilityChoice> database({
        {AbilityChoice::FIRST,  "first",    "The first of its species"},
        {AbilityChoice::SECOND, "second",   "The second of its species"},
        {AbilityChoice::EITHER, "either",   "Either (one ability, or not sure): takes twice as long"},
    });
    return database;
}

const EnumDropdownDatabase<SeenGender>& gender_database(){
    static const EnumDropdownDatabase<SeenGender> database({
        {SeenGender::MALE,      "male",     "Male"},
        {SeenGender::FEMALE,    "female",   "Female"},
        {SeenGender::NONE,      "none",     "No gender"},
    });
    return database;
}

const IntegerEnumDropdownDatabase& nature_database(){
    static const IntegerEnumDropdownDatabase database = []{
        IntegerEnumDropdownDatabase ret;
        for (int c = 0; c < 25; c++){
            const std::string name = nature_name(c);
            ret.add((size_t)c, QString::fromStdString(name).toLower().toStdString(), name);
        }
        return ret;
    }();
    return database;
}


//  What the player saw of one of the two.
class SeenPokemonGroup : public GroupOption{
public:
    explicit SeenPokemonGroup(std::string label)
        : GroupOption(std::move(label), LockMode::LOCK_WHILE_RUNNING)
        , SPECIES(
            false,
            "<b>Species:</b><br>Its English name; a form of Hisui as \"Growlithe (Hisuian)\".",
            LockMode::LOCK_WHILE_RUNNING,
            "", "Bidoof"
        )
        , ROLLS(
            "<b>Shiny rolls of its species then:</b><br>1, plus 1 for research level 10 of its page, 2 more for a perfect "
            "page and 3 for the Shiny Charm: 1 to 7. With a wrong number nothing is found.",
            LockMode::LOCK_WHILE_RUNNING,
            1, 1, 32
        )
        , IVS(
            false,
            "<b>IVs:</b><br>HP, Atk, Def, SpA, SpD, Spe, each exactly (0 to 31). Legends: Arceus only shows effort levels: "
            "move the " + Pokemon::STRING_POKEMON + " with " + Pokemon::STRING_POKEMON + " HOME to another game and work them "
            "out there (its judge, or its stats at a few levels).",
            LockMode::LOCK_WHILE_RUNNING,
            "", "31 20 3 15 0 27"
        )
        , ABILITY(
            "<b>Ability:</b><br>In that other game: the first or the second of the two of its species, in the order of "
            "Serebii or Bulbapedia.",
            ability_database(),
            LockMode::LOCK_WHILE_RUNNING,
            AbilityChoice::FIRST
        )
        , GENDER(
            "<b>Gender:</b>",
            gender_database(),
            LockMode::LOCK_WHILE_RUNNING,
            SeenGender::MALE
        )
        , NATURE(
            "<b>Nature:</b>",
            nature_database(),
            LockMode::LOCK_WHILE_RUNNING,
            0
        )
        , HEIGHT(
            false,
            "<b>Height on its summary:</b><br>As shown: 0.46 (m) or 1'6\".",
            LockMode::LOCK_WHILE_RUNNING,
            "", "0.46"
        )
        , WEIGHT(
            false,
            "<b>Weight on its summary:</b><br>As shown, in kg or lbs.",
            LockMode::LOCK_WHILE_RUNNING,
            "", "35.0"
        )
        , EVOLVED_SPECIES(
            false,
            "<b>After evolving (optional, strongly advised), species:</b><br>Evolve it, before you move it to HOME, and write "
            "down its height and weight again. That leaves far fewer seeds, so that the last step takes minutes instead of "
            "hours; it matters most for the first one.",
            LockMode::LOCK_WHILE_RUNNING,
            "", "Bibarel"
        )
        , EVOLVED_HEIGHT(
            false,
            "<b>After evolving, height:</b>",
            LockMode::LOCK_WHILE_RUNNING,
            "", "1.05"
        )
        , EVOLVED_WEIGHT(
            false,
            "<b>After evolving, weight:</b>",
            LockMode::LOCK_WHILE_RUNNING,
            "", "33.5"
        )
    {
        PA_ADD_OPTION(SPECIES);
        PA_ADD_OPTION(ROLLS);
        PA_ADD_OPTION(IVS);
        PA_ADD_OPTION(ABILITY);
        PA_ADD_OPTION(GENDER);
        PA_ADD_OPTION(NATURE);
        PA_ADD_OPTION(HEIGHT);
        PA_ADD_OPTION(WEIGHT);
        PA_ADD_OPTION(EVOLVED_SPECIES);
        PA_ADD_OPTION(EVOLVED_HEIGHT);
        PA_ADD_OPTION(EVOLVED_WEIGHT);
    }

public:
    StringOption SPECIES;
    SimpleIntegerOption<uint8_t> ROLLS;
    StringOption IVS;
    EnumDropdownOption<AbilityChoice> ABILITY;
    EnumDropdownOption<SeenGender> GENDER;
    IntegerEnumDropdownOption NATURE;
    StringOption HEIGHT;
    StringOption WEIGHT;
    StringOption EVOLVED_SPECIES;
    StringOption EVOLVED_HEIGHT;
    StringOption EVOLVED_WEIGHT;
};


class SeedCrack_Descriptor : public ComputerProgramDescriptor{
public:
    SeedCrack_Descriptor()
        : ComputerProgramDescriptor(
            "AIPlaysAll:LASeedCrack",
            Pokemon::STRING_POKEMON + " LA", "Seed from Two " + Pokemon::STRING_POKEMON,
            "",
            "Finds the group seed of a spawn spot from two " + Pokemon::STRING_POKEMON + " that came from it, without a "
            "modded Switch: from their IVs, ability, gender, nature, height and weight. No controller needed.",
            PanelQualityStanding::EXPERIMENTAL
        )
    {}
    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override;
};


class SeedCrack : public ComputerProgramInstance{
public:
    SeedCrack()
        : SETUP_TEXT(
            "<b>Experimental:</b> checked with " + Pokemon::STRING_POKEMON + " made by AIPlaysAll's own arithmetic, not "
            "yet with those of a real game. Tell us how it goes.<br>"
            "<b>What it does:</b> everything that comes at a spawn spot follows from one number, its group seed, which the "
            "game does not show. Two " + Pokemon::STRING_POKEMON + " that came from the spot one after the other tell it: "
            "their IVs, ability, gender, nature, height and weight all follow from it. With the seed, <i>Spawn Search</i> "
            "shows what comes next, and <i>Advance a Spot</i> plays the advances up to the one you want.<br>"
            "<b>How:</b> catch the first " + Pokemon::STRING_POKEMON + " of the spot (1), rest in a tent at a camp to "
            "another time of day, and catch the next one (2); with more at a time, see below. Neither may be shiny or an "
            "alpha. Write down gender, nature, height and weight (and again after evolving), then move both with "
            + Pokemon::STRING_POKEMON + " HOME to another game for the IVs and the ability. Don't go back to Jubilife "
            "Village in between: that gives the spot a new seed.<br>"
            "<b>Time:</b> the first step takes about ten seconds for each; the last one the longer, the more seeds the "
            "first " + Pokemon::STRING_POKEMON + " leaves: from minutes to hours, on every core. The log says how long, "
            "after the first ones.<br>"
            "The way of doing it is that of <a href=\"https://github.com/Lincoln-LM/pla-reverse-gui/wiki/Usage-Guide\">"
            "pla-reverse-gui</a> by Lincoln-LM (GPL-3.0; none of its code is used). The average sizes of the species "
            "come from <a href=\"https://github.com/PokeAPI/pokeapi\">PokeAPI</a> (BSD 3-Clause)."
        )
        , SPOT(
            "<b>Kind of spot:</b><br>More at a time: save with the first ones there and note them all. Make one leave "
            "(defeat, catch or scare it off), rest, and the new one is 1. Go back to the save, make two leave, rest: the "
            "second new one is 2.",
            {
                {SpotSize::ONE_AT_A_TIME,   "one",  "One at a time: 2 came after 1 was gone"},
                {SpotSize::MORE_AT_A_TIME,  "more", "More at a time: 1 after one left, 2 after two left (same save)"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            SpotSize::ONE_AT_A_TIME
        )
        , FIRST(Pokemon::STRING_POKEMON + " 1 (the first that came)")
        , SECOND(Pokemon::STRING_POKEMON + " 2 (the one after it)")
        , UNITS(
            "<b>The game shows sizes in:</b>",
            {
                {Units::METRIC,     "metric",   "Meters and kilograms"},
                {Units::IMPERIAL,   "imperial", "Feet, inches and pounds"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            Units::METRIC
        )
        , SURE_OF_ROUNDING(
            "<b>The game rounds sizes to the nearest:</b><br>As other tools for this game take it. Turn this off when "
            "nothing is found: each height and weight then allows one more step either way (slower).",
            LockMode::LOCK_WHILE_RUNNING,
            true
        )
        , THREADS(
            "<b>Threads:</b><br>0: every core of this computer. Fewer leaves the computer free for other things, but "
            "takes longer.",
            LockMode::LOCK_WHILE_RUNNING,
            0, 0, 64
        )
    {
        PA_ADD_STATIC(SETUP_TEXT);
        PA_ADD_OPTION(SPOT);
        PA_ADD_OPTION(FIRST);
        PA_ADD_OPTION(SECOND);
        PA_ADD_OPTION(UNITS);
        PA_ADD_OPTION(SURE_OF_ROUNDING);
        PA_ADD_OPTION(THREADS);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        env.log(PROGRAM_NAME + " build " + PROGRAM_BUILD + " (Legends: Arceus: Seed from Two Pokemon, experimental)", COLOR_BLUE);

        const bool imperial = (Units)UNITS == Units::IMPERIAL;
        const std::vector<SeenPokemon> first = read_pokemon(env, FIRST, "Pokemon 1", imperial);
        const std::vector<SeenPokemon> second = read_pokemon(env, SECOND, "Pokemon 2", imperial);
        const SpotSize spot = SPOT;

        std::atomic<bool> stop(false);
        SearchControl control;
        control.threads = THREADS;
        control.stop = &stop;
        const size_t threads = control.threads != 0
            ? control.threads
            : std::max<size_t>(1, std::thread::hardware_concurrency());

        const std::vector<uint64_t> first_fixed = fixed_seeds(env, scope, "Pokemon 1", first, control, stop);
        const std::vector<uint64_t> second_fixed = fixed_seeds(env, scope, "Pokemon 2", second, control, stop);
        if (first_fixed.empty() || second_fixed.empty()){
            env.log(
                "No seed makes " + std::string(first_fixed.empty() ? "Pokemon 1" : "Pokemon 2") + " as you wrote it. "
                "Check its shiny rolls, the IVs (exact, in the order HP, Atk, Def, SpA, SpD, Spe), the ability, the "
                "nature, the units and the species; or turn off \"The game rounds sizes to the nearest\".",
                COLOR_RED
            );
            throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, "No seed found.");
        }

        //  How long the last step takes: try a few first.
        QElapsedTimer timer;
        timer.start();
        const size_t tries = std::min<size_t>(3, first_fixed.size());
        for (size_t c = 0; c < tries; c++){
            scope.throw_if_cancelled();
            (void)generator_seeds_of(first_fixed[c]);
        }
        const double each = (double)timer.elapsed() / 1000. / (double)tries;
        env.log(
            "Step 2: the group seed, from the " + std::to_string(first_fixed.size()) + " seeds of Pokemon 1 on " +
            std::to_string(threads) + (threads == 1 ? " thread" : " threads") + ": about " +
            minutes_text(each * (double)first_fixed.size() / (double)threads) + " (" +
            QString::number(each, 'f', 2).toStdString() + " s each).",
            COLOR_BLUE
        );

        std::mutex lock;
        QElapsedTimer search_timer;
        search_timer.start();
        int last_tenth = 0;
        qint64 last_log_ms = 0;
        control.progress = [&](double part){
            std::lock_guard<std::mutex> lg(lock);
            if (scope.cancelled()){
                stop.store(true);
            }
            const qint64 now = search_timer.elapsed();
            const int tenth = (int)(part * 10);
            if (part <= 0 || part >= 1 || (tenth <= last_tenth && now - last_log_ms < 60000)){
                return;
            }
            last_tenth = std::max(last_tenth, tenth);
            last_log_ms = now;
            const double left = (double)now / 1000. * (1 - part) / part;
            env.log(
                std::to_string((int)(part * 100)) + "% done, about " + minutes_text(left) + " left."
            );
        };
        const GroupSeedSearch result = find_group_seed(first_fixed, second_fixed, spot, control);
        scope.throw_if_cancelled();
        if (!result.complete){
            throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, "Stopped before the end.");
        }
        const double seconds = (double)search_timer.elapsed() / 1000.;

        if (result.group_seeds.empty()){
            env.log(
                "No group seed makes both (" + minutes_text(seconds) + "). Check that 2 came right after 1 from the same "
                "spot, the kind of spot, and that you did not go to Jubilife Village in between.",
                COLOR_RED
            );
            throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, "No group seed found.");
        }
        env.log(
            std::to_string(result.group_seeds.size()) + (result.group_seeds.size() == 1 ? " group seed" : " group seeds") +
            " found in " + minutes_text(seconds) + ":",
            COLOR_GREEN
        );
        for (uint64_t seed : result.group_seeds){
            env.log("Group seed 0x" + SysBot::hex(seed, 16) + " (" + std::to_string(seed) + ")", COLOR_GREEN);
        }
        std::string error;
        if (!save_last_group_seed(last_group_seed_file(), result.group_seeds[0], error)){
            env.log(error, COLOR_RED);
        }else{
            env.log(
                "Saved: in Spawn Search choose \"Seed from Two Pokemon\" as where the seed comes from." +
                std::string(result.group_seeds.size() > 1 ? " Only the first is saved; type another one in there." : ""),
                COLOR_BLUE
            );
        }
        if (spot == SpotSize::ONE_AT_A_TIME){
            env.log(
                "In Spawn Search choose \"A fixed spot: one at a time\": the line with nothing to remove is Pokemon 1, "
                "the next one Pokemon 2. A line that removes n times is advance n - 2 for Advance a Spot (advance 0 comes "
                "with the first rest after you caught Pokemon 2).",
                COLOR_BLUE
            );
        }else{
            env.log(
                "This is the seed of the spot just before Pokemon 1 and 2 came. Spawn Search does not know spots with "
                "two or three at a time yet: use it in another tool's generator.",
                COLOR_ORANGE
            );
        }
    }

private:
    std::vector<SeenPokemon> read_pokemon(ProgramEnvironment& env, const SeenPokemonGroup& group, const std::string& name, bool imperial){
        const bool sure = SURE_OF_ROUNDING;
        const std::string species_text = group.SPECIES;
        const SpeciesSize* species = find_species(species_text);
        if (species == nullptr){
            throw UserSetupError(
                env.logger(),
                name + ": \"" + species_text + "\" is not a species of Legends: Arceus that is known here."
            );
        }
        SeenPokemon seen;
        seen.rolls = group.ROLLS;
        if (!parse_exact_ivs(group.IVS, seen.ivs)){
            throw UserSetupError(env.logger(), name + ": the IVs must be six numbers from 0 to 31, like 31 20 3 15 0 27.");
        }
        seen.nature = (int)group.NATURE.current_value();
        seen.gender_ratio = species->gender_ratio;
        switch (species->gender_ratio){
        case 0:     seen.gender = SeenGender::MALE; break;
        case 254:   seen.gender = SeenGender::FEMALE; break;
        case 255:   seen.gender = SeenGender::NONE; break;
        default:
            seen.gender = group.GENDER;
            if (seen.gender == SeenGender::NONE){
                throw UserSetupError(env.logger(), name + ": " + species->slug + " is male or female.");
            }
        }

        std::vector<SizeMeasurement> measurements;
        SizeMeasurement measurement;
        measurement.species = species;
        if (!shown_height_cm(clean_shown_number(group.HEIGHT), imperial, measurement.min_height_cm, measurement.max_height_cm, sure)){
            throw UserSetupError(env.logger(), name + ": the height must be as the game shows it, like " + std::string(imperial ? "1'6\"." : "0.46."));
        }
        if (!shown_weight_hg(clean_shown_number(group.WEIGHT), imperial, measurement.min_weight_hg, measurement.max_weight_hg, sure)){
            throw UserSetupError(env.logger(), name + ": the weight must be as the game shows it, like 35.0.");
        }
        measurements.emplace_back(measurement);

        const std::string evolved_text = group.EVOLVED_SPECIES;
        if (!QString::fromStdString(evolved_text).trimmed().isEmpty()){
            SizeMeasurement evolved;
            evolved.species = find_species(evolved_text);
            if (evolved.species == nullptr){
                throw UserSetupError(
                    env.logger(),
                    name + ": \"" + evolved_text + "\" is not a species of Legends: Arceus that is known here."
                );
            }
            if (!shown_height_cm(clean_shown_number(group.EVOLVED_HEIGHT), imperial, evolved.min_height_cm, evolved.max_height_cm, sure) ||
                !shown_weight_hg(clean_shown_number(group.EVOLVED_WEIGHT), imperial, evolved.min_weight_hg, evolved.max_weight_hg, sure)
            ){
                throw UserSetupError(env.logger(), name + ": after evolving, the height and the weight are needed as well.");
            }
            measurements.emplace_back(evolved);
        }
        seen.sizes = possible_sizes(measurements);
        const size_t sizes = count_sizes(seen.sizes);
        env.log(
            name + ": " + species->slug + ", " + std::to_string(sizes) + " of 65536 pairs of size scalars fit its " +
            (measurements.size() == 1 ? "size." : "sizes before and after evolving."),
            COLOR_BLUE
        );
        if (sizes == 0){
            throw UserSetupError(
                env.logger(),
                name + ": no size fits. Check the species, the units and the numbers, or turn off \"The game rounds sizes "
                "to the nearest\"."
            );
        }

        std::vector<SeenPokemon> ret;
        const AbilityChoice ability = group.ABILITY;
        if (ability != AbilityChoice::SECOND){
            seen.ability = 0;
            ret.emplace_back(seen);
        }
        if (ability != AbilityChoice::FIRST){
            seen.ability = 1;
            ret.emplace_back(seen);
        }
        return ret;
    }

    std::vector<uint64_t> fixed_seeds(
        ProgramEnvironment& env, CancellableScope& scope, const std::string& name,
        const std::vector<SeenPokemon>& variants, SearchControl control, std::atomic<bool>& stop
    ){
        std::mutex lock;
        int last_quarter = 0;
        control.progress = [&](double part){
            std::lock_guard<std::mutex> lg(lock);
            if (scope.cancelled()){
                stop.store(true);
            }
            const int quarter = (int)(part * 4);
            if (quarter > last_quarter && quarter < 4){
                last_quarter = quarter;
                env.log(name + ": " + std::to_string(quarter * 25) + "%...");
            }
        };
        QElapsedTimer timer;
        timer.start();
        std::vector<uint64_t> ret;
        for (const SeenPokemon& seen : variants){
            last_quarter = 0;
            bool complete = true;
            const std::vector<uint64_t> found = find_fixed_seeds(seen, control, &complete);
            scope.throw_if_cancelled();
            if (!complete){
                throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, "Stopped before the end.");
            }
            ret.insert(ret.end(), found.begin(), found.end());
        }
        std::sort(ret.begin(), ret.end());
        ret.erase(std::unique(ret.begin(), ret.end()), ret.end());
        env.log(
            "Step 1, " + name + ": " + std::to_string(ret.size()) + (ret.size() == 1 ? " seed fits" : " seeds fit") +
            " (" + minutes_text((double)timer.elapsed() / 1000.) + ").",
            ret.empty() ? COLOR_RED : COLOR_BLUE
        );
        return ret;
    }

private:
    StaticTextOption SETUP_TEXT;
    EnumDropdownOption<SpotSize> SPOT;
    SeenPokemonGroup FIRST;
    SeenPokemonGroup SECOND;
    EnumDropdownOption<Units> UNITS;
    BooleanCheckBoxOption SURE_OF_ROUNDING;
    SimpleIntegerOption<uint8_t> THREADS;
};

std::unique_ptr<ComputerProgramInstance> SeedCrack_Descriptor::make_instance() const{
    return std::make_unique<SeedCrack>();
}

}


std::unique_ptr<PanelDescriptor> make_SeedCrack(){
    return std::make_unique<SeedCrack_Descriptor>();
}



}
}
}

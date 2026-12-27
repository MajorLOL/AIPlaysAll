/*  Den Seed Finder
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: see the header.
 *
 */

#include <algorithm>
#include <atomic>
#include <cmath>
#include <set>
#include <QElapsedTimer>
#include <QString>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/PrettyPrint.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "CommonFramework/Tools/ProgramEnvironment.h"
#include "Pokemon/Pokemon_Strings.h"
#include "PokemonSwSh_OverworldRNGOptions.h"
#include "PokemonSwSh_DenSeedFinder.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace Pokemon;


std::optional<uint64_t> parse_den_seed(const std::string& text){
    std::string digits;
    for (char c : text){
        if (c != ' '){
            digits += c;
        }
    }
    if (digits.size() > 2 && digits[0] == '0' && (digits[1] == 'x' || digits[1] == 'X')){
        digits = digits.substr(2);
    }
    if (digits.empty() || digits.size() > 16){
        return std::nullopt;
    }
    uint64_t seed = 0;
    for (char c : digits){
        uint64_t digit;
        if (c >= '0' && c <= '9'){
            digit = (uint64_t)(c - '0');
        }else if (c >= 'a' && c <= 'f'){
            digit = (uint64_t)(c - 'a' + 10);
        }else if (c >= 'A' && c <= 'F'){
            digit = (uint64_t)(c - 'A' + 10);
        }else{
            return std::nullopt;
        }
        seed = (seed << 4) | digit;
    }
    return seed;
}
std::string den_seed_to_string(uint64_t seed){
    return "0x" + tostr_hex_padded(16, seed);
}


namespace{

//  Seeds that one thread checks in a second. Measured in a busy cloud container (December 2026): 22 to
//  47 million, and a whole search of 2^34.8 seeds took 35 million per second of CPU. Only for the
//  estimate that the program shows.
const double CHECKS_PER_SECOND_PER_THREAD = 30000000;
//  A search of more than about 2^this seeds is not started: it takes days.
const double MAX_CANDIDATES_LOG2 = 41;
//  With less than this many bits from all days, more than one seed is expected to fit (about
//  2^(64 - bits) wrong ones), and the search would be for nothing.
const double MIN_TOTAL_BITS = 62;

const EnumDropdownDatabase<DenGuaranteedIVs>& DenGuaranteedIVs_Database(){
    static const EnumDropdownDatabase<DenGuaranteedIVs> database({
        {DenGuaranteedIVs::ONE,     "1", "1 (1 or 2 stars)"},
        {DenGuaranteedIVs::TWO,     "2", "2 (3 stars)"},
        {DenGuaranteedIVs::THREE,   "3", "3 (4 stars)"},
        {DenGuaranteedIVs::FOUR,    "4", "4 (5 stars)"},
    });
    return database;
}
const EnumDropdownDatabase<DenAbilityChoice>& DenAbilityChoice_Database(){
    static const EnumDropdownDatabase<DenAbilityChoice> database({
        {DenAbilityChoice::NOT_SURE,    "not-sure", "Not sure"},
        {DenAbilityChoice::TWO,         "two",      "First or second"},
        {DenAbilityChoice::THREE,       "three",    "Can be the hidden ability"},
        {DenAbilityChoice::FIXED,       "fixed",    "Always the same"},
    });
    return database;
}
const EnumDropdownDatabase<DenGenderChoice>& DenGenderChoice_Database(){
    static const EnumDropdownDatabase<DenGenderChoice> database({
        {DenGenderChoice::NOT_SURE,     "not-sure",     "Not sure"},
        {DenGenderChoice::TWO,          "two",          "Male or female"},
        {DenGenderChoice::ONE_OR_NONE,  "one-or-none",  "Only one, or none"},
    });
    return database;
}

uint8_t guaranteed_count(DenGuaranteedIVs value){
    switch (value){
    case DenGuaranteedIVs::ONE:     return 1;
    case DenGuaranteedIVs::TWO:     return 2;
    case DenGuaranteedIVs::THREE:   return 3;
    case DenGuaranteedIVs::FOUR:    return 4;
    }
    return 1;
}
std::vector<DenAbilityDraw> abilities_of(DenAbilityChoice choice){
    switch (choice){
    case DenAbilityChoice::NOT_SURE:
        return {DenAbilityDraw::NONE, DenAbilityDraw::TWO, DenAbilityDraw::THREE};
    case DenAbilityChoice::TWO:
        return {DenAbilityDraw::TWO};
    case DenAbilityChoice::THREE:
        return {DenAbilityDraw::THREE};
    case DenAbilityChoice::FIXED:
        return {DenAbilityDraw::NONE};
    }
    return {DenAbilityDraw::NONE, DenAbilityDraw::TWO, DenAbilityDraw::THREE};
}
std::vector<DenGenderDraw> genders_of(DenGenderChoice choice){
    switch (choice){
    case DenGenderChoice::NOT_SURE:
        return {DenGenderDraw::NONE, DenGenderDraw::RANDOM};
    case DenGenderChoice::TWO:
        return {DenGenderDraw::RANDOM};
    case DenGenderChoice::ONE_OR_NONE:
        return {DenGenderDraw::NONE};
    }
    return {DenGenderDraw::NONE, DenGenderDraw::RANDOM};
}
uint32_t natures_of(NatureCheckerFilter filter){
    uint32_t ret = 0;
    for (uint8_t c = 0; c < 25; c++){
        if (NatureChecker_filter_match(filter, nature_from_index(c))){
            ret |= 1u << c;
        }
    }
    return ret;
}
std::string nature_name(uint8_t nature){
    return NATURE_CHECKER_VALUE_STRINGS().get_string(nature_from_index(nature));
}
std::string shiny_name(DenShinyType shiny){
    switch (shiny){
    case DenShinyType::NONE:    return "not shiny";
    case DenShinyType::STAR:    return "star shiny";
    case DenShinyType::SQUARE:  return "square shiny";
    }
    return "?";
}
std::string duration_text(double seconds){
    if (seconds < 90){
        return std::to_string((uint64_t)std::ceil(seconds)) + " seconds";
    }
    if (seconds < 90 * 60){
        return std::to_string((uint64_t)std::ceil(seconds / 60)) + " minutes";
    }
    if (seconds < 48 * 3600){
        return QString::number(seconds / 3600, 'f', 1).toStdString() + " hours";
    }
    return QString::number(seconds / 86400, 'f', 0).toStdString() + " days";
}

}



DenRaidRow::DenRaidRow(EditableTableOption& parent_table)
    : EditableTableRow(parent_table)
    , guaranteed(DenGuaranteedIVs_Database(), LockMode::LOCK_WHILE_RUNNING, DenGuaranteedIVs::ONE)
    , ivs(false, LockMode::LOCK_WHILE_RUNNING, "", "31/4/20/31/6/29")
    , nature(NatureCheckerFilter_Database(), LockMode::LOCK_WHILE_RUNNING, NatureCheckerFilter::Any)
    , ability(DenAbilityChoice_Database(), LockMode::LOCK_WHILE_RUNNING, DenAbilityChoice::NOT_SURE)
    , gender(DenGenderChoice_Database(), LockMode::LOCK_WHILE_RUNNING, DenGenderChoice::NOT_SURE)
{
    PA_ADD_OPTION(guaranteed);
    PA_ADD_OPTION(ivs);
    PA_ADD_OPTION(nature);
    PA_ADD_OPTION(ability);
    PA_ADD_OPTION(gender);
}
std::unique_ptr<EditableTableRow> DenRaidRow::clone() const{
    std::unique_ptr<DenRaidRow> ret(new DenRaidRow(parent()));
    ret->guaranteed.set(guaranteed);
    ret->ivs.set(ivs);
    ret->nature.set(nature);
    ret->ability.set(ability);
    ret->gender.set(gender);
    return ret;
}
std::optional<DenDay> DenRaidRow::to_day(std::string& error) const{
    const std::optional<std::array<std::optional<ObservedShiny::Range>, 6>> parsed = parse_ivs(ivs);
    if (!parsed.has_value()){
        error = "the IVs must be 6 numbers like 31/4/20/31/6/29 (a range like 20-22, or x for one you do not know)";
        return std::nullopt;
    }
    DenDay day;
    day.perfect_ivs = guaranteed_count(guaranteed);
    size_t can_be_31 = 0;
    for (size_t c = 0; c < 6; c++){
        day.ivs[c] = parsed.value()[c].value_or(ObservedShiny::Range{0, 31});
        if (day.ivs[c].max >= 31){
            can_be_31++;
        }
    }
    if (can_be_31 < day.perfect_ivs){
        error = "a raid with " + std::to_string(day.perfect_ivs) + " guaranteed IVs has at least that many IVs of 31";
        return std::nullopt;
    }
    day.natures = natures_of(nature);
    day.abilities = abilities_of(ability);
    day.genders = genders_of(gender);
    return day;
}

DenRaidTable::DenRaidTable()
    : EditableTableOption_t<DenRaidRow>(
        "<b>Raids, one row per day, in a row:</b><br>"
        "IVs as HP/Atk/Def/SpA/SpD/Spe, like 31/4/20/31/6/29. A range like 20-22, or x for one you do not know, "
        "is allowed but makes the search slower or not possible. Ability and gender: of the species of that raid. "
        "\"Not sure\" is always right, but slower. For a Toxtricity leave the nature on \"Any\": the game may choose it in "
        "another way.",
        LockMode::LOCK_WHILE_RUNNING
    )
{
    std::vector<std::unique_ptr<EditableTableRow>> rows;
    for (size_t c = 0; c < 3; c++){
        rows.emplace_back(new DenRaidRow(*this));
    }
    set_default(std::move(rows));
    restore_defaults();
}
std::vector<std::string> DenRaidTable::make_header() const{
    return {
        "Guaranteed IVs",
        "IVs",
        "Nature",
        "Ability",
        "Gender",
    };
}



DenSeedFinder_Descriptor::DenSeedFinder_Descriptor()
    : ComputerProgramDescriptor(
        "PokemonSwSh:DenSeedFinder",
        STRING_POKEMON + " SwSh", "Den Seed Finder",
        "",
        "Find the seed of a den from its raids of two or three days in a row, and list the days on which it has a "
        "shiny raid. No controller needed.",
        PanelQualityStanding::EXPERIMENTAL
    )
{}


DenSeedFinder::DenSeedFinder()
    : TEXT(
        "<b>Experimental:</b> checked against raids made by the program's own calculation, not yet against a real "
        "den. How the game draws the ability and the gender is not sure.<br>"
        "<b>What it does:</b> every den has a seed that moves one step on each day that the date goes forward. From "
        "the raids of two or three days in a row it finds that seed, and then lists the days on which the den has a "
        "shiny raid.<br>"
        "<b>What you need, for each day:</b> save in front of the den that has a raid. Catch the raid "
        + STRING_POKEMON + ", raise it to level 100 with Exp. Candies, and write down its nature and its exact IVs "
        "(from its stats, with an IV calculator: the judge alone, or a low level, is not enough). Then close the "
        "game without saving: the den keeps its raid, and you keep your candies. Move the date one day forward, "
        "and save again in front of the den.<br>"
        "<b>How long:</b> with a raid of 1 guaranteed IV (1 or 2 stars) a few minutes on every core of this "
        "computer, with 2 (3 stars) about 13 times as long. Raids with more guaranteed IVs are only used to check."
    )
    , MODE(
        "<b>Mode:</b>",
        {
            {Mode::FIND,    "find",     "Find the seed from the raids below"},
            {Mode::KNOWN,   "known",    "I know the seed"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Mode::FIND
    )
    , SEED(
        false,
        "<b>Seed of the Den:</b><br>On the last day in the table: the day you saved on. The program fills this in "
        "when it finds the seed.",
        LockMode::LOCK_WHILE_RUNNING,
        "", "0x0123456789abcdef"
    )
    , SHINY_HEADER(
        "<font size=4><b>Shiny Raids</b></font><br>"
        "The program does not know which " + STRING_POKEMON + " and how many stars the den has on a day: check "
        "that on the day itself. The IVs and the nature below are for the raid you choose here."
    )
    , DAYS_AHEAD(
        "<b>Days to Look Ahead:</b><br>On average one day in 4,096 has a shiny raid.",
        LockMode::LOCK_WHILE_RUNNING,
        100000, 1, 10000000
    )
    , MAX_RESULTS(
        "<b>Max Results:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        20, 1, 1000
    )
    , SHINY(
        "<b>Shiny:</b><br>\"Not needed\" lists every raid with the IVs and nature below, like a Ditto with six IVs "
        "of 31: with 4 guaranteed IVs (5 stars) one day in 1,024.",
        {
            {ShinyFilter::ANY,          "any",          "Star or square"},
            {ShinyFilter::SQUARE,       "square",       "Square only"},
            {ShinyFilter::STAR,         "star",         "Star only"},
            {ShinyFilter::NOT_NEEDED,   "not-needed",   "Not needed"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        ShinyFilter::ANY
    )
    , SHINY_GUARANTEED(
        "<b>Guaranteed IVs of That Raid:</b>",
        DenGuaranteedIVs_Database(),
        LockMode::LOCK_WHILE_RUNNING,
        DenGuaranteedIVs::FOUR
    )
    , SHINY_ABILITY(
        "<b>Ability of That Raid:</b><br>Changes the nature, not the IVs.",
        DenAbilityChoice_Database(),
        LockMode::LOCK_WHILE_RUNNING,
        DenAbilityChoice::NOT_SURE
    )
    , SHINY_GENDER(
        "<b>Gender of That Raid:</b><br>Changes the nature, not the IVs.",
        DenGenderChoice_Database(),
        LockMode::LOCK_WHILE_RUNNING,
        DenGenderChoice::NOT_SURE
    )
    , SHINY_IVS(
        false,
        "<b>IVs of That Raid:</b><br>Only list a raid with these IVs, like 31/x/31/31/31/31 or 31/0-5/31/31/31/31. "
        "Empty: any IVs.",
        LockMode::LOCK_WHILE_RUNNING,
        "", "31/x/31/31/31/31"
    )
    , SHINY_NATURE(
        "<b>Nature of That Raid:</b>",
        NatureCheckerFilter_Database(),
        LockMode::LOCK_WHILE_RUNNING,
        NatureCheckerFilter::Any
    )
{
    PA_ADD_OPTION(TEXT);
    PA_ADD_OPTION(MODE);
    PA_ADD_OPTION(RAIDS);
    PA_ADD_OPTION(SEED);
    PA_ADD_OPTION(SHINY_HEADER);
    PA_ADD_OPTION(DAYS_AHEAD);
    PA_ADD_OPTION(MAX_RESULTS);
    PA_ADD_OPTION(SHINY);
    PA_ADD_OPTION(SHINY_GUARANTEED);
    PA_ADD_OPTION(SHINY_ABILITY);
    PA_ADD_OPTION(SHINY_GENDER);
    PA_ADD_OPTION(SHINY_IVS);
    PA_ADD_OPTION(SHINY_NATURE);
}


void DenSeedFinder::program(ProgramEnvironment& env, CancellableScope& scope){
    env.log(PROGRAM_NAME + " build " + PROGRAM_BUILD + " (Sword and Shield: Den Seed Finder, experimental)", COLOR_BLUE);

    uint64_t seed;
    if ((Mode)MODE == Mode::KNOWN){
        const std::optional<uint64_t> parsed = parse_den_seed(SEED);
        if (!parsed.has_value()){
            throw UserSetupError(env.logger(), "The seed must be up to 16 hex digits, like 0x0123456789abcdef.");
        }
        seed = parsed.value();
    }else{
        seed = find_seed(env, scope);
    }
    list_shinies(env, seed);
}


uint64_t DenSeedFinder::find_seed(ProgramEnvironment& env, CancellableScope& scope){
    std::vector<DenDay> days;
    {
        const std::vector<std::unique_ptr<DenRaidRow>> rows = RAIDS.copy_snapshot();
        for (size_t c = 0; c < rows.size(); c++){
            std::string error;
            std::optional<DenDay> day = rows[c]->to_day(error);
            if (!day.has_value()){
                throw UserSetupError(env.logger(), "Row " + std::to_string(c + 1) + ": " + error + ".");
            }
            days.emplace_back(std::move(day.value()));
        }
    }
    if (days.empty()){
        throw UserSetupError(env.logger(), "Type the raids of two or three days in a row in the table first.");
    }

    const DenSearchPlan plan = plan_den_search(days);
    const size_t threads = std::max<size_t>(1, GlobalThreadPools::computation_normal().max_threads());
    const double seconds = std::exp2(plan.candidates_log2) / (CHECKS_PER_SECOND_PER_THREAD * (double)threads);
    env.log(
        std::to_string(days.size()) + (days.size() == 1 ? " day" : " days") + " say " +
        QString::number(plan.total_bits, 'f', 1).toStdString() + " bits (more than 64 are needed for one seed, below 68 "
        "a second one can fit too). The equations of day " + std::to_string(plan.base_day + 1) + " leave about 2^" +
        QString::number(plan.candidates_log2, 'f', 1).toStdString() + " seeds to check: about " +
        duration_text(seconds) + " with " + std::to_string(threads) + " threads. They cover " +
        QString::number(plan.coverage * 100, 'f', 1).toStdString() + "% of the ways the game can have made the raid.",
        COLOR_BLUE
    );
    if (plan.total_bits < MIN_TOTAL_BITS){
        throw UserSetupError(
            env.logger(),
            "These raids say too little: many seeds would fit. Add the raid of another day (the day after the last "
            "one), or type exact IVs and the nature."
        );
    }
    if (plan.candidates_log2 > MAX_CANDIDATES_LOG2){
        throw UserSetupError(
            env.logger(),
            "This search would take about " + duration_text(seconds) + ". It needs a day with few guaranteed IVs "
            "(1 to 3 stars) and exact IVs and nature. Skip days until the den has such a raid, and type the raids "
            "from there."
        );
    }

    std::atomic<bool> stop(false);
    int last_tenth = 0;
    QElapsedTimer timer;
    timer.start();
    const DenSearchResult result = find_den_seeds(
        days,
        [&](const std::function<void(size_t)>& function, size_t count){
            GlobalThreadPools::computation_normal().run_in_parallel(
                [&](size_t index){
                    if (scope.cancelled()){
                        stop.store(true);
                    }
                    function(index);
                },
                0, count, 1
            );
        },
        [&](double part){
            if (scope.cancelled()){
                stop.store(true);
            }
            const int tenth = (int)(part * 10);
            if (tenth > last_tenth){
                last_tenth = tenth;
                env.log(
                    "About " + std::to_string(tenth * 10) + "% searched (" +
                    duration_text((double)timer.elapsed() / 1000) + ")..."
                );
            }
        },
        &stop
    );
    scope.throw_if_cancelled();
    const double elapsed = (double)timer.elapsed() / 1000;
    env.log(
        "Checked 2^" + QString::number(std::log2(std::max(result.checked, 1.0)), 'f', 1).toStdString() +
        " seeds in " + duration_text(elapsed) + "."
    );

    if (result.seeds.empty()){
        env.log(
            "No seed fits. Check the IVs, the natures and the guaranteed IVs, and that the rows are days in a row "
            "of the same den. The search covers " + QString::number(plan.coverage * 100, 'f', 1).toStdString() +
            "% of the ways the game can make a raid: a rare way can be missed.",
            COLOR_RED
        );
        throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, "No seed fits these raids.");
    }

    const int64_t last_day = (int64_t)days.size() - 1;
    if (result.seeds.size() > 1){
        env.log(std::to_string(result.seeds.size()) + " seeds fit (of the last day):", COLOR_ORANGE);
        for (size_t c = 0; c < result.seeds.size() && c < 20; c++){
            env.log(den_seed_to_string(den_seed_after(result.seeds[c], last_day)), COLOR_ORANGE);
        }
        throw UserSetupError(
            env.logger(),
            "More than one seed fits. Add the raid of the next day to tell them apart."
        );
    }

    const uint64_t seed = den_seed_after(result.seeds[0], last_day);
    env.log("Seed of the den on the last day in the table: " + den_seed_to_string(seed), COLOR_GREEN);
    for (size_t c = 0; c < days.size(); c++){
        const DenPokemon pokemon = generate_den_pokemon(
            den_seed_after(result.seeds[0], (int64_t)c), days[c].perfect_ivs,
            days[c].abilities.size() == 1 ? days[c].abilities[0] : DenAbilityDraw::TWO,
            days[c].genders.size() == 1 ? days[c].genders[0] : DenGenderDraw::RANDOM
        );
        env.log(
            "Row " + std::to_string(c + 1) + ": IVs " + den_ivs_to_string(pokemon.ivs) + ", " + shiny_name(pokemon.shiny) + "."
        );
    }
    SEED.set(den_seed_to_string(seed));
    return seed;
}


void DenSeedFinder::list_shinies(ProgramEnvironment& env, uint64_t seed){
    std::optional<std::array<std::optional<ObservedShiny::Range>, 6>> wanted_ivs;
    const std::string ivs_text = SHINY_IVS;
    if (ivs_text.find_first_not_of(' ') != std::string::npos){
        wanted_ivs = parse_ivs(ivs_text);
        if (!wanted_ivs.has_value()){
            throw UserSetupError(env.logger(), "IVs of That Raid: 6 numbers like 31/x/31/31/31/31, or empty.");
        }
    }
    const ShinyFilter shiny_filter = SHINY;
    const NatureCheckerFilter nature_filter = SHINY_NATURE;
    const uint8_t perfect = guaranteed_count(SHINY_GUARANTEED);
    const std::vector<DenAbilityDraw> abilities = abilities_of(SHINY_ABILITY);
    const std::vector<DenGenderDraw> genders = genders_of(SHINY_GENDER);

    //  The natures the raid of this seed can have.
    auto natures = [&](uint64_t day_seed){
        std::set<uint8_t> ret;
        for (DenAbilityDraw ability : abilities){
            for (DenGenderDraw gender : genders){
                ret.insert(generate_den_pokemon(day_seed, perfect, ability, gender).nature);
            }
        }
        return ret;
    };

    const std::vector<DenShinyDay> found = find_den_shinies(
        seed, DAYS_AHEAD, MAX_RESULTS, perfect, abilities[0], genders[0], shiny_filter != ShinyFilter::NOT_NEEDED,
        [&](const DenShinyDay& day){
            if (shiny_filter == ShinyFilter::SQUARE && day.shiny != DenShinyType::SQUARE){
                return false;
            }
            if (shiny_filter == ShinyFilter::STAR && day.shiny != DenShinyType::STAR){
                return false;
            }
            if (wanted_ivs.has_value()){
                for (size_t c = 0; c < 6; c++){
                    const std::optional<ObservedShiny::Range>& range = wanted_ivs.value()[c];
                    if (range.has_value() && (day.pokemon.ivs[c] < range->min || day.pokemon.ivs[c] > range->max)){
                        return false;
                    }
                }
            }
            if (nature_filter == NatureCheckerFilter::Any){
                return true;
            }
            for (uint8_t nature : natures(den_seed_after(seed, (int64_t)day.days))){
                if (NatureChecker_filter_match(nature_filter, nature_from_index(nature))){
                    return true;
                }
            }
            return false;
        }
    );

    if (found.empty()){
        env.log(
            std::string(shiny_filter == ShinyFilter::NOT_NEEDED ? "No raid" : "No shiny raid") +
            " with these filters in the next " + tostr_u_commas((int64_t)(uint32_t)DAYS_AHEAD) + " days.",
            COLOR_ORANGE
        );
        return;
    }
    env.log(
        std::string(shiny_filter == ShinyFilter::NOT_NEEDED ? "Raids" : "Shiny raids") +
        ", counted in days after the day of the seed (" + std::to_string(perfect) +
        " guaranteed IVs):",
        COLOR_GREEN
    );
    for (const DenShinyDay& day : found){
        std::string nature_text;
        for (uint8_t nature : natures(den_seed_after(seed, (int64_t)day.days))){
            if (!nature_text.empty()){
                nature_text += " or ";
            }
            nature_text += nature_name(nature);
        }
        env.log(
            "+" + tostr_u_commas((int64_t)day.days) + " days: " + shiny_name(day.shiny) + ", IVs " +
            den_ivs_to_string(day.pokemon.ivs) + ", " + nature_text + ".",
            COLOR_GREEN
        );
    }
    env.log(
        "To get there, move the date that many days forward. The raid RNG guide of Smogon lets a Day Skipper do "
        "all but the last 3 days (10 fewer to be safe) and does the last days one at a time, checking the den. "
        "Save before the raid of that day. Which " + STRING_POKEMON + " and how many stars the den has is random: "
        "saved 3 days before, Den Roller with 3 skips resets until the one you want is in the den (Billo's raid "
        "guide). The IVs above are for the number of guaranteed IVs you chose."
    );
}



}
}
}

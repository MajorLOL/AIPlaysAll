/*  AIPlaysAll Legends: Arceus: Spawn Search and PermuteMMO Files
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <QElapsedTimer>
#include <QSaveFile>
#include <QString>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Globals.h"
#include "ComputerPrograms/ComputerProgram.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Pokemon/Resources/Pokemon_PokemonNames.h"
#include "Pokemon/Resources/Pokemon_PokemonSlugs.h"
#include "AIPlaysAll_SysBot.h"
#include "AIPlaysAll_LASeedCrack.h"
#include "AIPlaysAll_LASpawnSearch.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace LegendsArceus{



bool rules_of(SpotKind kind, const std::string& table, size_t total, SpawnRules& rules){
    std::string text = table;
    if (QString::fromStdString(text).trimmed().isEmpty()){
        switch (kind){
        case SpotKind::OUTBREAK:            text = "100 1a"; break;
        //  The species and its alpha, then what it evolves into.
        case SpotKind::MASSIVE_OUTBREAK:    text = "100 1a 10 1a"; break;
        case SpotKind::SINGLE:              text = "1"; break;
        }
    }
    std::vector<SpawnSlot> parsed;
    if (!parse_slots(text, parsed)){
        return false;
    }
    rules.table = std::move(parsed);
    rules.at_once = kind == SpotKind::SINGLE ? 1 : 4;
    rules.total = kind == SpotKind::SINGLE ? 0 : total;
    return true;
}

std::string find_text(const SpawnFind& find){
    const SpawnedPokemon& pokemon = find.pokemon;
    std::string text = path_text(find.path);
    text += find.path.empty()
        ? " -> number " + std::to_string(find.index)
        : " -> number " + std::to_string(find.index) + " of the new ones";
    text += ": ";
    if (pokemon.shiny){
        text += "SHINY, " + std::to_string(pokemon.rolls) + (pokemon.rolls == 1 ? " roll, " : " rolls, ");
    }
    if (pokemon.alpha){
        text += "ALPHA, ";
    }
    text += "kind " + std::to_string(pokemon.slot + 1) + ", size " + std::to_string(pokemon.height) + " (" +
        size_class(pokemon.height) + "), weight " + std::to_string(pokemon.weight) + ", " +
        nature_name(pokemon.nature) + ", IVs";
    for (int iv : pokemon.ivs){
        text += " " + std::to_string(iv);
    }
    return text + ", seed 0x" + SysBot::hex(pokemon.seed, 16);
}

std::vector<OutputFile> permute_mmo_files(const OutbreakBlocks& blocks){
    const std::string outbreaks(blocks.outbreaks.begin(), blocks.outbreaks.end());
    const std::string massive(blocks.massive_outbreaks.begin(), blocks.massive_outbreaks.end());
    std::vector<OutputFile> files;
    files.push_back(OutputFile{"mo.bin", outbreaks});
    files.push_back(OutputFile{"mmo.bin", massive});
    files.push_back(OutputFile{"combo.bin", outbreaks + massive});
    for (size_t c = 0; c < blocks.spawners.size(); c++){
        const OutbreakSpawner& spawner = blocks.spawners[c];
        files.push_back(OutputFile{
            "spawners/" + std::to_string(c + 1) + "-" + spawner.area + "-" + std::to_string(spawner.species) + ".json",
            spawner_json(spawner)
        });
    }
    return files;
}


namespace{

const char* const ADDRESS_FIELD = "Address of sys-botbase";

std::string species_name(uint16_t species){
    try{
        const std::vector<std::string>& slugs = Pokemon::NATIONAL_DEX_SLUGS();
        if (species >= 1 && species <= slugs.size()){
            const Pokemon::PokemonNames* names = Pokemon::get_pokemon_name_nothrow(slugs[(size_t)species - 1]);
            if (names != nullptr && !names->display_name().empty()){
                return names->display_name();
            }
        }
    }catch (...){}     //  the list could not be read
    return "Pokedex #" + std::to_string(species);
}

std::string spawner_text(const OutbreakSpawner& spawner){
    return spawner.area + ": " + species_name(spawner.species) + (spawner.form == 0 ? "" : " (form " + std::to_string(spawner.form) + ")") +
        (spawner.massive ? ", massive mass outbreak, " : ", mass outbreak, ") + std::to_string(spawner.base_count) +
        (spawner.bonus_count == 0 ? "" : " + " + std::to_string(spawner.bonus_count)) + " Pokemon, at (" +
        std::to_string((int)spawner.x) + ", " + std::to_string((int)spawner.z) + "), group seed " +
        std::to_string(spawner.group_seed);
}


//  ---------------------------------------------------------------------
//  Spawn Search
//  ---------------------------------------------------------------------

class SpawnSearch_Descriptor : public ComputerProgramDescriptor{
public:
    SpawnSearch_Descriptor()
        : ComputerProgramDescriptor(
            "AIPlaysAll:LASpawnSearch",
            Pokemon::STRING_POKEMON + " LA", "Spawn Search",
            "",
            "Shows what comes next at an outbreak or a fixed spot, with filters for the size, shiny, alpha and the IVs. "
            "Needs the seed of the spot: from a modded Switch, or from two " + Pokemon::STRING_POKEMON + " of the spot with Seed "
            "from Two " + Pokemon::STRING_POKEMON + ". No controller needed.",
            PanelQualityStanding::EXPERIMENTAL
        )
    {}
    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override;
};

enum class SeedSource{
    BY_HAND,
    NEAREST_SPOT,
    OUTBREAKS,
    TWO_POKEMON,
};

class SpawnSearch : public ComputerProgramInstance{
public:
    SpawnSearch()
        : SETUP_TEXT(
            "<b>Experimental:</b> the arithmetic is checked against known examples; reading the memory has not been tried on "
            "a Switch yet.<br>"
            "<b>What it does:</b> everything that will appear at a spot follows from one number, its group seed. This goes "
            "through what comes next there and lists what fits your filters, for example the smallest or the largest size, "
            "or a shiny. Nothing in the game changes.<br>"
            "<b>The seed</b> is not shown in the game: it takes a modded Switch with "
            "<a href=\"https://github.com/PokemonAutomation/sys-botbase-cpp\">sys-botbase 3</a> and version 1.1.1 of the "
            "game, or two " + Pokemon::STRING_POKEMON + " of the spot with <i>Seed from Two " + Pokemon::STRING_POKEMON + "</i> "
            "(no modded Switch needed), or a seed from another tool.<br>"
            "<b>Reading a line:</b> \"remove 2, 1 -> number 1 of the new ones\" means: make two of the four leave at the same "
            "time (defeat, catch or scare them off) and let new ones appear, then one; the new one then is it. The last number "
            "is the fewest: with more it comes as well.<br>"
            "<b>Enamorus and other legendaries:</b> choose \"a fixed spot\", 0 shiny rolls, 3 IVs of 31, no genders, and turn "
            "\"Only shinies\" off. For 0 Attack and 0 Speed type x 0 x x x 0 as IVs. The game itself only shows effort levels: "
            "level 0 is any IV from 0 to 19. The size that is shown here is not right for a legendary whose size is always the "
            "same."
        )
        , SOURCE(
            "<b>Where the seed comes from:</b>",
            {
                {SeedSource::BY_HAND,       "hand",         "Typed in below"},
                {SeedSource::NEAREST_SPOT,  "nearest",      "Modded Switch: the spot nearest to you, in the region"},
                {SeedSource::OUTBREAKS,     "outbreaks",    "Modded Switch: all outbreaks, in Jubilife Village"},
                {SeedSource::TWO_POKEMON,   "two-pokemon",  "Seed from Two " + Pokemon::STRING_POKEMON + ": the last seed it found"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            SeedSource::BY_HAND
        )
        , SEED(
            false,
            "<b>Group seed:</b><br>With 0x in front it is hex, with only digits it is decimal, as in PermuteMMO.",
            LockMode::LOCK_WHILE_RUNNING,
            "", "16045686375800883966"
        )
        , ADDRESS(
            false,
            "<b>Address of sys-botbase:</b><br>The IP address of the modded Switch, with the port if it is not 6000. Empty: "
            "the address that the setup asks for.",
            LockMode::LOCK_WHILE_RUNNING,
            "", "192.168.1.90:6000"
        )
        , KIND(
            "<b>Kind of spot:</b><br>For the outbreaks of a modded Switch the program knows it itself.",
            {
                {SpotKind::OUTBREAK,            "outbreak",         "A mass outbreak: 4 at a time"},
                {SpotKind::MASSIVE_OUTBREAK,    "massive-outbreak", "The first wave of a massive mass outbreak: 4 at a time"},
                {SpotKind::SINGLE,              "single",           "A fixed spot: one at a time"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            SpotKind::OUTBREAK
        )
        , TOTAL(
            "<b>Pokémon in the outbreak:</b><br>10 to 15 in a mass outbreak, 8 to 10 in the first wave of a massive one.",
            LockMode::LOCK_WHILE_RUNNING,
            10, 4, 15
        )
        , TABLE(
            false,
            "<b>What can appear (optional):</b><br>The weight of each kind in the order of the game's table, with an a for an "
            "alpha: 100 1a is 100 to 1 for the alpha. Empty: the usual one for this kind of spot.",
            LockMode::LOCK_WHILE_RUNNING,
            "", "100 1a"
        )
        , MAX_ROLLS(
            "<b>Shiny rolls:</b><br>1, plus 1 for research level 10, 2 for a perfect Pokédex page, 3 for the Shiny Charm, 25 in "
            "a mass outbreak and 12 in a massive one. 0 when it can't be shiny, such as a legendary.",
            LockMode::LOCK_WHILE_RUNNING,
            26, 0, 32
        )
        , GUARANTEED_IVS(
            "<b>IVs that are always 31:</b><br>0 for most, 3 for a legendary. Alphas get theirs by themselves.",
            LockMode::LOCK_WHILE_RUNNING,
            0, 0, 6
        )
        , GENDERS(
            "<b>It can be male or female:</b><br>Turn this off for a species with one gender or none, such as Enamorus.",
            LockMode::LOCK_WHILE_RUNNING,
            true
        )
        , SHINY(
            "<b>Only shinies:</b>",
            LockMode::LOCK_WHILE_RUNNING,
            true
        )
        , ALPHA(
            "<b>Only alphas:</b>",
            LockMode::LOCK_WHILE_RUNNING,
            false
        )
        , MIN_SIZE(
            "<b>Smallest size:</b><br>From 0 (XXXS) to 255 (XXXL). An alpha is always 255.",
            LockMode::LOCK_WHILE_RUNNING,
            0, 0, 255
        )
        , MAX_SIZE(
            "<b>Largest size:</b>",
            LockMode::LOCK_WHILE_RUNNING,
            255, 0, 255
        )
        , IVS(
            false,
            "<b>IVs (optional):</b><br>HP, Atk, Def, SpA, SpD, Spe, each a number, a range such as 20-31, or x for any.",
            LockMode::LOCK_WHILE_RUNNING,
            "", "x 0 x x x 0-5"
        )
        , STEPS(
            "<b>How far ahead, at a fixed spot:</b><br>How many times it may appear again.",
            LockMode::LOCK_WHILE_RUNNING,
            1000, 0, 100000
        )
        , MAX_FINDS(
            "<b>Most lines to show:</b>",
            LockMode::LOCK_WHILE_RUNNING,
            20, 1, 1000
        )
    {
        PA_ADD_STATIC(SETUP_TEXT);
        PA_ADD_OPTION(SOURCE);
        PA_ADD_OPTION(SEED);
        PA_ADD_OPTION(ADDRESS);
        PA_ADD_OPTION(KIND);
        PA_ADD_OPTION(TOTAL);
        PA_ADD_OPTION(TABLE);
        PA_ADD_OPTION(MAX_ROLLS);
        PA_ADD_OPTION(GUARANTEED_IVS);
        PA_ADD_OPTION(GENDERS);
        PA_ADD_OPTION(SHINY);
        PA_ADD_OPTION(ALPHA);
        PA_ADD_OPTION(MIN_SIZE);
        PA_ADD_OPTION(MAX_SIZE);
        PA_ADD_OPTION(IVS);
        PA_ADD_OPTION(STEPS);
        PA_ADD_OPTION(MAX_FINDS);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        env.log(PROGRAM_NAME + " build " + PROGRAM_BUILD + " (Legends: Arceus: Spawn Search, experimental)", COLOR_BLUE);

        SpawnFilter filter;
        filter.shiny = SHINY;
        filter.alpha = ALPHA;
        filter.min_height = MIN_SIZE;
        filter.max_height = MAX_SIZE;
        if (filter.min_height > filter.max_height){
            throw UserSetupError(env.logger(), "The smallest size must not be larger than the largest size.");
        }
        if (!parse_iv_ranges(IVS, filter.ivs)){
            throw UserSetupError(env.logger(), "The IVs must be six: a number from 0 to 31, a range such as 20-31, or x for any.");
        }

        size_t finds = 0;
        switch ((SeedSource)SOURCE){
        case SeedSource::BY_HAND:{
            uint64_t seed = 0;
            if (!parse_seed(SEED, seed)){
                throw UserSetupError(env.logger(), "The group seed must be a number: hex with 0x in front, or decimal.");
            }
            finds = search(env, seed, KIND, TOTAL, filter);
            break;
        }
        case SeedSource::TWO_POKEMON:{
            uint64_t seed = 0;
            std::string error;
            if (!load_last_group_seed(last_group_seed_file(), seed, error)){
                throw UserSetupError(env.logger(), error + " Run Seed from Two Pokemon first.");
            }
            env.log("The last seed of Seed from Two Pokemon.", COLOR_BLUE);
            finds = search(env, seed, KIND, TOTAL, filter);
            break;
        }
        case SeedSource::NEAREST_SPOT:{
            const std::unique_ptr<GameMemory> memory = connect_to_game(env.logger(), scope, ADDRESS, ADDRESS_FIELD);
            env.log("Looking for the spots around you...");
            const std::vector<MemorySpot> spots = read_nearest_spots(*memory, 3, [&](double part){
                scope.throw_if_cancelled();
                env.log(std::to_string((int)(part * 100)) + "%...");
            });
            for (const MemorySpot& spot : spots){
                env.log(
                    "Spot " + std::to_string(spot.group) + " at (" + std::to_string((int)spot.x) + ", " + std::to_string((int)spot.z) +
                    "), " + QString::number(spot.distance, 'f', 1).toStdString() + " from you, group seed " + std::to_string(spot.group_seed)
                );
            }
            env.log("The nearest one is used. For another one, type its seed in.", COLOR_BLUE);
            finds = search(env, spots[0].group_seed, KIND, TOTAL, filter);
            break;
        }
        case SeedSource::OUTBREAKS:{
            const std::unique_ptr<GameMemory> memory = connect_to_game(env.logger(), scope, ADDRESS, ADDRESS_FIELD);
            const OutbreakBlocks blocks = read_outbreak_blocks(*memory);
            if (blocks.spawners.empty()){
                throw UserSetupError(env.logger(), "There are no outbreaks now.");
            }
            for (const OutbreakSpawner& spawner : blocks.spawners){
                scope.throw_if_cancelled();
                env.log(spawner_text(spawner) + (spawner.massive ? " (only its first wave here)" : ""), COLOR_BLUE);
                finds += search(
                    env, spawner.group_seed,
                    spawner.massive ? SpotKind::MASSIVE_OUTBREAK : SpotKind::OUTBREAK,
                    spawner.base_count, filter
                );
            }
            break;
        }
        }
        if (finds == 0){
            env.log("Nothing that is coming fits your filters.", COLOR_ORANGE);
        }
    }

private:
    size_t search(ProgramEnvironment& env, uint64_t seed, SpotKind kind, size_t total, const SpawnFilter& filter){
        SpawnRules rules;
        if (!rules_of(kind, TABLE, total, rules)){
            throw UserSetupError(env.logger(), "What can appear must be weights with spaces between, with an a for an alpha: 100 1a.");
        }
        rules.max_rolls = MAX_ROLLS;
        rules.guaranteed_ivs = GUARANTEED_IVS;
        rules.gender_roll = GENDERS;

        QElapsedTimer timer;
        timer.start();
        const SpawnSearchResult result = search_spawns(
            seed, rules, filter,
            kind == SpotKind::SINGLE ? (size_t)(uint32_t)STEPS : rules.total,
            (uint32_t)MAX_FINDS, 1000000
        );
        env.log(
            "Group seed " + std::to_string(seed) + " (0x" + SysBot::hex(seed, 16) + "): " + std::to_string(result.finds.size()) +
            " found, " + std::to_string(result.paths) + " paths in " + std::to_string(timer.elapsed()) + " ms." +
            (result.complete ? "" : " There is more: this stopped at the limit."),
            result.finds.empty() ? COLOR_ORANGE : COLOR_GREEN
        );
        for (const SpawnFind& find : result.finds){
            env.log("    " + find_text(find), COLOR_GREEN);
        }
        return result.finds.size();
    }

private:
    StaticTextOption SETUP_TEXT;
    EnumDropdownOption<SeedSource> SOURCE;
    StringOption SEED;
    StringOption ADDRESS;
    EnumDropdownOption<SpotKind> KIND;
    SimpleIntegerOption<uint8_t> TOTAL;
    StringOption TABLE;
    SimpleIntegerOption<uint8_t> MAX_ROLLS;
    SimpleIntegerOption<uint8_t> GUARANTEED_IVS;
    BooleanCheckBoxOption GENDERS;
    BooleanCheckBoxOption SHINY;
    BooleanCheckBoxOption ALPHA;
    SimpleIntegerOption<uint8_t> MIN_SIZE;
    SimpleIntegerOption<uint8_t> MAX_SIZE;
    StringOption IVS;
    SimpleIntegerOption<uint32_t> STEPS;
    SimpleIntegerOption<uint32_t> MAX_FINDS;
};

std::unique_ptr<ComputerProgramInstance> SpawnSearch_Descriptor::make_instance() const{
    return std::make_unique<SpawnSearch>();
}



//  ---------------------------------------------------------------------
//  PermuteMMO Files
//  ---------------------------------------------------------------------

class PermuteMMOFiles_Descriptor : public ComputerProgramDescriptor{
public:
    PermuteMMOFiles_Descriptor()
        : ComputerProgramDescriptor(
            "AIPlaysAll:LAPermuteMMOFiles",
            Pokemon::STRING_POKEMON + " LA", "PermuteMMO Files",
            "",
            "Writes the outbreaks of a modded Switch to the files that PermuteMMO reads. No controller needed.",
            PanelQualityStanding::EXPERIMENTAL
        )
    {}
    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override;
};

enum class FileSource{
    SWITCH,
    BY_HAND,
};

class PermuteMMOFiles : public ComputerProgramInstance{
public:
    PermuteMMOFiles()
        : SETUP_TEXT(
            "<b>Experimental:</b> reading the memory has not been tried on a Switch yet. What is read is checked first; when it "
            "can't be right, no file is written.<br>"
            "<b>What it does:</b> <a href=\"https://github.com/kwsch/PermuteMMO\">PermuteMMO</a> (a separate program) works out "
            "in which order to clear an outbreak to get a shiny or an alpha. This writes its input files: combo.bin with all "
            "outbreaks, mo.bin and mmo.bin with the same in two parts, and one .json file for each outbreak.<br>"
            "<b>A modded Switch</b> is needed, with "
            "<a href=\"https://github.com/PokemonAutomation/sys-botbase-cpp\">sys-botbase 3</a> and version 1.1.1 of the game. "
            "Stand in Jubilife Village, after you have seen the outbreaks on the map. Memory is only read.<br>"
            "<b>Then:</b> put combo.bin next to PermuteMMO and start it. For one outbreak only, put its .json file there and "
            "name it spawner.json. The files are in the folder PermuteMMO in the UserFiles folder of this program; the log "
            "shows where."
        )
        , SOURCE(
            "<b>Where the outbreaks come from:</b>",
            {
                {FileSource::SWITCH,    "switch",   "Read from a modded Switch (sys-botbase)"},
                {FileSource::BY_HAND,   "hand",     "One outbreak, typed in below"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            FileSource::SWITCH
        )
        , ADDRESS(
            false,
            "<b>Address of sys-botbase:</b><br>The IP address of the modded Switch, with the port if it is not 6000. Empty: "
            "the address that the setup asks for.",
            LockMode::LOCK_WHILE_RUNNING,
            "", "192.168.1.90:6000"
        )
        , SEED(
            false,
            "<b>Group seed:</b><br>With 0x in front it is hex, with only digits it is decimal, as in PermuteMMO.",
            LockMode::LOCK_WHILE_RUNNING,
            "", "16045686375800883966"
        )
        , SPECIES(
            "<b>National Pokédex number:</b>",
            LockMode::LOCK_WHILE_RUNNING,
            1, 1, 905
        )
        , BASE_COUNT(
            "<b>Pokémon in the first wave:</b>",
            LockMode::LOCK_WHILE_RUNNING,
            10, 1, 20
        )
        , BASE_TABLE(
            false,
            "<b>Table of the first wave, hex:</b><br>Only for a massive mass outbreak. Empty for a mass outbreak. The wiki of "
            "PermuteMMO links to the list.",
            LockMode::LOCK_WHILE_RUNNING,
            "", "0xD50704A9B3BC059C"
        )
        , BONUS_COUNT(
            "<b>Pokémon in the second wave:</b><br>0 when there is none.",
            LockMode::LOCK_WHILE_RUNNING,
            0, 0, 20
        )
        , BONUS_TABLE(
            false,
            "<b>Table of the second wave, hex:</b>",
            LockMode::LOCK_WHILE_RUNNING,
            "", "0x4D93B808270B420B"
        )
    {
        PA_ADD_STATIC(SETUP_TEXT);
        PA_ADD_OPTION(SOURCE);
        PA_ADD_OPTION(ADDRESS);
        PA_ADD_OPTION(SEED);
        PA_ADD_OPTION(SPECIES);
        PA_ADD_OPTION(BASE_COUNT);
        PA_ADD_OPTION(BASE_TABLE);
        PA_ADD_OPTION(BONUS_COUNT);
        PA_ADD_OPTION(BONUS_TABLE);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        env.log(PROGRAM_NAME + " build " + PROGRAM_BUILD + " (Legends: Arceus: PermuteMMO Files, experimental)", COLOR_BLUE);

        std::vector<OutputFile> files;
        if ((FileSource)SOURCE == FileSource::SWITCH){
            const std::unique_ptr<GameMemory> memory = connect_to_game(env.logger(), scope, ADDRESS, ADDRESS_FIELD);
            const OutbreakBlocks blocks = read_outbreak_blocks(*memory);
            if (blocks.spawners.empty()){
                throw UserSetupError(
                    env.logger(),
                    "There are no outbreaks now. Return to Jubilife Village from a region and look at the map again."
                );
            }
            for (const OutbreakSpawner& spawner : blocks.spawners){
                env.log(spawner_text(spawner), COLOR_BLUE);
            }
            files = permute_mmo_files(blocks);
        }else{
            OutbreakSpawner spawner;
            if (!parse_seed(SEED, spawner.group_seed)){
                throw UserSetupError(env.logger(), "The group seed must be a number: hex with 0x in front, or decimal.");
            }
            spawner.species = SPECIES;
            spawner.base_count = BASE_COUNT;
            spawner.bonus_count = BONUS_COUNT;
            spawner.base_table = table(env, BASE_TABLE);
            spawner.bonus_table = table(env, BONUS_TABLE);
            if (spawner.bonus_table != 0 && spawner.base_table == 0){
                throw UserSetupError(env.logger(), "The second wave has a table, so the first wave needs one too.");
            }
            env.log(species_name(spawner.species) + ", group seed " + std::to_string(spawner.group_seed), COLOR_BLUE);
            files.push_back(OutputFile{"spawner.json", spawner_json(spawner)});
        }

        const std::string folder = USER_FILE_PATH() + "PermuteMMO/";
        Filesystem::create_directories(Filesystem::Path(folder + "spawners"));
        for (const OutputFile& item : files){
            QSaveFile file(QString::fromStdString(folder + item.name));
            if (
                !file.open(QIODevice::WriteOnly) ||
                file.write(item.bytes.data(), (qint64)item.bytes.size()) != (qint64)item.bytes.size() ||
                !file.commit()
            ){
                throw OperationFailedException(
                    ErrorReportMode::NO_ERROR_REPORT,
                    "Could not write " + folder + item.name + ": " + file.errorString().toStdString()
                );
            }
            env.log("Saved: " + folder + item.name, COLOR_GREEN);
        }
    }

private:
    static uint64_t table(ProgramEnvironment& env, const std::string& text){
        const QString word = QString::fromStdString(text).trimmed();
        if (word.isEmpty()){
            return 0;
        }
        uint64_t value = 0;
        if (!parse_seed((word.startsWith("0x", Qt::CaseInsensitive) ? "" : "0x") + word.toStdString(), value)){
            throw UserSetupError(env.logger(), "A table must be up to 16 hex digits, like 0xD50704A9B3BC059C.");
        }
        return value;
    }

private:
    StaticTextOption SETUP_TEXT;
    EnumDropdownOption<FileSource> SOURCE;
    StringOption ADDRESS;
    StringOption SEED;
    SimpleIntegerOption<uint16_t> SPECIES;
    SimpleIntegerOption<uint8_t> BASE_COUNT;
    StringOption BASE_TABLE;
    SimpleIntegerOption<uint8_t> BONUS_COUNT;
    StringOption BONUS_TABLE;
};

std::unique_ptr<ComputerProgramInstance> PermuteMMOFiles_Descriptor::make_instance() const{
    return std::make_unique<PermuteMMOFiles>();
}

}


std::unique_ptr<PanelDescriptor> make_SpawnSearch(){
    return std::make_unique<SpawnSearch_Descriptor>();
}
std::unique_ptr<PanelDescriptor> make_PermuteMMOFiles(){
    return std::make_unique<PermuteMMOFiles_Descriptor>();
}



}
}
}

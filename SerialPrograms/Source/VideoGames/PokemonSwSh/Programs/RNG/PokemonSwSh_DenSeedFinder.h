/*  Den Seed Finder
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: finds the seed of a den from the raids of a few days in a row (typed in by the
 *  player), and lists the days on which the den has a shiny raid. Only a calculation: no
 *  controller is used. See PokemonSwSh_DenRNG.h for how.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_DenSeedFinder_H
#define PokemonAutomation_PokemonSwSh_DenSeedFinder_H

#include <optional>
#include <string>
#include "Common/Cpp/Options/EditableTableOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "ComputerPrograms/ComputerProgram.h"
#include "Pokemon/Pokemon_NatureChecker.h"
#include "PokemonSwSh_DenRNG.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


//  "0x0123456789abcdef" or "0123456789ABCDEF": 1 to 16 hex digits.
std::optional<uint64_t> parse_den_seed(const std::string& text);
std::string den_seed_to_string(uint64_t seed);


enum class DenGuaranteedIVs{
    ONE,        //  1 and 2 stars
    TWO,        //  3 stars
    THREE,      //  4 stars
    FOUR,       //  5 stars
};
enum class DenAbilityChoice{
    NOT_SURE,
    TWO,
    THREE,
    FIXED,
};
enum class DenGenderChoice{
    NOT_SURE,
    TWO,
    ONE_OR_NONE,
};

class DenRaidRow : public EditableTableRow{
public:
    DenRaidRow(EditableTableOption& parent_table);
    virtual std::unique_ptr<EditableTableRow> clone() const override;

    //  What was seen, or the reason why it cannot be read.
    std::optional<DenDay> to_day(std::string& error) const;

public:
    EnumDropdownCell<DenGuaranteedIVs> guaranteed;
    StringCell ivs;
    EnumDropdownCell<NatureCheckerFilter> nature;
    EnumDropdownCell<DenAbilityChoice> ability;
    EnumDropdownCell<DenGenderChoice> gender;
};

class DenRaidTable : public EditableTableOption_t<DenRaidRow>{
public:
    DenRaidTable();
    virtual std::vector<std::string> make_header() const override;
};


class DenSeedFinder_Descriptor : public ComputerProgramDescriptor{
public:
    DenSeedFinder_Descriptor();
};

class DenSeedFinder : public ComputerProgramInstance{
public:
    using Descriptor = DenSeedFinder_Descriptor;
    DenSeedFinder();

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override;

private:
    uint64_t find_seed(ProgramEnvironment& env, CancellableScope& scope);
    void list_shinies(ProgramEnvironment& env, uint64_t seed);

private:
    enum class Mode{
        FIND,
        KNOWN,
    };
    enum class ShinyFilter{
        ANY,
        SQUARE,
        STAR,
        //  AIPlaysAll: for the IVs alone, like a Ditto with six IVs of 31.
        NOT_NEEDED,
    };

    StaticTextOption TEXT;
    EnumDropdownOption<Mode> MODE;
    DenRaidTable RAIDS;
    StringOption SEED;

    StaticTextOption SHINY_HEADER;
    SimpleIntegerOption<uint32_t> DAYS_AHEAD;
    SimpleIntegerOption<uint32_t> MAX_RESULTS;
    EnumDropdownOption<ShinyFilter> SHINY;
    EnumDropdownOption<DenGuaranteedIVs> SHINY_GUARANTEED;
    EnumDropdownOption<DenAbilityChoice> SHINY_ABILITY;
    EnumDropdownOption<DenGenderChoice> SHINY_GENDER;
    StringOption SHINY_IVS;
    EnumDropdownOption<NatureCheckerFilter> SHINY_NATURE;
};



}
}
}
#endif

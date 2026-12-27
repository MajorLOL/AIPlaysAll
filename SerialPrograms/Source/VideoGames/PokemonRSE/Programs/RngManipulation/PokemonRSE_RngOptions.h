/*  RSE RNG Options
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: what the RNG programs of Ruby, Sapphire and Emerald ask: the game, and the Pokemon that is wanted.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_RngOptions_H
#define PokemonAutomation_PokemonRSE_RngOptions_H

#include "Common/Cpp/Options/BatchOption.h"
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "PokemonRSE_RngCore.h"

namespace PokemonAutomation{
    class VideoStream;
namespace NintendoSwitch{
namespace PokemonRSE{


//  The game and where its generator starts.
class RngGameOption : public BatchOption, private ConfigOption::Listener{
public:
    ~RngGameOption();
    RngGameOption();

    RseGame game() const{ return GAME; }
    uint16_t seed() const;
    virtual std::string check_validity() const override;

    EnumDropdownOption<RseGame> GAME;

private:
    virtual void on_config_value_changed(void* object) override;

    StringOption SEED;
};


//  The Pokemon that is wanted.
class RngFilterOption : public BatchOption, private ConfigOption::Listener{
public:
    ~RngFilterOption();
    //  "with_advance": the player may also give the advance.
    explicit RngFilterOption(bool with_advance = true);

    virtual std::string check_validity() const override;

    bool shiny() const{ return SHINY; }
    uint16_t tid() const{ return TID; }
    uint16_t sid() const{ return SID; }
    //  0: the program looks for one itself.
    uint32_t advance() const{ return ADVANCE; }
    //  The last advance that fits in the longest wait.
    uint32_t max_advance() const;
    RngFilters filters() const;

private:
    virtual void on_config_value_changed(void* object) override;
    static bool parse_ivs(const std::string& text, Pokemon::AdvIVs& ivs);

    StaticTextOption m_title;
    BooleanCheckBoxOption SHINY;
    SimpleIntegerOption<uint16_t> TID;
    SimpleIntegerOption<uint16_t> SID;
    EnumDropdownOption<Pokemon::AdvNature> NATURE;
    EnumDropdownOption<Pokemon::AdvGender> GENDER;
    StringOption MIN_IVS;
    SimpleIntegerOption<uint32_t> MAX_MINUTES;
    SimpleIntegerOption<uint32_t> ADVANCE;
};


//  The languages whose names and natures the program can read.
const LanguageSet& rng_languages();

//  The target for a starter, a gift or a Pokemon that stands on the map: the one the player gave, or the first one from
//  "first_advance" on that fits. Throws if there is none, or if it comes before the game can be there.
//  For the next one after a target that never comes: "first_advance" right behind it.
RngTarget choose_method1_target(
    VideoStream& stream, const RngFilterOption& wanted, uint16_t seed, int16_t gender_threshold, uint32_t first_advance
);

//  The Pokemon as one line for the log and the messages: "Adamant, male, IVs 31/20/...".
std::string describe_pokemon(const Pokemon::AdvPokemonResult& pokemon, int16_t gender_threshold);



}
}
}
#endif

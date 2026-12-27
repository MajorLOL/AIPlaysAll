/*  RSE RNG Options
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <cctype>
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "PokemonRSE_RngOptions.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{

using namespace Pokemon;



RngGameOption::~RngGameOption(){
    GAME.remove_listener(*this);
}
RngGameOption::RngGameOption()
    : BatchOption(LockMode::LOCK_WHILE_RUNNING)
    , GAME(
        "<b>Game:</b>",
        {
            {RseGame::RUBY,     "ruby",     "Ruby"},
            {RseGame::SAPPHIRE, "sapphire", "Sapphire"},
            {RseGame::EMERALD,  "emerald",  "Emerald"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        RseGame::EMERALD
    )
    , SEED(
        false,
        "<b>Starting seed:</b><br>"
        "05A0 when the battery of the cartridge is dry (the game says so before the menu). "
        "With a working clock the seed changes every minute and this program cannot follow it. "
        "In an emulator with a clock that stands still, give the seed of that moment.",
        LockMode::LOCK_WHILE_RUNNING,
        "05A0", "05A0"
    )
{
    PA_ADD_OPTION(GAME);
    PA_ADD_OPTION(SEED);

    RngGameOption::on_config_value_changed(this);
    GAME.add_listener(*this);
}
void RngGameOption::on_config_value_changed(void*){
    SEED.set_visibility(GAME == RseGame::EMERALD ? ConfigOptionState::HIDDEN : ConfigOptionState::ENABLED);
}
std::string RngGameOption::check_validity() const{
    if (GAME != RseGame::EMERALD){
        const std::string text = SEED;
        if (text.empty() || text.size() > 4 || text.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos){
            return "The starting seed has to be one to four of the digits 0 to 9 and A to F.";
        }
    }
    return BatchOption::check_validity();
}
uint16_t RngGameOption::seed() const{
    if (GAME == RseGame::EMERALD){
        return EMERALD_SEED;
    }
    return static_cast<uint16_t>(std::stoul(static_cast<std::string>(SEED), nullptr, 16));
}



static EnumDropdownDatabase<AdvNature> nature_database(){
    EnumDropdownDatabase<AdvNature> ret;
    ret.add(AdvNature::Any, "any", "Any", true);
    for (int c = 0; c < static_cast<int>(AdvNature::Any); c++){
        const AdvNature nature = static_cast<AdvNature>(c);
        const std::string name = nature_to_string(nature);
        std::string slug = name;
        slug[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(slug[0])));
        ret.add(nature, slug, name, true);
    }
    return ret;
}

RngFilterOption::~RngFilterOption(){
    SHINY.remove_listener(*this);
}
RngFilterOption::RngFilterOption(bool with_advance)
    : BatchOption(LockMode::LOCK_WHILE_RUNNING)
    , m_title("<font size=4><b>The Pokémon you want</b></font>")
    , SHINY(
        "<b>Shiny:</b><br>Needs both of your IDs.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , TID(
        "<b>Trainer ID:</b><br>The number on your Trainer Card.",
        LockMode::LOCK_WHILE_RUNNING,
        0
    )
    , SID(
        "<b>Secret ID:</b><br>"
        "The game never shows this number. With a wrong one the program hits its target and it is not shiny.",
        LockMode::LOCK_WHILE_RUNNING,
        0
    )
    , NATURE(
        "<b>Nature:</b>",
        nature_database(),
        LockMode::LOCK_WHILE_RUNNING,
        AdvNature::Any
    )
    , GENDER(
        "<b>Gender:</b>",
        {
            {AdvGender::Any,    "any",      "Any"},
            {AdvGender::Male,   "male",     "Male"},
            {AdvGender::Female, "female",   "Female"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        AdvGender::Any
    )
    , MIN_IVS(
        false,
        "<b>Lowest IVs:</b><br>HP/Attack/Defense/Sp. Atk/Sp. Def/Speed, each 0 to 31.",
        LockMode::LOCK_WHILE_RUNNING,
        "0/0/0/0/0/0", "0/0/0/0/0/0"
    )
    , MAX_MINUTES(
        "<b>Longest wait (minutes):</b><br>"
        "How far the program looks for a target. It waits this long in every try.",
        LockMode::LOCK_WHILE_RUNNING,
        20, 1, 600
    )
    , ADVANCE(
        "<b>Target advance:</b><br>"
        "0: the program looks for the first one that fits. Or the number that another RNG tool gives.",
        LockMode::LOCK_WHILE_RUNNING,
        0
    )
{
    PA_ADD_STATIC(m_title);
    PA_ADD_OPTION(SHINY);
    PA_ADD_OPTION(TID);
    PA_ADD_OPTION(SID);
    PA_ADD_OPTION(NATURE);
    PA_ADD_OPTION(GENDER);
    PA_ADD_OPTION(MIN_IVS);
    PA_ADD_OPTION(MAX_MINUTES);
    if (with_advance){
        PA_ADD_OPTION(ADVANCE);
    }

    RngFilterOption::on_config_value_changed(this);
    SHINY.add_listener(*this);
}
void RngFilterOption::on_config_value_changed(void*){
    const ConfigOptionState state = SHINY ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN;
    TID.set_visibility(state);
    SID.set_visibility(state);
}

bool RngFilterOption::parse_ivs(const std::string& text, AdvIVs& ivs){
    uint8_t* const ORDER[] = {&ivs.hp, &ivs.attack, &ivs.defense, &ivs.spatk, &ivs.spdef, &ivs.speed};
    size_t index = 0;
    int number = -1;
    for (size_t c = 0; c <= text.size(); c++){
        const char x = c < text.size() ? text[c] : '/';
        if (x >= '0' && x <= '9'){
            number = (number < 0 ? 0 : number * 10) + (x - '0');
            if (number > 31){
                return false;
            }
        }else if (x == '/'){
            if (number < 0 || index >= 6){
                return false;
            }
            *ORDER[index++] = static_cast<uint8_t>(number);
            number = -1;
        }else if (x != ' '){
            return false;
        }
    }
    return index == 6;
}
std::string RngFilterOption::check_validity() const{
    AdvIVs ivs;
    if (!parse_ivs(MIN_IVS, ivs)){
        return "\"Lowest IVs\" has to be six numbers from 0 to 31 with a / in between.";
    }
    if (SHINY && TID == 0 && SID == 0){
        return "Give your Trainer ID and Secret ID, or turn \"Shiny\" off.";
    }
    return BatchOption::check_validity();
}
uint32_t RngFilterOption::max_advance() const{
    return static_cast<uint32_t>(MAX_MINUTES * 60 * PICTURES_PER_SECOND);
}
RngFilters RngFilterOption::filters() const{
    RngFilters ret;
    ret.shiny = SHINY;
    ret.tid = TID;
    ret.sid = SID;
    if (NATURE != AdvNature::Any){
        ret.natures = {NATURE};
    }
    ret.gender = GENDER;
    parse_ivs(MIN_IVS, ret.min_ivs);
    return ret;
}


const LanguageSet& rng_languages(){
    static const LanguageSet LANGUAGES{
        Language::English,
        Language::Spanish,
        Language::French,
        Language::German,
        Language::Italian,
    };
    return LANGUAGES;
}

RngTarget choose_method1_target(
    VideoStream& stream, const RngFilterOption& wanted, uint16_t seed, int16_t gender_threshold, uint32_t first_advance
){
    RngTarget ret;
    if (wanted.advance() > 0){
        if (wanted.advance() < first_advance){
            throw UserSetupError(
                stream.logger(),
                "The target advance comes too early: the game needs " + std::to_string(first_advance) + " to get there."
            );
        }
        ret.advance = wanted.advance();
        ret.pokemon = method1_pokemon(rng_state(seed, ret.advance));
    }else{
        const std::vector<RngTarget> found = search_method1(
            seed, wanted.filters(), gender_threshold, first_advance, wanted.max_advance(), 1
        );
        if (found.empty()){
            throw UserSetupError(
                stream.logger(),
                "No Pokemon like that comes within the longest wait. Ask for less, or raise \"Longest wait\"."
            );
        }
        ret = found[0];
    }
    stream.log(
        "Target: advance " + std::to_string(ret.advance) + ", " + describe_pokemon(ret.pokemon, gender_threshold) + ".",
        COLOR_BLUE
    );
    return ret;
}

std::string describe_pokemon(const AdvPokemonResult& pokemon, int16_t gender_threshold){
    std::string ret = nature_to_string(pokemon.nature);
    const AdvGender gender = gender_from_gender_value(pokemon.gender, gender_threshold);
    if (gender != AdvGender::Any){
        ret += ", " + gender_to_string(gender);
    }
    const AdvIVs& ivs = pokemon.ivs;
    ret += ", IVs " + std::to_string(ivs.hp) + "/" + std::to_string(ivs.attack) + "/" + std::to_string(ivs.defense)
        + "/" + std::to_string(ivs.spatk) + "/" + std::to_string(ivs.spdef) + "/" + std::to_string(ivs.speed);
    return ret;
}



}
}
}

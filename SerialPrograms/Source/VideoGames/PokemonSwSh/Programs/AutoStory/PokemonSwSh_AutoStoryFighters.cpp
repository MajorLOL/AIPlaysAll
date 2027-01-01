/*  PokemonSwSh AutoStory: who fights, and what their moves are worth
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "AIPlaysAll/Showdown/Showdown_Dex.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "VideoGames/PokemonSwSh/PkmnLib/PokemonSwSh_PkmnLib_Battle.h"
#include "VideoGames/PokemonSwSh/Resources/PokemonSwSh_MaxLairDatabase.h"
#include "PokemonSwSh_AutoStoryFighters.h"
#include "PokemonSwSh_AutoStoryImage.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace StoryImage;


//
//  The screen
//

namespace{

constexpr Box OWN_NAME{12, 930, 290, 46};
constexpr Box FOE_NAME{1459, 43, 288, 47};
//  On the first row of the list of the Pokemon. The next ones are this much lower.
constexpr Box PARTY_NAME{214, 183, 290, 42};
constexpr int PARTY_ROW_HEIGHT = 144;

//  Without a level behind it, and the same in every form of the species.
std::string read_name(Logger& logger, Language language, const ImageViewRGB32& frame, const Box& box){
    //  Without the files for this language there is no name, and the battle goes on without it.
    if (language == Language::None || !OCR::ocr_language_available(language)){
        return "";
    }
    //  Black on white, or white on black where the cursor is. In a small frame the thin
    //  black letters are only gray.
    static const std::vector<OCR::TextColorRange> TEXT{
        {0xff000000, 0xff606060},
        {0xff000000, 0xff909090},
        {0xff000000, 0xffc0c0c0},
        {0xff909090, 0xffffffff},
    };
    const OCR::StringMatchResult read = Pokemon::PokemonNameReader::instance().read_substring(
        logger, language, part(frame, box), TEXT
    );
    return read.results.empty() ? std::string() : read.results.begin()->second.token;
}

//  A ball is red above and white below. Where there is nobody is a white dot.
bool is_healthy_ball(const ImageViewRGB32& frame, int x, int y){
    const FloatPixel upper = stats(frame, {x - 5, y - 8, 10, 6}).average;
    const FloatPixel lower = stats(frame, {x - 5, y + 3, 10, 4}).average;
    return upper.r > upper.g + 35 && upper.r > upper.b + 25 && all_at_least(lower, 140) &&
        lower.g > upper.g + 60 && lower.b > upper.b + 60;
}

}   //  namespace

std::optional<size_t> read_story_fighters_left(const ImageViewRGB32& frame, bool own){
    constexpr int DISTANCE = 24;
    size_t healthy = 0;
    for (size_t c = 0; c < BATTLE_PARTY; c++){
        healthy += is_healthy_ball(frame, (own ? 14 : 1786) + DISTANCE * (int)c, own ? 1060 : 14);
    }
    //  Somebody of each side stands on the field, so none at all is no row of balls.
    return healthy > 0 ? std::optional<size_t>(healthy) : std::nullopt;
}

StoryFighters read_story_fighters(Logger& logger, Language language, const ImageViewRGB32& frame){
    return StoryFighters{
        .own = read_name(logger, language, frame, OWN_NAME),
        .foe = read_name(logger, language, frame, FOE_NAME),
        .own_left = read_story_fighters_left(frame, true),
        .foe_left = read_story_fighters_left(frame, false),
        .double_battle = shows_double_battle(frame),
    };
}

std::string read_story_party_name(Logger& logger, Language language, const ImageViewRGB32& frame, size_t row){
    Box box = PARTY_NAME;
    box.y += PARTY_ROW_HEIGHT * (int)row;
    return read_name(logger, language, frame, box);
}


//
//  The moves
//

namespace{

using papkmnlib::damage_multiplier;
using papkmnlib::damage_score;

//  Those of the Max Lair that evolve by a level, which they get in the story. They
//  keep their moves.
struct Evolution{
    const char* rental;
    const char* name;
};
constexpr Evolution EVOLUTIONS[]{
    {"ivysaur", "venusaur"},
    {"charmeleon", "charizard"},
    {"wartortle", "blastoise"},
    {"chansey", "blissey"},
    {"mr-mime-galar", "mr-rime"},
    {"dragonair", "dragonite"},
    {"munchlax", "snorlax"},
    {"grovyle", "sceptile"},
    {"combusken", "blaziken"},
    {"marshtomp", "swampert"},
    {"linoone-galar", "obstagoon"},
    {"lairon", "aggron"},
    {"wailmer", "wailord"},
    {"sealeo", "walrein"},
    {"metang", "metagross"},
    {"palpitoad", "seismitoad"},
    {"vanillish", "vanilluxe"},
    {"klang", "klinklang"},
    {"fraxure", "haxorus"},
    {"carkol", "coalossal"},
    {"drakloak", "dragapult"},
};

using Rentals = std::vector<const papkmnlib::Pokemon*>;

//  By the name that the battle shows. One name can be two forms.
const Rentals& rentals_of(const std::string& name){
    static const std::map<std::string, Rentals> BY_NAME = []{
        const std::map<std::string, papkmnlib::Pokemon>& all = papkmnlib::all_rental_pokemon();
        std::map<std::string, Rentals> ret;
        for (const auto& [slug, rental] : all){
            ret[MaxLairInternal::get_maxlair_slugs(slug).name_slug].emplace_back(&rental);
        }
        for (const Evolution& evolution : EVOLUTIONS){
            const auto rental = all.find(evolution.rental);
            if (rental != all.end()){
                ret[evolution.name].emplace_back(&rental->second);
            }
        }
        return ret;
    }();
    static const Rentals NONE;
    const auto found = BY_NAME.find(name);
    return found == BY_NAME.end() ? NONE : found->second;
}

//  Those whose moves can have the PP that the list shows. Two or more moves with
//  too many: they are not the ones that the table has.
Rentals rentals_with_pp(const Rentals& all, const BattleMoves& moves){
    constexpr size_t WRONG = 2;
    size_t least = WRONG;
    Rentals ret;
    for (const papkmnlib::Pokemon* rental : all){
        size_t too_many = 0;
        for (size_t c = 0; c < BATTLE_MOVES && c < rental->num_moves(); c++){
            too_many += moves[c].pp > (int)rental->move(c).pp();
        }
        if (too_many < least){
            least = too_many;
            ret.clear();
        }
        if (too_many == least && too_many < WRONG){
            ret.emplace_back(rental);
        }
    }
    return ret;
}


struct Foe{
    papkmnlib::Pokemon pokemon;
    //  The same without its types and its ability.
    papkmnlib::Pokemon plain;
    //  With one ability of several. All of them together make 1.
    double part = 1;
};

papkmnlib::Type type_of(AIPlaysAll::Showdown::Type type){
    if (type >= AIPlaysAll::Showdown::Type::STELLAR){
        return papkmnlib::Type::none;
    }
    std::string name = AIPlaysAll::Showdown::Dex::type_name(type);
    std::transform(name.begin(), name.end(), name.begin(), [](char ch){
        return 'A' <= ch && ch <= 'Z' ? (char)(ch - 'A' + 'a') : ch;
    });
    return papkmnlib::get_type_from_string(name);
}
//  "Flash Fire" -> "flash-fire"
std::string slug_of(const std::string& name){
    std::string ret;
    for (char ch : name){
        if ('A' <= ch && ch <= 'Z'){
            ret += (char)(ch - 'A' + 'a');
        }else if (ch == ' '){
            ret += '-';
        }else if (ch != '\''){
            ret += ch;
        }
    }
    return ret;
}

//  The stats are compared at the level that the Pokemon of the Max Lair have.
constexpr uint8_t LEVEL = 65;

std::vector<Foe> foes_of(const std::string& name){
    using namespace AIPlaysAll::Showdown;
    static const std::shared_ptr<const Dex> DEX = Dex::get(8);

    //  The forms of Galar are the ones that people there have.
    uint16_t id = name.empty() ? (uint16_t)0 : DEX->find_species(name + "galar");
    if (id == 0 && !name.empty()){
        id = DEX->find_species(name);
    }
    if (id == 0){
        const papkmnlib::Pokemon any(0, "", "", papkmnlib::Type::none, papkmnlib::Type::none, LEVEL, 80, 80, 80, 80, 80, 80);
        return {Foe{.pokemon = any, .plain = any}};
    }
    const Species& species = DEX->species(id);
    auto make = [&](const std::string& ability, papkmnlib::Type type1, papkmnlib::Type type2){
        return papkmnlib::Pokemon(
            0, name, ability, type1, type2, LEVEL, species.hp,
            species.stats[ATK], species.stats[DEF], species.stats[SPA], species.stats[SPD], species.stats[SPE]
        );
    };
    std::vector<std::string> abilities;
    for (A ability : species.abilities){
        abilities.emplace_back(slug_of(DEX->ability(ability).name));
    }
    if (abilities.empty()){
        abilities.emplace_back();
    }
    //  The last one of several is the hidden one, which few have.
    constexpr double HIDDEN = 0.25;
    const double sum = abilities.size() == 1 ? 1 : (double)(abilities.size() - 1) + HIDDEN;
    std::vector<Foe> ret;
    for (size_t c = 0; c < abilities.size(); c++){
        const bool hidden = c > 0 && c + 1 == abilities.size();
        ret.emplace_back(Foe{
            .pokemon = make(abilities[c], type_of(species.types[0]), type_of(species.types[1])),
            .plain = make("", papkmnlib::Type::none, papkmnlib::Type::none),
            .part = (hidden ? HIDDEN : 1) / sum,
        });
    }
    return ret;
}

MoveEffect effect_of(double factor){
    return factor <= 0 ? MoveEffect::NO_EFFECT :
        factor < 0.75 ? MoveEffect::NOT_VERY :
        factor <= 1.5 ? MoveEffect::EFFECTIVE :
        MoveEffect::SUPER;
}

double value_of(const papkmnlib::Pokemon& own, size_t move, const std::vector<Foe>& foes, MoveEffect says){
    if (says == MoveEffect::NO_EFFECT){
        return 0;
    }
    const papkmnlib::Move& used = own.is_dynamax() ? own.max_move(move) : own.move(move);
    if (used.category() == papkmnlib::MoveCategory::STATUS || used.base_power() == 0){
        return 0;
    }
    const papkmnlib::Field field;
    double ret = 0;
    for (const Foe& foe : foes){
        const double plain = damage_score(own, foe.plain, move, field);
        if (plain <= 0){
            return 0;
        }
        const double value = damage_score(own, foe.pokemon, move, field);
        //  The game knows better, such as when the name was read wrong or it is another form.
        const papkmnlib::Pokemon& pokemon = foe.pokemon;
        const papkmnlib::Type type = papkmnlib::max_move_type(own, move, field);
        const double factor = damage_multiplier(type, pokemon.type1(), pokemon.type2());
        if (says == MoveEffect::UNKNOWN || says == effect_of(factor)){
            ret += foe.part * value;
        }else{
            ret += foe.part * plain * (says == MoveEffect::SUPER ? 2 : says == MoveEffect::NOT_VERY ? 0.5 : 1);
        }
    }
    return ret;
}

std::array<double, BATTLE_MOVES> values_of(
    const Rentals& rentals, const std::vector<Foe>& foes, const BattleMoves& moves, bool dynamaxed
){
    std::array<double, BATTLE_MOVES> ret{};
    for (const papkmnlib::Pokemon* rental : rentals){
        papkmnlib::Pokemon own = *rental;
        own.set_is_dynamax(dynamaxed);
        for (size_t c = 0; c < BATTLE_MOVES && c < own.num_moves(); c++){
            ret[c] += value_of(own, c, foes, moves[c].effect) / (double)rentals.size();
        }
    }
    return ret;
}

double best_of(const std::array<double, BATTLE_MOVES>& values){
    return *std::max_element(values.begin(), values.end());
}

}   //  namespace


std::optional<std::array<double, BATTLE_MOVES>> story_move_values(
    const std::string& own, const std::string& foe, const BattleMoment& moment
){
    const Rentals rentals = rentals_with_pp(rentals_of(own), moment.moves);
    if (rentals.empty()){
        return std::nullopt;
    }
    return values_of(rentals, foes_of(foe), moment.moves, moment.dynamaxed);
}

std::optional<size_t> choose_story_move(
    const std::string& own, const std::string& foe, const BattleMoment& moment
){
    const std::optional<std::array<double, BATTLE_MOVES>> values = story_move_values(own, foe, moment);
    if (!values){
        return std::nullopt;
    }
    //  A PP that cannot be read can come as 0. If all of them do, that says nothing.
    const bool pp_reads = std::any_of(
        moment.moves.begin(), moment.moves.end(),
        [](const BattleMoveInfo& move){ return move.pp > 0; }
    );
    std::optional<size_t> ret;
    double best = 0;
    for (size_t c = 0; c < BATTLE_MOVES; c++){
        const BattleMoveState& state = moment.states[c];
        if (state.blocked || (pp_reads && moment.moves[c].pp == 0)){
            continue;
        }
        //  Once without damage can be a miss.
        double value = (*values)[c] * std::pow(0.35, (double)std::min<size_t>(state.without_damage, 10));
        if (state.refusals >= 2){
            value *= 0.1;
        }
        if (value > best){
            best = value;
            ret = c;
        }
    }
    return ret;
}

bool story_attacks_run_out(const std::string& own, const BattleMoment& moment){
    constexpr int ABOUT_OUT = 3;
    const std::optional<std::array<double, BATTLE_MOVES>> values = story_move_values(own, "", moment);
    int left = 0;
    bool reads = false;
    for (size_t c = 0; c < BATTLE_MOVES; c++){
        const int pp = moment.moves[c].pp;
        reads |= pp > 0;
        //  One that cannot be read says nothing.
        left += pp < 0 ? ABOUT_OUT + 1 : !values || (*values)[c] > 0 ? pp : 0;
    }
    return reads && left <= ABOUT_OUT;
}

std::optional<double> story_matchup(const std::string& own, const std::string& foe){
    const Rentals& rentals = rentals_of(own);
    if (rentals.empty()){
        return std::nullopt;
    }
    const std::vector<Foe> foes = foes_of(foe);
    const papkmnlib::Pokemon& against = foes.front().pokemon;
    double danger = 0;
    for (const papkmnlib::Pokemon* rental : rentals){
        danger += std::max(
            damage_multiplier(against.type1(), rental->type1(), rental->type2()),
            damage_multiplier(against.type2(), rental->type1(), rental->type2())
        ) / (double)rentals.size();
    }
    return best_of(values_of(rentals, foes, {}, false)) / (1 + danger);
}

bool story_can_hurt(const std::string& own, const std::string& foe){
    const Rentals& rentals = rentals_of(own);
    if (rentals.empty() || foe.empty()){
        return true;
    }
    std::vector<Foe> foes = foes_of(foe);
    const double value = best_of(values_of(rentals, foes, {}, false));
    for (Foe& each : foes){
        each.pokemon = each.plain;
    }
    return value > 0.6 * best_of(values_of(rentals, foes, {}, false));
}



}
}
}

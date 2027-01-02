/*  PokemonSwSh AutoStory: three strong Pokemon from the Max Lair
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <format>
#include <map>
#include "VideoGames/PokemonSwSh/PkmnLib/PokemonSwSh_PkmnLib_Pokemon.h"
#include "VideoGames/PokemonSwSh/PkmnLib/PokemonSwSh_PkmnLib_Types.h"
#include "VideoGames/PokemonSwSh/Resources/PokemonSwSh_MaxLairDatabase.h"
#include "PokemonSwSh_AutoStoryLair.h"
#include "PokemonSwSh_AutoStoryMenus.h"
#include "PokemonSwSh_AutoStoryParty.h"
#include "PokemonSwSh_AutoStoryPlaces.h"
#include "PokemonSwSh_AutoStoryWalks.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;
using Pokemon::StoryFailure;


namespace{

//
//  Which one to take
//

//  Out of a calculation of the 24 hardest battles from the third gym to the
//  Champion, with the moves that these Pokemon have in the Max Lair. No battle
//  was played for it. Starmie, Magneton and Combusken are known to have come
//  through the fifth gym.
struct Worth{
    int value;
    std::vector<std::string> species;
};
const std::vector<Worth>& worths(){
    static const std::vector<Worth> ret{
        {100, {"krookodile"}},
        {95, {"nidoking", "tentacruel"}},
        {82, {"jolteon", "kangaskhan"}},
        {80, {"swampert", "blaziken"}},
        {75, {
            "diggersby", "drapion", "bewear", "passimian", "pangoro", "qwilfish", "poliwrath", "duraludon", "raichu-alola",
        }},
        {65, {"starmie", "magneton", "combusken"}},
        {60, {
            "kingler", "basculin-red-striped", "relicanth", "lilligant", "sandslash", "nidoqueen", "hitmonlee",
            "tyrantrum", "dedenne", "weezing-galar", "scyther", "clefable", "hitmontop",
        }},
        {45, {
            "lanturn", "mienshao", "falinks", "alcremie", "tauros", "centiskorch", "sigilyph", "politoed", "drednaw",
            "miltank", "garbodor", "lycanroc-midnight", "crawdaunt", "basculin-blue-striped", "armaldo", "crustle",
            "stunfisk", "fraxure", "weezing", "galvantula", "morpeko", "manectric", "malamar", "bouffalant", "dubwool",
            "flygon", "barbaracle", "talonflame", "hawlucha", "gastrodon",
        }},
        {30, {
            "seaking", "seadra", "grapploct", "exploud", "klinklang", "magmar", "gurdurr", "altaria", "durant",
            "vikavolt", "musharna", "indeedee-male", "marowak-alola", "slowbro", "hatterene", "skarmory", "klefki",
            "whiscash", "rhydon", "luxray", "azumarill", "toxtricity-amped", "palossand", "dugtrio-alola", "bisharp",
            "salazzle", "golduck", "oranguru", "dugtrio", "octillery",
        }},
    };
    return ret;
}
constexpr int VALUE_OF_OTHERS = 10;

//  As the first of the party, which gets the most experience: the battles won of a
//  hundred against Leon in the same calculation.
int value_as_first(const std::string& species, int value){
    static const std::map<std::string, int> KNOWN{
        {"krookodile", 97}, {"nidoking", 96}, {"kangaskhan", 93}, {"swampert", 85}, {"blaziken", 63}, {"jolteon", 57},
        {"drapion", 43}, {"tentacruel", 35}, {"combusken", 16}, {"starmie", 2},
    };
    const auto known = KNOWN.find(species);
    return known == KNOWN.end() ? value * 7 / 10 : known->second;
}

constexpr int SCORE_OF_BOSS = -1;
constexpr int SHARED_WEAKNESS = 6;
constexpr int SAME_SPECIES = 40;

//  The last row of the screen after an adventure that was won.
constexpr size_t BOSS_ROW = 3;

//  The game writes the same name for all the forms of a Pokemon.
std::string lair_species(const std::string& name){
    if (papkmnlib::all_rental_pokemon().contains(name)){
        return name;
    }
    for (const auto& [species, slugs] : MaxLairInternal::maxlair_slugs()){
        if (slugs.name_slug == name && papkmnlib::all_rental_pokemon().contains(species)){
            return species;
        }
    }
    return name;
}

bool is_weak(const std::string& species, papkmnlib::Type attack){
    const auto found = papkmnlib::all_rental_pokemon().find(species);
    return found != papkmnlib::all_rental_pokemon().end() &&
        papkmnlib::damage_multiplier(attack, found->second.type1(), found->second.type2()) > 1;
}

int score_of(const std::string& species, const std::vector<std::string>& owned){
    if (MaxLairInternal::is_boss(species)){
        return SCORE_OF_BOSS;
    }
    int ret = story_lair_value(species);
    for (const std::string& name : owned){
        const std::string other = lair_species(name);
        if (other == species){
            ret -= SAME_SPECIES;
            continue;
        }
        for (size_t type = 0; type < (size_t)papkmnlib::Type::none; type++){
            const papkmnlib::Type attack = (papkmnlib::Type)type;
            if (is_weak(species, attack) && is_weak(other, attack)){
                ret -= SHARED_WEAKNESS;
            }
        }
    }
    return std::max(ret, 0);
}

std::string names_of(const std::vector<std::string>& species){
    std::string ret;
    for (const std::string& name : species){
        ret += (ret.empty() ? "" : ", ") + (name.empty() ? "?" : name);
    }
    return ret;
}

}   //  namespace


int story_lair_value(const std::string& species){
    for (const Worth& worth : worths()){
        if (std::find(worth.species.begin(), worth.species.end(), species) != worth.species.end()){
            return worth.value;
        }
    }
    return VALUE_OF_OTHERS;
}

int story_lair_score(const StoryLairSpecies& species, const std::vector<std::string>& owned){
    if (species.empty()){
        return VALUE_OF_OTHERS;
    }
    int ret = 100;
    for (const std::string& name : species){
        ret = std::min(ret, score_of(name, owned));
    }
    return ret;
}

int least_story_lair_score(size_t adventure, size_t max_adventures){
    constexpr int LEAST[] = {60, 45, 30, 15};
    if (adventure + 1 >= max_adventures || adventure >= std::size(LEAST)){
        return 0;
    }
    return LEAST[adventure];
}

bool worth_a_story_ball(
    const StoryLairPick& pick, const std::vector<StoryLairSpecies>& caught,
    const StoryLairSpecies& next, bool boss
){
    const int score = story_lair_score(next, pick.owned);
    if (boss || score == SCORE_OF_BOSS || score < pick.least){
        return false;
    }
    return std::all_of(caught.begin(), caught.end(), [&](const StoryLairSpecies& before){
        return story_lair_score(before, pick.owned) < score;
    });
}

std::optional<size_t> choose_story_lair_catch(
    const StoryLairPick& pick, const std::vector<StoryLairSpecies>& caught, size_t total
){
    const size_t rows = std::min(total, BOSS_ROW);
    if (rows == 0){
        return std::nullopt;
    }
    if (caught.size() != total){
        //  Not known which is which. Each ball was for a better one than the last.
        return rows - 1;
    }
    std::optional<size_t> ret;
    int best = std::max(pick.least, 0);
    for (size_t row = 0; row < rows; row++){
        const int score = story_lair_score(caught[row], pick.owned);
        if (score > best || (score == best && !ret)){
            ret = row;
            best = score;
        }
    }
    return ret;
}


//
//  Adventures
//

namespace{

//  A Pokemon of the Max Lair is of level 65. What the player brought there is far
//  below it.
constexpr size_t STRONG_LEVEL = 60;

//  The party that the story goes on with: Sobble, Slowpoke and these.
constexpr size_t WEAK_ONES = 2;
constexpr size_t STRONG_ONES = 3;

enum class Strength{
    UNKNOWN,
    WEAK,
    STRONG,
};
Strength strength_of(const StoryPartyMember& member){
    if (!member.level){
        return Strength::UNKNOWN;
    }
    return *member.level >= STRONG_LEVEL ? Strength::STRONG : Strength::WEAK;
}

//  What the player has, as far as it is known.
struct Team{
    size_t size = 0;
    size_t strong = 0;
    //  Whose level could not be read, and how many of those are behind the two that
    //  the player had.
    size_t unknown = 0;
    size_t unknown_behind = 0;
    std::vector<std::string> names = {};
};
Team team_of(const StoryParty& party){
    Team ret{.size = party.members.size()};
    for (size_t row = 0; row < party.members.size(); row++){
        switch (strength_of(party.members[row])){
        case Strength::UNKNOWN:
            ret.unknown++;
            if (row >= WEAK_ONES){
                ret.unknown_behind++;
            }
            break;
        case Strength::STRONG:
            ret.strong++;
            ret.names.emplace_back(party.members[row].species);
            break;
        case Strength::WEAK:
            break;
        }
    }
    return ret;
}

//  "expected": how many strong ones there should be, for what cannot be read.
StoryResult look_at_team(SwShStoryBackend& backend, size_t expected, size_t goal, Team& team){
    //  The game saves before each adventure, so one too many cannot be undone. And one
    //  picture can miss a row or a level. So it takes two looks before another one.
    for (size_t looks = 0; looks < 2 && (looks == 0 || team.strong < goal); looks++){
        StoryParty party;
        if (StoryResult failure = look_at_story_party(backend, party)){
            backend.log(std::format("Max Lair: {}. Going on without a look at the party.", failure->detail));
            if (looks == 0){
                team = Team{.strong = expected, .names = std::move(team.names)};
            }
            if (StoryResult no_control = mash_story(backend, StoryMash{.with_b = true, .timeout = 1min})){
                return no_control;
            }
            break;
        }
        Team seen = team_of(party);
        if (looks == 0 || seen.strong > team.strong || (seen.strong == team.strong && seen.size > team.size)){
            team = std::move(seen);
        }
    }
    if (team.strong < goal && team.strong + team.unknown_behind > expected){
        return StoryFailure{
            .code = "party_level_not_read",
            .detail = "the level of a Pokemon in the party could not be read, so it may be that there are enough strong ones"
        };
    }
    if (team.strong < expected){
        team.strong = std::min(expected, team.strong + team.unknown);
    }
    if (team.strong < goal && team.size >= WEAK_ONES + STRONG_ONES){
        return StoryFailure{
            .code = "party_full",
            .detail =
                "the party has no room for another Pokemon from the Max Lair. It has to be Sobble, Slowpoke and at most "
                "three of level 60 or more: put the others into a box",
            .repeats = true,
        };
    }
    return std::nullopt;
}

}   //  namespace


StoryResult catch_in_max_lair(SwShStoryBackend& backend, const StoryLairCatch& lair, const StoryLairAdventure& play){
    const size_t goal = lair.before + lair.want;
    Team team;
    if (StoryResult failure = look_at_team(backend, lair.before, goal, team)){
        return failure;
    }
    //  Since the last one that was taken.
    size_t without = 0;
    //  Taken, and not in the party after that.
    size_t not_there = 0;
    for (size_t left = lair.max_adventures; team.strong < goal; left--){
        if (left == 0){
            return StoryFailure{
                .code = "lair_no_catch",
                .detail = std::format(
                    "{} Dynamax Adventures brought home {} of the {} strong Pokemon",
                    lair.max_adventures, team.strong - std::min(team.strong, lair.before), lair.want
                ),
            };
        }
        //  The ones after this one need an adventure each, too.
        const size_t to_spare = left - std::min(left - 1, goal - team.strong - 1);
        const StoryLairPick pick{
            .owned = team.names,
            .least = least_story_lair_score(without, without + to_spare),
            .first = left == lair.max_adventures,
        };
        backend.log(std::format(
            "Max Lair: a Dynamax Adventure. {} of {} strong Pokemon so far{}.", team.strong, goal,
            team.names.empty() ? "" : " (" + names_of(team.names) + ")"
        ));
        bool took = false;
        if (StoryResult failure = play(backend, pick, took)){
            return failure;
        }
        without++;
        //  Also without one: a press that got lost takes the next one along.
        const size_t had = team.strong;
        if (StoryResult failure = look_at_team(backend, had + (took ? 1 : 0), goal, team)){
            return failure;
        }
        if (team.strong > had){
            without = 0;
        }else if (!took){
            continue;
        }else if (++not_there < 2){
            backend.log("Max Lair: the Pokemon that was taken is not in the party.");
        }else{
            return StoryFailure{
                .code = "lair_not_in_party",
                .detail =
                    "two Pokemon that were taken from the Max Lair did not come into the party. Look in the boxes for them, "
                    "put them behind Sobble and Slowpoke, and come back to the scientist",
                .repeats = true,
            };
        }
    }
    backend.log(std::format("Max Lair: the party has {} strong Pokemon.", team.strong));
    return std::nullopt;
}


//
//  The order of the party
//

namespace{

StoryFailure other_party(){
    return StoryFailure{
        .code = "party_not_as_expected",
        .detail = "the party has to be Sobble, Slowpoke and three Pokemon of level 60 or more, and nobody else",
        .repeats = true,
    };
}

//  The rows of the strong and the weak ones, when there are three and two.
bool split_party(const StoryParty& party, std::vector<size_t>& strong, std::vector<size_t>& weak){
    if (party.members.size() != WEAK_ONES + STRONG_ONES){
        return false;
    }
    std::vector<size_t> unknown;
    for (size_t row = 0; row < party.members.size(); row++){
        switch (strength_of(party.members[row])){
        case Strength::UNKNOWN: unknown.emplace_back(row); break;
        case Strength::STRONG:  strong.emplace_back(row); break;
        case Strength::WEAK:    weak.emplace_back(row); break;
        }
    }
    const bool all_strong = strong.size() == STRONG_ONES;
    const bool all_weak = weak.size() == WEAK_ONES;
    for (const size_t row : unknown){
        //  They come in behind the two that the player had.
        const bool is_strong = all_weak || (!all_strong && row >= WEAK_ONES);
        (is_strong ? strong : weak).emplace_back(row);
    }
    std::sort(strong.begin(), strong.end());
    std::sort(weak.begin(), weak.end());
    return strong.size() == STRONG_ONES && weak.size() == WEAK_ONES;
}

}   //  namespace

std::optional<std::vector<size_t>> story_lair_party_order(const StoryParty& party){
    std::vector<size_t> strong;
    std::vector<size_t> weak;
    if (!split_party(party, strong, weak)){
        return std::nullopt;
    }
    auto value_of = [&](size_t row){
        const std::string name = lair_species(party.members[row].species);
        return value_as_first(name, story_lair_value(name));
    };
    std::stable_sort(strong.begin(), strong.end(), [&](size_t a, size_t b){ return value_of(a) > value_of(b); });

    //  Sobble was first when they came here, and Slowpoke is second once this was
    //  done.
    auto is_sobble = [&](size_t row){
        const std::string& name = party.members[row].species;
        return name == "sobble" || name == "drizzile" || name == "inteleon";
    };
    auto is_slowpoke = [&](size_t row){
        return party.members[row].species == "slowpoke";
    };
    bool slowpoke_first = weak[0] != 0;
    if (is_slowpoke(weak[0]) || is_sobble(weak[1])){
        slowpoke_first = true;
    }else if (is_slowpoke(weak[1]) || is_sobble(weak[0])){
        slowpoke_first = false;
    }
    const size_t slowpoke = slowpoke_first ? weak[0] : weak[1];
    const size_t sobble = slowpoke_first ? weak[1] : weak[0];
    return std::vector<size_t>{strong[0], slowpoke, strong[1], sobble, strong[2]};
}

StoryResult order_story_lair_party(SwShStoryBackend& backend){
    StoryParty party;
    std::optional<std::vector<size_t>> order;
    //  One picture can miss a row, or have a level wrong.
    for (size_t looks = 0; !order; looks++){
        if (looks >= 2){
            return other_party();
        }
        if (StoryResult failure = open_story_party(backend, party)){
            return failure;
        }
        order = story_lair_party_order(party);
        if (!order){
            if (StoryResult failure = close_story_party(backend)){
                return failure;
            }
        }
    }
    for (const auto& [first, second] : swaps_for_order(*order)){
        if (StoryResult failure = swap_story_party_rows(backend, party, first, second)){
            return failure;
        }
    }
    for (size_t row = 0; row < party.members.size(); row += 2){
        if (strength_of(party.members[row]) == Strength::WEAK){
            return StoryFailure{.code = "party_not_ordered", .detail = "a weak Pokemon is where a strong one has to be"};
        }
    }
    backend.log(std::format("Party: {} leads.", party.members[0].species.empty() ? "a strong one" : party.members[0].species));
    return close_story_party(backend);
}


//
//  The way out
//

namespace{

constexpr double SOUTH = 180;
constexpr double EAST = 90;
constexpr double WEST = 270;
constexpr const char* OUTSIDE = "Slippery Slope";

//  What showed after a walk, up to the player who can walk again.
struct AfterWalk{
    bool banner = false;
    bool text = false;
};

//  With B, which accepts nothing.
StoryResult see_what_comes(SwShStoryBackend& backend, AfterWalk& after){
    //  The name of an area slides in a moment after the player came there, and the
    //  X menu would hide it.
    constexpr Milliseconds FOR_BANNER = 6s;
    constexpr Milliseconds FOR_THE_NEXT_TEXT = 1500ms;
    const WallClock deadline = backend.now() + backend.fitted_timeout(4min);
    WallClock look_at = backend.now() + FOR_BANNER;
    while (backend.now() < deadline){
        const StoryScreen screen = backend.read_screen();
        if (screen.main_menu){
            return close_story_menu(backend);
        }
        after.banner |= backend.read_area_banner().has_value();
        if (screen.dialog != StoryDialog::NONE){
            after.text = true;
            backend.tap(BUTTON_B, 300ms);
            look_at = backend.now() + FOR_THE_NEXT_TEXT;
        }else if (screen.fade != StoryFade::NONE){
            backend.wait(250ms);
            look_at = backend.now() + FOR_BANNER;
        }else if (!after.banner && backend.now() < look_at){
            backend.wait(250ms);
        }else{
            StoryResult failure;
            if (story_control_is_free(backend, failure) || failure){
                return failure;
            }
            backend.tap(BUTTON_B, 300ms);
            look_at = backend.now() + FOR_THE_NEXT_TEXT;
        }
    }
    return StoryFailure{.code = "scene_timeout", .detail = "a scene in the Max Lair did not end"};
}

bool is_outside(SwShStoryBackend& backend, const AfterWalk& after){
    const std::string place = backend.is_english() ? look_at_story_place(backend) : std::string();
    if (!place.empty()){
        backend.log_detail(std::format("Max Lair: the player is in {}.", place));
        if (place == OUTSIDE){
            return true;
        }
        if (match_story_place(place, OUTSIDE) == StoryPlaceMatch::OTHER){
            return false;
        }
        //  Hard to read, or the whole Crown Tundra, which the cave can be in too.
    }
    if (after.banner){
        return true;
    }
    if (!after.text){
        backend.log("Max Lair: through a door, and the name of the place did not show. This should be outside.");
        return true;
    }
    return false;
}

//  Somebody who is in the way talks when the player does, and may leave then.
bool somebody_talks(SwShStoryBackend& backend){
    backend.tap(BUTTON_A, 400ms);
    return backend.wait_for_screen(1500ms, [](const StoryScreen& screen){ return screen.dialog_or_fade(); });
}

}   //  namespace

StoryResult leave_max_lair(SwShStoryBackend& backend){
    //  To the entrance in the south. Where it is to the east or the west is not
    //  known exactly, and Peony lies somewhere near it.
    constexpr Milliseconds TO_THE_EXIT = 20s;
    constexpr Milliseconds ASIDE = 500ms;
    constexpr size_t MAX_ASIDE = 8;
    constexpr size_t MAX_TALKS = 3;
    size_t aside = 0;
    size_t talks = 0;
    for (size_t scenes = 0; scenes < 6;){
        const StoryResult stop = walk_story(backend, StoryWalk{
            .legs = {{.degrees = SOUTH, .duration = TO_THE_EXIT}},
            .end = StoryWalkEnd::FADE_BLACK,
        });
        bool came = !stop || backend.read_screen().dialog_or_fade();
        if (!came && stop->code != "walk_stalled" && stop->code != "walk_no_end"){
            return stop;
        }
        if (!came && talks < MAX_TALKS){
            came = somebody_talks(backend);
            talks += came;
        }
        if (came){
            scenes++;
            AfterWalk after;
            if (StoryResult failure = see_what_comes(backend, after)){
                return failure;
            }
            if (is_outside(backend, after)){
                return std::nullopt;
            }
            continue;
        }
        if (aside >= MAX_ASIDE){
            break;
        }
        //  Further and further to both sides.
        aside++;
        const bool east = aside % 2 == 1;
        backend.log_detail(std::format("Max Lair: no way out here. Trying further to the {}.", east ? "east" : "west"));
        backend.stick(east ? EAST : WEST, ASIDE * (int)aside, 300ms, Pokemon::StoryPace::WALK);
    }
    return StoryFailure{.code = "lair_not_left", .detail = "the way out of the Max Lair was not found"};
}



}
}
}

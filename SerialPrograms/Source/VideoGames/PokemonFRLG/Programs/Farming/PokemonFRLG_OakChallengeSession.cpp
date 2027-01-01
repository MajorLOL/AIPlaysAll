/*  Professor Oak Challenge Session
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See PokemonFRLG_OakChallengeSession.h.
 *
 *  The facts of the first part (pret/pokefirered, revision ce6406d; the same
 *  in FireRed and LeafGreen):
 *
 *  - Until Brock is beaten, a man at the east side of Pewter City takes the
 *    player to the Gym (PewterCity/scripts.inc, VAR_MAP_SCENE_PEWTER_CITY 0):
 *    Route 3 is closed. No rod, no HM, no evolution stone, no trade so early.
 *  - The grass before that (wild_encounters.json): Route 1 PIDGEY, RATTATA.
 *    Route 2 PIDGEY, RATTATA, CATERPIE, WEEDLE. Route 22 RATTATA, MANKEY,
 *    SPEAROW. Viridian Forest CATERPIE, WEEDLE, METAPOD, KAKUNA, PIKACHU.
 *  - Levels of evolution: evolution.h. PIKACHU only evolves with a THUNDER
 *    STONE.
 *  - A won battle brings (base experience x level) / 7, rounded down, and half
 *    of it to each of two that took part (battle_script_commands.c,
 *    Cmd_getexp). Per battle on average, each species as often as it comes:
 *    Route 1 22.8, Route 2 25.9, Route 22 30.0, Viridian Forest 32.8. The way
 *    to the grass of Route 22 is half as long as the one to the forest, and
 *    nothing there poisons.
 *
 *  And of the second part, up to Misty:
 *
 *  - Cut needs the CASCADE BADGE, the Old Rod is in Vermilion City and brings
 *    MAGIKARP only, the TEA and every stone but the MOON STONE come later, and a
 *    fossil is not revived before Cinnabar Island. What is left: MAGIKARP for
 *    500 on Route 4, the grass of Routes 3, 4, 6, 11, 24, Mt. Moon and
 *    Diglett's Cave, and two trades: FARFETCH'D for a SPEAROW in Vermilion City
 *    and MR. MIME for an ABRA in the house on Route 2, which Diglett's Cave
 *    leads to. (The trades for JYNX, LICKITUNG and the NIDORANs need what is not
 *    there yet, or bring nothing new.)
 *  - MOON STONEs: one on 1F of Mt. Moon, one hidden on B2F (and 5 in 100 wild
 *    CLEFAIRY hold one). NIDORINO, NIDORINA, CLEFAIRY and JIGGLYPUFF want one.
 *  - Per battle on average on Route 11: 135.6 in FireRed, 159.3 in LeafGreen
 *    (SANDSHREW for EKANS). Route 6: 122.7. (Diglett's Cave has 230.6, but
 *    DIGLETT lets nobody out of a battle.)
 *
 */

#include <algorithm>
#include <cmath>
#include <set>
#include <utility>
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryDex.h"
#include "PokemonFRLG_OakChallenge_Data.h"
#include "PokemonFRLG_OakChallengeSession.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


//  ---- What a part of the challenge asks for

const char* oak_version_name(OakVersion version){
    switch (version){
    case OakVersion::FIRERED:   return "FireRed";
    case OakVersion::LEAFGREEN: return "LeafGreen";
    case OakVersion::BOTH:      return "both games";
    }
    return "?";
}

const std::vector<OakPart>& oak_challenge_parts(){
    constexpr OakGrowth SLOWER = OakGrowth::MEDIUM_SLOW;
    constexpr OakGrowth FASTER = OakGrowth::MEDIUM_FAST;
    static const std::vector<OakLine> starters{
        {0, SLOWER, {{"bulbasaur", "Bulbasaur", 0}, {"ivysaur", "Ivysaur", 16}, {"venusaur", "Venusaur", 32}}, 0, 8, false},
        {1, SLOWER, {{"squirtle", "Squirtle", 0}, {"wartortle", "Wartortle", 16}, {"blastoise", "Blastoise", 36}}, 0, 8, false},
        {2, SLOWER, {{"charmander", "Charmander", 0}, {"charmeleon", "Charmeleon", 16}, {"charizard", "Charizard", 36}}, 0, 9, false},
    };
    auto with_starters = [](std::vector<OakLine> lines){
        lines.insert(lines.begin(), starters.begin(), starters.end());
        return lines;
    };
    constexpr OakVersion RED = OakVersion::FIRERED;
    constexpr OakVersion GREEN = OakVersion::LEAFGREEN;
    static const std::vector<OakPart> parts{
        {
            "Before Brock",
            &OakChallengeData::story_PART1,
            with_starters({
                {-1, SLOWER, {{"pidgey", "Pidgey", 0}, {"pidgeotto", "Pidgeotto", 18}, {"pidgeot", "Pidgeot", 36}}, 8, 3, false},
                {-1, FASTER, {{"rattata", "Rattata", 0}, {"raticate", "Raticate", 20}}, 8, 3, false},
                {-1, FASTER, {{"spearow", "Spearow", 0}, {"fearow", "Fearow", 20}}, 8, 4, false},
                {-1, FASTER, {{"mankey", "Mankey", 0}, {"primeape", "Primeape", 28}}, 8, 3, false},
                //  (Weak to the end: they learn along until they are done.)
                {-1, FASTER, {{"caterpie", "Caterpie", 0}, {"metapod", "Metapod", 7}, {"butterfree", "Butterfree", 10}}, 10, 4, true},
                {-1, FASTER, {{"weedle", "Weedle", 0}, {"kakuna", "Kakuna", 7}, {"beedrill", "Beedrill", 10}}, 10, 4, true},
                {-1, FASTER, {{"pikachu", "Pikachu", 0}}, 8, 3, false},
            }),
            {
                {
                    "viridian-city", "Viridian City", "Viridian City, before Brock",
                    {
                        {"ROUTE22", "Route 22", {"mankey", "spearow", "rattata"}, 2},
                        {"ROUTE1", "Route 1", {"pidgey", "rattata"}, 2},
                        {"FOREST", "Viridian Forest", {"caterpie", "weedle", "pikachu"}, 3},
                    },
                    "DOOR", "BALLS", "PC", "TRAIN", "", {}, 2,
                    "GYM", "To Brock in Pewter City",
                },
            },
            "Brock",
            "Pewter City",
            29.95,
            14.80,
        },
        {
            "Before Misty",
            &OakChallengeData::story_PART2,
            with_starters({
                //  (Its attacks hurt nobody before level 20.)
                {-1, OakGrowth::SLOW, {{"magikarp", "Magikarp", 0}, {"gyarados", "Gyarados", 20}}, 20, 5, false},
                {-1, SLOWER, {{"nidoran-m", "Nidoran \u2642", 0}, {"nidorino", "Nidorino", 16}, {"nidoking", "Nidoking", 0, true}}, 20, 6, false},
                {-1, SLOWER, {{"nidoran-f", "Nidoran \u2640", 0}, {"nidorina", "Nidorina", 16}, {"nidoqueen", "Nidoqueen", 0, true}}, 20, 6, false},
                {-1, OakGrowth::FAST, {{"jigglypuff", "Jigglypuff", 0}, {"wigglytuff", "Wigglytuff", 0, true}}, 20, 4, false},
                {-1, FASTER, {{"zubat", "Zubat", 0}, {"golbat", "Golbat", 22}}, 22, 9, false},
                {-1, SLOWER, {{"geodude", "Geodude", 0}, {"graveler", "Graveler", 25}}, 20, 9, false},
                {-1, FASTER, {{"paras", "Paras", 0}, {"parasect", "Parasect", 24}}, 24, 11, false},
                {-1, OakGrowth::FAST, {{"clefairy", "Clefairy", 0}, {"clefable", "Clefable", 0, true}}, 20, 10, false},
                {-1, FASTER, {{"ekans", "Ekans", 0}, {"arbok", "Arbok", 22}}, 22, 8, false, RED},
                {-1, FASTER, {{"sandshrew", "Sandshrew", 0}, {"sandslash", "Sandslash", 22}}, 22, 8, false, GREEN},
                {-1, SLOWER, {{"oddish", "Oddish", 0}, {"gloom", "Gloom", 21}}, 21, 13, false, RED},
                {-1, SLOWER, {{"bellsprout", "Bellsprout", 0}, {"weepinbell", "Weepinbell", 21}}, 21, 13, false, GREEN},
                {-1, SLOWER, {{"abra", "Abra", 0}, {"kadabra", "Kadabra", 16}}, 16, 10, false},
                {-1, FASTER, {{"meowth", "Meowth", 0}, {"persian", "Persian", 28}}, 20, 11, false},
                {-1, FASTER, {{"drowzee", "Drowzee", 0}, {"hypno", "Hypno", 26}}, 20, 13, false},
                {-1, FASTER, {{"diglett", "Diglett", 0}, {"dugtrio", "Dugtrio", 26}}, 20, 18, true},
                {-1, FASTER, {{"farfetch-d", "Farfetch'd", 0}}, 20, 15, false},
                {-1, FASTER, {{"mr-mime", "Mr. Mime", 0}}, 20, 10, false},
            }),
            {
                {
                    "pewter-city", "Pewter City", "Pewter City, after Brock", {},
                    "PEWTER_DOOR", "", "", "", "", {}, 0,
                    "TO_ROUTE4", "Over Route 3 to the Pokemon Center in front of Mt. Moon",
                },
                {
                    "route-4", "Route 4", "Route 4, in front of Mt. Moon",
                    {
                        {"MAGIKARP", "Route 4, for 500", {"magikarp"}, 0, OakSource::GIFT},
                        {"ROUTE3", "Route 3", {"nidoran-m", "nidoran-f", "jigglypuff"}, 3},
                        {"MT_MOON", "Mt. Moon", {"zubat", "geodude", "paras", "clefairy"}, 8},
                    },
                    "ROUTE4_DOOR", "ROUTE4_BALLS", "ROUTE4_PC", "", "MONEY", {"STAR PIECE"}, 5,
                    "TO_CERULEAN", "Through Mt. Moon, with its two Moon Stones, to Cerulean City",
                },
                {
                    "cerulean-rival", "Cerulean City", "Cerulean City, the rival is still there", {},
                    "CERULEAN_DOOR", "", "CERULEAN_PC", "", "", {}, 0,
                    "NUGGET_BRIDGE", "To the rival and over the Nugget Bridge",
                },
                {
                    "cerulean-bridge", "Cerulean City", "Cerulean City, after the Nugget Bridge",
                    {
                        {"ROUTE4", "Route 4", {"ekans", "sandshrew"}, 6},
                        {"ROUTE24", "Route 24", {"abra", "oddish", "bellsprout"}, 8},
                    },
                    "CERULEAN_DOOR", "CERULEAN_BALLS", "CERULEAN_PC", "", "", {"NUGGET"}, 5,
                    "BILL", "To Bill, for the S.S. Ticket",
                },
                {
                    "cerulean-ticket", "Cerulean City", "Cerulean City, with the S.S. Ticket", {},
                    "CERULEAN_DOOR", "", "CERULEAN_PC", "", "", {}, 0,
                    "TO_VERMILION", "Over Route 5 and Route 6 to Vermilion City",
                },
                {
                    "vermilion-city", "Vermilion City", "Vermilion City, before Misty",
                    {
                        {"ROUTE6", "Route 6", {"meowth"}, 10},
                        {"ROUTE11", "Route 11", {"drowzee", "spearow"}, 11},
                        {"DIGLETTS_CAVE", "Diglett's Cave", {"diglett"}, 15},
                        {"FARFETCHD", "Vermilion City, for a Spearow", {"farfetch-d"}, 0, OakSource::TRADE, "spearow"},
                        {"MR_MIME", "Route 2, for an Abra", {"mr-mime"}, 0, OakSource::TRADE, "abra"},
                    },
                    "VERMILION_DOOR", "VERMILION_BALLS", "VERMILION_PC", "TRAIN_ROUTE11", "", {"NUGGET"}, 5,
                    "BACK_TO_CERULEAN", "Back to Cerulean City, to Misty",
                },
                {
                    "cerulean-misty", "Cerulean City", "Cerulean City, back for Misty", {},
                    "CERULEAN_DOOR", "", "CERULEAN_PC", "", "", {}, 0,
                    "MISTY", "To Misty in Cerulean City",
                },
            },
            "Misty",
            "Cerulean City",
            135.60,
            67.70,
        },
    };
    return parts;
}

const char* oak_starter_name(int starter){
    switch (starter){
    case 0:     return "Bulbasaur";
    case 1:     return "Squirtle";
    case 2:     return "Charmander";
    default:    return "?";
    }
}

namespace{

//  The player's game has this line.
bool in_game(const OakLine& line, int starter, OakVersion version){
    return (line.starter < 0 || line.starter == starter) &&
        (line.version == OakVersion::BOTH || line.version == version);
}

bool has_segment(const char* id){
    return id[0] != '\0';
}

}

std::vector<std::string> oak_species(const OakPart& part, int starter, OakVersion version){
    std::vector<std::string> ret;
    for (const OakLine& line : part.lines){
        if (!in_game(line, starter, version)){
            continue;
        }
        for (const OakForm& form : line.forms){
            ret.emplace_back(form.slug);
        }
    }
    return ret;
}

bool oak_find(const OakPart& part, const std::string& slug, size_t& line, size_t& form){
    for (size_t l = 0; l < part.lines.size(); l++){
        const std::vector<OakForm>& forms = part.lines[l].forms;
        for (size_t f = 0; f < forms.size(); f++){
            if (slug == forms[f].slug){
                line = l;
                form = f;
                return true;
            }
        }
    }
    return false;
}

const char* oak_name(const OakPart& part, const std::string& slug){
    size_t line = 0;
    size_t form = 0;
    if (oak_find(part, slug, line, form)){
        return part.lines[line].forms[form].name;
    }
    //  (A SPEAROW for a trade is of the part before.)
    for (const OakPart& other : oak_challenge_parts()){
        if (oak_find(other, slug, line, form)){
            return other.lines[line].forms[form].name;
        }
    }
    return "?";
}

int64_t oak_exp(OakGrowth growth, int level){
    if (level <= 1){
        return 0;
    }
    const int64_t n = level;
    switch (growth){
    case OakGrowth::MEDIUM_FAST:    return n * n * n;
    case OakGrowth::MEDIUM_SLOW:    return 6 * n * n * n / 5 - 15 * n * n + 100 * n - 140;
    case OakGrowth::FAST:           return 4 * n * n * n / 5;
    case OakGrowth::SLOW:           return 5 * n * n * n / 4;
    }
    return 0;
}

int oak_battles(const OakPart& part, const OakLine& line, int from, int to){
    if (to <= from){
        return 0;
    }
    const int middle = std::clamp(line.alone_from, from, to);
    const double shared = (double)(oak_exp(line.growth, middle) - oak_exp(line.growth, from));
    const double alone = (double)(oak_exp(line.growth, to) - oak_exp(line.growth, middle));
    return (int)std::ceil(shared / part.exp_shared + alone / part.exp_alone);
}

int oak_battles_for(const OakPart& part, const OakLine& line, size_t form){
    if (form == 0 || form >= line.forms.size() || line.forms[form].stone){
        return 0;
    }
    const int from = form == 1 ? line.first_level : line.forms[form - 1].level;
    return oak_battles(part, line, from, line.forms[form].level);
}

int oak_battles_total(const OakPart& part, int starter, OakVersion version){
    int ret = 0;
    for (const OakLine& line : part.lines){
        //  (The starter has all its forms before the first gym.)
        if (!in_game(line, starter, version) || (line.starter >= 0 && &part != &oak_challenge_parts().front())){
            continue;
        }
        for (size_t f = 1; f < line.forms.size(); f++){
            ret += oak_battles_for(part, line, f);
        }
    }
    return ret;
}

std::string oak_duration(int battles){
    const int minutes = (int)((int64_t)std::max(0, battles) * OAK_SECONDS_PER_BATTLE / 60);
    if (minutes < 60){
        return std::to_string(minutes) + " min";
    }
    if (minutes < 600){
        return std::to_string(minutes / 60) + " h " + std::to_string(minutes % 60) + " min";
    }
    return std::to_string((minutes + 30) / 60) + " h";
}



//  ---- What the program knows

OakStatus oak_first_status(const std::string& slug){
    return slug == "wigglytuff" || slug == "clefable" ? OakStatus::SKIP : OakStatus::TODO;
}

OakStatus OakTable::get(const std::string& slug) const{
    auto iter = m_status.find(slug);
    return iter == m_status.end() ? OakStatus::TODO : iter->second;
}
bool OakTable::set(const std::string& slug, OakStatus status){
    if (get(slug) == status){
        return false;
    }
    m_status[slug] = status;
    return true;
}

std::vector<std::string> oak_seen(const OakPart& part, OakTable& table, const std::string& slug){
    std::vector<std::string> ret;
    size_t l = 0;
    size_t form = 0;
    if (!oak_find(part, slug, l, form)){
        return ret;
    }
    const OakLine& line = part.lines[l];
    for (size_t f = 0; f <= form; f++){
        if (f == 0 && form > 0 && line.later_forms_wild){
            //  A METAPOD of the forest was never a CATERPIE of the player's.
            continue;
        }
        if (!table.had(line.forms[f].slug)){
            table.set(line.forms[f].slug, f == 0 ? OakStatus::CAUGHT : OakStatus::EVOLVED);
            ret.emplace_back(line.forms[f].slug);
        }
    }
    return ret;
}

std::vector<std::string> oak_missing(const OakPart& part, const OakState& state){
    std::vector<std::string> ret;
    for (const std::string& slug : oak_species(part, state.starter, state.version)){
        if (!state.table.had(slug)){
            ret.push_back(slug);
        }
    }
    return ret;
}

std::vector<std::string> oak_missing_before(const OakState& state){
    std::vector<std::string> ret;
    for (size_t p = 0; p < state.part; p++){
        for (const std::string& slug : oak_missing(oak_challenge_parts()[p], state)){
            size_t line = 0;
            size_t form = 0;
            if (!oak_find(oak_challenge_parts()[state.part], slug, line, form) &&
                std::find(ret.begin(), ret.end(), slug) == ret.end()
            ){
                ret.push_back(slug);
            }
        }
    }
    return ret;
}

bool oak_gym_wanted(const OakState& state){
    return state.part < state.until || state.gym == OakGym::TO_DO;
}

int oak_to_trade(const OakPart& part, const OakState& state, const std::string& slug){
    int ret = 0;
    for (size_t s = state.stage; s < part.stages.size(); s++){
        for (const OakPlace& place : part.stages[s].places){
            if (place.source == OakSource::TRADE && slug == place.give && !state.table.had(place.species[0])){
                ret++;
            }
        }
    }
    return ret;
}


namespace{

//  The next form that this one can still bring to the table. 0: none.
size_t next_missing(const OakLine& line, size_t form, const OakState& state){
    for (size_t f = form + 1; f < line.forms.size(); f++){
        if (line.forms[f].stone && state.no_stone){
            break;
        }
        if (!state.table.had(line.forms[f].slug)){
            return f;
        }
    }
    return 0;
}

int count_in(const std::vector<OakMember>& members, const std::string& slug){
    return (int)std::count_if(members.begin(), members.end(), [&](const OakMember& member){
        return member.slug == slug;
    });
}

//  A Pokemon that can bring its line further.
struct Body{
    bool found = false;
    size_t index = 0;       //  in the list
    size_t line = 0;
    size_t form = 0;
    size_t missing = 0;     //  the next form it can bring
    int battles = 0;        //  until then
};
//  The one of the list that is there with the fewest battles. "line" < 0: of
//  any line.
Body best_body(
    const OakPart& part, const OakState& state, const std::vector<OakMember>& list, int of_line
){
    Body ret;
    for (size_t i = 0; i < list.size(); i++){
        Body body;
        if (!oak_find(part, list[i].slug, body.line, body.form)){
            continue;
        }
        if (of_line >= 0 && body.line != (size_t)of_line){
            continue;
        }
        const OakLine& line = part.lines[body.line];
        body.missing = next_missing(line, body.form, state);
        if (body.missing == 0){
            continue;
        }
        body.found = true;
        body.index = i;
        if (line.forms[body.form + 1].stone){
            body.battles = 0;       //  At once.
        }else{
            const int level = list[i].level > 0 ? list[i].level : line.first_level;
            const OakForm& goal = line.forms[line.forms[body.missing].stone ? body.missing - 1 : body.missing];
            body.battles = std::max(1, oak_battles(part, line, level, goal.level));
        }
        if (!ret.found || body.battles < ret.battles){
            ret = body;
        }
    }
    return ret;
}

//  The party slot whose Pokemon is not needed any more, to make room (1: the
//  first). 0: none. One that is not of this challenge only when there is no
//  other.
int spare_slot(const OakPart& part, const OakState& state){
    int other = 0;
    for (size_t i = 1; i < state.party.size(); i++){
        const std::string& slug = state.party[i].slug;
        size_t line = 0;
        size_t form = 0;
        if (slug.empty()){
            continue;
        }
        if (oak_to_trade(part, state, slug) > 0){
            continue;
        }
        if (!oak_find(part, slug, line, form)){
            other = (int)i + 1;
            continue;
        }
        if (part.lines[line].starter < 0 && next_missing(part.lines[line], form, state) == 0){
            return (int)i + 1;
        }
    }
    return other;
}

std::string name_list(const OakPart& part, const std::vector<std::string>& species){
    std::string ret;
    for (const std::string& slug : species){
        ret += (ret.empty() ? "" : ", ") + std::string(oak_name(part, slug));
    }
    return ret;
}

}


int oak_battles_left(const OakPart& part, const OakState& state){
    int ret = 0;
    for (size_t l = 0; l < part.lines.size(); l++){
        const OakLine& line = part.lines[l];
        if (!in_game(line, state.starter, state.version)){
            continue;
        }
        //  The level of the last form that is missing, and how far the line is.
        size_t last = 0;
        size_t had = 0;
        for (size_t f = 1; f < line.forms.size(); f++){
            if (state.table.had(line.forms[f].slug)){
                if (last == 0){
                    had = f;
                }
            }else{
                last = line.forms[f].stone ? f - 1 : f;
            }
        }
        if (last == 0 || last <= had){
            continue;
        }
        int level = std::max(line.first_level, line.forms[had].level);
        for (const std::vector<OakMember>* list : {&state.party, &state.boxes}){
            const Body body = best_body(part, state, *list, (int)l);
            if (body.found){
                level = std::max(line.first_level, (*list)[body.index].level);
                break;
            }
        }
        ret += oak_battles(part, line, level, line.forms[last].level);
    }
    return ret;
}

std::string oak_left_text(const OakPart& part, const OakState& state){
    const size_t species = oak_missing(part, state).size();
    if (species == 0){
        if (oak_gym_wanted(state)){
            return std::string("Every species is registered: only ") + part.gym_leader + " is left";
        }
        return "Nothing left: every species is registered";
    }
    const int battles = oak_battles_left(part, state);
    return std::to_string(species) + " species left, about " + std::to_string(battles) + " battles (" +
        oak_duration(battles) + ")";
}



//  ---- What to do next

int oak_starter_in(const OakPart& part, const std::vector<OakMember>& party){
    int ret = -1;
    int level = -1;
    for (const OakMember& member : party){
        size_t line = 0;
        size_t form = 0;
        if (!oak_find(part, member.slug, line, form) || part.lines[line].starter < 0){
            continue;
        }
        if (ret < 0 || member.level > level){
            ret = part.lines[line].starter;
            level = member.level;
        }
    }
    return ret;
}

namespace{

//  One of these went in a trade: the one that came for it is there.
bool traded_away(const OakState& state, const std::string& slug){
    for (const OakPart& part : oak_challenge_parts()){
        for (const OakStage& stage : part.stages){
            for (const OakPlace& place : stage.places){
                if (place.source != OakSource::TRADE || slug != place.give){
                    continue;
                }
                if (count_in(state.party, place.species[0]) + count_in(state.boxes, place.species[0]) > 0){
                    return true;
                }
            }
        }
    }
    return false;
}

}

std::vector<std::string> oak_unproven(const OakPart& part, const OakState& state){
    //  The furthest form of each line that is there.
    std::vector<int> there(part.lines.size(), -1);
    auto look = [&](const std::vector<OakMember>& members){
        for (const OakMember& member : members){
            size_t line = 0;
            size_t form = 0;
            if (oak_find(part, member.slug, line, form)){
                there[line] = std::max(there[line], (int)form);
            }
        }
    };
    look(state.party);
    if (state.boxes_known){
        look(state.boxes);
    }
    std::vector<std::string> ret;
    for (size_t l = 0; l < part.lines.size(); l++){
        const OakLine& line = part.lines[l];
        if (line.starter >= 0 && line.starter != state.starter){
            continue;
        }
        for (size_t f = (size_t)(there[l] + 1); f < line.forms.size(); f++){
            const OakStatus status = state.table.get(line.forms[f].slug);
            if (status != OakStatus::TODO && status != OakStatus::SKIP && !traded_away(state, line.forms[f].slug)){
                ret.emplace_back(line.forms[f].slug);
            }
        }
    }
    return ret;
}

OakNext oak_next(const OakPart& part, const OakState& state){
    OakNext next;
    const OakStage& stage = part.stages[state.stage];
    const bool last_stage = state.stage + 1 >= part.stages.size();
    const std::vector<std::string> missing = oak_missing(part, state);
    if (missing.empty() && !oak_gym_wanted(state)){
        next.what = OakDo::DONE;
        return next;
    }

    //  The starter leads: it is the strong one, and the walks go past wild
    //  Pokemon.
    int starter_line = -1;
    int starter_slot = 0;
    for (size_t l = 0; l < part.lines.size(); l++){
        if (part.lines[l].starter >= 0 && part.lines[l].starter == state.starter){
            starter_line = (int)l;
        }
    }
    for (size_t i = 0; i < state.party.size(); i++){
        size_t line = 0;
        size_t form = 0;
        if (oak_find(part, state.party[i].slug, line, form) && (int)line == starter_line &&
            (starter_slot == 0 || state.party[i].level > state.party[(size_t)starter_slot - 1].level)
        ){
            starter_slot = (int)i + 1;
        }
    }
    if (starter_slot == 0){
        next.why = std::string("The starter is not in the party.");
        return next;
    }
    if (starter_slot != 1){
        next.what = OakDo::SWAP;
        next.slot = starter_slot;
        return next;
    }
    if (missing.empty()){
        next.what = last_stage ? OakDo::GYM : OakDo::WAY;
        return next;
    }

    //  First everything is caught, while the starter is weak enough to take
    //  some HP without making them faint.
    std::vector<std::string> to_catch;
    std::vector<std::string> more;      //  Of these another one.
    size_t wild = 0;
    int catches = 0;
    size_t gift = stage.places.size();
    bool look = false;
    std::set<std::string> seen;
    for (size_t p = 0; p < stage.places.size(); p++){
        const OakPlace& place = stage.places[p];
        if (place.source == OakSource::GIFT && gift == stage.places.size() && !state.table.had(place.species[0])){
            gift = p;
        }
        if (place.source != OakSource::GRASS){
            continue;
        }
        for (const std::string& slug : place.species){
            size_t l = 0;
            size_t form = 0;
            const bool listed = oak_find(part, slug, l, form);
            if ((listed && !in_game(part.lines[l], state.starter, state.version)) || !seen.insert(slug).second){
                continue;
            }
            const int trade = oak_to_trade(part, state, slug);
            wild += listed ? 1 : 0;
            if (listed && !state.table.had(slug)){
                to_catch.push_back(slug);
                catches += 1 + trade;
                continue;
            }
            if (trade == 0){
                continue;
            }
            //  One goes in a trade. And one stays, when it is still to evolve.
            const int needed = trade + (listed && next_missing(part.lines[l], 0, state) != 0 ? 1 : 0);
            int there = count_in(state.party, slug);
            if (there >= needed){
                continue;
            }
            if (!state.boxes_known){
                look = has_segment(stage.pc_segment);
                continue;
            }
            there += count_in(state.boxes, slug);
            if (there < needed){
                to_catch.push_back(slug);
                more.push_back(slug);
                catches += needed - there;
            }
        }
    }
    if (!to_catch.empty() && state.can_buy && has_segment(stage.balls_segment)){
        const bool fresh = to_catch.size() == wild && !state.bought;
        if (state.no_balls || fresh){
            if (has_segment(stage.money_segment) && !state.earned){
                next.what = OakDo::EARN;
                return next;
            }
            next.what = OakDo::BUY;
            next.count = stage.balls_each * catches + 1;
            next.keep = gift < stage.places.size() ? OAK_GIFT_PRICE : 0;
            return next;
        }
    }
    if (gift < stage.places.size()){
        next.what = OakDo::GIFT;
        next.place = gift;
        next.slug = stage.places[gift].species[0];
        return next;
    }
    if (!to_catch.empty()){
        if (state.no_balls){
            next.why = "There is no Poke Ball left, and still to catch: " + name_list(part, to_catch) +
                ". Put more balls in the bag (see the page), then start again.";
            return next;
        }
        for (size_t p = 0; p < stage.places.size(); p++){
            const OakPlace& place = stage.places[p];
            if (place.source != OakSource::GRASS){
                continue;
            }
            for (const std::string& slug : place.species){
                if (std::find(to_catch.begin(), to_catch.end(), slug) != to_catch.end()){
                    next.species.push_back(slug);
                }
                if (std::find(more.begin(), more.end(), slug) != more.end()){
                    next.more.push_back(slug);
                }
            }
            if (!next.species.empty()){
                next.what = OakDo::CATCH;
                next.place = p;
                return next;
            }
        }
    }
    if (look){
        next.what = OakDo::LOOK_IN_PC;
        return next;
    }

    //  No training here: on to where there is.
    if (!has_segment(stage.training_segment) && !last_stage){
        next.what = OakDo::WAY;
        return next;
    }

    auto train = [&](const Body& body){
        const OakLine& line = part.lines[body.line];
        const int level = state.party[body.index].level;
        next.what = line.forms[body.form + 1].stone ? OakDo::STONE : OakDo::TRAIN;
        next.slot = (int)body.index + 1;
        next.line = body.line;
        next.slug = state.party[body.index].slug;
        //  (It did not evolve when it got there: it does at the next level.)
        next.level = std::max(line.forms[body.form + 1].level, level + 1);
    };

    //  A stone takes no battles.
    const Body shortest = best_body(part, state, state.party, -1);
    if (shortest.found && part.lines[shortest.line].forms[shortest.form + 1].stone){
        train(shortest);
        return next;
    }

    const bool trains = has_segment(stage.training_segment);
    const int spare = trains && state.party.size() >= 6 ? spare_slot(part, state) : 0;

    //  The trades. They take the last one of the party.
    for (size_t p = 0; p < stage.places.size(); p++){
        const OakPlace& place = stage.places[p];
        if (place.source != OakSource::TRADE || state.table.had(place.species[0]) || state.party.size() < 6){
            continue;
        }
        const std::string give = place.give;
        size_t l = 0;
        size_t form = 0;
        const int needed = 1 + (oak_find(part, give, l, form) && next_missing(part.lines[l], 0, state) != 0 ? 1 : 0);
        const int in_party = count_in(state.party, give);
        const int in_boxes = state.boxes_known ? count_in(state.boxes, give) : 0;
        if (in_party + in_boxes < needed){
            if (!state.boxes_known){
                next.what = OakDo::LOOK_IN_PC;
                return next;
            }
            continue;       //  The end says so.
        }
        next.slug = give;
        next.place = p;
        if (in_party > 0){
            next.what = OakDo::TRADE;
            for (size_t i = 1; i < state.party.size(); i++){
                if (state.party[i].slug == give){
                    next.slot = (int)i + 1;
                }
            }
            return next;
        }
        if (spare > 0){
            next.what = OakDo::TAKE_OUT;
            next.slot = spare;
            return next;
        }
    }

    //  The starter up to its second form: it fights for the weak ones.
    if (trains){
        const std::vector<OakMember> lead{state.party[0]};
        const Body body = best_body(part, state, lead, starter_line);
        if (body.found && body.form == 0){
            train(body);
            return next;
        }
    }

    //  One that is in a box, as soon as a place in the party is free for it.
    if (spare > 0){
        Body best;
        bool unknown = false;
        for (size_t l = 0; l < part.lines.size(); l++){
            const OakLine& line = part.lines[l];
            if (!in_game(line, state.starter, state.version) || next_missing(line, 0, state) == 0 ||
                best_body(part, state, state.party, (int)l).found
            ){
                continue;
            }
            if (!state.boxes_known){
                unknown = true;
                continue;
            }
            const Body body = best_body(part, state, state.boxes, (int)l);
            if (body.found && (!best.found || body.battles < best.battles)){
                best = body;
            }
        }
        if (best.found){
            next.what = OakDo::TAKE_OUT;
            next.slot = spare;
            next.line = best.line;
            next.slug = state.boxes[best.index].slug;
            return next;
        }
        if (unknown && has_segment(stage.pc_segment)){
            next.what = OakDo::LOOK_IN_PC;
            return next;
        }
    }

    //  Then the shortest way to one more species.
    if (trains && shortest.found){
        train(shortest);
        return next;
    }

    //  What is left, and why.
    std::vector<std::string> first;
    std::vector<std::string> stones;
    std::vector<std::string> others;
    for (const std::string& slug : missing){
        size_t l = 0;
        size_t form = 0;
        oak_find(part, slug, l, form);
        (form == 0 ? first : part.lines[l].forms[form].stone && state.no_stone ? stones : others).push_back(slug);
    }
    if (!trains && !others.empty()){
        next.why = std::string("The program does not train around ") + stage.town + ". ";
    }
    if (!first.empty()){
        next.why += "Not to be had from here any more: " + name_list(part, first) + ". ";
    }
    if (!stones.empty()){
        next.why += "There is no Moon Stone in the bag for: " + name_list(part, stones) + ". ";
    }
    if (!others.empty()){
        next.why += "Nothing in the party can still become: " + name_list(part, others) + ". ";
    }
    next.why += others.empty()
        ? "Get it by hand, or set its row to \"Skip\". Then start again."
        : "Take its earlier form out of the PC by hand (or catch another one), then start again.";
    return next;
}


bool oak_hit_is_safe(const OakPart& part, const OakPlace& place, const std::string& starter, int level, int attack){
    if (level <= 0 || attack <= 0){
        return false;
    }
    size_t l = 0;
    size_t form = 0;
    if (!oak_find(part, starter, l, form)){
        return false;
    }
    //  TACKLE 35, SCRATCH 40: the weakest move is never worth more than that.
    const int power = part.lines[l].starter == 2 ? 40 : 35;
    for (const std::string& slug : place.species){
        const AutoStoryDex::SpeciesInfo* info = nullptr;
        for (const AutoStoryDex::SpeciesInfo& each : AutoStoryDex::species()){
            if (slug == each.slug){
                info = &each;
                break;
            }
        }
        if (info == nullptr){
            return false;
        }
        //  The weakest one there: no individual values.
        const int foe = place.lowest_level;
        const int hp = 2 * info->hp * foe / 100 + foe + 10;
        const int defense = 2 * info->defense * foe / 100 + 5;
        const int damage = (2 * level / 5 + 2) * power * attack / defense / 50 + 2;
        if (damage >= hp){
            return false;
        }
    }
    return true;
}



//  ---- The session

int oak_heal_every(const OakLine& line, int level){
    if (level < line.alone_from || level >= 16){
        return 28;      //  (Below "alone_from" the starter fights, and it has more attacks.)
    }
    return level < 10 ? 12 : 16;
}

std::string oak_end_text(OakEnd end){
    switch (end){
    case OakEnd::DONE:          return "Every species of this part is registered.";
    case OakEnd::BUTTON:        return "Stopped with the button.";
    case OakEnd::SHINY:         return "Stopped: a shiny Pokemon was caught.";
    case OakEnd::STUCK:         return "Stopped.";
    case OakEnd::LOSSES:        return "Stopped: the party fainted again and again.";
    case OakEnd::NO_STARTER:    return "Stopped: no starter was found in the party.";
    }
    return "";
}

std::string oak_summary(const OakState& state, OakEnd end, const std::string& why){
    const OakPart& part = oak_challenge_parts()[state.part];
    std::string ret = oak_end_text(end);
    if (!why.empty()){
        ret += " " + why;
    }
    if (end == OakEnd::NO_STARTER){
        return ret;
    }
    std::vector<std::string> had;
    std::vector<std::string> skipped;
    std::vector<std::string> missing = oak_missing_before(state);
    std::set<std::string> seen;
    for (size_t p = 0; p <= state.part; p++){
        for (const std::string& slug : oak_species(oak_challenge_parts()[p], state.starter, state.version)){
            if (!seen.insert(slug).second){
                continue;       //  (The starter is in every part.)
            }
            if (state.table.get(slug) == OakStatus::SKIP){
                skipped.push_back(slug);
            }else if (state.table.had(slug)){
                had.push_back(slug);
            }
        }
    }
    for (const std::string& slug : oak_missing(part, state)){
        missing.push_back(slug);
    }
    if (state.gym == OakGym::BEATEN){
        ret += std::string(" ") + part.gym_leader + " is beaten. The player stands in front of the nurse of " +
            part.gym_town + ".";
    }else if (state.gym == OakGym::NO_BATTLE){
        ret += std::string(" There was no battle with ") + part.gym_leader +
            ": beaten before? The player stands in front of the nurse of " + part.gym_town + ".";
    }
    if (!had.empty()){
        ret += " Registered (" + std::to_string(had.size()) + "): " + name_list(part, had) + ".";
    }
    if (!skipped.empty()){
        ret += " Skipped: " + name_list(part, skipped) + ".";
    }
    if (!missing.empty()){
        ret += " Still to do: " + name_list(part, missing) + ". " + oak_left_text(part, state) + ".";
    }
    return ret;
}


OakSession::OakSession(OakChallengeIO& io, OakState& state, const OakRules& rules)
    : m_io(io)
    , m_state(state)
    , m_rules(rules)
    , m_may_buy(state.can_buy)
{}

const OakPart& OakSession::part() const{
    return oak_challenge_parts()[m_state.part];
}
const OakStage& OakSession::stage() const{
    return part().stages[m_state.stage];
}

void OakSession::to_stage(size_t part, size_t stage){
    m_changed |= part != m_state.part || stage != m_state.stage;
    m_state.part = part;
    m_state.stage = stage;
    //  A town with a Mart of its own, and money from the way.
    m_state.can_buy = m_may_buy;
    m_state.bought = false;
    m_state.earned = false;
    m_balls_bought = 0;
    m_empty_purchases = 0;
    m_empty_trips = 0;
}

//  Where the player stands decides. There are several stages in Cerulean City:
//  there it is the first one from the state's own on.
bool OakSession::find_stage(){
    const std::string town = m_io.town();
    std::vector<std::pair<size_t, size_t>> stages;
    size_t own = 0;
    const std::vector<OakPart>& parts = oak_challenge_parts();
    for (size_t p = 0; p < parts.size(); p++){
        for (size_t s = 0; s < parts[p].stages.size(); s++){
            if (p == m_state.part && s == m_state.stage){
                own = stages.size();
            }
            stages.emplace_back(p, s);
        }
    }
    std::rotate(stages.begin(), stages.begin() + (std::ptrdiff_t)own, stages.end());
    for (const auto& [p, s] : stages){
        if (town.empty() || town != parts[p].stages[s].town){
            continue;
        }
        if (p > m_state.until){
            m_why = "The player stands in front of the nurse of " + town + ". That is past the end that was "
                "chosen: " + parts[m_state.until].title + ". Choose a later end (\"How far\"), or go back.";
            return false;
        }
        if (p != m_state.part || s != m_state.stage){
            to_stage(p, s);
            m_io.say("The player is in " + town + ". Going on from there: " + stage().where + ".");
        }
        return true;
    }
    m_why = "The player has to stand in front of the nurse of one of the towns of the challenge (see the page).";
    return false;
}

OakEnd OakSession::run(){
    m_io.begin();
    m_battles_saved = m_io.battles();
    m_trained_since = m_battles_saved;
    if (!find_stage()){
        return OakEnd::STUCK;
    }

    OakEnd end = OakEnd::STUCK;
    bool go_on = true;
    while (go_on){
        try{
            go_on = step(end);
        }catch (const OakLost& lost){
            //  At the nurse, healed. Which Pokemon is in front is not known: the
            //  one that trained may still be there.
            m_counts.losses++;
            m_losses_in_row++;
            m_quick_losses = m_io.battles() - m_battles_at_loss <= (uint64_t)QUICK_LOSS_BATTLES ? m_quick_losses + 1 : 1;
            m_battles_at_loss = m_io.battles();
            m_party_known = false;
            take(lost.trip);
            m_io.say("The party fainted. Going on from the nurse.");
            if (m_changed || lost.trip.shiny){
                commit(true);
            }
            if (m_losses_in_row >= MOST_LOSSES || m_quick_losses >= MOST_QUICK_LOSSES){
                end = OakEnd::LOSSES;
                go_on = false;
            }
        }
        if (m_shiny){
            m_shiny = false;
            commit(true);
            if (m_rules.stop_at_shiny){
                end = OakEnd::SHINY;
                go_on = false;
            }
        }
        m_io.progress();
    }
    if (m_io.battles() != m_battles_saved){
        commit(true);
    }else if (m_changed){
        //  Only what the party showed. The game may not have that in its save
        //  yet: it came on a trip that ended with an error.
        commit(true);
    }
    m_io.progress();
    return end;
}

void OakSession::commit(bool always){
    if (!m_rules.save){
        if (m_changed){
            m_io.store(m_state);
            m_changed = false;
        }
        return;
    }
    if (!always && m_io.battles() - m_battles_saved < (uint64_t)std::max(1, m_rules.save_every)){
        return;
    }
    //  (The table goes with the game's save: a console that is turned off
    //  loses the same in both.)
    m_io.save(m_state);
    m_battles_saved = m_io.battles();
    m_changed = false;
}

void OakSession::own(const std::string& slug, bool gained){
    for (size_t p = 0; p <= m_state.until; p++){
        for (const std::string& each : oak_seen(oak_challenge_parts()[p], m_state.table, slug)){
            m_changed = true;
            if (!gained && each != m_gift){
                m_io.say(std::string(oak_name(part(), each)) + ": the player has it already.");
                continue;
            }
            m_losses_in_row = 0;
            m_quick_losses = 0;
            if (m_state.table.get(each) == OakStatus::CAUGHT){
                m_counts.caught++;
            }else{
                m_counts.evolved++;
            }
        }
    }
}

void OakSession::take(const OakTrip& trip){
    for (const std::string& slug : trip.caught){
        size_t line = 0;
        size_t form = 0;
        if (oak_find(part(), slug, line, form)){
            const OakVersion version = part().lines[line].version;
            if (version != OakVersion::BOTH && version != m_state.version){
                //  The one tells the other's place in the table.
                m_io.say(
                    std::string(oak_name(part(), slug)) + " lives here: the game is " + oak_version_name(version) + "."
                );
                m_state.version = version;
                m_changed = true;
            }
        }
        own(slug, true);
    }
    for (const std::string& slug : trip.owned){
        own(slug, false);
    }
    if (!trip.caught.empty() || trip.shiny){
        //  In the party, or in a box when the party was full.
        m_party_known = false;
        m_state.boxes_known = false;
        m_state.boxes.clear();
    }
    m_state.no_balls |= trip.no_balls;
    m_shiny |= trip.shiny;
}

void OakSession::read_party(){
    for (int look = 0; look < 3; look++){
        m_state.party = m_io.read_party();
        m_state.starter = oak_starter_in(part(), m_state.party);
        if (m_state.starter >= 0){
            break;
        }
    }
    if (m_state.starter < 0){
        return;
    }
    for (const OakMember& member : m_state.party){
        own(member.slug, false);
    }
    m_party_known = true;
}

//  The table is of another game (a new one was started since), or of a save that
//  this one is behind: it would leave out what is not there, and go to the gym
//  leader too soon.
void OakSession::check_table(){
    auto not_there = [&]{
        std::vector<std::string> ret;
        for (size_t p = 0; p <= m_state.until; p++){
            for (const std::string& slug : oak_unproven(oak_challenge_parts()[p], m_state)){
                if (std::find(ret.begin(), ret.end(), slug) == ret.end()){
                    ret.push_back(slug);
                }
            }
        }
        return ret;
    };
    if (not_there().empty()){
        return;
    }
    if (!m_state.boxes_known){
        if (!has_segment(stage().pc_segment)){
            //  (Asked again where there are walks to a PC.)
            m_table_checked = false;
            return;
        }
        m_io.say("The table has more than the party shows. To the PC: is the rest in a box?");
        look_in_pc();
    }
    const std::vector<std::string> unproven = not_there();
    if (unproven.empty()){
        return;
    }
    for (const std::vector<OakMember>* members : {&m_state.party, &m_state.boxes}){
        for (const OakMember& member : *members){
            if (member.slug.empty()){
                m_io.say(
                    "In the table, but not found: " + name_list(part(), unproven) + ". One name could not be read, so "
                    "the table stays as it is."
                );
                return;
            }
        }
    }
    for (const std::string& slug : unproven){
        m_state.table.set(slug, OakStatus::TODO);
    }
    m_changed = true;
    m_io.say(
        "Neither in the party nor in the PC, so the table was not of this save: " + name_list(part(), unproven) +
        ". Back to \"To do\"."
    );
}

void OakSession::look_in_pc(){
    m_state.boxes = m_io.look_in_pc(stage());
    m_state.boxes_known = true;
    for (const OakMember& member : m_state.boxes){
        own(member.slug, false);
    }
}

bool OakSession::step(OakEnd& end){
    if (!m_party_known){
        read_party();
        if (!m_party_known){
            end = OakEnd::NO_STARTER;
            return false;
        }
    }
    if (!m_table_checked){
        m_table_checked = true;
        check_table();
    }
    const OakNext next = oak_next(part(), m_state);
    if (next.what != OakDo::DONE && next.what != OakDo::STUCK && m_io.stop_wanted()){
        end = OakEnd::BUTTON;
        return false;
    }

    std::vector<OakMember>& party = m_state.party;
    switch (next.what){
    case OakDo::DONE:
        end = OakEnd::DONE;
        return false;

    case OakDo::STUCK:
        end = OakEnd::STUCK;
        m_why = next.why;
        return false;

    case OakDo::SWAP:{
        m_io.say("The starter goes to the front of the party.");
        m_io.swap(1, next.slot);
        const OakMember front = m_io.read_slot(1);
        if (front.slug == party[(size_t)next.slot - 1].slug){
            std::swap(party[0], party[(size_t)next.slot - 1]);
            m_mix_ups = 0;
            return true;
        }
        m_party_known = false;
        if (++m_mix_ups >= 3){
            end = OakEnd::STUCK;
            m_why = "The starter did not come to the front of the party.";
            return false;
        }
        return true;
    }

    case OakDo::EARN:
        m_io.say("A trip for money first: it buys the Poke Balls.");
        m_io.trip(stage().money_segment, party[0]);
        m_state.earned = true;
        m_party_known = false;
        commit(true);
        return true;

    case OakDo::BUY:{
        m_io.say("To the Mart for " + std::to_string(next.count) + " Poke Balls.");
        const OakPurchase purchase = m_io.buy_balls(stage(), next.count, next.keep);
        const int bought = purchase.bought >= 0 ? purchase.bought : next.count;
        m_state.bought = true;
        m_balls_bought += bought;
        if (bought > 0){
            m_state.no_balls = false;
            m_empty_purchases = 0;
        }else{
            m_empty_purchases++;
        }
        //  (Fewer than asked for, with money left: a press was not taken. The
        //  next time that the bag is empty, it buys again.)
        if ((purchase.money >= 0 && purchase.money < OAK_BALL_PRICE + next.keep) ||
            m_empty_purchases >= MOST_EMPTY_PURCHASES || m_balls_bought >= MOST_BALLS
        ){
            m_state.can_buy = false;
        }
        m_io.say(
            purchase.bought >= 0
                ? "Bought " + std::to_string(bought) + " Poke Balls."
                : std::string("Bought Poke Balls (the money was not read: maybe fewer).")
        );
        if (bought > 0){
            commit(true);
        }
        return true;
    }

    case OakDo::CATCH:{
        const OakPlace& place = stage().places[next.place];
        m_io.say(
            std::string("Catching on ") + place.name + ": " + name_list(part(), next.species) + ". " +
            oak_left_text(part(), m_state) + "."
        );
        const OakTrip trip = m_io.catch_at(place, next.species, next.more, party[0]);
        take(trip);
        if (trip.caught.empty() && trip.owned.empty() && !trip.no_balls){
            m_empty_trips++;
            if (m_empty_trips >= MOST_EMPTY_TRIPS){
                end = OakEnd::STUCK;
                m_why = "Nothing was caught on " + std::to_string(m_empty_trips) + " trips to " + place.name +
                    " in a row. Still to catch there: " + name_list(part(), next.species) + ".";
                return false;
            }
        }else{
            m_empty_trips = 0;
        }
        if (m_changed){
            commit(true);
        }
        return true;
    }

    case OakDo::GIFT:{
        const OakPlace& place = stage().places[next.place];
        m_io.say(std::string("To get ") + oak_name(part(), next.slug) + " (" + place.name + ").");
        m_gift = next.slug;
        m_io.trip(place.segment, party[0]);
        read_party();
        if (!m_state.table.had(next.slug)){
            //  The party was full: it is in a box.
            m_state.boxes_known = false;
            look_in_pc();
        }
        m_gift.clear();
        if (m_state.table.had(next.slug)){
            m_empty_gifts = 0;
            commit(true);
            return true;
        }
        if (++m_empty_gifts >= MOST_EMPTY_GIFTS){
            end = OakEnd::STUCK;
            m_why = std::string(oak_name(part(), next.slug)) + " (" + place.name + ") is neither in the party nor in "
                "the PC. Was there enough money? Get it by hand, then start again.";
            return false;
        }
        return true;
    }

    case OakDo::TRADE:{
        const OakPlace& place = stage().places[next.place];
        const std::string get = place.species[0];
        m_io.say(
            std::string("To trade ") + oak_name(part(), next.slug) + " for " + oak_name(part(), get) + "."
        );
        switch (bring_to_last(next.slot, std::string(oak_name(part(), next.slug)) + " for the trade")){
        case 0:     return true;
        case -1:    end = OakEnd::STUCK; return false;
        default:    break;
        }
        m_io.trade(place, next.slug, get, party[0]);
        own(get, true);
        m_party_known = false;
        commit(true);
        return true;
    }

    case OakDo::STONE:{
        const std::string before = party[(size_t)next.slot - 1].slug;
        m_io.say(std::string("A Moon Stone for ") + oak_name(part(), before) + ".");
        if (!m_io.use_stone(next.slot)){
            m_io.say("There is no Moon Stone in the bag.");
            m_state.no_stone = true;
            return true;
        }
        OakMember now;
        for (int look = 0; look < 3 && now.slug.empty(); look++){
            now = m_io.read_slot(next.slot);
        }
        if (now.slug.empty() || now.slug == before){
            //  (One more try: the next one is out of the bag.)
            m_party_known = false;
            if (++m_mix_ups >= 3){
                end = OakEnd::STUCK;
                m_why = std::string(oak_name(part(), before)) + " did not evolve with a Moon Stone.";
                return false;
            }
            return true;
        }
        m_mix_ups = 0;
        party[(size_t)next.slot - 1] = now;
        own(now.slug, true);
        m_io.say(std::string(oak_name(part(), before)) + " evolved: " + oak_name(part(), now.slug) + ".");
        commit(true);
        return true;
    }

    case OakDo::WAY:
        if (m_changed || m_io.battles() != m_battles_saved){
            commit(true);
        }
        m_io.say(std::string(stage().way) + ".");
        m_io.way(stage(), party[0]);
        m_party_known = false;
        to_stage(m_state.part, m_state.stage + 1);
        m_io.say(std::string("The player is there: ") + stage().where + ".");
        commit(true);
        return true;

    case OakDo::TRAIN:
        if (!train(next)){
            end = OakEnd::STUCK;
            return false;
        }
        return true;

    case OakDo::LOOK_IN_PC:
        m_io.say("To the PC: looking for the ones that are in a box.");
        look_in_pc();
        return true;

    case OakDo::TAKE_OUT:{
        m_io.say(
            std::string("To the PC: ") + oak_name(part(), next.slug) + " comes out of the box, " +
            (party[(size_t)next.slot - 1].slug.empty() ? std::string("another one") : party[(size_t)next.slot - 1].slug) +
            " goes in."
        );
        //  What is in slot 6 goes into the box: it must be that one.
        switch (bring_to_last(
            next.slot, "The Pokemon that makes room for " + std::string(oak_name(part(), next.slug))
        )){
        case 0:     return true;
        case -1:    end = OakEnd::STUCK; return false;
        default:    break;
        }
        m_io.take_out(stage(), next.slug);
        for (size_t i = 0; i < m_state.boxes.size(); i++){
            if (m_state.boxes[i].slug == next.slug){
                std::swap(m_state.boxes[i], party[5]);
                break;
            }
        }
        //  (Its species and level as the party says.)
        m_party_known = false;
        commit(true);
        return true;
    }

    case OakDo::GYM:
        return gym(end);
    }
    return false;
}

//  The one in this slot into the last one of six. 1: it is there. 0: it is not,
//  and the party is to be read again. -1: that again and again.
int OakSession::bring_to_last(int slot, const std::string& who){
    std::vector<OakMember>& party = m_state.party;
    if (slot == 6){
        return 1;
    }
    m_io.swap(slot, 6);
    if (m_io.read_slot(6).slug != party[(size_t)slot - 1].slug){
        m_party_known = false;
        if (++m_mix_ups >= 3){
            m_why = who + " did not come to the last place of the party.";
            return -1;
        }
        return 0;
    }
    m_mix_ups = 0;
    std::swap(party[(size_t)slot - 1], party[5]);
    return 1;
}

bool OakSession::gym(OakEnd& end){
    const std::string leader = part().gym_leader;
    const std::string town = part().gym_town;
    const std::vector<std::string> before = oak_missing_before(m_state);
    if (!before.empty()){
        end = OakEnd::STUCK;
        m_why = "Every species that is to be had here is registered. But not these from before the last gym: " +
            name_list(part(), before) + ". Get them by hand, or set their rows to \"Skip\". Then start again, and it "
            "goes to " + leader + ".";
        return false;
    }
    if (m_changed || m_io.battles() != m_battles_saved){
        commit(true);
    }
    m_io.say("Every species is registered. To " + leader + " in " + town + ".");
    bool battle = false;
    try{
        battle = m_io.beat_leader(part(), m_state.party[0], m_rules.save);
    }catch (const OakLost&){
        //  Which nurse this is depends on where it happened.
        if (town == stage().town || m_io.town() == stage().town){
            throw;              //  Another try.
        }
        m_counts.losses++;
        end = OakEnd::STUCK;
        m_why = "The party fainted in " + town + ", in the battle with " + leader + ". The player stands in front of "
            "the nurse there. Beat " + leader + " by hand" +
            (m_state.part < m_state.until ? ", then start again there." : ".");
        return false;
    }
    m_io.say(battle ? leader + " is beaten." : "There was no battle with " + leader + ".");
    m_party_known = false;
    if (m_state.part < m_state.until){
        to_stage(m_state.part + 1, 0);
        m_io.say(std::string("The next part: ") + part().title + ".");
        commit(true);
        return true;
    }
    m_state.gym = battle ? OakGym::BEATEN : OakGym::NO_BATTLE;
    commit(true);
    end = OakEnd::DONE;
    return false;
}

bool OakSession::train(const OakNext& next){
    const OakLine& line = part().lines[next.line];
    const OakMember before = m_state.party[(size_t)next.slot - 1];
    const std::string name = oak_name(part(), before.slug);

    if (before.level <= 0){
        //  Only when the party was read: a look at it again.
        const OakMember again = m_io.read_slot(next.slot);
        if (again.slug != before.slug || again.level <= 0){
            m_why = "The level of " + name + " (party slot " + std::to_string(next.slot) + ") could not be read.";
            return false;
        }
        m_state.party[(size_t)next.slot - 1] = again;
        return true;
    }

    const std::string who = before.slug + std::to_string(next.slot);
    if (m_trained != who || m_trained_level != before.level){
        m_trained = who;
        m_trained_level = before.level;
        m_trained_since = m_io.battles();
        m_idle_trips = 0;
    }

    const bool shares = before.level < line.alone_from;
    m_io.say(
        "Training " + name + ": level " + std::to_string(before.level) + " of " + std::to_string(next.level) +
        (shares ? " (the starter fights for it). " : ". ") + oak_left_text(part(), m_state) + "."
    );
    const uint64_t battles = m_io.battles();
    const uint64_t evolved = m_counts.evolved;
    take(m_io.train(stage(), OakTraining{
        next.slot, before, &line, next.level, BATTLES_PER_TRIP, oak_heal_every(line, before.level), m_state.party[0]
    }));
    if (m_io.battles() == battles){
        m_idle_trips++;
    }

    OakMember now;
    for (int look = 0; look < 3; look++){
        now = m_io.read_slot(next.slot);
        if (!now.slug.empty() && now.level > 0){
            break;
        }
    }
    if (now.slug.empty() || now.level <= 0){
        m_why = "Party slot " + std::to_string(next.slot) + " (" + name + ") could not be read after the training.";
        return false;
    }
    size_t l = 0;
    size_t form = 0;
    if (!oak_find(part(), now.slug, l, form) || l != next.line){
        m_io.say("Party slot " + std::to_string(next.slot) + " has another Pokemon now: reading the party again.");
        m_party_known = false;
        if (++m_mix_ups >= 3){
            m_why = "The Pokemon in training was not in its place in the party (slot " + std::to_string(next.slot) + ").";
            return false;
        }
        return true;
    }
    m_mix_ups = 0;
    m_state.party[(size_t)next.slot - 1] = now;
    if (shares && next.slot != 1){
        //  The starter had its share of the experience, too.
        const OakMember starter = m_io.read_slot(1);
        size_t starter_line = 0;
        if (starter.level > 0 && oak_find(part(), starter.slug, starter_line, form) &&
            part().lines[starter_line].starter == m_state.starter
        ){
            m_state.party[0] = starter;
            own(starter.slug, true);
        }
    }
    if (now.level > before.level){
        m_losses_in_row = 0;
        m_quick_losses = 0;
    }
    if (now.slug != before.slug){
        own(now.slug, true);
        m_io.say(name + " evolved: " + oak_name(part(), now.slug) + " (level " + std::to_string(now.level) + ").");
        commit(true);
        return true;
    }

    size_t old_line = 0;
    size_t old_form = 0;
    if (oak_find(part(), before.slug, old_line, old_form) && old_form + 1 < line.forms.size() &&
        now.level >= line.forms[old_form + 1].level + 3
    ){
        m_why = name + " is at level " + std::to_string(now.level) + " and does not evolve. Is someone stopping it "
            "with B, or does it hold an Everstone?";
        return false;
    }
    const uint64_t enough = 3 * (uint64_t)oak_battles(part(), line, before.level, before.level + 1) + 150;
    if (now.level == before.level && (m_idle_trips >= 3 || m_io.battles() - m_trained_since > enough)){
        m_why = name + " (party slot " + std::to_string(next.slot) + ") stays at level " + std::to_string(now.level) + ".";
        return false;
    }
    commit(m_counts.evolved != evolved);
    return true;
}


}
}
}

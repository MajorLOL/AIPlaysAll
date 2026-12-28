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
 */

#include <algorithm>
#include <cmath>
#include <set>
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryDex.h"
#include "PokemonFRLG_OakChallenge_Data.h"
#include "PokemonFRLG_OakChallengeSession.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


//  ---- What a part of the challenge asks for

const std::vector<OakPart>& oak_challenge_parts(){
    static const std::vector<OakPart> parts{
        {
            "Before Brock",
            &OakChallengeData::story_PART1,
            {
                {0, true, {{"bulbasaur", "Bulbasaur", 0}, {"ivysaur", "Ivysaur", 16}, {"venusaur", "Venusaur", 32}}, 0, 8, false},
                {1, true, {{"squirtle", "Squirtle", 0}, {"wartortle", "Wartortle", 16}, {"blastoise", "Blastoise", 36}}, 0, 8, false},
                {2, true, {{"charmander", "Charmander", 0}, {"charmeleon", "Charmeleon", 16}, {"charizard", "Charizard", 36}}, 0, 9, false},

                {-1, true, {{"pidgey", "Pidgey", 0}, {"pidgeotto", "Pidgeotto", 18}, {"pidgeot", "Pidgeot", 36}}, 8, 3, false},
                {-1, false, {{"rattata", "Rattata", 0}, {"raticate", "Raticate", 20}}, 8, 3, false},
                {-1, false, {{"spearow", "Spearow", 0}, {"fearow", "Fearow", 20}}, 8, 4, false},
                {-1, false, {{"mankey", "Mankey", 0}, {"primeape", "Primeape", 28}}, 8, 3, false},
                //  (Weak to the end: they learn along until they are done.)
                {-1, false, {{"caterpie", "Caterpie", 0}, {"metapod", "Metapod", 7}, {"butterfree", "Butterfree", 10}}, 10, 4, true},
                {-1, false, {{"weedle", "Weedle", 0}, {"kakuna", "Kakuna", 7}, {"beedrill", "Beedrill", 10}}, 10, 4, true},
                {-1, false, {{"pikachu", "Pikachu", 0}}, 8, 3, false},
            },
            {
                {"ROUTE22", "Route 22", {"mankey", "spearow", "rattata"}, 2},
                {"ROUTE1", "Route 1", {"pidgey", "rattata"}, 2},
                {"FOREST", "Viridian Forest", {"caterpie", "weedle", "pikachu"}, 3},
            },
            "BALLS",
            "TRAIN",
            "PC",
            "GYM",
            "Brock",
            "Pewter City",
            29.95,
            14.80,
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

std::vector<std::string> oak_species(const OakPart& part, int starter){
    std::vector<std::string> ret;
    for (const OakLine& line : part.lines){
        if (line.starter >= 0 && line.starter != starter){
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
    return oak_find(part, slug, line, form) ? part.lines[line].forms[form].name : "?";
}

int64_t oak_exp(bool medium_slow, int level){
    if (level <= 1){
        return 0;
    }
    const int64_t n = level;
    return medium_slow
        ? 6 * n * n * n / 5 - 15 * n * n + 100 * n - 140
        : n * n * n;
}

int oak_battles(const OakPart& part, const OakLine& line, int from, int to){
    if (to <= from){
        return 0;
    }
    const int middle = std::clamp(line.alone_from, from, to);
    const double shared = (double)(oak_exp(line.medium_slow, middle) - oak_exp(line.medium_slow, from));
    const double alone = (double)(oak_exp(line.medium_slow, to) - oak_exp(line.medium_slow, middle));
    return (int)std::ceil(shared / part.exp_shared + alone / part.exp_alone);
}

int oak_battles_for(const OakPart& part, const OakLine& line, size_t form){
    if (form == 0 || form >= line.forms.size()){
        return 0;
    }
    const int from = form == 1 ? line.first_level : line.forms[form - 1].level;
    return oak_battles(part, line, from, line.forms[form].level);
}

int oak_battles_total(const OakPart& part, int starter){
    int ret = 0;
    for (const OakLine& line : part.lines){
        if (line.starter >= 0 && line.starter != starter){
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
    for (const std::string& slug : oak_species(part, state.starter)){
        if (!state.table.had(slug)){
            ret.push_back(slug);
        }
    }
    return ret;
}


namespace{

//  The next form that this one can still bring to the table. 0: none.
size_t next_missing(const OakLine& line, size_t form, const OakTable& table){
    for (size_t f = form + 1; f < line.forms.size(); f++){
        if (!table.had(line.forms[f].slug)){
            return f;
        }
    }
    return 0;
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
    const OakPart& part, const OakTable& table, const std::vector<OakMember>& list, int of_line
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
        body.missing = next_missing(line, body.form, table);
        if (body.missing == 0){
            continue;
        }
        body.found = true;
        body.index = i;
        const int level = list[i].level > 0 ? list[i].level : line.first_level;
        body.battles = std::max(1, oak_battles(part, line, level, line.forms[body.missing].level));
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
        if (!oak_find(part, slug, line, form)){
            other = (int)i + 1;
            continue;
        }
        if (part.lines[line].starter < 0 && next_missing(part.lines[line], form, state.table) == 0){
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
        if (line.starter >= 0 && line.starter != state.starter){
            continue;
        }
        //  The last form that is missing, and how far the line is.
        size_t last = 0;
        size_t had = 0;
        for (size_t f = 1; f < line.forms.size(); f++){
            if (state.table.had(line.forms[f].slug)){
                if (last == 0){
                    had = f;
                }
            }else{
                last = f;
            }
        }
        if (last == 0){
            continue;
        }
        int level = std::max(line.first_level, line.forms[had].level);
        for (const std::vector<OakMember>* list : {&state.party, &state.boxes}){
            const Body body = best_body(part, state.table, *list, (int)l);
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
        if (state.gym == OakGym::TO_DO){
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
            if (status != OakStatus::TODO && status != OakStatus::SKIP){
                ret.emplace_back(line.forms[f].slug);
            }
        }
    }
    return ret;
}

OakNext oak_next(const OakPart& part, const OakState& state){
    OakNext next;
    const std::vector<std::string> missing = oak_missing(part, state);
    if (missing.empty() && state.gym != OakGym::TO_DO){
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
        next.what = OakDo::GYM;
        return next;
    }

    //  First everything is caught, while the starter is weak enough to take
    //  some HP without making them faint.
    std::vector<std::string> to_catch;
    size_t wild = 0;
    for (const OakLine& line : part.lines){
        if (line.starter < 0){
            wild++;
            if (!state.table.had(line.forms[0].slug)){
                to_catch.emplace_back(line.forms[0].slug);
            }
        }
    }
    if (!to_catch.empty()){
        const bool fresh = to_catch.size() == wild && !state.bought;
        if (state.can_buy && (state.no_balls || fresh)){
            next.what = OakDo::BUY;
            next.count = 2 * (int)to_catch.size() + 1;
            return next;
        }
        if (state.no_balls){
            next.why = "There is no Poke Ball left, and still to catch: " + name_list(part, to_catch) +
                ". Put more balls in the bag (see the page), then start again.";
            return next;
        }
        for (size_t p = 0; p < part.places.size(); p++){
            for (const std::string& slug : part.places[p].species){
                if (std::find(to_catch.begin(), to_catch.end(), slug) != to_catch.end()){
                    next.what = OakDo::CATCH;
                    next.place = p;
                    return next;
                }
            }
        }
        next.why = "No place is known for: " + name_list(part, to_catch) + ".";
        return next;
    }

    auto train = [&](const Body& body){
        const OakLine& line = part.lines[body.line];
        const int level = state.party[body.index].level;
        next.what = OakDo::TRAIN;
        next.slot = (int)body.index + 1;
        next.line = body.line;
        next.slug = state.party[body.index].slug;
        //  (It did not evolve when it got there: it does at the next level.)
        next.level = std::max(line.forms[body.form + 1].level, level + 1);
    };

    //  The starter up to its second form: it fights for the weak ones.
    {
        const std::vector<OakMember> lead{state.party[0]};
        const Body body = best_body(part, state.table, lead, starter_line);
        if (body.found && body.form == 0){
            train(body);
            return next;
        }
    }

    //  One that is in a box, as soon as a place in the party is free for it.
    std::vector<std::string> nowhere;
    {
        const int spare = state.party.size() >= 6 ? spare_slot(part, state) : 0;
        Body best;
        bool look = false;
        for (size_t l = 0; l < part.lines.size(); l++){
            const OakLine& line = part.lines[l];
            if (line.starter >= 0 && (int)l != starter_line){
                continue;
            }
            const size_t last = next_missing(line, 0, state.table);
            if (last == 0 || best_body(part, state.table, state.party, (int)l).found){
                continue;
            }
            const Body body = best_body(part, state.table, state.boxes, (int)l);
            if (state.boxes_known && body.found){
                if (!best.found || body.battles < best.battles){
                    best = body;
                }
                if (spare == 0){
                    nowhere.push_back(line.forms[last].slug);
                }
                continue;
            }
            look |= !state.boxes_known;
            nowhere.push_back(line.forms[last].slug);
        }
        if (spare > 0 && best.found){
            next.what = OakDo::TAKE_OUT;
            next.slot = spare;
            next.line = best.line;
            next.slug = state.boxes[best.index].slug;
            return next;
        }
        if (spare > 0 && look){
            next.what = OakDo::LOOK_IN_PC;
            return next;
        }
    }

    //  Then the shortest way to one more species.
    const Body body = best_body(part, state.table, state.party, -1);
    if (body.found){
        train(body);
        return next;
    }

    next.why = "Nothing in the party can still become: " + name_list(part, nowhere.empty() ? missing : nowhere) +
        ". Take its earlier form out of the PC by hand (or catch another one), then start again.";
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

std::string oak_summary(const OakPart& part, const OakState& state, OakEnd end, const std::string& why){
    std::string ret = oak_end_text(end);
    if (!why.empty()){
        ret += " " + why;
    }
    if (end == OakEnd::NO_STARTER){
        return ret;
    }
    std::vector<std::string> had;
    std::vector<std::string> skipped;
    const std::vector<std::string> missing = oak_missing(part, state);
    for (const std::string& slug : oak_species(part, state.starter)){
        if (state.table.get(slug) == OakStatus::SKIP){
            skipped.push_back(slug);
        }else if (state.table.had(slug)){
            had.push_back(slug);
        }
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


OakSession::OakSession(OakChallengeIO& io, const OakPart& part, OakState& state, const OakRules& rules)
    : m_io(io)
    , m_part(part)
    , m_state(state)
    , m_rules(rules)
{}

OakEnd OakSession::run(){
    m_io.begin();
    m_battles_saved = m_io.battles();
    m_trained_since = m_battles_saved;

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
    for (const std::string& each : oak_seen(m_part, m_state.table, slug)){
        m_changed = true;
        if (!gained){
            m_io.say(std::string(oak_name(m_part, each)) + ": the player has it already.");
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

void OakSession::take(const OakTrip& trip){
    for (const std::string& slug : trip.caught){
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
        m_state.starter = oak_starter_in(m_part, m_state.party);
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
    if (oak_unproven(m_part, m_state).empty()){
        return;
    }
    if (!m_state.boxes_known){
        m_io.say("The table has more than the party shows. To the PC: is the rest in a box?");
        look_in_pc();
    }
    const std::vector<std::string> unproven = oak_unproven(m_part, m_state);
    if (unproven.empty()){
        return;
    }
    for (const std::vector<OakMember>* members : {&m_state.party, &m_state.boxes}){
        for (const OakMember& member : *members){
            if (member.slug.empty()){
                m_io.say(
                    "In the table, but not found: " + name_list(m_part, unproven) + ". One name could not be read, so "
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
        "Neither in the party nor in the PC, so the table was not of this save: " + name_list(m_part, unproven) +
        ". Back to \"To do\"."
    );
}

void OakSession::look_in_pc(){
    m_state.boxes = m_io.look_in_pc();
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
        check_table();
        m_table_checked = true;
    }
    const OakNext next = oak_next(m_part, m_state);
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

    case OakDo::BUY:{
        m_io.say("To the Mart for " + std::to_string(next.count) + " Poke Balls.");
        const OakPurchase purchase = m_io.buy_balls(next.count);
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
        if ((purchase.money >= 0 && purchase.money < OAK_BALL_PRICE) ||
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
        const OakPlace& place = m_part.places[next.place];
        std::vector<std::string> wanted;
        for (const std::string& slug : place.species){
            if (!m_state.table.had(slug)){
                wanted.push_back(slug);
            }
        }
        m_io.say(
            std::string("Catching on ") + place.name + ": " + name_list(m_part, wanted) + ". " +
            oak_left_text(m_part, m_state) + "."
        );
        const OakTrip trip = m_io.catch_at(place, wanted, party[0]);
        take(trip);
        if (trip.caught.empty() && trip.owned.empty() && !trip.no_balls){
            m_empty_trips++;
            if (m_empty_trips >= MOST_EMPTY_TRIPS){
                end = OakEnd::STUCK;
                m_why = "Nothing was caught on " + std::to_string(m_empty_trips) + " trips to " + place.name +
                    " in a row. Still to catch there: " + name_list(m_part, wanted) + ".";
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
            std::string("To the PC: ") + oak_name(m_part, next.slug) + " comes out of the box, " +
            (party[(size_t)next.slot - 1].slug.empty() ? std::string("another one") : party[(size_t)next.slot - 1].slug) +
            " goes in."
        );
        if (next.slot != 6){
            m_io.swap(next.slot, 6);
            //  What is in slot 6 goes into the box: it must be that one.
            if (m_io.read_slot(6).slug != party[(size_t)next.slot - 1].slug){
                m_party_known = false;
                if (++m_mix_ups >= 3){
                    end = OakEnd::STUCK;
                    m_why = "The Pokemon that makes room for " + std::string(oak_name(m_part, next.slug)) +
                        " did not come to the last place of the party.";
                    return false;
                }
                return true;
            }
            m_mix_ups = 0;
            std::swap(party[(size_t)next.slot - 1], party[5]);
        }
        m_io.take_out(next.slug);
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

    case OakDo::GYM:{
        const std::string leader = m_part.gym_leader;
        if (m_changed || m_io.battles() != m_battles_saved){
            commit(true);
        }
        m_io.say("Every species is registered. To " + leader + " in " + m_part.gym_town + ".");
        try{
            m_state.gym = m_io.beat_leader(party[0], m_rules.save) ? OakGym::BEATEN : OakGym::NO_BATTLE;
        }catch (const OakLost&){
            //  Which nurse this is depends on where it happened: every Pokemon
            //  Center looks the same inside. So no second try from here.
            m_counts.losses++;
            end = OakEnd::STUCK;
            m_why = "The party fainted on the way to " + leader + " or in the battle with " + leader + ". The player "
                "stands in front of the last nurse, in Viridian City or in " + m_part.gym_town + ". For another "
                "try, start again in Viridian City, or beat " + leader + " by hand.";
            return false;
        }
        m_io.say(
            m_state.gym == OakGym::BEATEN ? leader + " is beaten." : "There was no battle with " + leader + "."
        );
        commit(true);
        end = OakEnd::DONE;
        return false;
    }
    }
    return false;
}

bool OakSession::train(const OakNext& next){
    const OakLine& line = m_part.lines[next.line];
    const OakMember before = m_state.party[(size_t)next.slot - 1];
    const std::string name = oak_name(m_part, before.slug);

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
        (shares ? " (the starter fights for it). " : ". ") + oak_left_text(m_part, m_state) + "."
    );
    const uint64_t battles = m_io.battles();
    const uint64_t evolved = m_counts.evolved;
    take(m_io.train(OakTraining{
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
    if (!oak_find(m_part, now.slug, l, form) || l != next.line){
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
        if (starter.level > 0 && oak_find(m_part, starter.slug, starter_line, form) &&
            m_part.lines[starter_line].starter == m_state.starter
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
        m_io.say(name + " evolved: " + oak_name(m_part, now.slug) + " (level " + std::to_string(now.level) + ").");
        commit(true);
        return true;
    }

    size_t old_line = 0;
    size_t old_form = 0;
    if (oak_find(m_part, before.slug, old_line, old_form) && old_form + 1 < line.forms.size() &&
        now.level >= line.forms[old_form + 1].level + 3
    ){
        m_why = name + " is at level " + std::to_string(now.level) + " and does not evolve. Is someone stopping it "
            "with B, or does it hold an Everstone?";
        return false;
    }
    const uint64_t enough = 3 * (uint64_t)oak_battles(m_part, line, before.level, before.level + 1) + 150;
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

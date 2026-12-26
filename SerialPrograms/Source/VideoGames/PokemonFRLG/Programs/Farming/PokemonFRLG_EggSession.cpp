/*  Pokemon FRLG Egg Session
 *
 *  AIPlaysAll's own program (experimental: not tested on a console yet).
 *
 */

#include <algorithm>
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "PokemonFRLG_EggSession.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

using namespace EggPlaces;


namespace{

//  The party.
constexpr int PARTY_SIZE = 6;
//  The parents try for an egg, and the eggs come a cycle closer, every so
//  many steps.
constexpr int64_t CYCLE_STEPS = 256;
//  The steps of one way along the line.
constexpr int LEG_STEPS = LINE_TILES - 1;
//  Between two looks at where the player stands, with nothing to fetch at the
//  man: an even number of ways of about 1,140 steps, 3 minutes.
constexpr int64_t LONG_WALK_STEPS = 60 * LEG_STEPS;
//  The longest egg takes 40 cycles and hatches in the one after: 10,496 steps.
//  With room for ways that were cut short by an input that got lost.
constexpr int64_t LONGEST_HATCH = 15000;
//  The shortest one (Magikarp's) takes 5 cycles. Within this nothing hatches.
//  (One less: the steps to the man and back are not counted.)
constexpr int64_t SHORTEST_HATCH = 4 * CYCLE_STEPS;
//  Without an egg this often in a row: 45 tries at 20% all fail once in
//  23,000 times.
constexpr int MOST_VISITS_WITHOUT_EGG = 45;

std::string number(int64_t value){
    return std::to_string(value);
}

}   //  namespace


const char* egg_move_name(EggMove move){
    switch (move){
    case EggMove::UP:       return "up";
    case EggMove::DOWN:     return "down";
    case EggMove::LEFT:     return "left";
    case EggMove::RIGHT:    return "right";
    }
    return "";
}

const char* egg_gender_name(EggGender gender){
    switch (gender){
    case EggGender::UNKNOWN:    return "no gender seen";
    case EggGender::MALE:       return "male";
    case EggGender::FEMALE:     return "female";
    }
    return "";
}

std::string egg_look_text(const EggLook& look){
    switch (look.kind){
    case EggLook::Kind::UNREADABLE:
        return "not read";
    case EggLook::Kind::EGG:
        return "an egg";
    case EggLook::Kind::POKEMON:
        break;
    }
    std::string text = look.shiny ? "SHINY " : "";
    text += look.species.empty() ? "species not read" : look.species;
    text += ", ";
    text += egg_gender_name(look.gender);
    text += ", ";
    text += look.nature.empty() ? "nature not read" : look.nature;
    return text;
}


EggVerdict egg_verdict(const EggLook& look, const std::vector<EggWanted>& wanted){
    if (look.shiny){
        return EggVerdict::WANTED;
    }
    bool unclear = false;
    for (const EggWanted& row : wanted){
        const bool gender_read = row.gender == EggGender::UNKNOWN || look.gender != EggGender::UNKNOWN;
        const bool nature_read = row.nature.empty() || !look.nature.empty();
        const bool gender_fits = row.gender == EggGender::UNKNOWN || row.gender == look.gender;
        const bool nature_fits = row.nature.empty() || row.nature == look.nature;
        if (gender_fits && nature_fits){
            return EggVerdict::WANTED;
        }
        //  What was read fits, and the rest was not read.
        unclear |= (gender_fits || !gender_read) && (nature_fits || !nature_read);
    }
    return unclear ? EggVerdict::UNCLEAR : EggVerdict::NOT_WANTED;
}


DaycareParents read_daycare_parents(const std::string& text){
    //  Letters only: the text reading joins and splits words, and reads a
    //  mark where there is none.
    std::string letters;
    for (char ch : text){
        if (ch >= 'A' && ch <= 'Z'){
            letters += (char)(ch - 'A' + 'a');
        }else if (ch >= 'a' && ch <= 'z'){
            letters += ch;
        }
    }
    auto says = [&](const char* words){
        return letters.find(words) != std::string::npos;
    };
    //  Two parents: the second box is about how they get along.
    if (says("prefertoplay") || says("thaneachother")){
        return DaycareParents::NO_EGGS;
    }
    if (says("likeeachother")){
        return DaycareParents::FEW;
    }
    if (says("getalongvery") || says("alongverywell")){
        return DaycareParents::MANY;
    }
    if (says("togetalong")){
        return DaycareParents::SOME;
    }
    if (says("goodtoseeyou")){
        return DaycareParents::ONE;
    }
    if (says("wordwithmywife") || says("imthedaycareman")){
        return DaycareParents::NONE;
    }
    return DaycareParents::UNKNOWN;
}



namespace{

class EggSession{
public:
    EggSession(EggIO& io, const EggConfig& config)
        : m_io(io)
        , m_config(config)
    {}

    EggResult run();

private:
    //  A move, and the scene of an egg that hatches during it. True: there was
    //  one (or something else came up), so the player may be anywhere on the
    //  way.
    bool run_to(EggMove direction, int tiles);
    bool step_to(EggMove direction);
    void scene();
    //  One of the eggs is a Pokemon now.
    void one_hatched(int slot, const EggLook& look);
    //  Look at all eggs: a scene was missed. False: one of them could not be
    //  read.
    bool look_at_eggs();
    //  BREED_UNTIL_WANTED, before a reset after anything odd: look at every
    //  place that is not in the save, whatever the session thinks is there.
    //  False: not all of it could be read, so there must be no reset.
    bool last_look();

    //  To the corner of the lawn, from anywhere on it.
    void to_corner();
    //  From the corner to the start of the line. False: not there.
    bool to_line();
    //  From there to the start of the line, and along it, back and forth, for
    //  at least "steps" steps. Stops early when there is nothing left to walk
    //  for ("fetching": there is, the next egg).
    void walk(int64_t steps, bool fetching);

    void read_party();
    //  At the man: true if there was an egg (it is in the party now).
    bool visit();
    void check_parents(const std::string& text);
    void take_egg();

    //  Take "eggs" eggs and hatch everything there is.
    void breed(int eggs, bool from_save);
    void until_wanted();
    bool safe_to_reset();

    bool done() const{
        return m_found || m_unclear;
    }

private:
    EggIO& m_io;
    const EggConfig& m_config;
    EggStats m_stats;

    //  How many are in the party, and the places of the eggs among them.
    int m_party = 0;
    std::vector<int> m_eggs;
    //  How many were in the party at the save that the resets go back to.
    int m_party_at_save = 0;

    //  A wanted one hatched, or one that could not be judged.
    bool m_found = false;
    bool m_unclear = false;
    std::string m_found_text;

    //  Since the save: something came up, or went wrong, that is not
    //  explained. An egg may have hatched that nobody looked at.
    bool m_odd = false;
    //  Scenes in a row in which nothing hatched, without a walk between them.
    int m_false_scenes = 0;

    //  The player was seen in the corner before.
    bool m_corner_seen = false;
    //  The player can be anywhere: the long way to the corner.
    bool m_lost = true;
    //  The next corner has to be seen: something came up that was no egg (a
    //  door that was walked into, maybe), or an error.
    bool m_must_see = true;
    //  Corners in a row that were found by the walls alone.
    int m_unclear_corners = 0;

    //  Steps along the line since the last egg hatched or was taken, and since
    //  the save (or the start).
    int64_t m_quiet_steps = 0;
    int64_t m_steps = 0;

    int m_visits_without_egg = 0;
    bool m_parents_known = false;
};


bool EggSession::run_to(EggMove direction, int tiles){
    if (!m_io.run(direction, tiles)){
        return false;
    }
    scene();
    return true;
}
bool EggSession::step_to(EggMove direction){
    if (!m_io.step(direction)){
        return false;
    }
    scene();
    return true;
}

void EggSession::scene(){
    m_io.log("A text box or a black screen came up: an egg hatches.", EggLog::INFO);
    m_io.finish_scene();
    //  The player is on the lawn, but where is not known any more.
    m_lost = true;

    //  One hatches at a time. They hatch by their own cycles, so it can be any
    //  of them.
    for (int slot : m_eggs){
        const EggLook look = m_io.look(slot);
        if (look.kind == EggLook::Kind::UNREADABLE){
            m_io.fail(
                "An egg hatched, and the summary of party slot " + number(slot) + " could not be read. "
                "Look at the party yourself."
            );
        }
        if (look.kind == EggLook::Kind::POKEMON){
            one_hatched(slot, look);
            m_false_scenes = 0;
            return;
        }
    }
    m_odd = true;
    m_must_see = true;
    m_false_scenes++;
    m_io.log("Nothing hatched (" + number(m_false_scenes) + " in a row).", EggLog::WARNING);
    if (m_false_scenes >= 3){
        m_io.fail("Something came up on the screen three times in a row, and it was no egg that hatched.");
    }
}

void EggSession::one_hatched(int slot, const EggLook& look){
    m_eggs.erase(std::remove(m_eggs.begin(), m_eggs.end(), slot), m_eggs.end());
    m_quiet_steps = 0;
    m_stats.hatched++;
    if (look.shiny){
        m_stats.shinies++;
    }
    const EggVerdict verdict = egg_verdict(look, m_config.wanted);
    m_io.log(
        "Hatched, party slot " + number(slot) + ": " + egg_look_text(look) + ". Eggs left: " +
        number((int64_t)m_eggs.size()) + ".",
        look.shiny ? EggLog::GOOD : EggLog::EVENT
    );
    if (m_config.goal == EggGoal::BREED_UNTIL_WANTED && verdict != EggVerdict::NOT_WANTED && !m_found){
        m_found = verdict == EggVerdict::WANTED;
        m_unclear = !m_found;
        m_found_text = "party slot " + number(slot) + ": " + egg_look_text(look);
    }
    m_io.stats_changed(m_stats);
    m_io.hatched(slot, look, verdict);
}

bool EggSession::look_at_eggs(){
    bool all_read = true;
    const std::vector<int> eggs = m_eggs;
    for (int slot : eggs){
        const EggLook look = m_io.look(slot);
        if (look.kind == EggLook::Kind::POKEMON){
            one_hatched(slot, look);
        }
        all_read &= look.kind != EggLook::Kind::UNREADABLE;
    }
    return all_read;
}

bool EggSession::last_look(){
    m_io.log("Before the reset: a look at all that is not in the save.", EggLog::INFO);
    try{
        m_io.finish_scene();
        const int party = m_io.party_count();
        if (party < m_party_at_save || party > PARTY_SIZE){
            return false;
        }
        bool all_read = true;
        for (int slot = m_party_at_save + 1; slot <= party; slot++){
            const EggLook look = m_io.look(slot);
            if (look.kind == EggLook::Kind::UNREADABLE){
                all_read = false;
                continue;
            }
            if (look.kind == EggLook::Kind::EGG){
                continue;
            }
            const bool judged = slot <= m_party && std::find(m_eggs.begin(), m_eggs.end(), slot) == m_eggs.end();
            //  (One that was judged before, and this time could not be read as
            //  well, stays what it was.)
            if (!judged || egg_verdict(look, m_config.wanted) == EggVerdict::WANTED){
                one_hatched(slot, look);
                if (done()){
                    //  (Nothing is reset any more, and the last summary that
                    //  was seen is the one of the message at the end.)
                    return true;
                }
            }
        }
        return all_read;
    }catch (OperationFailedException& e){
        m_io.log("The look before the reset: " + e.message(), EggLog::WARNING);
        return false;
    }
}


void EggSession::to_corner(){
    int misses = 0;
    while (!done()){
        //  Never UP before the player is all the way to the left: there are
        //  doors in the row above, at x = 12 and x = 25.
        if (!m_lost){
            //  From the man or from the line, where this is enough.
            m_lost = true;
            if (run_to(EggMove::LEFT, 11)){
                continue;
            }
            EggPlace place = m_io.place(CORNER_X, CORNER_Y);
            if (place.clear && place.dx == 0 && place.dy > 0 && place.dy <= 2){
                if (run_to(EggMove::UP, place.dy + 1)){
                    continue;
                }
                place = m_io.place(CORNER_X, CORNER_Y);
            }
            if (place.clear && place.dx == 0 && place.dy == 0){
                break;
            }
            m_io.log("Not seen in the corner of the lawn. The long way.", EggLog::INFO);
        }

        //  From anywhere, also from the door of the Pokemon Center. Twice, for
        //  an input that got lost.
        if (run_to(EggMove::LEFT, 23) || run_to(EggMove::LEFT, 23) || run_to(EggMove::UP, 9)){
            //  (Three of these in a row without an egg are an error.)
            continue;
        }
        const EggPlace place = m_io.place(CORNER_X, CORNER_Y);
        if (place.clear && place.dx == 0 && place.dy == 0){
            break;
        }
        //  The picture does not always tell. Then the walls do, if it goes on
        //  from where the player was seen before, and not again and again.
        if (!place.clear && !m_must_see && m_unclear_corners < 3){
            m_unclear_corners++;
            m_io.log("The picture does not tell where the player is. By the walls: in the corner.", EggLog::INFO);
            m_lost = false;
            return;
        }
        misses++;
        const std::string where = place.clear
            ? "The player is " + number(place.dx) + " tiles right of and " + number(place.dy) + " below"
            : std::string("The player is not seen in");
        if (misses < 3){
            m_io.log(where + " the corner of the lawn below the Day Care. Again.", EggLog::WARNING);
            continue;
        }
        if (!m_corner_seen){
            m_io.fail_setup(
                where + " the corner of the lawn below the Day Care. Start the program right after coming out of the "
                "Day Care or the Pokemon Center on Four Island, with the Running Shoes."
            );
        }
        m_io.fail(where + " the corner of the lawn below the Day Care, three times in a row.");
    }
    m_lost = false;
    if (!done()){
        m_corner_seen = true;
        m_must_see = false;
        m_unclear_corners = 0;
    }
}

bool EggSession::to_line(){
    for (int tries = 0; tries < 4; tries++){
        if (step_to(EggMove::DOWN)){
            return false;
        }
        const EggPlace place = m_io.place(CORNER_X, LINE_Y);
        if (!place.clear){
            return true;
        }
        if (place.dx == 0 && (place.dy == 0 || place.dy == 1)){
            //  (Row 16 is as good.)
            return true;
        }
        if (place.dx != 0 || place.dy != -1){
            return false;
        }
        //  The step was lost.
    }
    return false;
}

void EggSession::walk(int64_t steps, bool fetching){
    int misses = 0;
    while (steps > 0 && !done() && (fetching || !m_eggs.empty())){
        to_corner();
        if (done()){
            return;
        }
        if (!to_line()){
            m_lost = true;
            if (++misses >= 5){
                m_io.fail("The player does not get from the corner of the lawn to the row below it.");
            }
            continue;
        }
        misses = 0;

        int legs = (int)((steps + LEG_STEPS - 1) / LEG_STEPS);
        legs += legs % 2;
        bool came_up = false;
        const int walked = m_io.laps(EggMove::RIGHT, LEG_STEPS, legs, came_up);
        const int64_t made = (int64_t)walked * LEG_STEPS;
        steps -= made;
        m_steps += made;
        m_quiet_steps += made;
        if (came_up){
            scene();
        }else{
            //  The ways went as they should.
            m_false_scenes = 0;
        }

        if (!done() && !m_eggs.empty() && m_quiet_steps >= LONGEST_HATCH){
            m_io.log(
                "No egg hatched in " + number(m_quiet_steps) + " steps. Looking at the eggs in the party.",
                EggLog::WARNING
            );
            const size_t before = m_eggs.size();
            const bool all_read = look_at_eggs();
            if (!all_read || m_eggs.size() == before){
                m_io.fail(
                    "None of the eggs hatched in " + number(m_quiet_steps) + " steps. Does the player run along the "
                    "lawn below the Day Care?"
                );
            }
        }
    }
}


void EggSession::read_party(){
    m_party = m_io.party_count();
    m_eggs.clear();
    if (m_party < 1 || m_party > PARTY_SIZE){
        m_io.fail("The party could not be counted.");
    }
    for (int slot = 1; slot <= m_party; slot++){
        const EggLook look = m_io.look(slot);
        if (look.kind == EggLook::Kind::UNREADABLE){
            m_io.fail("The summary of party slot " + number(slot) + " could not be read.");
        }
        if (look.kind == EggLook::Kind::EGG){
            m_eggs.emplace_back(slot);
        }
    }
    m_io.log(
        "The party: " + number(m_party) + ", of which eggs: " + number((int64_t)m_eggs.size()) + ".",
        EggLog::INFO
    );
}

void EggSession::check_parents(const std::string& text){
    const DaycareParents parents = read_daycare_parents(text);
    const char* problem = "";
    switch (parents){
    case DaycareParents::UNKNOWN:
        return;
    case DaycareParents::FEW:
        m_io.log("The parents: an egg in 20% of the tries (every 256 steps).", EggLog::EVENT);
        m_parents_known = true;
        return;
    case DaycareParents::SOME:
        m_io.log("The parents: an egg in 50% of the tries (every 256 steps).", EggLog::EVENT);
        m_parents_known = true;
        return;
    case DaycareParents::MANY:
        m_io.log("The parents: an egg in 70% of the tries (every 256 steps).", EggLog::EVENT);
        m_parents_known = true;
        return;
    case DaycareParents::NONE:
        problem = "there are no Pokemon at the Day Care";
        break;
    case DaycareParents::ONE:
        problem = "there is only one Pokemon at the Day Care";
        break;
    case DaycareParents::NO_EGGS:
        problem = "the two Pokemon at the Day Care do not make eggs together";
        break;
    }

    //  Once more, before the program stops for it. (The player still stands in
    //  front of him.)
    std::string again;
    const EggTalk talk = m_io.talk(again);
    if (talk == EggTalk::EGG){
        take_egg();
        return;
    }
    if (talk == EggTalk::NO_EGG && read_daycare_parents(again) == parents){
        m_io.fail_setup(
            std::string("The Day-Care Man says that ") + problem + ". Leave two Pokemon that can have an egg "
            "(a male and a female of the same egg group, or one of them and a Ditto) at the Day Care on Four Island."
        );
    }
}

void EggSession::take_egg(){
    m_stats.eggs++;
    m_visits_without_egg = 0;
    m_quiet_steps = 0;
    int count = m_io.party_count();
    if (count != m_party + 1){
        count = m_io.party_count();
    }
    if (count > m_party + 1 && count <= PARTY_SIZE){
        //  One of the times before he gave one too, and it was not noticed.
        m_io.log(
            "The party has " + number(count) + " Pokemon, not " + number(m_party + 1) + ". Looking at the new ones.",
            EggLog::WARNING
        );
        const int before = m_party;
        m_stats.eggs += (uint64_t)(count - before - 1);
        for (int slot = before + 1; slot <= count; slot++){
            const EggLook look = m_io.look(slot);
            if (look.kind == EggLook::Kind::UNREADABLE){
                m_io.fail("The summary of party slot " + number(slot) + " could not be read.");
            }
            //  Not before it was looked at: after an error here, last_look()
            //  has to see that nobody judged it yet.
            m_party = slot;
            if (look.kind == EggLook::Kind::EGG){
                m_eggs.emplace_back(slot);
            }else{
                one_hatched(slot, look);
            }
        }
        m_io.stats_changed(m_stats);
        return;
    }
    if (count != m_party + 1){
        m_io.fail(
            "The Day-Care Man gave an egg, and the party has " + number(count) + " Pokemon, not " +
            number(m_party + 1) + "."
        );
    }
    m_party = count;
    m_eggs.emplace_back(count);
    m_io.log(
        "An egg from the Day-Care Man (party slot " + number(count) + "). Eggs in the party: " +
        number((int64_t)m_eggs.size()) + ".",
        EggLog::EVENT
    );
    m_io.stats_changed(m_stats);
}

bool EggSession::visit(){
    int misses = 0;
    while (true){
        to_corner();
        if (done()){
            return false;
        }
        //  Along row 14: up to the man if he stands on it, else to the wall.
        if (run_to(EggMove::RIGHT, 9)){
            continue;
        }
        const uint64_t eggs = m_stats.eggs;
        std::string text;
        EggTalk talk = m_io.talk(text);
        if (talk == EggTalk::NOBODY){
            //  At the wall, (18, 14). To the tile below him, (16, 14).
            if (step_to(EggMove::LEFT) || step_to(EggMove::LEFT)){
                continue;
            }
            EggPlace place = m_io.place(MAN_X, CORNER_Y);
            bool interrupted = false;
            for (int i = 0; i < 3 && place.clear && place.dx != 0 && !interrupted; i++){
                interrupted = step_to(place.dx > 0 ? EggMove::LEFT : EggMove::RIGHT);
                if (!interrupted){
                    place = m_io.place(MAN_X, CORNER_Y);
                }
            }
            if (interrupted){
                continue;
            }
            //  Not UP on a guess, the first times: the door of the Day Care is
            //  in that row too.
            if (place.clear ? place.dx == 0 : misses >= 2){
                if (step_to(EggMove::UP)){
                    continue;
                }
                talk = m_io.talk(text);
            }
        }
        switch (talk){
        case EggTalk::EGG:
            take_egg();
            return true;
        case EggTalk::NO_EGG:
            if (!m_parents_known){
                check_parents(text);
            }
            if (m_stats.eggs != eggs){
                return true;
            }
            m_visits_without_egg++;
            if (m_visits_without_egg >= MOST_VISITS_WITHOUT_EGG){
                m_io.fail(
                    "The Day-Care Man had no egg " + number(m_visits_without_egg) + " times in a row. Do the two "
                    "Pokemon at the Day Care get along?"
                );
            }
            return false;
        case EggTalk::SCENE:
            scene();
            continue;
        case EggTalk::NOBODY:
            break;
        }
        misses++;
        m_lost = true;
        m_io.log("The Day-Care Man was not found (" + number(misses) + ").", EggLog::WARNING);
        if (misses >= 5){
            m_io.fail("The Day-Care Man was not found, five times in a row.");
        }
    }
}


void EggSession::breed(int eggs, bool from_save){
    int taken = 0;
    bool first = true;
    while (!done()){
        if (taken >= eggs || m_party >= PARTY_SIZE){
            if (m_eggs.empty()){
                return;
            }
            walk(LONG_WALK_STEPS, false);
            continue;
        }
        if (visit()){
            taken++;
            //  An egg that already waited as the game was saved has the same
            //  gender after every reset: it does not count, if there is room
            //  for another one.
            if (first && from_save && m_party < PARTY_SIZE){
                eggs++;
            }
        }
        first = false;
        if (taken < eggs && m_party < PARTY_SIZE){
            walk(CYCLE_STEPS, true);
        }
    }
}

//  Is a reset safe, or can one have hatched that nobody saw?
bool EggSession::safe_to_reset(){
    return m_steps < SHORTEST_HATCH || last_look();
}

void EggSession::until_wanted(){
    //  The eggs that are in the party already: they would hatch the same after
    //  every reset. First these, and they stay.
    if (!m_eggs.empty()){
        m_io.log("First the eggs that are in the party already. They are kept.", EggLog::EVENT);
        breed(0, false);
        if (done()){
            return;
        }
    }

    const int eggs = m_config.eggs <= 0 ? PARTY_SIZE : m_config.eggs;
    to_corner();
    m_io.save();
    m_io.log("Saved. From here the game is reset until a wanted one hatches.", EggLog::EVENT);

    m_party_at_save = m_party;
    m_odd = false;
    int errors_in_a_row = 0;
    while (true){
        try{
            breed(eggs, true);
            if (!done() && !m_odd && m_io.party_count() != m_party){
                m_odd = true;
            }
            if (!done() && m_odd && !safe_to_reset() && !done()){
                m_io.fail("The party could not be read before the reset. Look at it yourself.");
            }
            errors_in_a_row = 0;
        }catch (OperationFailedException& e){
            m_stats.errors++;
            m_io.stats_changed(m_stats);
            errors_in_a_row++;
            const bool safe = done() || (errors_in_a_row < 3 && safe_to_reset());
            if (done()){
                //  Found all the same: no error can take it away any more.
                m_io.log("An error after it hatched: " + e.message(), EggLog::WARNING);
                return;
            }
            if (!safe){
                throw;
            }
            m_io.recovered(e.message());
        }
        if (done()){
            return;
        }
        if (m_config.max_resets > 0 && m_stats.resets >= m_config.max_resets){
            return;
        }

        m_io.reset();
        m_stats.resets++;
        m_io.stats_changed(m_stats);
        m_io.log("Reset " + number((int64_t)m_stats.resets) + ".", EggLog::INFO);
        m_party = m_party_at_save;
        m_eggs.clear();
        m_odd = false;
        m_false_scenes = 0;
        m_unclear_corners = 0;
        m_quiet_steps = 0;
        m_steps = 0;
        m_visits_without_egg = 0;
        m_lost = true;
        m_must_see = true;
    }
}

EggResult EggSession::run(){
    read_party();
    const int room = PARTY_SIZE - m_party;

    switch (m_config.goal){
    case EggGoal::HATCH_PARTY:
        if (m_eggs.empty()){
            m_io.fail_setup("There is no egg in the party. Put the eggs in the party, or let the program breed.");
        }
        break;
    case EggGoal::BREED_AND_KEEP:
        if (room < 1){
            m_io.fail_setup("The party is full. Every egg needs a free place in the party.");
        }
        break;
    case EggGoal::BREED_UNTIL_WANTED:
        if (room < 2){
            m_io.fail_setup("Leave at least two places in the party free for the eggs.");
        }
        break;
    }

    EggResult result;
    switch (m_config.goal){
    case EggGoal::HATCH_PARTY:
        breed(0, false);
        break;
    case EggGoal::BREED_AND_KEEP:
        if (m_config.eggs > room){
            m_io.log(
                "The party has room for " + number(room) + " eggs, not for " + number(m_config.eggs) + ".",
                EggLog::WARNING
            );
        }
        breed(m_config.eggs <= 0 ? room : m_config.eggs, false);
        break;
    case EggGoal::BREED_UNTIL_WANTED:
        until_wanted();
        result.end = m_found ? EggResult::End::FOUND
            : m_unclear ? EggResult::End::UNCLEAR
            : EggResult::End::RESET_LIMIT;
        break;
    }

    //  (One that could not be judged: the way back to the save stays open.)
    if (
        m_config.save_when_done && result.end != EggResult::End::RESET_LIMIT &&
        result.end != EggResult::End::UNCLEAR
    ){
        m_io.save();
        m_io.log("Saved.", EggLog::EVENT);
    }

    result.stats = m_stats;
    switch (result.end){
    case EggResult::End::DONE:
        result.summary = "Done.";
        break;
    case EggResult::End::FOUND:
        result.summary = "Found: " + m_found_text + ".";
        break;
    case EggResult::End::UNCLEAR:
        result.summary = "Look at this one yourself: " + m_found_text + ". The game is not saved: save it to keep "
            "this one, or reset the game to go back to the save.";
        break;
    case EggResult::End::RESET_LIMIT:
        result.summary = "Not found.";
        break;
    }
    result.summary += " Eggs: " + number((int64_t)m_stats.eggs) + ", hatched: " + number((int64_t)m_stats.hatched) +
        ", shiny: " + number((int64_t)m_stats.shinies) + ", resets: " + number((int64_t)m_stats.resets) + ".";
    m_io.log(result.summary, EggLog::GOOD);
    return result;
}

}   //  namespace


EggResult run_egg_session(EggIO& io, const EggConfig& config){
    EggSession session(io, config);
    return session.run();
}


}
}
}

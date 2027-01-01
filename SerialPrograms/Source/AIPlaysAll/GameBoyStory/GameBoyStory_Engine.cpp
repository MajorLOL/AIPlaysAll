/*  AIPlaysAll: plays the story of a Game Boy Pokemon game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <utility>
#include "../ClaudePlays/GameBoy/ClaudePlays_ExactPad.h"
#include "GameBoyStory_Engine.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace GameBoyStory{


using Tone = EngineListener::Tone;

namespace{

const uint64_t MINUTE = 60 * 60;        //  In frames of the game
const char* const NO_SAVE = "There is no saved game on the cartridge.";

//  Small letters and digits only, as the games' texts are compared.
std::string letters(const std::string& text){
    std::string ret;
    for (size_t c = 0; c < text.size(); c++){
        const unsigned char letter = (unsigned char)text[c];
        if (letter == 0xc3 && c + 1 < text.size() && (unsigned char)text[c + 1] == 0xa9){
            ret += 'e';
            c++;
        }else if (letter >= 'A' && letter <= 'Z'){
            ret += (char)(letter - 'A' + 'a');
        }else if ((letter >= 'a' && letter <= 'z') || (letter >= '0' && letter <= '9')){
            ret += (char)letter;
        }
    }
    return ret;
}
bool in(const std::string& text, const std::string& part){
    return text.find(part) != std::string::npos;
}
std::string tail(const std::string& text, size_t letters_of_it){
    return text.size() > letters_of_it ? text.substr(text.size() - letters_of_it) : text;
}
//  "YES|NO"
std::vector<std::string> words_of(const char* text){
    std::vector<std::string> ret;
    std::string word;
    for (const char* at = text == nullptr ? "" : text; ; at++){
        if (*at == '|' || *at == '\0'){
            if (!word.empty()){
                ret.push_back(word);
            }
            word.clear();
            if (*at == '\0'){
                return ret;
            }
            continue;
        }
        word += *at;
    }
}
bool has(const Step& step, StepFlags flag){
    return (step.flags & flag) != 0;
}
int percent(int part, int whole){
    return whole <= 0 ? 0 : part * 100 / whole;
}
bool needs_care(const Mate& mate){
    return
        !mate.egg && (
            mate.hp < mate.max_hp || mate.ill ||
            std::any_of(mate.moves.begin(), mate.moves.end(), [](const MateMove& move){ return move.pp < move.full_pp; })
        );
}

}


std::string segment_words(const Segment& segment){
    return std::string(segment.id) + " (" + segment.title + ")";
}
std::string game_time(uint64_t frames){
    const uint64_t minutes = (uint64_t)((double)frames / 59.7275 / 60);
    char text[32];
    if (minutes >= 60){
        std::snprintf(text, sizeof(text), "%dh %02dm", (int)(minutes / 60), (int)(minutes % 60));
    }else{
        std::snprintf(text, sizeof(text), "%dm", (int)minutes);
    }
    return text;
}
std::string step_words(const GameSide& side, const Step& step){
    if (step.label != nullptr && step.label[0] != '\0'){
        return step.label;
    }
    const std::string text = step.text == nullptr ? "" : step.text;
    const std::string there = step.map == NO_MAP ? "" : side.map_name(step.map);
    switch (step.type){
    case StepType::WALK:        return "Walk to " + there;
    case StepType::TALK:        return "Talk (" + there + ")";
    case StepType::HEAL:        return "Heal the team";
    case StepType::BUY:         return "Buy " + side.item_name(step.a);
    case StepType::SELL:        return "Sell " + side.item_name(step.a);
    case StepType::TEACH:       return "Teach " + side.item_name(step.a);
    case StepType::USE:         return "Use " + side.item_name(step.a);
    case StepType::CATCH:       return "Catch " + text + " (" + there + ")";
    case StepType::TRAIN:       return "Train to level " + std::to_string(step.a) + " (" + there + ")";
    case StepType::FIELD:       return "Use " + text;
    case StepType::ELEVATOR:    return "Elevator to " + text;
    case StepType::LEAD:        return "Put " + text + " in front";
    case StepType::CHOOSE:      return "Choose " + text;
    case StepType::SAVE:        return "Save";
    case StepType::PUZZLE:      return "Solve the puzzle (" + there + ")";
    }
    return "?";
}

//  "You don't have room for this!", "Your pack is full of items!", ...
bool says_full(const std::string& text){
    const std::string said = letters(text);
    for (const char* const words : {
        "roomfor", "anyroom", "roominyourpack", "spacefor", "carryanymore", "packisfull", "bagisfull", "packisstuffed", "packiscrammed", "toomuchstuff",
    }){
        if (in(said, words)){
            return true;
        }
    }
    return false;
}

bool conditions_hold(GameSide& side, const StoryScript& script, uint32_t first, uint16_t count, bool nothing){
    if (count == 0){
        return nothing;
    }
    //  (The conditions of a group stand together.)
    bool all = true;
    for (uint32_t c = first; c < first + count; c++){
        const Condition& condition = script.conditions[c];
        all = all && side.holds(condition);
        const bool last = c + 1 == first + count || script.conditions[c + 1].group != condition.group;
        if (last && all){
            return true;
        }
        all = last || all;
    }
    return false;
}
bool is_for(const Step& step, int starter, int edition){
    return
        (step.starters == 0 || (step.starters >> starter & 1) != 0) &&
        (step.editions == 0 || (step.editions >> edition & 1) != 0);
}
size_t first_open_segment(GameSide& side, const StoryScript& script){
    size_t after_last_done = 0;
    size_t first_open = script.segment_count;
    for (size_t c = 0; c < script.segment_count; c++){
        const Segment& segment = script.segments[c];
        if (segment.condition_count == 0){
            continue;
        }
        if (conditions_hold(side, script, segment.first_condition, segment.condition_count, false)){
            after_last_done = c + 1;
        }else{
            first_open = std::min(first_open, c);
        }
    }
    //  Those without conditions that come before the first open one.
    const size_t end = std::min(first_open, script.segment_count);
    for (size_t c = std::min(after_last_done, end); c < end; c++){
        if (script.segments[c].condition_count == 0){
            return c;
        }
    }
    return end;
}


int segment_with_id(const StoryScript& story, const std::string& id){
    for (size_t c = 0; c < story.segment_count; c++){
        if (id == story.segments[c].id){
            return (int)c;
        }
    }
    return -1;
}

std::vector<ListedSegment> listed_segments(const std::vector<const StoryScript*>& stories){
    std::vector<ListedSegment> ret;
    const auto place_of = [&](const std::string& id){
        return std::find_if(ret.begin(), ret.end(), [&](const ListedSegment& one){ return one.id == id; });
    };
    for (const StoryScript* const story : stories){
        //  One that is new here comes after the one before it in its own story.
        size_t next = 0;
        for (size_t c = 0; c < story->segment_count; c++){
            const Segment& segment = story->segments[c];
            const std::vector<ListedSegment>::iterator found = place_of(segment.id);
            if (found != ret.end()){
                next = (size_t)(found - ret.begin()) + 1;
                continue;
            }
            ret.insert(ret.begin() + (std::ptrdiff_t)next, ListedSegment{segment.id, segment.title, std::string()});
            next++;
        }
    }
    for (ListedSegment& one : ret){
        std::string only_in;
        size_t count = 0;
        for (const StoryScript* const story : stories){
            if (segment_with_id(*story, one.id) < 0){
                continue;
            }
            count++;
            for (size_t c = 0; c < story->edition_count; c++){
                only_in += (only_in.empty() ? "" : ", ") + std::string(story->editions[c]);
            }
        }
        if (count < stories.size()){
            one.only_in = only_in;
        }
    }
    return ret;
}


MoveChoice choose_move(const GameSide& side, const Mate& mate, int move, bool must){
    MoveChoice ret;
    std::vector<int> all;
    for (const MateMove& one : mate.moves){
        all.push_back(one.number);
    }
    if (move > 0){
        all.push_back(move);
    }
    const auto worth = [&](int one){
        std::vector<int> others;
        for (const int other : all){
            if (other != one){
                others.push_back(other);
            }
        }
        return side.worth(mate.dex, one, others);
    };
    double least = -1;
    for (const MateMove& one : mate.moves){
        if (side.is_field_move(one.number)){
            continue;
        }
        const double value = worth(one.number);
        if (least < 0 || value < least){
            least = value;
            ret.forget = one.name;
        }
    }
    ret.learn = !ret.forget.empty() && (must || move <= 0 || side.is_field_move(move) || worth(move) > least);
    if (!ret.learn){
        ret.forget.clear();
    }
    return ret;
}


Engine::Engine(
    const StoryScript& script, GameSide& side, StoryConsole& console,
    const EngineOptions& options, EngineListener& listener
)
    : m_script(script)
    , m_side(side)
    , m_console(console)
    , m_options(options)
    , m_listener(listener)
    , m_random(options.seed)
    , m_starter(options.starter)
    , m_new_game(options.new_game)
{}

void Engine::log(const std::string& text, Tone tone){
    m_listener.log(text, tone);
}
void Engine::note(const std::string& what, const Did& did){
    std::string text = what + ": " + (did.ok ? "" : "(failed) ") + did.text;
    std::replace(text.begin(), text.end(), '\n', ' ');
    if (text.size() > 500){
        text = text.substr(0, 200) + " ... " + text.substr(text.size() - 290);
    }
    m_listener.routine(text);
    m_last.push_back(std::move(text));
    if (m_last.size() > 12){
        m_last.pop_front();
    }
}
Did Engine::run_tool(const std::string& tool, const Input& input){
    const Did ret = m_side.run(tool, input);
    std::string what = tool;
    for (const std::pair<std::string, std::string>& one : input){
        what += " " + one.first + "=" + one.second;
    }
    note(what, ret);
    m_side.look();
    return ret;
}
Did Engine::choose(const std::vector<std::string>& words){
    const Did ret = m_side.choose(words);
    std::string what = "choose";
    for (const std::string& word : words){
        what += " \"" + word + "\"";
    }
    note(what, ret);
    m_side.look();
    return ret;
}


//
//  The run
//

StoryEnd Engine::run(){
    StoryEnd ret;
    const size_t last_segment =
        m_options.end < 0 ? m_script.segment_count - 1 : std::min((size_t)m_options.end, m_script.segment_count - 1);
    const auto not_done = [&](const std::string& why, bool lost){
        ret.segment = std::min(m_segment, m_script.segment_count - 1);
        ret.step = m_step == nullptr ? 0 : m_at + 1;
        ret.why = why;
        ret.lost = lost;
        return ret;
    };
    bool begun = false;
    while (true){
        try{
            if (!begun){
                begin();
                begun = true;
            }
            while (m_segment <= last_segment){
                play_segment();
                m_segment++;
                m_tries = 0;
            }
            ret.done = true;
            ret.segment = last_segment;
            return ret;
        }catch (const GiveUp& end){
            return not_done(end.why, end.lost);
        }catch (const Lost& loss){
            //  Between two parts. The game goes on by itself from the Pokemon Center.
            log("Lost a battle: " + loss.where + ".", Tone::BAD);
            if (m_tries >= m_options.retries){
                return not_done("A battle was lost: " + loss.where + ".", true);
            }
            m_tries++;
            continue;
        }catch (const Trouble& trouble){
            m_listener.failed(m_segment, m_step == nullptr ? 0 : m_at + 1, trouble.why);
            log("Something went wrong: " + trouble.why, Tone::BAD);
            if (m_tries >= m_options.retries){
                return not_done(trouble.why, false);
            }
            m_tries++;
        }
        while (true){
            try{
                go_back();
                begun = true;
                break;
            }catch (const GiveUp& end){
                return not_done(end.why, end.lost);
            }catch (const Trouble& trouble){
                log("The game did not go on after the reset: " + trouble.why, Tone::BAD);
                if (m_tries >= m_options.retries){
                    return not_done(trouble.why, false);
                }
                m_tries++;
            }
        }
    }
}

void Engine::begin(){
    m_side.look();
    if (!m_new_game && !m_side.in_game() && !load_save()){
        if (!m_options.new_game_if_none || m_options.start > 0){
            throw GiveUp{NO_SAVE, false};
        }
        m_new_game = true;
    }
    if (m_new_game){
        begin_new_game();
        return;
    }
    settle();
    find_starter();
    m_segment = m_options.start >= 0
        ? std::min((size_t)m_options.start, m_script.segment_count - 1)
        : first_open_segment(m_side, m_script);
    m_saved = m_segment;
    look_at_team();
}
void Engine::find_starter(){
    const std::vector<Mate> team = m_side.team();
    int found = -1;
    for (size_t c = 0; c < m_script.starter_count; c++){
        const int family = m_side.family(m_side.species(m_script.starters[c]));
        for (const Mate& mate : team){
            if (family != 0 && m_side.family(mate.dex) == family && (found < 0 || (int)c == m_options.starter)){
                found = (int)c;
            }
        }
    }
    if (found >= 0 && found != m_starter){
        m_starter = found;
        log(std::string("The starter in the team is ") + m_script.starters[found] + ": on with the story for that one.");
    }
}
void Engine::begin_new_game(){
    log("A new game.");
    Did did;
    for (int c = 0; c < 3; c++){
        m_console.reset();
        did = m_side.new_game();
        note("new game", did);
        m_side.look();
        if (did.ok){
            m_options_set = false;
            m_segment = 0;
            return;
        }
    }
    throw GiveUp{did.text, false};
}
bool Engine::load_save(){
    Did did;
    for (int c = 0; c < 3; c++){
        if (c > 0){
            m_console.reset();
        }
        did = m_side.load_save();
        note("load", did);
        m_side.look();
        if (did.ok){
            m_options_set = false;
            return true;
        }
        if (in(did.text, NO_SAVE)){
            return false;
        }
    }
    throw GiveUp{did.text, false};
}
void Engine::go_back(){
    const bool new_game = m_new_game && !m_has_save;
    m_listener.reset(m_tries, !new_game);
    m_step = nullptr;
    m_train_to = 0;
    if (new_game){
        begin_new_game();
        return;
    }
    log("Back to the last save (try " + std::to_string(m_tries) + " of " + std::to_string(m_options.retries) + ").", Tone::BAD);
    m_console.reset();
    //  Another moment for the game's random numbers.
    m_console.wait(ClaudePlays::frames_time(1 + (int)(m_random() % 240)));
    if (!load_save()){
        throw GiveUp{NO_SAVE, false};
    }
    settle();
    m_segment = m_has_save ? m_saved : m_options.start >= 0 ? m_segment : std::min(m_segment, first_open_segment(m_side, m_script));
}

void Engine::save(size_t next){
    Did did;
    //  (After the last battle the game shows the team and its credits, begins
    //  again with the title and only then lets anybody save.)
    const uint64_t begun = m_console.frames();
    const bool last = next >= m_script.segment_count;
    for (int c = 0; c < 3 || (last && m_console.frames() - begun < 15 * MINUTE); c++){
        settle();
        did = m_side.save();
        note("save", did);
        m_side.look();
        if (did.ok){
            m_has_save = true;
            m_saved = next;
            m_listener.saved(next);
            settle();
            return;
        }
        m_console.wait(ClaudePlays::frames_time(90));
    }
    throw Trouble{"The game could not be saved. " + did.text};
}

void Engine::look_at_team(){
    const std::vector<Mate> team = m_side.team();
    for (const Mate& mate : team){
        if (mate.egg){
            continue;
        }
        const int family = m_side.family(mate.dex);
        const std::map<int, int>::iterator known = m_levels.find(family);
        if (known == m_levels.end()){
            m_levels[family] = mate.level;
        }else if (known->second != mate.level){
            if (mate.level > known->second){
                m_listener.level(mate.species, mate.level);
            }
            known->second = mate.level;
        }
    }
    size_t badges = 0;
    for (size_t c = 0; c < m_script.badge_count; c++){
        badges += m_side.holds(Condition{What::BADGE, false, 0, (uint16_t)c, 0}) ? 1 : 0;
    }
    if (m_badges >= 0 && (int)badges > m_badges){
        m_listener.badge(badges);
    }
    m_badges = (int)badges;
}


//
//  A segment
//

const Step& Engine::step_at(size_t number) const{
    return m_script.steps[m_script.segments[m_segment].first_step + number];
}
bool Engine::applies(size_t number) const{
    return is_for(step_at(number), m_starter, m_side.edition()) && m_left_out.count(number) == 0;
}
bool Engine::lasts(const Step& step) const{
    switch (step.type){
    case StepType::TEACH:
    case StepType::BUY:
    case StepType::CATCH:
    case StepType::TRAIN:
    case StepType::LEAD:
        return true;
    default:
        break;
    }
    for (uint32_t c = step.first_condition; c < step.first_condition + step.condition_count; c++){
        if (m_script.conditions[c].what != What::MAP){
            return true;
        }
    }
    return false;
}
bool Engine::leaves(const Step& step) const{
    for (uint32_t c = step.first_condition; c < step.first_condition + step.condition_count; c++){
        const Condition& condition = m_script.conditions[c];
        if (condition.what == What::MAP && condition.is_not){
            return true;
        }
    }
    return false;
}
bool Engine::holds(const Step& step){
    if (step.type == StepType::TRAIN){
        const std::vector<Mate> team = m_side.team();
        if (!team.empty() && team[0].level >= std::min(100, step.a + m_options.extra_levels)){
            return true;
        }
        for (uint32_t c = step.first_condition; c < step.first_condition + step.condition_count; c++){
            if (m_script.conditions[c].what == What::LEVEL){
                return false;       //  (Without the extra levels.)
            }
        }
    }
    if (step.condition_count > 0){
        return conditions_hold(m_side, m_script, step.first_condition, step.condition_count, false);
    }
    switch (step.type){
    case StepType::TEACH:{
        const int move = m_side.move_of_machine(step.a);
        const std::vector<Mate> team = m_side.team();
        return std::any_of(team.begin(), team.end(), [&](const Mate& mate){
            return std::any_of(mate.moves.begin(), mate.moves.end(), [&](const MateMove& one){ return one.number == move; });
        });
    }
    case StepType::BUY:
        return m_side.count_of(step.a) >= std::max<int>(1, step.b);
    case StepType::SELL:
        return m_side.count_of(step.a) == 0;
    case StepType::LEAD:{
        const std::vector<int> members = members_for(step.text == nullptr ? "" : step.text);
        return !members.empty() && members[0] == 0;
    }
    case StepType::CATCH:
        for (const std::string& name : words_of(step.text)){
            const int family = m_side.family(m_side.species(name));
            for (const Mate& mate : m_side.team()){
                if (family != 0 && !mate.egg && m_side.family(mate.dex) == family){
                    return true;
                }
            }
        }
        return false;
    default:
        return false;
    }
}
bool Engine::is_done(size_t number){
    if (has(step_at(number), STEP_STILL)){
        return holds(step_at(number));
    }
    if (!m_done[number] && holds(step_at(number))){
        m_done[number] = true;
    }
    return m_done[number];
}
size_t Engine::next_step(){
    const size_t count = m_script.segments[m_segment].step_count;
    for (size_t c = 0; c < count; c++){
        if (!applies(c) || is_done(c)){
            continue;
        }
        const Step& step = step_at(c);
        if (lasts(step) || leaves(step)){
            return c;
        }
        //  A step that leaves nothing behind (a walk, a heal) serves the next one
        //  that does; when that is done, it is not needed any more. A heal is
        //  there for all until the next one.
        const bool for_all = step.type == StepType::HEAL || step.type == StepType::SAVE;
        bool serves_nothing = false;
        for (size_t d = c + 1; d < count; d++){
            if (!applies(d)){
                continue;
            }
            const Step& next = step_at(d);
            if (for_all && next.type == step.type){
                break;
            }
            if (!lasts(next)){
                continue;
            }
            serves_nothing = is_done(d);
            if (!for_all || !serves_nothing){
                break;
            }
        }
        if (!serves_nothing){
            return c;
        }
    }
    return count;
}

void Engine::begin_pass(){
    m_done.assign(m_script.segments[m_segment].step_count, false);
    m_step = nullptr;
    m_watch = Watch();
    m_watch.since = m_console.frames();
}
void Engine::begin_step(size_t number, size_t count){
    if (m_step != nullptr && m_at == number){
        return;
    }
    m_at = number;
    m_step = &step_at(number);
    m_no_way = 0;
    m_refused = 0;
    m_texts = 0;
    m_heals = 0;
    m_no_center = false;
    m_from_talk = false;
    m_answer = 0;
    m_asked.clear();
    m_said_yes = false;
    m_listener.step(number + 1, count, step_words(m_side, *m_step));
}

void Engine::play_segment(){
    const Segment& segment = m_script.segments[m_segment];
    m_losses = 0;
    m_train_to = 0;
    m_left_out.clear();
    settle();
    if (conditions_hold(m_side, m_script, segment.first_condition, segment.condition_count, false)){
        log("Done already: " + segment_words(segment) + ".");
        return;
    }
    const uint64_t begun = m_console.frames();
    look_at_team();
    m_listener.segment(m_segment, (size_t)m_badges);
    begin_pass();
    play_on(segment);
    m_step = nullptr;
    save(m_segment + 1);
    look_at_team();
    m_listener.segment_done(m_segment, m_console.frames() - begun);
}

void Engine::play_on(const Segment& segment){
    while (true){
        try{
            settle();
            look_at_team();
            if (m_train_to > 0){
                const std::vector<Mate> team = m_side.team();
                if (!team.empty() && team[0].level >= m_train_to){
                    log("Trained to level " + std::to_string(team[0].level) + ".", Tone::GOOD);
                    m_train_to = 0;
                    save(m_segment);
                    begin_pass();
                    continue;
                }
                watch(300);
                if (!care()){
                    wander(segment.train_map, segment.train_x, segment.train_y);
                }
                continue;
            }
            if (segment.condition_count > 0 && conditions_hold(m_side, m_script, segment.first_condition, segment.condition_count, false)){
                return;
            }
            const size_t next = next_step();
            if (next >= segment.step_count){
                if (segment.condition_count > 0){
                    throw Trouble{"Every step of this part was played, but the game does not say that it is done."};
                }
                return;
            }
            begin_step(next, segment.step_count);
            watch(m_step->type == StepType::TRAIN ? 300 : m_step->type == StepType::CATCH ? 180 : 60);
            if (m_step->type != StepType::HEAL && care()){
                continue;
            }
            const uint64_t before = m_console.frames();
            if (
                play(*m_step) && (
                    m_step->condition_count == 0 || has(*m_step, STEP_ONCE) || m_step->type == StepType::BUY || m_step->type == StepType::SELL
                )
            ){
                m_done[next] = true;
            }else if (m_console.frames() == before){
                //  He stands there already: what begins there may need a moment.
                m_console.wait(ClaudePlays::frames_time(40));
            }
        }catch (const Lost& loss){
            if (m_step != nullptr && has(*m_step, STEP_OPTIONAL) && m_losses >= 2){
                log("Left out after lost battles: " + step_words(m_side, *m_step) + ".", Tone::BAD);
                m_left_out.insert(m_at);
            }
            lost(loss.where);
        }catch (const Trouble& trouble){
            if (m_step == nullptr || m_train_to > 0 || !has(*m_step, STEP_OPTIONAL)){
                throw;
            }
            log("Left out: " + step_words(m_side, *m_step) + ". " + trouble.why, Tone::BAD);
            m_left_out.insert(m_at);
            m_step = nullptr;
        }
    }
}

void Engine::lost(const std::string& where){
    m_losses++;
    m_listener.lost(where, m_losses);
    log("Lost a battle: " + where + " (" + std::to_string(m_losses) + " in this part).", Tone::BAD);
    if (m_losses > m_options.battle_tries){
        throw GiveUp{"Lost " + std::to_string(m_losses) + " battles in this part: " + where + ".", true};
    }
    begin_pass();
    const Segment& segment = m_script.segments[m_segment];
    m_side.look();
    const std::vector<Mate> team = m_side.team();
    if (segment.train_map == NO_MAP || team.empty() || team[0].level >= 100){
        return;
    }
    m_train_to = std::min(100, std::max(m_train_to, team[0].level + 1 + std::min(m_losses, 3)));
    log("Training to level " + std::to_string(m_train_to) + " first (" + m_side.map_name(segment.train_map) + ").");
}

void Engine::watch(int minutes){
    Watch& before = m_watch;
    const uint64_t mark = m_side.mark();
    const Place place = m_side.place();
    const size_t step = m_train_to > 0 ? (size_t)-2 : m_at;
    const uint64_t now = m_console.frames();
    if (mark == before.mark && place == before.place && m_battles == before.battles && step == before.step){
        before.same++;
    }else{
        before.same = 0;
    }
    if (step != before.step){
        before.maps.clear();
        before.begun = now;
    }
    if (mark != before.mark || step != before.step || before.maps.insert(place.map).second){
        before.since = now;
        before.maps.insert(place.map);
    }
    before.mark = mark;
    before.place = place;
    before.battles = m_battles;
    before.step = step;
    if (before.same >= 12){
        throw Trouble{"Nothing changes any more at " + place.words + "."};
    }
    if (now - before.since > (uint64_t)minutes * MINUTE){
        throw Trouble{std::to_string(minutes) + " minutes of the game went by without getting further, now at " + place.words + "."};
    }
    //  A level now and then is not getting further forever.
    if (now - before.begun > (uint64_t)minutes * MINUTE * 12){
        throw Trouble{std::to_string(minutes / 5) + " hours of the game went by with this step, now at " + place.words + "."};
    }
}


//
//  Steps
//

bool Engine::play(const Step& step){
    switch (step.type){
    case StepType::WALK:        return walk(step);
    case StepType::TALK:        return talk(step);
    case StepType::BUY:         return buy(step);
    case StepType::SELL:        return sell(step);
    case StepType::TEACH:       return teach(step);
    case StepType::USE:         return use(step);
    case StepType::CATCH:       return catch_one(step);
    case StepType::FIELD:       return field(step);
    case StepType::ELEVATOR:    return elevator(step);
    case StepType::LEAD:        return lead(step);
    case StepType::PUZZLE:      return puzzle(step);
    case StepType::HEAL:{
        const std::vector<Mate> team = m_side.team();
        if (std::none_of(team.begin(), team.end(), needs_care)){
            return true;
        }
        if (!heal_at_center()){
            refused("There is no way to a Pokemon Center.");
            return false;
        }
        return true;
    }
    case StepType::TRAIN:
        wander(step.map, step.x, step.y);
        return false;
    case StepType::CHOOSE:{
        const Did did = choose(words_of(step.text));
        if (!did.ok){
            refused(did.text);
        }
        return did.ok;
    }
    case StepType::SAVE:
        save(m_segment);
        return true;
    }
    return true;
}

bool Engine::is_under_way(const Did& did){
    if (in(did.text, "finds no way")){
        m_no_way++;
        if (m_no_way >= 3){
            throw Trouble{did.text};
        }
        //  Somebody may stand in the way.
        m_console.wait(ClaudePlays::frames_time(120));
        return true;
    }
    return in(did.text, "On the way to ") || in(did.text, "Stopped at ") || in(did.text, "The player cannot walk now");
}
void Engine::refused(const std::string& why){
    m_refused++;
    if (m_refused >= 4){
        throw Trouble{why};
    }
    m_console.wait(ClaudePlays::frames_time(30));
}

bool Engine::walk_to_map(uint16_t map){
    if (m_side.place().map == map){
        return true;
    }
    is_under_way(run_tool("walk_to", {{"map_number", std::to_string(map)}, {"wild", "stop"}}));
    return m_side.place().map == map && m_side.battle() == 0;
}
bool Engine::walk(const Step& step){
    if (step.x < 0){
        return walk_to_map(step.map);
    }
    const auto is_there = [&]{
        const Place place = m_side.place();
        return place.map == step.map && place.x == step.x && place.y == step.y;
    };
    if (is_there()){
        return true;
    }
    const Did did = run_tool("walk_to", {
        {"map_number", std::to_string(step.map)}, {"x", std::to_string(step.x)}, {"y", std::to_string(step.y)}, {"wild", "stop"},
    });
    if (is_there()){
        return true;
    }
    is_under_way(did);
    if ((in(did.text, "a text came") || in(did.text, "a question or a menu waits")) && ++m_texts >= 4 && step.condition_count == 0){
        //  A scene begins there, and it takes the player somewhere else.
        return true;
    }
    return false;
}

bool Engine::go_and_talk(uint16_t map, int person, int x, int y){
    Input input = {{"map_number", std::to_string(map)}, {"wild", "stop"}};
    if (person > 0){
        input.push_back({"person_number", std::to_string(person)});
    }else{
        input.push_back({"x", std::to_string(x)});
        input.push_back({"y", std::to_string(y)});
    }
    const Did did = run_tool("talk", input);
    if (in(did.text, "clean_bag")){
        make_room();
        return false;
    }
    if (is_under_way(did)){
        return false;
    }
    if (!did.ok){
        refused(did.text);
        return false;
    }
    m_from_talk = true;
    if (says_full(did.text)){
        make_room();
    }
    return true;
}

void Engine::make_room(){
    if (run_tool("clean_bag", {}).ok){
        return;
    }
    const uint32_t from = m_script.segments[m_segment].first_step;
    for (uint16_t item = 1; item < 256; item++){
        if (m_side.count_of(item) == 0 || m_side.move_of_machine(item) == 0 || m_side.item_name(item).compare(0, 2, "TM") != 0){
            continue;
        }
        bool needed = false;
        for (uint32_t c = from; c < m_script.step_count && !needed; c++){
            const Step& step = m_script.steps[c];
            needed = step.type == StepType::TEACH && step.a == item && is_for(step, m_starter, m_side.edition());
        }
        if (!needed && run_tool("clean_bag", {{"items", m_side.item_name(item)}}).ok){
            log("The bag was full: " + m_side.item_name(item) + " is thrown away.");
            return;
        }
    }
}
bool Engine::talk(const Step& step){
    if (step.person > 0 && !m_side.is_there(step.map, step.person)){
        if (step.condition_count == 0){
            return true;            //  Taken, or gone.
        }
        //  Who comes there may set out only when something happens on the way: a
        //  call, a scene.
        if (m_side.place().map != step.map){
            walk_to_map(step.map);
            return false;
        }
        refused("Nobody is there: " + step_words(m_side, step) + ".");
        return false;
    }
    m_answer = 0;
    return go_and_talk(step.map, step.person, step.x, step.y);
}

bool Engine::buy(const Step& step){
    const int until = std::max<int>(1, step.b);
    const int have = m_side.count_of(step.a);
    if (have >= until){
        return true;
    }
    const std::string item = m_side.item_name(step.a);
    if (step.person == 0 && !walk_to_map(step.map)){
        return false;
    }
    const int money = m_side.money();
    const int spare = money - step.c * 100;
    //  The first one tells the price.
    const std::map<uint16_t, int>::const_iterator price = m_prices.find(step.a);
    int count = 1;
    if (price != m_prices.end() && price->second > 0){
        count = std::min({until - have, spare / price->second, 99});
    }
    if (spare <= 0 || count <= 0){
        log("Not enough money for more: " + std::to_string(have) + " " + item + ".");
        return true;
    }
    Input input = {{"what", "buy"}, {"item", item}, {"count", std::to_string(count)}};
    if (step.person > 0){
        input.push_back({"at", "the clerk"});
        input.push_back({"map_number", std::to_string(step.map)});
        input.push_back({"person_number", std::to_string(step.person)});
    }
    const Did did = run_tool("shop", input);
    const int more = m_side.count_of(step.a) - have;
    if (more > 0){
        m_prices[step.a] = std::max(1, (money - m_side.money()) / more);
        return have + more >= until;
    }
    if (is_under_way(did)){
        return false;
    }
    const std::string said = letters(did.text);
    if (in(said, "enoughmoney")){
        log("Not enough money for " + item + ".");
        return true;
    }
    if (says_full(did.text)){
        make_room();
    }
    refused(did.text);
    return false;
}
bool Engine::sell(const Step& step){
    const int have = m_side.count_of(step.a);
    if (have == 0){
        return true;
    }
    if (step.person == 0 && !walk_to_map(step.map)){
        return false;
    }
    Input input = {{"what", "sell"}, {"item", m_side.item_name(step.a)}, {"count", std::to_string(have)}};
    if (step.person > 0){
        input.push_back({"at", "the clerk"});
        input.push_back({"map_number", std::to_string(step.map)});
        input.push_back({"person_number", std::to_string(step.person)});
    }
    const Did did = run_tool("shop", input);
    if (m_side.count_of(step.a) < have){
        return m_side.count_of(step.a) == 0;
    }
    if (!is_under_way(did)){
        refused(did.text);
    }
    return false;
}

std::vector<int> Engine::members_for(const std::string& who){
    std::vector<int> ret;
    const std::vector<Mate> team = m_side.team();
    for (const std::string& name : words_of(who.c_str())){
        if (name == "LEAD"){
            if (!team.empty()){
                ret.push_back(0);
            }
            continue;
        }
        const int species = m_side.species(name);
        const int family = m_side.family(species);
        for (size_t c = 0; c < team.size(); c++){
            //  (It or what it became: a Magikarp is not a Gyarados yet.)
            if (family != 0 && !team[c].egg && team[c].dex >= species && m_side.family(team[c].dex) == family){
                ret.push_back((int)c);
            }
        }
    }
    return ret;
}

bool Engine::teach(const Step& step){
    const int move = m_side.move_of_machine(step.a);
    const std::string item = m_side.item_name(step.a);
    if (m_side.count_of(step.a) == 0){
        throw Trouble{"There is no " + item + " in the bag."};
    }
    const std::vector<int> members = members_for(step.text == nullptr ? "LEAD" : step.text);
    std::string why = "Nobody is there who could learn it.";
    for (const int member : members){
        const std::vector<Mate> team = m_side.team();
        const Mate& mate = team[(size_t)member];
        const auto knows = [&]{
            const std::vector<Mate> now = m_side.team();
            const std::vector<MateMove>& moves = now[(size_t)member].moves;
            return std::any_of(moves.begin(), moves.end(), [&](const MateMove& one){ return one.number == move; });
        };
        if (knows()){
            return true;
        }
        Input input = {{"what", "teach"}, {"item", item}, {"on", std::to_string(member + 1)}};
        if (mate.moves.size() >= 4){
            const MoveChoice choice = choose_move(m_side, mate, move, m_side.is_field_move(move));
            if (!choice.learn){
                if (m_side.is_field_move(move)){
                    why = mate.species + " has no move that it could forget.";
                    continue;
                }
                log(mate.species + " keeps its moves: " + item + " is not worth more.");
                return true;
            }
            m_forget = choice.forget;
            input.push_back({"forget", choice.forget});
        }
        const Did did = run_tool("item", input);
        settle();
        m_forget.clear();
        if (knows()){
            log(mate.species + " learned the move of " + item + ".", Tone::GOOD);
            return true;
        }
        why = did.text;
    }
    refused(item + ": " + why);
    return false;
}

bool Engine::use(const Step& step){
    const std::string item = m_side.item_name(step.a);
    const int have = m_side.count_of(step.a);
    if (have == 0){
        throw Trouble{"There is no " + item + " in the bag."};
    }
    Input input = {{"what", "use"}, {"item", item}};
    if (step.map != NO_MAP && (step.person > 0 || step.x >= 0)){
        //  In front of it first: what it says is read, and he looks at it.
        if (step.person > 0 && !m_side.is_there(step.map, step.person)){
            return true;
        }
        if (!go_and_talk(step.map, step.person, step.x, step.y)){
            return false;
        }
        settle();
        m_from_talk = true;
    }else if (step.text != nullptr && step.text[0] != '\0'){
        const std::vector<int> members = members_for(step.text);
        if (members.empty()){
            throw Trouble{"Nobody of the team is meant with \"" + std::string(step.text) + "\"."};
        }
        input.push_back({"on", std::to_string(members[0] + 1)});
    }
    const Did did = run_tool("item", input);
    if (did.ok || m_side.count_of(step.a) < have || m_side.battle() != 0){
        return true;
    }
    refused(did.text);
    return false;
}

void Engine::wander(uint16_t map, int x, int y){
    int other_x = 0;
    int other_y = 0;
    const Place place = m_side.place();
    if (place.map == map){
        //  A trainer who came out of the grass stays where he walked to.
        m_side.free_ground(map, x, y);
    }
    if (place.map != map || std::abs(place.x - x) + std::abs(place.y - y) > 1){
        is_under_way(run_tool("walk_to", {
            {"map_number", std::to_string(map)}, {"x", std::to_string(x)}, {"y", std::to_string(y)}, {"wild", "stop"},
        }));
        return;
    }
    if (!m_side.beside(map, x, y, other_x, other_y)){
        throw Trouble{"There is no place for wild Pokemon at " + place.words + "."};
    }
    const int battles = m_battles;
    bool there = place.x == x && place.y == y;
    for (int c = 0; c < 40 && m_battles == battles; c++){
        const Did did = run_tool("walk_to", {
            {"map_number", std::to_string(map)}, {"x", std::to_string(there ? other_x : x)}, {"y", std::to_string(there ? other_y : y)},
            {"wild", "stop"},
        });
        if (is_under_way(did) || !did.ok || m_side.battle() != 0 || !m_side.free_to_walk()){
            settle();
            return;
        }
        there = !there;
    }
}

bool Engine::catch_one(const Step& step){
    if (m_side.balls() < std::max<int>(1, step.a)){
        throw Trouble{"There are not enough balls to catch " + std::string(step.text) + "."};
    }
    if (m_side.team().size() >= 6){
        throw Trouble{"The team is full: " + std::string(step.text) + " would go to the PC."};
    }
    wander(step.map, step.x, step.y);
    return false;
}

bool Engine::fly(uint16_t map){
    if (m_side.place().map == map){
        return true;
    }
    if (m_refused < 2){
        //  Two places have another name on the town map.
        const std::string name = m_side.map_name(map);
        const std::string town = m_side.generation() == 1 ? name : name == "Route 23" ? "Indigo Plateau" : name == "Silver Cave Outside" ? "Silver Cave" : name;
        const Did did = run_tool("field_move", {{"move", "fly"}, {"to", town}});
        if (m_side.place().map == map){
            return true;
        }
        if (in(did.text, "only works outside")){
            is_under_way(run_tool("walk_to", {{"to", "outside"}, {"wild", "stop"}}));
            return false;
        }
        m_refused++;
        log("No flight to " + m_side.map_name(map) + ": " + did.text);
        if (m_refused < 2){
            return false;
        }
    }
    //  On foot then.
    return walk_to_map(map);
}
bool Engine::push(const Step& step){
    if (!walk_to_map(step.map)){
        return false;
    }
    int x = 0;
    int y = 0;
    if (!m_side.where_is(step.map, step.person, x, y)){
        refused("The boulder is not there.");
        return false;
    }
    if (x == step.a && y == step.b){
        return true;
    }
    const Did did = run_tool("field_move", {
        {"move", "strength"}, {"x", std::to_string(x)}, {"y", std::to_string(y)},
        {"to_x", std::to_string(step.a)}, {"to_y", std::to_string(step.b)},
    });
    if (did.ok){
        if (in(did.text, "fell through")){
            return true;
        }
        return m_side.where_is(step.map, step.person, x, y) && x == step.a && y == step.b;
    }
    if (in(did.text, "finds no pushes")){
        refused(did.text);
        if (m_refused == 1){
            //  Perhaps only from where he stands: up to it first.
            go_and_talk(step.map, step.person, 0, 0);
        }else if (!m_no_center){
            //  From outside and back in: every boulder lies at its first place.
            heal_at_center();
        }
        return false;
    }
    if (!is_under_way(did)){
        refused(did.text);
    }
    return false;
}
bool Engine::field(const Step& step){
    const std::string move = letters(step.text == nullptr ? "" : step.text);
    if (move == "fly"){
        return fly(step.a);
    }
    if (move == "strength"){
        return push(step);
    }
    if (step.x < 0 && step.person == 0){
        const Did did = run_tool("field_move", {{"move", move}});
        if (!did.ok){
            refused(did.text);
        }
        return did.ok;
    }
    //  Up to it. In the later games A asks whether to use the move at once; in
    //  the first ones nothing answers, but the player looks at it then.
    m_said_yes = false;
    Input input = {{"map_number", std::to_string(step.map)}, {"wild", "stop"}};
    if (step.person > 0){
        input.push_back({"person_number", std::to_string(step.person)});
    }else{
        input.push_back({"x", std::to_string(step.x)});
        input.push_back({"y", std::to_string(step.y)});
    }
    if (is_under_way(run_tool("talk", input))){
        return false;
    }
    settle();
    if (m_said_yes){
        return true;
    }
    const Did did = run_tool("field_move", {{"move", move == "rocksmash" ? "rock_smash" : move}});
    if (!did.ok){
        refused(did.text);
    }
    return did.ok;
}

bool Engine::elevator(const Step& step){
    if (!walk_to_map(step.map)){
        return false;
    }
    const Did did = run_tool("elevator", {{"floor", step.text == nullptr ? "" : step.text}});
    if (m_side.place().map != step.map){
        return true;
    }
    if (!is_under_way(did)){
        refused(did.text);
    }
    return false;
}

bool Engine::lead(const Step& step){
    const std::vector<int> members = members_for(step.text == nullptr ? "" : step.text);
    if (members.empty()){
        throw Trouble{"Nobody of the team is meant with \"" + std::string(step.text == nullptr ? "" : step.text) + "\"."};
    }
    if (members[0] == 0){
        return true;
    }
    const std::vector<Mate> team = m_side.team();
    const auto name = [](const Mate& mate){
        return mate.nickname.empty() ? mate.species : mate.nickname;
    };
    const Did did = choose({"START", "POKeMON", name(team[(size_t)members[0]]), "SWITCH", name(team[0])});
    choose({"CLOSE"});
    const std::vector<int> now = members_for(step.text);
    if (!now.empty() && now[0] == 0){
        return true;
    }
    refused(did.text);
    return false;
}

bool Engine::puzzle(const Step& step){
    if ((Puzzle)step.a == Puzzle::VERMILION_CANS){
        if (!walk_to_map(step.map)){
            return false;
        }
        int x = 0;
        int y = 0;
        if (!m_side.switch_can(x, y)){
            return true;
        }
        go_and_talk(step.map, 0, x, y);
        return false;
    }
    if ((Puzzle)step.a == Puzzle::POKE_FLUTE_RADIO){
        const Place place = m_side.place();
        if (place.map != step.map || place.x != step.x || place.y != step.y){
            walk(step);
            return false;
        }
        const Did did = run_tool("field_move", {{"move", "radio"}, {"to", "poke flute"}});
        if (!did.ok){
            refused(did.text);
        }
        return did.ok;
    }
    //  A machine or a switch that asks something: b is the answer.
    return go_and_talk(step.map, step.person, step.x, step.y);
}


//
//  What comes in between
//

void Engine::settle(){
    const uint64_t begun = m_console.frames();
    int not_on = 0;
    bool sure = true;
    for (int c = 0; ; c++){
        m_side.look();
        if (!m_side.in_game()){
            //  A dark screen for a moment; or the title after the credits.
            if (++not_on >= 4){
                log("The game is at its title screen: on from the save.");
                if (!load_save()){
                    throw GiveUp{NO_SAVE, false};
                }
                not_on = 0;
                continue;
            }
            note("read on", m_side.run("talk", {}));
            continue;
        }
        if (m_side.battle() != 0){
            fight();
            //  The map comes back, and what its script does after the battle.
            m_console.wait(ClaudePlays::frames_time(40));
            sure = false;
            continue;
        }
        const Question question = m_side.question();
        if (question){
            answer(question);
            sure = false;
            continue;
        }
        if (m_side.free_to_walk()){
            if (sure){
                break;
            }
            //  What an answer does may come a few frames after its text: a switch
            //  would be pressed once more.
            m_console.wait(ClaudePlays::frames_time(16));
            sure = true;
            continue;
        }
        sure = false;
        if (c > 400 || m_console.frames() - begun > 40 * MINUTE){
            throw Trouble{"Something runs on and on at " + m_side.place().words + "."};
        }
        note("read on", m_side.run("talk", {}));
    }
    m_from_talk = false;
    if (!m_options_set){
        m_options_set = true;
        const Did did = m_side.set_options();
        note("options", did);
        log(did.text, did.ok ? Tone::PLAIN : Tone::BAD);
        m_side.look();
    }
}

bool Engine::wants_to_catch(int dex) const{
    if (m_train_to > 0 || m_step == nullptr){
        return false;
    }
    if (m_step->type == StepType::CATCH){
        for (const std::string& name : words_of(m_step->text)){
            if (m_side.species(name) == dex){
                return true;
            }
        }
        return false;
    }
    if (!m_from_talk || !has(*m_step, STEP_CATCH)){
        return false;
    }
    //  Not what comes out of the water on the way to it.
    for (uint32_t c = m_step->first_condition; c < m_step->first_condition + m_step->condition_count; c++){
        const Condition& condition = m_script.conditions[c];
        if (condition.what == What::SPECIES && !condition.is_not){
            return condition.a == dex;
        }
    }
    return true;
}

void Engine::fight(){
    const bool wild = m_side.battle() == 1;
    const Place place = m_side.place();
    const bool trains = m_train_to > 0 || (m_step != nullptr && m_step->type == StepType::TRAIN);
    const std::pair<int, int> foe = m_side.foe();
    const std::vector<Mate> before = m_side.team();
    m_battles++;
    m_listener.battle(!wild);

    std::string what = "win";
    if (wild){
        const Mate* const first = [&]{
            for (const Mate& mate : before){
                if (!mate.egg && mate.hp > 0){
                    return &mate;
                }
            }
            return (const Mate*)nullptr;
        }();
        const int hp = first == nullptr ? 0 : percent(first->hp, first->max_hp);
        const int level = first == nullptr ? 0 : first->level;
        const bool useful = foe.second * 3 >= level;
        const bool fights =
            trains ? hp >= 30 && foe.second <= level + 6 :
            m_from_talk || (m_step != nullptr && has(*m_step, STEP_FIGHT_WILD)) ||
            (hp >= 50 && useful && foe.second <= level + 2);
        what = wants_to_catch(foe.first) && m_side.balls() > 0 ? "catch" : fights ? "win" : "run";
    }
    const bool catches = what == "catch";

    std::string said;
    int medicine = 0;
    int failures = 0;
    for (int c = 0; m_side.battle() != 0; c++){
        if (c > 150){
            throw Trouble{"The battle does not end at " + place.words + "."};
        }
        const Question question = m_side.question();
        if (question){
            answer(question);
            continue;
        }
        const Did did = run_tool("battle", {{"what", what}, {"stop_below", what == "catch" && !m_from_talk ? "15" : "30"}});
        said += did.text;
        if (m_side.battle() == 0){
            break;
        }
        if (m_side.question()){
            continue;
        }
        if (in(did.text, "in the Safari Zone only") && what != "run"){
            what = "run";
            continue;
        }
        if (in(did.text, "the HP are low")){
            if (wild && what == "win" && !m_from_talk){
                what = "run";
                continue;
            }
            //  Something from the bag, if it brings more than one more hit.
            const int fighter = m_side.fighter();
            const std::vector<Mate> team = m_side.team();
            uint16_t best = 0;
            int brings = 0;
            if (fighter >= 0 && fighter < (int)team.size()){
                const int missing = team[(size_t)fighter].max_hp - team[(size_t)fighter].hp;
                for (const std::pair<uint16_t, int>& one : m_side.medicine()){
                    if (one.second > brings && brings < missing){
                        best = one.first;
                        brings = one.second;
                    }
                }
                brings = percent(brings, team[(size_t)fighter].max_hp);
            }
            if (best != 0 && brings >= 30 && medicine < 5 && failures < 3){
                medicine++;
                const Did healed = run_tool("battle", {
                    {"what", "item"}, {"name", m_side.item_name(best)}, {"on", std::to_string(fighter + 1)},
                });
                said += healed.text;
                failures += healed.ok ? 0 : 1;
            }
            continue;
        }
        if (!did.ok || in(did.text, "did not work eight times")){
            failures++;
            if (what == "catch"){
                what = m_side.balls() > 0 && failures < 3 ? "catch" : m_from_talk ? "win" : "run";
            }else if (what == "run"){
                what = "win";
            }else if (failures >= 8){
                throw Trouble{"The battle does not go on: " + did.text};
            }else{
                m_console.wait(ClaudePlays::frames_time(60));
                m_side.look();
            }
        }
    }

    m_side.look();
    const std::string words = letters(said);
    const std::vector<Mate> after = m_side.team();
    const bool healed = std::all_of(after.begin(), after.end(), [](const Mate& mate){ return mate.egg || mate.hp == mate.max_hp; });
    if (
        in(words, "blackedout") || in(words, "whitedout") ||
        //  (Some battles may be lost: the rival's in the Burned Tower. The story
        //  goes on there, and through the floor.)
        (in(said, "it was lost") && healed && m_side.place().map != place.map && !(m_step != nullptr && m_step->condition_count > 0 && holds(*m_step)))
    ){
        m_from_talk = false;
        throw Lost{place.words};
    }
    if (catches && in(said, " was caught")){
        const std::vector<Mate> now = m_side.team();
        const std::string species = now.size() > before.size() ? now.back().species : std::string("a Pokemon");
        log("Caught: " + species + ".", Tone::GOOD);
        m_listener.caught(species);
    }
}

bool Engine::answer_new_move(const Question& question){
    const std::string end = tail(question.asked, 110);
    const bool asks_room = in(end, "makeroom") || in(end, "olderm");
    const bool asks_stop = in(end, "abandonlearning") || in(end, "stoplearning");
    const bool asks_which = in(end, "forgotten") && question.find("YES") < 0;
    if (!asks_room && !asks_stop && !asks_which){
        return false;
    }

    //  "... is trying to learn EMBER ... make room for EMBER?"
    if (m_forget.empty()){
        int move = 0;
        for (const char* const words : {"makeroomfor", "istryingtolearn", "abandonlearning", "stoplearning"}){
            const size_t at = question.asked.rfind(words);
            if (at == std::string::npos){
                continue;
            }
            const std::string rest = question.asked.substr(at + std::string(words).size(), 14);
            for (size_t c = rest.size(); c >= 3 && move == 0; c--){
                move = m_side.move_by_name(rest.substr(0, c));
            }
            if (move != 0){
                break;
            }
        }
        const std::vector<Mate> team = m_side.team();
        int who = -1;
        for (size_t c = 0; c < team.size() && who < 0; c++){
            const std::string name = letters(team[c].nickname.empty() ? team[c].species : team[c].nickname);
            if (!name.empty() && team[c].moves.size() >= 4 && in(question.asked, name + "istrying")){
                who = (int)c;
            }
        }
        if (who < 0 && m_side.battle() != 0){
            who = m_side.fighter();
        }
        if (who < 0 || who >= (int)team.size()){
            who = 0;
        }
        if (!team.empty()){
            const MoveChoice choice = choose_move(m_side, team[(size_t)who], move, false);
            m_forget = choice.learn ? choice.forget : "-";
            const std::string name = move == 0 ? std::string("the new move") : "move " + std::to_string(move);
            log(team[(size_t)who].species + (choice.learn ? " forgets " + choice.forget + " for a new move." : " does not learn " + name + "."));
        }
    }
    const bool learns = !m_forget.empty() && m_forget != "-";
    std::vector<std::string> words;
    if (asks_room){
        words = learns ? std::vector<std::string>{"YES", m_forget} : std::vector<std::string>{"NO", "YES"};
    }else if (asks_stop){
        words = {learns ? "NO" : "YES"};
    }else{
        words = {learns && question.find(m_forget) >= 0 ? m_forget : std::string("BACK")};
    }
    choose(words);
    if (!asks_stop || !learns){
        m_forget.clear();
    }
    return true;
}

void Engine::answer(const Question& question){
    if (question.naming){
        run_tool("type_name", {{"name", m_side.generation() == 1 ? "BLUE" : "SILVER"}});
        return;
    }
    std::string key = tail(question.asked, 60);
    for (const std::string& entry : question.entries){
        key += "|" + entry;
    }
    const int times = ++m_asked[key];
    if (times > 16){
        throw Trouble{"The same question comes again and again: " + key};
    }
    if (times <= 8 && answer_new_move(question)){
        return;
    }
    if (question.party){
        choose({"BACK"});
        return;
    }
    const std::string end = tail(question.asked, 90);
    const auto say = [&](const std::string& word){
        m_said_yes = m_said_yes || word == "YES";
        choose({word});
    };
    if (question.find("NO") >= 0 && (in(end, "nickname") || in(end, "phonenumber") || in(end, "yournumber"))){
        say("NO");
        return;
    }
    if (m_step != nullptr && m_train_to == 0){
        std::vector<std::string> answers =
            m_step->type == StepType::WALK || m_step->type == StepType::TALK ? words_of(m_step->text) : std::vector<std::string>();
        if (m_step->type == StepType::PUZZLE){
            answers = {m_step->b != 0 ? "YES" : "NO"};
        }
        //  The next one that is in this menu; at the end from the first one again.
        for (size_t c = 0; c < answers.size(); c++){
            const size_t at = (m_answer + c) % answers.size();
            if (question.find(answers[at]) >= 0){
                m_answer = at + 1;
                say(answers[at]);
                return;
            }
        }
    }
    if (question.find("YES") >= 0 && question.find("NO") >= 0){
        say(times % 4 == 3 ? "NO" : "YES");
        return;
    }
    for (const char* const word : {"CANCEL", "QUIT", "EXIT", "LOG OFF", "TURN OFF"}){
        if (question.find(word) >= 0){
            choose({times % 4 == 3 ? std::string("BACK") : std::string(word)});
            return;
        }
    }
    if (times % 3 == 2){
        choose({"BACK"});
    }else{
        choose({question.entries[(size_t)(times / 3) % question.entries.size()]});
    }
}


//
//  The team
//

bool Engine::care(){
    const std::vector<Mate> team = m_side.team();
    if (team.empty()){
        return false;
    }
    const Mate& first = team[0];
    double left = 0;
    double full = 0;
    for (const MateMove& move : first.moves){
        const double worth = m_side.worth(first.dex, move.number, std::vector<int>());
        if (worth >= 25){
            left += worth * move.pp;
            full += worth * move.full_pp;
        }
    }
    const bool low_pp = full > 0 && left < full * 0.15;
    const int hp = percent(first.hp, first.max_hp);
    const bool no_center = m_no_center || (m_step != nullptr && m_train_to == 0 && has(*m_step, STEP_NO_CENTER));
    //  Who trains goes back again and again. On a long way, less and less.
    const bool trains = m_train_to > 0 || (m_step != nullptr && (m_step->type == StepType::TRAIN || m_step->type == StepType::CATCH));
    if (trains){
        m_heals = 0;
    }
    const int limit = m_heals >= 5 ? 12 : m_heals >= 2 ? 25 : 40;
    if (hp >= limit && !low_pp && !(first.ill && m_heals == 0)){
        return false;
    }
    //  Items first where it is far, or not possible, to go back.
    if ((no_center || m_heals >= 2) && first.hp > 0 && hp < limit && heal_with_items(70)){
        return true;
    }
    if (no_center){
        return false;
    }
    if (hp >= limit && m_heals >= 6){
        return false;
    }
    m_heals++;
    if (!heal_at_center()){
        m_no_center = true;
        return first.hp > 0 && heal_with_items(70);
    }
    return true;
}
bool Engine::heal_with_items(int until_percent){
    bool ret = false;
    for (int c = 0; c < 8; c++){
        const std::vector<Mate> team = m_side.team();
        if (team.empty() || team[0].hp == 0 || percent(team[0].hp, team[0].max_hp) >= until_percent){
            break;
        }
        const int missing = team[0].max_hp - team[0].hp;
        uint16_t best = 0;
        int brings = 0;
        for (const std::pair<uint16_t, int>& one : m_side.medicine()){
            if (one.second > brings && brings < missing){
                best = one.first;
                brings = one.second;
            }
        }
        if (best == 0){
            break;
        }
        run_tool("item", {{"what", "use"}, {"item", m_side.item_name(best)}, {"on", "1"}});
        settle();
        const std::vector<Mate> now = m_side.team();
        if (now.empty() || now[0].hp <= team[0].hp){
            break;
        }
        ret = true;
    }
    return ret;
}
bool Engine::heal_at_center(){
    for (int c = 0; c < 80; c++){
        const Did did = run_tool("heal", {{"wild", "stop"}});
        if (did.ok && in(did.text, "is healed")){
            settle();
            if (m_options.save_after_healing){
                save(m_segment);
            }
            return true;
        }
        if (in(did.text, "finds no way")){
            return false;
        }
        settle();
    }
    throw Trouble{"The way to the Pokemon Center does not end, now at " + m_side.place().words + "."};
}


}
}
}

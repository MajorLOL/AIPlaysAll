/*  AIPlaysAll Auto Story of the DS games: plays a battle
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stddef.h>
#include <stdint.h>
#include <algorithm>
#include <array>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include "DsStory_Battle.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DsStory{

namespace{

//  All in pictures, 60 a second.
constexpr uint64_t TOUCH_AGAIN = 20;        //  the game answers a touch within 4
constexpr uint64_t NO_BATTLE = 1800;        //  from the field into the battle
constexpr uint64_t QUIET = 1200;            //  longer than any animation or text
constexpr uint64_t TOO_QUIET = 7200;
//  Touches without an answer, and choices for the same question.
constexpr uint32_t MAX_TOUCHES = 60;
constexpr uint32_t MANY_CHOICES = 8;
constexpr uint32_t MAX_CHOICES = 30;
//  Touches in one turn. Even six Pokemon with new moves need less.
constexpr uint32_t MAX_INPUTS = 500;

//  On no button of a question, and on nothing that matters in the others.
constexpr Touch NEUTRAL{128, 104};

const char* name_of(BattleKind kind){
    switch (kind){
    case BattleKind::WILD:          return "wild";
    case BattleKind::TRAINER:       return "trainer";
    case BattleKind::CATCH_LESSON:  return "catching lesson";
    case BattleKind::SAFARI:        return "safari";
    case BattleKind::PAL_PARK:      return "Pal Park";
    case BattleKind::LINK:          return "link";
    case BattleKind::FRONTIER:      return "frontier";
    }
    return "?";
}
const char* name_of(BattlePhase phase){
    switch (phase){
    case BattlePhase::STARTING:     return "starting";
    case BattlePhase::RUNNING:      return "running";
    case BattlePhase::ENDING:       return "ending";
    case BattlePhase::EVOLVING:     return "evolving";
    case BattlePhase::DONE:         return "done";
    }
    return "?";
}
const char* name_of(BattleQuestion question){
    switch (question){
    case BattleQuestion::OTHER:             return "unknown";
    case BattleQuestion::FORGET_MOVE:       return "forget a move?";
    case BattleQuestion::GIVE_UP_MOVE:      return "give up on the move?";
    case BattleQuestion::USE_NEXT_POKEMON:  return "use the next Pokemon?";
    case BattleQuestion::SWITCH_POKEMON:    return "switch?";
    case BattleQuestion::NICKNAME:          return "nickname?";
    }
    return "?";
}
const char* name_of(Ailment ailment){
    switch (ailment){
    case Ailment::NONE:         return "";
    case Ailment::SLEEP:        return " asleep";
    case Ailment::POISON:       return " poisoned";
    case Ailment::BURN:         return " burned";
    case Ailment::FREEZE:       return " frozen";
    case Ailment::PARALYSIS:    return " paralyzed";
    case Ailment::BAD_POISON:   return " badly poisoned";
    }
    return "";
}
std::string describe(const Battler& battler){
    std::string text = std::string(battler.shiny ? "shiny " : "") + species_name(battler.species) + " L" + std::to_string(battler.level) +
        " " + std::to_string(battler.hp) + "/" + std::to_string(battler.max_hp) + name_of(battler.ailment());
    if (battler.confused != 0){
        text += " confused";
    }
    return text;
}

}


const char* to_string(BattleOutcome::End end){
    switch (end){
    case BattleOutcome::End::WON:           return "won";
    case BattleOutcome::End::LOST:          return "lost";
    case BattleOutcome::End::DRAW:          return "a draw";
    case BattleOutcome::End::CAUGHT:        return "caught";
    case BattleOutcome::End::RAN:           return "ran away";
    case BattleOutcome::End::ENEMY_FLED:    return "the enemy fled";
    case BattleOutcome::End::LEFT_OPEN:     return "left open for the player";
    case BattleOutcome::End::UNKNOWN:       return "over, result unknown";
    }
    return "?";
}

std::string describe(const BattleOutcome& outcome){
    std::string text = to_string(outcome.end);
    if (outcome.end == BattleOutcome::End::CAUGHT && outcome.caught != 0){
        text += std::string(" ") + species_name(outcome.caught);
    }
    text += " after " + std::to_string(outcome.turns) + (outcome.turns == 1 ? " turn" : " turns") + ", " + std::to_string(outcome.pictures / 60) + " s";
    for (const ItemStack& stack : outcome.used){
        text += ", " + std::to_string(stack.count) + "x " + item_name(stack.item);
    }
    for (const BattleOutcome::Learned& learned : outcome.learned){
        text += std::string(", ") + species_name(learned.species) + " learned " + move_name(learned.move);
        if (learned.forgot != 0){
            text += std::string(" for ") + move_name(learned.forgot);
        }
    }
    for (const BattleOutcome::Evolved& evolved : outcome.evolved){
        text += std::string(", ") + species_name(evolved.from) + " became " + species_name(evolved.into);
    }
    return text;
}

std::string describe(const BattleState& state){
    std::string text = std::string(name_of(state.kind)) + (state.doubles ? " double" : "") + " battle, " + name_of(state.phase) +
        ", turn " + std::to_string(state.turn) + ", asks " + to_string(state.ask);
    if (state.ask != BattleAsk::BUSY){
        text += " of " + std::to_string(state.asked_battler);
    }
    if (state.ask == BattleAsk::YES_NO){
        text += std::string(" (") + name_of(state.yes_no) + ")";
    }
    if (state.new_move != 0){
        text += std::string(", new move ") + move_name(state.new_move);
    }
    if (state.result != BattleResult::NONE){
        text += ", result " + std::to_string((int)state.result);
    }
    if (state.trainers[1] != 0){
        text += ", trainer " + std::to_string(state.trainers[1]);
    }
    for (const Battler& battler : state.battlers){
        text += "; " + std::to_string(battler.id) + ": " + describe(battler);
        if (battler.is_enemy()){
            continue;
        }
        for (const BattleMove& move : battler.moves){
            if (move.id != 0){
                text += std::string(", ") + move_name(move.id) + " " + std::to_string(move.pp) + (move.usable ? "" : " (not usable)");
            }
        }
    }
    return text;
}


BattleError::BattleError(const std::string& problem, std::string state)
    : std::runtime_error(problem + " The game shows: " + state)
    , m_state(std::move(state))
{}


namespace{

class BattlePlayer{
public:
    BattlePlayer(DsConsole& console, const BattlePlan& plan, const BattleLog& log)
        : m_console(console)
        , m_memory(console)
        , m_plan(plan)
        , m_log(log)
        , m_start(console.frames())
        , m_changed(console.frames())
    {}

    BattleOutcome play();

private:
    //  All that is looked at in one picture.
    struct Look{
        SceneInfo scene;
        UiFrame frame;
        std::optional<BattleState> battle;
        std::optional<EvolutionState> evolution;
        std::optional<SummaryState> summary;
        std::optional<NamingState> naming;
    };
    //  What to do about it.
    struct Input{
        enum Kind : uint8_t{ WAIT, TAP, PRESS, HURRY, STOP };
        Kind kind = WAIT;
        TouchBox box{0, 0, 0, 0};
        uint16_t buttons = 0;
    };
    //  Two looks with the same Key: the game did nothing with the last input.
    struct Key{
        Scene scene = Scene::UNKNOWN;
        BattlePhase phase = BattlePhase::STARTING;
        BattleAsk ask = BattleAsk::BUSY;
        uint8_t battler = 0;
        uint32_t turn = 0;
        BattleQuestion question = BattleQuestion::OTHER;
        uint16_t new_move = 0;
        uint8_t pocket = 0;
        uint8_t page = 0;
        uint16_t item = 0;
        uint8_t place = 0;
        EvolutionStep step = EvolutionStep::BUSY;
        int cursor = 0;
        uint32_t state = 0;

        bool operator==(const Key&) const = default;
    };
    //  A choice for one turn of one battler, until it is known what came of it.
    struct Pending{
        BattleState state;          //  when it was made
        Action action;
        //  A touch that can be the last one was done. What may still be asked
        //  for the same choice; BUSY: nothing.
        bool given = false;
        BattleAsk goes_on = BattleAsk::BUSY;

        void was_given(BattleAsk next = BattleAsk::BUSY){
            given = true;
            goes_on = next;
        }
    };

private:
    Look look() const;
    static Key key_of(const Look& now);
    std::string describe_now(const Look& now) const;
    [[noreturn]] void fail(const std::string& problem, const Look& now) const;
    void log(const std::string& text) const;

    void frame(uint16_t buttons = BUTTON_NONE, std::optional<Touch> touch = std::nullopt);
    void give(const Input& input, const Look& now);
    bool same_question(const Key& key) const;

    static Input wait(){ return Input(); }
    static Input hurry(){ return Input{Input::HURRY, {0, 0, 0, 0}, 0}; }
    static Input stop(){ return Input{Input::STOP, {0, 0, 0, 0}, 0}; }
    static Input tap(const TouchBox& box){ return Input{Input::TAP, box, 0}; }
    static Input press(uint16_t buttons){ return Input{Input::PRESS, {0, 0, 0, 0}, buttons}; }

    Input decide(const Look& now);
    Input decide_battle(const BattleState& state);
    Input answer(const BattleState& state);
    Input choose_who_goes_in(const BattleState& state);
    Input in_the_bag(const BattleState& state);
    Input keyboard(const Look& now) const;
    Input evolution(const Look& now);
    Input menu(const std::optional<MenuState>& menu, bool yes) const;

    void see(const BattleState& state);
    void choose(const BattleState& state);
    void settle(const BattleState& state, bool same_moment);
    void refused(const Pending& choice);
    void taken(const Pending& choice);
    void use_up(uint16_t item);
    void not_in_the_bag(uint16_t item);
    MoveDecision decision_about(const BattleState& state, uint16_t move) const;
    BattleOutcome finish(BattleOutcome::End end);

private:
    DsConsole& m_console;
    GameMemory m_memory;
    const BattlePlan& m_plan;
    const BattleLog& m_log;
    BattleOutcome m_outcome;
    BattleMemory m_battle;

    uint64_t m_start;
    bool m_seen = false;                //  the battle has begun
    BattleResult m_result = BattleResult::NONE;

    //  The bag of the battle is a copy that the game writes back at the end. So
    //  what was used is counted here.
    std::optional<Bag> m_bag;
    std::vector<Pokemon> m_first_party;
    std::vector<Pokemon> m_party;       //  as it was last seen
    std::array<uint16_t, 4> m_standing{};

    std::optional<Pending> m_pending;
    uint32_t m_choices = 0;             //  for the same turn and battler
    uint32_t m_choices_turn = 0;
    uint8_t m_choices_battler = 0;
    int m_next = -1;                    //  who goes in after a faint
    uint8_t m_not_next = 0;             //  bits by slot: the game refused them
    uint32_t m_unknown_questions = 0;
    uint32_t m_move_screens = 0;        //  how often it asked which move to forget
    uint16_t m_move_decided = 0;        //  written in the log already
    bool m_wants_to_run = false;        //  after a faint

    //  The last input, and how long the game has looked the same.
    Key m_key;
    uint64_t m_changed;
    std::optional<Key> m_given;
    uint64_t m_given_at = 0;
    uint32_t m_touches = 0;
    uint32_t m_inputs = 0;              //  in the same turn
    uint32_t m_inputs_turn = 0;
};


//
//  Looking
//

BattlePlayer::Look BattlePlayer::look() const{
    Look now;
    now.scene = m_memory.scene();
    now.frame = m_memory.frame();
    now.battle = m_memory.battle();
    if (now.scene.scene == Scene::EVOLUTION || now.scene.below == Scene::EVOLUTION){
        now.evolution = m_memory.evolution();
    }
    if (now.scene.scene == Scene::SUMMARY){
        now.summary = m_memory.summary();
    }
    if (now.scene.scene == Scene::NAMING){
        now.naming = m_memory.naming();
    }
    return now;
}

BattlePlayer::Key BattlePlayer::key_of(const Look& now){
    Key key;
    key.scene = now.scene.scene;
    if (now.battle){
        const BattleState& state = *now.battle;
        key.phase = state.phase;
        key.ask = state.ask;
        key.battler = state.asked_battler;
        key.turn = state.turn;
        key.question = state.yes_no;
        key.new_move = state.new_move;
        key.pocket = state.bag_pocket;
        key.page = state.bag_page;
        key.item = state.bag_selected;
        key.place = state.party_selected;
        if (state.ask == BattleAsk::BUSY){
            //  Only to see that something goes on.
            key.cursor = (now.frame.text_printing ? 1 : 0) + (now.frame.fade_running ? 2 : 0);
            for (const Battler& battler : state.battlers){
                key.state = key.state * 31 + (uint32_t)battler.hp * 4 + battler.species;
            }
        }
    }
    if (now.evolution){
        key.step = now.evolution->step;
        key.cursor = now.evolution->menu ? now.evolution->menu->cursor : 0;
        key.state = now.scene.state * 2 + (now.frame.text_waits_for_button ? 1u : 0u);
    }
    if (now.summary){
        key.cursor = now.summary->cursor + (now.summary->message ? 8 : 0) + (now.summary->accepts_input ? 16 : 0);
    }
    if (now.naming){
        key.cursor = now.naming->cursor_x + now.naming->cursor_y * 16 + (now.naming->accepts_input ? 256 : 0);
    }
    return key;
}

std::string BattlePlayer::describe_now(const Look& now) const{
    std::string text = std::string(to_string(now.scene.scene)) + (now.scene.running ? "" : " (not running)") + " state " + std::to_string(now.scene.state);
    if (now.battle){
        text += ", " + describe(*now.battle);
    }
    if (now.evolution){
        text += std::string(", ") + species_name(now.evolution->from) + " into " + species_name(now.evolution->into) + " step " + std::to_string((int)now.evolution->step);
    }
    text += std::string(", text ") + (now.frame.text_printing ? "prints" : now.frame.text_waits_for_button ? "waits" : "none") + (now.frame.fade_running ? ", fades" : "");
    const std::string problem = m_memory.problem();
    return problem.empty() ? text : text + ", " + problem;
}

void BattlePlayer::fail(const std::string& problem, const Look& now) const{
    throw BattleError(problem, describe_now(now));
}

void BattlePlayer::log(const std::string& text) const{
    if (m_log){
        m_log(text);
    }
}


//
//  Touching
//

void BattlePlayer::frame(uint16_t buttons, std::optional<Touch> touch){
    m_console.frame(buttons, touch);
}

bool BattlePlayer::same_question(const Key& key) const{
    return m_given && *m_given == key;
}

void BattlePlayer::give(const Input& input, const Look& now){
    const Key key = key_of(now);
    m_touches = same_question(key) ? m_touches + 1 : 0;
    if (m_touches > MAX_TOUCHES){
        fail("The game doesn't answer to the touch screen or the buttons.", now);
    }
    const uint32_t turn = now.battle ? now.battle->turn : 0;
    m_inputs = turn == m_inputs_turn ? m_inputs + 1 : 0;
    m_inputs_turn = turn;
    if (m_inputs > MAX_INPUTS){
        fail("The battle goes in circles.", now);
    }

    //  The harmless ways out in turn: longer, beside the middle, and in between
    //  B, which closes a menu that lies on top or does nothing.
    uint16_t buttons = input.kind == Input::PRESS ? input.buttons : (uint16_t)0;
    std::optional<Touch> touch;
    uint64_t longest = 8;
    if (input.kind == Input::TAP){
        const TouchBox& box = input.box;
        touch = box.middle();
        switch (m_touches < 4 ? 0 : m_touches % 4){
        case 1:
            longest = 24;
            break;
        case 2:
            touch = Touch{(box.left * 3 + box.right) / 4, (box.top * 3 + box.bottom) / 4};
            break;
        case 3:
            buttons = BUTTON_B;
            touch.reset();
            break;
        default:
            break;
        }
    }else if (m_touches >= 4 && m_touches % 2 == 1){
        longest = 24;
    }
    if (m_touches == 4){
        log("The game doesn't take it: " + describe_now(now));
    }

    //  Until the game does something with it, or has surely seen it.
    m_given = key;
    m_given_at = m_console.frames();
    for (uint64_t c = 0; c < longest; c++){
        frame(buttons, touch);
        if (c >= 1){
            const Look then = look();
            if (!(key_of(then) == key) || (longest == 8 && c >= 3 && (touch ? then.frame.touching : (then.frame.held & buttons) == buttons))){
                break;
            }
        }
    }
    //  And lets go until it has seen that too.
    for (uint64_t c = 0; c < 8; c++){
        frame();
        const UiFrame then = m_memory.frame();
        if (c >= 1 && !then.touching && (then.held & buttons) == 0){
            break;
        }
    }
}


//
//  The loop
//

BattleOutcome BattlePlayer::play(){
    uint32_t over = 0;
    while (true){
        const Look now = look();
        const Key key = key_of(now);
        const uint64_t time = m_console.frames();
        if (!(key == m_key)){
            m_key = key;
            m_changed = time;
            //  When the same comes back later, it is asked anew.
            m_given.reset();
        }

        //  Is it over?
        const Scene scene = now.scene.scene;
        const bool belongs = scene == Scene::BATTLE || scene == Scene::EVOLUTION || now.scene.below == Scene::BATTLE || now.scene.below == Scene::EVOLUTION;
        m_seen = m_seen || belongs;
        if (!m_seen){
            if (time - m_start > NO_BATTLE){
                fail("No battle has begun.", now);
            }
            frame();
            continue;
        }
        //  After a lost one comes a text on a black screen, and no map is there yet.
        if (!belongs && m_memory.field().value_or(FieldState()).has_task(FieldTask::BLACK_OUT)){
            return finish(m_result == BattleResult::DRAW ? BattleOutcome::End::DRAW : BattleOutcome::End::LOST);
        }
        if (!belongs && scene != Scene::LOADING && scene != Scene::UNKNOWN){
            if (scene == Scene::OPENING || scene == Scene::TITLE || scene == Scene::MAIN_MENU){
                fail("The game started again in the middle of a battle.", now);
            }
            //  Not in the picture between two screens.
            if (now.scene.running && ++over >= 2){
                switch (m_result){
                case BattleResult::WON:         return finish(BattleOutcome::End::WON);
                case BattleResult::LOST:        return finish(BattleOutcome::End::LOST);
                case BattleResult::DRAW:        return finish(BattleOutcome::End::DRAW);
                case BattleResult::CAUGHT:      return finish(BattleOutcome::End::CAUGHT);
                case BattleResult::PLAYER_FLED: return finish(BattleOutcome::End::RAN);
                case BattleResult::ENEMY_FLED:  return finish(BattleOutcome::End::ENEMY_FLED);
                case BattleResult::NONE:        break;
                }
                return finish(BattleOutcome::End::UNKNOWN);
            }
            frame();
            continue;
        }
        over = 0;

        const Input input = decide(now);
        switch (input.kind){
        case Input::STOP:
            return finish(BattleOutcome::End::LEFT_OPEN);
        case Input::TAP:
        case Input::PRESS:
            if (same_question(key) && time - m_given_at < TOUCH_AGAIN){
                frame();
            }else{
                give(input, now);
            }
            break;
        case Input::HURRY:
        case Input::WAIT:
            if (time - m_changed > TOO_QUIET){
                fail("Nothing has happened in the battle for two minutes.", now);
            }
            if (input.kind == Input::HURRY){
                //  A new B every 8 pictures: texts and their waiting time are
                //  over at once. It ends in the picture in which a menu opens.
                //  With a visible cursor B would be an answer there.
                const bool quiet = time - m_changed > QUIET;
                const bool visible = now.battle && now.battle->cursor_visible;
                if (quiet && (time / 60) % 3 == 0){
                    frame(BUTTON_NONE, time % 60 < 6 ? std::optional<Touch>(NEUTRAL) : std::nullopt);
                }else if (quiet && (time / 60) % 3 == 1){
                    frame(time % 60 < 4 ? BUTTON_A : BUTTON_NONE);
                }else{
                    frame(time % 8 < 4 && (!visible || quiet) ? BUTTON_B : BUTTON_NONE);
                }
            }else{
                frame();
            }
            break;
        }
    }
}

BattleOutcome BattlePlayer::finish(BattleOutcome::End end){
    //  What was chosen last did happen, else the battle would still run.
    if (m_pending){
        if (m_pending->given && end != BattleOutcome::End::LEFT_OPEN){
            taken(*m_pending);
        }
        m_pending.reset();
    }
    m_outcome.end = end;
    m_outcome.pictures = m_console.frames() - m_start;
    if (end == BattleOutcome::End::CAUGHT && !m_outcome.enemies.empty()){
        m_outcome.caught = m_outcome.enemies.back();
    }
    log("Battle: " + describe(m_outcome));
    return m_outcome;
}


//
//  What to do now
//

BattlePlayer::Input BattlePlayer::decide(const Look& now){
    if (now.battle && now.battle->result != BattleResult::NONE){
        m_result = now.battle->result;
    }
    if (now.scene.scene == Scene::EVOLUTION || now.scene.scene == Scene::SUMMARY){
        return evolution(now);
    }
    if (now.scene.scene == Scene::NAMING){
        return keyboard(now);
    }
    if (now.scene.scene != Scene::BATTLE || !now.battle){
        return wait();
    }
    const BattleState& state = *now.battle;
    if (state.phase == BattlePhase::STARTING || !m_bag){
        m_outcome.kind = state.kind;
        m_outcome.trainers = state.trainers;
    }
    if (!m_bag){
        m_bag = m_memory.bag();
    }
    //  Before and after it nothing is asked; and B in an evolution stops it.
    if (state.phase != BattlePhase::RUNNING || !m_bag){
        return wait();
    }
    see(state);
    return decide_battle(state);
}

//  Keeps the log and the counts.
void BattlePlayer::see(const BattleState& state){
    if (state.battlers.empty()){
        return;
    }
    if (!state.parties[0].empty()){
        if (m_first_party.empty()){
            m_first_party = state.parties[0];
            m_party = m_first_party;
        }
        for (size_t slot = 0; slot < state.parties[0].size() && slot < m_party.size(); slot++){
            const Pokemon& before = m_party[slot];
            const Pokemon& after = state.parties[0][slot];
            if (before.species != after.species || before.personality != after.personality){
                continue;
            }
            for (size_t c = 0; c < after.moves.size(); c++){
                if (after.moves[c].id != before.moves[c].id && after.moves[c].id != 0){
                    m_outcome.learned.emplace_back(BattleOutcome::Learned{after.species, after.moves[c].id, before.moves[c].id});
                    log(std::string(species_name(after.species)) + " has learned " + move_name(after.moves[c].id));
                }
            }
            if (after.level > before.level){
                log(std::string(species_name(after.species)) + " is level " + std::to_string(after.level) + " now");
            }
        }
        m_party = state.parties[0];
    }
    for (const Battler& battler : state.battlers){
        if (battler.species == 0 || battler.max_hp == 0){
            continue;
        }
        //  Transform changes the species of a battler too.
        uint16_t& standing = m_standing[battler.id & 3];
        if (battler.is_enemy() && battler.hp > 0 && standing != (uint16_t)(battler.species + 0x1000 * (battler.party_slot + 1)) && !battler.transformed){
            standing = (uint16_t)(battler.species + 0x1000 * (battler.party_slot + 1));
            m_outcome.enemies.emplace_back(battler.species);
            m_outcome.shiny = m_outcome.shiny || battler.shiny;
            log("Against " + describe(battler));
        }
    }
    if (m_result == BattleResult::NONE){
        m_outcome.turns = state.turn + (state.ask == BattleAsk::BUSY ? 1 : 0);
    }
}

BattlePlayer::Input BattlePlayer::decide_battle(const BattleState& state){
    const TouchBox* const MOVES = BattleTouch::MOVES;
    if (state.ask != BattleAsk::BUSY && state.ask != BattleAsk::SUB_MENU_MESSAGE){
        //  The same moment again, after the last touch of a choice: refused.
        const bool in_turn =
            state.ask == BattleAsk::COMMAND || state.ask == BattleAsk::MOVE ||
            state.ask == BattleAsk::BAG_POCKET || state.ask == BattleAsk::BAG_ITEM || state.ask == BattleAsk::BAG_USE ||
            state.ask == BattleAsk::PARTY_LIST || state.ask == BattleAsk::PARTY_POKEMON || state.ask == BattleAsk::PARTY_RESTORE_PP ||
            state.ask == BattleAsk::PARTY_SUMMARY || state.ask == BattleAsk::PARTY_MOVES || state.ask == BattleAsk::PARTY_MOVE_SUMMARY ||
            state.ask == BattleAsk::TARGET;
        const bool other = state.party_mode == BattlePartyMode::MUST_CHOOSE && (state.ask == BattleAsk::PARTY_LIST || state.ask == BattleAsk::PARTY_POKEMON);
        settle(state, in_turn && !other);
    }

    switch (state.ask){
    case BattleAsk::BUSY:
        return hurry();
    case BattleAsk::COMMAND:
        m_next = -1;
        m_not_next = 0;
        m_wants_to_run = false;
        m_move_decided = 0;
        m_move_screens = 0;
        choose(state);
        switch (m_pending->action.kind){
        case Action::MOVE:
            return tap(BattleTouch::FIGHT);
        case Action::SWITCH:
            return tap(BattleTouch::POKEMON);
        case Action::USE_ITEM:
        case Action::THROW_BALL:
            return tap(BattleTouch::BAG);
        case Action::RUN_AWAY:
            m_pending->was_given();
            return tap(BattleTouch::RUN);
        case Action::LEAVE_OPEN:
            return stop();
        }
        return wait();
    case BattleAsk::MOVE:
        choose(state);
        if (m_pending->action.kind != Action::MOVE){
            return tap(BattleTouch::MOVE_CANCEL);
        }
        m_pending->was_given(BattleAsk::TARGET);
        return tap(MOVES[m_pending->action.move & 3]);
    case BattleAsk::TARGET:{
        uint8_t target = m_pending && m_pending->action.kind == Action::MOVE ? m_pending->action.target : (uint8_t)1;
        const auto fits = [&](uint8_t id){
            const Battler* battler = state.battler(id);
            return state.targets[id & 3] && battler != nullptr && battler->hp > 0;
        };
        if (!fits(target)){
            for (const uint8_t id : {(uint8_t)1, (uint8_t)3, (uint8_t)0, (uint8_t)2}){
                if (fits(id)){
                    target = id;
                    break;
                }
            }
        }
        if (m_pending){
            m_pending->was_given();
        }
        return tap(BattleTouch::TARGETS[target & 3]);
    }
    case BattleAsk::YES_NO:
        return answer(state);
    case BattleAsk::BAG_POCKET:
    case BattleAsk::BAG_ITEM:
    case BattleAsk::BAG_USE:
        return in_the_bag(state);
    case BattleAsk::PARTY_LIST:
    case BattleAsk::PARTY_POKEMON:
        return choose_who_goes_in(state);
    case BattleAsk::PARTY_SUMMARY:
    case BattleAsk::PARTY_MOVES:
    case BattleAsk::PARTY_MOVE_SUMMARY:
        return tap(BattleTouch::CANCEL);
    case BattleAsk::PARTY_RESTORE_PP:
        if (!m_pending || m_pending->action.kind != Action::USE_ITEM){
            return tap(BattleTouch::CANCEL);
        }
        m_pending->was_given();
        return tap(MOVES[m_pending->action.move & 3]);
    case BattleAsk::PARTY_LEARN_MOVE:{
        const MoveDecision decision = decision_about(state, state.new_move);
        //  The game may refuse it; then it stays as it is.
        if (!same_question(m_key) && ++m_move_screens > 4){
            return tap(BattleTouch::CANCEL);
        }
        return tap(decision.forget < 0 || m_move_screens > 4 ? BattleTouch::CANCEL : MOVES[decision.forget & 3]);
    }
    case BattleAsk::PARTY_CONFIRM_MOVE:
        return tap(BattleTouch::FORGET);
    case BattleAsk::SUB_MENU_MESSAGE:
    case BattleAsk::DEX_PAGE:
        return tap(TouchBox{(uint8_t)NEUTRAL.y, (uint8_t)(NEUTRAL.y + 1), (uint8_t)NEUTRAL.x, (uint8_t)(NEUTRAL.x + 1)});
    case BattleAsk::LEVEL_UP_BOX:
        return press(BUTTON_B);
    case BattleAsk::NAMING:
        return wait();
    }
    return wait();
}


//
//  The choice of a turn
//

void BattlePlayer::choose(const BattleState& state){
    if (m_pending){
        return;
    }
    if (m_choices_turn != state.turn || m_choices_battler != state.asked_battler){
        m_choices_turn = state.turn;
        m_choices_battler = state.asked_battler;
        m_choices = 0;
    }
    m_choices++;
    remember_turn(m_battle, state);

    Action action = choose_action(state, *m_bag, m_plan, m_battle);
    //  What can't be done from here, or nothing that it chose was taken so far:
    //  one move after the other.
    const bool back_only = state.asked_battler == 2 && action.kind == Action::RUN_AWAY;
    const bool no_menu = state.first_battle && action.kind != Action::MOVE;
    if (m_choices > MANY_CHOICES || back_only || no_menu){
        if (m_choices > MAX_CHOICES){
            Look now = look();
            fail("The game refuses every choice.", now);
        }
        //  Those that do damage first.
        std::vector<uint8_t> moves;
        const Battler* own = state.battler(state.asked_battler);
        for (const bool status : {false, true}){
            for (uint8_t c = 0; own != nullptr && c < 4; c++){
                const BattleMove& move = own->moves[c];
                if (move.id != 0 && move.usable && (move_facts(move.id).category == MoveClass::STATUS) == status){
                    moves.emplace_back(c);
                }
            }
        }
        action = Action();
        action.move = moves.empty() ? (uint8_t)0 : moves[(m_choices - 1) % moves.size()];
        action.reason = "nothing else is left";
    }

    std::string text = "Turn " + std::to_string(state.turn + 1) + ": ";
    if (const Battler* own = state.battler(state.asked_battler)){
        text += describe(*own) + ", ";
        const std::string reason = action.reason;
        switch (action.kind){
        case Action::MOVE:
            text += std::string(move_name(own->moves[action.move & 3].id)) + " (" + reason + ")";
            break;
        case Action::SWITCH:
            text += "goes back (" + reason + ")";
            break;
        case Action::USE_ITEM:
        case Action::THROW_BALL:
            text += std::string(item_name(action.item)) + " (" + reason + ")";
            break;
        case Action::RUN_AWAY:
            text += "runs (" + reason + ")";
            break;
        case Action::LEAVE_OPEN:
            text += reason;
            break;
        }
    }
    log(text);
    m_pending = Pending{state, std::move(action), false};
}

//  Whatever was chosen before: did the game take it?
void BattlePlayer::settle(const BattleState& state, bool same_moment){
    if (!m_pending){
        return;
    }
    const bool same = same_moment && state.turn == m_pending->state.turn && state.asked_battler == m_pending->state.asked_battler;
    if (!same){
        taken(*m_pending);
        m_pending.reset();
        return;
    }
    //  On the way to it, or the last touch got lost.
    if (!m_pending->given || m_pending->goes_on == state.ask || same_question(m_key)){
        return;
    }
    refused(*m_pending);
    m_pending.reset();
}

void BattlePlayer::refused(const Pending& choice){
    const Action& action = choice.action;
    std::string text = "The game doesn't allow that";
    switch (action.kind){
    case Action::MOVE:
        m_battle.refused_moves = (uint8_t)(m_battle.refused_moves | 1 << (action.move & 3));
        text += " move";
        break;
    case Action::SWITCH:
        m_battle.cannot_switch = true;
        text += ": it can't be switched";
        break;
    case Action::USE_ITEM:
    case Action::THROW_BALL:
        m_battle.useless_items.emplace_back(action.item);
        text += std::string(": ") + item_name(action.item) + " has no effect";
        break;
    case Action::RUN_AWAY:
        m_battle.cannot_run = true;
        text += ": there is no running away";
        break;
    case Action::LEAVE_OPEN:
        break;
    }
    log(text);
}

void BattlePlayer::taken(const Pending& choice){
    remember(m_battle, choice.state, choice.action);
    if (choice.action.kind == Action::USE_ITEM || choice.action.kind == Action::THROW_BALL){
        use_up(choice.action.item);
    }
}

void BattlePlayer::use_up(uint16_t item){
    for (std::vector<ItemStack>& pocket : m_bag->pockets){
        for (size_t c = 0; c < pocket.size(); c++){
            if (pocket[c].item == item){
                pocket[c].count = (uint16_t)(pocket[c].count - 1);
                if (pocket[c].count == 0){
                    pocket.erase(pocket.begin() + (std::ptrdiff_t)c);
                }
                break;
            }
        }
    }
    for (ItemStack& stack : m_outcome.used){
        if (stack.item == item){
            stack.count++;
            return;
        }
    }
    m_outcome.used.emplace_back(ItemStack{item, 1});
}


//
//  The bag and the party
//

BattlePlayer::Input BattlePlayer::in_the_bag(const BattleState& state){
    choose(state);
    const Action& action = m_pending->action;
    if (action.kind != Action::USE_ITEM && action.kind != Action::THROW_BALL){
        return tap(BattleTouch::CANCEL);
    }
    const uint8_t pockets = item_facts(action.item).pockets;
    if (state.ask == BattleAsk::BAG_POCKET){
        for (size_t pocket = 0; pocket < 4; pocket++){
            if ((pockets >> pocket & 1) != 0){
                return tap(BattleTouch::BAG_POCKETS[pocket]);
            }
        }
        not_in_the_bag(action.item);
        return wait();
    }
    if (state.ask == BattleAsk::BAG_USE){
        if (state.bag_selected != action.item){
            return tap(BattleTouch::CANCEL);
        }
        const ItemFacts& facts = item_facts(action.item);
        const bool on_one = facts.hp != 0 || facts.cures != 0 || facts.pp != 0;
        m_pending->was_given(on_one ? BattleAsk::PARTY_LIST : BattleAsk::BUSY);
        return tap(BattleTouch::USE);
    }

    if ((pockets >> state.bag_pocket & 1) == 0){
        return tap(BattleTouch::CANCEL);
    }
    for (size_t c = 0; c < state.bag_items.size(); c++){
        if (state.bag_items[c].item != action.item){
            continue;
        }
        const int page = (int)(c / 6);
        const int pages = std::max<int>(state.bag_pages, 1);
        if (page == state.bag_page){
            return tap(BattleTouch::BAG_ITEMS[c % 6]);
        }
        const int forward = (page - state.bag_page + pages) % pages;
        return tap(forward * 2 <= pages ? BattleTouch::NEXT_PAGE : BattleTouch::PREVIOUS_PAGE);
    }
    not_in_the_bag(action.item);
    return wait();
}

//  The count here was wrong, so it doesn't come again.
void BattlePlayer::not_in_the_bag(uint16_t item){
    log(std::string(item_name(item)) + " isn't in the bag");
    for (std::vector<ItemStack>& pocket : m_bag->pockets){
        pocket.erase(std::remove_if(pocket.begin(), pocket.end(), [&](const ItemStack& stack){ return stack.item == item; }), pocket.end());
    }
    m_pending.reset();
}

BattlePlayer::Input BattlePlayer::choose_who_goes_in(const BattleState& state){
    int slot = -1;
    bool must = false;
    switch (state.party_mode){
    case BattlePartyMode::MUST_CHOOSE:
        must = true;
        //  Back in the list after somebody was sent in: the game said no.
        if (state.ask == BattleAsk::PARTY_LIST && m_next >= 0 && (m_not_next >> m_next & 1) != 0){
            m_next = -1;
        }
        if (m_next < 0){
            BattleState rest = state;
            std::vector<Pokemon>& party = rest.parties[state.asked_battler & 3];
            for (size_t c = 0; c < party.size(); c++){
                if ((m_not_next >> c & 1) != 0){
                    party[c].hp = 0;
                }
            }
            m_next = choose_next_pokemon(rest, *m_bag, m_plan, m_battle, state.asked_battler);
            if (m_next < 0){
                //  All were refused: once more from the start.
                m_not_next = 0;
                m_next = choose_next_pokemon(state, *m_bag, m_plan, m_battle, state.asked_battler);
            }
            if (m_next < 0){
                fail("The game wants another Pokemon, and there is none.", look());
            }
            const std::vector<Pokemon>& all = state.parties[state.asked_battler & 3];
            log(std::string(species_name(all[(size_t)m_next].species)) + " goes in");
        }
        slot = m_next;
        break;
    case BattlePartyMode::USE_ITEM:
        choose(state);
        if (m_pending->action.kind == Action::USE_ITEM && m_pending->action.item == state.bag_selected){
            slot = m_pending->action.slot;
        }
        break;
    case BattlePartyMode::SELECT:
        choose(state);
        if (m_pending->action.kind == Action::SWITCH){
            slot = m_pending->action.slot;
        }
        break;
    case BattlePartyMode::LEARN_MOVE:
        break;
    }
    if (slot < 0){
        return tap(BattleTouch::CANCEL);
    }

    const size_t place = (size_t)(std::find(state.party_order.begin(), state.party_order.end(), (uint8_t)slot) - state.party_order.begin());
    if (place >= state.party_order.size()){
        fail("The game's list doesn't have the Pokemon in slot " + std::to_string(slot) + ".", look());
    }
    if (state.ask == BattleAsk::PARTY_LIST){
        if (state.party_mode == BattlePartyMode::USE_ITEM){
            m_pending->was_given(BattleAsk::PARTY_RESTORE_PP);
        }
        return tap(BattleTouch::PARTY[place]);
    }
    if (state.party_selected != place){
        return tap(BattleTouch::CANCEL);
    }
    if (must){
        m_not_next = (uint8_t)(m_not_next | 1 << slot);
    }else{
        m_pending->was_given();
    }
    return tap(BattleTouch::SHIFT);
}


//
//  Questions
//

BattlePlayer::Input BattlePlayer::answer(const BattleState& state){
    switch (state.yes_no){
    case BattleQuestion::FORGET_MOVE:
    case BattleQuestion::GIVE_UP_MOVE:{
        const MoveDecision decision = decision_about(state, state.new_move);
        if (m_move_decided != state.new_move){
            m_move_decided = state.new_move;
            m_move_screens = 0;
            log("New move: " + decision.reason);
        }
        const bool learn = decision.forget >= 0 && m_move_screens <= 4;
        return tap(learn == (state.yes_no == BattleQuestion::FORGET_MOVE) ? BattleTouch::YES : BattleTouch::NO);
    }
    case BattleQuestion::USE_NEXT_POKEMON:{
        //  Only the wild ones ask. Without a fighter it is better to leave.
        if (!same_question(m_key)){
            const int next = choose_next_pokemon(state, *m_bag, m_plan, m_battle, state.asked_battler);
            const std::vector<uint8_t>& fighters = m_plan.fighters;
            const bool fights = std::find(fighters.begin(), fighters.end(), (uint8_t)next) != fighters.end();
            m_wants_to_run = !m_plan.hard && !state.cannot_run && !m_battle.cannot_run && (m_plan.wild == WildPolicy::RUN || !fights);
            log(m_wants_to_run ? "Runs instead of sending in the next one" : "Sends in the next one");
        }
        return tap(m_wants_to_run ? BattleTouch::NO : BattleTouch::YES);
    }
    case BattleQuestion::SWITCH_POKEMON:
    case BattleQuestion::NICKNAME:
        return tap(BattleTouch::NO);
    case BattleQuestion::OTHER:
        break;
    }
    //  "No" is the safe answer. When the same comes back, the other one.
    if (!same_question(m_key)){
        m_unknown_questions++;
        log("A question that isn't known: " + describe(state));
    }
    return tap(m_unknown_questions % 3 == 0 ? BattleTouch::YES : BattleTouch::NO);
}

//  The game doesn't tell who wants to learn it: the one that gets this move at
//  the level that it has now, or in an evolution the one that evolves.
MoveDecision BattlePlayer::decision_about(const BattleState& state, uint16_t move) const{
    const std::vector<Pokemon>& party = state.parties[0].empty() ? m_party : state.parties[0];
    const Pokemon* who = nullptr;
    int most = -1;
    for (const Pokemon& pokemon : party){
        if (pokemon.species == 0 || pokemon.egg){
            continue;
        }
        bool knows = false;
        for (const MoveSlot& slot : pokemon.moves){
            knows = knows || slot.id == move;
        }
        int points = 0;
        for (const LevelMove& learns : level_moves(pokemon.species)){
            if (learns.move == move){
                points = std::max(points, learns.level == pokemon.level ? 1000 : learns.level < pokemon.level ? 200 : 0);
            }
        }
        if (knows || points == 0){
            continue;
        }
        points += pokemon.level;
        if (points > most){
            most = points;
            who = &pokemon;
        }
    }
    if (who == nullptr){
        MoveDecision decision;
        decision.reason = std::string("nobody is known to learn ") + move_name(move);
        return decision;
    }
    const std::array<uint16_t, 4> moves{who->moves[0].id, who->moves[1].id, who->moves[2].id, who->moves[3].id};
    MoveDecision decision = choose_forgotten_move(who->species, who->form, moves, move, m_plan);
    decision.reason = std::string(species_name(who->species)) + ": " + decision.reason;
    return decision;
}


//
//  The keyboard and the evolution: these want buttons
//

BattlePlayer::Input BattlePlayer::keyboard(const Look& now) const{
    if (!now.naming || !now.naming->accepts_input){
        return wait();
    }
    //  OK without a letter: no nickname.
    if (!now.naming->text.empty()){
        return press(BUTTON_B);
    }
    const bool on_ok = now.naming->cursor_y == 0 && now.naming->cursor_x == NamingState::COLUMNS - 1;
    return press(on_ok ? BUTTON_A : BUTTON_START);
}

BattlePlayer::Input BattlePlayer::menu(const std::optional<MenuState>& menu, bool yes) const{
    if (!menu || !menu->accepts_input){
        return wait();
    }
    if (yes){
        return press(menu->selected() == 0 ? BUTTON_A : BUTTON_UP);
    }
    return press(BUTTON_B);
}

BattlePlayer::Input BattlePlayer::evolution(const Look& now){
    if (!now.evolution){
        return wait();
    }
    const EvolutionState& state = *now.evolution;
    if (m_outcome.evolved.empty() || m_outcome.evolved.back().from != state.from || m_outcome.evolved.back().into != state.into){
        m_outcome.evolved.emplace_back(BattleOutcome::Evolved{state.from, state.into});
        log(std::string(species_name(state.from)) + " evolves into " + species_name(state.into));
        for (Pokemon& pokemon : m_party){
            if (pokemon.species == state.from){
                pokemon.species = state.into;
                break;
            }
        }
        m_move_decided = 0;
    }

    MoveDecision decision;
    if (state.new_move != 0){
        decision = decision_about(BattleState(), state.new_move);
        if (m_move_decided != state.new_move && state.step == EvolutionStep::LEARN_MOVE_YES_NO){
            m_move_decided = state.new_move;
            m_move_screens = 0;
            log("New move: " + decision.reason);
        }
    }
    const bool learn = decision.forget >= 0 && m_move_screens <= 4;
    if (now.scene.scene == Scene::SUMMARY){
        if (!now.summary || !now.summary->accepts_input){
            return wait();
        }
        if (now.summary->message){
            return press(BUTTON_A);
        }
        const int wanted = learn ? decision.forget : 4;
        if (now.summary->cursor == wanted){
            if (!same_question(m_key) && ++m_move_screens == 1 && learn){
                for (const Pokemon& pokemon : m_party){
                    if (pokemon.species == state.into){
                        m_outcome.learned.emplace_back(BattleOutcome::Learned{state.into, state.new_move, pokemon.moves[(size_t)wanted].id});
                        break;
                    }
                }
            }
            return press(BUTTON_A);
        }
        return press(BUTTON_DOWN);
    }
    switch (state.step){
    case EvolutionStep::LEARN_MOVE_YES_NO:
        return menu(state.menu, learn);
    case EvolutionStep::STOP_LEARNING_YES_NO:
        return menu(state.menu, !learn);
    case EvolutionStep::PRINTING:
    case EvolutionStep::BUSY:
    case EvolutionStep::ENDING:
        //  Never B: during the animation it would stop the evolution.
        return now.frame.text_waits_for_button ? press(BUTTON_A) : wait();
    case EvolutionStep::ANIMATING:
    case EvolutionStep::CHOOSE_MOVE:
        break;
    }
    return wait();
}

}


BattleOutcome play_battle(DsConsole& console, const BattlePlan& plan, const BattleLog& log){
    BattlePlayer player(console, plan, log);
    return player.play();
}


}
}
}

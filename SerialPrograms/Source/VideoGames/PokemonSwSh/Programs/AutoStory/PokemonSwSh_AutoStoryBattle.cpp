/*  PokemonSwSh AutoStory: a battle in which the program chooses each move
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <array>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "CommonTools/OCR/OCR_StringNormalization.h"
#include "CommonTools/OCR/OCR_TextMatcher.h"
#include "VideoGames/PokemonSwSh/Programs/Battles/PokemonSwSh_BattleRunner.h"
#include "PokemonSwSh_AutoStoryBattle.h"
#include "PokemonSwSh_AutoStoryFighters.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;


//
//  Who won
//

void StoryBattleSigns::on_look(SwShStoryBackend& backend, const StoryScreen& screen, const BattleView& view){
    m_dark |= screen.fade != StoryFade::NONE;
    //  People speak in the white box once the battle is over. What looks like
    //  a bar then is none.
    m_talk |= screen.dialog == StoryDialog::WHITE;
    if (!m_talk){
        m_own_empty += view.own_hp == 0;
        m_opponent_empty += view.opponent_hp == 0;
    }
    if (screen.dialog == StoryDialog::NONE){
        return;
    }
    //  The words are only known in English, and a number alone can be the
    //  money of the loser. Reading is slow: only when the battle can be over.
    m_texts++;
    constexpr size_t TEXTS_OF_A_TURN = 6;
    if (m_lost || m_prize || !backend.is_english() ||
        !(m_dark || m_own_empty || m_opponent_empty || m_texts > TEXTS_OF_A_TURN)
    ){
        return;
    }
    const std::string says = backend.read_text_box();
    //  "Lv. 100" is no prize.
    constexpr uint32_t LEAST_PRIZE = 200;
    if (says_battle_lost(says)){
        m_lost = true;
    }else if (says_experience(says)){
        //  Not the end yet: the same turn can still take our last one.
        m_opponent_empty++;
    }else if (parse_battle_money(says).value_or(0) >= LEAST_PRIZE){
        m_prize = true;
    }
}

StoryBattleEnd StoryBattleSigns::end() const{
    if (!m_in_battle){
        return StoryBattleEnd::NO_BATTLE;
    }
    if (m_lost){
        return StoryBattleEnd::LOST;
    }
    //  A loss makes the program go back to its save, so one picture is not enough
    //  for it. But with an empty bar of our own a number alone is no win either.
    constexpr size_t SURE = 2;
    if (m_prize){
        return m_own_empty < SURE ? StoryBattleEnd::WON : StoryBattleEnd::UNCLEAR;
    }
    //  Poison or a recoil can empty both.
    if (m_opponent_empty > 0){
        return m_own_empty == 0 ? StoryBattleEnd::WON : StoryBattleEnd::UNCLEAR;
    }
    return m_own_empty >= SURE ? StoryBattleEnd::LOST : StoryBattleEnd::UNCLEAR;
}


//
//  Questions
//

Button StoryBattleAnswers::answer(SwShStoryBackend& backend, const StoryBattleSigns& signs){
    m_asked++;
    std::u32string read;
    if (backend.is_english()){
        read = OCR::normalize_utf32(backend.read_text_box());
    }
    //  The whole party can want to learn something. After that the words did not help.
    constexpr size_t MOST_BY_WORDS = 2 * BATTLE_PARTY;
    if (read.empty() || m_asked > MOST_BY_WORDS){
        //  First whether to forget a move (no), then whether to give up on the new one
        //  (yes). After a faint it is whether to go on with the next Pokemon (yes), but
        //  when theirs fainted too it is about a move.
        const bool first = m_asked % 2 == 1;
        const bool next_one = signs.own_fainted() && !signs.foe_fainted();
        return first == next_one ? BUTTON_A : BUTTON_B;
    }
    //  Also with one letter read wrong: an A would give up an old move.
    constexpr size_t WRONG_LETTERS = 1;
    for (const char* word : {"forget", "forgotten", "replace", "switch"}){
        if (OCR::levenshtein_distance_substring(OCR::normalize_utf32(word), read) <= WRONG_LETTERS){
            return BUTTON_B;
        }
    }
    //  Also what a Gym Leader wants to know: the first answer.
    return BUTTON_A;
}


void StoryBattleAnswers::press_text(
    SwShStoryBackend& backend, const StoryBattleSigns& signs, Button button, Milliseconds release
){
    //  B goes on just as well. Not after the dark, where it stops an evolution, and not
    //  before the question whether to give up on the new move.
    const bool may_ask = signs.foe_fainted() && !signs.own_fainted() && !signs.dark() && m_asked % 2 == 0;
    m_texts += signs.foe_fainted() || signs.dark();
    //  With bad luck each press hits a question right before the picture shows it, and
    //  the questions go round and round. Then a text gets the time to end first.
    constexpr size_t MOST_TEXTS = 12;
    if (m_lists > 0 || m_texts > MOST_TEXTS){
        const bool goes_on = backend.wait_for(2000ms, [&]{
            const BattleScene scene = backend.read_battle().scene;
            return scene == BattleScene::QUESTION || scene == BattleScene::MENU;
        });
        if (goes_on){
            return;
        }
    }
    backend.tap(may_ask ? BUTTON_B : button, release);
}


bool press_story_answer(SwShStoryBackend& backend, Button button){
    constexpr Milliseconds RELEASE = 700ms;
    if (backend.is_english()){
        backend.tap(button, RELEASE);
        return true;
    }
    //  The next one can follow closely, so this looks often, and from the start.
    constexpr Milliseconds MOST = 1500ms;
    const WallClock start = backend.now();
    backend.tap(button, 50ms);
    bool gone = false;
    Milliseconds took;
    do{
        gone = backend.read_battle().scene != BattleScene::QUESTION;
        took = std::chrono::duration_cast<Milliseconds>(backend.now() - start);
        if (!gone){
            backend.wait(50ms);
        }
    }while (!gone && took < backend.fitted_timeout(MOST));
    if (took < RELEASE){
        backend.wait(RELEASE - took);
    }
    return gone;
}


namespace{

//  The Dynamax of both sides can take a good part of this without a text.
constexpr Milliseconds MOST_UNKNOWN = 40s;
//  After a faint something else can show that is not known here: the end of the
//  battle, or a list of the Pokemon that looks different from the one that is.
constexpr Milliseconds MOST_UNKNOWN_AFTER_FAINT = 12s;
//  With only menus and lists on the screen a button does not do what it should.
constexpr Milliseconds MOST_WITHOUT_A_TURN = 90s;
constexpr size_t MOST_QUESTIONS = 3 * BATTLE_PARTY;
//  After that many it is taken for the next question.
constexpr size_t MOST_SAME_ANSWERS = 3;


//  The screen between BattleRunner and the story. That one plays battle after
//  battle where nothing is lost. Here it gets to see one battle and nothing else:
//  neither the dark nor an unknown screen, on which it would press buttons.
class ChosenBattle : public BattleDriver, public BattleListener, public BattleAdviser{
public:
    //  Out of the battle.
    struct Stopped{
        StoryBattleStop why;
    };

    ChosenBattle(SwShStoryBackend& backend, StoryBattleSigns& signs, WallClock deadline)
        : m_backend(backend)
        , m_signs(signs)
        , m_deadline(deadline)
        , m_known(backend.now())
        , m_went_on(m_known)
    {}


    //
    //  The screen and the buttons
    //

    virtual BattleView look() override{
        while (true){
            const Seen seen = see();
            const BattleView& view = seen.view;
            m_scene = view.scene;
            const WallClock when = m_backend.now();
            if (when >= m_deadline){
                stop(StoryBattleStop::NO_TIME);
            }
            if (seen.screen.main_menu){
                stop(StoryBattleStop::NO_BATTLE);
            }
            if (view.scene != BattleScene::MENU){
                m_signs.on_look(m_backend, seen.screen, view);
            }
            if (view.scene == BattleScene::OTHER || view.scene == BattleScene::FADE){
                m_menu_read = false;
                if (view.scene == BattleScene::FADE){
                    m_dark = true;
                    m_went_on = when;
                    //  The way to the list of the Pokemon after a faint can be dark too.
                    const bool own_fainted = m_signs.own_fainted();
                    if (own_fainted ? m_fighters.own_left == 1 : m_signs.foe_fainted()){
                        stop(StoryBattleStop::NO_BATTLE);
                    }
                }
                if (m_on_dynamax){
                    return view;
                }
                const Milliseconds unknown = std::chrono::duration_cast<Milliseconds>(when - m_known);
                if ((m_signs.own_fainted() || m_signs.foe_fainted()) &&
                    unknown >= m_backend.fitted_timeout(MOST_UNKNOWN_AFTER_FAINT)
                ){
                    stop(StoryBattleStop::NO_BATTLE);
                }
                if (unknown >= m_backend.fitted_timeout(MOST_UNKNOWN)){
                    m_backend.log("Battle: the screen shows nothing that is known for long.");
                    stop(StoryBattleStop::LOST_TRACK);
                }
                m_backend.wait(100ms);
                continue;
            }
            m_known = when;
            if (when - m_went_on >= m_backend.fitted_timeout(MOST_WITHOUT_A_TURN)){
                m_backend.log("Battle: no turn starts.");
                stop(StoryBattleStop::LOST_TRACK);
            }
            if (!is_of_a_battle(seen)){
                continue;
            }
            BattleView ret = view;
            //  The bar can be empty only while no text shows, which BattleRunner does
            //  not get to see. It would take the next one, at full HP, for the same one,
            //  and the move for one that does no damage.
            if (view.scene == BattleScene::TEXT && m_signs.foe_fainted()){
                ret.opponent_hp = 0;
            }
            return ret;
        }
    }
    virtual BattleMoves read_moves() override{
        return m_backend.read_moves();
    }
    virtual std::string read_text() override{
        //  The signs and the answers read what matters.
        return "";
    }

    virtual void press(Button button, Milliseconds release) override{
        const bool dynamax = std::exchange(m_on_dynamax, false) && button == BUTTON_A;
        switch (m_scene){
        case BattleScene::OTHER:
        case BattleScene::FADE:
            if (!dynamax){
                m_backend.wait(release);
                return;
            }
            break;
        case BattleScene::TEXT:
            //  A question or the menu came up meanwhile: A would choose something.
            if (m_backend.read_battle().scene != BattleScene::TEXT){
                return;
            }
            m_answers.press_text(m_backend, m_signs, BUTTON_A, release);
            return;
        case BattleScene::QUESTION:
            m_same_answers = press_story_answer(m_backend, m_answer) ? 0 : m_same_answers + 1;
            m_question_read = m_same_answers % MOST_SAME_ANSWERS != 0;
            return;
        default:
            break;
        }
        m_backend.tap(button, release);
    }
    virtual void dpad(DpadPosition direction, Milliseconds release) override{
        //  To the left there is only the Dynamax button. Nothing reads the list of
        //  moves with the cursor there, and the next A has to come through.
        m_on_dynamax = direction == DPAD_LEFT;
        m_backend.tap(direction, release);
    }
    virtual void step_to_desk() override{}
    virtual void wait(Milliseconds duration) override{
        m_backend.wait(duration);
    }
    virtual WallClock now() override{
        return m_backend.now();
    }
    virtual Milliseconds fitted(Milliseconds timeout) override{
        return m_backend.fitted_timeout(timeout);
    }
    virtual void log(std::string_view line) override{
        m_backend.log(line);
    }

    virtual bool on_battle_end(BattleEnd, bool) override{
        return false;
    }


    //
    //  What to do
    //

    virtual bool wants_dynamax() override{
        if (m_backend.battle_plan.dynamax_at_once){
            return true;
        }
        const size_t own_left = m_fighters.own_left.value_or(2);
        if (own_left == 1){
            return true;
        }
        //  Gym leaders keep theirs for the last one. Three turns of it are lost on
        //  somebody who can do little to that one.
        return m_fighters.foe_left == 1 && story_can_hurt(m_fighters.own, m_fighters.foe);
    }
    virtual std::optional<size_t> choose_move(const BattleMoment& moment) override{
        m_backend.move_refused |= !moment.dynamaxed && story_attacks_run_out(m_fighters.own, moment);
        return choose_story_move(m_fighters.own, m_fighters.foe, moment);
    }
    virtual std::optional<size_t> choose_next(const std::vector<size_t>& rows) override{
        const std::array<std::string, BATTLE_PARTY> names = m_backend.read_party_names(rows);
        std::optional<size_t> ret;
        double best = 0;
        for (size_t row : rows){
            const std::optional<double> matchup = story_matchup(names[row], m_fighters.foe);
            if (matchup && (!ret || *matchup > best)){
                best = *matchup;
                ret = row;
            }
        }
        if (ret){
            m_backend.log(std::format("Battle: {} is the best against {}.", names[*ret], shown(m_fighters.foe)));
        }
        return ret;
    }
    virtual bool is_new_opponent() const override{
        return m_new_foe;
    }

private:
    struct Seen{
        StoryScreen screen;
        BattleView view;
    };

    [[noreturn]] void stop(StoryBattleStop why){
        throw Stopped{why};
    }

    static std::string shown(const std::string& name){
        return name.empty() ? "an opponent whose name was not read" : name;
    }

    //  The first one also sees the HOME menu of the console.
    Seen see(){
        const StoryScreen screen = m_backend.read_screen();
        return Seen{screen, m_backend.read_battle()};
    }
    //  The flash of an attack can look like something else for a frame.
    bool is_still(const Seen& seen){
        for (size_t c = 0; c < 2; c++){
            m_backend.wait(400ms);
            const Seen later = see();
            if (later.view.scene != seen.view.scene || later.screen.dialog != seen.screen.dialog){
                return false;
            }
        }
        return true;
    }

    //  False: look again.
    bool is_of_a_battle(const Seen& seen){
        const BattleView& view = seen.view;
        const bool bars = view.own_hp >= 0 || view.opponent_hp >= 0;
        if (view.scene != BattleScene::QUESTION){
            m_question_read = false;
        }
        switch (view.scene){
        case BattleScene::MENU:
            m_signs.on_menu();
            m_answers.on_menu();
            m_bars = bars;
            m_dark = false;
            read_fighters();
            return true;
        case BattleScene::MOVES:
            //  The battle had HP bars, it went dark, and this list has none: it is another one.
            if (!m_dark || !m_bars || bars){
                return true;
            }
            if (is_still(seen)){
                stop(StoryBattleStop::NO_BATTLE);
            }
            return false;
        case BattleScene::TEXT:
            m_went_on = m_known;
            m_menu_read = false;
            //  In the white box a person speaks.
            if (seen.screen.dialog != StoryDialog::WHITE){
                return true;
            }
            if (is_still(seen)){
                stop(StoryBattleStop::NO_BATTLE);
            }
            return false;
        case BattleScene::QUESTION:
            m_menu_read = false;
            if (m_question_read){
                return true;
            }
            if (!is_still(seen)){
                return false;
            }
            if (seen.screen.dialog == StoryDialog::WHITE){
                stop(StoryBattleStop::NO_BATTLE);
            }
            m_answer = m_answers.answer(m_backend, m_signs);
            m_question_read = true;
            if (m_answers.asked() > MOST_QUESTIONS){
                m_backend.log("Battle: only questions.");
                stop(StoryBattleStop::LOST_TRACK);
            }
            return true;
        case BattleScene::PARTY:
            m_menu_read = false;
            return true;
        case BattleScene::LOBBY:
            if (is_still(seen)){
                stop(StoryBattleStop::NO_BATTLE);
            }
            return false;
        default:
            return true;
        }
    }

    //  Once a turn, since the opponent can change with any of them.
    void read_fighters(){
        if (m_menu_read){
            return;
        }
        //  The names come in with the menu.
        m_backend.wait(200ms);
        StoryFighters now = m_backend.read_fighters();
        if (now.own.empty() || now.foe.empty()){
            m_backend.wait(300ms);
            now = m_backend.read_fighters();
        }
        if (now.double_battle){
            m_backend.log("Battle: two on each side.");
            stop(StoryBattleStop::DOUBLE_BATTLE);
        }
        if (now.own != m_fighters.own || now.foe != m_fighters.foe){
            m_backend.log(std::format(
                "Battle: {} against {}.", now.own.empty() ? "a Pokemon whose name was not read" : now.own, shown(now.foe)
            ));
        }
        //  The next one can be of the same species. Then it has one ball less.
        const bool other_name = !now.foe.empty() && !m_fighters.foe.empty() && now.foe != m_fighters.foe;
        const bool one_less = now.foe_left && m_fighters.foe_left && *now.foe_left < *m_fighters.foe_left;
        m_new_foe = other_name || one_less;
        m_fighters = std::move(now);
        m_menu_read = true;
    }

private:
    SwShStoryBackend& m_backend;
    StoryBattleSigns& m_signs;
    const WallClock m_deadline;

    //  What look() saw last, when it last was something known, and when something
    //  last showed that only a turn brings.
    BattleScene m_scene = BattleScene::OTHER;
    WallClock m_known;
    WallClock m_went_on;
    //  Whether the last battle menu had HP bars, and whether it went dark since.
    bool m_bars = false;
    bool m_dark = false;
    //  The cursor went from the list of moves to the Dynamax button.
    bool m_on_dynamax = false;

    StoryBattleAnswers m_answers;
    //  Whether the one that shows was read, and the button for it.
    bool m_question_read = false;
    Button m_answer = BUTTON_B;
    size_t m_same_answers = 0;

    //  From the battle menu of this turn.
    bool m_menu_read = false;
    StoryFighters m_fighters;
    bool m_new_foe = false;
};

}   //  namespace


StoryBattleStop play_story_battle(SwShStoryBackend& backend, StoryBattleSigns& signs, WallClock deadline){
    BattlePlan plan;
    //  Where the moves are not known: all four of them, by what the game says of
    //  them and what they did.
    plan.team.assign(BATTLE_PARTY, BattlePokemonPlan());
    plan.gives_exp = true;

    ChosenBattle battle(backend, signs, deadline);
    try{
        if (const std::optional<std::string> failure = BattleRunner(battle, battle, plan, &battle).run()){
            backend.log("Battle: " + *failure);
        }
    }catch (const ChosenBattle::Stopped& stopped){
        return stopped.why;
    }
    return StoryBattleStop::LOST_TRACK;
}



}
}
}

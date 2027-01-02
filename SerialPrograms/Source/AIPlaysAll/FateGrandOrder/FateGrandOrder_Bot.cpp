/*  AIPlaysAll Fate/Grand Order: how it is played
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <utility>
#include <opencv2/imgproc.hpp>
#include <QRegularExpression>
#include "FateGrandOrder_Bot.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace FateGrandOrder{

namespace{

//  How alike a mark has to be where FGA asks for more or for less than usual.
//  The list of supports: 0.92 and more on example pictures, 0.867 on the one with eleven classes, and 0.80 at most elsewhere.
//  Below the first number the page of the party has to be ruled out, which has the same button Back.
constexpr double SUPPORT_SCREEN = 0.85;
constexpr double SUPPORT_SCREEN_MAYBE = 0.82;
constexpr double SUPPORT_SETUP = 0.75;
constexpr double LIMIT_BREAK = 0.70;
constexpr double SERVANT_MARK = 0.70;
constexpr double SAME_WAVE = 0.85;
//  Clouds that move behind the number of the wave make the same number as little as 0.70 alike. What is white of it stays
//  0.91 and more, and that of another number is 0.55 at most (a raid and a quest with three waves, 720p).
constexpr double SAME_WAVE_WHITE = 0.75;
constexpr double BOND_10 = 0.75;
constexpr double STORY_SKIP = 0.70;
constexpr double LOTTERY_DONE = 0.85;
constexpr double SELECTED_PARTY = 0.90;     //  a small dot
//  In the Korean game it is a white button with a little text, and there are more like it.
double presents_full(const Pictures& pictures){ return pictures.server() == Server::KR ? 0.92 : ALIKE; }
//  The icon of a skill that can be used shines now and then: such a one is 0.64 and more, and one that cannot 0.24 at most.
constexpr double SKILL_READY = 0.55;
//  The 10 below a skill of a support: 0.72 and more on example pictures, and 0.53 at most for other levels.
constexpr double LEVEL_TEN = 0.68;
//  How much of the label of the skills has the color of its icon: 6% and more there, and none for the other color.
constexpr double SKILL_LABEL = 0.03;
//  The class buttons of the list of supports when there is one more of them.
constexpr double SMALLER_CLASSES = 0.87;

//  How much darker something is behind a window.
constexpr double DIMMED = 0.7;

//  Seconds.
constexpr double GIVE_UP = 300;             //  so long without a screen that is known, or on the same one
constexpr double REFRESH_EVERY = 10;        //  the game's own limit for the list of supports
constexpr double START_WITHIN = 60;         //  a floor of a tower, after the tap on Start Quest

const char* fruit_name(Fruit fruit){
    switch (fruit){
    case Fruit::BRONZE: return "Bronze Fruit";
    case Fruit::COBALT: return "Bronzed Cobalt Fruit";
    case Fruit::SILVER: return "Silver Fruit";
    case Fruit::GOLDEN: return "Golden Fruit";
    }
    return "";
}

//  Where a mark is, also in the English of a translated game.
std::optional<Seen> find_mark(const Sight& sight, const Pictures& pictures, Pic pic, const Area& area, double alike){
    std::optional<Seen> ret = sight.find(pictures.get(pic), area, alike);
    const cv::Mat& translated = pictures.translated(pic);
    if (!ret && !translated.empty()){
        ret = sight.find(translated, area, alike);
    }
    return ret;
}

//  How alike the button for the next summon is. The game makes the words "100x Summon" less wide than
//  "10x Summon" when they do not fit.
double summon_again(const Sight& sight, const Places& places, const Pictures& pictures){
    double ret = 0;
    for (const cv::Mat& mark : {pictures.get(Pic::SUMMON_AGAIN), pictures.translated(Pic::SUMMON_AGAIN)}){
        if (ret >= ALIKE || mark.empty()){
            continue;
        }
        ret = std::max(ret, sight.best(mark, places.summon_again()));
        if (ret < ALIKE){
            cv::Mat narrow;
            cv::resize(mark, narrow, cv::Size(mark.cols * 91 / 100, mark.rows), 0, 0, cv::INTER_AREA);
            ret = std::max(ret, sight.best(narrow, places.summon_again()));
        }
    }
    return ret;
}

//  The marks that a screen of the game is known by.
struct Mark{
    const char* screen;
    Pic pic;
    Area area;
    double alike;
};
std::vector<Mark> screen_marks(const Places& places, const Pictures& pictures){
    return {
        {"a battle, with the button Attack",        Pic::BATTLE,            places.battle_mark(),       ALIKE},
        {"the quests, with the button MENU",        Pic::MENU,              places.menu(),              ALIKE},
        {"the list of supports",                    Pic::SUPPORT_SCREEN,    places.support_mark(),      SUPPORT_SCREEN},
        {"the window to restore AP",                Pic::STAMINA,           places.ap_mark(),           ALIKE},
        {"the result: the bond",                    Pic::RESULT,            places.result(),            ALIKE},
        {"the result: a higher bond",               Pic::BOND,              places.bond(),              ALIKE},
        {"the result: the experience",              Pic::MASTER_EXP,        places.master_exp(),        ALIKE},
        {"the result: a higher Master level",       Pic::MASTER_LEVEL,      places.master_level(),      ALIKE},
        {"the result: the items",                   Pic::DROPS,             places.drops(),             ALIKE},
        {"the reward of a quest",                   Pic::QUEST_REWARD,      places.quest_reward(),      ALIKE},
        {"a skill or a Noble Phantasm ranks up",    Pic::RANK_UP,           places.rank_up(),           ALIKE},
        {"the question to repeat the quest",        Pic::REPEAT,            places.repeat(),            ALIKE},
        {"the question for a friend",               Pic::SUPPORT_EXTRA,     places.friend_request(),    ALIKE},
        {"a lost battle",                           Pic::WITHDRAW,          places.withdraw(),          ALIKE},
        {"a lost connection",                       Pic::RETRY,             places.retry(),             ALIKE},
        {"a story that can be skipped",             Pic::STORY_SKIP,        places.skip_mark(),         STORY_SKIP},
        {"a full inventory",                        Pic::INVENTORY_FULL,    places.inventory_full(),    ALIKE},
        {"Friend Point summons",                    Pic::FRIEND_SUMMON,     places.summon_ten(),        ALIKE},
        {"the free Friend Point summon",            Pic::FRIEND_SUMMON,     places.summon_free(),       ALIKE},
        {"the result of a summon",                  Pic::SUMMON_AGAIN,      places.summon_again(),      ALIKE},
        {"a lottery that is done",                  Pic::LOTTERY_DONE,      places.lottery_done(),      LOTTERY_DONE},
        {"a full Present Box",                      Pic::PRESENTS_FULL,     places.presents_full(),     presents_full(pictures)},
    };
}
double how_alike(const Mark& mark, const Sight& sight, const Places& places, const Pictures& pictures){
    if (mark.pic == Pic::SUMMON_AGAIN){
        return summon_again(sight, places, pictures);
    }
    const std::optional<Seen> seen = find_mark(sight, pictures, mark.pic, mark.area, mark.alike);
    return seen ? seen->alike : sight.best(pictures.get(mark.pic), mark.area);
}

//  The game in a picture, when so much at the sides of the picture is not the game.
struct View{
    std::pair<int, int> strips;
    Sight sight;
    Places places;
    int marks = 0;          //  how many are seen: the right strips have the most

    View(const QImage& picture, const Pictures& pictures, std::pair<int, int> p_strips)
        : strips(p_strips)
        , sight(picture, Layout(picture.width(), picture.height(), p_strips.first, p_strips.second))
        , places(sight.layout(), pictures.server())
    {
        for (const Mark& mark : screen_marks(places, pictures)){
            const bool seen = how_alike(mark, sight, places, pictures) >= mark.alike;
            marks += seen ? 1 : 0;
            for (int slot = 0; seen && mark.pic == Pic::BATTLE && slot < 3; slot++){
                marks += sight.has(pictures.get(Pic::SERVANT), places.servant_mark(slot), SERVANT_MARK) ? 1 : 0;
            }
        }
    }
};
//  For a picture that nothing is known about yet. When both are as good, the game is between the strips: what is
//  at the right side of the screen is then seen without them as well.
View best_view(const QImage& picture, const Pictures& pictures){
    View whole(picture, pictures, {0, 0});
    const std::optional<std::pair<int, int>> black = black_strips(picture);
    if (black && *black != whole.strips){
        View between(picture, pictures, *black);
        if (between.marks > 0 && between.marks >= whole.marks){
            return between;
        }
    }
    return whole;
}

std::string times(int count, const char* one, const char* more){
    return std::to_string(count) + " " + (count == 1 ? one : more);
}
std::string percent(double part){
    return std::to_string((int)std::lround(part * 100)) + "%";
}

//  How much of its HP the Servant has, 0 to 1. A bar is bright from its left end to where the HP end, and as good as
//  black after that. Nothing: it is not seen.
std::optional<double> health(const Sight& sight, const Places& places, const Pictures& pictures, int slot){
    const std::optional<Seen> servant = sight.find(pictures.get(Pic::SERVANT), places.servant_mark(slot), SERVANT_MARK);
    if (!servant){
        return std::nullopt;
    }
    const cv::Mat bar = sight.cut(places.health_bar(servant->area));
    if (bar.cols < 100){
        return std::nullopt;
    }
    int lit = 0;
    for (int x = 0; x < bar.cols; x++){
        lit += cv::mean(bar.col(x))[0] >= 48 ? 1 : 0;
    }
    if (lit == 0){
        return std::nullopt;        //  somebody who stands there has some
    }
    return lit / (double)bar.cols;
}

//  What the list of supports shows below their names.
enum class Skills{
    NORMAL,
    APPEND,
    UNKNOWN,
};
Skills skills_shown(const Sight& sight, const Places& places, int setup_y){
    const Area label = places.support_skill_label(setup_y);
    const bool normal = sight.colored(label, [](int red, int green, int blue){ return red > 150 && green > 120 && blue < 110; }) >= SKILL_LABEL;
    const bool append = sight.colored(label, [](int red, int green, int blue){ return red < 110 && green > 140 && blue > 170; }) >= SKILL_LABEL;
    return normal == append ? Skills::UNKNOWN : normal ? Skills::NORMAL : Skills::APPEND;
}
bool level_ten(const Sight& sight, const Places& places, const Pictures& pictures, int setup_y, int which, bool append){
    return sight.has(pictures.get(Pic::SKILL_TEN), places.support_skill_level(setup_y, which, append), LEVEL_TEN);
}

//  The level of the Noble Phantasm of a support, 1 to 5. Nothing: it could not be read.
std::optional<int> level_of_phantasm(const Sight& sight, const Places& places, int setup_y, const Reader& read){
    const PhantasmLine line = phantasm_line(sight.picture_of(places.support_phantasm(setup_y)));
    if (line.yellow){
        return 5;
    }
    if (line.level.isNull() || !read){
        return std::nullopt;
    }
    for (const PhoneGame::TextLine& text : read(line.level)){
        if (const std::optional<int> level = phantasm_level(text.text.toStdString())){
            return level;
        }
    }
    return std::nullopt;
}

//  Does a line speak of HP, or of NP? In capitals and at the start of a word, as every version of the game writes them.
bool speaks_of(const QString& text, const char* what){
    return text.contains(QRegularExpression(QString("(?<![A-Za-z])") + what + "(?![a-z])"));
}

}


//  ---- The eyes and the hands

Player::Player(PhoneGame::Host& host, const Pictures& pictures, Counter counter)
    : m_host(host)
    , m_pictures(pictures)
    , m_counter(std::move(counter))
{}

void Player::look(){
    const QImage picture = m_host.picture();
    if (picture.size() != m_picture_size){
        m_picture_size = picture.size();
        m_strips = {0, 0};
        m_fitted = false;
        m_layout = Layout(picture.width(), picture.height());
        if (upright()){
            log("The phone is upright, and Fate/Grand Order lies on its side: open the game on the phone.", COLOR_ORANGE);
        }
    }
    m_sight = Sight(picture, m_layout);
    m_places = Places(m_layout, m_pictures.server());
}
std::optional<Player::Before> Player::fit(bool anew){
    const std::pair<int, int> none(0, 0);
    if (m_fitted && !anew && m_strips == none){
        return std::nullopt;
    }
    const QImage picture = m_sight.picture();
    const std::optional<std::pair<int, int>> black = black_strips(picture);
    std::vector<std::pair<int, int>> others;
    if (m_fitted && !anew){
        //  A dark screen of the game has more black than the phone keeps: the least that was seen counts.
        if (!black){
            return std::nullopt;
        }
        others.emplace_back(std::min(m_strips.first, black->first), std::min(m_strips.second, black->second));
        if (others[0] == m_strips){
            return std::nullopt;
        }
    }else{
        if (black){
            others.push_back(*black);
        }
        others.push_back(none);
    }

    //  The first of the others is taken when it is as good, too: see best_view().
    std::optional<View> better;
    int most = View(picture, m_pictures, m_strips).marks;
    for (size_t c = 0; c < others.size(); c++){
        if (others[c] == m_strips || (better && others[c] == better->strips)){
            continue;
        }
        View view(picture, m_pictures, others[c]);
        if (view.marks > most || (c == 0 && view.marks == most && most > 0 && (black || anew))){
            most = view.marks;
            better.emplace(std::move(view));
        }
    }
    if (most > 0 && black){
        m_fitted = true;
    }
    if (!better){
        return std::nullopt;
    }
    Before before{m_sight, m_places};
    m_strips = better->strips;
    m_sight = better->sight;
    m_places = better->places;
    m_layout = m_sight.layout();
    if (m_strips == none){
        log("The game fills the whole screen of the phone.");
    }else{
        log(
            "The screen is black at its sides (" + std::to_string(m_strips.first) + " and " + std::to_string(m_strips.second) +
            " pixels): the game is in between."
        );
    }
    return before;
}

bool Player::see(Pic pic, const Area& area, double alike) const{
    return find(pic, area, alike).has_value();
}
std::optional<Seen> Player::find(Pic pic, const Area& area, double alike) const{
    return find_mark(m_sight, m_pictures, pic, area, alike);
}
bool Player::wait_for(Pic pic, const Area& area, double seconds, double alike){
    const double until = m_host.now() + seconds;
    for (;;){
        look();
        if (see(pic, area, alike)){
            return true;
        }
        if (m_host.now() >= until){
            return false;
        }
        wait(0.2);
    }
}
bool Player::wait_gone(Pic pic, const Area& area, double seconds, double alike){
    const double until = m_host.now() + seconds;
    for (;;){
        look();
        if (!see(pic, area, alike)){
            return true;
        }
        if (m_host.now() >= until){
            return false;
        }
        wait(0.2);
    }
}

void Player::tap(Place place, int then_msec){
    const QPoint pixel = m_layout.pixel(place);
    m_host.tap(pixel.x(), pixel.y(), 80);
    m_host.wait(then_msec);
}
void Player::wait(double seconds){
    m_host.wait((int)std::lround(seconds * 1000));
}
void Player::log(const std::string& text, Color color){
    m_host.log(QString::fromStdString(text), color);
}
std::vector<PhoneGame::TextLine> Player::read(const Area& area){
    const QRect where = m_sight.pixels(area);
    std::vector<PhoneGame::TextLine> lines = m_host.read(m_sight.picture_of(area));
    for (PhoneGame::TextLine& line : lines){
        line.box.translate(where.topLeft());
    }
    return lines;
}
void Player::end(bool good, const std::string& why){
    throw End{Ending{good, why}};
}
void Player::count(Event event){
    if (m_counter){
        m_counter(event);
    }
}
bool Player::retry(){
    const std::optional<Seen> button = find(Pic::RETRY, m_places.retry());
    if (!button){
        return false;
    }
    log("The connection was lost: Retry.", COLOR_ORANGE);
    tap(button->area.middle());
    wait(2);
    return true;
}


//  ---- The quest

QuestBot::QuestBot(PhoneGame::Host& host, const Pictures& pictures, QuestSettings settings, Counter counter)
    : Player(host, pictures, std::move(counter))
    , m_settings(std::move(settings))
    , m_fruits_left(m_settings.fruits)
{
    if (m_settings.support.filter != SupportClass::AS_IT_IS){
        m_classes = {m_settings.support.filter};
        for (SupportClass next : m_settings.support.next_filters){
            if (next != SupportClass::AS_IT_IS && std::find(m_classes.begin(), m_classes.end(), next) == m_classes.end()){
                m_classes.push_back(next);
            }
        }
    }
}

Ending QuestBot::run(){
    try{
        m_known_at = m_progress_at = m_host.now();
        for (;;){
            look();
            if (const std::optional<Before> before = fit()){
                moved(*before);
            }
            if (const char* screen = known_screen()){
                m_known_at = m_host.now();
                m_unknown_said = false;
                m_from_start = m_from_start || !m_in_battle || m_wave >= 0;
                if (m_screen != screen){
                    m_screen = screen;
                    progress();
                }else if (m_known_at - m_progress_at >= GIVE_UP){
                    m_host.keep_picture(m_sight.picture(), "FateGrandOrder-same-screen");
                    end(false, "The game does not get further than " + m_screen + ". Look at the phone.");
                }
            }else{
                unknown_screen();
            }
            wait(0.5);
        }
    }catch (const End& stop){
        Ending ending = stop.ending;
        ending.why += " (" + times(m_runs, "run", "runs") + ", " + times(m_fruits, "fruit", "fruits") + ")";
        return ending;
    }
}

const char* QuestBot::known_screen(){
    if (retry()){
        progress();
        return "a lost connection";
    }
    if (battle_screen()){
        m_story_possible = false;
        m_in_battle = true;
        m_loss_seen = false;
        turn();
        return "the battle";
    }
    //  Windows first: what is behind them is seen as well.
    if (see(Pic::STAMINA, m_places.ap_mark())){
        restore_ap();
        return "the window to restore AP";
    }
    if (see(Pic::INVENTORY_FULL, m_places.inventory_full())){
        end(true, "The inventory is full: sell or use something first.");
    }
    if (see(Pic::CLOSE, m_places.pods_gone())){
        if (m_settings.play != Play::SAME){
            if (m_wave < 0 && !m_withdrawn){
                message_before_quest();
            }
        }else{
            //  Ordeal Call: the entries of today are used up. The end of a battle that was given up has such a button as well.
            m_last_run = m_last_run || !m_withdrawn;
        }
        tap(m_places.pods_gone_close());
        return "a window with Close";
    }
    if (see(Pic::CLOSE, m_places.interlude_end())){
        tap(m_places.interlude_close());
        return "the end of an Interlude";
    }
    if (see(Pic::START_QUEST, m_places.pod_question())){
        answer_start_question();
        return "the question to start the quest";
    }
    if (see(Pic::MENU, m_places.menu())){
        pick_quest();
        return "the quests";
    }
    if (
        see(Pic::BOND, m_places.bond()) || see(Pic::RESULT, m_places.result()) ||
        see(Pic::MASTER_LEVEL, m_places.master_level()) || see(Pic::MASTER_EXP, m_places.master_exp())
    ){
        result();
        return "the result";
    }
    if (see(Pic::DROPS, m_places.drops())){
        tap(m_places.drops().middle());
        return "the items of the result";
    }
    if (see(Pic::QUEST_REWARD, m_places.quest_reward())){
        if (m_settings.stop_at_reward){
            m_runs++;
            count(Event::RUN);
            end(true, "The quest gave the reward of its first clear.");
        }
        tap(m_places.result_next());
        return "the reward of the quest";
    }
    if (support_screen()){
        no_battle();
        support();
        return "the list of supports";
    }
    if (const std::optional<Seen> button = find(Pic::REPEAT, m_places.repeat())){
        if (m_settings.play != Play::SAME || m_settings.parties > 1){
            //  The next one is on the list. The same one again would come with the same party.
            tap(m_places.repeat_no());
            return "the question to repeat the quest";
        }
        m_going_on = true;
        m_story_possible = false;
        new_run();
        tap(button->area.middle());
        after_quest();
        return "the question to repeat the quest";
    }
    if (see(Pic::WITHDRAW, m_places.withdraw())){
        withdraw();
        return "the lost battle";
    }
    if (m_story_possible && see(Pic::STORY_SKIP, m_places.skip_mark(), STORY_SKIP)){
        m_story_seen = true;
        if (!m_settings.skip_story){
            //  Somebody reads it, for as long as that takes.
            if (!m_story_said){
                m_story_said = true;
                log("A story: the program waits until it is over.");
            }
            progress();
            return "a story that is not skipped";
        }
        tap(m_places.skip());
        wait(0.5);
        tap(m_places.skip_yes());
        return "the story";
    }
    if (see(Pic::SUPPORT_EXTRA, m_places.friend_request())){
        tap(m_places.friend_request_no());
        return "the question for a friend";
    }
    if (see(Pic::BOND_10, m_places.bond_10(), BOND_10)){
        tap(m_places.screen_middle());
        return "the highest bond";
    }
    if (see(Pic::CE_DETAILS, m_places.essence_details())){
        if (m_settings.stop_at_essence){
            m_runs++;
            count(Event::RUN);
            end(true, "A Craft Essence was the reward.");
        }
        tap(m_places.essence_details_close());
        return "a Craft Essence";
    }
    if (see(Pic::RANK_UP, m_places.rank_up())){
        tap(m_places.screen_middle());
        return "a skill or a Noble Phantasm that ranks up";
    }
    if (!m_in_battle){
        if (card_screen()){
            //  Started here: from the button Attack on it is known what to do.
            m_in_battle = true;
            tap(m_places.cards_back());
            return "the cards";
        }
        if (party_screen()){
            no_battle();
            start_quest();
            return "the party";
        }
        return nullptr;
    }
    //  One or two Servants to be seen, and no button Attack: one of them falls. Black: the next wave.
    int servants = 0;
    for (int slot = 0; slot < 3; slot++){
        servants += see(Pic::SERVANT, m_places.servant_mark(slot), SERVANT_MARK) ? 1 : 0;
    }
    if ((servants == 1 || servants == 2 || m_sight.brightest(m_places.battle_middle()) <= 55) && !card_screen()){
        tap(m_places.battle_ground());
    }
    return nullptr;
}

void QuestBot::unknown_screen(){
    const double time = m_host.now();
    const double since = time - m_known_at;
    if (since >= GIVE_UP){
        m_host.keep_picture(m_sight.picture(), "FateGrandOrder-unknown-screen");
        end(false, "For " + std::to_string((int)GIVE_UP / 60) + " minutes nothing on the screen was known. Look at the phone.");
    }
    if (since >= 60 && !m_unknown_said){
        m_unknown_said = true;
        log("Nothing on the screen is known for a minute now. The program goes on looking.", COLOR_ORANGE);
        m_host.keep_picture(m_sight.picture(), "FateGrandOrder-unknown-minute");
    }
    //  The five cards are still there: a tap did not come through. Back, and choose them again.
    if (m_in_battle && since >= 12 && time - m_cards_at >= 12 && card_screen()){
        m_cards_at = time;
        m_same_turn = true;
        if (++m_card_tries >= 8){
            m_host.keep_picture(m_sight.picture(), "FateGrandOrder-cards");
            end(false, "The cards were chosen 8 times, and the game did not take them. Look at the phone.");
        }
        log("The cards were not all taken: they are chosen again.", COLOR_ORANGE);
        tap(m_places.cards_back());
        return;
    }
    if (since >= 20 && time - m_strips_at >= 5){
        m_strips_at = time;
        if (const std::optional<Before> before = fit(true)){
            moved(*before);
        }
    }
}

void QuestBot::moved(const Before& before){
    if (m_wave < 0){
        return;
    }
    const auto was_there = [&](const cv::Mat& cut, const Area& area, double alike = ALIKE){
        return before.sight.has(cut, area, alike);
    };
    const bool battle = was_there(m_pictures.get(Pic::BATTLE), before.places.battle_mark());
    const int old_master = m_master ? *m_master : before.places.master_usual();
    m_same_wave = !battle || same_wave(before.sight, before.places.wave(old_master));
    for (int slot = 0; slot < 3; slot++){
        Fighter& fighter = m_fighters[(size_t)slot];
        if (!battle || !was_there(fighter.look, before.places.servant_look(slot))){
            fighter.look = cv::Mat();
            continue;
        }
        fighter.look = m_sight.cut(m_places.servant_look(slot));
        for (int skill = 0; skill < 3; skill++){
            //  A skill that was used already is not seen as ready again in this battle.
            cv::Mat& ready = fighter.ready[(size_t)skill];
            ready = was_there(ready, before.places.skill_icon(slot * 3 + skill), SKILL_READY)
                ? m_sight.cut(m_places.skill_icon(slot * 3 + skill))
                : cv::Mat();
        }
    }
}

//  In a quest that is only a story nothing is asked for before it begins, and nothing is agreed to that is not known.
void QuestBot::no_battle(){
    if (m_settings.play == Play::STORIES){
        end(true, "The quest at the top of the list has a battle: the program stops before it begins.");
    }
}

void QuestBot::message_before_quest(){
    m_host.keep_picture(m_sight.picture(), "FateGrandOrder-message");
    end(false, "The quest does not begin: the game shows a message. Look at the phone.");
}

void QuestBot::answer_start_question(){
    if (m_settings.play != Play::SAME){
        m_host.keep_picture(m_sight.picture(), "FateGrandOrder-question");
        end(false, "The game asks something before the quest begins, and the program does not answer that here: it could cost something. Look at the phone.");
    }
    tap(m_places.pod_question().middle());
}

void QuestBot::stop_when_asked(){
    if (m_settings.stop_asked && m_settings.stop_asked()){
        end(true, "Stopped after the run, as you asked.");
    }
}

void QuestBot::new_run(){
    //  Only after a battle: the quest is sometimes tapped more than once.
    if (m_wave >= 0){
        m_runs++;
        m_lost_in_a_row = 0;
        m_quest_done = true;
        count(Event::RUN);
        log("Run " + std::to_string(m_runs) + " is done (" + times(m_turn + 1, "turn", "turns") + " in the last wave).", COLOR_BLUE);
    }else if (m_settings.play != Play::SAME && m_story_seen){
        m_runs++;
        m_quest_done = true;
        count(Event::RUN);
        log("Run " + std::to_string(m_runs) + " is done: a quest without a battle.", COLOR_BLUE);
    }
    m_story_seen = false;
    m_start_at.reset();
    if (m_settings.parties > 1){
        m_party_chosen = false;
    }
    m_wave = -1;
    m_turn = -1;
    m_wave_picture = cv::Mat();
    m_same_wave = false;
    m_danger = -1;
    m_same_turn = false;
    m_fighters = {};
    m_in_battle = false;
    if (m_settings.runs > 0 && m_runs >= m_settings.runs){
        end(true, "All runs are done.");
    }
    stop_when_asked();
}

void QuestBot::pick_quest(){
    m_going_on = false;
    new_run();
    if (m_last_run){
        end(true, "The entries of today are used up.");
    }
    m_withdrawn = false;
    if (m_settings.play != Play::SAME){
        if (m_quest_done && same_quest()){
            end(true, "The quest at the top of the list is still the one that was just done: there is no new one.");
        }
        const cv::Mat name = steady_quest_name();
        if (name.empty()){
            return;
        }
        m_quest_done = false;
        m_quest_name = name;
        m_story_possible = true;
    }
    tap(m_places.first_quest());
    after_quest();
}

//  A 2 in place of a 3 is a few pixels of the name, and enough: other names on example pictures differ in 46 and more.
static bool one_name(const cv::Mat& a, const cv::Mat& b){
    if (a.empty() || a.size() != b.size()){
        return false;
    }
    cv::Mat differ;
    cv::absdiff(a, b, differ);
    return cv::countNonZero(differ > 60) <= 6;
}

cv::Mat QuestBot::steady_quest_name(){
    //  While the list fades in, or behind a window, the same name has other pixels.
    cv::Mat last;
    for (const double until = m_host.now() + 15;;){
        if (!see(Pic::MENU, m_places.menu())){
            return cv::Mat();
        }
        const double light = m_sight.brightness(m_places.menu()).first;
        m_menu_light = std::max(m_menu_light, light);
        const cv::Mat name = light >= 0.93 * m_menu_light ? m_sight.cut(m_places.first_quest_name()) : cv::Mat();
        if (one_name(name, last)){
            return name;
        }
        if (m_host.now() >= until){
            return cv::Mat();
        }
        last = name;
        wait(1);
        look();
    }
}

bool QuestBot::same_quest(){
    //  The new one can take a while to come: the game shows first what was cleared.
    for (const double until = m_host.now() + 10;;){
        if (!one_name(steady_quest_name(), m_quest_name)){
            return false;
        }
        if (m_host.now() >= until){
            return true;
        }
        wait(1);
        look();
    }
}

void QuestBot::after_quest(){
    wait(2.5);
    look();
    if (see(Pic::CLOSE, m_places.pods_gone())){
        if (m_settings.play != Play::SAME){
            message_before_quest();
        }
        end(true, "The entries of today are used up.");
    }
    if (see(Pic::INVENTORY_FULL, m_places.inventory_full())){
        end(true, "The inventory is full: sell or use something first.");
    }
    if (see(Pic::START_QUEST, m_places.pod_question())){
        answer_start_question();
        wait(2.5);
        look();
    }
    if (see(Pic::STAMINA, m_places.ap_mark())){
        restore_ap();
    }
}

void QuestBot::restore_ap(){
    stop_when_asked();
    if (m_settings.play == Play::STORIES){
        //  Whether the quest has a battle shows only after the AP: the fruit could be eaten for nothing.
        end(true, "The AP are used up. For quests without a battle the program takes no fruit.");
    }
    const cv::Mat title = m_sight.cut(m_places.ap_title());
    while (!m_fruits_left.empty() && m_fruits < m_settings.most_fruits){
        const Fruit fruit = m_fruits_left.front();
        //  The window with OK comes over this one. Without it, OK is the place of another fruit.
        bool asked = false;
        for (int tries = 0; tries < 2 && !asked; tries++){
            tap(m_places.ap_scroll(fruit));
            wait(0.5);
            look();
            const double lit = m_sight.brightness(m_places.ap_close_look()).first;
            tap(m_places.ap_fruit(fruit));
            const double until = m_host.now() + 2.5;
            while (!asked && m_host.now() < until){
                wait(0.3);
                look();
                asked = m_sight.brightness(m_places.ap_close_look()).first <= lit * DIMMED;
            }
        }
        if (!asked){
            log(std::string("The ") + fruit_name(fruit) + " was not taken: there are none left.", COLOR_ORANGE);
            m_fruits_left.erase(m_fruits_left.begin());
            continue;
        }
        wait(0.5);
        tap(m_places.ap_ok());
        //  The fruit is eaten when the game says so, and nothing else is touched until then.
        constexpr double ANSWER = 60;
        double until = m_host.now() + ANSWER;
        for (;;){
            wait(0.5);
            look();
            if (retry()){
                until = m_host.now() + ANSWER;
                continue;
            }
            if (!m_sight.has(title, m_places.ap_title(), 0.95) && !see(Pic::STAMINA, m_places.ap_mark())){
                break;
            }
            if (m_host.now() >= until){
                m_host.keep_picture(m_sight.picture(), "FateGrandOrder-ap");
                end(false, std::string("The game did not take the ") + fruit_name(fruit) + ". Look at the phone.");
            }
        }
        m_fruits++;
        count(Event::FRUIT);
        log(std::string("AP restored with a ") + fruit_name(fruit) + " (" + std::to_string(m_fruits) + " of at most " +
            std::to_string(m_settings.most_fruits) + ").", COLOR_BLUE);
        return;
    }
    if (!m_settings.wait_for_ap){
        end(true, m_settings.fruits.empty() ? "The AP are used up." : "The AP are used up, and the fruits that may be used as well.");
    }
    tap(m_places.ap_close());
    log("The AP are used up. The program waits for more, and looks again every minute.");
    for (int seconds = 0; seconds < 60; seconds++){
        stop_when_asked();
        wait(1);
    }
    progress();
}

void QuestBot::result(){
    m_in_battle = false;
    m_story_possible = true;
    if (m_settings.stop_at_bond){
        if (see(Pic::BOND, m_places.bond())){
            m_runs++;
            count(Event::RUN);
            end(true, "The bond level of a Servant went up.");
        }
        //  One tap at a time: the window with the higher level could be gone otherwise before it is seen.
        tap(m_places.result_next(), 1200);
        return;
    }
    for (int c = 0; c < 8; c++){
        tap(m_places.result_next(), 100);
    }
}

void QuestBot::withdraw(){
    //  A lost battle is not a run, and it is one lost battle however long this takes.
    m_wave = -1;
    m_in_battle = false;
    m_story_seen = false;
    if (!m_loss_seen){
        m_loss_seen = true;
        m_lost_in_a_row++;
        count(Event::WITHDRAWAL);
        if (!m_settings.withdraw){
            end(false, "The battle was lost.");
        }
        if (m_lost_in_a_row >= 3){
            end(false, "The battle was lost three times in a row.");
        }
        log("The battle was lost: withdraw.", COLOR_ORANGE);
    }
    const std::optional<Seen> button = find(Pic::WITHDRAW, m_places.withdraw());
    if (!button){
        return;
    }
    const double lit = m_sight.brightness(button->area).first;
    tap(button->area.middle());

    //  "Yes" is where the buttons are that go on with the battle for a Command Spell or Saint Quartz. So it is
    //  touched only when the window with the question is there: it is over the button, or the button is dark.
    bool asked = false;
    for (double until = m_host.now() + 3; !asked && m_host.now() < until;){
        wait(0.3);
        look();
        asked = !see(Pic::WITHDRAW, m_places.withdraw()) || m_sight.brightness(button->area).first <= lit * DIMMED;
    }
    if (!asked){
        return;
    }
    wait(0.5);
    tap(m_places.withdraw_yes());
    m_withdrawn = true;

    const double since = m_host.now();
    double tapped_at = since + 2;
    while (m_host.now() < since + 20){
        wait(0.5);
        look();
        if (retry()){
            continue;
        }
        if (see(Pic::CLOSE, m_places.pods_gone())){
            tap(m_places.withdraw_close());
            wait(1);
            return;
        }
        if (see(Pic::MENU, m_places.menu())){
            return;
        }
        if (m_host.now() - tapped_at >= 2){
            //  A window whose button is not known.
            tapped_at = m_host.now();
            tap(m_places.withdraw_close());
        }
    }
}


//  ---- The support

void QuestBot::support(){
    const SupportWish& wish = m_settings.support;
    wait_for_supports();
    if (wish.any()){
        first_support();
    }else{
        int swipes = 0;
        int refreshes = 0;
        wait(0.5);
        for (;;){
            const Find found = wished_support();
            if (found == Find::TAKEN){
                log("The support that was wished for is there.");
                break;
            }
            if (found == Find::GONE){
                break;
            }
            if (found == Find::FURTHER_DOWN && swipes < 10){
                const QPoint from = m_sight.layout().pixel(m_places.support_swipe_from());
                const QPoint to = m_sight.layout().pixel(m_places.support_swipe_to());
                m_host.swipe(from.x(), from.y(), to.x(), to.y(), 700);
                swipes++;
                wait(0.7);
                continue;
            }
            if (next_class()){
                swipes = 0;
                continue;
            }
            if (refreshes < wish.refreshes){
                refresh_supports();
                refreshes++;
                swipes = 0;
                continue;
            }
            if (!wish.first_after_all){
                end(false, "The support that was wished for is not in the list.");
            }
            log("The support that was wished for is not in the list: the first one is taken.", COLOR_ORANGE);
            if (m_class > 0){
                show_class(0);
            }
            tap(m_places.support_top());
            first_support();
            break;
        }
    }
    progress();
    if (!m_going_on){
        const double until = m_host.now() + 8;
        do{
            wait(1);
            look();
            if (battle_screen()){
                return;
            }
        }while (!party_screen() && m_host.now() < until);
        start_quest();
        wait(5);
    }
}

bool QuestBot::support_screen() const{
    return see(Pic::SUPPORT_SCREEN, m_places.support_mark(), SUPPORT_SCREEN) ||
        (see(Pic::SUPPORT_SCREEN, m_places.support_mark(), SUPPORT_SCREEN_MAYBE) && !party_screen());
}

bool QuestBot::classes_there(){
    if (see(Pic::SUPPORT_EXTRA, m_places.support_extra())){
        m_eleven = false;
        return true;
    }
    const cv::Mat& usual = m_pictures.get(Pic::SUPPORT_EXTRA);
    cv::Mat smaller;
    cv::resize(usual, smaller, cv::Size(), SMALLER_CLASSES, SMALLER_CLASSES, cv::INTER_AREA);
    if (m_sight.has(smaller, m_places.support_extra())){
        m_eleven = true;
        return true;
    }
    return false;
}
void QuestBot::show_class(size_t which){
    m_class = which;
    if (which < m_classes.size() && support_screen()){
        tap(m_places.support_class(m_classes[which], m_eleven));
        wait(0.5);
    }
}
bool QuestBot::next_class(){
    if (m_class + 1 >= m_classes.size()){
        return false;
    }
    log("Nobody fits in this class of the supports: the next one.");
    show_class(m_class + 1);
    tap(m_places.support_top());
    wait(0.5);
    return true;
}

void QuestBot::wait_for_supports(){
    const double until = m_host.now() + 60;
    while (m_host.now() < until){
        look();
        if (retry()){
            continue;
        }
        if (!support_screen() && (battle_screen() || party_screen())){
            return;
        }
        if (classes_there()){
            if (
                see(Pic::SUPPORT_SETUP, m_places.support_setup(), SUPPORT_SETUP) || see(Pic::GUEST, m_places.support_friend()) ||
                see(Pic::SUPPORT_NOT_FOUND, m_places.support_none())
            ){
                break;
            }
        }
        wait(0.5);
    }
    m_refreshed_at = m_host.now();
    show_class(0);
}

void QuestBot::refresh_supports(){
    const double until = m_refreshed_at + REFRESH_EVERY;
    while (m_host.now() < until){
        look();
        if (see(Pic::SUPPORT_REFRESH, m_places.support_refresh_mark())){
            break;
        }
        wait(0.5);
    }
    look();
    if (!support_screen()){
        return;
    }
    tap(m_places.support_refresh());
    wait(1);
    look();
    if (battle_screen()){
        return;
    }
    tap(m_places.support_refresh_yes());
    wait(0.5);
    wait_for_supports();
}

bool QuestBot::support_taken(double seconds){
    double until = m_host.now() + seconds;
    for (;;){
        look();
        if (retry()){
            //  The game asks for the same support again.
            until = m_host.now() + seconds;
            continue;
        }
        if (!support_screen()){
            return true;
        }
        if (m_host.now() >= until){
            return false;
        }
        wait(0.2);
    }
}

void QuestBot::first_support(){
    for (int tries = 0; tries < 4; tries++){
        wait(0.5);
        look();
        if (!support_screen()){
            return;             //  the game was slow with the support that was tapped before
        }
        while (see(Pic::SUPPORT_NOT_FOUND, m_places.support_none()) && next_class()){
            look();
        }
        if (!support_screen()){
            return;
        }
        tap(m_places.support_first());
        if (support_taken(10)){
            return;
        }
        //  A friend without a Servant for others, or a list without anybody.
        refresh_supports();
    }
    end(false, "No support could be chosen. Look at the phone.");
}

QuestBot::Find QuestBot::wished_support(){
    look();
    if (!support_screen()){
        return Find::GONE;
    }
    if (m_settings.support.friends_only){
        const Area all = m_places.support_friend();
        if (!see(Pic::FRIEND, all) && !see(Pic::GUEST, all) && !see(Pic::FOLLOW, all)){
            return Find::REFRESH;       //  the friends are at the top: further down are none
        }
    }
    std::vector<int> setups;
    for (const Seen& button : m_sight.find_all(m_pictures.get(Pic::SUPPORT_SETUP), m_places.support_setup(), SUPPORT_SETUP)){
        if (fits(button.area.y)){
            setups.push_back(button.area.y);
        }
    }
    if (m_settings.support.levels() && !setups.empty()){
        setups = with_levels(std::move(setups));
        if (!support_screen()){
            return Find::GONE;
        }
    }
    if (!setups.empty()){
        tap(m_places.support(setups.front()).middle());
        if (support_taken(30)){
            return Find::TAKEN;
        }
    }
    if (see(Pic::SUPPORT_BAR_TOP, m_places.support_bar_top())){
        return Find::FURTHER_DOWN;
    }
    if (see(Pic::SUPPORT_BAR_MOVED, m_places.support_bar_top()) && !see(Pic::SUPPORT_BAR_BOTTOM, m_places.support_bar_bottom())){
        return Find::FURTHER_DOWN;
    }
    return Find::REFRESH;
}

bool QuestBot::fits(int setup_y) const{
    const SupportWish& wish = m_settings.support;
    const Area one = m_places.support(setup_y);
    if (wish.friends_only){
        const Area mark = one.within(m_places.support_friend());
        if (!see(Pic::FRIEND, mark) && !see(Pic::GUEST, mark) && !see(Pic::FOLLOW, mark)){
            return false;
        }
    }
    const Area pictures = one.within(m_places.support_pictures());
    if (!wish.servants.empty()){
        const bool there = std::any_of(wish.servants.begin(), wish.servants.end(), [&](const cv::Mat& servant){
            //  A friend that is locked has a lock over the left side of the Servant.
            constexpr int LOCK = 15;
            return servant.cols > LOCK && m_sight.has(servant(cv::Rect(LOCK, 0, servant.cols - LOCK, servant.rows)), pictures);
        });
        if (!there){
            return false;
        }
    }
    if (wish.essences.empty()){
        //  Only the Servant is named: one without any Craft Essence is not what is meant.
        return wish.servants.empty() || !see(Pic::SUPPORT_NO_CE, pictures);
    }
    const bool grand = see(Pic::GRAND_CE, m_places.support_grand_mark(setup_y));
    return std::any_of(wish.essences.begin(), wish.essences.end(), [&](const cv::Mat& essence){
        const auto there = [&](const Area& area, const auto& limit_break){
            const std::optional<Seen> seen = m_sight.find(essence, area);
            return seen && (!wish.limit_broken || see(Pic::LIMIT_BROKEN, limit_break(seen->area.y), LIMIT_BREAK));
        };
        if (!grand){
            return there(pictures, [&](int y){ return m_places.support_limit_break(y); });
        }
        const auto limit_break = [&](int y){ return m_places.support_grand_limit_break(y); };
        return there(m_places.support_grand_essence(setup_y, 0), limit_break) || there(m_places.support_grand_essence(setup_y, 1), limit_break);
    });
}

std::vector<int> QuestBot::with_levels(std::vector<int> setups){
    const SupportWish& wish = m_settings.support;
    const auto keep = [&](const std::vector<int>& skills, bool append){
        std::erase_if(setups, [&](int setup_y){
            return !std::all_of(skills.begin(), skills.end(), [&](int skill){
                return level_ten(m_sight, m_places, m_pictures, setup_y, skill, append);
            });
        });
    };
    if (!wish.skills.empty()){
        if (!show_skills(false)){
            return {};
        }
        keep(wish.skills, false);
    }
    if (wish.phantasm_level > 1){
        std::erase_if(setups, [&](int setup_y){
            const std::optional<int> level = level_of_phantasm(m_sight, m_places, setup_y, [&](const QImage& part){ return m_host.read(part); });
            log(level ? "The Noble Phantasm of a support is at level " + std::to_string(*level) + "." : std::string("The level of a support's Noble Phantasm could not be read."));
            return level.value_or(0) < wish.phantasm_level;
        });
    }
    if (!wish.appends.empty() && !setups.empty()){
        const bool shown = show_skills(true);
        if (shown){
            keep(wish.appends, true);
        }
        if (!show_skills(false) || !shown){
            return {};
        }
    }
    return setups;
}

bool QuestBot::show_skills(bool append){
    const Skills wanted = append ? Skills::APPEND : Skills::NORMAL;
    //  The button goes from the skills to the append skills, to both together, and back.
    for (int taps = 0;; taps++){
        Skills shown = Skills::UNKNOWN;
        for (int looks = 0; looks < 4 && shown != wanted; looks++){
            wait(looks == 0 ? 0 : 0.3);
            look();
            shown = Skills::UNKNOWN;
            for (const Seen& button : m_sight.find_all(m_pictures.get(Pic::SUPPORT_SETUP), m_places.support_setup(), SUPPORT_SETUP)){
                shown = shown == Skills::UNKNOWN ? skills_shown(m_sight, m_places, button.area.y) : shown;
            }
            if (taps == 0 && shown != Skills::UNKNOWN){
                break;
            }
        }
        if (shown == wanted){
            return true;
        }
        if (taps == 3 || !support_screen()){
            log(append ? "The append skills of the supports were not seen." : "The skills of the supports were not seen.", COLOR_ORANGE);
            return false;
        }
        tap(m_places.support_skill_display(), 500);
    }
}


//  ---- The party

void QuestBot::start_quest(){
    look();
    choose_party();
    if (m_settings.play == Play::NEXT){
        //  What the game says about a Servant that is tired is not known, so it is not answered.
        m_start_at = m_start_at.value_or(m_host.now());
        if (m_host.now() - *m_start_at >= START_WITHIN){
            m_host.keep_picture(m_sight.picture(), "FateGrandOrder-party");
            end(false, "The battle does not begin with this party. In a tower that can be a Servant who is tired from a floor before. Look at the phone.");
        }
    }
    for (int tries = 0; tries < 3; tries++){
        look();
        const Area all{0, 0, m_sight.layout().width(), m_sight.layout().height()};
        const cv::Mat before = m_sight.cut(all);
        tap(m_places.start_quest());
        wait(2);
        look();
        if (!m_sight.has(before, all, 0.98)){
            break;          //  otherwise the tap did not come through
        }
    }
    m_story_possible = true;
}

void QuestBot::choose_party(){
    //  The parties take turns: a battle that was lost does not count.
    const int wanted = m_settings.party - 1 + (m_settings.party > 0 ? m_runs % std::max(1, m_settings.parties) : 0);
    if (m_party_chosen || wanted < 0 || wanted > 14){
        return;
    }
    const std::string name = "Party " + std::to_string(wanted + 1);
    for (int tries = 0;; tries++){
        int chosen = -1;
        if (const std::optional<Seen> dot = find(Pic::SELECTED_PARTY, m_places.party_mark(), SELECTED_PARTY)){
            int nearest = 0;
            for (int party = 0; party < 15; party++){
                const int away = std::abs(m_places.party(party).x - dot->area.middle().x);
                if (chosen < 0 || away < nearest){
                    chosen = party;
                    nearest = away;
                }
            }
        }
        if (chosen == wanted){
            log(name + " is chosen.");
            //  The game keeps the party for the next time.
            m_party_chosen = true;
            return;
        }
        if (tries == 3){
            log(name + " was tapped, and it was not seen that it is chosen.", COLOR_ORANGE);
            return;
        }
        if (chosen < 0){
            //  The button Start Quest does nothing after a tap on the party that was chosen already: another one first.
            tap(m_places.party(wanted == 0 ? 1 : 0));
            wait(1);
        }
        tap(m_places.party(wanted));
        wait(1.2);
        look();
    }
}


//  ---- The battle

void QuestBot::turn(){
    wait(0.5);
    look();
    if (m_windows < 2 && target_window()){
        //  A window that was left open by a skill. (Twice the same: a dark place is taken for one.)
        m_windows++;
        tap(m_places.target_window_cross().middle());
        return;
    }
    if (!battle_screen()){
        return;
    }
    if (m_settings.play == Play::STORIES){
        m_host.keep_picture(m_sight.picture(), "FateGrandOrder-battle");
        end(false, "A battle began, and this is for quests without one: it is open on the phone.");
    }
    m_start_at.reset();
    if (m_wave < 0 && !m_from_start){
        log("Started in a battle: this is taken for its first turn.");
    }
    see_wave();
    std::vector<int> phantasms;
    int cards_first = 0;
    if (!m_same_turn){
        progress();
        m_card_tries = 0;
        m_windows = 0;
        m_turn++;
        if (m_wave + 1 == m_settings.pause_wave && m_turn + 1 == m_settings.pause_turn){
            end(true, "Wave " + std::to_string(m_wave + 1) + ", turn " + std::to_string(m_turn + 1) + ": the program stops here, as you asked, and the battle is open on the phone.");
        }
        count(Event::TURN);
        see_danger();
        see_servants();
        heal();
    }
    const std::vector<Action>& actions = m_settings.command.at((size_t)m_wave, (size_t)m_turn);
    if (!m_wait_said && m_settings.command.waits_for_wave((size_t)m_wave, (size_t)m_turn)){
        m_wait_said = true;
        log(
            "The skill command has nothing for turn " + std::to_string(m_turn + 1) + " of wave " + std::to_string(m_wave + 1) +
            ": what comes next in it waits for the next wave. A raid has only one wave: write \",\" there instead of \",#,\".",
            COLOR_ORANGE
        );
    }
    for (const Action& action : actions){
        if (action.kind == Action::Kind::ATTACK){
            phantasms = action.phantasms;
            cards_first = action.cards_first;
        }else if (!m_same_turn){
            act(action);
        }
    }
    if (!m_same_turn && now(m_settings.skills)){
        use_ready_skills();
    }
    if (now(m_settings.phantasms)){
        for (int slot = 0; slot < 3; slot++){
            if (m_fighters[(size_t)slot].there && std::find(phantasms.begin(), phantasms.end(), slot) == phantasms.end()){
                phantasms.push_back(slot);
            }
        }
    }
    attack(phantasms, cards_first);
}

bool QuestBot::same_wave(const Sight& sight, const Area& area) const{
    return sight.has(m_wave_picture, area, SAME_WAVE) || sight.has_white(m_wave_picture, area, SAME_WAVE_WHITE);
}

void QuestBot::see_wave(){
    const Area area = m_places.wave(master());
    if (m_same_wave){
        m_same_wave = false;
        m_wave_picture = m_sight.cut(area);
        return;
    }
    if (same_wave(m_sight, area)){
        return;
    }
    m_wave++;
    m_turn = -1;
    m_danger = -1;
    m_same_turn = false;
    m_wave_picture = m_sight.cut(area);
    log("Wave " + std::to_string(m_wave + 1) + ".");
}

void QuestBot::see_danger(){
    if (!m_settings.aim && m_settings.phantasms != Use::DANGER && m_settings.skills != Use::DANGER){
        return;
    }
    //  The strongest enemy Servant of a battle mostly stands at the right.
    int danger = -1;
    for (int enemy = 2; enemy >= 0 && danger < 0; enemy--){
        const Area area = m_places.target_mark(enemy);
        if (see(Pic::TARGET_DANGER, area) || see(Pic::TARGET_SERVANT, area)){
            danger = enemy;
        }
    }
    if (m_settings.aim && danger >= 0 && danger != m_danger){
        tap(m_places.enemy(danger));
        wait(0.5);
        tap(m_places.beside());
        look();
    }
    m_danger = danger;
}

void QuestBot::see_servants(){
    for (int slot = 0; slot < 3; slot++){
        Fighter& fighter = m_fighters[(size_t)slot];
        fighter.there = see(Pic::SERVANT, m_places.servant_mark(slot), SERVANT_MARK);
        if (!fighter.there){
            fighter.look = cv::Mat();
            continue;
        }
        //  Another Servant than before (or the first turn): its skills can be used, so this is how they look then.
        const Area look_area = m_places.servant_look(slot);
        if (fighter.look.empty() || !m_sight.has(fighter.look, look_area)){
            fighter.look = m_sight.cut(look_area);
            for (int skill = 0; skill < 3; skill++){
                fighter.ready[(size_t)skill] = m_sight.cut(m_places.skill_icon(slot * 3 + skill));
            }
        }
    }
}

int QuestBot::master(){
    if (!m_master || !(m_master_layout == m_sight.layout())){
        m_master.reset();
        const std::optional<Seen> menu = find(Pic::BATTLE_MENU, m_places.battle_menu());
        if (!menu){
            return m_places.master_usual();
        }
        m_master = menu->area.middle().x;
        m_master_layout = m_sight.layout();
    }
    return *m_master;
}

bool QuestBot::target_window() const{
    //  The skills in the middle are behind it.
    for (int skill = 3; skill < 7; skill++){
        if (m_sight.brightest(m_places.skill_frame(skill)) > 100){
            return false;
        }
    }
    return
        m_sight.brightest(m_places.target_window_left()) <= 70 &&
        m_sight.brightest(m_places.target_window_right()) <= 70 &&
        m_sight.brightest(m_places.target_window_cross()) >= 120;
}

//  Who a skill is for: with fewer Servants on the field, the window has fewer places.
Target QuestBot::place_of(Target target) const{
    if (target != Target::FIRST && target != Target::SECOND && target != Target::THIRD){
        return target;
    }
    const int there = (m_fighters[0].there ? 1 : 0) + (m_fighters[1].there ? 1 : 0) + (m_fighters[2].there ? 1 : 0);
    if (there == 1){
        return Target::SECOND;
    }
    if (there == 2){
        switch (target){
        case Target::FIRST: return Target::LEFT;
        case Target::THIRD: return Target::RIGHT;
        default:            return m_fighters[2].there ? Target::LEFT : Target::RIGHT;
        }
    }
    return target;
}

bool QuestBot::wait_for_battle(double seconds){
    //  A short animation can be over before it is seen.
    if (wait_gone(Pic::BATTLE, m_places.battle_mark(), 2.3) && !m_skill_question){
        m_skill_question = false;
    }
    return wait_for(Pic::BATTLE, m_places.battle_mark(), seconds);
}

void QuestBot::heal(){
    if (m_heals >= m_settings.heals){
        return;
    }
    int weakest = -1;
    double least = m_settings.heal_below / 100.;
    for (int slot = 0; slot < 3; slot++){
        const std::optional<double> has = health(m_sight, m_places, m_pictures, slot);
        if (has && *has < least){
            weakest = slot;
            least = *has;
        }
    }
    if (weakest < 0){
        return;
    }
    const std::string who = "Servant " + std::to_string(weakest + 1) + " has about " + percent(least) + " of its HP";
    const std::optional<Seen> spells = find(Pic::COMMAND_SPELL, m_places.command_spell());
    if (!spells){
        log(who + ", and there is no Command Spell left.", COLOR_ORANGE);
        m_heals = m_settings.heals;
        return;
    }
    log(who + ": a Command Spell restores them.", COLOR_BLUE);
    tap(Place{spells->area.x, 150});
    wait(1);
    look();

    //  No example picture has this window: only what is written there tells which line is for the HP. Whatever is not
    //  as expected ends the program, before anything is used.
    const auto stop = [&](const std::string& why){
        m_host.keep_picture(m_sight.picture(), "FateGrandOrder-command-spells");
        end(false, "The window of the Command Spells is not as the program expects it (" + why + "), so none was used. The battle is open on the phone.");
    };
    const auto lines_of = [&](const std::vector<PhoneGame::TextLine>& lines, const char* what, const char* other){
        std::vector<QPoint> ret;
        for (const PhoneGame::TextLine& line : lines){
            if (speaks_of(line.text, what) && !speaks_of(line.text, other)){
                ret.push_back(line.box.center());
            }
        }
        return ret;
    };
    const std::vector<PhoneGame::TextLine> lines = read(m_places.command_spell_text());
    const std::vector<QPoint> hp = lines_of(lines, "HP", "NP");
    if (hp.empty()){
        stop("no line speaks of HP");
    }
    const double unit = m_sight.layout().game().height() / (double)m_sight.layout().height();
    const auto apart = [&](const QPoint& a, const QPoint& b){ return std::abs(a.y() - b.y()) / unit; };
    for (const QPoint& other : hp){
        if (apart(hp[0], other) > 200){
            stop("more than one line speaks of HP");
        }
    }
    for (const QPoint& other : lines_of(lines, "NP", "HP")){
        if (apart(hp[0], other) < 60){
            stop("the lines with HP and NP are too close together");
        }
    }
    m_host.tap(hp[0], 80);
    if (!wait_for(Pic::CANCEL, m_places.command_spell_cancel(), 3)){
        stop("nothing is asked after the tap on HP");
    }
    const std::vector<PhoneGame::TextLine> question = read(m_places.command_spell_question());
    if (lines_of(question, "HP", "NP").empty() || !lines_of(question, "NP", "HP").empty()){
        stop("the question does not speak of HP");
    }
    m_heals++;
    tap(m_places.skill_ok());
    wait(1);
    static const Target WHO[] = {Target::FIRST, Target::SECOND, Target::THIRD};
    tap(m_places.target(place_of(WHO[weakest])));
    tap(m_places.beside());
    wait_for_battle(15);
    look();
    see_servants();
}

void QuestBot::act(const Action& action){
    switch (action.kind){
    case Action::Kind::SKILL:
        use_skill(m_places.skill(action.which), action.targets);
        break;
    case Action::Kind::MASTER_SKILL:
        tap(m_places.master_skills(master()));
        wait(1.5);
        use_skill(m_places.master_skill(action.which, master()), action.targets);
        break;
    case Action::Kind::COMMAND_SPELL:{
        look();
        const std::optional<Seen> spells = find(Pic::COMMAND_SPELL, m_places.command_spell());
        if (!spells){
            end(false, "The command asks for a Command Spell, and there is none.");
        }
        tap(Place{spells->area.x, 150});
        wait(0.5);
        tap(m_places.command_spell_np());
        if (!wait_for(Pic::CANCEL, m_places.command_spell_cancel(), 2)){
            end(false, "The command asks for a Command Spell, and there is none.");
        }
        tap(m_places.skill_ok());
        wait(0.5);
        for (Target target : action.targets){
            wait(0.5);
            tap(m_places.target(place_of(target)));
        }
        tap(m_places.beside());
        wait_for_battle(15);
        break;
    }
    case Action::Kind::ENEMY:
        tap(m_places.enemy(action.which));
        wait(0.5);
        tap(m_places.beside());
        break;
    case Action::Kind::ORDER_CHANGE:
        order_change(action);
        break;
    case Action::Kind::ATTACK:
        break;
    }
}

//  The game can ask before each skill (a setting of the game). The first skill that is used shows it: one that
//  was not ready asks nothing.
void QuestBot::answer_skill_question(){
    if (!m_skill_question.value_or(true)){
        return;
    }
    if (wait_for(Pic::SKILL_USE, m_places.skill_question(), 0.5)){
        m_skill_question = true;
        tap(m_places.skill_ok());
    }
}

void QuestBot::use_skill(Place place, const std::vector<Target>& targets){
    tap(place);
    answer_skill_question();
    bool transform = false;
    for (Target target : targets){
        if (target == Target::TRANSFORM){
            transform = true;
            continue;
        }
        wait(0.5);
        tap(m_places.target(place_of(target)));
    }
    //  Closes the window of a skill that is not ready, and speeds the animation up.
    tap(m_places.beside(), 100);
    if (!wait_for_battle(15)){
        log("The button Attack did not come back after a skill.", COLOR_ORANGE);
        return;
    }
    if (target_window()){
        log(targets.empty() ? "A skill asks for a target, and the command gives none." : "The window of a skill is still open.", COLOR_ORANGE);
        tap(m_places.target_window_cross().middle());
        wait(0.5);
    }
    if (transform){
        //  It is somebody else to look at now, with the same skills.
        wait(1);
    }
}

void QuestBot::use_ready_skills(){
    for (int which = 0; which < 9; which++){
        const Fighter& fighter = m_fighters[(size_t)which / 3];
        if (!fighter.there || fighter.ready[(size_t)which % 3].empty()){
            continue;
        }
        wait(0.25);
        look();
        if (!battle_screen() || !m_sight.has(fighter.ready[(size_t)which % 3], m_places.skill_icon(which), SKILL_READY)){
            continue;
        }
        tap(m_places.skill(which));
        answer_skill_question();
        wait(0.5);
        look();
        if (target_window()){
            tap(m_places.target(place_of(m_settings.skill_target)));
        }
        tap(m_places.beside(), 100);
        wait_for_battle(15);
        if (target_window()){
            tap(m_places.target_window_cross().middle());
            wait(0.5);
        }
    }
}

void QuestBot::order_change(const Action& action){
    tap(m_places.master_skills(master()));
    wait(1.5);
    tap(m_places.master_skill(2, master()));
    answer_skill_question();
    wait(0.3);
    tap(m_places.order_change_field(action.which));
    tap(m_places.order_change_bench(action.other));
    wait(0.3);
    tap(m_places.order_change_ok());
    wait(0.3);
    tap(m_places.beside(), 100);
    wait_for_battle(15);
    wait(1);
    look();
    see_servants();
}


bool QuestBot::party_screen() const{
    return see(Pic::SELECTED_PARTY, m_places.party_mark(), SELECTED_PARTY);
}
bool QuestBot::card_screen() const{
    int known = 0;
    for (int which = 0; which < 5; which++){
        const Area type = m_places.card_type(which);
        known += see(Pic::BUSTER, type) || see(Pic::ARTS, type) || see(Pic::QUICK, type) ? 1 : 0;
    }
    return known >= 3;
}

std::array<Card, 5> QuestBot::cards() const{
    std::array<Card, 5> ret;
    for (int which = 0; which < 5; which++){
        Card& card = ret[(size_t)which];
        const Area stun = m_places.card_stun(which);
        for (Pic pic : {Pic::STUN, Pic::IMMOBILIZED, Pic::STUN_BUSTER, Pic::STUN_ARTS, Pic::STUN_QUICK}){
            card.stunned = card.stunned || see(pic, stun);
        }
        if (card.stunned){
            continue;
        }
        const Area type = m_places.card_type(which);
        card.type =
            see(Pic::BUSTER, type) ? CardType::BUSTER :
            see(Pic::ARTS, type) ? CardType::ARTS :
            see(Pic::QUICK, type) ? CardType::QUICK :
            CardType::UNKNOWN;
        if (card.type != CardType::UNKNOWN){
            const Area affinity = m_places.card_affinity(which);
            card.affinity =
                see(Pic::WEAK, affinity) ? Affinity::WEAK :
                see(Pic::RESIST, affinity) ? Affinity::RESIST :
                Affinity::NORMAL;
        }
    }
    return ret;
}

void QuestBot::attack(const std::vector<int>& phantasms, int cards_first){
    //  Until the cards are chosen it is this turn, whatever happens in between.
    m_same_turn = true;
    tap(m_places.attack());
    if (!wait_gone(Pic::BATTLE, m_places.battle_mark(), 5)){
        return;
    }
    wait(2);
    std::array<Card, 5> hand;
    std::string text;
    for (int tries = 0; tries < 3; tries++){
        look();
        hand = cards();
        text.clear();
        int unknown = 0;
        for (const Card& card : hand){
            text += card.affinity == Affinity::WEAK ? " W" : card.affinity == Affinity::RESIST ? " R" : " ";
            text += card.stunned ? "stunned" : card.type == CardType::BUSTER ? "B" : card.type == CardType::ARTS ? "A" : card.type == CardType::QUICK ? "Q" : "?";
            unknown += !card.stunned && card.type == CardType::UNKNOWN ? 1 : 0;
        }
        if (unknown == 0){
            break;
        }
        wait(0.7);
    }
    const std::vector<int> order = m_settings.priority.order(hand, (size_t)m_wave, (size_t)m_turn);

    std::string phantasm_text;
    for (int phantasm : phantasms){
        phantasm_text += " " + std::to_string(phantasm + 1);
    }
    log(
        "Wave " + std::to_string(m_wave + 1) + ", turn " + std::to_string(m_turn + 1) + ": cards" + text +
        (phantasms.empty() ? std::string() : ", Noble Phantasms" + phantasm_text) + "."
    );

    for (int c = 0; c < cards_first; c++){
        tap(m_places.card(order[(size_t)c]));
    }
    for (int phantasm : phantasms){
        tap(m_places.phantasm(phantasm));
        tap(m_places.beside_cards());
    }
    for (int c = cards_first; c < 3; c++){
        tap(m_places.card(order[(size_t)c]));
    }
    m_same_turn = false;
    m_cards_at = m_host.now();
    wait(0.5);
}


//  ---- Friend Points

SummonBot::SummonBot(PhoneGame::Host& host, const Pictures& pictures, int most, Counter counter)
    : Player(host, pictures, std::move(counter))
    , m_most(most)
{}

Ending SummonBot::run(){
    try{
        m_known_at = m_step_at = m_host.now();
        for (;;){
            look();
            fit();
            if (page()){
                m_known_at = m_host.now();
            }else if (!m_begun){
                if (m_host.now() - m_known_at >= 10){
                    end(false, "This is not the page of the Friend Point summon. Open it on the phone (it has the green mark of the "
                        "Friend Points at its buttons), and start again.");
                }
            }else if (m_host.now() - m_known_at >= 120){
                m_host.keep_picture(m_sight.picture(), "FateGrandOrder-summon");
                end(false, "The button for the next summon did not come for two minutes. Look at the phone.");
            }
            wait(0.5);
        }
    }catch (const End& stop){
        Ending ending = stop.ending;
        ending.why += " (" + times(m_count, "summon", "summons") + ")";
        return ending;
    }
}

bool SummonBot::friend_points() const{
    //  Both are as dark as the rest of the page while a window is over it.
    const double points = m_sight.brightness(m_places.summon_points()).first;
    const double quartz = m_sight.brightness(m_places.summon_quartz()).first;
    return points >= 20 && points >= 1.4 * quartz;
}

bool SummonBot::page(){
    if (retry()){
        m_step_at = m_host.now();
        m_tries = 0;
        return true;
    }
    if (see(Pic::INVENTORY_FULL, m_places.inventory_full())){
        end(true, "The inventory is full: sell, burn or use something first.");
    }
    //  The page of the Friend Points has their mark at the buttons. After it, "summon again" is about Friend
    //  Points too; without it, that button could be the one of a summon with Saint Quartz.
    const bool ten = see(Pic::FRIEND_SUMMON, m_places.summon_ten());
    const bool free_one = see(Pic::FRIEND_SUMMON, m_places.summon_free());
    const bool again = m_begun && summon_again(m_sight, m_places, m_pictures) >= ALIKE;
    const bool menu = see(Pic::MENU, m_places.menu());
    if (!ten && !free_one && !again && !(m_asked && menu)){
        if (m_asked && !menu){
            //  The summon itself: on with it.
            m_gone = true;
            m_step_at = m_host.now();
            m_tries = 0;
            for (int c = 0; c < 5; c++){
                tap(m_places.summon_skip(), 100);
            }
        }
        return false;
    }

    //  And nothing is ever touched here while the Friend Points are not what is lit at the top.
    if (!friend_points()){
        if (++m_other_points >= 5){
            m_host.keep_picture(m_sight.picture(), "FateGrandOrder-summon");
            end(false, "This page is not lit as the one of the Friend Points, and a summon could cost Saint Quartz. Look at the phone.");
        }
        return m_begun;
    }
    m_other_points = 0;

    //  Nothing comes through any more.
    if (m_begun && m_tries >= 5 && m_host.now() - m_step_at >= 45){
        if (m_count > 0){
            end(true, "The game does not summon any more: the Friend Points are probably used up.");
        }
        m_host.keep_picture(m_sight.picture(), "FateGrandOrder-summon");
        end(false, "The summon does not begin. Are there Friend Points left? Look at the phone.");
    }

    if (m_sight.brightness(m_places.summon_points()).first < 100){
        //  The window that asks if it is right.
        if (m_asked){
            m_tries++;
            tap(m_ok);
        }
        return true;
    }
    if (!ten && !free_one && !again){
        return true;        //  a window comes or goes
    }

    //  The page of the last result stays for a moment after OK, and what is behind its cards moves. So a summon counts
    //  only when the page was away since then.
    if (m_asked && again && (m_from_first || m_gone)){
        m_asked = false;
        m_step_at = m_host.now();
        m_tries = 0;
        m_count++;
        count(Event::SUMMON);
    }
    if (m_asked && m_host.now() - m_asked_at < 4){
        return true;        //  the window did not come yet, or the summon did not begin
    }
    if (m_most > 0 && m_count >= m_most){
        end(true, "All summons are done.");
    }
    if (ten){
        ask(m_places.summon_ten_button(), m_places.summon_ok(), true);
    }else if (free_one){
        ask(m_places.summon_free_button(), m_places.summon_free_ok(), true);
    }else{
        ask(m_places.summon_again_button(), m_places.summon_ok(), false);
    }
    return true;
}

void SummonBot::ask(Place button, Place ok, bool first_page){
    if (!m_begun){
        m_begun = true;
        m_step_at = m_host.now();
    }
    m_asked = true;
    m_asked_at = m_host.now();
    m_ok = ok;
    m_from_first = first_page;
    m_gone = false;
    m_tries++;
    tap(button);
}


//  ---- The lottery

LotteryBot::LotteryBot(PhoneGame::Host& host, const Pictures& pictures)
    : Player(host, pictures, nullptr)
{}

Ending LotteryBot::run(){
    try{
        m_started_at = m_lying_at = m_host.now();
        for (;;){
            look();
            fit();
            round();
        }
    }catch (const End& stop){
        return stop.ending;
    }
}

void LotteryBot::round(){
    //  While a box is emptied there is nothing to know the lottery by, and that can take many minutes. Its marks are
    //  there between two boxes, and it is not always looked at that moment.
    constexpr double FIRST_BOX = 1800;
    const double time = m_host.now();
    m_lying_at = upright() ? m_lying_at : time;
    if (time - m_lying_at >= 30 || (!m_seen && time - m_started_at >= FIRST_BOX)){
        m_host.keep_picture(m_sight.picture(), "FateGrandOrder-lottery");
        end(false, "This is not the lottery of an event. Open it on the phone, and start again.");
    }
    if (upright()){
        wait(1);
        return;
    }
    if (retry()){
        return;
    }
    if (see(Pic::PRESENTS_FULL, m_places.presents_full(), presents_full(m_pictures))){
        end(true, "The Present Box is full: take presents out of it first.");
    }
    if (see(Pic::LOTTERY_DONE, m_places.lottery_done(), LOTTERY_DONE)){
        m_seen = true;
        bool gone = false;
        for (int tries = 0; tries < 2 && !gone; tries++){
            for (int c = 0; c < 10; c++){
                tap(m_places.lottery_spin(), 100);
            }
            gone = wait_gone(Pic::LOTTERY_DONE, m_places.lottery_done(), 5, LOTTERY_DONE);
        }
        if (!gone){
            end(true, "The box cannot be spun any more: the items for it are used up.");
        }
        return;
    }
    if (see(Pic::LOTTERY_CHANGE, m_places.lottery_change())){
        m_seen = true;
        tap(m_places.lottery_change().middle());
        return;
    }
    const Area all{0, 0, m_sight.layout().width(), m_sight.layout().height()};
    m_same = !m_before.empty() && m_sight.has(m_before, all, 0.995) ? m_same + 1 : 0;
    if (m_same >= 20){
        m_host.keep_picture(m_sight.picture(), "FateGrandOrder-lottery");
        end(false, "Nothing moves on the screen. Open the lottery of the event on the phone, and start again.");
    }
    m_before = m_sight.cut(all);
    for (int c = 0; c < 10; c++){
        tap(m_places.lottery_spin(), 100);
    }
}


//  ---- What is on the screen

std::vector<std::string> describe(const QImage& picture, const Pictures& pictures, const Reader& read){
    const View view = best_view(picture, pictures);
    const Sight& sight = view.sight;
    const Places& places = view.places;
    const Layout& layout = sight.layout();

    std::vector<std::string> lines;
    const QRect game = layout.game();
    lines.push_back(
        "The picture is " + std::to_string(picture.width()) + " x " + std::to_string(picture.height()) + ", the game in it " +
        std::to_string(game.width()) + " x " + std::to_string(game.height()) + " at (" + std::to_string(game.x()) + ", " +
        std::to_string(game.y()) + ")" + (layout.wide() ? ", with the buttons of a wide phone." : ", with the buttons of 16:9.")
    );
    const std::optional<std::pair<int, int>> black = black_strips(picture);
    if (black && (black->first > 0 || black->second > 0)){
        lines.push_back(
            "Black at the sides: " + std::to_string(black->first) + " pixels at the left and " + std::to_string(black->second) +
            " at the right" + (view.strips == *black ? ", and the game is in between." : ".")
        );
    }

    bool any = false;
    std::string closest;
    double most = 0;
    for (const Mark& mark : screen_marks(places, pictures)){
        const double alike = how_alike(mark, sight, places, pictures);
        const std::string score = std::to_string((int)std::lround(alike * 100)) + "%";
        if (alike >= mark.alike){
            any = true;
            lines.push_back(std::string("Seen: ") + mark.screen + " (" + score + ").");
        }else if (alike > most){
            most = alike;
            closest = std::string(mark.screen) + " (" + score + ")";
        }
    }

    if (sight.has(pictures.get(Pic::BATTLE), places.battle_mark())){
        int servants = 0;
        for (int slot = 0; slot < 3; slot++){
            servants += sight.has(pictures.get(Pic::SERVANT), places.servant_mark(slot), SERVANT_MARK) ? 1 : 0;
        }
        lines.push_back("Servants on the field: " + std::to_string(servants) + ".");
        std::string parts;
        for (int slot = 0; slot < 3; slot++){
            const std::optional<double> has = health(sight, places, pictures, slot);
            parts += (slot == 0 ? "" : ", ") + (has ? percent(*has) : std::string("not seen"));
        }
        lines.push_back("Their HP, about: " + parts + ".");
    }
    if (sight.has(pictures.get(Pic::SUPPORT_SCREEN), places.support_mark(), SUPPORT_SCREEN)){
        int number = 0;
        for (const Seen& button : sight.find_all(pictures.get(Pic::SUPPORT_SETUP), places.support_setup(), SUPPORT_SETUP)){
            const int y = button.area.y;
            const Area one = places.support(y);
            if (one.y + one.height > layout.height()){
                continue;
            }
            const Skills shown = skills_shown(sight, places, y);
            const bool append = shown == Skills::APPEND;
            std::string text = "Support " + std::to_string(++number) + ": ";
            if (shown == Skills::UNKNOWN){
                text += "its skills are not seen";
            }else{
                std::string tens;
                for (int skill = 0; skill < (append ? 5 : 3); skill++){
                    if (level_ten(sight, places, pictures, y, skill, append)){
                        tens += (tens.empty() ? "" : ", ") + std::to_string(skill + 1);
                    }
                }
                text += std::string(append ? "append " : "") + "skills at level 10: " + (tens.empty() ? "none" : tens);
            }
            if (read){
                const std::optional<int> level = level_of_phantasm(sight, places, y, read);
                text += ", Noble Phantasm: " + (level ? "level " + std::to_string(*level) : std::string("its level is not read"));
            }
            lines.push_back(text + ".");
        }
    }
    std::string cards;
    int known = 0;
    for (int which = 0; which < 5; which++){
        const Area area = places.card_type(which);
        const char* name =
            sight.has(pictures.get(Pic::BUSTER), area) ? " Buster" :
            sight.has(pictures.get(Pic::ARTS), area) ? " Arts" :
            sight.has(pictures.get(Pic::QUICK), area) ? " Quick" :
            " ?";
        known += name[1] != '?' ? 1 : 0;
        cards += name;
    }
    if (known >= 3){
        any = true;
        lines.push_back("Seen: the command cards:" + cards + ".");
    }
    if (!any){
        lines.push_back("No screen that the program knows. The closest: " + (closest.empty() ? std::string("nothing") : closest) + ".");
    }
    return lines;
}

std::vector<SupportPictures> support_pictures(const QImage& picture, const Pictures& pictures){
    const View view = best_view(picture, pictures);
    const Sight& sight = view.sight;
    const Places& places = view.places;
    std::vector<SupportPictures> ret;
    if (!sight.has(pictures.get(Pic::SUPPORT_SCREEN), places.support_mark(), SUPPORT_SCREEN)){
        return ret;
    }
    const auto image = [&](const Area& area) -> QImage{
        const cv::Mat part = sight.cut(area);
        if (part.cols * 2 < area.width || part.rows * 2 < area.height){
            return QImage();
        }
        return QImage(part.data, part.cols, part.rows, (qsizetype)part.step, QImage::Format_Grayscale8).copy();
    };
    for (const Seen& button : sight.find_all(pictures.get(Pic::SUPPORT_SETUP), places.support_setup(), SUPPORT_SETUP)){
        const int y = button.area.y;
        SupportPictures one{image(places.support_servant_picture(button.area)), {}};
        if (sight.has(pictures.get(Pic::GRAND_CE), places.support_grand_mark(y))){
            one.essences = {image(places.support_grand_essence_picture(y, 0)), image(places.support_grand_essence_picture(y, 1))};
        }else{
            one.essences = {image(places.support_essence_picture(button.area))};
        }
        const bool whole = std::none_of(one.essences.begin(), one.essences.end(), [](const QImage& essence){ return essence.isNull(); });
        if (whole && !one.servant.isNull()){
            ret.push_back(std::move(one));
        }
    }
    return ret;
}


}
}
}

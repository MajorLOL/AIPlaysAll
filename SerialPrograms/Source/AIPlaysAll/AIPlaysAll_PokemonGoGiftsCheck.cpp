/*  AIPlaysAll Pokemon GO Gifts Check (the gifts of the friends, played on the stories of the Python code)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The file of Mobile/tools/make_gifts_golden.py holds little stories of what gamebot.py does with the gifts of the friends: the rows of the friend list
 *  with the pink bow and the grey arrow, the readers of the gift screens (the green pill button, ADD STICKER, the pink bow of the present, the strip that
 *  says FRIENDS), the memory of the day, a visit to one friend and the whole round.  Some of them are played on a pretend phone that changes its screen
 *  with every touch (see Mobile/tools/make_gifts_golden.py).  What the code was GIVEN: the screenshots, the lines and the strips of the text reader and
 *  the file of the memory of the day.  What it DID: the taps, presses, swipes and BACK, the waits, the log lines, the pictures that are kept, what it
 *  wrote to the file of the memory, and at the end of every call what it returned (or raised) and what it remembers.  The first event that differs
 *  ends that story.
 *
 *  What only the C++ bot does is checked after them: the clean-up of the bag between two rounds, the place where the next round starts, the rounds
 *  that come again in the daily run because they did not come off, and a round on a pretend friend list that shows a gift that is not there, or that
 *  closes (on a pretend game, AIPlaysAll_PokemonGoPretend.h).
 *
 */

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include "AIPlaysAll_PokemonGoGifts.h"
#include "AIPlaysAll_PokemonGoPretend.h"
#include "AIPlaysAll_PokemonGoStory.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Gifts{

namespace{

using Story::Abort;
using Story::describe;


class Replay : public Story::Host, public Gifts::Host{
public:
    Replay(const QJsonObject& test_case, double start, std::vector<Story::Scene>& cache)
        : Story::Host(test_case, start, cache)
    {
    }

    //  ---- Loop::Host (the check for the map is the real one: the pictures decide)
    bool on_map(const cv::Mat& img) override{ return Loop::map_visible(img); }

    //  ---- Flow::Host
    void swipe(int x1, int y1, int x2, int y2, int ms) override{
        const QString doing = QString("a swipe (%1, %2) to (%3, %4) in %5 ms").arg(x1).arg(y1).arg(x2).arg(y2).arg(ms);
        const QJsonArray event = out("swipe", doing);
        if (event.at(2).toInt() != x1 || event.at(3).toInt() != y1 || event.at(4).toInt() != x2 || event.at(5).toInt() != y2 || event.at(6).toInt() != ms){
            fail("the swipe differs: the Python code did " + describe(event) + ", the port: " + doing);
        }
    }

    //  ---- Gifts::Host
    void tap_press(int x, int y, int ms) override{
        const QString doing = QString("a touch at (%1, %2) for %3 ms").arg(x).arg(y).arg(ms);
        const QJsonArray event = out("press", doing);
        if (event.at(2).toInt() != x || event.at(3).toInt() != y || event.at(4).toInt() != ms){
            fail("the touch differs: the Python code did " + describe(event) + ", the port: " + doing);
        }
    }
    QString package() override{
        const QString package = m_spec.value("package").toString();
        return package.isEmpty() ? QString("com.nianticlabs.pokemongo") : package;
    }
    QString today() override{ return "2026-11-22"; }                //  (what the fake clock of the stories says of the day)
    std::optional<QByteArray> gift_state_read(const QString& file) override{
        const QString doing = "reading the file " + file;
        const QJsonArray event = input("gift_read", doing);
        if (event.at(2).toString() != file){
            fail("the file differs: the Python code read " + describe(event) + ", the port: " + file);
        }
        if (event.at(3).isNull()){
            return std::nullopt;
        }
        return event.at(3).toString().toUtf8();
    }
    void gift_state_write(const QString& file, const QByteArray& json) override{
        const QString doing = "writing the file " + file + ": " + QString::fromUtf8(json);
        const QJsonArray event = out("gift_write", doing);
        if (event.at(2).toString() != file){
            fail("the file differs: the Python code wrote " + describe(event) + ", the port: " + doing);
        }
        const QJsonValue got = QJsonDocument::fromJson(json).object();
        if (!Story::same(event.at(3), got)){
            fail("what was written differs: the Python code wrote " + describe(event.at(3)) + ", the port: " + describe(got));
        }
    }

    //  Does the story have a line in the log with these words?
    bool logged(const QString& words) const{
        for (const QJsonValue& event : m_events){
            if (event.toArray().at(0).toString() == "log" && event.toArray().at(2).toString().contains(words)){
                return true;
            }
        }
        return false;
    }
};


//  ---- what the stories hold

Nav::Lines lines_of(const QJsonArray& list){
    Nav::Lines lines;
    for (const QJsonValue& v : list){
        const QJsonArray a = v.toArray();
        Nav::Line one;
        one.text = a.at(0).toString();
        one.x = a.at(1).toInt();
        one.y = a.at(2).toInt();
        for (const QJsonValue& w : a.at(3).toArray()){
            const QJsonArray word = w.toArray();
            one.words.push_back(Nav::Word{word.at(0).toString(), word.at(1).toInt(), word.at(2).toInt()});
        }
        lines.push_back(one);
    }
    return lines;
}

State state_of(const QJsonObject& o){
    State state;
    state.day = o.value("day").toString();
    for (const QJsonValue& v : o.value("sent").toArray()){
        state.sent << v.toString();
    }
    for (const QJsonValue& v : o.value("opened").toArray()){
        state.opened << v.toString();
    }
    state.open_blocked = o.value("open_blocked").toBool();
    state.send_blocked = o.value("send_blocked").toBool();
    state.scrolled = o.value("scrolled").toInt();
    for (const QJsonValue& v : o.value("failed").toArray()){
        state.failed << v.toString();
    }
    return state;
}

QJsonValue button_json(const std::optional<Button>& b){
    if (!b.has_value()){
        return QJsonValue(QJsonValue::Null);
    }
    if (!b->area.has_value()){
        return QJsonArray{b->x, b->y};
    }
    return QJsonArray{b->x, b->y, *b->area};
}

//  One call of a story; returns what it returned, as the stories hold it.
QJsonValue run_call(Replay& host, State& state, const QJsonObject& call){
    const QString fn = call.value("fn").toString();
    const auto picture = [&]{ return host.picture(call.value("img").toInt()); };
    const auto lines = [&]{ return lines_of(call.value("lines").toArray()); };
    const QJsonValue null = QJsonValue(QJsonValue::Null);
    if (fn == "parse_friends"){
        QJsonArray out;
        cv::Mat img;
        if (call.contains("img")){
            img = picture();
        }
        for (const Friend& f : parse_friends(lines(), call.contains("img") ? &img : nullptr)){
            out.append(QJsonObject{{"name", f.name}, {"x", f.x}, {"y", f.y}, {"gift", f.gift}, {"arrow", f.arrow}});
        }
        return out;
    }
    if (fn == "sent_arrow"){
        return sent_arrow(picture(), call.value("y").toInt());
    }
    if (fn == "gift_icon"){
        return gift_icon(picture(), call.value("y0").toInt(), call.value("y1").toInt());
    }
    if (fn == "find_pill_button"){
        const cv::Mat img = picture();
        const std::optional<Start::Found> found = call.contains("y_min") ? Start::find_pill_button(img, call.value("y_min").toInt()) : Start::find_pill_button(img);
        if (!found.has_value()){
            return null;
        }
        return QJsonArray{found->x, found->y, found->area};
    }
    if (fn == "send_button"){
        return button_json(send_button(host, picture()));
    }
    if (fn == "has_sticker_button"){
        return has_sticker_button(host, picture());
    }
    if (fn == "is_gift_screen"){
        return is_gift_screen(picture());
    }
    if (fn == "is_friend_list"){
        return is_friend_list(host, picture());
    }
    if (fn == "any_text"){
        QStringList needles;
        for (const QJsonValue& v : call.value("needles").toArray()){
            needles << v.toString();
        }
        return any_text(lines(), needles);
    }
    if (fn == "load_gift_state"){
        return state_json(load_gift_state(host));
    }
    if (fn == "save_gift_state"){
        save_gift_state(host, state);
        return null;
    }
    if (fn == "back_to_list"){
        return back_to_list(host);
    }
    if (fn == "visit_friend"){
        const QJsonObject o = call.value("f").toObject();
        Friend f;
        f.name = o.value("name").toString();
        f.x = o.value("x").toInt();
        f.y = o.value("y").toInt();
        f.gift = o.value("gift").toBool();
        f.arrow = o.value("arrow").toBool();
        const bool as_listed = visit_friend(host, f, call.value("want_open").toBool(), call.value("want_send").toBool(), state);
        if (as_listed == host.logged("the list showed a gift")){
            host.fail(as_listed ? "there was no gift, and the visit does not say so" : "the visit says that there was no gift");
        }
        return null;
    }
    if (fn == "gifts_round"){
        //  (What it returns is new here: the lines of the Python code say how the round went.  Not when there was no friend on the list: then the
        //  round of the Python code was done.)
        const Round round = gifts_round(host);
        const QJsonValue friends = host.spec().value("sim").toObject().value("friends");
        const bool nobody = friends.isArray() && friends.toArray().isEmpty();
        if (round.failed != (nobody || host.logged("friend list not found") || host.logged("lost the friend list"))){
            host.fail(round.failed ? "the round came off, but it says that it did not" : "the round did not come off, and it does not say so");
        }
        if (round.bag_full != host.logged("the bag is full")){
            host.fail(round.bag_full ? "the bag was not full, but the round says so" : "the bag was full, and the round does not say so");
        }
        return null;
    }
    host.fail("the story has a call that the check does not know: " + fn);
}

//  Plays one story; says what went another way (nothing: it did the same as the Python code).
QString play(const QJsonObject& test_case, double start, std::vector<Story::Scene>& cache){
    Replay host(test_case, start, cache);
    try{
        for (const QJsonValue& v : host.spec().value("calls").toArray()){
            const QJsonObject call = v.toObject();
            host.begin(call);
            const bool has_state = call.contains("st");
            State state = has_state ? state_of(call.value("st").toObject()) : State();
            QJsonValue result;
            QString what;
            bool threw = false;
            try{
                result = run_call(host, state, call);
            }catch (const Abort&){
                throw;
            }catch (const std::exception& e){
                threw = true;
                what = QString::fromUtf8(e.what());
            }
            if (threw){
                host.raised(what);
            }else{
                host.result(result);
            }
            host.state(QJsonObject{{"st", has_state ? QJsonValue(state_json(state)) : QJsonValue(QJsonValue::Null)}});
        }
        host.finish_story();
    }catch (const Abort&){
    }
    return host.failed ? host.message : QString();
}

//  rounds(): R for every round that ends where the bag gets full, G for one that goes on then, C for every clean-up, and '-' at the end when it says that
//  it did not come off.  `went`: how each round goes; `gone`: how many items each clean-up throws away; `cleaning`: 'Clean up a full bag' is on.
QString played_rounds(const std::vector<Round>& went, const std::vector<int>& gone, bool cleaning = true){
    QString played;
    size_t round = 0;
    size_t cleaned = 0;
    const bool done = rounds(
        [&](bool stop_when_full){ played += stop_when_full ? 'R' : 'G'; return round < went.size() ? went[round++] : Round(); },
        [&]{ played += 'C'; return cleaned < gone.size() ? gone[cleaned++] : 0; },
        cleaning
    );
    return done ? played : played + '-';
}

//  A map with nothing on it, for the step that decides when a round of the gifts comes.  `went`: how each round goes (D: it did its work, F: it did not
//  come off, L: that took 12 minutes, E: an error in it), the last one for all that follow.
class Timetable : public Pretend::Game, public Brain::Detector{
public:
    Timetable(const QString& went, bool daily) : m_went(went), m_daily(daily){}

    //  Plays the map for so many minutes, one step a minute: the minutes at which a round started.
    QString play(int minutes){
        const double start = 100000;
        t = start;
        Brain::Eyes eyes(*this);
        Map::State state;
        state.bag_start = t;                            //  (the bag was looked at)
        state.gift_last = m_daily ? 0.0 : t - 3601;
        QStringList moments;
        for (int minute = 0; minute < minutes; minute++){
            t = std::max(t, start + 60.0 * minute);
            const double now = t;
            const qsizetype before = m_rounds;
            try{
                Map::do_map(*this, state, eyes, screenshot());
            }catch (const std::runtime_error&){         //  (the loop of the bot goes on with the next step)
            }
            if (m_rounds > before){
                moments << QString::number((int)((now - start) / 60));
            }
        }
        return moments.join(" ");
    }

    cv::Mat picture() override{ return map_picture(); }
    Nav::Lines lines() override{ return Nav::Lines(); }
    void touch(int, int) override{}
    void drag(int, int, int, int) override{}
    void go_back() override{}
    bool wanted(const QString& key) override{ return key == "daily_cycle" ? m_daily : Pretend::Game::wanted(key); }
    std::vector<Brain::Detection> map(const cv::Mat&, const cv::Rect&, double, int) override{ return {}; }
    bool gifts_round() override{
        const QChar how = m_went.at(std::min(m_rounds, m_went.size() - 1));
        m_rounds++;
        t += how == 'L' ? 720 : 20;
        if (how == 'E'){
            throw std::runtime_error("the screenshot of the phone failed");
        }
        return how == 'D';
    }

private:
    const QString m_went;
    const bool m_daily;
    qsizetype m_rounds = 0;
};

//  A line of a pretend screen; all of its words are at x (in the middle).
Nav::Line line(const QString& text, int y, int x = 884){
    Nav::Line out;
    out.text = text;
    out.x = x;
    out.y = y;
    for (const QString& word : text.split(' ')){
        Nav::Word w;
        w.text = word;
        w.x = x;
        w.y = y;
        out.words.push_back(w);
    }
    return out;
}

//  A pretend game with a friend list: what the two below have in common.
class FriendGame : public Pretend::Game, public Gifts::Host{
public:
    //  The strip at the top of the screen (is_friend_list()); there is nothing in the other strips.
    QString ocr_line(const cv::Mat& img, int) override{
        QStringList out;
        if (!map && img.rows == 420){
            for (const Nav::Line& one : lines()){
                if (one.y < 420){
                    out << one.text;
                }
            }
        }
        return out.join(" ");
    }
    void drag(int, int, int, int) override{}
    void tap_press(int, int, int) override{}
    QString package() override{ return "game"; }
    QString today() override{ return "2026-12-24"; }
    std::optional<QByteArray> gift_state_read(const QString&) override{ return std::nullopt; }
    void gift_state_write(const QString&, const QByteArray&) override{}
};

//  A friend list with one friend on it, who got a gift today already (or with nobody), and a phone that answers no more, or a person who presses Stop,
//  when the round is on its way back to the map.
class FriendList : public FriendGame{
public:
    enum class After{ MAP, NO_ANSWER, STOP };

    FriendList(bool nobody, After after) : m_nobody(nobody), m_after(after){}

    //  How the round went.
    QString play(){
        try{
            const Round round = Gifts::gifts_round(*this);
            return round.failed ? "did not come off" : "came off";
        }catch (const Flow::Interrupted&){
            return "stopped";
        }catch (const std::exception& e){
            return QString("error ") + e.what();
        }
    }

    cv::Mat screenshot() override{
        if (over() && m_after == After::STOP){
            throw Flow::Interrupted();
        }
        if (over() && m_after == After::NO_ANSWER){
            throw std::runtime_error("the screenshot of the phone failed");
        }
        return Pretend::Game::screenshot();
    }
    cv::Mat picture() override{ return cv::Mat(Loop::REF_H, Loop::REF_W, CV_8UC3, cv::Scalar(90, 90, 90)); }
    Nav::Lines lines() override{
        Nav::Lines out{line("SOCIAL FRIENDS PARTY", 230)};
        if (!m_nobody){
            out.push_back(line("ANNA", 800));
            out.push_back(line("ANNA CAUGHT PIKACHU!", 870));
        }
        return out;
    }
    void touch(int, int) override{}
    void go_back() override{ map = over(); }
    std::optional<QByteArray> gift_state_read(const QString&) override{ return QByteArray(R"({"day": "2026-12-24", "sent": ["ANNA"]})"); }

private:
    bool over() const{ return !told.filter("gifts: done").isEmpty(); }

    const bool m_nobody;
    const After m_after;
};

//  The friend list with ANNA and BERT on it, and the screens behind it.  The list shows a gift from both of them, and ANNA got one from you already (the
//  arrow).  BACK closes a gift, then the profile, then the list; on the map it asks 'Do you want to exit Pokémon GO?'.  A swipe goes one friend further
//  down the list, when there are more.  The memory of the day stays from one round to the next.
class GiftList : public FriendGame{
public:
    enum class Gift{ THERE, SLOW, NONE };
    //  What is on the screen after OPEN: the profile, scrolled to SEND GIFT; as it opens, without the name and the level of the friend (only the LEVEL of
    //  FRIENDSHIP LEVEL is read); the same, and nothing can be read on it yet; or what was in the gift, until the screen is touched.
    enum class Then{ PROFILE, NO_NAME, LATE, OVERVIEW };

    //  `anna`: is her gift there?  (Slow: her profile is there first, and the gift a moment later.)  `closes`: so many times the list is closed after a
    //  visit, and the map is on the screen.  `below`: the friends further down, who have a gift as well (no name: it cannot be read).
    GiftList(Gift anna, int closes, const QStringList& below = {}) : m_anna(anna), m_closes(closes), m_below(below){ map = true; }

    int start = 0;                                      //  the first round starts so many scrolls down the list
    QStringList closers;                                //  a tap on one of these friends closes the list, every time
    bool dead_swipes = false;                           //  the first swipe after every visit does nothing
    int last_swipe = 0;                                 //  the list closes at this swipe (0: at none)
    qsizetype room = 1000;                              //  so many gifts fit in the bag
    Then then = Then::PROFILE;
    bool sends = false;                                 //  gifts are sent too: the icon on every profile is grey
    QString pink;                                       //  the profile of this friend is as pink as a gift ...
    bool unreadable = false;                            //  ... and nothing can be read on it
    QStringList no_gift;                                //  these friends have no gift
    QStringList stuck;                                  //  the gifts of these friends do not open
    bool nameless = false;                              //  at the bottom of every screen is a friend whose name cannot be read, and who has a gift
    QString day = "2026-12-24";
    QStringList visits;                                 //  the friends that were tapped on the list
    int middle = 0;                                     //  taps in the middle of the screen
    int friendships = 0;                                //  ... that opened the page of the friendship level

    //  The rounds of one time that the gifts come (rounds()): the swipes of each of them down the list, whose gifts were opened, and C for every time that
    //  the bag was cleaned up.  Each of these makes room for `more` gifts.
    QString play_rounds(int more, bool cleaning){
        QStringList out;
        rounds([&](bool stop_when_full){
            m_swipes = 0;
            const qsizetype before = m_opened.size();
            const Round round = Gifts::gifts_round(*this, stop_when_full);
            out << QString("%1%2: %3").arg(m_swipes).arg(round.failed ? " lost" : "").arg(m_opened.mid(before).join(" ")).trimmed();
            return round;
        }, [&]{
            out << "C";
            room += more;
            return more;
        }, cleaning);
        return out.join(", ");
    }
    //  So many rounds after each other: how each of them went and where the next one starts, and whose gifts were opened.
    QString play(int rounds){
        QStringList out;
        for (int c = 0; c < rounds; c++){
            const Round round = Gifts::gifts_round(*this);
            out << QString("%1 -> %2").arg(round.failed ? "did not come off" : "came off").arg(load_gift_state(*this).scrolled);
        }
        return out.join(", ") + ", opened: " + m_opened.join(" ");
    }
    //  How the round went, whose gifts were opened, and the screen that it ended on.
    QString play(){
        const Round round = Gifts::gifts_round(*this);
        return QString("%1, opened: %2, swipes: %3, %4").arg(round.failed ? "did not come off" : "came off", m_opened.join(" "), QString::number(m_swipes),
            m_screen == Screen::MAP ? "at the map" : m_screen == Screen::EXIT ? "at the question to exit" : "somewhere in the list");
    }

    cv::Mat screenshot() override{
        if (m_screen == Screen::PROFILE && m_gift_at > 0 && t >= m_gift_at){
            show(Screen::GIFT);
        }
        return Pretend::Game::screenshot();
    }
    cv::Mat picture() override{
        cv::Mat img(Loop::REF_H, Loop::REF_W, CV_8UC3, cv::Scalar(90, 90, 90));
        if (m_screen == Screen::GIFT || (m_screen == Screen::PROFILE && m_friend == pink)){       //  the pink bow
            cv::rectangle(img, cv::Rect(600, 300, 500, 400), cv::Scalar(255, 0, 255), cv::FILLED);
        }
        if (m_screen == Screen::LIST && m_page == 0){   //  the grey arrow of ANNA
            cv::rectangle(img, cv::Rect(330, 900, 80, 90), cv::Scalar(140, 140, 140), cv::FILLED);
        }
        if (m_screen == Screen::LIST){                  //  the texts of a friend, at another place for every swipe
            cv::rectangle(img, cv::Rect(500, 500 + (int)m_page * 50, 600, 40), cv::Scalar(20, 20, 20), cv::FILLED);
        }
        return img;
    }
    Nav::Lines lines() override{
        switch (m_screen){
        case Screen::LIST:
        {
            Nav::Lines out{line("SOCIAL FRIENDS PARTY", 230)};
            const auto row = [&](const QString& name, int y){
                if (!name.isEmpty()){
                    out.push_back(line(name + " TODAY", y));
                    out.push_back(line(name + (m_opened.contains(name) || no_gift.contains(name) ? " CAUGHT PIKACHU!" : " SENT YOU A GIFT!"), y + 70));
                }
            };
            row(m_page > 0 ? here() : "ANNA", 800);
            row(m_page > 0 ? "" : "BERT", 1300);
            if (nameless){
                out.push_back(line("SENT YOU A GIFT!", 1950));
            }
            return out;
        }
        case Screen::PROFILE:
            if (unreadable && m_friend == pink){
                return {};
            }
            if (then == Then::PROFILE){
                return {line(m_friend, 300), line("SEND GIFT", 1500), line("LEVEL 40", 1900)};
            }
            return then == Then::LATE && t < m_open_at + 6.4 ? Nav::Lines() : Nav::Lines{line("HIP", 2046, 1038), line("LEVEL", 2046, 1193)};
        case Screen::OVERVIEW:
            return {line("YOU RECEIVED 3 POTIONS", 700)};
        case Screen::FRIENDSHIP:
            return {line(m_friend, 792), line("BONUS", 1628)};
        case Screen::EXIT:
            return {line("DO YOU WANT TO EXIT", 1000)};
        case Screen::FULL:
            return {line("YOUR BAG IS FULL!", 1000)};
        default:
            return {};
        }
    }
    void touch(int x, int y) override{
        if (m_screen == Screen::MAP && x == AVATAR.x && y == AVATAR.y){
            m_page = 0;
            show(Screen::LIST);
        }else if (m_screen == Screen::LIST && y > 700){
            m_friend = m_page > 0 ? here() : y < 1100 ? "ANNA" : "BERT";
            m_dead = dead_swipes;
            visits << m_friend;
            if (closers.contains(m_friend)){
                return show(Screen::MAP);
            }
            const Gift gift = m_opened.contains(m_friend) || no_gift.contains(m_friend) ? Gift::NONE : m_friend == "ANNA" ? m_anna : Gift::THERE;
            m_gift_at = gift == Gift::SLOW ? t + 5 : 0;
            show(gift == Gift::THERE ? Screen::GIFT : Screen::PROFILE);
        }else if (m_screen == Screen::GIFT && y == OPEN_BTN.y){
            if (m_opened.size() >= room){
                return show(Screen::FULL);
            }
            if (stuck.contains(m_friend)){
                return;
            }
            m_opened << m_friend;
            m_gift_at = 0;
            m_open_at = t;
            show(then == Then::OVERVIEW ? Screen::OVERVIEW : Screen::PROFILE);
        }else if (x == CENTER.x && y == CENTER.y){
            middle++;
            if (m_screen == Screen::OVERVIEW){
                show(Screen::PROFILE);
            }else if (m_screen == Screen::PROFILE){
                friendships++;
                show(Screen::FRIENDSHIP);
            }
        }
    }
    void drag(int, int, int, int) override{
        if (m_screen == Screen::LIST){
            m_swipes++;
            if (m_swipes == last_swipe){
                return show(Screen::MAP);
            }
            if (!m_dead){
                m_page = std::min(m_page + 1, m_below.size());
            }
            m_dead = false;
        }
    }
    void go_back() override{
        switch (m_screen){
        case Screen::FULL:
            return show(Screen::GIFT);
        case Screen::OVERVIEW:
        case Screen::FRIENDSHIP:
            return show(Screen::PROFILE);
        case Screen::GIFT:
            m_gift_at = 0;
            return show(Screen::PROFILE);
        case Screen::PROFILE:
            m_gift_at = 0;
            return show(m_closes-- > 0 ? Screen::MAP : Screen::LIST);
        case Screen::MAP:
            return show(Screen::EXIT);
        default:
            return show(Screen::MAP);
        }
    }
    bool wanted(const QString& key) override{ return key != "gifts_send" || sends; }
    QString today() override{ return day; }
    std::optional<QByteArray> gift_state_read(const QString&) override{
        return m_memory.isEmpty() ? QString(R"({"day": "%1", "scrolled": %2})").arg(today()).arg(start).toUtf8() : m_memory;
    }
    void gift_state_write(const QString&, const QByteArray& state) override{ m_memory = state; }

private:
    enum class Screen{ MAP, LIST, PROFILE, GIFT, FULL, OVERVIEW, FRIENDSHIP, EXIT };

    void show(Screen screen){
        m_screen = screen;
        map = screen == Screen::MAP;
    }

    QString here() const{ return m_below.at(m_page - 1); }

    const Gift m_anna;
    int m_closes;
    const QStringList m_below;
    qsizetype m_page = 0;                               //  how many swipes down the list it is
    int m_swipes = 0;
    Screen m_screen = Screen::MAP;
    QString m_friend;
    double m_gift_at = 0;                               //  the moment at which a slow gift opens
    double m_open_at = 0;                               //  the moment of the last OPEN
    QStringList m_opened;
    bool m_dead = false;                                //  the next swipe does nothing
    QByteArray m_memory;
};

}


int run_gifts_checks(const QString& golden, QStringList& report, bool stop_at_first){
    QFile file(golden);
    if (!file.open(QIODevice::ReadOnly)){
        report << "FAILED: the stories of the gifts are not there: " + golden;
        return 1;
    }
    const QJsonObject root = QJsonDocument::fromJson(qUncompress(file.readAll())).object();
    const QJsonArray cases = root.value("cases").toArray();
    const double start = root.value("start").toDouble(1000.0);
    int failed = 0;
    std::vector<Story::Scene> cache;
    for (const QJsonValue& v : cases){
        const QJsonObject test_case = v.toObject();
        const QString what = play(test_case, start, cache);
        if (!what.isEmpty()){
            report << QString("FAILED: in the story '%1' the port does something else than the Python code: %2").arg(test_case.value("id").toString(), what);
            failed++;
            if (stop_at_first){
                return failed;
            }
        }
    }
    if (cases.isEmpty()){
        report << "FAILED: the file of the gifts has no stories";
        return failed + 1;
    }
    const auto check_rounds = [&](const char* what, const QString& played, const char* wanted){
        if (played != wanted){
            report << QString("FAILED: gifts, %1: %2 and not %3 (R: a round that ends at a full bag, G: one that goes on, C: a clean-up of the bag)").arg(what, played, wanted);
            failed++;
        }
    };
    const Round room{false, false};
    const Round full{true, false};
    const Round failed_round{false, true};
    check_rounds("room in the bag", played_rounds({room}, {}), "R");
    check_rounds("the bag got full", played_rounds({full, room}, {52}), "RCR");
    check_rounds("the bag got full in every round", played_rounds({full, full, full, full}, {52, 60, 50}), "RCRCG");
    check_rounds("a full bag and nothing that may go", played_rounds({full, full}, {0}), "RCG");
    check_rounds("a full bag that is not cleaned up", played_rounds({full}, {52}, false), "G");
    check_rounds("no friend list", played_rounds({failed_round}, {}), "R-");
    check_rounds("no friend list after the clean-up", played_rounds({full, failed_round}, {52}), "RCR-");
    check_rounds("the bag got full and then the list was lost", played_rounds({Round{true, true}, room}, {52}), "RCR");
    check_rounds("nothing that may go, and then the list was lost", played_rounds({full, Round{true, true}}, {0}), "RCG-");
    //  The run of 24 December 2026: the friend list was not found at 11:14, and the gifts did not come again in the 45 minutes after that.
    const auto check_again = [&](const char* what, const QString& went, bool daily, int minutes, const char* wanted){
        const QString played = Timetable(went, daily).play(minutes);
        if (played != wanted){
            report << QString("FAILED: gifts, %1: rounds at the minutes '%2' and not '%3'").arg(what, played, wanted);
            failed++;
        }
    };
    check_again("a daily run whose round did its work", "D", true, 240, "0");
    check_again("a daily run whose first round did not come off", "FD", true, 240, "0 11");
    check_again("a daily run whose first round ended in an error", "ED", true, 240, "0 11");
    check_again("a daily run in which no round comes off", "F", true, 240, "0 11 22");
    check_again("a daily run in which the list is lost after 12 minutes", "L", true, 240, "0 23 46");
    check_again("no daily run: once an hour, whatever happens", "D", false, 130, "0 61 122");
    check_again("no daily run, and the rounds do not come off", "F", false, 130, "0 61 122");
    check_again("no daily run, and the rounds end in an error", "E", false, 130, "0 61 122");
    const auto check_list = [&](const char* what, bool nobody, FriendList::After after, const char* wanted){
        const QString went = FriendList(nobody, after).play();
        if (went != wanted){
            report << QString("FAILED: gifts, %1: the round '%2' and not '%3'").arg(what, went, wanted);
            failed++;
        }
    };
    check_list("every friend has a gift already", false, FriendList::After::MAP, "came off");
    check_list("no friend can be read on the list", true, FriendList::After::MAP, "did not come off");
    check_list("no picture on the way back to the map", false, FriendList::After::NO_ANSWER, "came off");
    check_list("no friend read, and no picture on the way back", true, FriendList::After::NO_ANSWER, "did not come off");
    check_list("Stop on the way back to the map", false, FriendList::After::STOP, "stopped");
    const auto check_gifts = [&](const char* what, GiftList::Gift anna, int closes, const char* wanted, const QStringList& pictures, const QStringList& below = {}, bool dead_swipes = false){
        GiftList list(anna, closes, below);
        list.dead_swipes = dead_swipes;
        const QString went = list.play();
        QStringList kept = list.kept;
        kept.removeAll("g_gifts_start.png");
        kept.removeAll("g_gift_opened.png");
        if (went != wanted || kept != pictures){
            report << QString("FAILED: gifts, %1: the round '%2' and kept '%3', and not '%4' and '%5'").arg(what, went, kept.join(" "), wanted, pictures.join(" "));
            failed++;
        }
    };
    check_gifts("two gifts", GiftList::Gift::THERE, 0, "came off, opened: ANNA BERT, swipes: 2, at the map", {});
    //  (Until 24 December 2026 BACK was pressed twice on the profile: the list closed, and the gift of BERT stayed where it was.)
    check_gifts("the list shows a gift that is not there", GiftList::Gift::NONE, 0, "came off, opened: BERT, swipes: 2, at the map", {"g_gift_none.png"});
    check_gifts("a gift that is slow to open", GiftList::Gift::SLOW, 0, "came off, opened: ANNA BERT, swipes: 2, at the map", {});
    check_gifts("the list closes once", GiftList::Gift::THERE, 1, "came off, opened: ANNA BERT, swipes: 2, at the map", {"g_gifts_lost.png"});
    check_gifts("the list closes twice", GiftList::Gift::THERE, 2, "did not come off, opened: ANNA BERT, swipes: 0, at the map", {"g_gifts_lost.png", "g_gifts_lost.png"});
    //  The run of 24 December 2026 at 18:18: a visit, and one screen after it without a new name.  The round before it had read more
    //  than 30 friends below that one.  (Names that could not be read are the probable cause: there is no picture of it.)
    const QStringList no_name{"g_gifts_no_name.png"};
    check_gifts("a name that cannot be read, right after a visit", GiftList::Gift::THERE, 0, "came off, opened: ANNA BERT DORA, swipes: 4, at the map", no_name, {"", "DORA"});
    check_gifts("three names in a row that cannot be read", GiftList::Gift::THERE, 0, "came off, opened: ANNA BERT DORA EMMA, swipes: 7, at the map", no_name, {"DORA", "", "", "", "EMMA"});
    check_gifts("every name can be read", GiftList::Gift::THERE, 0, "came off, opened: ANNA BERT DORA EMMA, swipes: 4, at the map", {}, {"DORA", "EMMA"});
    check_gifts("the last swipe moves the list a little", GiftList::Gift::THERE, 0, "came off, opened: ANNA BERT, swipes: 3, at the map", {}, {"BERT"});
    check_gifts("a list that moves and gives no name any more", GiftList::Gift::THERE, 0, "came off, opened: ANNA BERT, swipes: 8, at the map", no_name, QStringList(20, ""));
    //  13 December 2026 at 21:41: a round ended right after a visit, after 5 friends of a long list.
    check_gifts("the first swipe after a visit does nothing", GiftList::Gift::THERE, 0, "came off, opened: ANNA BERT DORA EMMA, swipes: 6, at the map", {}, {"DORA", "EMMA"}, true);
    const auto check_places = [&](const char* what, int scrolled, const QStringList& below, const QStringList& closers, int rounds, const char* wanted){
        GiftList list(GiftList::Gift::THERE, 0, below);
        list.start = scrolled;
        list.closers = closers;
        const QString went = list.play(rounds);
        if (went != wanted){
            report << QString("FAILED: gifts, %1: the rounds '%2' and not '%3'").arg(what, went, wanted);
            failed++;
        }
    };
    //  (A list that closes is opened again once in a round: two such friends are needed to lose it.)
    const QStringList below{"DORA", "EMMA", "FRED", "GINA", "HUGO", "IVAN"};
    check_places("a friend who closes the list every time", 3, below, {"FRED"}, 2, "came off -> 0, came off -> 0, opened: EMMA GINA HUGO IVAN ANNA BERT DORA");
    check_places("the list is lost further down than the round started", 3, below, {"FRED", "HUGO"}, 3,
        "did not come off -> 5, came off -> 0, came off -> 0, opened: EMMA GINA IVAN ANNA BERT DORA");
    check_places("the list is lost where the round started", 3, below, {"EMMA", "FRED"}, 1, "did not come off -> 0, opened: DORA");
    check_places("no friend can be read where the round starts", 12, QStringList(30, ""), {}, 3, "did not come off -> 4, did not come off -> 0, came off -> 0, opened: ANNA BERT");
    //  26 and 27 December 2026: the same friend lost the friend list on both days, 3.5 minutes each time.  The friends who are tapped on the list in three
    //  rounds (the third one on the next day), who is remembered after each of them, and what is kept of it.
    const auto check_days = [&](const char* what, GiftList list, const char* wanted, const QStringList& pictures){
        QStringList days;
        for (const char* day : {"2026-12-24", "2026-12-24", "2026-12-25"}){
            list.day = day;
            list.visits.clear();
            const Round round = Gifts::gifts_round(list);
            const State memory = load_gift_state(list);
            days << QString("%1%2%3").arg(list.visits.join(" "), round.failed ? " lost" : "", memory.failed.isEmpty() ? "" : " (not " + memory.failed.join(" ") + ")");
        }
        QStringList kept = list.kept;
        for (const char* name : {"g_gifts_start.png", "g_gifts_no_name.png", "g_gift_none.png", "g_gift_opened.png", "g_friend_profile.png"}){
            kept.removeAll(name);
        }
        const QString went = days.join(", ");
        if (went != wanted || kept != pictures){
            report << QString("FAILED: gifts, %1: the visits '%2' and kept '%3', and not '%4' and '%5'").arg(what, went, kept.join(" "), wanted, pictures.join(" "));
            failed++;
        }
    };
    {
        GiftList list(GiftList::Gift::THERE, 0, {"DORA", "EMMA"});
        list.sends = true;
        list.nameless = true;
        check_days("nothing special", list, "ANNA BERT DORA EMMA, , BERT DORA EMMA", {});
        GiftList scroll = list;
        scroll.last_swipe = 1;
        check_days("the list closes at a scroll, which is no friend's doing", scroll, "ANNA BERT DORA EMMA, , BERT DORA EMMA", {"g_gifts_lost.png"});
        GiftList pink = list;
        pink.pink = "DORA";
        check_days("a profile that is as pink as a gift", pink, "ANNA BERT DORA EMMA, , BERT DORA EMMA", {"g_gift_pink.png"});
        pink.no_gift = QStringList{"DORA"};
        check_days("the same, and no gift from that friend", pink, "ANNA BERT DORA EMMA, , BERT DORA EMMA", {"g_gift_pink.png", "g_gift_pink.png"});
        pink.unreadable = true;
        check_days("the same, and nothing can be read on that profile", pink, "ANNA BERT DORA EMMA (not DORA),  (not DORA), BERT DORA EMMA (not DORA)", {"g_gift_closed.png", "g_gift_closed.png"});
        pink.no_gift.clear();
        check_days("the same, and a gift from that friend", pink, "ANNA BERT DORA EMMA (not DORA),  (not DORA), BERT DORA EMMA (not DORA)",
            {"g_gift_not_opened.png", "g_gift_closed.png", "g_gift_closed.png"});
        pink.sends = false;
        check_days("the same, and no gifts are sent", pink, "ANNA BERT DORA EMMA (not DORA),  (not DORA), ", {"g_gift_not_opened.png"});
        GiftList stuck = list;
        stuck.stuck = QStringList{"DORA"};
        check_days("a gift that does not open", stuck, "ANNA BERT DORA EMMA (not DORA),  (not DORA), BERT DORA EMMA (not DORA)", {"g_gift_not_opened.png", "g_gift_not_opened.png"});
        GiftList closer = list;
        closer.closers = QStringList{"DORA"};
        check_days("a friend who closes the list", closer, "ANNA BERT DORA EMMA (not DORA),  (not DORA), BERT DORA EMMA (not DORA)", {"g_gifts_lost.png", "g_gifts_lost.png"});
        closer.closers << "EMMA";
        check_days("two friends who close the list", closer, "ANNA BERT DORA EMMA lost (not DORA EMMA),  (not DORA EMMA), BERT DORA EMMA lost (not DORA EMMA)",
            {"g_gifts_lost.png", "g_gifts_lost.png", "g_gifts_lost.png", "g_gifts_lost.png"});
    }
    //  25 to 27 December 2026: after 11 of the 52 gifts that were opened before one was sent, the page of the friendship level was open.
    const auto check_open = [&](const char* what, GiftList::Then then, int taps){
        GiftList list(GiftList::Gift::THERE, 0);
        list.then = then;
        const QString went = list.play();
        const qsizetype overviews = list.kept.count("g_gift_overview.png");
        if (went != "came off, opened: ANNA BERT, swipes: 2, at the map" || list.friendships != 0 || list.middle != taps || overviews != taps){
            report << QString("FAILED: gifts, %1: the round '%2', %3 taps in the middle and not %4 (pictures kept: %5), and the friendship level opened %6 times")
                .arg(what, went).arg(list.middle).arg(taps).arg(overviews).arg(list.friendships);
            failed++;
        }
    };
    check_open("after OPEN the profile is there", GiftList::Then::PROFILE, 0);
    check_open("after OPEN the profile is there, and the name and the level cannot be read", GiftList::Then::NO_NAME, 0);
    check_open("after OPEN the profile comes up a little later", GiftList::Then::LATE, 0);
    check_open("after OPEN there is what was in the gift", GiftList::Then::OVERVIEW, 2);
    //  What was read on the screens of the phone (the profile as it opens: put together from the one that was scrolled and the X button in front of it).
    const auto check_profile = [&](const char* what, const Nav::Lines& lines, bool wanted){
        if (is_profile(lines, "ANNA") != wanted){
            report << QString("FAILED: gifts, %1: %2").arg(what, wanted ? "it is not taken for the profile" : "it is taken for the profile");
            failed++;
        }
    };
    check_profile("the profile, scrolled", {line("LEVEL 67", 1248, 226), line("FRIENDSHIP LEVEL", 1254, 908), line("TRADE", 2016, 677), line("TRADE", 2016, 1089), line("SEND GIFT", 1950, 198)}, true);
    check_profile("the profile, scrolled, without SEND GIFT", {line("LEVEL 67", 1248, 226), line("FRIENDSHIP LEVEL", 1254, 908), line("BATTLE", 1950, 1503)}, true);
    check_profile("the profile as it opens", {line("ANNA", 277, 334), line("LEVEL 67", 2046, 227)}, true);
    check_profile("the profile as it opens, without the name", {line("LEVEL 67", 2018, 226), line("F", 2024, 743), line("HIP", 2003, 1038), line("LEVEL", 2007, 1193)}, true);
    check_profile("the profile as it opens, with the level of the friend only", {line("LEVEL 67", 2018, 226)}, false);
    check_profile("the page of the friendship level", {line("ANNA", 792), line("BONUS", 1628), line("TRADE", 1748, 604), line("GYM BATTLE / RAID BATTLE", 2176, 569)}, false);
    check_profile("the friend list", {line("ME", 221, 321), line("SOCIAL", 221, 1412), line("ANNA TODAY", 1144), line("ANNA SENT YOU A GIFT!", 1289)}, false);
    check_profile("nothing that can be read", {}, false);
    //  The runs of 26 and 27 December 2026: the bag got full halfway down the list, the round read on to the end of it for 72 to 154 s, and the round
    //  after the clean-up read the same part again.
    const auto check_full = [&](const char* what, int fits, int more, bool cleaning, bool sends, const char* wanted){
        GiftList list(GiftList::Gift::THERE, 0, below);
        list.room = fits;
        list.sends = sends;
        const QString went = list.play_rounds(more, cleaning);
        if (went != wanted){
            report << QString("FAILED: gifts, %1: the rounds (swipes: whose gifts were opened; C: a clean-up) '%2' and not '%3'").arg(what, went, wanted);
            failed++;
        }
    };
    check_full("the bag has room", 100, 100, true, true, "8: ANNA BERT DORA EMMA FRED GINA HUGO IVAN");
    check_full("the bag gets full on the way", 4, 100, true, true, "3: ANNA BERT DORA EMMA, C, 8: FRED GINA HUGO IVAN");
    check_full("the bag gets full on the first screen", 0, 100, true, true, "0:, C, 8: ANNA BERT DORA EMMA FRED GINA HUGO IVAN");
    check_full("the bag gets full every time", 2, 1, true, true, "1: ANNA BERT, C, 2: DORA, C, 8: EMMA");
    check_full("nothing may go", 4, 0, true, true, "3: ANNA BERT DORA EMMA, C, 8:");
    check_full("a full bag that is not cleaned up", 4, 100, false, true, "8: ANNA BERT DORA EMMA");
    //  ... and when no gifts are sent, there is nothing to do any more further down the list.
    check_full("the bag gets full on the way, and no gifts are sent", 4, 100, true, false, "3: ANNA BERT DORA EMMA, C, 8: FRED GINA HUGO IVAN");
    check_full("nothing may go, and no gifts are sent", 4, 0, true, false, "3: ANNA BERT DORA EMMA, C, 3:");
    check_full("a full bag that is not cleaned up, and no gifts are sent", 4, 100, false, false, "3: ANNA BERT DORA EMMA");
    const auto check_start = [&](const char* what, int got, int wanted){
        if (got != wanted){
            report << QString("FAILED: gifts, %1: the next round starts %2 scrolls down and not %3").arg(what).arg(got).arg(wanted);
            failed++;
        }
    };
    check_start("a list that is longer than one round", next_start(0, 41, false, std::nullopt, true), 41);
    check_start("the end of the list", next_start(41, 82, true, std::nullopt, true), 0);
    check_start("the bag got full on the first screen", next_start(0, 60, false, 0, false), 0);
    check_start("the bag got full further down", next_start(0, 60, false, 12, true), 12);
    check_start("the bag got full again after some gifts", next_start(12, 60, false, 12, true), 12);
    check_start("the bag stayed full", next_start(12, 72, false, 11, false), 72);
    check_start("the bag stayed full, up to the end of the list", next_start(12, 40, true, 11, false), 0);
    report << QString("gifts: %1 stories played, %2 went another way").arg(cases.size()).arg(failed);
    return failed;
}


}
}
}
}

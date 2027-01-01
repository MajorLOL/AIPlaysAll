/*  AIPlaysAll Pokemon GO Revive Check (the Revives after a lost fight, on a pretend game)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A pretend game with the places and the colours that were measured on a real phone on 29 December 2026: the main menu, the bag, and the list of the
 *  Pokémon without HP, where a tap uses the item at once.  Everything is drawn here; no screenshot of the game is used.  It counts what is used and for
 *  whom, and what must never happen: a tap on REVIVE ALL, on a trash can, on somebody else, or on one that has HP.
 *
 */

#include <algorithm>
#include <optional>
#include <stdexcept>
#include <opencv2/imgproc.hpp>
#include "AIPlaysAll_PokemonGoCards.h"
#include "AIPlaysAll_PokemonGoPretend.h"
#include "AIPlaysAll_PokemonGoRevive.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Revive{

namespace{

struct Mon{
    int cp = 0;
    double health = 0;                  //  0 to 1
    //  Its CP: not read; only "3/89" for 3789; only "3//89", but well with digits only; read in two ways.
    enum class Reads{WELL, NOT, SLASH, DIGITS, APART} reads = Reads::WELL;
};

class PretendGame : public Pretend::Game{
public:
    std::vector<std::pair<QString, int>> items;         //  the bag, from the top
    std::vector<Mon> mons;                              //  the list, in the order of the game: those without HP when it opens

    bool twice = false;                                 //  the tap on the item comes through a second time, when the list is open already
    bool never_opens = false;                           //  the list does not open
    int lost_taps = 0;                                  //  so many taps on a Pokémon do nothing
    double slow = 0;                                    //  s before the game does something with a tap on a Pokémon
    int lost_item_taps = 0;                             //  ... and on the item in the bag
    bool blind_count = false;                           //  the number of the item is not read ...
    bool short_count = false;                           //  ... or without its last digit, once a Pokémon was tapped
    bool blind_title = false;                           //  the reader of the whole screen does not see the title (without a Pokémon it never does)
    bool blind_screen = false;                          //  ... and it misses two of three CP, as on a real phone
    bool deaf = false;                                  //  no word is read of what is cut out
    bool stuck_line = false;                            //  the HP line does not fill
    int rolls = 0;                                      //  the list goes on by up to so many pixels after the finger, each time by other ones
    int stop_after = -1;                                //  the person stops the bot after so many Revives
    QString no_answer;                                  //  the phone does not answer any more after a line with this

    int after_stop = 0;                                 //  what was still sent after Stop
    int taps_on_mons = 0;
    int used_max = 0;
    int used_half = 0;
    std::vector<int> healed;                            //  whom, in this order
    QStringList bad;                                    //  what must never happen
    Bag::State state;

    PretendGame(std::vector<std::pair<QString, int>> bag, std::vector<Mon> list) : items(std::move(bag)), mons(std::move(list)){ map = true; }

    bool says(const QString& words) const{
        return std::any_of(told.begin(), told.end(), [&](const QString& line){ return line.contains(words); });
    }
    int has(const QString& name) const{
        for (const auto& item : items){
            if (item.first == name){
                return item.second;
            }
        }
        return 0;
    }
    bool stop() override{ return stop_after >= 0 && used_max + used_half >= stop_after; }

    cv::Mat screenshot() override{
        if (!no_answer.isEmpty() && says(no_answer)){
            throw std::runtime_error("the phone does not answer");
        }
        if (m_later.has_value() && t >= m_later->second){
            const size_t who = m_later->first;
            m_later.reset();
            use_on(who);
        }
        return Pretend::Game::screenshot();
    }

    cv::Mat picture() override{
        if (m_ring_on >= 0 && !under_ring((size_t)m_ring_on)){
            m_ring_on = -1;
            m_drawn.release();
        }
        if (m_ring_on >= 0 || m_drawn.empty()){             //  (drawing it takes most of the time of these checks)
            m_drawn = drawn();
        }
        return m_drawn;
    }
    cv::Mat drawn() const{
        cv::Mat img(Loop::REF_H, Loop::REF_W, CV_8UC3, Pretend::REVIVE_PAGE);
        if (m_page == Page::MENU){
            img = cv::Scalar(90, 70, 60);
        }else if (m_page == Page::BAG){
            for (size_t i = 0; i < items.size(); i++){
                const int y = row(i);
                cv::circle(img, cv::Point(264, y + 71), 110, cv::Scalar(60, 190, 230), cv::FILLED);
                cv::rectangle(img, cv::Rect(500, y - 30, 437, 60), cv::Scalar(108, 105, 68), cv::FILLED);
                cv::rectangle(img, cv::Rect(1394, y - 82, 65, 79), cv::Scalar(99, 99, 99), cv::FILLED);
            }
            cv::circle(img, cv::Point(884, 2005), 88, cv::Scalar(148, 133, 28), cv::FILLED);
        }else{
            draw_list(img);
        }
        return img;
    }

    Nav::Lines lines() override{
        if (m_page == Page::MENU){
            return {line("POKEMON", 440, 1500), line("ITEMS", 1314, 1458)};
        }
        Nav::Lines out;
        if (m_page == Page::BAG){
            if (m_scroll < 100){
                out = {line("ITEMS", 772, 192), line("1583/1625", 772, 278), line("MEDICINE", 772, 477)};
            }
            for (size_t i = 0; i < items.size(); i++){
                const int y = row(i);
                if (y > 100 && y < 2150){
                    if (items[i].first == "Poké Ball"){
                        out.push_back(line("POKÉ BALLS", 772, y - 190));
                    }
                    out.push_back(line(items[i].first.toUpper(), 600, y));
                    out.push_back(line("A MEDICINE THAT CAN REVIVE FAINTED", 560, y + 97));
                    out.push_back(line(QString("X%1").arg(items[i].second), 194, y + 235));
                }
            }
            return out;
        }
        if (!blind_title && !mons.empty()){
            out.push_back(line(m_item.toUpper(), 960, 324));
        }
        out.push_back(line("SEARCH", 900, 578));
        for (size_t i = 0; i < mons.size(); i++){
            const cv::Point at = tile(i);
            if (at.y > 700 && at.y < 2150 && mons[i].reads != Mon::Reads::NOT && !(blind_screen && i % 3 != 1)){
                out.push_back(line("CP" + as_read(i), at.x, at.y));
            }
        }
        return out;
    }
    //  What is cut out of the list: its place in the picture says what it shows.
    QString ocr_line(const cv::Mat& img, int) override{ return deaf ? QString() : cut_out(img, false); }
    QString digits_line(const cv::Mat& img) override{ return cut_out(img, true); }
    QString cut_out(const cv::Mat& img, bool digits){
        cv::Size whole;
        cv::Point from;
        img.locateROI(whole, from);
        const cv::Point middle(from.x + img.cols / 2, from.y + img.rows / 2);
        if (m_page != Page::LIST){
            return "";
        }
        if (Pretend::REVIVE_TITLE_AT.contains(middle)){
            return m_item.toUpper();
        }
        if (cv::Rect(308, 475, 110, 49).contains(middle)){
            const QString count = QString("x%1").arg(has(m_item));
            return blind_count ? QString() : count.chopped(short_count && taps_on_mons > 0 ? 1 : 0);
        }
        for (size_t i = 0; i < mons.size(); i++){
            if (std::abs(tile(i).x - middle.x) < 40 && std::abs(tile(i).y - middle.y) < 30){
                const Mon::Reads reads = mons[i].reads;
                return reads == Mon::Reads::NOT || (digits && reads == Mon::Reads::SLASH) ? QString() : !digits ? "cP " + as_read(i)
                    : QString::number(seen_cp(i) - (reads == Mon::Reads::APART ? 50 : 0));
            }
        }
        return "";
    }

    void touch(int x, int y) override{
        after_stop += stop();
        m_drawn.release();
        const auto at = [&](int to_x, int to_y, int reach){ return std::abs(x - to_x) < reach && std::abs(y - to_y) < reach; };
        if (map){
            if (at(884, 1985, 80)){
                map = false;
                m_page = Page::MENU;
            }
        }else if (m_page == Page::MENU){
            if (at(1311, 1653, 110)){
                m_page = Page::BAG;
                m_scroll = 0;
            }else if (at(884, 1985, 80)){
                map = true;
            }
        }else if (m_page == Page::BAG){
            if (at(884, 2005, 88)){
                map = true;
                return;
            }
            for (size_t i = 0; i < items.size(); i++){
                if (std::abs(x - 1426) < 60 && std::abs(y - row(i) + 43) < 60){
                    bad << "a tap on a trash can";
                }else if (x < 1350 && y > row(i) - 60 && y < row(i) + 300){
                    open_item(i, x, y);
                    return;
                }
            }
        }else if (at(Pretend::REVIVE_X_AT.x, Pretend::REVIVE_X_AT.y, 101)){
            m_page = Page::BAG;
        }else if (fainted() > 0 && Pretend::REVIVE_ALL_AT.contains(cv::Point(x, y))){
            bad << "a tap on REVIVE ALL";
        }else{
            for (size_t i = 0; i < mons.size(); i++){
                if (std::abs(x - tile(i).x) < 200 && y > tile(i).y - 40 && y < tile(i).y + 520 && y > 700){
                    taps_on_mons++;
                    if (m_later.has_value()){
                        bad << "a second tap before the game did something with the first";
                    }else if (slow > 0){
                        m_later = std::make_pair(i, t + slow);
                    }else{
                        use_on(i);
                    }
                    return;
                }
            }
        }
    }
    void drag(int x1, int y1, int x2, int y2) override{
        after_stop += stop();
        m_drawn.release();
        if (m_page == Page::BAG){
            m_scroll = std::clamp(m_scroll + y1 - y2, 0, std::max(0, (int)items.size() * 542 - 1500));
        }else if (m_page == Page::LIST){
            if (std::abs(x1 - x2) > 40){
                bad << "a list that is pulled to the side";
            }
            m_drags++;
            const int roll = rolls * (m_drags * 7 % 10) / 9;
            m_down = std::clamp(m_down + y1 - y2 + roll, 0, std::max(0, ((int)mons.size() + 2) / 3 * ROW - low_room));
        }
    }
    void go_back() override{
        after_stop += stop();
        m_drawn.release();
        if (m_page == Page::LIST){
            m_page = Page::BAG;
        }else{
            map = true;
        }
    }
    int low_room = 1100;                                //  a list that is higher than this can be moved

private:
    enum class Page{MENU, BAG, LIST};
    static constexpr int ROW = 638;

    Page m_page = Page::MENU;
    QString m_item;                                     //  the list of this item is open
    int m_scroll = 0;
    int m_down = 0;
    int m_drags = 0;                                    //  so often the list was moved
    std::optional<std::pair<size_t, double>> m_later;   //  the tap that the game still has to do something with
    int m_ring_on = -1;                                 //  the Pokémon under the ring ...
    double m_ring_from = 0;                             //  ... since when
    cv::Mat m_drawn;                                    //  the last picture, until something is done

    static Nav::Line line(const QString& text, int x, int y){
        Nav::Line out;
        out.text = text;
        out.x = x;
        out.y = y;
        int at = x;
        for (const QString& word : text.split(' ')){
            out.words.push_back(Nav::Word{word, at, y});
            at += 210;
        }
        return out;
    }
    int row(size_t i) const{ return 660 + (int)i * 542 - m_scroll; }
    //  The middle of the CP of this one.
    cv::Point tile(size_t i) const{
        static const int x[3] = {325, 884, 1442};
        return cv::Point(x[i % 3], 850 + (int)(i / 3) * ROW - m_down);
    }
    bool under_ring(size_t i) const{ return (int)i == m_ring_on && t < m_ring_from + 3.3; }
    //  (3536 was read as 3936 while the ring stood over it)
    int seen_cp(size_t i) const{ return under_ring(i) && t > m_ring_from + 0.9 ? mons[i].cp + 400 : mons[i].cp; }
    //  What Tesseract makes of it.  (It takes the 7 of this font for a line: 2774 was read as 2//4.)
    QString as_read(size_t i) const{
        QString text = QString::number(seen_cp(i));
        return mons[i].reads == Mon::Reads::SLASH ? text.replace(1, 1, "/") : mons[i].reads == Mon::Reads::DIGITS ? text.replace(1, 1, "//") : text;
    }
    int fainted() const{ return (int)std::count_if(mons.begin(), mons.end(), [](const Mon& mon){ return mon.health <= 0; }); }

    void open_item(size_t i, int x, int y){
        if (!items[i].first.contains("Revive") || never_opens){
            return;
        }
        if (lost_item_taps > 0){
            lost_item_taps--;
            return;
        }
        m_item = items[i].first;
        m_page = Page::LIST;
        m_down = 0;
        std::erase_if(mons, [](const Mon& mon){ return mon.health > 0; });
        if (twice){
            touch(x, y);
        }
    }
    void use_on(size_t i){
        m_drawn.release();
        if (lost_taps > 0){
            lost_taps--;
            return;
        }
        if (mons[i].health > 0){
            bad << QString("a tap on CP %1, which has HP").arg(mons[i].cp);
            return;
        }
        for (size_t k = 0; k < items.size(); k++){
            if (items[k].first == m_item){
                (m_item == "Revive" ? used_half : used_max)++;
                mons[i].health = m_item == "Revive" ? 0.5 : 1.0;
                healed.push_back(mons[i].cp);
                m_ring_on = (int)i;
                m_ring_from = t;
                if (--items[k].second <= 0){            //  (the last one: the list closes.  Not seen on a phone.)
                    items.erase(items.begin() + (ptrdiff_t)k);
                    m_page = Page::BAG;
                }
                return;
            }
        }
    }

    void draw_list(cv::Mat& img) const{
        for (size_t i = 0; i < mons.size(); i++){
            const cv::Point at = tile(i);
            cv::rectangle(img, cv::Rect(at.x - 85, at.y - 35, 220, 70), cv::Scalar(99, 95, 90), cv::FILLED);                 //  the CP
            //  (a grey Pokémon, wide and as bright as an empty line)
            cv::ellipse(img, cv::Point(at.x, at.y + 200), cv::Size(168, 130), 0, 0, 360, cv::Scalar(207, 212, 205), cv::FILLED);
            cv::ellipse(img, cv::Point(at.x, at.y + 200), cv::Size(120, 60), 0, 0, 360, cv::Scalar(120, 90, 70), cv::FILLED);
            cv::rectangle(img, cv::Rect(at.x - 110, at.y + 382, 220, 44), cv::Scalar(108, 105, 68), cv::FILLED);              //  the name
            const cv::Rect bar(at.x - 122, at.y + 471, 245, 14);
            cv::rectangle(img, bar, cv::Scalar(207, 217, 205), cv::FILLED);
            cv::rectangle(img, cv::Rect(bar.x + 210, bar.y, 35, bar.height), cv::Scalar(188, 198, 188), cv::FILLED);
            const double full = stuck_line ? 0.0 : under_ring(i) ? std::min(1.0, (t - m_ring_from) / 0.9) * mons[i].health : mons[i].health;
            cv::rectangle(img, cv::Rect(bar.x, bar.y, (int)(bar.width * full), bar.height), cv::Scalar(180, 235, 109), cv::FILLED);
            if (under_ring(i) && t > m_ring_from + 0.9){
                cv::circle(img, cv::Point(at.x, at.y + 160), 160, cv::Scalar(200, 240, 150), 30);
            }
        }
        Pretend::draw_revive_list(img, fainted() > 0);
    }
};

std::vector<std::pair<QString, int>> bag_of(int whole, int half){
    std::vector<std::pair<QString, int>> out{{"Potion", 1}, {"Max Potion", 30}};
    if (half > 0){
        out.push_back({"Revive", half});
    }
    if (whole > 0){
        out.push_back({"Max Revive", whole});
    }
    for (const char* name : {"Poké Ball", "Great Ball", "Ultra Ball", "Razz Berry", "Nanab Berry"}){
        out.push_back({QString::fromUtf8(name), 60});
    }
    return out;
}

}   //  namespace


int run_revive_checks(QStringList& report){
    int failed = 0;
    int played = 0;
    const auto check = [&](const QString& what, bool ok, const PretendGame& game){
        played++;
        if (!ok || !game.bad.isEmpty()){
            failed++;
            report << "FAILED: Revives after a lost fight, " + what + ": " + game.bad.join(", ") + " | "
                + game.told.mid(std::max<qsizetype>(0, game.told.size() - 12)).join(" | ");
        }
    };
    const auto sorted = [](std::vector<int> cps){ std::sort(cps.begin(), cps.end()); return cps; };
    const std::vector<int> three{3536, 3289, 3554};
    const std::vector<Mon> fainted{{3554}, {3289}, {3536}};
    const auto play = [&](PretendGame& game, const std::vector<int>& cps){ return give(game, game.state, cps); };

    {   //  29 December 2026: Metagross, Latios and Zamazenta after a lost fight, 30 Max Revives.
        PretendGame game(bag_of(30, 0), fainted);
        const double from = game.t;
        const Result res = play(game, three);
        check("the three of the party get a Max Revive", sorted(game.healed) == sorted(three) && game.used_max == 3 && game.used_half == 0 && sorted(res.given) == sorted(three)
            && res.left.empty() && res.half.empty() && !res.empty_bag && !res.looked, game);
        check("the numbers are in the log", game.says("CP 3554 got a Max Revive (30 before, 29 now)") && game.says("(28 before, 27 now)"), game);
        check("and back on the map", game.map, game);
        check(QString("it does not take long (%1 s)").arg(game.t - from, 0, 'f', 0), game.t - from < 60, game);
    }
    {   //  Others have no HP either: they are the person's.
        PretendGame game(bag_of(30, 0), {{1200}, {3554}, {2411}, {3289}, {3939}, {3535}, {3536}, {505}});
        const Result res = play(game, three);
        check("nobody else gets one, also not in the second row", sorted(game.healed) == sorted(three) && res.left.empty() && game.map, game);
        //  (three with almost the same CP, as in a league: the ones next to them are others)
        PretendGame near_ones(bag_of(30, 0), {{1499}, {1498}, {1497}, {1495}, {1496}, {1494}});
        const Result one_apart = play(near_ones, {1498, 1496});
        check("a CP that is one higher or lower is another Pokémon", sorted(near_ones.healed) == std::vector<int>{1496, 1498} && one_apart.left.empty() && near_ones.map, near_ones);
    }
    {   //  A long list: the three are far down.
        std::vector<Mon> many;
        for (int i = 0; i < 25; i++){
            many.push_back({1000 + 7 * i});
        }
        many.insert(many.begin() + 5, Mon{3536});
        many.insert(many.begin() + 16, Mon{3289});
        many.push_back({3554});
        for (int more = 0; more < 3; more++){                   //  (the last one stands at the left, in the middle and at the right)
            for (const int room : more == 1 ? std::vector<int>{800, 900, 1100, 1150, 1220} : std::vector<int>{900, 1150}){      //  (at its end the HP lines of the last row stand over REVIVE ALL, behind it, or under it: nobody saw that)
                std::vector<Mon> list = many;
                for (int i = 0; i < more; i++){
                    list.insert(list.begin() + 20, Mon{505 + i});
                }
                PretendGame game(bag_of(30, 0), list);
                game.low_room = room;
                game.blind_screen = true;
                const Result res = play(game, three);
                check(QString("a list of ten rows (%1, %2 more)").arg(room).arg(more), sorted(game.healed) == sorted(three) && res.left.empty() && game.map, game);
            }
        }
        for (const int rolls : {60, 200}){
            PretendGame game(bag_of(30, 0), many);
            game.rolls = rolls;
            const Result res = play(game, three);
            check(QString("a list that rolls on by up to %1 pixels").arg(rolls), sorted(game.healed) == sorted(three) && res.left.empty() && game.map, game);
        }
        {   //  (so far that one of the middle is never seen with its HP line: that is said, and not that it is not there)
            PretendGame game(bag_of(30, 0), many);
            game.mons.insert(game.mons.begin(), Mon{505});     //  (3289 stands in the middle now)
            game.rolls = 450;
            const Result res = play(game, three);
            check("a list that rolls on too far", res.given.size() == 2 && res.left == std::vector<int>{3289} && !res.looked && game.map
                && game.says("CP 3289 was in the list, but never where it can be tapped"), game);
        }
        {   //  (that is said, and not that it is not there)
            PretendGame game(bag_of(30, 0), many);
            game.low_room = 1300;
            const Result res = play(game, three);
            check("the last row stands too low to be tapped", game.healed.size() == 2 && res.left == std::vector<int>{3554} && !res.looked && game.map
                && game.says("CP 3554 was in the list, but never where it can be tapped"), game);
        }
        {   //  The HP line of the last one is not seen, and the tap on it gets lost, or it is not read how many are left: one tap, and no more.
            for (const char* what : {"it gets lost", "it gets lost, and the number is misread", "the number is not read"}){
                PretendGame game(bag_of(30, 0), {{1200}, {1201}, {1202}, {1203}, {3554}});
                game.blind_count = QString(what).startsWith("the number");
                game.lost_taps = game.blind_count ? 0 : 100;
                game.short_count = QString(what).endsWith("misread");       //  (30, and then 3: that is no Revive that was used)
                const Result res = play(game, {3554});
                check(QString("one tap when the HP line is not seen (%1)").arg(what), game.taps_on_mons == 1 && res.given.empty()
                    && res.left == std::vector<int>{3554} && !res.looked && game.map, game);
            }
            //  (two with the same CP in that row: who of them got the first one is not seen)
            PretendGame twins(bag_of(30, 0), {{1200}, {1201}, {1202}, {2500}, {2500}});
            const Result both = play(twins, {2500, 2500});
            check("two with the same CP whose HP lines are not seen", twins.used_max <= 2 && both.given.size() == (size_t)twins.used_max && twins.map, twins);
        }
    }
    {   //  The person healed one of them already.
        PretendGame game(bag_of(30, 0), {{3554}, {3536}});
        const Result res = play(game, three);
        check("one that is not in the list needs none", sorted(game.healed) == std::vector<int>{3536, 3554} && res.looked && res.left == std::vector<int>{3289} && game.map
            && game.says("CP 3289 is not in the list"), game);
        PretendGame nobody(bag_of(30, 0), {});
        const Result none = play(nobody, three);
        check("an empty list", nobody.healed.empty() && none.looked && none.left == three && nobody.map, nobody);
    }
    {   //  A CP that is not read: nobody is tapped on a guess, and it is said.
        for (const Mon::Reads reads : {Mon::Reads::NOT, Mon::Reads::APART}){
            PretendGame game(bag_of(30, 0), {{3554}, {3289, 0, reads}, {3536}});
            game.blind_screen = reads == Mon::Reads::APART;
            game.mons.insert(game.mons.begin() + 1, Mon{505});         //  (now it is one that the reading of the whole screen misses)
            const Result res = play(game, three);
            check(reads == Mon::Reads::NOT ? "a CP that is not read" : "a CP that is read in two ways", sorted(game.healed) == std::vector<int>{3536, 3554} && !res.looked
                && res.left == std::vector<int>{3289} && res.missed() == 1 && game.map && game.says("not all of it was read"), game);
        }
        PretendGame behind(bag_of(30, 0), {{1200}, {1201}, {1202}, {1203}, {3554, 0, Mon::Reads::NOT}});
        const Result res = play(behind, {3554});
        check("a CP that is not read, over an HP line that is not seen", behind.taps_on_mons == 0 && !res.looked && res.left == std::vector<int>{3554} && behind.map
            && behind.says("not all of it was read"), behind);
        PretendGame sevens(bag_of(30, 0), {{3754, 0, Mon::Reads::SLASH}, {3789, 0, Mon::Reads::DIGITS}, {505}, {3736, 0, Mon::Reads::DIGITS}, {89}});
        const Result all = play(sevens, {3736, 3789, 3754});
        check("a CP with a 7, which is a line to the reader", sorted(sevens.healed) == std::vector<int>{3736, 3754, 3789} && all.left.empty() && sevens.map, sevens);
    }
    {   //  Two of the party have the same CP.
        PretendGame game(bag_of(30, 0), {{2500}, {2500}, {1800}});
        const Result res = play(game, {2500, 1800, 2500});
        check("two with the same CP", game.healed.size() == 3 && res.left.empty() && game.map, game);
        //  One that did not fight has the CP of one that did: a tap could give a Revive to somebody else.
        const std::vector<std::vector<Mon>> lists{{{3536}, {3536}, {3289}, {3554}}, {{3536}, {3289}, {3554}, {3536}}, {{3289}, {3554}, {505}, {3536}, {3536}}};
        for (const std::vector<Mon>& list : lists){
            PretendGame other(bag_of(30, 0), list);
            const Result two = play(other, three);
            check(QString("another one with the same CP (%1, then %2)").arg(list[0].cp).arg(list[1].cp), sorted(other.healed) == std::vector<int>{3289, 3554} && two.left == std::vector<int>{3536} && two.looked
                && two.missed() == 0 && other.map && other.says("more Pokémon without HP have CP 3536 than fought with it"), other);
        }
    }
    {   //  No Max Revive: the ordinary one.
        PretendGame game(bag_of(0, 8), fainted);
        const Result res = play(game, three);
        check("the ordinary Revive when there is no Max Revive", game.used_half == 3 && res.half.size() == 3 && res.left.empty() && game.map
            && game.says("got a Revive (8 before, 7 now)"), game);
        PretendGame both(bag_of(5, 8), fainted);
        (void)play(both, three);
        check("Max Revives go first", both.used_max == 3 && both.used_half == 0, both);
        PretendGame one(bag_of(1, 8), fainted);
        const Result mixed = play(one, three);
        check("the last Max Revive, and then the ordinary ones", one.used_max == 1 && one.used_half == 2 && mixed.half.size() == 2 && mixed.left.empty() && one.map, one);
    }
    {
        PretendGame game(bag_of(0, 0), fainted);
        const Result res = play(game, three);
        check("neither of the two in the bag", res.empty_bag && game.healed.empty() && res.left == three && game.map && game.says("no Revive and no Max Revive in the bag"), game);
        PretendGame two(bag_of(2, 0), fainted);
        const Result some = play(two, three);
        check("fewer than are needed", some.empty_bag && some.given.size() == 2 && some.left.size() == 1 && two.map, two);
    }
    {   //  A tap that got lost comes once more, and never more than that.
        PretendGame game(bag_of(30, 0), fainted);
        game.lost_taps = 1;
        const Result res = play(game, three);
        check("a tap that got lost", game.used_max == 3 && res.left.empty(), game);
        PretendGame slow(bag_of(30, 0), fainted);
        slow.slow = 5;
        const Result late = play(slow, three);
        check("a game that is slow", slow.used_max == 3 && late.left.empty() && slow.map, slow);
        PretendGame dead(bag_of(30, 0), fainted);
        dead.lost_taps = 100;
        const Result none = play(dead, three);
        check("taps that do nothing", dead.used_max == 0 && dead.lost_taps >= 98 && none.given.empty() && !none.looked && !none.empty_bag && dead.map, dead);
        PretendGame blind(bag_of(30, 0), fainted);
        blind.lost_taps = 1;
        blind.blind_count = true;
        const Result unsure = play(blind, three);
        check("no second tap when it is not sure that nothing was used", blind.used_max == 0 && unsure.given.empty() && blind.map, blind);
        PretendGame misread(bag_of(30, 0), fainted);
        misread.lost_taps = 1;
        misread.short_count = true;                         //  (30, and then 3)
        const Result nobody = play(misread, three);
        check("a number that is misread is no Revive that was used", misread.used_max == 0 && nobody.given.empty() && nobody.left == three && misread.map, misread);
        PretendGame stuck(bag_of(30, 0), fainted);
        stuck.stuck_line = true;
        const Result one = play(stuck, three);
        check("one was used, and the HP line stays empty: no more taps", stuck.taps_on_mons == 1 && one.given.empty() && one.left == three && one.missed() == 3 && stuck.map
            && stuck.says("no more taps"), stuck);
    }
    {   //  The number is not read: the HP line says it.
        PretendGame game(bag_of(30, 0), fainted);
        game.blind_count = true;
        game.blind_title = true;
        const Result res = play(game, three);
        check("without the number and the title of the whole screen", game.used_max == 3 && res.left.empty() && game.map, game);
    }
    {   //  The tap on the item in the bag: lost, twice, or without a list.
        PretendGame game(bag_of(30, 0), fainted);
        game.lost_item_taps = 1;
        const Result res = play(game, three);
        check("a tap on the item that got lost", game.used_max == 3 && res.left.empty(), game);
        PretendGame twice(bag_of(30, 0), fainted);
        twice.twice = true;
        const Result again = play(twice, three);
        check("a tap on the item that comes twice", twice.used_max == 3 && again.left.empty() && twice.map, twice);
        PretendGame never(bag_of(30, 5), fainted);
        never.never_opens = true;
        const Result none = play(never, three);
        check("a list that does not open", never.healed.empty() && none.left == three && !none.empty_bag && !none.looked && never.map && never.says("did not open"), never);
    }
    {   //  A small bag: Max Revive is the last item, low on the screen, where REVIVE ALL is in the list.
        PretendGame game({{"Potion", 1}, {"Max Potion", 30}, {"Max Revive", 30}}, fainted);
        game.twice = true;
        const Result res = play(game, three);
        check("an item that stands too low", res.left.size() + res.given.size() == 3 && game.map, game);
    }
    {   //  Stop after the first: no tap comes after it.
        PretendGame game(bag_of(30, 0), fainted);
        game.stop_after = 1;
        const Result res = play(game, three);
        check("Stop", game.used_max == 1 && res.given.size() == 1 && res.left.size() == 2 && game.after_stop == 0, game);
    }
    {
        PretendGame game(bag_of(30, 0), fainted);
        game.no_answer = "(30 before";
        bool thrown = false;
        try{
            (void)play(game, three);
        }catch (const std::runtime_error&){
            thrown = true;
        }
        check("a phone that does not answer any more", thrown && game.used_max == 2, game);
    }
    {   //  The bot was stopped in the middle of it: what it comes across later is known by its colours and a word.
        for (const bool somebody : {true, false}){
            PretendGame game(bag_of(30, 0), somebody ? fainted : std::vector<Mon>());
            bool wrong = is_list(game, game.screenshot());  //  (the map)
            game.tap(884, 1985);
            wrong = wrong || is_list(game, game.screenshot());                              //  (the menu)
            game.tap(1311, 1653);
            wrong = wrong || is_list(game, game.screenshot());                              //  (the bag)
            game.drag(600, 1500, 600, 700);
            game.tap(600, 660 + 2 * 542 - 800);
            const cv::Mat list = game.screenshot();
            //  (what the start of the game and the other parts do with a card that is in their way)
            const std::optional<Cards::WayOut> out = Cards::way_out(list, game.lines(), [&](const cv::Mat& line){ return game.ocr_line(line, 1); }, true);
            wrong = wrong || (out.has_value() && Pretend::REVIVE_ALL_AT.contains(cv::Point(out->at.x, out->at.y)));
            check(QString("the list is known when it is come across (%1)").arg(somebody ? "REVIVE ALL" : "nobody"), !wrong && is_list(game, list), game);
            game.deaf = true;
            check("no word is read of it: then it is not known", !is_list(game, list), game);
            game.deaf = false;
            close_list(game, list);
            check("and it is closed", !is_list(game, game.screenshot()) && game.healed.empty(), game);
        }
    }
    {   //  Who waits: two ways through the bag for a lost fight, and each app on its own.
        const std::array<int, 3> party{3536, 3289, 3554};
        PretendGame game(bag_of(30, 0), fainted);
        Waiting waiting;
        const bool nobody = waiting.next("one").empty() && !waiting.lost("one", {0, 0, 0}) && waiting.next("one").empty();
        check("nobody waits before a fight is lost, or when no CP was read", nobody, game);
        const bool told = waiting.lost("one", party);
        const bool there = waiting.next("two").empty() && waiting.next("one") == three;
        Result half_way;
        half_way.given = {3536};
        half_way.left = {3289, 3554};
        waiting.done("one", half_way);
        const std::vector<int> second = waiting.next("one");
        waiting.done("one", half_way);
        check("the way through the bag is walked twice at most", told && there && second == half_way.left && waiting.next("one").empty(), game);
        (void)waiting.lost("one", party);
        (void)waiting.next("one");                          //  (the phone did not answer: nothing came of it)
        const bool again = waiting.next("one") == three && waiting.next("one").empty();
        check("also when the phone was gone", again, game);
        (void)waiting.lost("one", party);
        (void)waiting.lost("two", {500, 0, 0});
        const Result all = play(game, waiting.next("one"));
        waiting.done("one", all);
        check("and who has one does not wait any more", all.left.empty() && waiting.next("one").empty() && waiting.next("two") == std::vector<int>{500}, game);
        (void)waiting.lost("one", party);
        waiting.done("one", half_way);
        (void)waiting.lost("one", {2500, 3289, 2500});
        const bool both = sorted(waiting.next("one")) == std::vector<int>{2500, 2500, 3289, 3554};
        waiting.forget("one");
        check("another fight is lost while they wait", both && waiting.next("one").empty(), game);
        Result none;
        none.left = three;
        none.empty_bag = true;
        (void)waiting.lost("one", party);
        (void)waiting.next("one");
        waiting.done("one", none);
        check("with nothing in the bag nobody waits", waiting.next("one").empty(), game);
        Result seen;
        seen.given = {3536, 3554};
        seen.half = {3554};
        seen.left = {3289};
        seen.looked = true;
        (void)waiting.lost("one", party);
        (void)waiting.next("one");
        waiting.done("one", seen);
        check("nobody waits for one that is not in the list", waiting.next("one").empty() && seen.missed() == 0 && half_way.missed() == 2, game);
        check("the ones that have all their HP again", seen.whole() == std::vector<int>{3536} && half_way.whole() == std::vector<int>{3536} && none.whole().empty(), game);
    }
    {
        PretendGame game(bag_of(30, 0), fainted);
        const Result res = play(game, {});
        check("nobody to revive: the bag stays closed", game.told.isEmpty() && game.map && res.given.empty(), game);
    }
    if (failed == 0){
        report << QString("the Revives after a lost fight with Team GO Rocket go to the ones that fought, and to nobody else (%1 checks on a pretend game)").arg(played);
    }
    return failed;
}


}
}
}
}

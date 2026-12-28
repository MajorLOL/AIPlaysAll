/*  AIPlaysAll Pokemon GO Gifts (the gifts of the friends in the Pokémon GO bot: open the ones that wait and send one to every friend)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See AIPlaysAll_PokemonGoGifts.h.  What the Python code does is followed line by line, down to the order of the taps, the waits and the log lines.
 *
 */

#include <algorithm>
#include <cstdlib>
#include <set>
#include <string>
#include <opencv2/imgproc.hpp>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include "AIPlaysAll_PokemonGoGifts.h"
#include "AIPlaysAll_PokemonGoPy.h"
#include "AIPlaysAll_PokemonGoRepairs.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Gifts{

using Py::py_space;

namespace{

//  ---- numpy: a[start:stop] along an axis that is n long (a negative end counts from the other end; both are cut at the edges)
std::pair<int, int> cut(int n, int start, int stop){
    const auto one = [n](int i){
        if (i < 0){
            i += n;
        }
        return std::min(std::max(i, 0), n);
    };
    const int lo = one(start);
    const int hi = one(stop);
    return {lo, std::max(hi, lo)};
}

//  img[y0:y1, x0:x1] (nothing in it: an empty picture).
cv::Mat part(const cv::Mat& img, int y0, int y1, int x0, int x1){
    const std::pair<int, int> rows = cut(img.rows, y0, y1);
    const std::pair<int, int> cols = cut(img.cols, x0, x1);
    return img(cv::Range(rows.first, rows.second), cv::Range(cols.first, cols.second));
}

//  The pixels of a part of a picture that are pink (hue 140 - 172, saturation over s_min, value over v_min).
int count_pink(const cv::Mat& region, int s_min, int v_min){
    if (region.empty()){
        return 0;
    }
    cv::Mat hsv;
    cv::cvtColor(region, hsv, cv::COLOR_BGR2HSV);
    int count = 0;
    for (int r = 0; r < hsv.rows; r++){
        const cv::Vec3b* row = hsv.ptr<cv::Vec3b>(r);
        for (int c = 0; c < hsv.cols; c++){
            if (row[c][0] >= 140 && row[c][0] <= 172 && row[c][1] > s_min && row[c][2] > v_min){
                count++;
            }
        }
    }
    return count;
}


//  ---- the text of the friend list

//  The words that are no names (NOT_NAMES).
bool not_a_name(const QString& w){
    static const std::set<QString> NOT_NAMES = {
        "SENT", "CAUGHT", "GIFT", "GIFT!", "YOU", "TODAY", "YESTERDAY", "ONLINE", "FRIEND", "FRIENDS",
        "SEARCH", "INVITE", "HATCHED", "EVOLVED", "RAID", "NICKNAME", "LEVEL", "DAYS", "AGO",
        "REMOVE", "REMOTE", "TRADE", "BATTLE", "SETTINGS", "UNKNOWN", "TOTAL", "ACTIVITY"
    };
    return NOT_NAMES.count(w) != 0;
}

//  re.fullmatch(r"[A-Z0-9_]{lo,hi}", w)
bool name_like(const QString& w, int lo, int hi){
    if (w.size() < lo || w.size() > hi){
        return false;
    }
    for (const QChar c : w){
        const ushort u = c.unicode();
        if (!((u >= 'A' && u <= 'Z') || (u >= '0' && u <= '9') || u == '_')){
            return false;
        }
    }
    return true;
}
//  re.fullmatch(r"\d+", w) (for a word that has a letter or a digit at least: it is only asked of names)
bool all_digits(const QString& w){
    for (const QChar c : w){
        if (!c.isDigit()){
            return false;
        }
    }
    return true;
}

//  The place where the first of the time words of the friend list is in a text, nothing when there is none: TIME_WORDS.search(text).start() with
//  TIME_WORDS = (\d+\+?\s*DAYS?\s*AGO|YESTERDAY|TODAY|\d+\s*H(OURS?)?\s*AGO|JUST NOW).  Only where the match begins is wanted, so every way that the
//  expression could take is tried at every place, from the left.
qsizetype skip_space(const QString& t, qsizetype i){
    while (i < t.size() && py_space(t.at(i))){
        i++;
    }
    return i;
}
bool word_at(const QString& t, qsizetype i, const char* w){
    return t.mid(i, (qsizetype)std::char_traits<char>::length(w)) == QLatin1String(w);
}
bool ago_at(const QString& t, qsizetype i){
    return word_at(t, skip_space(t, i), "AGO");
}
bool days_ago_at(const QString& t, qsizetype i){                //  \d+\+?\s*DAYS?\s*AGO  (asked at a place inside the text only)
    if (!t.at(i).isDigit()){
        return false;
    }
    while (i < t.size() && t.at(i).isDigit()){
        i++;
    }
    if (i < t.size() && t.at(i) == QChar('+')){
        i++;
    }
    i = skip_space(t, i);
    if (!word_at(t, i, "DAY")){
        return false;
    }
    i += 3;
    if (word_at(t, i, "S") && ago_at(t, i + 1)){
        return true;
    }
    return ago_at(t, i);
}
bool hours_ago_at(const QString& t, qsizetype i){               //  \d+\s*H(OURS?)?\s*AGO  (asked at a place inside the text only)
    if (!t.at(i).isDigit()){
        return false;
    }
    while (i < t.size() && t.at(i).isDigit()){
        i++;
    }
    i = skip_space(t, i);
    if (!word_at(t, i, "H")){
        return false;
    }
    i += 1;
    if (word_at(t, i, "OUR")){
        if (word_at(t, i + 3, "S") && ago_at(t, i + 4)){
            return true;
        }
        if (ago_at(t, i + 3)){
            return true;
        }
    }
    return ago_at(t, i);
}
qsizetype time_word_start(const QString& text){
    for (qsizetype i = 0; i < text.size(); i++){
        if (days_ago_at(text, i) || word_at(text, i, "YESTERDAY") || word_at(text, i, "TODAY") || hours_ago_at(text, i) || word_at(text, i, "JUST NOW")){
            return i;
        }
    }
    return -1;
}

QJsonArray strings_of(const QJsonValue& value){
    QJsonArray out;
    for (const QJsonValue& v : value.toArray()){
        if (v.isString()){
            out.append(v);
        }
    }
    return out;
}
QStringList list_of(const QJsonValue& value){
    QStringList out;
    for (const QJsonValue& v : strings_of(value)){
        out << v.toString();
    }
    return out;
}

}


//  ---- the readers

bool sent_arrow(const cv::Mat& img, int y){
    const cv::Mat region = part(img, std::max(y + 90, 0), std::min(y + 200, CANVAS_H), 320, 420);
    if (region.empty()){
        return false;
    }
    cv::Mat hsv;
    cv::cvtColor(region, hsv, cv::COLOR_BGR2HSV);
    int count = 0;
    for (int r = 0; r < hsv.rows; r++){
        const cv::Vec3b* row = hsv.ptr<cv::Vec3b>(r);
        for (int c = 0; c < hsv.cols; c++){
            if (row[c][1] < 40 && row[c][2] > 95 && row[c][2] < 180){
                count++;
            }
        }
    }
    return count > 1200;
}

bool gift_icon(const cv::Mat& img, int y0, int y1){
    const cv::Mat region = part(img, std::max(y0, 0), std::min(y1, CANVAS_H), 450, 900);
    return !region.empty() && count_pink(region, 120, 140) > 1500;
}

std::vector<Friend> parse_friends(const Nav::Lines& lines, const cv::Mat* img){
    //  the rows: (index of the line, the word that is the name)
    std::vector<std::pair<size_t, Nav::Word>> rows;
    for (size_t i = 0; i < lines.size(); i++){
        const Nav::Line& line = lines[i];
        const QString& text = line.text;
        std::optional<Nav::Word> name;
        const qsizetype start = time_word_start(text);
        if (start >= 0){                                            //  "Name   2+ days ago"
            for (const Nav::Word& w : line.words){
                if (text.indexOf(w.text) < start && name_like(w.text, 3, 15) && !not_a_name(w.text)){
                    name = w;                                       //  (the last one that fits)
                }
            }
        }
        if (!name.has_value()){                                     //  "Name" with "Name caught X!" / "Name sent you a Gift!" below
            for (const Nav::Word& w : line.words){
                if (!(name_like(w.text, 4, 15) && !not_a_name(w.text) && !all_digits(w.text))){
                    continue;
                }
                bool below = false;
                for (size_t k = i + 1; k < std::min(i + 4, lines.size()) && !below; k++){
                    const int dy = lines[k].y - line.y;
                    if (0 < dy && dy < 500 && (lines[k].text.startsWith(w.text) || (QString(" ") + lines[k].text + " ").contains(QString(" ") + w.text + " "))){
                        below = true;
                    }
                }
                if (below){
                    name = w;
                    break;
                }
            }
        }
        if (name.has_value() && !(!rows.empty() && rows.back().second.text == name->text)){
            rows.push_back({i, *name});
        }
    }
    std::vector<Friend> friends;
    for (size_t k = 0; k < rows.size(); k++){
        const Nav::Word& name = rows[k].second;
        const int y = name.y;
        const int y_next = k + 1 < rows.size() ? rows[k + 1].second.y : y + 520;
        bool gift = false;
        for (const Nav::Line& line : lines){
            if (y < line.y && line.y < y_next && (line.text.contains("SENT YOU") || line.text.contains("GIFT!"))){
                gift = true;
                break;
            }
        }
        if (!gift && img != nullptr){
            gift = gift_icon(*img, y, std::min(y_next, y + 520));
        }
        Friend f;
        f.name = name.text;
        f.x = name.x;
        f.y = y;
        f.gift = gift;
        f.arrow = img != nullptr && sent_arrow(*img, y);
        friends.push_back(f);
    }
    return friends;
}

bool is_gift_screen(const cv::Mat& img){
    return count_pink(part(img, 150, 900, 400, 1400), 120, 120) > 40000;
}

bool has_sticker_button(Loop::Host& host, const cv::Mat& img){
    return Start::ocr_text(host, img, 1480, 1680).contains("STICKER");
}

namespace{

std::optional<Button> pill_button(const cv::Mat& img){
    const std::optional<Start::Found> found = Start::find_pill_button(img);
    if (!found.has_value()){
        return std::nullopt;
    }
    return Button{found->x, found->y, found->area};
}

}

std::optional<Button> send_button(Loop::Host& host, const cv::Mat& img){
    if (has_sticker_button(host, img)){
        return Button{SEND_BTN.x, SEND_BTN.y, std::nullopt};
    }
    return pill_button(img);
}

bool is_friend_list(Loop::Host& host, const cv::Mat& img){
    const QString top = Start::ocr_text(host, img, 0, 420);
    return top.contains("FRIENDS") && (top.contains("SOCIAL") || (top + " ").contains("ME ") || top.contains("PARTY"));
}

bool shows_friend_list(const Nav::Lines& lines){
    static const std::set<QString> TABS{"ME", "FRIENDS", "SOCIAL", "PARTY"};
    std::set<QString> read;
    for (const Nav::Line& line : lines){
        for (const Nav::Word& w : line.words){
            if (w.y < 420 && TABS.count(w.text) != 0){
                read.insert(w.text);
            }
        }
    }
    return read.size() >= 2;
}

bool same_list(const cv::Mat& a, const cv::Mat& b){
    const auto texts = [](const cv::Mat& img){
        const cv::Mat region = img.empty() ? cv::Mat() : part(img, 380, 1750, 480, 1640);
        cv::Mat grey;
        if (!region.empty()){
            cv::cvtColor(region, grey, cv::COLOR_BGR2GRAY);
            cv::resize(grey, grey, cv::Size(), 1.0 / 8, 1.0 / 8, cv::INTER_AREA);
        }
        return grey;
    };
    const cv::Mat one = texts(a);
    const cv::Mat other = texts(b);
    if (one.empty() || one.size() != other.size()){
        return false;
    }
    cv::Mat differs;
    cv::absdiff(one, other, differs);
    return cv::countNonZero(differs > 24) < SAME_LIST * (double)differs.total();
}

bool any_text(const Nav::Lines& lines, const QStringList& needles){
    for (const Nav::Line& line : lines){
        bool all = true;
        for (const QString& n : needles){
            if (!line.text.contains(n)){
                all = false;
                break;
            }
        }
        if (all){
            return true;
        }
    }
    return false;
}


//  ---- the memory of the day

QJsonObject state_json(const State& state){
    QJsonObject o{
        {"day", state.day},
        {"sent", QJsonArray::fromStringList(state.sent)},
        {"opened", QJsonArray::fromStringList(state.opened)},
        {"open_blocked", state.open_blocked},
        {"send_blocked", state.send_blocked},
    };
    if (state.scrolled > 0){
        o.insert("scrolled", state.scrolled);
    }
    if (!state.failed.isEmpty()){
        o.insert("failed", QJsonArray::fromStringList(state.failed));
    }
    return o;
}

QString state_file(Host& host){
    const QString package = host.package();
    if (package == "com.nianticlabs.pokemongo"){
        return "gifts_state.json";
    }
    return "gifts_state_" + package.section('.', -1) + ".json";
}

State load_gift_state(Host& host){
    State st;
    st.day = host.today();
    const std::optional<QByteArray> raw = host.gift_state_read(state_file(host));
    if (raw.has_value()){
        const QJsonObject o = QJsonDocument::fromJson(*raw).object();   //  (empty when it is no JSON, or no object)
        st.scrolled = std::min(std::max(o.value("scrolled").toInt(), 0), SCROLLS_MAX);     //  (this one also from another day)
        if (o.value("day").isString() && o.value("day").toString() == st.day){
            st.sent = list_of(o.value("sent"));
            st.opened = list_of(o.value("opened"));
            st.failed = list_of(o.value("failed"));     //  (forgotten the next day)
            st.open_blocked = o.value("open_blocked").toBool();
            st.send_blocked = o.value("send_blocked").toBool();
        }
    }
    return st;
}

void save_gift_state(Host& host, const State& state){
    host.gift_state_write(state_file(host), QJsonDocument(state_json(state)).toJson(QJsonDocument::Compact));
}


//  ---- the visits

bool back_to_list(Host& host){
    bool go_back = true;
    for (int k = 0; k < 3; k++){
        if (go_back){
            host.back();
        }
        host.sleep(2.5);
        const cv::Mat img = host.screenshot();
        if (is_friend_list(host, img)){
            return true;
        }
        if (host.on_map(img)){                          //  one BACK too many: from here BACK only asks 'Do you want to exit Pokémon GO?'
            return false;
        }
        go_back = !host.repaired(img, Repair::IN_MENUS);    //  (a card that a repair took away: perhaps the list was behind it)
    }
    return false;
}

namespace{

//  The y of the first word of the lines that is SEND or begins with TRADE: the label of the buttons below the gift icon of the profile.
std::optional<int> label_y(const Nav::Lines& lines){
    for (const Nav::Line& line : lines){
        for (const Nav::Word& w : line.words){
            if (w.text == "SEND" || w.text.startsWith("TRADE")){
                return w.y;
            }
        }
    }
    return std::nullopt;
}

}

bool is_friendship_screen(const Nav::Lines& lines){
    bool trade = false;
    bool send = false;
    for (const Nav::Line& line : lines){
        for (const Nav::Word& w : line.words){
            if (w.text == "BONUS"){
                return true;
            }
            trade |= w.text.startsWith("TRADE") && w.x < FRIENDSHIP_TRADE_X;
            send |= w.text == "SEND";
        }
    }
    return trade && !send;
}

bool is_profile_top(const Nav::Lines& lines, const QString& name){
    bool named = false;
    bool level = false;
    for (const Nav::Line& line : lines){
        for (const Nav::Word& w : line.words){
            named |= w.x < 1000 && w.y > 150 && w.y < 550 && Nav::similarity(w.text, name) >= 0.75;
            level |= w.x < 700 && w.y > 1800 && w.text == "LEVEL";
        }
    }
    return named && level;
}

bool is_profile(const Nav::Lines& lines, const QString& name){
    if (is_friendship_screen(lines)){
        return false;
    }
    if (is_profile_top(lines, name) || any_text(lines, {"SEND", "GIFT"})){
        return true;
    }
    for (const Nav::Line& line : lines){
        for (const Nav::Word& w : line.words){
            if (w.text == "FRIENDSHIP" || (w.text == "LEVEL" && w.x > FRIENDSHIP_LEVEL_X)){
                return true;
            }
        }
    }
    return false;
}

int profile_swipe_y(const Nav::Lines& lines, int y){
    std::optional<int> fy;
    for (const Nav::Line& line : lines){
        for (const Nav::Word& w : line.words){
            if (w.text == "FRIENDSHIP"){
                fy = w.y;
                break;
            }
        }
        if (fy.has_value()){
            break;
        }
    }
    if (!fy.has_value() || y < *fy - FRIENDSHIP_ROW_ABOVE || y > *fy + FRIENDSHIP_ROW_BELOW){
        return y;
    }
    const int above = *fy - FRIENDSHIP_ROW_ABOVE - FRIENDSHIP_ROW_GAP;
    return above >= FRIENDSHIP_SWIPE_MIN_Y ? above : *fy + FRIENDSHIP_ROW_BELOW + FRIENDSHIP_ROW_GAP;
}

//  The profile that opened is that of `name` (build 0.3.0.6: a tap on the last row opened another friend).  The name stands
//  at the top left ('CrypticAura & Solgaleo'); nothing read there is no reason to doubt the tap.
bool profile_name_ok(Host& host, const cv::Mat& img, const QString& name){
    static const std::set<QString> PROFILE_WORDS{"SEND", "GIFT", "TRADE", "BATTLE", "LEVEL", "FRIENDSHIP", "TOTAL", "ACTIVITY", "REMOVE", "FRIEND"};
    bool any = false;
    for (const Nav::Line& line : host.ocr_lines(img, 150, 550)){
        for (const Nav::Word& w : line.words){
            if (w.x < 1000 && name_like(w.text, 4, 15) && PROFILE_WORDS.count(w.text) == 0){
                any = true;
                if (Nav::similarity(w.text, name) >= 0.75){
                    return true;
                }
            }
        }
    }
    return !any;
}

namespace{

//  Is the gift of a friend on the screen?  The green button of a gift says so, or a lot of pink: but not when the text is that of the profile, because an
//  outfit or a buddy can be pink too.
bool gift_shown(Host& host, const cv::Mat& img, const Friend& f){
    const bool pink = is_gift_screen(img);
    if (!pink && !f.gift){
        return false;
    }
    return pill_button(img).has_value() || (pink && !is_profile(host.ocr_lines(img), f.name));
}

}

bool visit_friend(Host& host, const Friend& f, bool want_open, bool want_send, State& state){
    const QString& name = f.name;
    if (f.y > FRIEND_LAST_Y){                           //  (the last row: its name can stand right next to the X button)
        host.tap(FRIEND_AVATAR_X, f.y + FRIEND_AVATAR_DY);
    }else{
        host.tap(f.x, f.y);
    }
    host.sleep(3.5);
    cv::Mat img = host.screenshot();
    bool gift = gift_shown(host, img, f);               //  tapping a friend with a gift opens the gift
    if (f.gift && !gift){                               //  not (yet): a slow phone gets a second look
        host.sleep(GIFT_LOOK_AGAIN);
        img = host.screenshot();
        gift = gift_shown(host, img, f);
    }
    if (!gift && is_gift_screen(img)){
        host.save_picture("g_gift_pink.png", img);
        host.log("gifts: the profile of " + name + " is as pink as a gift, but it is the profile");
    }
    if (!gift && !profile_name_ok(host, img, name)){
        host.save_picture("g_friend_wrong.png", img);
        if (is_friend_list(host, img)){
            host.log("gifts: the tap on " + name + " opened nothing");
            return true;
        }
        host.log("gifts: tapped " + name + " but another profile opened - going back");
        back_to_list(host);
        return true;
    }
    //  The list showed a gift that is not there.  (Until 24 December 2026 the profile was closed then, as if it were a gift, and the BACK after that
    //  closed the friend list: 'lost the friend list', in 19 of the 92 rounds of the daily runs in the logs.)
    const bool as_listed = gift || !f.gift;
    if (!as_listed){
        host.log(QString("gifts: the list showed a gift from %1, but the profile opened - no gift to open").arg(name));
    }

    bool message_closed = false;                        //  a message over the gift (the bag is full, the limit of the day) was closed
    bool tapped = false;                                //  the last thing that was done is a tap in the middle of the screen
    cv::Mat closed;                                     //  the gift that was closed with BACK, as it was on the screen
    const auto went_wrong = [&]{
        if (!state.failed.contains(name)){
            state.failed << name;
        }
    };
    if (gift){
        std::optional<Button> btn = pill_button(img);
        if (!btn.has_value() && is_gift_screen(img)){
            btn = Button{OPEN_BTN.x, OPEN_BTN.y, std::nullopt};
        }
        const Card card = want_open && btn.has_value() ? host.gift_card(img, name, *btn) : Card::LEAVE;
        if (card == Card::LOST){
            went_wrong();
            closed = img;
        }else if (card == Card::OPEN){
            host.tap(btn->x, btn->y);                   //  OPEN
            host.sleep(6);
            img = host.screenshot();
            host.save_picture("g_gift_opened.png", img);
            Nav::Lines lines = host.ocr_lines(img);
            if (is_gift_screen(img) && !any_text(lines, {"LIMIT"}) && !any_text(lines, {"BAG", "FULL"}) && (pill_button(img).has_value() || !is_profile(lines, name))){
                host.save_picture("g_gift_not_opened.png", img);   //  (a name of its own: the next gift writes g_gift_opened.png again)
                host.log(QString("gifts: tapped OPEN for %1 but the gift screen is still open").arg(name));
                went_wrong();
                closed = img;
                host.back();
                host.sleep(2);
            }else if (any_text(lines, {"BAG", "FULL"})){  //  (build 0.3.0.32: this blocked the whole day, also after the bag had room)
                host.log("gifts: the bag is full - no more opening in this round (the next round tries again)");
                state.bag_full_round = true;
                message_closed = true;
                host.back();
                host.sleep(2);
            }else if (any_text(lines, {"MAXIMUM"}) || any_text(lines, {"LIMIT"})){
                host.log("gift limit reached - no more opening today");
                state.open_blocked = true;
                message_closed = true;
                host.back();
                host.sleep(2);
            }else{
                state.opened << name;
                host.log(QString::fromUtf8("gift from %1 opened ✔").arg(name));
                //  Skip the item overview when it is still there, and leave the profile alone.  (10 to 23 December 2026: the profile was back
                //  already, and after these taps the page of the friendship level was open, whenever there was a gift to send as well.)
                //  So look again before every tap.  (To 27 December the two taps came one after the other when the name or the level of the friend
                //  could not be read on that one picture, and opened that page in 12 of 55 visits.)
                for (int k = 0; k < OVERVIEW_TAPS && !is_profile(lines, name); k++){
                    img = host.screenshot();
                    lines = host.ocr_lines(img);
                    if (is_profile(lines, name) || is_friendship_screen(lines)){
                        break;
                    }
                    host.save_picture("g_gift_overview.png", img);
                    host.tap(CENTER.x, CENTER.y);
                    host.sleep(2);
                    tapped = true;
                }
            }
        }else{
            closed = img;
            host.back();                                //  do not open: close the gift screen
            host.sleep(2.5);
        }
    }

    if (want_send){
        //  scroll the profile down to the SEND GIFT / TRADE buttons in small, slow steps (a fast swipe flings the page too far); on the empty
        //  right side: a drag on the trainer only rotates the avatar
        Nav::Lines lines;
        bool found = false;
        for (int k = 0; k < PROFILE_LOOKS; k++){
            img = host.screenshot();
            if (message_closed && is_gift_screen(img)){ //  under the message the gift was still open, in front of the profile: close it too
                //  (5 to 23 December 2026: after such a message the label was never found, 9 of 9 times, about a minute each.)
                message_closed = false;
                host.back();
                host.sleep(2.5);
                continue;
            }
            lines = host.ocr_lines(img, 0, 2208);
            if (shows_friend_list(lines)){              //  nothing is in front of the list (any more): no BACK, that closes it
                host.log(QString("gifts: the friend list is there already - no gift sent to %1").arg(name));
                if (!closed.empty()){
                    host.save_picture("g_gift_closed.png", closed);
                    went_wrong();
                }
                save_gift_state(host, state);
                return as_listed;
            }
            if (is_friendship_screen(lines)){           //  a scroll (or a tap) opened the friendship level: close it, scroll again
                host.save_picture("g_friendship_level.png", img);
                host.log(QString(tapped ? "gifts: the tap to skip what was in the gift opened the friendship level of %1 - closing it"
                    : "gifts: the friendship level of %1 opened instead of scrolling - closing it").arg(name));
                tapped = false;
                host.back();
                host.sleep(2);
                continue;
            }
            tapped = false;
            const std::optional<int> by = label_y(lines);
            if (by.has_value() && *by < 450){           //  buttons too high (icon cut off): scroll back up
                const int y = profile_swipe_y(lines, 900);
                host.swipe(1550, y, 1550, y + 400, 1000);
                host.sleep(2);
                continue;
            }
            if (by.has_value() || any_text(lines, {"GIFT", "SENT"})){
                found = true;
                break;
            }
            const int y = profile_swipe_y(lines, 1700);
            host.swipe(1550, y, 1550, y - 500, 1000);
            host.sleep(2);
        }
        if (!found){
            host.log(QString("gifts: SEND GIFT button not found on the profile of %1").arg(name));
            if (is_friendship_screen(lines)){           //  (its TRADE is no label of the profile)
                lines.clear();
            }
        }
        host.save_picture("g_friend_profile.png", img);
        if (any_text(lines, {"GIFT", "SENT"})){
            state.sent << name;
        }else{
            std::optional<Point> target;
            for (const Nav::Line& line : lines){
                for (const Nav::Word& w : line.words){
                    if (w.text == "SEND" || w.text.startsWith("TRADE")){
                        target = Point{336, w.y - 140};     //  icon above the SEND GIFT label (left column)
                        break;
                    }
                }
                if (target.has_value()){
                    break;
                }
            }
            bool near_remove = false;
            if (target.has_value()){
                for (const Nav::Line& line : lines){
                    if (line.text.contains("REMOVE") && std::abs(line.y - target->y) < 300){
                        near_remove = true;
                        break;
                    }
                }
            }
            bool sendable = false;
            if (target.has_value()){
                //  coloured gift icon = you can send; grey icon = already sent today / not possible
                const int tx = target->x;
                const int ty = target->y;
                const cv::Mat icon = part(img, std::max(ty - 120, 0), ty + 110, std::max(tx - 136, 0), tx + 134);
                sendable = count_pink(icon, 100, 120) > 1500;
                if (!sendable){
                    host.log(QString("cannot send a gift to %1 right now (icon grey) - skipping today").arg(name));
                    state.sent << name;
                }
            }
            if (target.has_value() && sendable && !near_remove){
                host.tap(target->x, target->y);
                host.sleep(3);
                img = host.screenshot();
                Nav::Lines shown = host.ocr_lines(img, 150, 500);
                if (any_text(shown, {"WHICH", "GIFT"})){
                    host.sleep(2);                      //  let the gift list finish its animation
                    std::optional<Button> btn;
                    int touch = 0;
                    for (const Point& spot : GIFT_SPOTS){   //  postcard, bow, place name of the first gift
                        touch++;
                        host.tap_press(spot.x, spot.y, GIFT_PRESS_MS);
                        host.sleep(3);
                        //  Look twice before the next touch: a gift that is slow to open would get it.  (13 to 23 December 2026: 20 of 59
                        //  gifts were not sent, most of them while the phone was slow; the picture of the last one shows the list still open.)
                        for (int look = 1; look <= GIFT_LOOKS && !btn.has_value(); look++){
                            if (look > 1){
                                host.sleep(GIFT_LOOK_AGAIN);
                            }
                            img = host.screenshot();
                            btn = send_button(host, img);
                        }
                        if (btn.has_value()){
                            break;
                        }
                        host.save_picture(QString("g_gift_select%1.png").arg(touch), img);     //  (one for each touch: they show what it did)
                    }
                    if (!btn.has_value()){
                        host.save_picture("g_send_nobutton.png", img);
                        host.log(QString("gifts: SEND button not found for %1").arg(name));
                        host.back();
                        host.sleep(2);
                    }else{
                        host.tap(btn->x, btn->y);       //  SEND
                        host.sleep(6);
                        img = host.screenshot();
                        if (has_sticker_button(host, img)){
                            host.save_picture("g_send_stuck.png", img);
                            host.log(QString("gifts: tapped SEND for %1 but the send screen is still open").arg(name));
                            host.back();
                            host.sleep(2);
                        }else{
                            state.sent << name;
                            host.log(QString::fromUtf8("gift sent to %1 ✔").arg(name));
                        }
                    }
                }else{
                    host.save_picture("g_send_failed.png", img);
                    const Nav::Lines full = host.ocr_lines(img);
                    if (any_text(full, {"NO", "GIFT"}) || any_text(full, {"DON'T HAVE"})){
                        host.log("no gifts left to send - stopping for today");
                        state.send_blocked = true;
                    }else{
                        host.log(QString("could not send a gift to %1 (already sent today?)").arg(name));
                        state.sent << name;             //  do not retry this friend today
                    }
                    host.back();
                    host.sleep(2);
                }
            }
        }
    }
    save_gift_state(host, state);
    if (want_send || closed.empty() || !is_friend_list(host, host.screenshot())){      //  (it is there already when it was no gift that was closed)
        back_to_list(host);
    }
    return as_listed;
}

namespace{

//  Scrolls the friend list down: two to three friends.
void scroll_list(Host& host){
    host.swipe(884, 1800, 884, 900, 700);
}

}

cv::Mat open_friend_list(Host& host){
    host.tap(AVATAR.x, AVATAR.y);
    host.sleep(3);
    host.tap(FRIENDS_TAB.x, FRIENDS_TAB.y);
    host.sleep(3);
    cv::Mat img = host.screenshot();
    if (!is_friend_list(host, img)){
        //  The tap on FRIENDS did not come through: the profile opened on SOCIAL with the card of the Weekly Challenge over it
        //  (close the card), or the profile did not open at all (open it again).
        if (host.on_map(img)){
            host.log("gifts: the profile did not open - trying once more");
            host.tap(AVATAR.x, AVATAR.y);
            host.sleep(3);
        }else if (Start::weekly_challenge(host, img)){
            host.log("gifts: the Weekly Challenge card is in front - closing it");
            host.tap(Start::WEEKLY_CLOSE_BTN.x, Start::WEEKLY_CLOSE_BTN.y);
            host.sleep(2);
        }
        host.tap(FRIENDS_TAB.x, FRIENDS_TAB.y);
        host.sleep(3);
        img = host.screenshot();
    }
    return img;
}

namespace{

//  What is on the screen, for the log: the map, or the first words that can be read.
QString seen_on_screen(Host& host, const cv::Mat& img){
    if (host.on_map(img)){
        return "the map";
    }
    QStringList texts;
    for (const Nav::Line& line : host.ocr_lines(img)){
        texts << line.text;
    }
    const QString text = texts.join(" / ").left(120);
    return text.isEmpty() ? QString("nothing that can be read") : "'" + text + "'";
}

}

int next_start(int start, int scrolled, bool ended, const std::optional<int>& full_at, bool opened){
    if (full_at.has_value() && (start == 0 || opened || *full_at > start)){
        return *full_at;
    }
    return ended ? 0 : scrolled;
}

Round gifts_round(Host& host, bool stop_when_full){
    Round out;
    State state = load_gift_state(host);
    const bool want_open = host.wanted("gifts_open") && !state.open_blocked;
    const bool want_send = host.wanted("gifts_send") && !state.send_blocked;
    if (!(want_open || want_send)){
        return out;
    }
    host.log("gifts: checking friend list");
    cv::Mat img = open_friend_list(host);
    host.save_picture("g_gifts_start.png", img);
    if (!is_friend_list(host, img)){
        host.save_picture("g_gifts_not_found.png", img);        //  (a name of its own: the next try writes g_gifts_start.png again)
        host.log("gifts: friend list not found - aborting (see debug/g_gifts_not_found.png)");
        for (int k = 0; k < 3; k++){
            host.back();
            host.sleep(2);
        }
        out.failed = true;
        return out;
    }
    int scrolled = 0;                                   //  how far down the list it is
    const auto go_down_to = [&](int place){
        while (scrolled < place - 1){                   //  (one less: the last screen that was read then)
            scroll_list(host);
            host.sleep(SCROLL_ON);
            scrolled++;
        }
    };
    if (state.scrolled > 1){
        host.log(QString("gifts: going on where the last round stopped, %1 scrolls down the list").arg(state.scrolled));
        go_down_to(state.scrolled);
    }
    const qsizetype opened_before = state.opened.size();
    std::optional<int> full_at;                         //  how far down the bag got full
    bool ended = false;
    std::set<QString> seen;
    int idle_scrolls = 0;                               //  so many looks in a row gave no new name
    int still = 0;                                      //  so many swipes in a row did not move the list
    cv::Mat before;                                     //  the list before the scroll that was just made (nothing: a visit came after it)
    cv::Mat no_name;                                    //  the list after a scroll that gave no new name (nothing: no such list, or it is kept already)
    bool no_name_kept = false;
    QString last = "opening it";                        //  what was done last, for the log
    QString visited;                                    //  the friend who was visited just now (nobody: something else came after it)
    bool opened_again = false;
    bool at_map = false;                                //  the list closed, and the map is on the screen: no BACK there
    for (int look = 0; look < ROUND_LOOKS; look++){
        img = host.screenshot();
        if (!is_friend_list(host, img)){                //  e.g. still on a profile: go back first
            if (host.on_map(img) || !back_to_list(host)){
                host.save_picture("g_gifts_lost.png", img);
                host.log(QString("gifts: the friend list is gone after %1 - on the screen: %2 (see debug/g_gifts_lost.png)").arg(last, seen_on_screen(host, img)));
                if (!visited.isEmpty() && !state.failed.contains(visited)){
                    state.failed << visited;
                    save_gift_state(host, state);
                }
                bool back = false;
                at_map = host.on_map(host.screenshot());
                if (at_map && !opened_again){           //  open it once more, for the friends that are left
                    opened_again = true;
                    at_map = false;
                    back = is_friend_list(host, open_friend_list(host));
                }
                if (!back){
                    host.log("gifts: lost the friend list - aborting");
                    ended = scrolled <= state.scrolled; //  the next round goes on where it was lost; at the top when it got no further than its start
                    out.failed = true;
                    break;
                }
                host.log("gifts: the friend list is open again - going on");
                const int place = scrolled;
                scrolled = 0;
                go_down_to(place);
                before.release();
            }
            img = host.screenshot();
        }
        const std::vector<Friend> friends = parse_friends(host.ocr_lines(img, 380, 2050), &img);
        std::optional<Friend> todo;
        bool todo_open = false;
        bool todo_send = false;
        bool new_names = false;
        for (const Friend& f : friends){
            if (seen.count(f.name) != 0){
                continue;
            }
            seen.insert(f.name);
            new_names = true;
            const bool o = want_open && !state.open_blocked && !state.bag_full_round && f.gift;
            //  a friend with an unopened gift is only visited when opening is on (tapping that friend always opens the gift screen first)
            const bool snd = want_send && !state.send_blocked && !state.sent.contains(f.name) && !f.arrow && (!f.gift || o);
            if (want_send && f.arrow && !o){
                host.log(QString("gifts: %1 already has a gift from you (arrow) - not visiting").arg(f.name));
            }
            if ((o || snd) && state.failed.contains(f.name)){
                host.log(QString("gifts: it went wrong with %1 today already - not visiting").arg(f.name));
                continue;
            }
            if (o || snd){
                todo = f;
                todo_open = o;
                todo_send = snd;
                break;
            }
        }
        if (todo.has_value()){
            idle_scrolls = 0;
            still = 0;
            const cv::Mat list = img;
            if (!visit_friend(host, *todo, todo_open, todo_send, state)){
                host.save_picture("g_gift_none.png", list);     //  (the list that showed a gift: which icon or line was it?)
            }
            visited = todo->name;
            last = "the visit to " + visited;
            before.release();                           //  (the next look is at the same friends: that it gives no new name says nothing)
            if (state.bag_full_round){
                if (!full_at.has_value()){
                    full_at = scrolled;
                }
                //  The next round does all of what is left from here on; or nothing is left to do at all, because no gifts are sent.
                if (stop_when_full || !want_send || state.send_blocked){
                    break;
                }
            }
            continue;
        }
        //  only stop when scrolling does not move the list any more (the end of it): twice, because one swipe can do nothing halfway down the list too
        const bool moved = !same_list(before, img);
        idle_scrolls = new_names ? 0 : idle_scrolls + 1;
        still = moved || new_names ? 0 : still + 1;
        if (still > 1 || idle_scrolls > NO_NAME_LOOKS){
            if (still <= 1){
                host.log(QString("gifts: no new name in %1 looks at the friend list - stopping here").arg(idle_scrolls));
            }
            ended = true;                               //  (the next round starts at the top)
            break;
        }
        if (!no_name.empty() && moved){                 //  the list went on after it, so there are friends on it whose names cannot be read
            host.save_picture("g_gifts_no_name.png", no_name);
            host.log("gifts: a part of the friend list gave no new name - going on (see debug/g_gifts_no_name.png)");
            no_name.release();
            no_name_kept = true;
        }
        if (!new_names && moved && !before.empty() && !no_name_kept){
            no_name = img;
        }
        before = img;
        scroll_list(host);
        host.sleep(2);
        scrolled++;
        last = "a scroll";
        visited.clear();
    }
    if (seen.empty() && !out.failed){                   //  the list opened, but not one friend was read on it: 5 of the 92 rounds in the logs
        host.log("gifts: not one friend was read on the list (see debug/g_gifts_start.png)");  //  until 24 December 2026, and other rounds of those days read plenty
        out.failed = true;
        ended = false;                                  //  the next round starts a little higher: names that cannot be read do not hold it here for good
        scrolled = std::max(state.scrolled - NO_NAME_LOOKS, 0);
    }
    const int next = next_start(state.scrolled, scrolled, ended, full_at, state.opened.size() > opened_before);
    if (next != state.scrolled){
        if (next > 0){
            host.log(QString("gifts: the list goes on - the next round starts %1 scrolls down").arg(next));
        }
        state.scrolled = next;
        save_gift_state(host, state);
    }
    host.log(QString("gifts: done (today: %1 opened, %2 sent)").arg(state.opened.size()).arg(state.sent.size()));
    try{
        for (int k = 0; !at_map && k < 4; k++){         //  back to the map
            host.back();
            host.sleep(2.5);
            if (host.on_map(host.screenshot())){
                break;
            }
        }
    }catch (const Flow::Interrupted&){
        throw;
    }catch (const std::exception& e){                   //  (the round is over: this does not make it one that has to come again)
        host.log(QString("gifts: on the way back to the map: error ") + QString::fromUtf8(e.what()));
    }
    out.bag_full = state.bag_full_round;
    return out;
}

bool rounds(const std::function<Round(bool stop_when_full)>& round, const std::function<int()>& clean_bag, bool cleaning){
    int left = cleaning ? CLEANED_ROUNDS : 0;           //  so many clean-ups may come yet
    while (true){
        const bool stop_when_full = left > 0;
        const Round last = round(stop_when_full);
        if (!(last.bag_full && stop_when_full)){
            return !last.failed;
        }
        left = clean_bag() > 0 ? left - 1 : 0;
    }
}


}
}
}
}

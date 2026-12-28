/*  AIPlaysAll Pokemon GO Vivillon (friends from the part of the world that gives a pattern of Vivillon, and their postcards)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See the header.
 *
 */

#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>
#include <opencv2/imgproc.hpp>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include "AIPlaysAll_PokemonGoVivillon.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Vivillon{


//  ---- the friend codes

Codes read_codes(const QString& text){
    //  Groups of four digits, on one line, with next to nothing between them.
    static const QRegularExpression NUMBER(QString::fromUtf8("(?<![0-9])[0-9]{4}(?:[ \\t\\x{00A0}._\\-\\x{2013}]{0,3}[0-9]{4})*(?![0-9])"));
    static const QRegularExpression NO_DIGIT("[^0-9]");

    struct Row{
        QString rest;                       //  the line without its codes
        std::vector<QString> digits;
    };
    Codes out;
    std::set<QString> seen;
    const auto add = [&](const QString& digits, const QString& around){
        if (seen.insert(digits).second){
            out.codes.push_back(Code{digits, place_in_text(around), patterns_in_text(around)});
        }
    };
    const auto finish = [&](std::vector<Row>& block){
        size_t codes = 0;
        QStringList all;
        for (const Row& row : block){
            codes += row.digits.size();
            all << row.rest;
        }
        //  In a block with one code all of it is about that code.  In a longer one the lines after a code are about it when a code comes first, and else
        //  the lines before it.
        const bool first = !block.empty() && !block.front().digits.empty();
        for (size_t i = 0; i < block.size(); i++){
            for (const QString& digits : block[i].digits){
                QString around = block[i].rest;
                if (codes == 1){
                    around = all.join('\n');
                }else if (block[i].digits.size() == 1 && place_in_text(around).country.isEmpty()){
                    QStringList lines{around};
                    for (size_t k = first ? i + 1 : i - 1; k < block.size() && block[k].digits.empty(); k += first ? 1 : (size_t)-1){
                        lines << block[k].rest;     //  (k goes past 0 to a number that is larger than the size)
                    }
                    around = lines.join('\n');
                }
                add(digits, around);
            }
        }
        block.clear();
    };

    std::vector<Row> block;
    for (const QString& line : text.split('\n')){
        if (line.trimmed().isEmpty()){
            finish(block);
            continue;
        }
        Row row;
        qsizetype from = 0;
        QRegularExpressionMatchIterator it = NUMBER.globalMatch(line);
        while (it.hasNext()){
            const QRegularExpressionMatch match = it.next();
            const QString digits = match.captured().remove(NO_DIGIT);
            if (digits.size() < CODE_DIGITS){               //  a year, a level
                continue;
            }
            row.rest += line.mid(from, match.capturedStart() - from) + " ";
            from = match.capturedEnd();
            if (digits.size() % CODE_DIGITS != 0){          //  sixteen digits are on a bank card
                out.odd++;
                continue;
            }
            for (qsizetype i = 0; i < digits.size(); i += CODE_DIGITS){
                row.digits.push_back(digits.mid(i, CODE_DIGITS));
            }
        }
        row.rest += line.mid(from);
        block.push_back(row);
    }
    finish(block);
    return out;
}

Fit fit(const Code& code, size_t pattern){
    const Fit by_place = fit(code.place, pattern);
    const bool named = (code.named & bit(pattern)) != 0;
    if (!named){
        return by_place;
    }
    //  'Ocean' next to a country where a part gives it: that part.  Next to no country it can also be what this player looks for.
    return by_place == Fit::PART || by_place == Fit::MAYBE ? Fit::YES : by_place == Fit::UNKNOWN ? Fit::MAYBE : by_place;
}

std::vector<Code> chosen(const std::vector<Code>& codes, size_t pattern, bool unknown){
    std::vector<Code> out;
    for (const Fit wanted : {Fit::YES, Fit::MAYBE, Fit::UNKNOWN}){
        if (wanted == Fit::UNKNOWN && !unknown){
            continue;
        }
        for (const Code& code : codes){
            if (fit(code, pattern) == wanted){
                out.push_back(code);
            }
        }
    }
    return out;
}

QString shown(const QString& digits){
    return "...." + digits.right(4);
}


//  ---- what is remembered

QJsonObject to_json(const Memory& memory){
    QJsonObject asked, friends, pinned;
    for (const auto& [code, what] : memory.asked){
        asked[code] = what;
    }
    for (const auto& [name, set] : memory.friends){
        QJsonArray keys;
        for (size_t i = 0; i < patterns().size(); i++){
            if ((set & bit(i)) != 0){
                keys.append(QString::fromLatin1(patterns()[i].key));
            }
        }
        friends[name] = keys;
    }
    for (const auto& [key, count] : memory.pinned){
        pinned[key] = count;
    }
    return QJsonObject{{"asked", asked}, {"friends", friends}, {"pinned", pinned}};
}

Memory from_json(const QJsonObject& json){
    Memory memory;
    const QJsonObject asked = json.value("asked").toObject();
    for (auto it = asked.begin(); it != asked.end(); ++it){
        memory.asked[it.key()] = it.value().toString();
    }
    const QJsonObject friends = json.value("friends").toObject();
    for (auto it = friends.begin(); it != friends.end(); ++it){
        Set set = 0;
        for (const QJsonValue& key : it.value().toArray()){
            const std::optional<size_t> index = pattern_index(key.toString());
            set |= index.has_value() ? bit(*index) : (Set)0;
        }
        if (set != 0){
            memory.friends[it.key()] = set;
        }
    }
    const QJsonObject pinned = json.value("pinned").toObject();
    for (auto it = pinned.begin(); it != pinned.end(); ++it){
        memory.pinned[it.key()] = it.value().toInt();
    }
    return memory;
}

QString memory_file(Gifts::Host& host){
    return Gifts::state_file(host).replace("gifts_state", "vivillon");
}

Memory load_memory(Gifts::Host& host){
    const std::optional<QByteArray> raw = host.gift_state_read(memory_file(host));
    return raw.has_value() ? from_json(QJsonDocument::fromJson(*raw).object()) : Memory();
}

void save_memory(Gifts::Host& host, const Memory& memory){
    host.gift_state_write(memory_file(host), QJsonDocument(to_json(memory)).toJson());
}


//  ---- the Add Friend screen

namespace{

//  'Send a Friend Request by entering or scanning your friend's Trainer Code.', on one line or on more.
bool explains(const QString& text){
    return text.contains("ENTERING") || text.contains("SCANNING") || (text.contains("FRIEND") && text.contains("REQUEST") && text.contains(" BY"));
}

std::optional<int> text_above(const Nav::Lines& lines){
    std::optional<int> y;
    for (const Nav::Line& line : lines){
        if (explains(line.text)){
            y = std::max(y.value_or(0), line.y);
        }
    }
    return y;
}

//  The label of a button.  ('SEND A FRIEND REQUEST BY ...' is the text above the field.)  A question can have the word in it as well ('Send this player a Friend Request?'), so: a short line, the shortest of them,
//  and the lowest of those.
std::optional<Point> button_word(const Nav::Lines& lines, const std::set<QString>& wanted){
    std::optional<Point> best;
    qsizetype least = 4;                                //  (more words than that are no label)
    for (const Nav::Line& line : lines){
        if (explains(line.text)){
            continue;
        }
        const qsizetype others = std::count_if(line.words.begin(), line.words.end(), [](const Nav::Word& word){
            return std::any_of(word.text.begin(), word.text.end(), [](QChar c){ return c.isLetter(); });
        });
        for (const Nav::Word& word : line.words){
            if (wanted.count(word.text) != 0 && (others < least || (best.has_value() && others == least && word.y > best->y))){
                best = Point{word.x, word.y};
                least = others;
            }
        }
    }
    return best;
}

bool says(const Nav::Lines& lines, const std::vector<QStringList>& any){
    return std::any_of(any.begin(), any.end(), [&](const QStringList& words){ return Gifts::any_text(lines, words); });
}

}

Screen read_screen(const Nav::Lines& lines){
    static const std::vector<QStringList> LIMIT{{"LIMIT"}, {"MAXIMUM"}, {"TOO", "MANY"}, {"FRIEND", "LIST", "FULL"}};
    static const std::vector<QStringList> ALREADY{{"ALREADY"}};
    static const std::vector<QStringList> REFUSED{{"INVALID"}, {"NOT", "VALID"}, {"NOT", "FOUND"}, {"NOT", "EXIST"}, {"N'T", "EXIST"}, {"INCORRECT"}};
    static const std::vector<QStringList> TROUBLE{{"UNABLE"}, {"COULD", "NOT"}, {"COULDN"}, {"ERROR"}, {"TRY", "AGAIN"}};
    //  (what the game says comes before what is on the screen under it)
    if (says(lines, LIMIT)){
        return Screen{Shown::LIMIT, {0, 0}};
    }
    if (says(lines, ALREADY)){
        return Screen{Shown::ALREADY, {0, 0}};
    }
    //  (not 'One person sent you a Friend Request.' on the friend list)
    if (std::any_of(lines.begin(), lines.end(), [](const Nav::Line& line){
        return line.text.contains("REQUEST") && line.text.contains("SENT") && !line.text.contains("SENT YOU");
    })){
        return Screen{Shown::SENT, {0, 0}};
    }
    if (says(lines, REFUSED)){
        return Screen{Shown::REFUSED, {0, 0}};
    }
    if (says(lines, TROUBLE)){
        return Screen{Shown::TROUBLE, {0, 0}};
    }
    if (const std::optional<Point> at = button_word(lines, {"SEND"})){
        return Screen{Shown::SEND, *at};
    }
    if (const std::optional<Point> at = button_word(lines, {"YES", "OK", "CONFIRM"})){
        return Screen{Shown::CONFIRM, *at};
    }
    if (Gifts::shows_friend_list(lines)){
        return Screen{Shown::LIST, {0, 0}};
    }
    if (text_above(lines).has_value() || Gifts::any_text(lines, {"SHARE", "CODE"}) || Gifts::any_text(lines, {"TRAINER", "CODE"})){
        return Screen{Shown::PAGE, {0, 0}};
    }
    return Screen{Shown::OTHER, {0, 0}};
}

std::optional<Point> add_friend_button(const Nav::Lines& lines){
    for (const Nav::Line& line : lines){
        for (size_t i = 0; i + 1 < line.words.size(); i++){
            if (line.words[i].text == "ADD" && line.words[i + 1].text.startsWith("FRIEND")){
                return Point{(line.words[i].x + line.words[i + 1].x) / 2, (line.words[i].y + line.words[i + 1].y) / 2};
            }
        }
    }
    return std::nullopt;
}

std::optional<Point> code_field(const Nav::Lines& lines, int height){
    const std::optional<int> above = text_above(lines);
    if (!above.has_value()){
        return std::nullopt;
    }
    //  Below it: the field, OR, and the button SCAN QR CODE.
    std::optional<int> either, scan;
    for (const Nav::Line& line : lines){
        if (line.y <= *above + height / 40){
            continue;
        }
        if (line.text == "OR"){
            either = std::min(either.value_or(height), line.y);
        }
        if (line.text.contains("SCAN") || line.text.contains("QR")){
            scan = std::min(scan.value_or(height), line.y);
        }
    }
    int y;
    if (either.has_value()){
        y = (*above + *either) / 2;
    }else if (scan.has_value()){
        y = *above + (*scan - *above) * 32 / 100;
    }else{
        return std::nullopt;
    }
    return Point{Loop::REF_W / 2, y};
}

namespace{

//  From where the last code ended to the Add Friend screen.
bool open_page(Gifts::Host& host){
    for (int look = 0; look < 5; look++){
        const cv::Mat img = host.screenshot();
        const Nav::Lines lines = host.ocr_lines(img);
        const Screen screen = read_screen(lines);
        if (screen.what == Shown::PAGE || (screen.what == Shown::SEND && text_above(lines).has_value())){
            return true;
        }
        if (Gifts::shows_friend_list(lines)){
            const std::optional<Point> add = add_friend_button(lines);
            if (!add.has_value()){
                host.save_picture("g_add_friend_none.png", img);
                host.log("vivillon: ADD FRIEND is not on the friend list (see debug/g_add_friend_none.png)");
                return false;
            }
            host.tap(add->x, add->y);
            host.sleep(3);
            continue;
        }
        if (host.on_map(img)){                          //  (one BACK too many)
            Gifts::open_friend_list(host);
            continue;
        }
        if (const std::optional<Point> ok = button_word(lines, {"OK"})){
            host.tap(ok->x, ok->y);                     //  a message of the last code
        }else if (look > 0){                            //  (the first time: it can still be on its way)
            host.back();
        }
        host.sleep(2);
    }
    return false;
}

enum class Answer{ SENT, ALREADY, REFUSED, LIMIT, LOST };

//  One code, from the Add Friend screen on.
Answer ask(Gifts::Host& host, const Code& code){
    //  On a screen that is not tall the field is below what is in view.
    std::optional<Point> field;
    cv::Mat img;
    for (int scroll = 0; !field.has_value(); scroll++){
        img = host.screenshot();
        const Nav::Lines lines = host.ocr_lines(img);
        field = code_field(lines, img.rows);
        if (field.has_value() && field->y > img.rows * 4 / 5){      //  (the round button X lies over what is at the bottom)
            field.reset();
        }
        if (!field.has_value()){
            if (scroll >= PAGE_SCROLLS){
                host.save_picture("g_add_friend_field.png", img);
                host.log("vivillon: the field for the code is not on the Add Friend screen (see debug/g_add_friend_field.png)");
                return Answer::LOST;
            }
            host.swipe(1550, 1500, 1550, 1000, 800);
            host.sleep(1.5);
        }
    }
    host.tap(field->x, field->y);
    host.sleep(1.5);
    if (!host.type_in(code.digits, CODE_DIGITS + 2)){
        host.log("vivillon: the code cannot be typed");
        host.back();                                    //  (the keyboard, which the tap on the field opened)
        host.sleep(1.5);
        return Answer::LOST;
    }
    host.sleep(2);
    bool pressed = false;                               //  SEND
    int sends = 0;
    int nothing = 0;
    for (int look = 0; look < CODE_LOOKS; look++){
        img = host.screenshot();
        const Nav::Lines lines = host.ocr_lines(img);
        const Screen screen = read_screen(lines);
        switch (screen.what){
        case Shown::SENT:
            return Answer::SENT;
        case Shown::ALREADY:
            host.save_picture("g_friend_already.png", img);
            return Answer::ALREADY;
        case Shown::REFUSED:
            host.save_picture("g_friend_refused.png", img);
            return Answer::REFUSED;
        case Shown::TROUBLE:
            host.save_picture("g_friend_trouble.png", img);
            return Answer::LOST;
        case Shown::LIMIT:
            host.save_picture("g_friend_limit.png", img);
            return Answer::LIMIT;
        case Shown::SEND:
            if (sends >= 2){                            //  it does nothing
                host.save_picture("g_friend_send.png", img);
                return Answer::LOST;
            }
            sends++;
            host.tap(screen.at.x, screen.at.y);
            pressed = true;
            host.sleep(1);                              //  (soon: 'Friend Request sent' is there for a moment only)
            break;
        case Shown::CONFIRM:
            host.save_picture("g_friend_confirm.png", img);
            host.tap(screen.at.x, screen.at.y);
            //  A question about the friend.  (Not the OK of the keyboard, which can still be open over the Add Friend screen.)
            pressed = pressed || (Gifts::any_text(lines, {"FRIEND"}) && !text_above(lines).has_value());
            host.sleep(1);
            break;
        case Shown::LIST:
        case Shown::PAGE:
            if (pressed){                               //  back without a word against it
                host.save_picture("g_friend_sent.png", img);
                return Answer::SENT;
            }
            nothing++;
            if (screen.what == Shown::LIST || nothing > 3){
                host.save_picture("g_friend_no_send.png", img);
                host.log("vivillon: there is no SEND after the code (see debug/g_friend_no_send.png)");
                return Answer::LOST;
            }
            if (nothing == 2){                          //  it can be below what is in view
                host.swipe(1550, 1500, 1550, 1100, 800);
            }
            host.sleep(1.5);
            break;
        case Shown::OTHER:
            nothing++;
            if (nothing > 3){
                host.save_picture("g_friend_unknown.png", img);
                host.log("vivillon: a screen that AIPlaysAll does not know came after the code (see debug/g_friend_unknown.png)");
                return Answer::LOST;
            }
            host.sleep(1.5);
            break;
        }
    }
    host.save_picture("g_friend_unknown.png", img);
    return Answer::LOST;
}

//  "Spain, Marine"
QString about(const Code& code){
    if (code.place.country.isEmpty()){
        return "no country next to it";
    }
    return code.place.region.isEmpty() ? code.place.country : code.place.country + ", " + code.place.region;
}

}

Asked ask_friends(Gifts::Host& host, const std::vector<Code>& codes, int most){
    Asked out;
    Memory memory = load_memory(host);
    std::vector<Code> todo;
    int before = 0;
    for (const Code& code : codes){
        if (memory.asked.count(code.digits) != 0){
            before++;
        }else if ((int)todo.size() < most){
            todo.push_back(code);
        }
    }
    if (before > 0){
        host.log(QString("vivillon: %1 of these codes were done before - they are passed over").arg(before));
    }
    if (todo.empty()){
        return out;
    }
    host.log(QString("vivillon: sending a friend request to %1 code(s)").arg(todo.size()));
    cv::Mat img = Gifts::open_friend_list(host);
    bool there = Gifts::is_friend_list(host, img);
    if (!there){
        host.save_picture("g_gifts_not_found.png", img);
        out.stopped = "the friend list did not open (see debug/g_gifts_not_found.png)";
    }
    int lost = 0;                                       //  so many in a row
    for (size_t i = 0; there && i < todo.size(); i++){
        const Code& code = todo[i];
        if (!open_page(host)){
            out.stopped = "the Add Friend screen did not open";
            break;
        }
        const Answer answer = ask(host, code);
        const QString who = shown(code.digits) + " (" + about(code) + ")";
        QString what;
        switch (answer){
        case Answer::SENT:
            out.sent++;
            what = "sent";
            host.log("vivillon: friend request sent to " + who);
            host.count("asked");
            break;
        case Answer::ALREADY:
            out.already++;
            what = "already";
            host.log("vivillon: " + who + " was asked before, or is a friend");
            break;
        case Answer::REFUSED:
            out.refused++;
            what = "refused";
            host.log("vivillon: the game does not take the code " + who + " (see debug/g_friend_refused.png)");
            break;
        case Answer::LIMIT:
            out.limit = true;
            host.log("vivillon: the game takes no more friend requests now (see debug/g_friend_limit.png)");
            break;
        case Answer::LOST:
            lost++;
            host.log("vivillon: it is not known what became of the code " + who);
            break;
        }
        if (!what.isEmpty()){
            lost = 0;
            memory.asked[code.digits] = what;
            save_memory(host, memory);
        }
        if (out.limit){
            break;
        }
        if (lost >= 2){                                 //  not the code, but the screens: another code would go the same way
            out.stopped = "it went wrong twice in a row on the Add Friend screen";
            break;
        }
        if (i + 1 < todo.size()){
            host.sleep(host.uniform(3, 8));
        }
    }
    for (int k = 0; k < 6; k++){                        //  back to the map
        if (host.on_map(host.screenshot())){
            break;
        }
        host.back();
        host.sleep(2.5);
    }
    return out;
}


//  ---- the postcards

QString card_text(const Nav::Lines& lines, const QString& name){
    //  From 'Greetings from' to the name of the friend, or to OPEN.
    size_t begin = 0;
    for (size_t i = 0; i < lines.size(); i++){
        if (lines[i].text.contains("GREETINGS")){
            begin = i + 1;
            break;
        }
    }
    QStringList rows;
    for (size_t i = begin; i < lines.size(); i++){
        const QString& text = lines[i].text;
        if (text == "OPEN" || text.contains("POSTCARD BOOK")){
            break;
        }
        if (begin > 0 && !rows.isEmpty() && Nav::similarity(text.section(' ', -1), name) >= 0.7){
            break;
        }
        rows << text;
    }
    //  The name of the PokéStop comes first, then 'town, region, country' on one line or two: from the first line with a comma on.
    for (qsizetype i = 0; i < rows.size(); i++){
        if (rows[i].contains(',')){
            rows = rows.mid(i);
            break;
        }
    }
    return rows.join(' ');
}

namespace{

const double SLANT = 4.5;                               //  degrees

//  The green of the buttons, as Start::find_pill_button() looks at it.
cv::Mat green_of(const cv::Mat& img){
    cv::Mat hsv, mask;
    cv::cvtColor(img, hsv, cv::COLOR_BGR2HSV);
    cv::inRange(hsv, cv::Scalar(45, 63, 171), cv::Scalar(95, 255, 247), mask);
    cv::morphologyEx(mask, mask, cv::MORPH_OPEN, cv::Mat::ones(9, 9, CV_8U));
    cv::morphologyEx(mask, mask, cv::MORPH_CLOSE, cv::Mat::ones(25, 25, CV_8U));
    return mask;
}

}

cv::Mat straight(const cv::Mat& img){
    const cv::Mat turn = cv::getRotationMatrix2D(cv::Point2f((float)img.cols / 2, (float)img.rows / 2), -SLANT, 1.0);
    cv::Mat out;
    cv::warpAffine(img, out, turn, img.size(), cv::INTER_LINEAR, cv::BORDER_REPLICATE);
    return out;
}

std::optional<Point> pin_button(const cv::Mat& img, const Gifts::Button& open){
    const int half = 130;
    if (img.empty() || open.y < half || open.y + half > img.rows || open.x >= img.cols){
        return std::nullopt;
    }
    const cv::Mat strip = img(cv::Rect(open.x, open.y - half, img.cols - open.x, 2 * half));
    cv::Mat labels, stats, centroids;
    const int n = cv::connectedComponentsWithStats(green_of(strip), labels, stats, centroids);
    std::optional<Point> best;
    for (int i = 1; i < n; i++){
        const int x = stats.at<int>(i, cv::CC_STAT_LEFT);
        const int y = stats.at<int>(i, cv::CC_STAT_TOP);
        const int w = stats.at<int>(i, cv::CC_STAT_WIDTH);
        const int h = stats.at<int>(i, cv::CC_STAT_HEIGHT);
        const int area = stats.at<int>(i, cv::CC_STAT_AREA);
        //  Round, as high as OPEN or a little lower, and not OPEN itself, which begins at the left of the strip.
        if (x > 0 && w > 60 && h > 60 && w < 250 && h < 250 && std::abs(w - h) * 5 < std::max(w, h) && area * 2 > w * h && std::abs(y + h / 2 - half) < 45
            && (!best.has_value() || open.x + x + w / 2 < best->x)){
            best = Point{open.x + x + w / 2, open.y - half + y + h / 2};
        }
    }
    return best;
}

bool is_pinned(const cv::Mat& img, const Point& pin){
    const cv::Rect middle = cv::Rect(pin.x - 40, pin.y - 40, 80, 80) & cv::Rect(0, 0, img.cols, img.rows);
    if (middle.empty()){
        return false;
    }
    cv::Mat hsv, yellow;
    cv::cvtColor(img(middle), hsv, cv::COLOR_BGR2HSV);
    cv::inRange(hsv, cv::Scalar(15, 110, 180), cv::Scalar(33, 255, 255), yellow);
    return cv::countNonZero(yellow) * 12 > middle.area();
}

bool Pins::pin(Gifts::Host& host, const cv::Mat& img, const QString& name, const Gifts::Button& open){
    const std::optional<Point> pin = pin_button(img, open);
    if (!pin.has_value()){
        host.save_picture("g_pin_none.png", img);
        host.log("vivillon: the button to pin a postcard is not next to OPEN (see debug/g_pin_none.png)");
        return true;
    }
    if (is_pinned(img, *pin)){
        host.log("vivillon: the postcard of " + name + " is pinned already");
        return true;
    }
    host.tap(pin->x, pin->y);
    host.sleep(1);
    bool pinned = false;
    bool open_again = false;                            //  OPEN is seen after the tap
    cv::Mat after;
    for (int look = 0; look < 5 && !open_again; look++){
        if (look > 0){                                  //  (the progress of a research task slides in over the buttons, and goes away)
            host.sleep(1.5);
        }
        after = host.screenshot();
        const Nav::Lines lines = host.ocr_lines(after);
        if (Gifts::any_text(lines, {"POSTCARD", "FULL"}) || Gifts::any_text(lines, {"POSTCARD", "MAXIMUM"}) || Gifts::any_text(lines, {"POSTCARD", "LIMIT"})){
            m_full = true;
            host.save_picture("g_pin_full.png", after);
            host.log("vivillon: the Postcard Book is full - no more postcards are pinned in this run. Make room in it in the game.");
            if (Start::find_pill_button(after).has_value()){            //  (a message that goes away by itself)
                return true;
            }
            if (const std::optional<Point> ok = button_word(lines, {"OK"})){
                host.tap(ok->x, ok->y);
            }else{
                host.back();
            }
            host.sleep(2);
            return Start::find_pill_button(host.screenshot()).has_value();
        }
        pinned = pinned || Gifts::any_text(lines, {"PINNED"}) || is_pinned(after, *pin);
        open_again = Start::find_pill_button(after).has_value();
    }
    if (!pinned){
        host.save_picture("g_pin_failed.png", after);
        host.log("vivillon: the tap on the pin did nothing (see debug/g_pin_failed.png)");
        return open_again;
    }
    m_pinned++;
    Memory memory = load_memory(host);
    memory.pinned[QString::fromLatin1(patterns()[m_wish.pattern].key)]++;
    save_memory(host, memory);
    host.count("postcards");
    host.log(QString("vivillon: the postcard of %1 is pinned").arg(name));
    if (!m_wish.keep && open_again){
        host.sleep(1.5);
        host.tap(pin->x, pin->y);
        host.sleep(1.5);
        host.log(is_pinned(host.screenshot(), *pin)
            ? "vivillon: it could not be taken out of the Postcard Book again"
            : "vivillon: and taken out of the Postcard Book again");
    }
    return open_again;
}

Gifts::Card Pins::gift(Gifts::Host& host, const cv::Mat& img, const QString& name, const Gifts::Button& open){
    const cv::Mat level = straight(img);
    QString text = card_text(host.ocr_lines(level, level.rows / 5, level.rows * 4 / 5), name);
    Place place = place_on_card(text);
    if (place.country.isEmpty()){                       //  (a postcard that stands another way)
        const QString other = card_text(host.ocr_lines(img, img.rows / 5, img.rows * 4 / 5), name);
        const Place again = place_on_card(other);
        if (!again.country.isEmpty() || text.isEmpty()){
            text = other;
            place = again;
        }
    }
    if (place.country.isEmpty()){
        host.save_picture("g_postcard.png", img);
        host.log(QString("vivillon: the country of the postcard of %1 is not known: '%2' (see debug/g_postcard.png)").arg(name, text.left(80)));
        return Gifts::Card::OPEN;
    }
    if (place.usual != 0){
        Memory memory = load_memory(host);
        if (memory.friends[name] != (memory.friends[name] | place.usual)){
            memory.friends[name] |= place.usual;
            save_memory(host, memory);
        }
    }
    host.log(QString("vivillon: the postcard of %1 is from %2%3: %4").arg(name, place.country, place.region.isEmpty() ? QString() : ", " + place.region,
        names(place.usual)));
    const Fit fits = fit(place, m_wish.pattern);
    if ((fits == Fit::YES || fits == Fit::MAYBE) && !m_full && !pin(host, img, name, open)){
        host.log("vivillon: the gift is not on the screen any more after the pin");
        return Gifts::Card::LOST;
    }
    return m_wish.only && (fits == Fit::NO || fits == Fit::PART) ? Gifts::Card::LEAVE : Gifts::Card::OPEN;
}

QStringList summary(const Memory& memory, size_t pattern){
    const QString name = QString::fromLatin1(patterns()[pattern].name);
    const auto it = memory.pinned.find(QString::fromLatin1(patterns()[pattern].key));
    QStringList sure, maybe;
    for (const auto& [who, set] : memory.friends){
        if (set == bit(pattern)){
            sure << who;
        }else if ((set & bit(pattern)) != 0){
            maybe << who;
        }
    }
    QStringList out;
    out << QString("vivillon: %1 postcard(s) of %2 pinned by AIPlaysAll so far. The first Scatterbug takes 3, the second 9 more, and each one after that 15 more.")
        .arg(it == memory.pinned.end() ? 0 : it->second).arg(name);
    if (!sure.isEmpty()){
        out << QString("vivillon: friends who sent a postcard of %1: %2").arg(name, sure.join(", "));
    }
    if (!maybe.isEmpty()){
        out << QString("vivillon: friends whose postcard can be of %1: %2").arg(name, maybe.join(", "));
    }
    return out;
}


}
}
}
}

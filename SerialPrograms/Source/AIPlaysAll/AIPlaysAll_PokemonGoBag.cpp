/*  AIPlaysAll Pokemon GO Bag (the item bag of the Pokémon GO bot: clean it up when it is full, and what to do when storage and bag are both full)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See AIPlaysAll_PokemonGoBag.h.  Every number, every wait and every line of the log is that of Mobile/gamebot.py (and Mobile/bag_rules.py); the
 *  check holds it to the Python code's stories.
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <set>
#include <stdexcept>
#include <opencv2/imgproc.hpp>
#include <QDateTime>
#include <QJsonObject>
#include <QRegularExpression>
#include "AIPlaysAll_PokemonGoBag.h"
#include "AIPlaysAll_PokemonGoFlow.h"
#include "AIPlaysAll_PokemonGoPy.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Bag{

using Py::py_split;
using Py::py_strip;
using Py::py_title;

namespace{

//  The items that the bag can keep a number of: the name as the game shows it, whether it is cleaned up by default and how many are kept then
//  (bag_rules.ITEMS).
struct Item{
    const char* name;
    bool on;
    int keep;
};
const Item ITEMS[] = {
    {"Potion", true, 0}, {"Super Potion", true, 0}, {"Hyper Potion", true, 0}, {"Max Potion", true, 30},
    {"Revive", false, 0}, {"Max Revive", true, 30},
    {"Poké Ball", true, 400}, {"Great Ball", true, 100}, {"Ultra Ball", false, 0},
    {"Razz Berry", true, 30}, {"Nanab Berry", true, 30}, {"Pinap Berry", true, 30}, {"Golden Razz Berry", true, 30}, {"Silver Pinap Berry", true, 30},
};

//  The words that mark a screen as a page of the bag (BAG_WORDS).
const char* const BAG_WORDS[] = {"POTION", "REVIVE", "BALL", "BERR", "LUCKY", "INCENSE", "RAZZ", "PINAP", "NANAB", "EGG", "LURE", "ADVENTURE"};

std::vector<Nav::Word> words_of(const Nav::Lines& lines){
    std::vector<Nav::Word> out;
    for (const Nav::Line& line : lines){
        for (const Nav::Word& w : line.words){
            out.push_back(w);
        }
    }
    return out;
}

//  Python's a // b for a whole number b > 0.
int floor_div(int a, int b){
    int q = a / b;
    if ((a % b != 0) && (a < 0)){
        q--;
    }
    return q;
}

//  The number that the text of a word is, when it is one ('x487', 'K5', '30', with the digits of any script; re.fullmatch(r"[XxKk×]?(\d{1,4})", w.strip())).
std::optional<int> count_of(const QString& word){
    const QString s = py_strip(word);
    qsizetype from = 0;
    if (!s.isEmpty()){
        const ushort first = s.at(0).unicode();
        if (first == 'X' || first == 'x' || first == 'K' || first == 'k' || first == 0xD7){
            from = 1;
        }
    }
    const qsizetype digits = s.size() - from;
    if (digits < 1 || digits > 4){
        return std::nullopt;
    }
    int value = 0;
    for (qsizetype i = from; i < s.size(); i++){
        if (s.at(i).category() != QChar::Number_DecimalDigit){
            return std::nullopt;
        }
        value = value * 10 + s.at(i).digitValue();
    }
    return value;
}

//  The digits of a text as the number that int() of Python would make of them (more than 18: one huge number), and the way Python writes it.
void number_of(const QString& text, std::optional<long long>& value, QString& written){
    QString digits;
    for (const QChar c : text){
        if (c.category() == QChar::Number_DecimalDigit){
            digits += QChar((ushort)('0' + c.digitValue()));
        }
    }
    if (digits.isEmpty()){
        value.reset();
        written = "None";
        return;
    }
    qsizetype from = 0;
    while (from < digits.size() - 1 && digits.at(from) == '0'){
        from++;
    }
    written = digits.mid(from);
    value = written.size() > 18 ? 1000000000000000000LL : written.toLongLong();
}

//  The picture that a way of looking at the page makes of it (_bag_image()): 0 as it is, 1 inverted, 2 the darkest channel (white text on colour stays
//  white), 3 local contrast.
cv::Mat bag_image(const cv::Mat& img, int variant){
    if (variant == 1){
        return cv::Scalar::all(255) - img;
    }
    if (variant == 2){
        std::vector<cv::Mat> channels;
        cv::split(img, channels);
        const cv::Mat darkest = cv::min(cv::min(channels[0], channels[1]), channels[2]);
        cv::Mat out;
        cv::cvtColor(darkest, out, cv::COLOR_GRAY2BGR);
        return out;
    }
    if (variant == 3){
        cv::Mat gray, local, out;
        cv::cvtColor(img, gray, cv::COLOR_BGR2GRAY);
        cv::createCLAHE(3.0, cv::Size(8, 8))->apply(gray, local);
        cv::cvtColor(local, out, cv::COLOR_GRAY2BGR);
        return out;
    }
    return img;
}

}


//  ---- what the bag keeps

std::vector<std::pair<QString, int>> rules(const QJsonValue& saved){
    std::vector<std::optional<int>> keep;
    for (const Item& item : ITEMS){
        keep.push_back(item.on ? std::optional<int>(item.keep) : std::nullopt);
    }
    if (saved.isObject()){                                  //  (anything else: the standard numbers)
        const QJsonObject chosen = saved.toObject();
        for (size_t i = 0; i < keep.size(); i++){
            const QString name = QString::fromUtf8(ITEMS[i].name);
            if (!chosen.contains(name)){
                continue;
            }
            const QJsonValue v = chosen.value(name);
            if (v.isNull() || (v.isString() && py_strip(v.toString()).isEmpty())){
                keep[i].reset();
                continue;
            }
            double number = 0;
            if (v.isBool()){
                number = v.toBool() ? 1 : 0;
            }else if (v.isDouble()){
                number = v.toDouble();
            }else if (v.isString()){
                if (!Py::py_parse_float(v.toString(), number)){
                    continue;                               //  (ValueError: left as it was)
                }
            }else{
                continue;                                   //  (TypeError: a list or an object)
            }
            if (std::isnan(number)){
                continue;                                   //  (int() of NaN: ValueError)
            }
            if (std::isinf(number)){
                throw std::runtime_error("cannot convert float infinity to integer");
            }
            const double whole = std::trunc(number);
            keep[i] = whole <= 0 ? 0 : (whole >= MAX_KEEP ? MAX_KEEP : (int)whole);
        }
    }
    std::vector<std::pair<QString, int>> out;
    for (size_t i = 0; i < keep.size(); i++){
        if (keep[i].has_value()){
            out.push_back({QString::fromUtf8(ITEMS[i].name), *keep[i]});
        }
    }
    return out;
}

QString plain_name(const QString& text){
    QString letters;
    for (const QChar c : text.normalized(QString::NormalizationForm_KD)){
        const ushort u = c.unicode();
        if (u >= 128){
            continue;                                       //  (encode("ascii", "ignore"))
        }
        if (u >= 'a' && u <= 'z'){
            letters += QChar((ushort)(u - 'a' + 'A'));
        }else if ((u >= 'A' && u <= 'Z') || u == ' '){
            letters += c;
        }else{
            letters += ' ';
        }
    }
    return py_split(letters).join(' ');
}

QJsonValue for_app(const QJsonValue& saved, const QString& package){
    if (saved.isObject()){
        const QJsonValue apps = saved.toObject().value("apps");
        if (apps.isObject() && apps.toObject().contains(package)){
            return apps.toObject().value(package);
        }
    }
    return saved;
}

std::vector<Rule> plan(Host& host){
    std::vector<Rule> out;
    for (const std::pair<QString, int>& r : rules(for_app(host.bag_keep_saved(), host.package()))){
        out.push_back(Rule{plain_name(r.first), r.second});
    }
    return out;
}

std::optional<int> keep_for(const QString& name, const std::vector<Rule>& plan){
    const QString n = plain_name(name);
    const QStringList words = py_split(n);
    if (n.isEmpty() || words.size() > 4){
        return std::nullopt;
    }
    for (const Rule& rule : plan){
        if (rule.name.endsWith('*')){
            if (words.contains(rule.name.left(rule.name.size() - 1))){
                return rule.keep;
            }
        }else if (n == rule.name || (n.size() >= 6 && Nav::similarity(n, rule.name) >= 0.9 && words.size() == py_split(rule.name).size())){
            return rule.keep;
        }
    }
    return std::nullopt;
}

std::vector<Row> rows(const Nav::Lines& lines, int h, const std::vector<Rule>& plan){
    std::vector<Row> out;
    const std::vector<Nav::Word> words = words_of(lines);
    for (const Nav::Line& line : lines){
        QString name = plain_name(line.text);
        std::optional<int> keep = keep_for(name, plan);
        QStringList tail = py_split(name);
        const qsizetype all = tail.size();
        while (!keep.has_value() && tail.size() > 1 && tail.back().size() <= 4 && all - tail.size() < 2){
            tail.removeLast();                          //  the trash can at the right of the row, read as letters ('HYPER POTION WWW A')
            keep = keep_for(tail.join(' '), plan);
            if (keep.has_value()){
                name = tail.join(' ');
            }
        }
        if (!keep.has_value()){
            continue;
        }
        std::optional<int> count;
        for (const Nav::Word& w : words){
            const std::optional<int> number = count_of(w.text);
            const int dy = w.y - line.y;
            if (number.has_value() && w.x < line.x && COUNT_DY_FROM * h < dy && dy < COUNT_DY_TO * h){
                count = number;
                break;
            }
        }
        out.push_back(Row{name, *keep, line.x, line.y, count});
    }
    return out;
}


std::optional<int> badge_count(Host& host, const cv::Mat& img, int y){
    const int h = img.rows;
    const int w = img.cols;
    const int top = std::max(0, (int)(y + COUNT_BOX[0] * h));
    const int bottom = std::min(h, (int)(y + COUNT_BOX[1] * h));
    const int left = (int)(COUNT_BOX[2] * w);
    const int right = (int)(COUNT_BOX[3] * w);
    if (bottom <= top || right <= left){
        return std::nullopt;
    }
    cv::Mat gray, bw;
    cv::cvtColor(img(cv::Range(top, bottom), cv::Range(left, right)), gray, cv::COLOR_BGR2GRAY);
    cv::threshold(gray, bw, 0, 255, cv::THRESH_BINARY | cv::THRESH_OTSU);
    static const QRegularExpression badge(QString("[XxKk") + QChar(0xD7) + "]\\s?(\\d{1,4})(?!\\d)", QRegularExpression::UseUnicodePropertiesOption);
    const QRegularExpressionMatch m = badge.match(host.ocr_line(bw, 1));
    if (!m.hasMatch()){
        return std::nullopt;
    }
    int value = 0;
    for (const QChar c : m.captured(1)){
        value = value * 10 + c.digitValue();
    }
    return value;
}


//  ---- the question 'Discard <item>?'

//  The digits of the number of 'Discard ...?' as read; one sign like l or | alone is a 1 (never more than one sign is guessed).
//  Letters the thin digits are read as (build 0.3.0.14: the thin 4 was read as A).
static QChar lookalike(QChar c){
    switch (c.unicode()){
    case 'A': return '4';
    case 'S': return '5';
    case 'B': return '8';
    case 'Z': return '2';
    case 'G': return '6';
    case 'T': return '7';
    case 'D': return '0';
    default: return QChar();
    }
}
static QString discard_digits(QString read){
    read.replace("O", "0").replace("o", "0");
    const QString bare = read.trimmed();
    if (bare == "I" || bare == "l" || bare == "|" || bare == "!" || bare == "i"){
        read = "1";
    }else if (bare.size() > 0 && bare.size() <= 3){     //  one letter that looks like a digit, in a short read: that digit
        int guessed = 0;
        bool all = true;
        QString mapped;
        for (const QChar c : bare){
            if (!lookalike(c).isNull()){
                guessed++;
                mapped += lookalike(c);
            }else if (c.isDigit()){
                mapped += c;
            }else{
                all = false;
            }
        }
        if (all && guessed == 1){
            read = mapped;
        }
    }
    QString digits;
    for (const QChar c : read){
        if (c.isDigit()){
            digits += c;
        }
    }
    return digits;
}

std::optional<Dialog> discard_dialog(Host& host, const cv::Mat& img){
    const Nav::Lines lines = host.ocr_lines(img, 100, 2150, 0.6);
    const Nav::Line* title = nullptr;
    for (const Nav::Line& line : lines){
        if (line.text.toUpper().contains("DISCARD")){
            title = &line;
            break;
        }
    }
    if (title == nullptr){
        return std::nullopt;
    }
    const std::vector<Nav::Word> words = words_of(lines);
    const auto find = [&](const char* what) -> std::optional<Spot>{
        for (const Nav::Word& w : words){
            if (w.text.toUpper() == what && w.y > title->y){
                return Spot(w.x, w.y);
            }
        }
        return std::nullopt;
    };
    std::optional<Spot> yes = find("YES");
    const std::optional<Spot> no = find("NO");
    if (!no.has_value()){
        return std::nullopt;
    }
    if (!yes.has_value()){      //  (build 0.3.0.6: the white YES on the light green button was not read) - it stands right above NO
        yes = Spot(no->first, (int)(no->second - DISCARD_YES_ABOVE_NO * (no->second - title->y)));
    }
    const int h = img.rows;
    const int w = img.cols;
    const int ny = (int)(title->y + DISCARD_NUMBER_AT * (yes->second - title->y));
    const int reach = (int)(0.045 * h);
    const int top = std::max(0, ny - reach);
    const int bottom = std::min(h, ny + reach);
    const int left = (int)(0.38 * w);
    const int right = (int)(0.62 * w);
    if (bottom <= top || right <= left){
        throw std::runtime_error("the box of the number is empty");
    }
    cv::Mat gray, bw;
    cv::cvtColor(img(cv::Range(top, bottom), cv::Range(left, right)), gray, cv::COLOR_BGR2GRAY);
    cv::threshold(gray, bw, 0, 255, cv::THRESH_BINARY | cv::THRESH_OTSU);
    QString read = discard_digits(host.ocr_line(bw, 1));
    if (read.isEmpty()){        //  (build 0.3.0.11: a lone digit close to the edges was not read) - once more with white around it
        cv::Mat padded;
        cv::copyMakeBorder(bw, padded, 40, 40, 40, 40, cv::BORDER_CONSTANT, cv::Scalar(255));
        read = discard_digits(host.ocr_line(padded, 1));
    }
    Dialog d;
    d.title = title->text;
    number_of(read, d.n, d.n_text);
    d.yes = *yes;
    d.no = *no;
    d.number_y = ny;
    return d;
}

std::pair<int, int> canvas(const cv::Mat& img, double x, double y){
    return {(int)(x * CANVAS_W / img.cols), (int)(y * CANVAS_H / img.rows)};
}

std::pair<cv::Mat, std::optional<Dialog>> set_discard_number(Host& host, int target, int tries){
    cv::Mat img = host.screenshot();
    std::optional<Dialog> d = discard_dialog(host, img);
    for (int i = 0; i < tries; i++){
        if (!d.has_value() || !d->n.has_value()){
            return {img, d};
        }
        const long long n = *d->n;
        if (n == target){
            return {img, d};
        }
        const double x = target > n ? DISCARD_PLUS_X : DISCARD_MINUS_X;
        const long long step = n > target ? n - target : target - n;
        const std::pair<int, int> at = canvas(img, x * img.cols, d->number_y);
        const int taps = (int)std::min<long long>(step, MAX_TAPS_AT_ONCE);
        host.swipes(std::vector<Loop::Stroke>(taps, Loop::Stroke{at.first, at.second, at.first, at.second, 70}));      //  (one adb command: up to 40 taps in a row)
        host.sleep(0.8);
        img = host.screenshot();
        d = discard_dialog(host, img);
    }
    return {img, d};
}


//  ---- looking at the bag

bool bag_like(const Nav::Lines& lines){
    for (const Nav::Word& w : words_of(lines)){
        for (const char* b : BAG_WORDS){
            if (w.text.contains(QString(b))){
                return true;
            }
        }
    }
    return false;
}

std::optional<Spot> incense_tile(const Nav::Lines& lines){
    const std::vector<Nav::Word> words = words_of(lines);
    std::vector<Spot> daily, adventure;
    for (const Nav::Word& w : words){
        if (Nav::like(w.text, "DAILY")){
            daily.push_back(Spot(w.x, w.y));
        }
    }
    for (const Nav::Word& w : words){
        if (Nav::like(w.text, "ADVENTURE")){
            adventure.push_back(Spot(w.x, w.y));
        }
    }
    for (const Spot& d : daily){
        for (const Spot& a : adventure){
            if (std::abs(a.first - d.first) < 450 && std::abs(a.second - d.second) < 130){
                return Spot(floor_div(d.first + a.first, 2), floor_div(d.second + a.second, 2));
            }
        }
    }
    return std::nullopt;
}

Nav::Lines bag_ocr(Host& host, State& state, const cv::Mat& img, int y0){
    std::vector<int> order{state.ocr_variant};
    for (int v = 0; v < 4; v++){
        if (v != state.ocr_variant){
            order.push_back(v);
        }
    }
    std::optional<Nav::Lines> first;
    for (const int v : order){
        const Nav::Lines lines = host.ocr_lines(bag_image(img, v), y0, 2150, OCR_SCALE);
        if (!first.has_value()){
            first = lines;
        }
        if (bag_like(lines) || incense_tile(lines).has_value()){
            state.ocr_variant = v;
            return lines;
        }
    }
    return *first;
}

void cancel_exit(Host& host, const Nav::Lines& lines){
    for (const Nav::Line& line : lines){
        for (const Nav::Word& w : line.words){
            if (Nav::like(w.text, "CANCEL", 0.8)){
                host.tap(w.x, w.y);
                return;
            }
        }
    }
    host.back();
}

void cancel_discard(Host& host, const Nav::Lines& lines){
    for (const Nav::Line& line : lines){
        for (const Nav::Word& w : line.words){
            if (w.text == "NO" && w.y > 1000){
                host.tap(w.x, w.y);
                return;
            }
        }
    }
    host.back();
}

void leave_question(Host& host, const QString& kind, const Nav::Lines& lines){
    if (kind == "exit"){
        cancel_exit(host, lines);
    }else if (kind == "discard"){
        host.log("daily incense: a 'Discard ...?' question came up - answering NO");
        cancel_discard(host, lines);
    }
}

std::optional<std::pair<cv::Mat, Nav::Lines>> open_bag(Host& host){
    host.tap(MENU_BTN.x, MENU_BTN.y);
    std::optional<std::vector<Spot>> spots;
    int tapped = 0;
    int others = 0;
    for (int step = 0; step < 9; step++){
        const cv::Mat shot = Flow::settled(host, (step == 0 || tapped) ? 2.5 : 1.5);
        const Nav::Lines lines = host.ocr_lines(shot, 100, 2150);
        const QString kind = Catch::screen_kind(host, shot, lines);
        host.save_picture(QString("g_incense_s%1.png").arg(step), shot);
        host.log(QString("daily incense: step %1: screen is %2 (%3)").arg(step).arg(kind, Nav::reads(lines, 90)));
        if (kind == "bag"){
            return std::make_pair(shot, lines);
        }
        if (kind == "exit" || kind == "discard"){
            leave_question(host, kind, lines);
            if (kind == "discard"){
                break;
            }
        }else if (kind == "map"){
            host.tap(MENU_BTN.x, MENU_BTN.y);                   //  the menu is closed (again): open it
        }else if (kind == "other"){
            others++;                                           //  something in the way / still loading
            if (others > 2){
                break;
            }
            if (!tapped){
                host.back();
            }
        }else{                                                  //  menu
            if (!spots.has_value()){
                host.save_picture("g_incense_menu.png", shot);
                std::vector<Spot> items;
                for (const Nav::Word& w : words_of(lines)){
                    if (Nav::like(w.text, "ITEMS", 0.75) && w.y > 1250){
                        items.push_back(Spot(w.x, w.y));
                    }
                }
                std::stable_sort(items.begin(), items.end(), [](const Spot& a, const Spot& b){ return a.first > b.first; });
                if (items.empty()){
                    host.log("daily incense: the word ITEMS is not in the main menu (see debug/g_incense_menu.png)");
                    break;
                }
                const int x = items[0].first;
                const int y = items[0].second;
                const double k = shot.rows / 2208.0;
                spots = std::vector<Spot>{Spot(x, y + (int)(ITEMS_ICON_DY * k)), Spot(x, y), Spot(x, y + (int)((ITEMS_ICON_DY - 45) * k))};
            }
            if (spots->empty()){
                host.log("daily incense: tapped every spot of the ITEMS button and the bag did not open");
                break;
            }
            const Spot at = spots->front();
            spots->erase(spots->begin());
            host.log(QString("daily incense: tapping ITEMS at (%1, %2)").arg(at.first).arg(at.second));
            host.tap(at.first, at.second);
            tapped++;
        }
    }
    return std::nullopt;
}

void bag_to_map(Host& host){
    for (int i = 0; i < 6; i++){
        const cv::Mat img = host.screenshot();
        if (host.on_map(img)){
            return;
        }
        const Nav::Lines lines = host.ocr_lines(img, 100, 2150, 0.6);
        const QString kind = Catch::screen_kind(host, img, lines);
        if (kind == "exit" || kind == "discard"){
            leave_question(host, kind, lines);                  //  never confirm either of them
        }else if (kind == "menu" || kind == "bag"){
            host.tap(MENU_BTN.x, MENU_BTN.y);                   //  the round X button at the bottom closes both
        }else{
            host.back();
        }
        host.sleep(2);
    }
}


//  ---- the daily incense (6 December 2026, Dennis): once a day per app, with the REAL finger of the agent on its card

QJsonArray finger_json(const std::vector<FingerEvent>& events){
    QJsonArray out;
    for (const FingerEvent& e : events){
        if (e.action == "WAIT"){
            out.append(QJsonArray{e.action, e.ms});
        }else if (e.action == "MOVE"){
            out.append(QJsonArray{e.action, e.x, e.y, e.ms});
        }else{
            out.append(QJsonArray{e.action, e.x, e.y});
        }
    }
    return out;
}

bool incense_card(const Nav::Lines& lines){
    if (incense_tile(lines).has_value()){
        return true;
    }
    for (const Nav::Word& w : words_of(lines)){
        if (Nav::like(w.text, "FRAGRANCE", 0.8) || Nav::like(w.text, "MYSTERIOUS", 0.8)){
            return true;
        }
    }
    return false;
}

namespace{

//  Where the parts of the incense lie from the yellow dot of its button (1768 wide): the middle of the white body, the middle of the button.
const int INC_BODY_FROM_DOT[2] = {-185, 58};
const int INC_BUTTON_FROM_DOT[2] = {-18, 20};
const char* const INCENSE_FINGER[INCENSE_TOUCHES] = {
    "a throw up from the middle of the incense", "a tap on the middle of the incense",
    "a slow drag up from the middle of the incense", "a tap on its little button",
};

//  find_button(): the little yellow dot on the button of the 3D incense, looked for under the text panel.
std::optional<Spot> find_button(const cv::Mat& img){
    const int h = img.rows;
    const int w = img.cols;
    const double s = w / 1768.0;
    cv::Mat hsv;
    cv::cvtColor(img, hsv, cv::COLOR_BGR2HSV);
    const int y0 = (int)(h * 0.30), y1 = (int)(h * 0.85), x0 = (int)(w * 0.10), x1 = (int)(w * 0.90);
    const cv::Mat reg = hsv(cv::Range(y0, y1), cv::Range(x0, x1));
    cv::Mat mask(reg.rows, reg.cols, CV_8U);
    for (int r = 0; r < reg.rows; r++){
        const cv::Vec3b* in = reg.ptr<cv::Vec3b>(r);
        uchar* o = mask.ptr<uchar>(r);
        for (int c = 0; c < reg.cols; c++){
            o[c] = (in[c][0] >= 18 && in[c][0] <= 38 && in[c][1] > 110 && in[c][2] > 170) ? 1 : 0;
        }
    }
    cv::Mat labels, stats, cent;
    const int n = cv::connectedComponentsWithStats(mask, labels, stats, cent, 8);
    std::optional<std::pair<int, Spot>> best;
    for (int i = 1; i < n; i++){
        const int bw = stats.at<int>(i, cv::CC_STAT_WIDTH);
        const int bh = stats.at<int>(i, cv::CC_STAT_HEIGHT);
        const int area = stats.at<int>(i, cv::CC_STAT_AREA);
        if (area < 8 * s * s || area > 900 * s * s || bw > 45 * s || bh > 45 * s){
            continue;
        }
        if (!best.has_value() || area > best->first){
            best = std::make_pair(area, Spot((int)cent.at<double>(i, 0) + x0, (int)cent.at<double>(i, 1) + y0));
        }
    }
    if (!best.has_value()){
        return std::nullopt;
    }
    return best->second;
}

//  One visit to the bag (_incense_visit()): 'activated', 'absent', 'nofinger' or 'failed'.
QString incense_visit(Host& host, State& state){
    const std::optional<std::pair<cv::Mat, Nav::Lines>> page = open_bag(host);
    if (!page.has_value()){
        bag_to_map(host);
        return "failed";
    }
    cv::Mat img = page->first;
    host.save_picture("g_incense_bag.png", img);
    Nav::Lines lines = bag_ocr(host, state, img);
    if (words_of(lines).size() < 4 && !(bag_like(lines) || incense_tile(lines).has_value())){
        host.log("daily incense: the bag opened but no item names can be read on it (" + Nav::reads(lines, 100) + ") - see debug/g_incense_bag.png");
        bag_to_map(host);
        return "failed";
    }
    const auto discard_on = [](const Nav::Lines& ls){
        for (const Nav::Line& line : ls){
            if (line.text.contains("DISCARD")){
                return true;
            }
        }
        return false;
    };
    std::optional<Spot> tile;
    cv::Mat prev;
    bool has_prev = false;
    int still = 0;
    for (int i = 0; i < INCENSE_SCROLLS + 1; i++){
        if (i){
            img = host.screenshot();
            lines = bag_ocr(host, state, img);
        }
        host.save_picture(QString("g_incense_p%1.jpg").arg(i), img);
        host.log(QString("daily incense: bag page %1: %2").arg(i).arg(Nav::reads(lines, 100)));
        if (host.on_map(img) || discard_on(lines)){
            host.log("daily incense: the bag is not on the screen any more - stopping");
            bag_to_map(host);
            return "failed";
        }
        tile = incense_tile(lines);
        if (tile.has_value() && tile->first < 1150 && 300 < tile->second && tile->second < 1850){     //  on its name, clear of the X button
            break;
        }
        if (has_prev && !Flow::screen_changed(img, prev, 0.003)){       //  the list did not move
            still++;
            if (still >= 2){                                            //  twice in a row: the end
                break;
            }
        }else{
            still = 0;
        }
        prev = img;
        has_prev = true;
        tile.reset();
        host.swipe(SWIPE_PAGE[0], SWIPE_PAGE[1], SWIPE_PAGE[2], SWIPE_PAGE[3], SWIPE_PAGE[4]);
        host.sleep(1.2);
    }
    if (!tile.has_value()){
        host.log("daily incense: last page of the bag reads: " + Nav::reads(lines));
        host.save_picture("g_incense_bag_end.png", img);
        bag_to_map(host);
        return "absent";
    }
    host.log(QString("daily incense: found in the item bag at (%1, %2) - opening it").arg(tile->first).arg(tile->second));
    const cv::Mat bag_img = img;
    host.tap(tile->first, tile->second);
    host.sleep(2.5);
    img = host.screenshot();
    if (host.on_map(img)){                                              //  used by the tap alone
        host.log("daily incense: ACTIVATED (the bag closed after the tap)");
        return "activated";
    }
    lines = bag_ocr(host, state, img, 100);                             //  (the card's title is high up: from y=100)
    host.save_picture("g_incense_card.png", img);
    host.log("daily incense: after the tap the screen reads: " + Nav::reads(lines, 110));
    if (discard_on(lines)){
        leave_question(host, "discard", lines);
        bag_to_map(host);
        return "failed";
    }
    const bool unchanged = !Flow::screen_changed(img, bag_img, 0.004);
    if (unchanged || !incense_card(lines)){                             //  the tap opened nothing
        host.log("daily incense: the tap did not open the incense (see debug/g_incense_card.png)");
        bag_to_map(host);
        return "failed";
    }
    bool stopped = false;
    for (int n = 0; n < INCENSE_TOUCHES; n++){
        const cv::Mat fresh = host.screenshot();                        //  aimed at where the incense is RIGHT NOW
        const std::optional<Incense> inc = find_incense(fresh);
        const std::pair<QString, std::vector<FingerEvent>> touch = *incense_finger(n, fresh, inc);
        host.log(QString("daily incense: real finger %1: %2 at (%3, %4)").arg(n + 1).arg(touch.first).arg(touch.second[0].x).arg(touch.second[0].y)
                 + (inc.has_value() ? QString() : QString(" (the incense is not seen in the picture: its usual place)")));
        const QString why = host.finger(touch.second);
        if (!why.isEmpty()){
            host.log("daily incense: the Pi has no real finger (" + why + ") - update the Pi (agent 0.5.6)");
            bag_to_map(host);
            return "nofinger";
        }
        host.sleep(2.5);
        img = host.screenshot();
        host.save_picture(QString("g_incense_a%1.png").arg(n + 1), img);
        if (host.on_map(img)){
            host.log("daily incense: ACTIVATED (the card closed, the map is back)");
            return "activated";
        }
        lines = bag_ocr(host, state, img, 100);
        const QString kind = Catch::screen_kind(host, img, lines);
        if (kind == "exit" || kind == "discard"){
            leave_question(host, kind, lines);
            stopped = true;
            break;
        }
        if (kind == "bag"){                                             //  the touch only went back to the bag
            host.log(QString("daily incense: that went back to the bag, not used (see debug/g_incense_a%1.png)").arg(n + 1));
            stopped = true;
            break;
        }
        if (!incense_card(lines)){
            host.log(QString("daily incense: the card is gone (the screen reads: %1) - see debug/g_incense_a%2.png").arg(Nav::reads(lines, 80)).arg(n + 1));
            bag_to_map(host);                                           //  (a reward notice may need a moment: step() clears those)
            return "activated";
        }
    }
    if (!stopped){
        host.log("daily incense: still on the incense card after every touch of the real finger (pictures: debug/g_incense_a1.png ...)");
    }
    bag_to_map(host);
    return "failed";
}

}

std::optional<Incense> find_incense(const cv::Mat& img){
    const int h = img.rows;
    const int w = img.cols;
    const double s = w / 1768.0;
    const std::optional<Spot> btn = find_button(img);
    if (btn.has_value()){
        Incense inc;
        inc.cx = (int)(btn->first + INC_BODY_FROM_DOT[0] * s);
        inc.cy = (int)(btn->second + INC_BODY_FROM_DOT[1] * s);
        inc.w = (int)(510 * s);
        inc.h = (int)(310 * s);
        inc.x = inc.cx - floor_div(inc.w, 2);
        inc.y = inc.cy - floor_div(inc.h, 2);
        inc.button = btn;
        return inc;
    }
    cv::Mat hsv;
    cv::cvtColor(img, hsv, cv::COLOR_BGR2HSV);
    const int y0 = (int)(h * 0.36), y1 = (int)(h * 0.82), x0 = (int)(w * 0.18), x1 = (int)(w * 0.82);       //  below the text panel
    const cv::Mat reg = hsv(cv::Range(y0, y1), cv::Range(x0, x1));
    cv::Mat mask(reg.rows, reg.cols, CV_8U);
    for (int r = 0; r < reg.rows; r++){
        const cv::Vec3b* in = reg.ptr<cv::Vec3b>(r);
        uchar* o = mask.ptr<uchar>(r);
        for (int c = 0; c < reg.cols; c++){
            o[c] = (in[c][2] > 185 && in[c][1] < 75) ? 255 : 0;
        }
    }
    cv::Mat closed;
    cv::morphologyEx(mask, closed, cv::MORPH_CLOSE, cv::Mat::ones(15, 15, CV_8U));
    std::vector<std::vector<cv::Point>> contours;
    cv::findContours(closed, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);
    if (contours.empty()){
        return std::nullopt;
    }
    size_t best = 0;
    double best_area = cv::contourArea(contours[0]);
    for (size_t i = 1; i < contours.size(); i++){
        const double a = cv::contourArea(contours[i]);
        if (a > best_area){
            best = i;
            best_area = a;
        }
    }
    if (best_area < 15000){
        return std::nullopt;
    }
    const cv::Rect box = cv::boundingRect(contours[best]);
    const cv::Moments m = cv::moments(contours[best]);
    Incense inc;
    inc.cx = (int)(m.m10 / m.m00) + x0;
    inc.cy = (int)(m.m01 / m.m00) + y0;
    inc.x = box.x + x0;
    inc.y = box.y + y0;
    inc.w = box.width;
    inc.h = box.height;
    return inc;
}

std::optional<std::pair<QString, std::vector<FingerEvent>>> incense_finger(int n, const cv::Mat& img, const std::optional<Incense>& inc){
    if (n < 0 || n >= INCENSE_TOUCHES){
        return std::nullopt;
    }
    const int h = img.rows;
    const int w = img.cols;
    const double s = w / 1768.0;
    int cx = (int)(0.5 * w);
    int cy = (int)(0.57 * h);
    std::optional<Spot> btn;
    if (inc.has_value()){
        cx = inc->cx;
        cy = inc->cy;
        btn = inc->button;
    }
    const auto up = [&](int d){ return std::max(100, cy - (int)(d * s)); };     //  the end of a throw, never off the top of the screen
    std::vector<FingerEvent> events;
    if (n == 0){
        events = {{"DOWN", cx, cy, 0}, {"WAIT", 0, 0, 60}, {"MOVE", cx, up(900), 120}, {"UP", cx, up(900), 0}};
    }else if (n == 1){
        events = {{"DOWN", cx, cy, 0}, {"WAIT", 0, 0, 120}, {"UP", cx, cy, 0}};
    }else if (n == 2){
        events = {{"DOWN", cx, cy, 0}, {"WAIT", 0, 0, 200}, {"MOVE", cx, up(600), 450}, {"UP", cx, up(600), 0}};
    }else{
        int bx = cx;
        int by = cy;
        if (btn.has_value()){
            bx = (int)(btn->first + INC_BUTTON_FROM_DOT[0] * s);
            by = (int)(btn->second + INC_BUTTON_FROM_DOT[1] * s);
        }
        events = {{"DOWN", bx, by, 0}, {"WAIT", 0, 0, 120}, {"UP", bx, by, 0}};
    }
    return std::make_pair(QString(INCENSE_FINGER[n]), events);
}

QString local_day(double t){
    return QDateTime::fromMSecsSinceEpoch((qint64)std::floor(t * 1000.0)).date().toString(Qt::ISODate);
}

bool incense_due(Host& host, const IncenseState& state){
    if (!host.setting("daily_incense", true)){
        return false;
    }
    const auto it = state.days.find(host.package());
    const double now = host.wall();
    if (it == state.days.end() || it->second.day != local_day(now)){
        return true;
    }
    const IncenseDay& rec = it->second;
    return !rec.done && rec.tries < INCENSE_TRIES && now - rec.last >= INCENSE_RETRY;
}

QString use_daily_incense(Host& host, State& state, IncenseState& incense){
    const double now = host.wall();
    const QString day = local_day(now);
    const QString package = host.package();
    auto it = incense.days.find(package);
    if (it == incense.days.end() || it->second.day != day){
        incense.days[package] = IncenseDay{day, 0, false, 0.0};
    }
    IncenseDay& rec = incense.days[package];
    rec.tries++;
    rec.last = now;
    host.log(QString("daily incense: opening the item bag (%1, visit %2 of %3)").arg(package.section('.', -1)).arg(rec.tries).arg(INCENSE_TRIES));
    QString result;
    try{
        result = incense_visit(host, state);
    }catch (const Flow::Interrupted&){
        throw;
    }catch (const std::exception& e){
        host.log(QString("daily incense: error %1").arg(QString::fromUtf8(e.what())));
        bag_to_map(host);
        result = "failed";
    }
    if (result == "activated"){
        rec.done = true;
        host.log("daily incense: ACTIVATED - it draws Pokémon to you for 15 minutes; catching goes on");
    }else if (result == "absent"){
        rec.done = true;
        host.log("daily incense: not in the item bag (used today already, or not there) - not looking again today");
    }else if (result == "nofinger"){
        rec.done = true;
    }else if (rec.tries >= INCENSE_TRIES){
        rec.done = true;
        host.log("daily incense: did not work - giving up for today (the pictures are g_incense_*.png)");
    }else{
        host.log(QString("daily incense: did not work - trying again in %1 min").arg((int)(INCENSE_RETRY / 60)));
    }
    return result;
}


//  ---- the steps

//  bag_room(): (items in the bag, room in it) from 'ITEMS 664/625' at the top of the bag, or nothing when it is not read.
static std::optional<std::pair<int, int>> bag_room(const Nav::Lines& lines){
    static const QRegularExpression room("^([0-9]{1,4})/([0-9]{1,4})$");
    for (const Nav::Word& w : words_of(lines)){
        const QRegularExpressionMatch m = room.match(w.text);
        if (m.hasMatch() && w.y < 450 && m.captured(2).toInt() > 0){
            return std::make_pair(m.captured(1).toInt(), m.captured(2).toInt());
        }
    }
    return std::nullopt;
}

int clean_bag(Host& host, State& state){
    if (!open_bag(host).has_value()){
        host.log("bag clean-up: the bag did not open");
        bag_to_map(host);
        return 0;
    }
    int gone = 0;
    std::set<QString> done;
    cv::Mat prev;
    int still = 0;
    const std::vector<Rule> rules_now = plan(host);
    QStringList wanted;
    for (const Rule& r : rules_now){
        wanted << QString("%1 down to %2").arg(py_title(r.name), r.keep.has_value() ? QString::number(*r.keep) : QString("None"));
    }
    host.log("bag clean-up: the bag is full - discarding: " + wanted.join(", "));
    //  (build 0.3.0.14: after the last item that could be discarded the whole rest of the bag was scrolled through)
    int last = -1;                                              //  the last kind that may go
    for (size_t i = 0; i < rules_now.size(); i++){
        if (rules_now[i].keep.has_value() && *rules_now[i].keep < MAX_KEEP){
            last = (int)i;
        }
    }
    const auto index_of = [&rules_now](const QString& name){
        for (size_t i = 0; i < rules_now.size(); i++){
            if (rules_now[i].name == name){
                return (int)i;
            }
        }
        return -1;
    };
    int seen = -1;                                              //  the furthest kind of the list that was seen in the bag
    int berries = -1;                                           //  the first berry of the list: the berries are its last group
    for (size_t i = 0; i < rules_now.size() && berries < 0; i++){
        if (rules_now[i].name.split(' ').contains("BERRY")){
            berries = (int)i;
        }
    }
    std::optional<std::pair<int, int>> room;                    //  (items in the bag, room in it) as read at the top
    int pages = 0;
    int acts = 0;
    while (pages < CLEAN_PAGES && acts < 3 * (int)rules_now.size() + 10){
        const cv::Mat img = host.screenshot();
        const Nav::Lines lines = bag_ocr(host, state, img);
        const int h = img.rows;
        const int w = img.cols;
        if (host.on_map(img)){
            host.log("bag clean-up: the bag closed - stopping");
            break;
        }
        if (!room.has_value()){
            room = bag_room(lines);
        }
        std::vector<Row> todo;
        bool here = false;                                      //  a kind of the list on this page
        for (const Row& r : rows(lines, h, rules_now)){
            if (0.12 * h < r.y && r.y < 0.86 * h && index_of(r.name) >= 0){
                seen = std::max(seen, index_of(r.name));
                here = true;
            }
            if (done.count(r.name) == 0 && 0.12 * h < r.y && r.y < 0.86 * h){
                todo.push_back(r);
            }
        }
        bool acted = false;
        for (const Row& r : todo){
            done.insert(r.name);
            const QString shown = py_title(r.name);
            const std::optional<int> counted = r.count.has_value() ? r.count : badge_count(host, img, r.y);
            if (!counted.has_value()){
                host.log(QString("bag clean-up: %1: its number was not read - left as it is").arg(shown));
                continue;
            }
            const int count = *counted;
            if (count <= r.keep){
                host.log(QString("bag clean-up: %1: %2 - kept").arg(shown).arg(count));
                continue;
            }
            const int want = count - r.keep;
            host.log(QString("bag clean-up: %1: %2, keeping %3 - discarding %4").arg(shown).arg(count).arg(r.keep).arg(want));
            const std::pair<int, int> trash = canvas(img, TRASH_X * w, r.y + TRASH_DY * h);
            host.tap(trash.first, trash.second);
            host.sleep(1.5);
            const std::pair<cv::Mat, std::optional<Dialog>> asked = set_discard_number(host, want);
            const cv::Mat& shot = asked.first;
            host.save_picture(QString("g_bag_discard_%1.png").arg(done.size()), shot);
            if (!asked.second.has_value()){
                host.log(QString("bag clean-up: the question to discard %1 did not come up").arg(shown));
                acted = true;
                break;
            }
            const Dialog& d = *asked.second;
            QString named = plain_name(QString(d.title).replace("?", ""));
            named.replace("DISCARD", "");
            if (py_strip(named) != r.name || !d.n.has_value() || *d.n != want){
                host.log(QString("bag clean-up: the question reads '%1' with %2 - not %3 %4: answering NO").arg(d.title, d.n_text, shown).arg(want));
                const std::pair<int, int> no = canvas(shot, d.no.first, d.no.second);
                host.tap(no.first, no.second);
            }else{
                const std::pair<int, int> yes = canvas(shot, d.yes.first, d.yes.second);
                host.tap(yes.first, yes.second);
                gone += want;
                host.log(QString("bag clean-up: discarded %1 %2").arg(want).arg(shown));
                if (room.has_value() && room->first - gone < room->second){
                    host.log(QString("bag clean-up: the bag is not full any more (%1/%2) - stopping").arg(room->first - gone).arg(room->second));
                }
            }
            host.sleep(2.0);
            acted = true;
            break;                                              //  (the list changed: read this page again)
        }
        if (acted){
            if (room.has_value() && room->first - gone < room->second){
                break;
            }
            acts++;
            continue;
        }
        if (last < 0 || seen > last || done.count(rules_now[last].name) > 0
            || (berries >= 0 && seen >= berries && !here)){     //  (a page after the berries: none of the list is left)
            host.log("bag clean-up: past the last kind that may be discarded - not scrolling further");
            break;
        }
        pages++;
        if (!prev.empty() && !Flow::screen_changed(img, prev, 0.003)){
            still++;
            if (still >= 2){
                break;                                          //  the end of the list
            }
        }else{
            still = 0;
        }
        prev = img;
        host.swipe(SWIPE_PAGE[0], SWIPE_PAGE[1], SWIPE_PAGE[2], SWIPE_PAGE[3], SWIPE_PAGE[4]);
        host.sleep(1.2);
    }
    host.log(QString("bag clean-up: done - %1 items discarded").arg(gone));
    bag_to_map(host);
    return gone;
}

void check_menu_full(Host& host, Map::State& state){
    host.tap(MENU_BTN.x, MENU_BTN.y);
    host.sleep(2.5);
    const cv::Mat img = host.screenshot();
    const Nav::Lines lines = host.ocr_lines(img, 1300, 2100);
    const std::vector<Nav::Word> words = words_of(lines);
    bool menu = false;
    for (const Nav::Word& w : words){
        if (w.text.startsWith("ITEMS") || w.text.startsWith("POK")){
            menu = true;
            break;
        }
    }
    if (menu){
        bool storage = false;
        bool bag = false;
        for (const Nav::Word& w : words){
            if (w.text.contains("FULL")){
                storage = storage || w.x < 884;
                bag = bag || w.x >= 884;
            }
        }
        state.storage_full = storage || state.storage_full;
        state.bag_is_full = bag;
        host.log(QString("menu check: Pokémon storage %1, bag %2").arg(QString(state.storage_full ? "FULL" : "ok"), QString(state.bag_is_full ? "FULL" : "ok")));
        host.tap(MENU_BTN.x, MENU_BTN.y);                       //  the X button closes the menu (BACK on the map would ask "exit Pokémon GO?")
        host.sleep(2);
    }else{
        host.save_picture("g_menu.png", img);
        host.log("menu check: main menu not recognised");
    }
}

void close_game_completely(Host& host){
    try{
        host.shell({"shell", "am", "force-stop", host.package()});
        host.sleep(1);
        host.shell({"shell", "input", "keyevent", "KEYCODE_APP_SWITCH"});         //  recent apps
        host.sleep(2.5);
        const cv::Mat img = host.screenshot();
        std::optional<Spot> target;
        for (const Nav::Line& line : host.ocr_lines(img, 1100, 2208)){
            if (line.text.contains("SLUITEN") || line.text.contains("CLOSE ALL")){
                if (line.words.empty()){
                    throw std::runtime_error("integer division or modulo by zero");
                }
                int sum = 0;
                for (const Nav::Word& w : line.words){
                    sum += w.x;
                }
                target = Spot(floor_div(sum, (int)line.words.size()), line.y);
                break;
            }
        }
        host.tap(target.has_value() ? target->first : CLOSE_ALL_BTN.x, target.has_value() ? target->second : CLOSE_ALL_BTN.y);
        host.sleep(2);
        host.shell({"shell", "input", "keyevent", "KEYCODE_HOME"});
        host.shell({"shell", "am", "force-stop", host.package()});
        host.log("Pokémon GO closed (also removed from recent apps)");
    }catch (const Flow::Interrupted&){
        throw;
    }catch (const std::exception& e){
        host.log(QString("could not close Pokémon GO completely: %1").arg(QString::fromUtf8(e.what())));
    }
}

void check_all_full(Host& host, Map::State& state){
    const bool daily = host.wanted("daily_cycle");
    if (!(state.storage_full && state.bag_is_full && (daily || host.wanted("close_when_full")))){
        return;
    }
    if (host.setting("bag_clean", true) && state.bag_cleaned.value_or(0.0) + Map::BAG_CLEAN_EVERY < host.wall()){
        state.bag_cleaned = host.wall();
        host.log("POKÉMON STORAGE AND BAG FULL - cleaning up the bag first");
        int gone;
        try{
            gone = host.clean_bag();
        }catch (const Flow::Interrupted&){
            throw;
        }catch (const std::exception& e){
            host.log(QString("bag clean-up: error ") + QString::fromUtf8(e.what()));
            host.bag_to_map();
            gone = 0;
        }
        if (gone != 0){
            state.bag_is_full = false;
            state.spin = true;
            return;
        }
    }
    host.log("POKÉMON STORAGE AND BAG FULL - closing Pokémon GO and stopping the bot");
    close_game_completely(host);
    if (daily){                                                 //  daily run: next app / wait for tomorrow
        host.run_done();
        return;
    }
    while (true){                                               //  wait until the game is opened again
        host.sleep(30);
        try{
            if (!py_strip(host.shell({"shell", "pidof", host.package()})).isEmpty()){
                break;
            }
        }catch (const Flow::Interrupted&){
            throw;
        }catch (const std::exception&){                         //  pidof finds nothing -> error: still closed
        }
    }
    state.storage_full = false;
    state.bag_is_full = false;
    state.spin = true;
    host.log("Pokémon GO opened again - bot continues");
    host.sleep(20);                                             //  let the game load
}


}
}
}
}

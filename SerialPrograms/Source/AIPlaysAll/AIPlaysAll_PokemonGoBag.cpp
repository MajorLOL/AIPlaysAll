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
#include <map>
#include <set>
#include <stdexcept>
#include <opencv2/imgproc.hpp>
#include <QJsonObject>
#include <QRegularExpression>
#include "AIPlaysAll_PokemonGoBag.h"
#include "AIPlaysAll_PokemonGoFlow.h"
#include "AIPlaysAll_PokemonGoPy.h"
#include "AIPlaysAll_PokemonGoRepairs.h"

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

//  What the digits 0 to 9 look like: how much of each of 7 x 10 parts of the sign is ink (0: none, 9: all of it), row after row.  THIN is the number of
//  'Discard <item>?', BOLD the one in the badge of an item (the fonts are Lato Light and Lato Heavy).
constexpr int SIGN_COLS = 7;
constexpr int SIGN_ROWS = 10;
typedef const char* Digits[10];
const Digits THIN = {
    "0265620 2500052 5100015 6000006 6000006 6000006 6000006 5100015 2500052 0265620",
    "0028200 0556200 5305200 0005200 0005200 0005200 0005200 0005200 0005200 2557655",
    "0365640 3500044 4000016 0000025 0000061 0000530 0005200 0052000 1610000 7666666",
    "0365550 2500035 4100006 0000024 0003540 0001253 0000007 4000007 5300026 0555550",
    "0000630 0003530 0015330 0050330 0420330 2400330 7444554 1111441 0000330 0000330",
    "0666664 0600000 0600000 2523200 2432461 0000017 0000007 0000007 2000054 4655530",
    "0001710 0006100 0053000 0340000 2745550 6200025 7000007 6000007 5200034 0455540",
    "6666668 0000024 0000060 0000340 0000600 0004300 0006000 0042000 0160000 0520000",
    "0455540 3400043 5100015 3400043 0454540 2521252 7000007 7000007 6200026 0555550",
    "0455550 4300025 7000007 7000007 5400046 0355471 0000530 0003500 0026000 0171000",
};
const Digits BOLD = {
    "0389720 2985892 6920396 8900098 9700079 9800089 8900098 6920396 2985892 0389720",
    "0038900 0599900 7979900 3519900 0019900 0019900 0019900 0019900 1449944 2999999",
    "0379850 3985795 7920298 0100297 0000694 0004960 0059700 0597000 5996776 9999999",
    "0379951 3985796 6920197 0000296 0017971 0015895 0000099 7800199 5975795 0589850",
    "0001880 0006980 0049780 0196580 0780580 4920580 8988898 3555795 0000580 0000580",
    "0699996 0787772 0960000 2963300 3999982 0110497 0000099 1100297 7965893 2699730",
    "0005960 0049700 0198100 0794200 4999971 8942596 9800098 8800197 4964793 0489840",
    "9999999 6777798 0000394 0000880 0004950 0008910 0049500 0089100 0495000 0881000",
    "0489840 3973793 6910296 5930395 1797970 3975894 9910198 9900099 6963695 1589850",
    "0389840 4973695 8910088 9900089 7952598 1899994 0023970 0018910 0189400 0795000",
};

//  The digit that a sign (white on black, cut out to its edges) looks like, when it looks like one of them and like no other.
std::optional<int> digit_of(const cv::Mat& sign, const Digits& digits){
    cv::Mat grid;
    cv::resize(sign, grid, cv::Size(SIGN_COLS, SIGN_ROWS), 0, 0, cv::INTER_AREA);
    int digit = -1;
    double best = 1;
    double second = 1;
    for (int d = 0; d < 10; d++){
        double differs = 0;
        for (int r = 0; r < SIGN_ROWS; r++){
            for (int c = 0; c < SIGN_COLS; c++){
                differs += std::abs(grid.at<uchar>(r, c) / 255.0 - (digits[d][r * (SIGN_COLS + 1) + c] - '0') / 9.0);
            }
        }
        differs /= SIGN_COLS * SIGN_ROWS;
        if (differs < best){
            second = best;
            best = differs;
            digit = d;
        }else{
            second = std::min(second, differs);
        }
    }
    //  (pictures of 26 and 27 December 2026: a digit differs 0.01 to 0.06 from its own, and at least 0.08 (thin) or 0.15 (bold) from every other)
    return best <= 0.09 && second - best >= 0.04 ? std::optional<int>(digit) : std::nullopt;
}

//  The number in a box of the picture: dark signs of `low` to `high` of the height of the box, side by side on one line.  A picture next to the number
//  that reaches the edge of the box is no sign of it.
struct Signs{
    std::optional<int> number;          //  when every sign is a digit
    int count = 0;                      //  how many signs there are
    bool cut = false;                   //  something dark reaches the edge of the box
};
Signs read_signs(const cv::Mat& box, const Digits& digits, double low, double high){
    cv::Mat gray, dark, labels, stats, centres;
    cv::cvtColor(box, gray, cv::COLOR_BGR2GRAY);
    cv::threshold(gray, dark, 0, 255, cv::THRESH_BINARY_INV | cv::THRESH_OTSU);
    Signs out;
    std::vector<cv::Rect> signs, edge;
    const int parts = cv::connectedComponentsWithStats(dark, labels, stats, centres);
    for (int i = 1; i < parts; i++){
        const cv::Rect r(stats.at<int>(i, cv::CC_STAT_LEFT), stats.at<int>(i, cv::CC_STAT_TOP), stats.at<int>(i, cv::CC_STAT_WIDTH), stats.at<int>(i, cv::CC_STAT_HEIGHT));
        if (r.x == 0 || r.y == 0 || r.br().x == box.cols || r.br().y == box.rows){
            edge.push_back(r);
        }else if (r.height >= low * box.rows && r.height <= high * box.rows){
            signs.push_back(r);
        }
    }
    std::sort(signs.begin(), signs.end(), [](const cv::Rect& a, const cv::Rect& b){ return a.x < b.x; });
    out.count = (int)signs.size();
    out.cut = !edge.empty();
    if (signs.empty() || signs.size() > 4){
        return out;
    }
    int number = 0;
    for (size_t i = 0; i < signs.size(); i++){
        const cv::Rect& r = signs[i];
        const std::optional<int> digit = digit_of(dark(r), digits);
        if (!digit.has_value() || std::abs(r.y - signs[0].y) > 0.1 * r.height || (i > 0 && r.x - signs[i - 1].br().x > 0.6 * r.height)){
            return out;
        }
        number = number * 10 + *digit;
    }
    const cv::Rect& last = signs.back();
    for (const cv::Rect& r : edge){
        if (r.x >= last.br().x && r.x - last.br().x < 0.6 * last.height && r.y < last.br().y && r.br().y > last.y){
            return out;                 //  (one more digit, that the edge of the box cuts through)
        }
    }
    out.number = number;
    return out;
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

static const Rule* rule_for(const QString& name, const std::vector<Rule>& plan){
    const QString n = plain_name(name);
    const QStringList words = py_split(n);
    if (n.isEmpty() || words.size() > 4){
        return nullptr;
    }
    for (const Rule& rule : plan){
        if (rule.name.endsWith('*')){
            if (words.contains(rule.name.left(rule.name.size() - 1))){
                return &rule;
            }
        }else if (n == rule.name || (n.size() >= 6 && Nav::similarity(n, rule.name) >= 0.9 && words.size() == py_split(rule.name).size())){
            return &rule;
        }
    }
    return nullptr;
}

std::optional<int> keep_for(const QString& name, const std::vector<Rule>& plan){
    const Rule* rule = rule_for(name, plan);
    return rule != nullptr ? rule->keep : std::nullopt;
}

QString kind_name(const QString& name, const std::vector<Rule>& plan){
    const Rule* rule = rule_for(name, plan);
    return rule != nullptr && !rule->name.endsWith('*') ? rule->name : name;
}

std::vector<Row> rows(const Nav::Lines& lines, int h, const std::vector<Rule>& plan){
    std::vector<Row> out;
    const std::vector<Nav::Word> words = words_of(lines);
    for (const Nav::Line& line : lines){
        QString name = plain_name(line.text);
        bool heading = false;                           //  ('POKÉ BALLS' above the balls: it was taken for a Poké Ball without a number, in every clean-up)
        for (const Rule& rule : plan){
            heading = heading || name == rule.name + 'S';
        }
        if (heading){
            continue;
        }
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


std::optional<int> badge_number(const cv::Mat& img, int y){
    const int h = img.rows;
    const int w = img.cols;
    const cv::Range down(std::clamp((int)(y + COUNT_BOX[0] * h), 0, h), std::clamp((int)(y + COUNT_BOX[1] * h), 0, h));
    const cv::Range across((int)(COUNT_BOX[2] * w), (int)(BADGE_RIGHT * w));
    return down.size() > 0 && across.size() > 0 ? read_signs(img(down, across), BOLD, 0.22, 0.38).number : std::nullopt;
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
    //  The digits by their shape: the text reader left the last one out of every third number (27 December 2026: 27 was read as 2 and 87 as 8, so the taps
    //  went past the number and back until the tries were gone, and the bag stayed full).  It reads the number only when a shape is not known, and then the
    //  number has to have as many digits as there are signs.
    const cv::Range tall(std::max(0, ny - (int)(NUMBER_BOX[0] * h)), std::min(h, ny + (int)(NUMBER_BOX[0] * h)));
    const cv::Range wide((int)(NUMBER_BOX[1] * w), (int)(NUMBER_BOX[2] * w));
    const Signs signs = read_signs(img(tall, wide), THIN, 0.35, 0.8);
    const bool whole = signs.count > 0 && !signs.cut;
    QString read = whole && signs.number.has_value() ? QString::number(*signs.number) : discard_digits(host.ocr_line(bw, 1));
    if (read.isEmpty()){        //  (build 0.3.0.11: a lone digit close to the edges was not read) - once more with white around it
        cv::Mat padded;
        cv::copyMakeBorder(bw, padded, 40, 40, 40, 40, cv::BORDER_CONSTANT, cv::Scalar(255));
        read = discard_digits(host.ocr_line(padded, 1));
    }
    if (whole && read.size() != signs.count){
        read.clear();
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

//  The question after touches that should have made its number `counted`.  The picture of a slow PC can be older than the last of them: another number
//  counts when it is read twice in a row and is not the one of before the touches (`seen`), or when it stays that way.  One look (`looks`) is enough while
//  more touches come: they are counted, and four looks after every round took minutes when the number could not be read.
static std::optional<Dialog> look_again(Host& host, cv::Mat& img, long long seen, long long counted, int looks){
    std::optional<Dialog> d;
    std::optional<long long> before;
    for (int look = 0; look < looks; look++){
        host.sleep(0.8);
        img = host.screenshot();
        d = discard_dialog(host, img);
        const std::optional<long long> n = d.has_value() ? d->n : std::nullopt;
        if (n.has_value() && (*n == counted || (n == before && *n != seen))){
            break;
        }
        before = n;
    }
    return d;
}

//  The touches are counted, and there are never more of them than bring the first number to `target`: whatever is read in between (a digit that is missing, a
//  picture of a while ago), the number cannot get past it.  Touches that did nothing make it lower, and that is what is returned then.
std::pair<cv::Mat, std::optional<Dialog>> set_discard_number(Host& host, int target, int tries){
    cv::Mat img = host.screenshot();
    std::optional<Dialog> d = discard_dialog(host, img);
    if (!d.has_value() || !d->n.has_value()){
        return {img, d};
    }
    const bool up = *d->n < target;
    long long counted = *d->n;                          //  the number when every touch is taken
    long long seen = counted;                           //  the last one that was read
    for (int i = 0; i < tries && (up ? counted < target : counted > target); i++){
        const std::pair<int, int> at = canvas(img, (up ? DISCARD_PLUS_X : DISCARD_MINUS_X) * img.cols, d->number_y);
        const int taps = (int)std::min<long long>(up ? target - counted : counted - target, MAX_TAPS_AT_ONCE);
        host.swipes(std::vector<Loop::Stroke>(taps, Loop::Stroke{at.first, at.second, at.first, at.second, 70}));      //  (one adb command: up to 40 taps in a row)
        counted += up ? taps : -taps;
        d = look_again(host, img, seen, counted, counted == target ? 4 : 1);
        if (!d.has_value()){
            break;
        }
        if (d->n.has_value()){
            seen = *d->n;
            counted = up ? std::max(counted, seen) : std::min(counted, seen);
        }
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
        if (bag_like(lines)){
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
        host.log("bag: a 'Discard ...?' question came up - answering NO");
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
        host.save_picture(QString("g_bag_s%1.png").arg(step), shot);
        host.log(QString("bag: step %1: screen is %2 (%3)").arg(step).arg(kind, Nav::reads(lines, 90)));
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
                host.save_picture("g_bag_menu.png", shot);
                std::vector<Spot> items;
                for (const Nav::Word& w : words_of(lines)){
                    if (Nav::like(w.text, "ITEMS", 0.75) && w.y > 1250){
                        items.push_back(Spot(w.x, w.y));
                    }
                }
                std::stable_sort(items.begin(), items.end(), [](const Spot& a, const Spot& b){ return a.first > b.first; });
                if (items.empty()){
                    host.log("bag: the word ITEMS is not in the main menu (see debug/g_bag_menu.png)");
                    break;
                }
                const int x = items[0].first;
                const int y = items[0].second;
                const double k = shot.rows / 2208.0;
                spots = std::vector<Spot>{Spot(x, y + (int)(ITEMS_ICON_DY * k)), Spot(x, y), Spot(x, y + (int)((ITEMS_ICON_DY - 45) * k))};
            }
            if (spots->empty()){
                host.log("bag: tapped every spot of the ITEMS button and the bag did not open");
                break;
            }
            const Spot at = spots->front();
            spots->erase(spots->begin());
            host.log(QString("bag: tapping ITEMS at (%1, %2)").arg(at.first).arg(at.second));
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
        }else if (!host.repaired(img, Repair::IN_MENUS)){       //  (a card that is newer than this build)
            host.back();
        }
        host.sleep(2);
    }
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
    std::map<QString, int> missed;                              //  how often a kind was not discarded as wanted: it is tried once more
    std::map<QString, int> left;                                //  how many a kind should have left after that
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
            const QString kind = kind_name(r.name, rules_now);  //  ('Poke Bal' with the X button over it, and then 'Poke Ball': one kind)
            if (0.12 * h < r.y && r.y < 0.86 * h && index_of(kind) >= 0){
                seen = std::max(seen, index_of(kind));
                here = true;
            }
            if (done.count(kind) == 0 && 0.12 * h < r.y && r.y < 0.86 * h){
                todo.push_back(r);
            }
        }
        bool acted = false;
        for (const Row& r : todo){
            const QString kind = kind_name(r.name, rules_now);
            done.insert(kind);
            const auto once_more = [&]{
                if (++missed[kind] < 2){
                    done.erase(kind);
                }
            };
            const QString shown = py_title(r.name);
            std::optional<int> counted = badge_number(img, r.y);
            const bool certain = counted.has_value();           //  (read by the shape of its digits)
            if (!certain){
                counted = r.count.has_value() ? r.count : badge_count(host, img, r.y);
            }
            if (!counted.has_value()){
                host.save_picture("g_bag_no_number.png", img);
                host.log(QString("bag clean-up: %1: its number was not read - left as it is").arg(shown));
                continue;
            }
            const int count = *counted;
            if (left.count(kind) > 0 && left[kind] != count){
                host.log(QString("bag clean-up: %1: %2 where %3 should be left - left as it is").arg(shown).arg(count).arg(left[kind]));
                continue;                                       //  (a picture of a while ago: no second question on an old number)
            }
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
                once_more();
                acted = true;
                break;
            }
            const Dialog& d = *asked.second;
            QString named = plain_name(QString(d.title).replace("?", ""));
            named.replace("DISCARD", "");
            named = py_strip(named);
            //  (gamebot.py: only the name as it was read in the list.  "Poke Bal" there and POKE BALL in the question: NO, and the balls stayed)
            //  (27 December 2026: a number below the wanted one is a YES as well - never one above it, and not when the count of the list is not certain:
            //  after the last one there is + goes on at 1)
            if ((named != r.name && named != kind) || !d.n.has_value() || *d.n < 1 || *d.n > want || (*d.n < want && !certain)){
                host.log(QString("bag clean-up: the question reads '%1' with %2 - not %3 %4: answering NO").arg(d.title, d.n_text, shown).arg(want));
                const std::pair<int, int> no = canvas(shot, d.no.first, d.no.second);
                host.tap(no.first, no.second);
                once_more();
            }else{
                const int going = (int)*d.n;
                const std::pair<int, int> yes = canvas(shot, d.yes.first, d.yes.second);
                host.tap(yes.first, yes.second);
                gone += going;
                host.log(QString("bag clean-up: discarded %1 %2").arg(going).arg(shown) + (going < want ? QString(" (%1 fewer than wanted)").arg(want - going) : QString()));
                if (going < want){
                    left[kind] = count - going;
                    once_more();
                }
                if (room.has_value() && room->first - gone <= room->second - Map::BAG_FREE){
                    host.log(QString("bag clean-up: the bag is not full any more (%1/%2, at least %3 free) - stopping").arg(room->first - gone).arg(room->second).arg(Map::BAG_FREE));
                }
            }
            host.sleep(2.0);
            acted = true;
            break;                                              //  (the list changed: read this page again)
        }
        if (acted){
            if (room.has_value() && room->first - gone <= room->second - Map::BAG_FREE){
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

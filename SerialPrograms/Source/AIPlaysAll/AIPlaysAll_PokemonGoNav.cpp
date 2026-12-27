/*  AIPlaysAll Pokemon GO Nav (the screens of GO Battle League, read from text)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <tuple>
#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QRegularExpression>
#include "AIPlaysAll_PokemonGoNav.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Nav{


namespace{

//  The numbers of battle_nav.py, measured on the inner display of a Galaxy Z Fold3 (1768 x 2208).
const int SCREEN_H = 2208;
const int ICON_DY = 195;
const int HOME_BUTTON_Y = 1700;
const Spot HOME_BUTTON_FALLBACK[] = {{650, 2165}, {1120, 2165}};
const int YES_ABOVE_NO = 290;
const int YES_BELOW_TITLE = 310;
const Spot EXIT_YES_FALLBACK = {884, 1110};
const Spot PARTY_BUTTON_FALLBACK = {884, 1930};
const char* const MENU_WORDS[] = {"SETTINGS", "POKEDEX", "BATTLE", "SHOP", "POKEMON", "ITEMS"};
const char* const CLAIM_WORDS[] = {"CLAIM", "COLLECT"};
const char* const NEXT_WORDS[] = {"CLAIM", "COLLECT", "CONTINUE", "OK", "OKAY", "NEXT", "DONE", "CLOSE"};
const char* const GO_ON_LABELS[] = {"LETSGO", "OK", "OKAY", "CONTINUE", "NEXT", "CLAIM", "COLLECT", "DONE", "CLOSE", "GOTIT"};
const char* const DANGER_WORDS[] = {
    "SHOP", "BUY", "COIN", "POKECOIN", "PURCHASE", "PREMIUM", "PASS", "EXCHANGE", "TRANSFER", "DELETE",
    "EXIT", "QUIT", "LEAVE", "REMOVE", "SHARE", "DISCARD",
};
const char* const KEEP_OFF_LABELS[] = {
    "PARTY", "USE", "YES", "JOIN", "BUY", "SHOP", "COIN", "SHARE", "EXCHANGE", "PREMIUM", "PASS",
    "PURCHASE", "TRANSFER", "EXIT", "QUIT", "LEAVE",
};

//  Python's int(): towards zero.
int truncated(double value){
    return static_cast<int>(value);
}
//  Python's //, for numbers that may be below zero.
int floor_div(int a, int b){
    int q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0))){
        q--;
    }
    return q;
}

std::vector<Word> words_of(const Lines& lines){
    std::vector<Word> out;
    for (const Line& line : lines){
        for (const Word& word : line.words){
            out.push_back(word);
        }
    }
    return out;
}

QString text_of(const Lines& lines){
    QStringList parts;
    for (const Line& line : lines){
        parts << line.text;
    }
    return parts.join(' ');
}

//  Python's str.split() with no argument.
QStringList py_split(const QString& text){
    return text.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
}

//  " ".join(text.split()): the white space as one space.
QString collapsed(const QString& text){
    return py_split(text).join(' ');
}

//  Python's str.title().
QString py_title(const QString& text){
    QString out = text;
    bool in_word = false;
    for (qsizetype c = 0; c < out.size(); c++){
        const QChar ch = out[c];
        if (ch.isLetter()){
            out[c] = in_word ? ch.toLower() : ch.toUpper();
            in_word = true;
        }else{
            in_word = false;
        }
    }
    return out;
}

//  re.sub(r"[^A-Z0-9 ]+", " ", text.upper()).split()
QStringList norm(const QString& text){
    static const QRegularExpression other("[^A-Z0-9 ]+");
    QString upper = text.toUpper();
    upper.replace(other, " ");
    return py_split(upper);
}

bool phrase(const Lines& lines, const QString& wanted, double threshold = 0.8){
    const QStringList want = py_split(wanted);
    for (const Line& line : lines){
        const qsizetype have = (qsizetype)line.words.size();
        for (qsizetype i = 0; i + want.size() <= have; i++){
            bool all = true;
            for (qsizetype j = 0; j < want.size(); j++){
                if (!like(line.words[(size_t)(i + j)].text, want[j], threshold)){
                    all = false;
                    break;
                }
            }
            if (all){
                return true;
            }
        }
    }
    return false;
}

//  One OCR line has these letters one after the other, spaces and signs left out.
bool glued(const Lines& lines, const QString& letters){
    static const QRegularExpression other("[^A-Z]");
    for (const Line& line : lines){
        QString only = line.text.toUpper();
        only.remove(other);
        if (only.contains(letters)){
            return true;
        }
    }
    return false;
}

bool has(const Lines& lines, const QString& word, double threshold = 0.8){
    for (const Word& w : words_of(lines)){
        if (like(w.text, word, threshold)){
            return true;
        }
    }
    return false;
}

[[maybe_unused]] bool contains_text(const char* const* list, size_t count, const QString& what){
    for (size_t c = 0; c < count; c++){
        if (what == QLatin1String(list[c])){
            return true;
        }
    }
    return false;
}
#define COUNT_OF(list) (sizeof(list) / sizeof(list[0]))

}   //  namespace



//  ---------------------------------------------------------------------
//  difflib
//  ---------------------------------------------------------------------

//  The longest block that a and b have in common inside the ranges: the first one in a, and in b, when
//  there are several (find_longest_match of difflib, with no junk).
static void longest_match(
    const QString& a, const QString& b,
    int alo, int ahi, int blo, int bhi,
    int& besti, int& bestj, int& bestsize
){
    besti = alo;
    bestj = blo;
    bestsize = 0;
    std::vector<int> previous((size_t)b.size() + 1, 0);
    std::vector<int> current((size_t)b.size() + 1, 0);
    for (int i = alo; i < ahi; i++){
        std::fill(current.begin(), current.end(), 0);
        for (int j = blo; j < bhi; j++){
            if (a[i] != b[j]){
                continue;
            }
            const int k = previous[(size_t)j] + 1;      //  (previous[j] is the block that ended at j - 1)
            current[(size_t)j + 1] = k;
            if (k > bestsize){
                besti = i - k + 1;
                bestj = j - k + 1;
                bestsize = k;
            }
        }
        previous.swap(current);
    }
}

double similarity(const QString& a, const QString& b){
    const int length = (int)(a.size() + b.size());
    if (length == 0){
        return 1.0;
    }
    int matches = 0;
    std::vector<std::array<int, 4>> queue;
    queue.push_back({0, (int)a.size(), 0, (int)b.size()});
    while (!queue.empty()){
        const std::array<int, 4> range = queue.back();
        queue.pop_back();
        int i, j, k;
        longest_match(a, b, range[0], range[1], range[2], range[3], i, j, k);
        if (k > 0){
            matches += k;
            if (range[0] < i && range[2] < j){
                queue.push_back({range[0], i, range[2], j});
            }
            if (i + k < range[1] && j + k < range[3]){
                queue.push_back({i + k, range[1], j + k, range[3]});
            }
        }
    }
    return 2.0 * matches / length;
}

bool like(const QString& word, const QString& target, double threshold){
    return similarity(word, target) >= threshold;
}


//  ---------------------------------------------------------------------
//  Words
//  ---------------------------------------------------------------------

QString plain(const QString& word){
    static const QRegularExpression other("[^A-Z0-9]+");
    const QString decomposed = word.normalized(QString::NormalizationForm_KD);
    QString kept;
    for (const QChar ch : decomposed){
        if (QChar::combiningClass(ch.unicode()) == 0){
            kept += ch;
        }
    }
    kept = kept.toUpper();
    kept.remove(other);
    return kept;
}

QString reads(const Lines& lines, int count){
    QStringList seen;
    for (const Word& word : words_of(lines)){
        if (!seen.contains(word.text)){
            seen << word.text;
        }
    }
    const QString joined = seen.join(' ').left(count);
    return joined.isEmpty() ? QString("nothing") : joined;
}

QString reads_private(const Lines& lines, int count){
    const QString text = reads(lines, 100000);
    if (!text.contains(PRIVATE_AFTER)){
        return text.left(count);
    }
    return QString("BATTLE ") + PRIVATE_AFTER + "... (the other words, the names of the trainers, are left out)";
}

bool hatching(const Lines& lines){
    QString letters;
    for (const QChar c : text_of(lines)){
        if (c.isLetter()){
            letters += c;
        }
    }
    return letters.toUpper() == "OH";
}

bool bag_full_popup(const Lines& lines){
    static const QRegularExpression word("[A-Z]+");
    QSet<QString> words;
    for (auto it = word.globalMatch(text_of(lines).toUpper()); it.hasNext();){
        words.insert(it.next().captured(0));
    }
    return words.contains("ITEM") && words.contains("BAG") && words.contains("FULL");
}

bool storage_full_popup(const Lines& lines){
    static const QRegularExpression word("[A-Z]+");
    QSet<QString> words;
    for (auto it = word.globalMatch(text_of(lines).toUpper()); it.hasNext();){
        words.insert(it.next().captured(0));
    }
    return words.contains("STORAGE") && words.contains("FULL");
}

bool hatched_page(const Lines& lines){
    return !hatching(lines) && (int)words_of(lines).size() >= HATCH_PAGE_WORDS;
}

QStringList league_words(const QString& league){
    QStringList out;
    for (const QString& word : norm(league)){
        if (word.size() > 1){
            out << word;
        }
    }
    return out;
}

std::vector<LeagueLine> league_lines(const Lines& lines, const QString& league, double threshold){
    std::vector<LeagueLine> out;
    const QStringList want = league_words(league);
    if (want.isEmpty()){
        return out;
    }
    for (const Line& line : lines){
        bool all = true;
        for (const QString& w : want){
            bool found = false;
            for (const Word& h : line.words){
                if (like(h.text, w, threshold)){
                    found = true;
                    break;
                }
            }
            if (!found){
                all = false;
                break;
            }
        }
        if (all && !line.words.empty()){
            int sum = 0;
            for (const Word& word : line.words){
                sum += word.x;
            }
            out.push_back({line.text, floor_div(sum, (int)line.words.size()), line.y});
        }
    }
    return out;
}

Lines open_part(const Lines& lines){
    static const QRegularExpression coming("SEE WHAT|COMING NEXT");
    std::optional<int> end;
    for (const Line& line : lines){
        if (collapsed(line.text).contains(coming) && line.y < end.value_or(line.y + 1)){
            end = line.y;
        }
    }
    Lines out;
    for (const Line& line : lines){
        if (!end.has_value() || line.y < *end){
            out.push_back(line);
        }
    }
    return out;
}

std::vector<OpenLeague> open_leagues(const Lines& lines, int width){
    //  (Only a part of the title of the list is read at times: YOUR LEAGUE is no part of the name of the first league, and a tap there does nothing.
    //  LIMITED SELECTION is the last line of a cup, not the first one of the league under it.)
    static const QRegularExpression skip("YOUR ?LEAGUE|LIMITED SELECTION");
    static const QRegularExpression real_word("[A-Z]{3}|\\d{4}");    //  (what has none is a sign that was read of the background)
    static const QRegularExpression max_cp("MAX\\s*C\\s*P");
    static const QRegularExpression number("(\\d)[.,\\s]?(\\d{3})");
    std::vector<OpenLeague> out;
    struct Above{
        QString text;
        Spot place;
    };
    std::vector<Above> above;               //  the lines since the last MAX CP
    //  How far apart the lines of one league are at most.  On the lists of 23 and 25 December 2026 (1768 wide) the lines of a name are 78 to 81 px apart
    //  and MAX CP is 88 to 89 px under them.  The title of the list is 217 px above the first name: what is left of it (LEAGUE, YOUR, OUR LEAGUE) became the
    //  first word of that name, and the weekly round would have made a tag with it in the game.
    const double apart = width * 0.075;
    Lines sorted = open_part(lines);
    std::stable_sort(sorted.begin(), sorted.end(), [](const Line& a, const Line& b){
        return a.y < b.y;
    });
    for (const Line& line : sorted){
        if (collapsed(line.text).contains(skip)){
            continue;
        }
        QString u;
        int x = line.x;
        if (!line.words.empty()){
            QStringList keep;
            int sum = 0;
            for (const Word& word : line.words){
                if (word.x >= width * 0.42){
                    keep << word.text;
                    sum += word.x;
                }
            }
            if (keep.isEmpty()){
                continue;
            }
            u = collapsed(keep.join(' '));
            x = floor_div(sum, (int)keep.size());
        }else if (line.x < width * 0.42){
            continue;
        }else{
            u = collapsed(line.text);
        }
        if (u.contains(max_cp)){
            int cap = 0;
            if (u.contains("NO LIMIT") || u.contains("UNLIMITED")){
                cap = 10000;
            }else{
                const QRegularExpressionMatch m = number.match(u);
                if (m.hasMatch()){
                    cap = (m.captured(1) + m.captured(2)).toInt();
                }
            }
            QStringList title;
            Spot place;                     //  the first line of the title
            int y = line.y;
            double reach = 2 * apart;       //  (the last line of a name is not always read)
            while (!above.empty() && y - above.back().place.second <= reach){
                title.prepend(above.back().text);
                place = above.back().place;
                y = place.second;
                reach = apart;
                above.pop_back();
            }
            above.clear();
            if (!title.isEmpty() && cap != 0){
                QString name = py_title(title.join(' '));
                name.replace("Go ", "GO ");
                name.replace("Laic", "LAIC");
                out.push_back(OpenLeague{name, cap, place.first, place.second});
            }
        }else if (u.contains(real_word) && !u.contains(skip)){
            above.push_back(Above{u, Spot(x, line.y)});
        }
    }
    return out;
}

std::vector<std::pair<QString, int>> read_leagues(const Lines& lines, int width){
    std::vector<std::pair<QString, int>> out;
    for (const OpenLeague& league : open_leagues(lines, width)){
        out.emplace_back(league.name, league.cp);
    }
    return out;
}

std::optional<OpenLeague> league_instead(const std::vector<OpenLeague>& open, const QString& league){
    const QStringList want = league_words(league);
    if (want.isEmpty()){
        return std::nullopt;
    }
    for (const OpenLeague& one : open){
        const QStringList have = league_words(one.name);
        if (std::all_of(want.begin(), want.end(), [&](const QString& w){
            return std::any_of(have.begin(), have.end(), [&](const QString& h){ return like(h, w); });
        })){
            return one;
        }
    }
    static const std::pair<const char*, int> LIMITS[] = {{"LITTLE", 500}, {"GREAT", 1500}, {"ULTRA", 2500}, {"MASTER", 10000}};
    for (const std::pair<const char*, int>& limit : LIMITS){
        if (std::none_of(want.begin(), want.end(), [&](const QString& w){ return like(w, limit.first); })){
            continue;
        }
        for (const OpenLeague& one : open){
            if (one.cp == limit.second){
                return one;
            }
        }
    }
    return std::nullopt;
}


//  ---------------------------------------------------------------------
//  Which screen
//  ---------------------------------------------------------------------

bool league_list(const Lines& lines, double k){
    if (phrase(lines, "CHOOSE YOUR LEAGUE")){
        return true;
    }
    const size_t open = open_leagues(lines, truncated(1768 * k)).size();
    return open >= 2 || (open == 1 && (phrase(lines, "YOUR LEAGUE") || glued(lines, "YOURLEAGUE")));
}

QString screen_kind(const Lines& lines, bool on_map, const QString& league, double k){
    if (on_map){
        return "map";
    }
    if (phrase(lines, "USE THIS PARTY") || phrase(lines, "CHOOSE YOUR PARTY") || glued(lines, "CHOOSEYOURPARTY")
        || glued(lines, "USETHISPARTY") || glued(lines, "RECOMMENDEDBATTLEPARTY")
    ){
        return "party";
    }
    if ((has(lines, "WELCOME") && has(lines, "BATTLE")) || phrase(lines, "RISE THROUGH THE RANKS", 0.75)){
        return "welcome";
    }
    if (phrase(lines, "GO BATTLE LEAGUE") ||
        (has(lines, "LONGEST") && has(lines, "STREAK")) ||
        (has(lines, "STARDUST") && has(lines, "EARNED")) ||
        (phrase(lines, "REWARD TIER") || phrase(lines, "BASIC REWARDS") || phrase(lines, "PREMIUM REWARDS"))
    ){
        return "home";
    }
    const std::vector<Word> ws = words_of(lines);
    for (const Word& w : ws){
        if (like(w.text, "ITEMS", 0.8) && 1250 * k < w.y && w.y < 1700 * k && w.x > 884 * k){
            for (const Word& other : ws){
                if (like(other.text, "POKEMON", 0.8) && std::abs(other.y - w.y) < 80 * k && other.x < 884 * k){
                    return "menu";
                }
            }
        }
    }
    int menu_words = 0;
    for (const char* menu : MENU_WORDS){
        for (const Word& w : ws){
            if (like(w.text, menu, 0.8)){
                menu_words++;
                break;
            }
        }
    }
    if (menu_words >= 4){
        return "menu";
    }
    const QString text = text_of(lines);
    if (text.contains("EXIT") && text.contains("TRAINER BATTLE")){
        return "exit_battle";
    }
    if (text.contains("EXIT") && (text.contains("CANCEL") || text.contains("POK"))){
        return "exit";
    }
    if (league_list(lines, k) || (!league.isEmpty() && !league_lines(lines, league).empty())){
        return "league";
    }
    return "other";
}


//  ---------------------------------------------------------------------
//  Where to tap
//  ---------------------------------------------------------------------

std::vector<Spot> menu_battle_spots(const Lines& lines, double k){
    std::vector<Spot> found;
    for (const Word& w : words_of(lines)){
        if (like(w.text, "BATTLE", 0.8) && w.x > 884 * k && 450 * k < w.y && w.y < 1250 * k){
            found.emplace_back(w.x, w.y);
        }
    }
    if (found.empty()){
        return {};
    }
    std::stable_sort(found.begin(), found.end(), [](const Spot& a, const Spot& b){
        return -a.first < -b.first;
    });
    const int x = found[0].first;
    const int y = found[0].second;
    return {{x, y + truncated(ICON_DY * k)}, {x, y}, {x, y + truncated((ICON_DY - 45) * k)}};
}

std::vector<Spot> home_battle_spots(const Lines& lines, double k){
    std::vector<Spot> found;
    for (const Word& w : words_of(lines)){
        if (like(w.text, "BATTLE", 0.8) && w.y > HOME_BUTTON_Y * k){
            found.emplace_back(w.x, w.y);
        }
    }
    std::stable_sort(found.begin(), found.end(), [](const Spot& a, const Spot& b){
        return -a.second < -b.second;
    });
    std::vector<Spot> spots;
    if (!found.empty()){
        const int x = found[0].first;
        const int y = found[0].second;
        spots.emplace_back(x, y);
        spots.emplace_back(x, y - truncated(45 * k));
    }
    for (const Spot& fallback : HOME_BUTTON_FALLBACK){
        spots.emplace_back(truncated(fallback.first * k), truncated(fallback.second * k));
    }
    return spots;
}

Spot home_button_fallback(size_t index){
    return HOME_BUTTON_FALLBACK[index];
}

bool max_battles_today(const Lines& lines){
    QStringList words;
    for (const Word& w : words_of(lines)){
        words << plain(w.text);
    }
    auto any = [&](const char* target, double threshold){
        for (const QString& w : words){
            if (like(w, target, threshold)){
                return true;
            }
        }
        return false;
    };
    return any("MAXIMUM", 0.8) && any("BATTLES", 0.8) && any("TODAY", 0.75);
}

std::vector<Spot> collect_spots(const Lines& lines, int height){
    std::vector<Spot> out;
    for (const Word& w : words_of(lines)){
        if (w.y > 0.75 * height && like(plain(w.text), "COLLECT", 0.8)){
            out.emplace_back(w.x, truncated(w.y - 0.035 * height));
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

QString claim_label(const Lines& lines, double k){
    for (const Line& line : lines){
        if (line.y > HOME_BUTTON_Y * k){
            for (const Word& w : line.words){
                for (const char* claim : CLAIM_WORDS){
                    if (like(plain(w.text), claim, 0.8)){
                        return line.text;
                    }
                }
            }
        }
    }
    return QString();
}

std::vector<NextWord> next_words(const Lines& lines, double k){
    std::vector<NextWord> out;
    for (const Word& w : words_of(lines)){
        if (w.y <= SCREEN_H * k / 3.0){
            continue;
        }
        const QString p = plain(w.text);
        bool match = false;
        for (const char* next : NEXT_WORDS){
            const QString n = QString::fromLatin1(next);
            if (p == n || (n.size() > 3 && like(p, n, 0.85))){
                match = true;
                break;
            }
        }
        if (match){
            out.push_back({w.text, w.x, w.y});
        }
    }
    std::stable_sort(out.begin(), out.end(), [](const NextWord& a, const NextWord& b){
        return -a.y < -b.y;
    });
    return out;
}

bool keep_off_label(const QString& text){
    for (const QString& word : py_split(text)){
        const QString p = plain(word);
        if (p.isEmpty()){
            continue;
        }
        for (const char* keep : KEEP_OFF_LABELS){
            if (p.startsWith(QLatin1String(keep))){
                return true;
            }
        }
    }
    return false;
}

bool go_on_label(const QString& text){
    const QString p = plain(text);
    if (p.isEmpty()){
        return false;
    }
    for (const char* label : GO_ON_LABELS){
        const QString g = QString::fromLatin1(label);
        if (p == g || (g.size() >= 4 && (p.contains(g) || like(p, g, 0.8)))){
            return true;
        }
    }
    return false;
}

QStringList danger_words(const Lines& lines){
    QStringList out;
    for (const Word& w : words_of(lines)){
        const QString p = plain(w.text);
        bool danger = false;
        for (const char* d : DANGER_WORDS){
            if (p.startsWith(QLatin1String(d))){
                danger = true;
                break;
            }
        }
        if (danger && !out.contains(p)){
            out << p;
        }
    }
    return out;
}

bool premium_above(const Lines& lines, double y){
    for (const Word& w : words_of(lines)){
        if (like(plain(w.text), "PREMIUM", 0.8) && w.y < y){
            return true;
        }
    }
    return false;
}

bool battle_words(const Lines& lines){
    for (const Word& w : words_of(lines)){
        const QString p = plain(w.text);
        if (p == "LEAGUE" || p == "PARTY" || p == "REWARDS" || p == "REWARD" || p == "RANK" || p == "BATTLE"){
            return true;
        }
    }
    return false;
}

ExitSpots exit_battle_spots(const Lines& lines, double k){
    ExitSpots out;
    for (const Word& w : words_of(lines)){
        if (w.text == "NO" && w.y > 900 * k){
            out.has_no = true;
            out.no = {w.x, w.y};
            break;
        }
    }
    bool has_title = false;
    int title = 0;
    for (const Line& line : lines){
        if (line.text.contains("EXIT") && line.text.contains("TRAINER")){
            has_title = true;
            title = line.y;
            break;
        }
    }
    if (out.has_no){
        out.yes = {out.no.first, out.no.second - truncated(YES_ABOVE_NO * k)};
    }else if (has_title && title != 0){            //  (Python: "elif title" is false for 0)
        out.yes = {truncated(EXIT_YES_FALLBACK.first * k), title + truncated(YES_BELOW_TITLE * k)};
    }else{
        out.yes = {truncated(EXIT_YES_FALLBACK.first * k), truncated(EXIT_YES_FALLBACK.second * k)};
    }
    return out;
}

QString party_title(const Lines& lines, double k){
    (void)k;
    for (size_t i = 0; i < lines.size(); i++){
        if (lines[i].text.contains("MAX CP") && i > 0){
            return lines[i - 1].text;
        }
    }
    return QString();
}

QStringList party_members(const Lines& lines, const QStringList& names){
    const QString text = norm(text_of(lines)).join(' ');
    QStringList out;
    for (const QString& n : names){
        const QString key = norm(n).join(' ');
        if (key.isEmpty()){
            continue;
        }
        bool found = text.contains(key);
        if (!found){
            for (const QString& w : py_split(text)){
                if (like(w, key, 0.8)){
                    found = true;
                    break;
                }
            }
        }
        if (found){
            out << n;
        }
    }
    return out;
}

std::vector<PartyCp> party_cps(const Lines& lines, int h){
    static const QRegularExpression not_digit("[^0-9]");
    static const QRegularExpression not_plain("[^A-Z0-9]");
    for (const Line& line : lines){
        if (line.y < 0.5 * h){
            continue;
        }
        std::vector<PartyCp> found;
        for (const Word& w : line.words){
            const QString digits = QString(w.text).remove(not_digit);
            const QString all = w.text.toUpper().remove(not_plain);
            if (digits.size() >= 2 && digits.size() <= 4 && digits.size() >= all.size() - 2){
                const int cp = digits.toInt();
                if (cp >= 10 && cp <= 9999){
                    found.push_back(PartyCp{cp, w.x, w.y});
                }
            }
        }
        if (!found.empty() && (found.size() >= 2 || QString(line.text).remove(' ').contains("CP"))){
            std::stable_sort(found.begin(), found.end(), [](const PartyCp& a, const PartyCp& b){ return a.x < b.x; });
            if (found.size() > 3){
                found.resize(3);
            }
            return found;
        }
    }
    return {};
}

std::vector<std::pair<QString, int>> party_names(const std::vector<PartyCp>& cps, const Lines& lines, int w){
    static const QRegularExpression not_letter("[^A-Z]");
    std::vector<std::pair<QString, int>> words;
    for (const Word& word : words_of(lines)){
        if (plain(word.text).remove(not_letter).size() >= 3){
            words.emplace_back(word.text, word.x);
        }
    }
    std::vector<std::tuple<int, size_t, size_t>> pairs;
    for (size_t i = 0; i < cps.size(); i++){
        for (size_t j = 0; j < words.size(); j++){
            const int d = std::abs(words[j].second - cps[i].x);
            if (d <= PARTY_NAME_X * w){
                pairs.emplace_back(d, i, j);
            }
        }
    }
    std::sort(pairs.begin(), pairs.end());
    std::vector<int> name(cps.size(), -1);
    std::vector<bool> used(words.size(), false);
    for (const std::tuple<int, size_t, size_t>& p : pairs){     //  (the nearest first, every name and every CP once)
        const size_t i = std::get<1>(p);
        const size_t j = std::get<2>(p);
        if (name[i] < 0 && !used[j]){
            name[i] = (int)j;
            used[j] = true;
        }
    }
    std::vector<std::pair<QString, int>> out;
    for (size_t i = 0; i < cps.size(); i++){
        if (name[i] >= 0){
            out.emplace_back(words[(size_t)name[i]].first, cps[i].cp);
        }
    }
    return out;
}

std::vector<int> party_missing_columns(const std::vector<PartyCp>& cps, int w){
    if (cps.empty() || cps.size() >= 3){
        return {};
    }
    bool taken[3] = {false, false, false};
    for (const PartyCp& c : cps){
        int best = 0;
        for (int k = 1; k < 3; k++){
            if (std::abs(c.x - PARTY_CP_COLUMNS[k] * w) < std::abs(c.x - PARTY_CP_COLUMNS[best] * w)){
                best = k;
            }
        }
        taken[best] = true;
    }
    std::vector<int> out;
    for (int k = 0; k < 3; k++){
        if (!taken[k]){
            out.push_back((int)(PARTY_CP_COLUMNS[k] * w));
        }
    }
    return out;
}

std::vector<std::pair<QString, int>> storage_tiles(const Lines& lines, int w, int h){
    std::vector<Word> words;
    for (const Word& word : words_of(lines)){
        if (word.y >= STORAGE_TOP * h){
            words.push_back(word);
        }
    }
    static const QRegularExpression cp_word("^CP([0-9]{2,4})$");
    static const QRegularExpression number("^([0-9]{2,4})$");
    static const QRegularExpression not_letter("[^A-Z]");
    struct Cp{ int cp; int x; int y; };
    std::vector<Cp> cps;
    for (size_t i = 0; i < words.size(); i++){
        const QString p = plain(words[i].text);
        QString digits;
        const QRegularExpressionMatch m = cp_word.match(p);
        if (m.hasMatch()){
            digits = m.captured(1);
        }else if (p == "CP" && i + 1 < words.size()){
            const Word& n = words[i + 1];
            const QRegularExpressionMatch d = number.match(plain(n.text));
            const int dx = n.x - words[i].x;
            if (d.hasMatch() && std::abs(n.y - words[i].y) < 0.02 * h && 0 < dx && dx < PARTY_NAME_X * w){
                digits = d.captured(1);
            }
        }
        if (!digits.isEmpty()){
            const int cp = digits.toInt();
            if (10 <= cp && cp <= 9999){
                cps.push_back(Cp{cp, words[i].x, words[i].y});
            }
        }
    }
    struct Name{ QString text; int x; int y; };
    std::vector<Name> names;
    for (const Word& word : words){
        const QString p = plain(word.text);
        if (QString(p).remove(not_letter).size() >= 3 && !p.startsWith("CP")){
            names.push_back(Name{p, word.x, word.y});
        }
    }
    //  Row after row (the row: y in steps of 5% of the height, rounded half to even as Python's round()), then left to right.
    std::stable_sort(cps.begin(), cps.end(), [h](const Cp& a, const Cp& b){
        const double ra = std::nearbyint(a.y / (0.05 * h));
        const double rb = std::nearbyint(b.y / (0.05 * h));
        return ra != rb ? ra < rb : a.x < b.x;
    });
    std::vector<std::pair<QString, int>> out;
    std::vector<bool> used(names.size(), false);
    for (const Cp& c : cps){
        int best = -1;
        int best_d = 0;
        for (size_t j = 0; j < names.size(); j++){
            if (used[j] || std::abs(names[j].x - c.x) > PARTY_NAME_X * w){
                continue;
            }
            const int dy = names[j].y - c.y;
            if (!(STORAGE_TILE_NAMES[0] * h <= dy && dy <= STORAGE_TILE_NAMES[1] * h)){
                continue;
            }
            const int d = std::abs(names[j].x - c.x) + std::abs(dy);
            if (best < 0 || d < best_d){
                best = (int)j;
                best_d = d;
            }
        }
        QString name;
        if (best >= 0){
            used[(size_t)best] = true;
            name = names[(size_t)best].text;
        }
        out.emplace_back(name, c.cp);
    }
    return out;
}

std::optional<int> party_tile_cp(const QString& text){
    static const QRegularExpression number("[0-9]+");
    const QString joined = QString(text).remove(' ');
    QRegularExpressionMatchIterator it = number.globalMatch(joined);
    while (it.hasNext()){
        const QString digits = it.next().captured(0);
        if (digits.size() >= 3 && digits.size() <= 4){
            const int cp = digits.toInt();
            if (cp >= 100 && cp <= 9999){
                return cp;
            }
        }
    }
    return std::nullopt;
}

QString party_tile_name(const QString& text){
    static const QRegularExpression not_letter("[^A-Z]");
    static const QRegularExpression space("\\s+");
    QString best;
    for (const QString& w : text.toUpper().split(space, Qt::SkipEmptyParts)){
        const QString letters = plain(w).remove(not_letter);
        if (letters.size() >= 3 && letters.size() > best.size()){
            best = letters;
        }
    }
    return best;
}


//  ---------------------------------------------------------------------
//  The fight
//  ---------------------------------------------------------------------

namespace{

QStringList plain_words(const Lines& lines){
    QStringList out;
    for (const Word& w : words_of(lines)){
        const QString p = plain(w.text);
        if (!p.isEmpty()){
            out << p;
        }
    }
    return out;
}

}

QString question_kind(const Lines& lines){
    const QStringList words = plain_words(lines);
    for (const QString& w : words){
        if (like(w, "SWITCH", 0.8)){
            return "switch";
        }
    }
    for (const QString& w : words){
        if (like(w, "REMAINING", 0.75) || w == "SHIELDS"){
            return "noshield";
        }
    }
    for (const QString& w : words){
        if (like(w, "INCOMING", 0.75) || w == "SHIELD" || w == "ATTACK" || w == "USE"){
            return "shield";
        }
    }
    return QString();
}

NameBox name_box(const Lines& lines){
    static const QRegularExpression with_cp("^CP(\\d{3,4})$");
    static const QRegularExpression number("^\\d{3,4}$");
    NameBox out;
    QStringList name;
    for (const Word& w : words_of(lines)){
        const QString p = plain(w.text);
        const QRegularExpressionMatch m = with_cp.match(p);
        if (m.hasMatch()){
            out.has_cp = true;
            out.cp = m.captured(1).toInt();
        }else if (p == "CP"){
            continue;
        }else if (number.match(p).hasMatch()){
            if (!out.has_cp || out.cp == 0){          //  (Python: "cp or int(plain)")
                out.has_cp = true;
                out.cp = p.toInt();
            }
        }else if (p.size() >= 3){
            bool letters = true;
            for (const QChar ch : p){
                if (ch < 'A' || ch > 'Z'){
                    letters = false;
                    break;
                }
            }
            if (letters){
                name << py_title(p);
            }
        }
    }
    out.name = name.join(' ');
    return out;
}

std::vector<std::pair<int, int>> popup_tiles(const Lines& lines){
    static const QRegularExpression tile("^[A-Z]{0,4}(\\d{3,4})$");
    std::vector<std::pair<int, int>> out;
    for (const Word& w : words_of(lines)){
        const QRegularExpressionMatch m = tile.match(plain(w.text));
        if (m.hasMatch()){
            out.emplace_back(m.captured(1).toInt(), w.x);
        }
    }
    std::stable_sort(out.begin(), out.end(), [](const std::pair<int, int>& a, const std::pair<int, int>& b){
        return a.second < b.second;
    });
    return out;
}

std::pair<QString, QString> button_texts(const Lines& lines, int width){
    std::vector<Word> words = words_of(lines);
    std::stable_sort(words.begin(), words.end(), [](const Word& a, const Word& b){
        return a.x < b.x;
    });
    QStringList left, right;
    for (const Word& w : words){
        ((double)w.x < width / 2.0 ? left : right) << w.text;
    }
    return {left.join(' '), right.join(' ')};
}

QString result_kind(const Lines& lines){
    const QStringList words = plain_words(lines);
    bool effort = false;
    bool victory = false;
    bool winner = false;
    for (const QString& w : words){
        effort |= like(w, "EFFORT", 0.8);
        victory |= like(w, "VICTORY", 0.8);
        winner |= like(w, "WINNER", 0.8);
    }
    if (effort || (words.contains("GOOD") && !victory)){
        return "loss";
    }
    if (victory || winner){
        return "win";
    }
    for (const Line& line : lines){
        QStringList ws;
        for (const Word& w : line.words){
            const QString p = plain(w.text);
            if (!p.isEmpty()){
                ws << p;
            }
        }
        for (qsizetype i = 0; i < ws.size(); i++){
            const QString& w = ws[i];
            if (w == "YOUWIN" || w == "YOUWINS"){
                return "win";
            }
            if (w == "YOU"){
                QString after;
                for (qsizetype j = i + 1; j < ws.size() && j < i + 3; j++){
                    after += ws[j];
                }
                after = after.left(3);
                if (after == "WIN" || after == "W1N" || after == "WLN"){
                    return "win";
                }
            }
        }
    }
    return QString();
}

QString result_word(const QString& text){
    QStringList words;
    for (const QString& w : py_split(text)){
        const QString p = plain(w);
        if (!p.isEmpty()){
            words << p;
        }
    }
    const QString joined = words.join(QString());
    bool effort = false;
    for (const QString& w : words){
        effort |= like(w, "EFFORT", 0.75);
    }
    if (joined.contains("EFFORT") || effort || (words.contains("GOOD") && !joined.contains("WIN"))){
        return "loss";
    }
    if (joined.contains("YOUWIN") || words.contains("WIN") || words.contains("WINS")){
        return "win";
    }
    return QString();
}

std::vector<Spot> party_use_spots(const Lines& lines, double k){
    std::vector<int> ys;
    for (const Line& line : lines){
        Lines one;
        Line single = line;
        single.x = 0;
        one.push_back(single);
        if (phrase(one, "USE THIS PARTY", 0.7)){
            ys.push_back(line.y);
        }
    }
    for (const Line& line : lines){
        if (line.text.contains("THIS PARTY") && !line.text.contains("CHOOSE")){
            ys.push_back(line.y);
        }
    }
    std::vector<Spot> spots;
    if (!ys.empty()){
        spots.emplace_back(truncated(PARTY_BUTTON_FALLBACK.first * k), *std::max_element(ys.begin(), ys.end()));
    }
    spots.emplace_back(truncated(PARTY_BUTTON_FALLBACK.first * k), truncated(PARTY_BUTTON_FALLBACK.second * k));
    return spots;
}


//  ---- the battle parties

namespace{

//  _line_is(): the letters (and &) of a line against those of a name.
QString letters_and(const QString& text){
    static const QRegularExpression other("[^A-Z&]+");
    return text.toUpper().remove(other);
}
bool line_is(const QString& text, const QString& name, double threshold = 0.85){
    return like(letters_and(text), letters_and(name), threshold);
}

//  re.fullmatch(r"[A-Z]{0,3}(\d{2,4})", _plain(word)): a CP number (with what OCR makes of the small CP in front), 10 to 9999.
std::optional<int> cp_word(const QString& word){
    static const QRegularExpression cp("^[A-Z]{0,3}([0-9]{2,4})$");
    const QRegularExpressionMatch m = cp.match(plain(word));
    if (!m.hasMatch()){
        return std::nullopt;
    }
    const int value = m.captured(1).toInt();
    if (value < 10 || value > 9999){
        return std::nullopt;
    }
    return value;
}

std::vector<int> cps_of(const std::vector<Word>& words){
    std::vector<std::pair<int, int>> found;
    for (const Word& w : words){
        const std::optional<int> cp = cp_word(w.text);
        if (cp.has_value()){
            found.emplace_back(*cp, w.x);
        }
    }
    std::stable_sort(found.begin(), found.end(), [](const std::pair<int, int>& a, const std::pair<int, int>& b){ return a.second < b.second; });
    std::vector<int> out;
    for (const auto& f : found){
        out.push_back(f.first);
    }
    return out;
}

}   //  namespace

const std::vector<std::pair<QString, int>>& party_section_names(){
    static const std::vector<std::pair<QString, int>> names = {
        {"GREAT LEAGUE", 1500}, {"ULTRA LEAGUE", 2500}, {"MASTER LEAGUE", 10000}, {"GYMS & RAIDS", 0}, {"POWER SPOTS", 0},
    };
    return names;
}

int section_cap(const QString& title){
    const QStringList words = norm(title);
    for (const auto& s : party_section_names()){
        if (s.second == 0){
            continue;
        }
        bool all = true;
        for (const QString& w : norm(s.first)){
            if (!words.contains(w)){
                all = false;
                break;
            }
        }
        if (all){
            return s.second;
        }
    }
    return 0;
}

std::vector<PartySection> party_sections(const Lines& lines){
    std::vector<PartySection> out;
    for (const Line& line : lines){
        for (const auto& s : party_section_names()){
            if (line_is(line.text, s.first)){
                out.push_back(PartySection{s.first, s.second, line.y});
                break;
            }
        }
    }
    std::stable_sort(out.begin(), out.end(), [](const PartySection& a, const PartySection& b){ return a.y < b.y; });
    return out;
}

QString party_screen(const Lines& lines, int h){
    if (phrase(lines, "SET BATTLE PARTY NAME", 0.75) || glued(lines, "SETBATTLEPARTYNAME")){
        return "name";
    }
    bool search = false;
    bool cancel = false;
    for (const Word& w : words_of(lines)){
        if (like(plain(w.text), "SEARCH", 0.8)){
            search = true;
        }
        if (like(plain(w.text), "CANCEL", 0.8) && w.y > 0.85 * h){
            cancel = true;
        }
    }
    if (search && cancel){
        return "picker";
    }
    if (!party_sections(lines).empty() && !phrase(lines, "GO BATTLE LEAGUE")){
        return "tab";
    }
    return "";
}

bool battle_tabs(const Lines& lines){
    return phrase(lines, "BATTLE PARTY") || glued(lines, "BATTLEPARTY");
}

Spot party_tab_spot(const Lines& lines, int w, int h){
    for (const Word& word : words_of(lines)){
        if (word.y < 0.12 * h && word.x > 0.5 * w && like(plain(word.text), "PARTY", 0.8)){
            return {word.x, word.y};
        }
    }
    return {truncated(PARTY_TAB[0] * w), truncated(PARTY_TAB[1] * h)};
}

QString party_name(const QString& text){
    static const QRegularExpression not_letter("[^A-Z]");
    QStringList words = py_split(text);
    while (words.size() > 1 && QString(plain(words.last())).remove(not_letter).size() <= 1){
        words.removeLast();
    }
    return words.join(' ');
}

double party_width(int w, int h){
    return std::min((double)w, h * 9.0 / 16.0);
}

//  The words of a card's line that are left of its pencil and its trash can (27 December 2026: 'ALPLAYSALL 7 UI' was the name and those two, and no
//  name of ours any more).
static std::vector<Word> name_words(const Line& line, int w, int h){
    const double signs = 0.5 * w + (PARTY_SIGNS_X - 0.5) * party_width(w, h);
    std::vector<Word> out;
    std::copy_if(line.words.begin(), line.words.end(), std::back_inserter(out), [&](const Word& word){ return word.x < signs; });
    return out;
}

QString card_name(const Line& line, int w, int h){
    QStringList words;
    for (const Word& word : name_words(line, w, h)){
        words.append(word.text);
    }
    return party_name(words.join(' '));
}

bool is_own_party(const QString& name){
    return line_is(name, QString(PARTY_NAME).toUpper(), 0.8);
}

std::vector<PartyCard> party_cards(const Lines& lines, double top, double bottom, int h, int w){
    struct Row{
        QString text;
        int y;
        std::vector<int> cps;
        QString name;
        bool number;                            //  a number stands where the name of a card is
    };
    std::vector<Row> rows;
    for (const Line& line : lines){
        if (top < line.y && line.y < bottom){
            rows.push_back(Row{line.text, line.y, cps_of(line.words), w > 0 ? card_name(line, w, h) : party_name(line.text),
                !cps_of(w > 0 ? name_words(line, w, h) : line.words).empty()});
        }
    }
    std::vector<PartyCard> cards;
    std::vector<int> used;
    for (const Row& row : rows){
        if (row.cps.empty() || (!QString(row.text).remove(' ').contains("CP") && row.cps.size() < 2)){
            continue;
        }
        const Row* best = nullptr;
        for (const Row& r2 : rows){
            const int d = row.y - r2.y;
            if (PARTY_CP_BELOW[0] * h <= d && d <= PARTY_CP_BELOW[1] * h && !r2.number){
                //  min() of (distance, text, y): the nearest, then the text, then the height
                if (best == nullptr || std::make_tuple(d, r2.text, r2.y) < std::make_tuple(row.y - best->y, best->text, best->y)){
                    best = &r2;
                }
            }
        }
        if (best == nullptr){
            continue;
        }
        used.push_back(best->y);
        PartyCard card{best->name, best->y, row.cps};
        if (card.cps.size() > 3){
            card.cps.resize(3);
        }
        cards.push_back(card);
    }
    for (const Row& row : rows){
        if (std::find(used.begin(), used.end(), row.y) != used.end() || row.number){
            continue;
        }
        bool empty = line_is(row.name, "NEW PARTY") || line_is(row.name, QString(PARTY_NAME).toUpper());
        if (w > 0 && !empty){                   //  (a name that the player chose, or ours misread)
            empty = is_own_party(row.name) || std::any_of(rows.begin(), rows.end(), [&](const Row& below){
                const int d = below.y - row.y;
                return PARTY_CP_BELOW[0] * h <= d && d <= PARTY_CP_BELOW[1] * h && line_is(below.text, "SELECT YOUR POKEMON");
            });
        }
        if (empty){
            cards.push_back(PartyCard{row.name, row.y, {}});
        }
    }
    std::stable_sort(cards.begin(), cards.end(), [](const PartyCard& a, const PartyCard& b){ return a.y < b.y; });
    return cards;
}

std::vector<Spot> slot_spots(int card_y, int w, int h){
    std::vector<Spot> out;
    const double width = party_width(w, h);
    for (double x : PARTY_SLOT_X){
        out.emplace_back(truncated(0.5 * w + (x - 0.5) * width), truncated(card_y + PARTY_SLOT_BELOW * width));
    }
    return out;
}

std::optional<Spot> picker_first(const Lines& lines, int w, int h){
    double search = PICKER_SEARCH[1] * h;
    for (const Word& word : words_of(lines)){
        if (like(plain(word.text), "SEARCH", 0.8)){
            search = word.y;
            break;
        }
    }
    std::vector<std::pair<int, int>> found;     //  (y of the line, x of the number)
    for (const Line& line : lines){
        if (line.y <= search + 0.02 * h || line.y > 0.88 * h){
            continue;
        }
        for (const Word& word : line.words){
            if (cp_word(word.text).has_value()){
                found.emplace_back(line.y, word.x);
            }
        }
    }
    if (found.empty()){
        return std::nullopt;
    }
    //  min() with the key (round(y / (0.03 h)), x): the first of the top row, from the left
    size_t best = 0;
    auto key = [&](size_t i){ return std::make_pair(std::nearbyint(found[i].first / (0.03 * h)), (double)found[i].second); };
    for (size_t i = 1; i < found.size(); i++){
        if (key(i) < key(best)){
            best = i;
        }
    }
    const double x = std::min((double)found[best].second, 0.85 * w);
    return Spot{truncated(x), truncated(found[best].first + 0.05 * h)};
}


//  ---------------------------------------------------------------------
//  The test: the answers of battle_nav.py
//  ---------------------------------------------------------------------

namespace{

Lines lines_of(const QJsonArray& array){
    Lines out;
    for (const QJsonValue& value : array){
        const QJsonArray line = value.toArray();
        Line item;
        item.text = line.at(0).toString();
        item.x = line.at(1).toInt();
        item.y = line.at(2).toInt();
        for (const QJsonValue& w : line.at(3).toArray()){
            const QJsonArray word = w.toArray();
            item.words.push_back({word.at(0).toString(), word.at(1).toInt(), word.at(2).toInt()});
        }
        out.push_back(item);
    }
    return out;
}

QJsonArray spot_json(const Spot& spot){
    return QJsonArray{spot.first, spot.second};
}
QJsonArray spots_json(const std::vector<Spot>& spots){
    QJsonArray out;
    for (const Spot& spot : spots){
        out.append(spot_json(spot));
    }
    return out;
}
QJsonArray strings_json(const QStringList& list){
    QJsonArray out;
    for (const QString& s : list){
        out.append(s);
    }
    return out;
}

//  What the port answers for one case of the file, as the file has it; "known" is false for a function
//  that this port has not got.
QJsonValue answer(const QString& fn, const QJsonObject& c, const Lines& lines, bool& known){
    known = true;
    const double k = c.contains("k") ? c.value("k").toDouble() : 1.0;
    const QString league = c.value("league").toString();
    const QString text = c.value("text").toString();
    if (fn == "like"){
        return like(c.value("word").toString(), c.value("target").toString(), c.value("th").toDouble());
    }
    if (fn == "plain"){
        return plain(text);
    }
    if (fn == "league_words"){
        return strings_json(league_words(text));
    }
    if (fn == "section_cap"){
        return section_cap(text);
    }
    if (fn == "is_own_party"){
        return is_own_party(text);
    }
    if (fn == "keep_off_label"){
        return keep_off_label(text);
    }
    if (fn == "go_on_label"){
        return go_on_label(text);
    }
    if (fn == "result_word"){
        return result_word(text);
    }
    if (fn == "reads"){
        return reads(lines, c.value("n").toInt());
    }
    if (fn == "hatching"){
        return hatching(lines);
    }
    if (fn == "bag_full_popup"){
        return bag_full_popup(lines);
    }
    if (fn == "storage_full_popup"){
        return storage_full_popup(lines);
    }
    if (fn == "hatched_page"){
        return hatched_page(lines);
    }
    if (fn == "reads_private"){
        return reads_private(lines, c.value("n").toInt());
    }
    if (fn == "screen_kind"){
        return screen_kind(lines, c.value("on_map").toBool(), league, k);
    }
    if (fn == "league_lines"){
        QJsonArray out;
        for (const LeagueLine& line : league_lines(lines, league)){
            out.append(QJsonArray{line.text, line.x, line.y});
        }
        return out;
    }
    if (fn == "read_leagues"){
        QJsonArray out;
        for (const std::pair<QString, int>& league_cap : read_leagues(lines, c.value("width").toInt())){
            out.append(QJsonArray{league_cap.first, league_cap.second});
        }
        return out;
    }
    if (fn == "menu_battle_spots"){
        return spots_json(menu_battle_spots(lines, k));
    }
    if (fn == "home_battle_spots"){
        return spots_json(home_battle_spots(lines, k));
    }
    if (fn == "max_battles_today"){
        return max_battles_today(lines);
    }
    if (fn == "collect_spots"){
        return spots_json(collect_spots(lines, c.value("height").toInt()));
    }
    if (fn == "claim_label"){
        return claim_label(lines, k);
    }
    if (fn == "next_words"){
        QJsonArray out;
        for (const NextWord& word : next_words(lines, k)){
            out.append(QJsonArray{word.text, word.x, word.y});
        }
        return out;
    }
    if (fn == "danger_words"){
        return strings_json(danger_words(lines));
    }
    if (fn == "premium_above"){
        return premium_above(lines, c.value("y").toInt());
    }
    if (fn == "battle_words"){
        return battle_words(lines);
    }
    if (fn == "exit_battle_spots"){
        const ExitSpots spots = exit_battle_spots(lines, k);
        QJsonObject out;
        out.insert("yes", spot_json(spots.yes));
        out.insert("no", spots.has_no ? QJsonValue(spot_json(spots.no)) : QJsonValue(QJsonValue::Null));
        return out;
    }
    if (fn == "party_title"){
        return party_title(lines, k);
    }
    if (fn == "party_cps"){
        QJsonArray out;
        for (const PartyCp& p : party_cps(lines, c.value("height").toInt())){
            out.append(QJsonArray{p.cp, p.x, p.y});
        }
        return out;
    }
    if (fn == "party_names"){
        std::vector<PartyCp> cps;
        for (const QJsonValue& v : c.value("cps").toArray()){
            const QJsonArray p = v.toArray();
            cps.push_back(PartyCp{p.at(0).toInt(), p.at(1).toInt(), p.at(2).toInt()});
        }
        QJsonArray out;
        for (const std::pair<QString, int>& n : party_names(cps, lines, c.value("width").toInt())){
            out.append(QJsonArray{n.first, n.second});
        }
        return out;
    }
    if (fn == "party_tile_name"){
        return party_tile_name(c.value("text").toString());
    }
    if (fn == "storage_tiles"){
        QJsonArray out;
        for (const std::pair<QString, int>& n : storage_tiles(lines, c.value("width").toInt(), c.value("height").toInt())){
            out.append(QJsonArray{n.first, n.second});
        }
        return out;
    }
    if (fn == "party_tile_cp"){
        const std::optional<int> cp = party_tile_cp(c.value("text").toString());
        return cp.has_value() ? QJsonValue(*cp) : QJsonValue(QJsonValue::Null);
    }
    if (fn == "party_missing_columns"){
        std::vector<PartyCp> cps;
        for (const QJsonValue& v : c.value("cps").toArray()){
            const QJsonArray p = v.toArray();
            cps.push_back(PartyCp{p.at(0).toInt(), p.at(1).toInt(), p.at(2).toInt()});
        }
        QJsonArray out;
        for (const int x : party_missing_columns(cps, c.value("width").toInt())){
            out.append(x);
        }
        return out;
    }
    if (fn == "party_screen"){
        return party_screen(lines, c.value("height").toInt());
    }
    if (fn == "party_sections"){
        QJsonArray out;
        for (const PartySection& s : party_sections(lines)){
            out.append(QJsonArray{s.name, s.cap, s.y});
        }
        return out;
    }
    if (fn == "party_cards"){
        QJsonArray out;
        for (const PartyCard& card : party_cards(lines, c.value("top").toDouble(), c.value("bottom").toDouble(), c.value("height").toInt())){
            QJsonArray cps;
            for (int cp : card.cps){
                cps.append(cp);
            }
            out.append(QJsonObject{{"name", card.name}, {"y", card.y}, {"cps", cps}});
        }
        return out;
    }
    if (fn == "battle_tabs"){
        return battle_tabs(lines);
    }
    if (fn == "party_tab_spot"){
        return spot_json(party_tab_spot(lines, c.value("width").toInt(), c.value("height").toInt()));
    }
    if (fn == "picker_first"){
        const std::optional<Spot> spot = picker_first(lines, c.value("width").toInt(), c.value("height").toInt());
        return spot.has_value() ? QJsonValue(spot_json(*spot)) : QJsonValue();
    }
    if (fn == "party_members"){
        QStringList names;
        for (const QJsonValue& name : c.value("names").toArray()){
            names << name.toString();
        }
        return strings_json(party_members(lines, names));
    }
    if (fn == "question_kind"){
        return question_kind(lines);
    }
    if (fn == "name_box"){
        const NameBox box = name_box(lines);
        return QJsonArray{box.name, box.has_cp ? QJsonValue(box.cp) : QJsonValue(QJsonValue::Null)};
    }
    if (fn == "popup_tiles"){
        QJsonArray out;
        for (const std::pair<int, int>& tile : popup_tiles(lines)){
            out.append(QJsonArray{tile.first, tile.second});
        }
        return out;
    }
    if (fn == "button_texts"){
        const std::pair<QString, QString> texts = button_texts(lines, c.value("width").toInt());
        return QJsonArray{texts.first, texts.second};
    }
    if (fn == "result_kind"){
        return result_kind(lines);
    }
    if (fn == "party_use_spots"){
        return spots_json(party_use_spots(lines, k));
    }
    known = false;
    return QJsonValue();
}

}

int run_nav_checks(const QString& golden, QStringList& report){
    QFile file(golden);
    if (!file.open(QIODevice::ReadOnly)){
        report << "FAILED: the answers of battle_nav.py are not there: " + golden;
        return 1;
    }
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    const QJsonObject screens = root.value("screens").toObject();
    const QJsonArray cases = root.value("cases").toArray();
    if (screens.isEmpty() || cases.isEmpty()){
        report << "FAILED: the file of answers of battle_nav.py is empty or not right: " + golden;
        return 1;
    }
    QHash<QString, Lines> parsed;
    for (auto it = screens.begin(); it != screens.end(); ++it){
        parsed.insert(it.key(), lines_of(it.value().toArray()));
    }

    int wrong = 0;
    int shown = 0;
    QHash<QString, int> per_function;
    for (const QJsonValue& value : cases){
        const QJsonObject c = value.toObject();
        const QString fn = c.value("fn").toString();
        const Lines lines = parsed.value(c.value("screen").toString());
        bool known = false;
        const QJsonValue got = answer(fn, c, lines, known);
        per_function[fn]++;
        if (known && got == c.value("out")){
            continue;
        }
        wrong++;
        if (shown++ < 25){
            report << "FAILED: " + fn + (c.contains("screen") ? " on " + c.value("screen").toString() : QString())
                + (known ? "" : " (not in the port)")
                + ": battle_nav.py says " + QString::fromUtf8(QJsonDocument(QJsonArray{c.value("out")}).toJson(QJsonDocument::Compact))
                + ", the port says " + QString::fromUtf8(QJsonDocument(QJsonArray{got}).toJson(QJsonDocument::Compact));
        }
    }
    QStringList functions = per_function.keys();
    functions.sort();
    report << QString("%1 answers of battle_nav.py on %2 screens in %3 functions: %4 differ")
        .arg(cases.size()).arg(screens.size()).arg(functions.size()).arg(wrong);
    return wrong;
}


}
}
}
}

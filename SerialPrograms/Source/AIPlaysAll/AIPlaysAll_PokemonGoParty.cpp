/*  AIPlaysAll Pokemon GO Party (the battle parties of the Pokémon GO bot: what the pictures say)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See AIPlaysAll_PokemonGoParty.h.
 *
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <opencv2/imgproc.hpp>
#include <QHash>
#include <QRegularExpression>
#include "AIPlaysAll_PokemonGoParty.h"
#include "AIPlaysAll_PokemonGoVision.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Party{

namespace{

//  Places on the party screen, in fractions of the screen (1768 x 2208).
const double USE_BOX[4] = {0.855, 0.885, 0.36, 0.64};       //  the middle of USE THIS PARTY (top, bottom, left, right)
const double CP_Y = 0.674;                                  //  the row of the CP numbers, when none is read
const double TILE_HALF = 0.055;                             //  half a tile
const double TILE_Y[2] = {0.030, 0.150};                    //  the tile and the name that is under it, under the row of the CP
const double NAME_Y[2] = {0.136, 0.150};                    //  the name alone
const double TAP_Y = 0.075;                                 //  the middle of the tile
const double TILE_BELOW = 0.05;                             //  in the list of the Pokémon: where a tile is tapped, under the middle of its CP ...
const double CP_HALF = 0.018;                               //  ... and half the height of the row of that CP
const int DARK = 130;                                       //  letters and a Pokémon that takes part have pixels darker than this ...
const double DARK_SHARE = 0.003;                            //  ... and a faded one has none

//  How far the field and the OK of 'Set battle party name' are on the way from its title to its CANCEL.  The dialog grows with the width of the screen: on
//  an unfolded phone (1768 x 2208, 24 December) they are at 0.406 and 0.565 of the height, on a narrow one at Nav::PARTY_NAME_FIELD and PARTY_NAME_OK;
//  this part is the same on both.
const double NAME_FIELD = 0.291;
const double NAME_OK = 0.687;
const double GREEN_REACH = 0.1;                             //  a green button farther above or under its place (part of the height) is another one
const double FIELD_HALF = 0.03;                             //  what is typed is not farther than this from the middle of the search field

bool usable(const cv::Mat& img){
    return !img.empty() && img.type() == CV_8UC3;
}

cv::Mat part(const cv::Mat& img, double y0, double y1, double x0, double x1){
    const int top = std::clamp((int)(y0 * img.rows), 0, img.rows);
    const int bottom = std::clamp((int)(y1 * img.rows), top, img.rows);
    const int left = std::clamp((int)(x0 * img.cols), 0, img.cols);
    const int right = std::clamp((int)(x1 * img.cols), left, img.cols);
    return img(cv::Range(top, bottom), cv::Range(left, right));
}

//  What the brightness of the picture has to be multiplied by for its whitest pixels to be white (a screen that is dimmed is dark all over).
double whiten(const cv::Mat& img){
    std::array<int, 256> count{};
    int total = 0;
    for (int y = 0; y < img.rows; y += 4){
        const cv::Vec3b* row = img.ptr<cv::Vec3b>(y);
        for (int x = 0; x < img.cols; x += 4){
            count[(size_t)std::max({row[x][0], row[x][1], row[x][2]})]++;
            total++;
        }
    }
    int above = 0;
    for (int v = 255; v > 0; v--){
        above += count[(size_t)v];
        if (above > total / 200){
            return 255.0 / v;
        }
    }
    return 1.0;
}

double dark_share(const cv::Mat& shot, double gain, double y0, double y1, double x){
    const cv::Mat box = part(shot, y0, y1, x - TILE_HALF, x + TILE_HALF);
    if (box.empty()){
        return 1.0;
    }
    cv::Mat gray;
    cv::cvtColor(box, gray, cv::COLOR_BGR2GRAY);
    return (double)cv::countNonZero(gray < DARK / gain) / (double)gray.total();
}

//  The number over each tile (nothing where none is read) and the height of their row.
struct Row{
    std::array<std::optional<Nav::PartyCp>, 3> cps;
    double y = CP_Y;
};
Row row_of(const cv::Mat& shot, const std::vector<Nav::PartyCp>& cps){
    Row out;
    int top = shot.rows;
    for (const Nav::PartyCp& cp : cps){
        out.cps[(size_t)column_of(cp, shot.cols)] = cp;
        top = std::min(top, cp.y);
    }
    if (!cps.empty()){
        out.y = (double)top / shot.rows;
    }
    return out;
}

//  A text as it is compared with what was typed: the letters that the reader takes for a digit are that digit.
QString folded(const QString& text){
    static const QHash<QChar, QChar> digits{{'O', '0'}, {'Q', '0'}, {'I', '1'}, {'L', '1'}, {'Z', '2'}, {'S', '5'}, {'G', '6'}, {'B', '8'}};
    QString out = Nav::plain(text);
    for (QChar& ch : out){
        ch = digits.value(ch, ch);
    }
    return out;
}

//  The search field shows the name and the CP: "< PALKIA&CP4654 C)" is what the reader made of it on 28 December 2026 (the arrow and the cross are next
//  to the field).  Every digit has to be there: with one less the list shows nothing either.  And nothing else is in the field: when the keyboard was not
//  open yet for the keys that empty it, the last search is still there ("DIALGA&CP4100PALKIA&CP4654"), and the list shows nothing for the two of them.
bool shows_search(const Nav::Lines& lines, const QString& name, int cp, int h, int search_y){
    std::vector<std::pair<int, QString>> words;
    for (const Nav::Line& line : lines){
        for (const Nav::Word& word : line.words){
            if (std::abs(word.y - search_y) < FIELD_HALF * h){
                words.emplace_back(word.x, folded(word.text));
            }
        }
    }
    std::stable_sort(words.begin(), words.end(), [](const auto& a, const auto& b){ return a.first < b.first; });
    QStringList read;
    for (const std::pair<int, QString>& word : words){
        read << word.second;
    }
    QString want;
    for (const QChar ch : folded(name)){
        want += QString(ch) + " ?";
    }
    //  (the & can be read as a letter, and the arrow and the cross as one or two)
    const QRegularExpression typed("^(?:[A-Z0-9]{0,2} )*" + want + ".? ?C ?P ?" + QString::number(cp) + "[A-Z]{0,2}(?: [A-Z0-9]{0,2})*$");
    return typed.match(read.join(' ')).hasMatch();
}

//  How many Pokémon the list says that it shows, under POKÉMON at the top: "(27)" next to a magnifying glass while there is a search ("Q (0)" is what
//  was read on 28 December).  Nothing when it is not read.
std::optional<int> shown_count(const Nav::Lines& lines, int w, int h, int search_y){
    static const QRegularExpression number("^[^0-9(]*\\(([0-9OQ]{1,4})\\)?$|^([0-9OQ]{1,4})\\)$");
    for (const Nav::Line& line : lines){
        for (const Nav::Word& title : line.words){
            if (title.y >= search_y || !Nav::like(Nav::plain(title.text), "POKEMON", 0.8)){
                continue;
            }
            for (const Nav::Line& below : lines){
                for (const Nav::Word& word : below.words){
                    const QRegularExpressionMatch m = number.match(word.text.toUpper());
                    if (m.hasMatch() && word.y > title.y + 0.005 * h && word.y < std::min(title.y + 0.08 * h, (double)search_y)
                        && std::abs(word.x - title.x) < 0.15 * w){
                        return (m.captured(1) + m.captured(2)).replace('O', '0').replace('Q', '0').toInt();
                    }
                }
            }
        }
    }
    return std::nullopt;
}

bool same_name(const QString& a, const QString& b){
    return !a.isEmpty() && !b.isEmpty() && Nav::similarity(a.toUpper(), b.toUpper()) >= 0.8;
}

//  The place of the first tile of the list, which is where one alone stands: from the top of its CP to its feet, under the search field in heights of a
//  narrow screen (picker_tiles() scales them), and its sides.
const double FIRST_Y[2] = {0.082, 0.185};
const double FIRST_X[2] = {0.06, 0.30};
const double FIRST_CP_Y[2] = {0.084, 0.108};                //  its CP alone
cv::Mat first_tile(const cv::Mat& list, int search_y, const double (&y)[2]){
    const double search = (double)search_y / list.rows;
    const double scale = std::max(search / Nav::PICKER_SEARCH[1], 1.0);
    return part(list, search + y[0] * scale, search + y[1] * scale, FIRST_X[0], FIRST_X[1]);
}
bool nothing_there(const cv::Mat& list, int search_y){
    if (!usable(list)){
        return false;
    }
    const cv::Mat box = first_tile(list, search_y, FIRST_Y);
    if (box.empty()){
        return false;
    }
    cv::Mat gray;
    cv::cvtColor(box, gray, cv::COLOR_BGR2GRAY);
    return cv::mean(gray)[0] > 200 && cv::countNonZero(gray < DARK) == 0;
}

//  The letters of a pale CP are 163 to 190 bright on 252 (the dark ones are 99): a part of the list with letters like that, and none that are dark.
const int LIGHT = 225;                                      //  letters are darker than this, dark or pale
const double LIGHT_SHARE = 0.02;
bool pale_letters(const cv::Mat& box, double gain){
    if (box.empty()){
        return false;
    }
    cv::Mat gray;
    cv::cvtColor(box, gray, cv::COLOR_BGR2GRAY);
    const double all = (double)gray.total();
    return cv::countNonZero(gray < DARK / gain) < DARK_SHARE * all && cv::countNonZero(gray < LIGHT / gain) >= LIGHT_SHARE * all;
}

//  The search for another Pokémon in the list.
const double NEAR_TOP = 0.93;                               //  first the ones from this share of the highest CP of the league ...
const double HALF = 0.50;                                   //  ... then down to WEAK, to this share, and what is left
const int NAMES_MISSING = 3;                                //  this many Pokémon of the teams file that are not in the list any more: no more of them
const int SAME_AGAIN = 3;                                   //  a search that only shows the kinds of the party is done again without those, this often at most
const int ERASE = 40;                                       //  letters taken out of the search field when it is not known what is in it
const double SWAP_SECONDS = 60;                             //  no new search that would end later than this (it was up to 322 seconds with slow keys)
const int TAKES = 2;                                        //  the tile and DONE are tapped this often when the list stays open
const int REFUSED = 2;                                      //  the list stayed open for this many Pokémon: no other one is tried

}   //  namespace


cv::Mat letters_only(const cv::Mat& shot){
    if (!usable(shot)){
        return shot;
    }
    cv::Mat gray, out;
    cv::cvtColor(shot, gray, cv::COLOR_BGR2GRAY);
    cv::cvtColor(gray >= DARK, out, cv::COLOR_GRAY2BGR);
    return out;
}

QString not_sure(const cv::Mat& list, const std::vector<Nav::Lines>& looks, const QString& name, int cp, int search_y){
    bool typed = false;
    std::optional<int> count;
    for (const Nav::Lines& lines : looks){
        const std::vector<Tile> tiles = picker_tiles(lines, list.cols, list.rows, search_y);
        if (!tiles.empty()){
            return QString("it shows CP %1").arg(tiles[0].cp);
        }
        typed = typed || shows_search(lines, name, cp, list.rows, search_y);
        if (const std::optional<int> read = shown_count(lines, list.cols, list.rows, search_y)){
            count = std::max(count.value_or(0), *read);
        }
    }
    if (!typed){
        return "what was typed is not read in the search field";
    }
    if (count.has_value()){
        return *count == 0 ? QString() : QString("it says that it shows %1").arg(*count);
    }
    return nothing_there(list, search_y) ? QString() : QString("there is something in it that is not read");
}

bool is_pale(const cv::Mat& list, const Nav::Spot& at){
    if (!usable(list)){
        return false;
    }
    const double x = (double)at.first / list.cols;
    const double y = (double)at.second / list.rows - TILE_BELOW;
    return pale_letters(part(list, y - CP_HALF, y + CP_HALF, x - TILE_HALF, x + TILE_HALF), whiten(list));
}

bool pale_alone(const cv::Mat& list, const std::vector<Nav::Lines>& looks, const QString& name, int cp, int search_y){
    if (!usable(list)){
        return false;
    }
    bool typed = false;
    std::optional<int> count;
    for (const Nav::Lines& lines : looks){
        typed = typed || shows_search(lines, name, cp, list.rows, search_y);
        if (const std::optional<int> read = shown_count(lines, list.cols, list.rows, search_y)){
            count = std::max(count.value_or(0), *read);
        }
    }
    return typed && count == 1 && pale_letters(first_tile(list, search_y, FIRST_CP_Y), whiten(list));
}

const Nav::Word* search_word(const Nav::Lines& lines){
    for (const Nav::Line& line : lines){
        for (const Nav::Word& word : line.words){
            if (Nav::like(Nav::plain(word.text), "SEARCH", 0.8)){
                return &word;
            }
        }
    }
    return nullptr;
}

const Nav::Word* cancel_word(const Nav::Lines& lines, int h){
    for (const Nav::Line& line : lines){
        for (const Nav::Word& word : line.words){
            if (word.y > 0.85 * h && Nav::like(Nav::plain(word.text), "CANCEL", 0.8)){
                return &word;
            }
        }
    }
    return nullptr;
}

bool use_off(const cv::Mat& shot){
    if (!usable(shot)){
        return false;
    }
    const cv::Mat box = part(shot, USE_BOX[0], USE_BOX[1], USE_BOX[2], USE_BOX[3]);
    if (box.empty()){
        return false;
    }
    cv::Mat bright, hsv;
    box.convertTo(bright, -1, whiten(shot));
    cv::cvtColor(bright, hsv, cv::COLOR_BGR2HSV);
    int pale = 0;
    int vivid = 0;
    for (int y = 0; y < hsv.rows; y++){
        const cv::Vec3b* row = hsv.ptr<cv::Vec3b>(y);
        for (int x = 0; x < hsv.cols; x++){
            const int hue = row[x][0], sat = row[x][1], val = row[x][2];
            pale += hue >= 70 && hue <= 110 && sat >= 12 && sat <= 80 && val >= 180;
            vivid += hue >= 45 && hue <= 100 && sat > 90;
        }
    }
    const double all = (double)hsv.total();
    return pale >= 0.6 * all && vivid < 0.2 * all;
}

std::vector<int> slots_out(const cv::Mat& shot, const std::vector<Nav::PartyCp>& cps){
    std::vector<int> out;
    if (!usable(shot)){
        return out;
    }
    const double gain = whiten(shot);
    const Row row = row_of(shot, cps);
    for (int i = 0; i < 3; i++){
        const bool faded = dark_share(shot, gain, row.y + TILE_Y[0], row.y + TILE_Y[1], TILE_X[i]) < DARK_SHARE;
        //  An empty slot has a grey + in it, no number above it and no name under it.
        const bool missing = !row.cps[(size_t)i].has_value()
            && dark_share(shot, gain, row.y + NAME_Y[0], row.y + NAME_Y[1], TILE_X[i]) < DARK_SHARE;
        if (faded || missing){
            out.push_back(i);
        }
    }
    return out;
}

int column_of(const Nav::PartyCp& cp, int w){
    int best = 0;
    for (int i = 1; i < 3; i++){
        if (std::abs((double)cp.x / w - TILE_X[i]) < std::abs((double)cp.x / w - TILE_X[best])){
            best = i;
        }
    }
    return best;
}

bool is_cup(const Nav::Lines& screen, int h, const QString& league){
    QStringList words = Nav::league_words(league);
    for (const Nav::Line& line : screen){
        if (line.y < 0.5 * h){                  //  (under that is the party with a name that the player chose)
            words << Nav::league_words(line.text);
        }
    }
    return std::any_of(words.begin(), words.end(), [](const QString& word){ return word.endsWith("CUP"); });
}

int cap_of(const Nav::Lines& lines){
    static const QRegularExpression max_cp("MAX\\s*CP\\D*(\\d[\\d.,\\s]*)");
    static const QRegularExpression not_digit("\\D");
    for (const Nav::Line& line : lines){
        const QRegularExpressionMatch m = max_cp.match(line.text.toUpper());
        if (m.hasMatch()){
            const int cap = m.captured(1).remove(not_digit).toInt();
            return cap == 500 || cap == 1500 || cap == 2500 ? cap : 0;      //  (another number is misread)
        }
    }
    return 0;
}

std::optional<int> weak_slot(const std::vector<Nav::PartyCp>& cps, int w, int cap, const std::set<int>& looked){
    const Nav::PartyCp* weakest = nullptr;
    for (const Nav::PartyCp& cp : cps){
        if (cp.cp < WEAK * cap && !looked.contains(cp.cp) && (weakest == nullptr || cp.cp < weakest->cp)){
            weakest = &cp;
        }
    }
    if (weakest == nullptr){
        return std::nullopt;
    }
    return column_of(*weakest, w);
}

QString cp_search(int from, int to, const std::set<int>& skip){
    QStringList parts;
    int start = from;
    const auto close = [&](int end){
        if (start < end){
            parts << QString("cp%1-%2").arg(start).arg(end);
        }else if (start == end){
            parts << QString("cp%1").arg(start);
        }
    };
    for (int cp : skip){                        //  (a set is in order)
        if (cp >= start && cp <= to){
            close(cp - 1);
            start = cp + 1;
        }
    }
    close(to);
    return parts.join(',');
}

std::vector<Tile> picker_tiles(const Nav::Lines& lines, int w, int h, int search_y){
    static const QRegularExpression number("^(?:CP)?(\\d{2,4})$", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression not_letter("[^\\p{L}]");
    double search = search_y > 0 ? search_y : Nav::PICKER_SEARCH[1] * h;
    if (const Nav::Word* word = search_word(lines)){
        search = word->y;
    }
    //  (0.248 of the height on a narrow phone, 0.431 on an unfolded one, and the name as much further under the CP)
    const double scale = std::max(search / (Nav::PICKER_SEARCH[1] * h), 1.0);
    std::vector<Tile> out;
    std::vector<int> rows;                      //  the height of the number of each tile
    for (const Nav::Line& line : lines){
        for (const Nav::Word& word : line.words){
            const QRegularExpressionMatch m = number.match(word.text);
            if (!m.hasMatch() || word.y <= search + 0.02 * h || word.y > 0.80 * h){         //  (lower down the CP button and DONE are over the tiles)
                continue;
            }
            Tile tile;
            tile.cp = m.captured(1).toInt();
            tile.at = {(int)std::min((double)word.x, 0.85 * w), (int)(word.y + TILE_BELOW * h)};
            for (const Nav::Line& below : lines){               //  the name: the longest word under the number, in its column
                for (const Nav::Word& name : below.words){
                    const QString letters = QString(name.text).remove(not_letter);
                    if (name.y > word.y + 0.05 * scale * h && name.y < word.y + 0.14 * scale * h && std::abs(name.x - word.x) < 0.10 * w
                        && letters.size() >= 3 && letters.size() > tile.name.size()){
                        tile.name = letters;
                    }
                }
            }
            out.push_back(tile);
            rows.push_back(word.y);
        }
    }
    std::vector<size_t> order(out.size());
    for (size_t i = 0; i < order.size(); i++){
        order[i] = i;
    }
    //  (the numbers of one row are not read at exactly the same height)
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b){
        const double ra = std::nearbyint(rows[a] / (0.03 * h));
        const double rb = std::nearbyint(rows[b] / (0.03 * h));
        return ra != rb ? ra < rb : out[a].at.first < out[b].at.first;
    });
    std::vector<Tile> sorted;
    for (size_t i : order){
        sorted.push_back(out[i]);
    }
    return sorted;
}

QString swap_out(
    Flow::Host& host, const cv::Mat& shot, const Nav::Lines& screen, const std::vector<Nav::PartyCp>& cps,
    const std::vector<std::pair<QString, int>>& seen, Flow::Swaps& swaps, std::optional<int> weak
){
    const double t0 = host.monotonic();
    const bool undo = !weak.has_value() && swaps.back.has_value();      //  (the party could take part before the weak one was taken out)
    int slot = 0;
    if (weak.has_value()){
        slot = *weak;
    }else if (undo){
        slot = swaps.back->slot;
    }else{
        const std::vector<int> out = slots_out(shot, cps);
        if (out.empty()){
            return "none of its Pokémon is faded";
        }
        slot = out[0];
    }
    const Row row = row_of(shot, cps);
    const int cap = cap_of(screen);
    //  The name that was read for one of the three, "" when it was not.  (Oricorio and Doublade are both CP 1497: the names are in the order of the party.)
    const auto name_of = [&](int i) -> QString{
        QStringList names;
        for (const std::pair<QString, int>& one : seen){
            if (one.second == row.cps[(size_t)i]->cp){
                names << one.first;
            }
        }
        int before = 0;
        int all = 0;
        for (int k = 0; k < 3; k++){
            if (row.cps[(size_t)k].has_value() && row.cps[(size_t)k]->cp == row.cps[(size_t)i]->cp){
                before += k < i ? 1 : 0;
                all++;
            }
        }
        return names.size() == all ? names[before] : QString();
    };
    const std::optional<Nav::PartyCp> old = row.cps[(size_t)slot];
    const QString old_name = old.has_value() ? name_of(slot) : QString();
    const QString who = QString("Pokémon %1 of the party (%2)").arg(slot + 1).arg(old.has_value() ? QString("CP %1").arg(old->cp) : QString("no CP read"));
    if (weak.has_value()){
        host.log(QString("battle: %1 is far under the %2 that this league takes - looking for a better one").arg(who).arg(cap));
    }else if (undo && swaps.back->again){
        host.log(QString("battle: USE THIS PARTY is pale: %1 may not take part in this league - the weak one with CP %2 goes back").arg(who)
            .arg(swaps.back->cp));
    }else{
        host.log(QString("battle: USE THIS PARTY is pale: %1 may not take part in this league - choosing another one").arg(who));
    }

    //  Is this the same Pokémon?  A name that was not read: the same CP is taken for the same one.
    const auto same = [](const std::pair<QString, int>& one, const QString& name, int cp){
        return one.second == cp && (one.first.isEmpty() || name.isEmpty() || same_name(one.first, name));
    };
    const auto tried = [&](const QString& name, int cp){
        return std::any_of(swaps.tried.begin(), swaps.tried.end(), [&](const std::pair<QString, int>& one){ return same(one, name, cp); });
    };
    if (old.has_value()){
        if (!tried(old_name, old->cp)){
            swaps.tried.emplace_back(old_name, old->cp);
        }
        if (weak.has_value()){
            swaps.weak.insert(old->cp);
        }
    }
    host.tap((int)(TILE_X[slot] * shot.cols), (int)((row.y + TAP_Y) * shot.rows));
    cv::Mat list = Flow::settled(host, 1.8);
    Nav::Lines lines = host.ocr_lines(list, 0, std::nullopt);
    host.beat();
    host.save_picture("g_battle_swap.png", list);
    Nav::Spot cancel;                           //  (at the bottom, whatever the list shows)
    if (const Nav::Word* word = cancel_word(lines, list.rows)){
        cancel = {word->x, word->y};
    }else{
        return "the list of the Pokémon did not open (see debug/g_battle_swap.png)";
    }

    //  The other two: the game takes no two of a kind.
    std::vector<std::pair<QString, int>> others;
    for (int i = 0; i < 3; i++){
        if (i != slot && row.cps[(size_t)i].has_value()){
            others.emplace_back(name_of(i), row.cps[(size_t)i]->cp);
        }
    }
    const auto there = [&](const QString& name, int cp){
        return std::any_of(others.begin(), others.end(), [&](const std::pair<QString, int>& one){
            return one.first.isEmpty() || name.isEmpty() ? one.second == cp : same_name(one.first, name);
        });
    };
    //  A search by CP leaves these out, or they fill the three tiles that are in view.
    std::set<int> skip;
    for (const auto* known : {&swaps.tried, &others}){
        for (const std::pair<QString, int>& one : *known){
            skip.insert(one.second);
        }
    }

    //  The search field.  It says Search when nothing is in it; the text of an earlier search can still be there.
    bool searches = true;
    int erase = std::max(ERASE, swaps.typed + 2);
    if (const Nav::Word* word = search_word(lines)){
        swaps.field = Nav::Spot{word->x, word->y};
        erase = 0;
    }
    const auto view = [&]{
        return picker_tiles(lines, list.cols, list.rows, swaps.field.has_value() ? swaps.field->second : 0);
    };
    std::vector<Tile> met = view();             //  all the tiles that were in view
    double longest = 0;                         //  the time of the slowest search
    const auto late = [&]{ return host.monotonic() - t0 + longest > SWAP_SECONDS; };
    const auto look = [&](const QString& text) -> std::vector<Tile>{
        const double began = host.monotonic();
        host.tap(swaps.field->first, swaps.field->second);
        host.sleep(1.2);
        searches = host.type_in(text, erase);
        swaps.typed = (int)text.size();
        erase = swaps.typed + 2;
        if (!searches){
            host.back();                        //  (the keyboard, which the tap on the field opened)
        }
        list = Flow::settled(host, 1.8);
        lines = host.ocr_lines(list, 0, std::nullopt);
        host.beat();
        std::vector<Tile> tiles = view();
        if (tiles.empty()){                     //  (25 December: 'nothing read' three times, for searches that leave one tile)
            lines = host.ocr_lines(letters_only(list), 0, std::nullopt);
            tiles = view();
        }
        QStringList shown;
        for (const Tile& tile : tiles){
            shown << QString("%1 CP %2").arg(tile.name).arg(tile.cp).trimmed();
        }
        host.log(QString("battle: the list with '%1': %2").arg(text, shown.isEmpty() ? QString("nothing read") : shown.join(", ")));
        met.insert(met.end(), tiles.begin(), tiles.end());
        longest = std::max(longest, host.monotonic() - began);
        return tiles;
    };
    //  The highest CP of these, `from` or more, that may be taken.
    const auto best_of = [&](const std::vector<Tile>& tiles, double from) -> std::optional<Tile>{
        std::optional<Tile> best;
        for (const Tile& tile : tiles){
            if (tile.cp >= from && (cap == 0 || tile.cp <= cap) && !tried(tile.name, tile.cp) && !there(tile.name, tile.cp)
                && (!best.has_value() || tile.cp > best->cp)){
                best = tile;
            }
        }
        return best;
    };

    //  Another Pokémon for the slot.  `good`: only one that is not far under the limit.
    const auto another = [&](bool good) -> std::optional<Tile>{
        std::optional<Tile> found;
        if (swaps.field.has_value()){
            //  The best ones of the teams file, by name and CP (that file can be weeks old: some are gone).  The name of the league stands in front of
            //  the player: 'SAD GREAT LEAGUE EDITION' was read for the Holiday Cup (24 December 2026), so the name on the list of the leagues counts too.
            Nav::Lines named = screen;
            named.push_back(Nav::Line{swaps.league, 0, 0, {}});
            for (const std::pair<QString, int>& one : host.fighters(named)){
                const QString text = QString("%1&cp%2").arg(one.first).arg(one.second);
                if (found.has_value() || !searches || swaps.missing >= NAMES_MISSING || late()){
                    break;
                }
                if (one.second < WEAK * cap || swaps.searched.contains(text) || there(one.first, one.second) || tried(one.first, one.second)){
                    continue;
                }
                swaps.searched << text;
                for (const Tile& tile : look(text)){
                    if (tile.cp == one.second){
                        found = Tile{tile.cp, one.first, tile.at};
                        break;
                    }
                }
                swaps.missing += searches && !found.has_value() ? 1 : 0;
            }
            //  Else by CP, from the limit of the league down (no limit: from the best of the party down).
            int top = cap;
            for (const Nav::PartyCp& cp : cps){
                top = cap > 0 ? cap : std::max(top, cp.cp);
            }
            const int most = cap > 0 ? cap : 9999;
            int to = most;
            for (double share : good ? std::vector<double>{NEAR_TOP, WEAK} : std::vector<double>{NEAR_TOP, WEAK, HALF, 0.0}){
                const int from = std::max((int)std::ceil(share * top), 10);
                QStringList left_out;           //  (another Pokémon can have the CP of one that is left out)
                for (int cp : skip){
                    if (cp >= from && cp <= to){
                        left_out << QString("cp%1").arg(cp);
                    }
                }
                for (int again = 0; again < SAME_AGAIN && !found.has_value() && searches && !late(); again++){
                    const QString text = cp_search(from, to, skip);
                    const std::vector<Tile> tiles = text.isEmpty() ? std::vector<Tile>() : look(text);
                    if (!searches || tiles.empty()){
                        break;
                    }
                    if (std::none_of(tiles.begin(), tiles.end(), [&](const Tile& tile){ return tile.cp >= from && tile.cp <= to; })){
                        searches = false;       //  (the list does not do what was asked)
                        break;
                    }
                    found = best_of(tiles, from);
                    for (const Tile& tile : tiles){
                        skip.insert(tile.cp);
                    }
                }
                if (!found.has_value() && searches && !left_out.isEmpty() && !late()){
                    found = best_of(look(left_out.join(',')), from);
                }
                to = from - 1;
            }
            //  No time left, and the battles need one: the best one that was seen, else what the whole list has.
            for (int from : {std::max((int)std::ceil(WEAK * top), 10), 10}){
                if (found.has_value() || good || !searches || !late()){
                    break;
                }
                const std::optional<Tile> best = best_of(met, from);
                const QString text = best.has_value() ? QString("cp%1").arg(best->cp) : cp_search(from, most, skip);
                found = text.isEmpty() ? std::optional<Tile>() : best_of(look(text), from);
            }
        }
        if (!found.has_value()){                //  (no search: the best one that is in view)
            found = best_of(view(), good ? WEAK * cap : 0);
        }
        return found;
    };
    //  The weak one that was taken out, by name and CP.
    const auto weak_one = [&]() -> std::optional<Tile>{
        const Flow::TakenOut& out = *swaps.back;
        const auto in = [&](const std::vector<Tile>& tiles, bool any_name) -> std::optional<Tile>{
            for (const Tile& tile : tiles){
                if (tile.cp == out.cp && (any_name || same({out.name, out.cp}, tile.name, tile.cp))){
                    return Tile{tile.cp, out.name.isEmpty() ? tile.name : out.name, tile.at};
                }
            }
            return std::nullopt;
        };
        std::optional<Tile> found = in(view(), false);
        const QString by_cp = QString("cp%1").arg(out.cp);
        if (!found.has_value() && swaps.field.has_value() && searches && !out.name.isEmpty()){
            found = in(look(out.name + "&" + by_cp), true);         //  (the tile can have a nickname)
        }
        if (!found.has_value() && swaps.field.has_value() && searches){
            found = in(look(by_cp), out.name.isEmpty());            //  (its name was misread)
        }
        return found;
    };

    const bool better = weak.has_value() || (undo && !swaps.back->again);
    std::optional<Tile> chosen;
    bool returned = false;
    if (better || !undo){
        chosen = another(better);
    }
    if (undo){
        if (!chosen.has_value()){
            chosen = weak_one();
            returned = chosen.has_value();
        }
        if (!chosen.has_value()){               //  (it is gone: any other one, the battles need three)
            chosen = another(false);
            swaps.back.reset();
            swaps.no_weak = true;
        }else{
            swaps.back->again = true;
        }
    }
    host.save_picture("g_battle_swap.png", list);
    if (!chosen.has_value()){
        if (weak.has_value()){                  //  (the party can fight as it is: back to it, and no search again for its other weak ones)
            for (const Nav::PartyCp& cp : cps){
                swaps.weak.insert(cp.cp);
            }
            host.tap(cancel.first, cancel.second);
        }
        return QString("the list has no %1 Pokémon to take (see debug/g_battle_swap.png)").arg(weak.has_value() ? "better" : "other");
    }
    if (!returned){
        swaps.tried.emplace_back(chosen->name, chosen->cp);
    }
    swaps.weak.insert(chosen->cp);              //  (the best there is, also when it is weak: not looked at again)

    //  Its tile and DONE.  The first tap can be lost on a keyboard that is still open: then nothing was chosen and the list stays.
    bool closed = false;
    for (int again = 0; again < TAKES && !closed; again++){
        host.log((returned ? QString("battle: putting back ") : QString("battle: taking "))
            + QString("%1 CP %2 at (%3, %4)").arg(chosen->name.isEmpty() ? QString("the Pokémon with") : chosen->name).arg(chosen->cp).arg(chosen->at.first).arg(chosen->at.second)
            + (again > 0 ? QString(" once more - the list is still open after DONE") : QString()));
        host.tap(chosen->at.first, chosen->at.second);
        host.sleep(1.2);
        const cv::Mat picked = host.screenshot();
        const Nav::Spot done = green_at(picked, 0.8, {(int)(Nav::PICKER_DONE[0] * picked.cols), cancel.second});       //  (DONE is next to CANCEL)
        host.tap(done.first, done.second);
        list = Flow::settled(host, 1.5);
        closed = cancel_word(host.ocr_lines(list, 0, std::nullopt), list.rows) == nullptr;
        host.beat();
    }
    if (!closed){
        host.save_picture("g_battle_swap.png", list);
        host.tap(cancel.first, cancel.second);
        swaps.refused++;
        const QString why = QString("the list stays open after CP %1 and DONE (see debug/g_battle_swap.png)").arg(chosen->cp);
        if (weak.has_value() || swaps.refused >= REFUSED){
            return why;
        }
        host.log("battle: " + why + " - trying another one");
        return QString();
    }
    if (weak.has_value()){
        swaps.back = Flow::TakenOut{old_name, old->cp, slot, false};
    }else if (returned){
        swaps.back.reset();
        swaps.no_weak = true;
    }
    return QString();
}


std::optional<Nav::Spot> plus_spot(const cv::Mat& shot, int section_y){
    if (!usable(shot)){
        return std::nullopt;
    }
    const int h = shot.rows;
    const int w = shot.cols;
    const int y0 = std::clamp((int)(section_y - 0.06 * h), 0, h);
    const int y1 = std::clamp((int)(section_y + 0.06 * h), y0, h);
    const int x0 = (int)(0.75 * w);
    if (y1 - y0 < 8){
        return std::nullopt;
    }
    cv::Mat hsv, green, labels, stats, centroids;
    cv::cvtColor(shot(cv::Range(y0, y1), cv::Range(x0, w)), hsv, cv::COLOR_BGR2HSV);
    cv::inRange(hsv, cv::Scalar(45, 60, 160), cv::Scalar(80, 200, 255), green);
    const int n = cv::connectedComponentsWithStats(green, labels, stats, centroids, 8);
    std::optional<Nav::Spot> out;
    int most = 0;
    for (int i = 1; i < n; i++){
        const int bw = stats.at<int>(i, cv::CC_STAT_WIDTH);
        const int bh = stats.at<int>(i, cv::CC_STAT_HEIGHT);
        const int area = stats.at<int>(i, cv::CC_STAT_AREA);
        //  A disc with a white + in it: as wide as it is high, and more than half of its box is green.
        if (bh < 0.025 * h || bh > 0.085 * h || std::abs(bw - bh) > 0.15 * bh || area < 0.5 * bw * bh || area <= most){
            continue;
        }
        most = area;
        out = Nav::Spot{x0 + stats.at<int>(i, cv::CC_STAT_LEFT) + bw / 2, y0 + stats.at<int>(i, cv::CC_STAT_TOP) + bh / 2};
    }
    return out;
}

std::optional<Nav::Spot> pencil_spot(const cv::Mat& shot, int card_y){
    if (!usable(shot)){
        return std::nullopt;
    }
    const int h = shot.rows;
    const int w = shot.cols;
    const int y0 = std::clamp((int)(card_y - 0.016 * h), 0, h);
    const int y1 = std::clamp((int)(card_y + 0.016 * h), y0, h);
    const int x0 = (int)(0.64 * w);             //  (27 December, a phone of 1768 x 2208: the pencil is at 0.69 of the width, the trash can at 0.885)
    const int x1 = (int)(0.915 * w);
    if (y1 - y0 < 8){
        return std::nullopt;
    }
    cv::Mat gray;
    cv::cvtColor(shot(cv::Range(y0, y1), cv::Range(x0, x1)), gray, cv::COLOR_BGR2GRAY);
    //  The stretches of columns with ink (darker than the pale card); a gap of less than 1 % of the width is inside a sign.
    struct Ink{
        int a;
        int b;
    };
    std::vector<Ink> signs;
    for (int x = 0; x < gray.cols; x++){
        if (cv::countNonZero(gray.col(x) < 160) == 0){
            continue;
        }
        if (!signs.empty() && x - signs.back().b < 0.01 * w){
            signs.back().b = x;
        }else{
            signs.push_back(Ink{x, x});
        }
    }
    signs.erase(std::remove_if(signs.begin(), signs.end(), [&](const Ink& s){ return s.b - s.a < 0.012 * w || s.b - s.a > 0.06 * w; }), signs.end());
    if (signs.size() < 2){
        return std::nullopt;
    }
    const Ink& pencil = signs[signs.size() - 2];
    return Nav::Spot{x0 + (pencil.a + pencil.b) / 2, card_y};
}

Nav::Spot green_at(const cv::Mat& shot, double top, const Nav::Spot& place){
    std::optional<Nav::Spot> out;
    const auto off = [&](const Nav::Spot& spot){ return std::hypot(spot.first - place.first, spot.second - place.second); };
    for (const Vision::Button& button : Vision::wide_buttons(shot, top)){
        const Vision::Spot at = Vision::button_spot(button);
        const Nav::Spot spot{(int)(at.x * shot.cols), (int)(at.y * shot.rows)};
        if (button.color == "green" && std::abs(spot.second - place.second) <= GREEN_REACH * shot.rows && (!out.has_value() || off(spot) < off(*out))){
            out = spot;
        }
    }
    return out.value_or(place);
}

NameDialog name_dialog(const cv::Mat& shot, const Nav::Lines& lines){
    const int h = shot.rows;
    const int w = shot.cols;
    std::optional<int> title;
    NameDialog out;
    for (const Nav::Line& line : lines){
        if (!title.has_value()){
            if (Nav::similarity(line.text.toUpper().remove(' '), "SETBATTLEPARTYNAME") >= 0.85){      //  (the tabs behind it, BATTLE PARTY: 0.76)
                title = line.y;
            }
            continue;
        }
        for (const Nav::Word& word : line.words){
            if (!out.cancel.has_value() && Nav::similarity(word.text.toUpper(), "CANCEL") >= 0.8 && word.y - *title > 0.1 * h){
                out.cancel = Nav::Spot{word.x, word.y};
            }
        }
    }
    const auto place = [&](const double from_words, const double usual[2]){
        const double y = out.cancel.has_value() ? *title + from_words * (out.cancel->second - *title) : usual[1] * h;
        return Nav::Spot{(int)(usual[0] * w), (int)y};
    };
    out.field = place(NAME_FIELD, Nav::PARTY_NAME_FIELD);
    out.ok = green_at(shot, 0.3, place(NAME_OK, Nav::PARTY_NAME_OK));
    return out;
}


}
}
}
}

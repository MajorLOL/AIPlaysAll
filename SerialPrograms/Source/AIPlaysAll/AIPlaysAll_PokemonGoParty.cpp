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
const double TILE_X[3] = {0.312, 0.499, 0.687};             //  the middle of the three tiles
const double CP_Y = 0.674;                                  //  the row of the CP numbers, when none is read
const double TILE_HALF = 0.055;                             //  half a tile
const double TILE_Y[2] = {0.030, 0.150};                    //  the tile and the name that is under it, under the row of the CP
const double NAME_Y[2] = {0.136, 0.150};                    //  the name alone
const double TAP_Y = 0.075;                                 //  the middle of the tile
const int DARK = 130;                                       //  letters and a Pokémon that takes part have pixels darker than this ...
const double DARK_SHARE = 0.003;                            //  ... and a faded one has none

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
int column_of(const Nav::PartyCp& cp, int w){
    int best = 0;
    for (int i = 1; i < 3; i++){
        if (std::abs((double)cp.x / w - TILE_X[i]) < std::abs((double)cp.x / w - TILE_X[best])){
            best = i;
        }
    }
    return best;
}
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

bool same_name(const QString& a, const QString& b){
    return !a.isEmpty() && !b.isEmpty() && Nav::similarity(a.toUpper(), b.toUpper()) >= 0.8;
}

//  The search for another Pokémon in the list.
const double NEAR_TOP = 0.93;                               //  first the ones from this share of the highest CP of the league ...
const double HALF = 0.50;                                   //  ... then down to WEAK, to this share, and what is left
const int NAMES_MISSING = 3;                                //  this many Pokémon of the teams file that are not in the list any more: no more of them
const int SAME_AGAIN = 3;                                   //  a search that only shows the kinds of the party is done again without those, this often at most
const int ERASE = 40;                                       //  letters taken out of the search field when it is not known what is in it

//  The word Search in the list of the Pokémon: nothing is typed there yet.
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

//  CANCEL at the bottom: the list of the Pokémon is open (also when a search is in its field, Nav::party_screen() asks for the word Search too).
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

}   //  namespace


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

int cap_of(const Nav::Lines& lines){
    static const QRegularExpression max_cp("MAX\\s*CP\\D*(\\d[\\d.,\\s]*)");
    static const QRegularExpression not_digit("\\D");
    for (const Nav::Line& line : lines){
        const QRegularExpressionMatch m = max_cp.match(line.text.toUpper());
        if (m.hasMatch()){
            const int cap = m.captured(1).remove(not_digit).toInt();
            return cap >= 100 && cap < 10000 ? cap : 0;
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
            tile.at = {(int)std::min((double)word.x, 0.85 * w), (int)(word.y + 0.05 * h)};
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
    int slot = 0;
    if (weak.has_value()){
        slot = *weak;
    }else{
        const std::vector<int> out = slots_out(shot, cps);
        if (out.empty()){
            return "none of its Pokémon is faded";
        }
        slot = out[0];
    }
    const Row row = row_of(shot, cps);
    const int cap = cap_of(screen);
    const std::optional<Nav::PartyCp> old = row.cps[(size_t)slot];
    const QString who = QString("Pokémon %1 of the party (%2)").arg(slot + 1).arg(old.has_value() ? QString("CP %1").arg(old->cp) : QString("no CP read"));
    host.log(weak.has_value() ? QString("battle: %1 is far under the %2 that this league takes - looking for a better one").arg(who).arg(cap)
                              : QString("battle: USE THIS PARTY is pale: %1 may not take part in this league - choosing another one").arg(who));
    if (old.has_value()){
        swaps.cps.insert(old->cp);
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

    //  The other two: the game takes no two of a kind.  (A name that was not read: the same CP is taken for the same Pokémon.)
    std::vector<std::pair<QString, int>> others;
    std::set<int> skip = swaps.cps;
    for (int i = 0; i < 3; i++){
        const std::optional<Nav::PartyCp>& cp = row.cps[(size_t)i];
        if (i == slot || !cp.has_value()){
            continue;
        }
        const auto named = std::find_if(seen.begin(), seen.end(), [&](const std::pair<QString, int>& one){ return one.second == cp->cp; });
        others.emplace_back(named == seen.end() ? QString() : named->first, cp->cp);
        skip.insert(cp->cp);
    }
    const auto there = [&](const QString& name, int cp){
        return std::any_of(others.begin(), others.end(), [&](const std::pair<QString, int>& one){
            return one.first.isEmpty() || name.isEmpty() ? one.second == cp : same_name(one.first, name);
        });
    };

    //  The search field.  It says Search when nothing is in it; the text of an earlier search can still be there.
    bool searches = true;
    int typed = ERASE;
    if (const Nav::Word* word = search_word(lines)){
        swaps.field = Nav::Spot{word->x, word->y};
        typed = 0;
    }
    const auto look = [&](const QString& text) -> std::vector<Tile>{
        host.tap(swaps.field->first, swaps.field->second);
        host.sleep(1.2);
        searches = host.type_in(text, typed);
        typed = (int)text.size() + 2;
        if (!searches){
            host.back();                        //  (the keyboard, which the tap on the field opened)
        }
        list = Flow::settled(host, 1.8);
        lines = host.ocr_lines(list, 0, std::nullopt);
        host.beat();
        const std::vector<Tile> tiles = picker_tiles(lines, list.cols, list.rows, swaps.field->second);
        QStringList shown;
        for (const Tile& tile : tiles){
            shown << QString("%1 CP %2").arg(tile.name).arg(tile.cp).trimmed();
        }
        host.log(QString("battle: the list with '%1': %2").arg(text, shown.isEmpty() ? QString("nothing read") : shown.join(", ")));
        return tiles;
    };
    //  The highest CP of these, `from` or more, that may be taken.
    const auto best_of = [&](const std::vector<Tile>& tiles, double from) -> std::optional<Tile>{
        std::optional<Tile> best;
        for (const Tile& tile : tiles){
            if (tile.cp >= from && (cap == 0 || tile.cp <= cap) && !swaps.cps.contains(tile.cp) && !there(tile.name, tile.cp)
                && (!best.has_value() || tile.cp > best->cp)){
                best = tile;
            }
        }
        return best;
    };

    std::optional<Tile> chosen;
    if (swaps.field.has_value()){
        //  The best ones of the teams file, by name and CP (that file can be weeks old: some are gone).  The name of the league stands in front of the
        //  player: 'SAD GREAT LEAGUE EDITION' was read for the Holiday Cup (24 December 2026), so the name on the list of the leagues counts too.
        Nav::Lines named = screen;
        named.push_back(Nav::Line{swaps.league, 0, 0, {}});
        for (const std::pair<QString, int>& one : host.fighters(named)){
            const QString text = QString("%1&cp%2").arg(one.first).arg(one.second);
            if (chosen.has_value() || !searches || swaps.missing >= NAMES_MISSING){
                break;
            }
            if (one.second < WEAK * cap || swaps.searched.contains(text) || there(one.first, one.second)){
                continue;
            }
            swaps.searched << text;
            for (const Tile& tile : look(text)){
                if (tile.cp == one.second){
                    chosen = Tile{tile.cp, one.first, tile.at};
                    break;
                }
            }
            swaps.missing += searches && !chosen.has_value() ? 1 : 0;
        }
        //  Else by CP, from the limit of the league down (no limit: from the best of the party down).
        int top = cap;
        for (const Nav::PartyCp& cp : cps){
            top = cap > 0 ? cap : std::max(top, cp.cp);
        }
        int to = cap > 0 ? cap : 9999;
        const std::vector<double> shares = weak.has_value() ? std::vector<double>{NEAR_TOP, WEAK} : std::vector<double>{NEAR_TOP, WEAK, HALF, 0.0};
        for (double share : shares){
            const int from = std::max((int)std::ceil(share * top), 10);
            for (int again = 0; again < SAME_AGAIN && !chosen.has_value() && searches; again++){
                const QString text = cp_search(from, to, skip);
                const std::vector<Tile> tiles = text.isEmpty() ? std::vector<Tile>() : look(text);
                if (!searches || tiles.empty()){
                    break;
                }
                if (std::none_of(tiles.begin(), tiles.end(), [&](const Tile& tile){ return tile.cp >= from && tile.cp <= to; })){
                    searches = false;           //  (the list does not do what was asked)
                    break;
                }
                chosen = best_of(tiles, from);
                for (const Tile& tile : tiles){
                    skip.insert(tile.cp);
                }
            }
            to = from - 1;
        }
    }
    if (!chosen.has_value()){                   //  (no search: the best one that is in view)
        chosen = best_of(picker_tiles(lines, list.cols, list.rows, swaps.field.has_value() ? swaps.field->second : 0), weak.has_value() ? WEAK * cap : 0);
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
    swaps.cps.insert(chosen->cp);
    swaps.weak.insert(chosen->cp);              //  (the best there is, also when it is weak: not looked at again)
    host.log(QString("battle: taking %1 CP %2 at (%3, %4)").arg(chosen->name.isEmpty() ? QString("the Pokémon with") : chosen->name).arg(chosen->cp)
        .arg(chosen->at.first).arg(chosen->at.second));
    host.tap(chosen->at.first, chosen->at.second);
    host.sleep(1.2);
    const cv::Mat picked = host.screenshot();
    Nav::Spot done{(int)(Nav::PICKER_DONE[0] * picked.cols), cancel.second};            //  (DONE is next to CANCEL)
    const Nav::Spot place = done;
    double nearest = 0.1 * picked.rows;
    for (const Vision::Button& button : Vision::wide_buttons(picked, 0.8)){             //  (the first green one is the lowest: that need not be it)
        const Vision::Spot at = Vision::button_spot(button);
        const Nav::Spot spot{(int)(at.x * picked.cols), (int)(at.y * picked.rows)};
        const double off = std::hypot(spot.first - place.first, spot.second - place.second);
        if (button.color == "green" && off < nearest){
            done = spot;
            nearest = off;
        }
    }
    host.tap(done.first, done.second);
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
    const int x0 = (int)(0.70 * w);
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


}
}
}
}

/*  AIPlaysAll Pokemon GO Revive (a Revive for the Pokémon that a lost fight left without HP)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See AIPlaysAll_PokemonGoRevive.h.
 *
 */

#include <algorithm>
#include <cmath>
#include <iterator>
#include <map>
#include <set>
#include <opencv2/imgproc.hpp>
#include <QRegularExpression>
#include "AIPlaysAll_PokemonGoFlow.h"
#include "AIPlaysAll_PokemonGoRevive.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Revive{

namespace{

//  Places in fractions of the screen (1768 x 2208, a phone that is unfolded, 29 December 2026).
const double TITLE_BOX[4] = {0.120, 0.175, 0.480, 0.780};   //  MAX REVIVE at the top of the list (top, bottom, left, right) ...
const double TITLE_X = 0.52;                                //  ... its word REVIVE is right of this (the name of a row of the bag is left of it)
const double COUNT_BOX[4] = {0.208, 0.244, 0.155, 0.255};   //  "x30" in front of the search field
const double BARS[2] = {0.542, 0.850};                      //  the HP lines are looked for between these (higher the search field stands over the CP)
const double FIRST_CP = 0.310;                              //  ... which ends here
const double BAR_THICK[2] = {0.003, 0.012};                 //  how thick one is (14 pixels)
const double CP_THICK = 0.0315;                             //  how high the digits of a CP are (69 pixels)
const double CP_HALF[2] = {0.100, 0.0225};                  //  a CP with some room around it (part of the width and of the height)
const double CP_NEAR[2] = {0.090, 0.018};                   //  a CP of the reading of the whole screen is not farther than this from its place
//  REVIVE ALL is at 0.236 to 0.764 of the width and 0.709 to 0.817 of the height.
const double SAFE_TO = 0.68;                                //  nothing is tapped lower than this, but for the round X ...
const double HIGHER = 0.05;                                 //  ... (a Pokémon can be tapped this much higher than its middle ...
const double HIGHER_AT_END = 0.092;                         //  ... and in the last row, whose HP line is not seen, this much: on its CP)
const double SAFE_X = 0.342;                                //  ... and in the bag only here: in the list this is the middle between two tiles
const double ROW_FROM = 0.12;                               //  the name of the item in the bag is not higher than this when it is tapped
const double CLOSE_X[2] = {0.500, 0.895};                   //  the round X of the list
const double ALL_BOX[4] = {0.709, 0.817, 0.236, 0.764};     //  REVIVE ALL
const double BAR_AT[2][2] = {{0.105, 0.187}, {0.05, 0.95}}; //  the green bar behind the name of the item (heights, places) ...
const double PAGE_AT[2][2] = {{0.50, 0.75}, {0.045, 0.955}};    //  ... and the light page beside the tiles (its first 0.021 and its last are green)

const double EMPTY = 0.02;                                  //  an HP line with less colour than this is empty
const double FULL_ENOUGH = 0.20;                            //  ... and with more than this the Pokémon has HP again
const double CALM = 2.7;                                    //  s: a second after this the ring over a Pokémon that was healed is gone (the look waits that second)
const double LATE = 4.0;                                    //  s: ... and the second look, when the first saw nothing of a tap
const int LIST_LOOKS = 5;                                   //  looks at the screen after the tap on the item, for the list to open
const int BAG_PAGES = 8;                                    //  pages of the bag that are looked through for the item (it is in the first part) ...
const int LIST_PAGES = 36;                                  //  ... and screens of the list for the Pokémon
const double LIST_STEP = 0.10;                              //  the list is moved this far, and it rolls on (an HP line of the middle is seen between BARS[0]
const int LIST_STEP_MS = 1500;                              //  and REVIVE ALL, 0.167): in this time.  (The list of friends rolled on for 0.6 s of its speed.)
const int TAPS = 2;                                         //  the same Pokémon is tapped this often at most
const int TRIES = 2;                                        //  ways through the bag for the Pokémon of a lost fight


cv::Mat part(const cv::Mat& img, double top, double bottom, double left, double right){
    const int y0 = std::clamp((int)(top * img.rows), 0, img.rows);
    const int y1 = std::clamp((int)(bottom * img.rows), y0, img.rows);
    const int x0 = std::clamp((int)(left * img.cols), 0, img.cols);
    const int x1 = std::clamp((int)(right * img.cols), x0, img.cols);
    return img(cv::Range(y0, y1), cv::Range(x0, x1));
}

bool says_revive(const QString& text){
    const QStringList words = text.split(' ', Qt::SkipEmptyParts);
    return std::any_of(words.begin(), words.end(), [](const QString& word){ return Nav::like(Nav::plain(word), "REVIVE", 0.8); });
}

//  The name of the item at the top of the list.
bool has_title(Loop::Host& host, const cv::Mat& shot, const Nav::Lines& lines){
    for (const Nav::Line& line : lines){
        for (const Nav::Word& word : line.words){
            if (word.x > TITLE_X * shot.cols && word.y > TITLE_BOX[0] * shot.rows && word.y < TITLE_BOX[1] * shot.rows && Nav::like(Nav::plain(word.text), "REVIVE", 0.8)){
                return true;
            }
        }
    }
    //  (without a Pokémon in the list Tesseract does not see it on the whole screen)
    return says_revive(host.ocr_line(part(shot, TITLE_BOX[0], TITLE_BOX[1], TITLE_BOX[2], TITLE_BOX[3])));
}

std::optional<int> read_count(Loop::Host& host, const cv::Mat& shot){
    static const QRegularExpression number("^\\D{0,3}(\\d{1,4})\\D{0,2}$");
    const QRegularExpressionMatch m = number.match(host.ocr_line(part(shot, COUNT_BOX[0], COUNT_BOX[1], COUNT_BOX[2], COUNT_BOX[3])).remove(' '));
    return m.hasMatch() ? std::optional<int>(m.captured(1).toInt()) : std::nullopt;
}

//  A pixel of an HP line: 1 for the grey of an empty one (205, 217, 207, or 188, 198, 188 at its end; the page is 244, 254, 239), 2 for a colour, 0: neither.
int bar_pixel(const uchar* bgr){
    const int b = bgr[0], g = bgr[1], r = bgr[2];
    const int high = std::max({b, g, r}), low = std::min({b, g, r});
    if (high >= 150 && (high - low) * 10 >= high * 3){
        return 2;
    }
    return high >= 185 && high <= 230 && high - low <= 24 ? 1 : 0;
}

//  The HP line that crosses `middle` at the height y: the part of it that has a colour; nothing: this is no HP line.
std::optional<double> bar_at(const cv::Mat& shot, int middle, int y){
    const int half = (int)(BAR_HALF * shot.cols);
    const int outside = half + std::max(half / 4, 1);
    const uchar* row = shot.ptr<uchar>(y);
    if (middle - outside < 0 || middle + outside >= shot.cols || bar_pixel(row + 3 * (middle - outside)) != 0 || bar_pixel(row + 3 * (middle + outside)) != 0){
        return std::nullopt;                                //  (something wide: a button, or a picture)
    }
    //  (its ends are round)
    const int inside = half * 9 / 10;
    int seen = 0, coloured = 0;
    for (int x = middle - inside; x <= middle + inside; x++){
        const int is = bar_pixel(row + 3 * x);
        seen += is != 0;
        coloured += is == 2;
    }
    const int all = 2 * inside + 1;
    return seen * 100 >= all * 97 ? std::optional<double>((double)coloured / all) : std::nullopt;
}

//  Is there nothing but the light page here, on the whole length of an HP line?
bool is_page(const cv::Mat& shot, int middle, int y){
    const int half = (int)(BAR_HALF * shot.cols);
    const uchar* row = shot.ptr<uchar>(y);
    int light = 0;
    for (int x = middle - half; x <= middle + half; x++){
        light += std::min({row[3 * x], row[3 * x + 1], row[3 * x + 2]}) >= 228;
    }
    return light * 100 >= (2 * half + 1) * 95;
}

//  The middle of the first thing that is written in this column (dark on the light page) and that starts between these heights; nothing: only page.
std::optional<double> written(const cv::Mat& shot, double column, double from, double to){
    const int x0 = std::clamp((int)((column - CP_HALF[0]) * shot.cols), 0, shot.cols);
    const int x1 = std::clamp((int)((column + CP_HALF[0]) * shot.cols), x0, shot.cols);
    const int least = (int)(0.008 * shot.rows);             //  (lower than this is dirt)
    int high = 0;
    for (int y = (int)(from * shot.rows); y < shot.rows && (high > 0 || y < to * shot.rows); y++){
        const uchar* row = shot.ptr<uchar>(y);
        int dark = 0;
        for (int x = x0; x < x1; x++){
            dark += std::max({row[3 * x], row[3 * x + 1], row[3 * x + 2]}) < 150;
        }
        if (dark >= 3){
            high++;
            if (high >= least){
                return (double)(y - high + 1) / shot.rows + CP_THICK / 2;
            }
        }else{
            high = 0;
        }
    }
    return std::nullopt;
}

//  The CP at this place; 0: it is not read.
int cp_at(Loop::Host& host, const cv::Mat& shot, const Nav::Lines& lines, double x, double y){
    int whole = 0;
    for (const Nav::Line& line : lines){
        for (const Nav::Word& word : line.words){
            if (std::abs(word.x - x * shot.cols) < CP_NEAR[0] * shot.cols && std::abs(word.y - y * shot.rows) < CP_NEAR[1] * shot.rows){
                whole = std::max(whole, Flow::cp_in(word.text));
            }
        }
    }
    return Flow::cut_out_cp(host, part(shot, y - CP_HALF[1], y + CP_HALF[1], x - CP_HALF[0], x + CP_HALF[0]), whole);
}

}   //  namespace


std::optional<Page> read_list(Loop::Host& host, const cv::Mat& shot, const Nav::Lines& lines){
    if (shot.empty() || shot.type() != CV_8UC3 || !has_title(host, shot, lines)){
        return std::nullopt;
    }
    Page page;
    page.count = read_count(host, shot);
    const int to = (int)(BARS[1] * shot.rows);
    const int gap = std::max((int)(0.0025 * shot.rows), 1);
    std::vector<double> rows;                               //  the heights of the HP lines, also of those whose CP is not on the screen
    for (double column : COLUMNS){
        const int middle = (int)(column * shot.cols);
        int y = (int)(FIRST_CP * shot.rows);
        while (y < to){
            if (!bar_at(shot, middle, y).has_value()){
                y++;
                continue;
            }
            const int top = y;
            while (y < to && bar_at(shot, middle, y).has_value()){
                y++;
            }
            const int thick = y - top;
            if (thick < BAR_THICK[0] * shot.rows || thick > BAR_THICK[1] * shot.rows || !is_page(shot, middle, top - gap) || !is_page(shot, middle, y + gap)){
                continue;                                   //  (a part of a grey Pokémon)
            }
            const int line = top + thick / 2;
            const double height = (double)line / shot.rows;
            if (std::none_of(rows.begin(), rows.end(), [&](double other){ return std::abs(other - height) < 0.02; })){
                rows.push_back(height);
            }
            if (line < BARS[0] * shot.rows){
                continue;
            }
            Tile tile;
            tile.at = Nav::Spot{middle, line - (int)(TAP_OVER * shot.rows)};
            tile.health = bar_at(shot, middle, line).value_or(0);
            tile.cp = cp_at(host, shot, lines, column, height - CP_OVER);
            page.tiles.push_back(tile);
        }
    }
    //  Who has no HP line that is seen: in one of these rows, or in the one under the last of them.
    std::sort(rows.begin(), rows.end());
    std::vector<std::pair<double, double>> places;          //  where the digits start
    for (double row : rows){
        if (row > BARS[0]){
            places.push_back({row - CP_OVER - 0.7 * CP_THICK, row - CP_OVER});
        }
    }
    places.push_back({rows.empty() ? FIRST_CP : rows.back() + 0.02, ALL_BOX[0] - 0.01});
    for (double column : COLUMNS){
        for (const std::pair<double, double>& place : places){
            const std::optional<double> y = written(shot, column, place.first, place.second);
            if (!y.has_value() || std::any_of(page.tiles.begin(), page.tiles.end(), [&](const Tile& tile){
                return std::abs(tile.at.first - column * shot.cols) < CP_NEAR[0] * shot.cols && std::abs(tile.at.second - (*y + CP_OVER - TAP_OVER) * shot.rows) < CP_NEAR[1] * shot.rows;
            })){
                continue;
            }
            Tile tile;
            tile.cp = cp_at(host, shot, lines, column, *y);
            tile.at = Nav::Spot{(int)(column * shot.cols), (int)((*y + CP_OVER - TAP_OVER) * shot.rows)};
            tile.health = -1;
            page.no_line.push_back(tile);
        }
    }
    const int row = (int)(0.02 * shot.rows);                //  (the three of a row are at one height)
    std::stable_sort(page.tiles.begin(), page.tiles.end(), [row](const Tile& a, const Tile& b){
        return a.at.second / row != b.at.second / row ? a.at.second < b.at.second : a.at.first < b.at.first;
    });
    return page;
}

bool is_list(Loop::Host& host, const cv::Mat& shot){
    if (shot.empty() || shot.type() != CV_8UC3){
        return false;
    }
    const auto colour = [&](double x, double y){
        return cv::mean(part(shot, y - 0.002, y + 0.002, x - 0.003, x + 0.003));
    };
    for (int down = 0; down < 2; down++){
        for (int side = 0; side < 2; side++){
            //  (green: 144, 207, 144 at its left end, 81, 164, 144 at the right)
            const cv::Scalar bar = colour(BAR_AT[1][side], BAR_AT[0][down]);
            const cv::Scalar page = colour(PAGE_AT[1][side], PAGE_AT[0][down]);
            if (bar[1] < 140 || bar[1] > 230 || bar[1] - bar[2] < 40 || bar[1] - bar[0] < 10 || std::min({page[0], page[1], page[2]}) < 215){
                return false;
            }
        }
    }
    return has_title(host, shot, Nav::Lines()) || says_revive(host.ocr_line(part(shot, ALL_BOX[0], ALL_BOX[1], ALL_BOX[2], ALL_BOX[3])));
}

void close_list(Flow::Host& host, const cv::Mat& shot){
    const std::pair<int, int> x = Bag::canvas(shot, CLOSE_X[0] * shot.cols, CLOSE_X[1] * shot.rows);
    host.tap(x.first, x.second);
}


namespace{

QString numbers(const std::vector<int>& cps){
    QStringList out;
    for (int cp : cps){
        out << QString::number(cp);
    }
    return out.join(", ");
}

class Way{
public:
    Way(Bag::Host& host, Bag::State& bag, const std::vector<int>& cps) : m_host(host), m_bag(bag){ m_out.left = cps; }

    Result go(){
        bool gone = true;                                   //  this item is not in the bag (any more)
        for (const char* item : {"MAX REVIVE", "REVIVE"}){
            m_item = item;
            m_host.log(QString("revive: looking in the bag for a %1 for CP %2").arg(title(), numbers(m_out.left)));
            const Found found = open_list();
            if (found == Found::OPEN){
                use();
            }
            leave();
            gone = found == Found::NOT_THERE || m_last;
            if (!gone || m_out.left.empty() || m_host.stop()){
                break;                                      //  (the other item is for when this one is not there, not for when a tap did nothing)
            }
        }
        if (gone && !m_out.left.empty() && !m_host.stop()){
            m_out.empty_bag = true;
            m_host.log(QString("revive: no Revive and no Max Revive in the bag for CP %1").arg(numbers(m_out.left)));
        }
        return m_out;
    }

private:
    enum class Found{OPEN, NOT_THERE, BROKEN};

    Bag::Host& m_host;
    Bag::State& m_bag;
    Result m_out;
    QString m_item;
    bool m_last = false;                                    //  the last one of this item was used
    std::optional<Page> m_page;                             //  the list as it was read last ...
    cv::Mat m_shot;                                         //  ... and its picture

    QString title() const{ return m_item == "REVIVE" ? "Revive" : "Max Revive"; }

    //  Looks at the screen: is it the list?
    bool look(double first_wait){
        m_shot = Flow::settled(m_host, first_wait);
        m_page = read_list(m_host, m_shot, m_host.ocr_lines(m_shot, 0, std::nullopt));
        m_host.beat();
        return m_page.has_value();
    }

    //  From the map to the list of this item.
    Found open_list(){
        m_last = false;
        const std::optional<std::pair<cv::Mat, Nav::Lines>> opened = Bag::open_bag(m_host);
        if (!opened.has_value()){
            m_host.log("revive: the bag did not open");
            return Found::BROKEN;
        }
        //  (the balls and the berries come after the medicines)
        const std::vector<Bag::Rule> known{{"MAX REVIVE", 0}, {"REVIVE", 0}, {"BALL*", 1}, {"BALLS*", 1}, {"BERRY*", 1}, {"BERRIES*", 1}};
        cv::Mat shot = opened->first;
        for (int page = 0; page < BAG_PAGES && !m_host.stop(); page++){
            bool past = false;
            std::optional<int> at;
            for (const Bag::Row& row : Bag::rows(Bag::bag_ocr(m_host, m_bag, shot), shot.rows, known)){
                past = past || row.keep == 1;
                if (row.keep == 0 && Bag::kind_name(row.name, known) == m_item && row.y > ROW_FROM * shot.rows){
                    at = row.y;
                }
            }
            if (at.has_value() && *at < SAFE_TO * shot.rows){
                return tap_item(shot, *at);
            }
            if (past && !at.has_value()){
                return Found::NOT_THERE;
            }
            m_host.swipe(Bag::SWIPE_PAGE[0], Bag::SWIPE_PAGE[1], Bag::SWIPE_PAGE[2], Bag::SWIPE_PAGE[3], Bag::SWIPE_PAGE[4]);
            const cv::Mat next = Flow::settled(m_host, 1.0);
            m_host.beat();
            if (!Flow::screen_changed(shot, next, 0.01)){
                if (at.has_value()){                        //  (a bag that is shorter than the screen)
                    m_host.save_picture("g_revive_bag.png", next);
                    m_host.log(QString("revive: %1 stands too low in the bag to be tapped").arg(title()));
                    return Found::BROKEN;
                }
                return Found::NOT_THERE;
            }
            shot = next;
        }
        m_host.save_picture("g_revive_bag.png", shot);
        m_host.log(QString("revive: %1 was not found in %2 pages of the bag").arg(title()).arg(BAG_PAGES));
        return Found::BROKEN;
    }

    Found tap_item(const cv::Mat& shot, int y){
        const std::pair<int, int> at = Bag::canvas(shot, SAFE_X * shot.cols, y);
        for (int go = 0; go < TAPS && !m_host.stop(); go++){
            if (go > 0 && Flow::screen_changed(shot, m_host.screenshot(), 0.01)){
                if (look(0.5)){                             //  (it opened while the last look was read)
                    return Found::OPEN;
                }
                break;
            }
            m_host.tap(at.first, at.second);
            for (int i = 0; i < LIST_LOOKS && !m_host.stop(); i++){
                if (look(i == 0 ? 1.2 : 0.8)){
                    return Found::OPEN;
                }
                if (i > 0 && !Flow::screen_changed(shot, m_shot, 0.01)){
                    break;                                  //  (still the bag as it was: the tap did nothing)
                }
            }
            if (Flow::screen_changed(shot, m_shot, 0.01)){
                break;
            }
        }
        m_host.save_picture("g_revive_list.png", m_shot);
        m_host.log(QString("revive: the list of %1 did not open (see debug/g_revive_list.png)").arg(title()));
        return Found::BROKEN;
    }

    //  On the list: one for everybody who is still in m_out.left.
    void use(){
        std::map<int, int> taps;
        bool unread = false;                                //  a Pokémon without HP whose CP was not read
        std::set<int> seen;                                 //  the ones that were seen where they cannot be tapped
        std::set<int> twins;                                //  a CP that more Pokémon have than fought with it
        cv::Mat before;                                     //  the screen before the list was moved
        const auto waits = [&](int cp){ return std::count(m_out.left.begin(), m_out.left.end(), cp); };
        const auto wanted = [&](int cp){ return waits(cp) > 0 && twins.count(cp) == 0; };
        for (int pages = 0; !m_host.stop();){
            for (int cp : std::set<int>(m_out.left.begin(), m_out.left.end())){
                const auto same = [&](const Tile& tile){ return tile.cp == cp && tile.health < EMPTY; };
                if (wanted(cp) && taps[cp] == 0 && std::count_if(m_page->tiles.begin(), m_page->tiles.end(), same)
                    + std::count_if(m_page->no_line.begin(), m_page->no_line.end(), same) > waits(cp)){
                    twins.insert(cp);
                    m_host.log(QString("revive: more Pokémon without HP have CP %1 than fought with it - none of them gets a Revive").arg(cp));
                }
            }
            std::vector<int> open;
            std::copy_if(m_out.left.begin(), m_out.left.end(), std::back_inserter(open), wanted);
            if (open.empty()){
                m_out.looked = !m_out.left.empty();
                return;
            }
            const bool end = !before.empty() && !Flow::screen_changed(before, m_shot, 0.01);        //  (the list did not move)
            const Tile* next = nullptr;
            for (const Tile& tile : m_page->tiles){
                if (tile.health < EMPTY && wanted(tile.cp) && tile.at.second < (SAFE_TO + HIGHER) * m_shot.rows && taps[tile.cp] < TAPS){
                    next = &tile;
                    break;
                }
            }
            for (const Tile& tile : m_page->no_line){
                if (next == nullptr && end && wanted(tile.cp) && taps[tile.cp] == 0 && tile.at.second < (SAFE_TO + HIGHER_AT_END) * m_shot.rows){
                    next = &tile;
                }
            }
            if (next != nullptr){
                const Tile tile = *next;
                taps[tile.cp]++;
                if (!give_one(tile, taps[tile.cp])){
                    return;
                }
                before.release();
                continue;
            }
            for (const Tile& tile : m_page->no_line){
                unread = unread || (end && tile.cp == 0);
                seen.insert(tile.cp);
            }
            for (const Tile& tile : m_page->tiles){
                unread = unread || (tile.health < EMPTY && tile.cp == 0);
                if (tile.health < EMPTY){
                    seen.insert(tile.cp);
                }
            }
            if (pages >= LIST_PAGES || end){
                const bool tapped = std::any_of(open.begin(), open.end(), [&](int cp){ return taps[cp] > 0; });
                const bool there = std::any_of(open.begin(), open.end(), [&](int cp){ return seen.count(cp) != 0; });
                if (tapped){
                    m_host.log(QString("revive: a tap on CP %1 did nothing").arg(numbers(open)));
                }else if (there || unread || !end){
                    m_host.save_picture("g_revive_unread.png", m_shot);
                    m_host.log(QString(there ? "revive: CP %1 was in the list, but never where it can be tapped (see debug/g_revive_unread.png)"
                        : "revive: CP %1 is not found in the list, and not all of it was read (see debug/g_revive_unread.png)").arg(numbers(open)));
                }else{
                    m_out.looked = true;
                    m_host.log(QString("revive: CP %1 is not in the list of the Pokémon without HP").arg(numbers(open)));
                }
                return;
            }
            before = m_shot;
            pages++;
            const std::pair<int, int> from = Bag::canvas(m_shot, SAFE_X * m_shot.cols, 0.63 * m_shot.rows);
            const std::pair<int, int> to = Bag::canvas(m_shot, SAFE_X * m_shot.cols, (0.63 - LIST_STEP) * m_shot.rows);
            m_host.swipe(from.first, from.second, to.first, to.second, LIST_STEP_MS);
            if (!look(1.0)){
                m_host.save_picture("g_revive_list.png", m_shot);
                m_host.log("revive: the list went away while it was looked through (see debug/g_revive_list.png)");
                return;
            }
        }
    }

    //  Taps this one, and looks what came of it.  False: the list is not on the screen any more.
    bool give_one(const Tile& tile, int go){
        const int had = m_page->count.value_or(-1);         //  (-1: not read)
        const std::pair<int, int> at = Bag::canvas(m_shot, tile.at.first, std::min((double)tile.at.second, SAFE_TO * m_shot.rows));
        m_host.tap(at.first, at.second);
        bool there = false, healed = false, empty = false, last = false;
        int has = -1;
        for (int i = 0; i < 2 && !healed && !last; i++){    //  (what is not seen yet can still come: another tap would use another one)
            there = look(i == 0 ? CALM : LATE);
            has = -1;
            healed = empty = false;
            if (there){
                has = m_page->count.value_or(-1);
                for (const Tile& now : m_page->tiles){
                    if (std::abs(now.at.first - tile.at.first) < 0.05 * m_shot.cols && std::abs(now.at.second - tile.at.second) < 0.03 * m_shot.rows){
                        healed = now.health >= FULL_ENOUGH;
                        empty = now.health < EMPTY;
                    }
                }
            }
            last = had == 1 && (!there || has == 0);
        }
        const bool fewer = had > 0 && has == had - 1 && !empty;
        if (healed || fewer || last){
            m_out.left.erase(std::find(m_out.left.begin(), m_out.left.end(), tile.cp));
            m_out.given.push_back(tile.cp);
            if (m_item == "REVIVE"){
                m_out.half.push_back(tile.cp);
            }
            const auto number = [](int n){ return n >= 0 ? QString::number(n) : QString("?"); };
            m_host.log(QString("revive: CP %1 got a %2 (%3 before, %4 now)").arg(tile.cp).arg(title(), number(had), number(last ? 0 : has)));
            m_last = last;
            return there && !last;
        }
        //  Only when it is sure that nothing was used there is another go.
        const bool again = there && empty && had >= 0 && has == had;
        if (!again || go >= TAPS){
            m_host.save_picture("g_revive_tap.png", m_shot);
            m_host.log(QString("revive: it is not seen what the tap on CP %1 did - no more taps (see debug/g_revive_tap.png)").arg(tile.cp));
            return false;
        }
        return true;
    }

    //  Back to the map.
    void leave(){
        if (m_host.stop()){
            return;
        }
        if (m_page.has_value()){
            close_list(m_host, m_shot);
            m_host.sleep(1.5);
            m_page.reset();
        }
        Bag::bag_to_map(m_host);
    }
};

}   //  namespace


std::vector<int> Result::whole() const{
    std::vector<int> out;
    std::copy_if(given.begin(), given.end(), std::back_inserter(out), [&](int cp){ return std::find(half.begin(), half.end(), cp) == half.end(); });
    return out;
}

Result give(Bag::Host& host, Bag::State& bag, const std::vector<int>& cps){
    return cps.empty() ? Result() : Way(host, bag, cps).go();
}


bool Waiting::lost(const QString& game, const std::array<int, 3>& cps){
    Fainted& fainted = m_games[game];
    fainted.tries = 0;
    //  (Who waited already, and lost again, still needs only one.)
    for (int cp : cps){
        if (cp > 0 && std::count(fainted.cps.begin(), fainted.cps.end(), cp) < std::count(cps.begin(), cps.end(), cp)){
            fainted.cps.push_back(cp);
        }
    }
    if (!fainted.cps.empty()){
        return true;
    }
    m_games.erase(game);
    return false;
}

std::vector<int> Waiting::next(const QString& game){
    const auto it = m_games.find(game);
    if (it == m_games.end()){
        return {};
    }
    if (it->second.tries >= TRIES){
        m_games.erase(it);
        return {};
    }
    it->second.tries++;
    return it->second.cps;
}

void Waiting::done(const QString& game, const Result& result){
    const auto it = m_games.find(game);
    if (it == m_games.end()){
        return;
    }
    it->second.cps = result.left;
    if (result.left.empty() || result.looked || result.empty_bag){
        m_games.erase(it);
    }
}


}
}
}
}

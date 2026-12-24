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

//  How far the field and the OK of 'Set battle party name' are on the way from its title to its CANCEL.  The dialog grows with the width of the screen: on
//  an unfolded phone (1768 x 2208, 24 December) they are at 0.406 and 0.565 of the height, on a narrow one at Nav::PARTY_NAME_FIELD and PARTY_NAME_OK;
//  this part is the same on both.
const double NAME_FIELD = 0.291;
const double NAME_OK = 0.687;
const double GREEN_REACH = 0.1;                             //  a green button farther above or under its place (part of the height) is another one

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
        size_t best = 0;
        for (size_t i = 1; i < 3; i++){
            if (std::abs((double)cp.x / shot.cols - TILE_X[i]) < std::abs((double)cp.x / shot.cols - TILE_X[best])){
                best = i;
            }
        }
        out.cps[best] = cp;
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

std::vector<Tile> picker_tiles(const Nav::Lines& lines, int w, int h){
    static const QRegularExpression number("^(?:CP)?(\\d{2,4})$", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression not_letter("[^\\p{L}]");
    double search = Nav::PICKER_SEARCH[1] * h;
    for (const Nav::Line& line : lines){
        for (const Nav::Word& word : line.words){
            if (Nav::like(Nav::plain(word.text), "SEARCH", 0.8)){
                search = word.y;
            }
        }
    }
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
                    if (name.y > word.y + 0.05 * h && name.y < word.y + 0.14 * h && std::abs(name.x - word.x) < 0.10 * w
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

QString swap_out(Flow::Host& host, const cv::Mat& shot, const std::vector<Nav::PartyCp>& cps, const QStringList& names, std::set<int>& tried){
    const std::vector<int> out = slots_out(shot, cps);
    if (out.empty()){
        return "none of its Pokémon is faded";
    }
    const Row row = row_of(shot, cps);
    const int slot = out[0];
    const std::optional<Nav::PartyCp> old = row.cps[(size_t)slot];
    host.log(QString("battle: USE THIS PARTY is pale: Pokémon %1 of the party (%2) may not take part in this league - choosing another one")
        .arg(slot + 1).arg(old.has_value() ? QString("CP %1").arg(old->cp) : QString("no CP read")));
    host.tap((int)(TILE_X[slot] * shot.cols), (int)((row.y + TAP_Y) * shot.rows));
    const cv::Mat list = Flow::settled(host, 1.8);
    const Nav::Lines lines = host.ocr_lines(list, 0, std::nullopt);
    host.beat();
    if (Nav::party_screen(lines, list.rows) != "picker"){
        host.save_picture("g_battle_swap.png", list);
        return "the list of the Pokémon did not open (see debug/g_battle_swap.png)";
    }
    for (const Nav::PartyCp& cp : cps){
        tried.insert(cp.cp);
    }
    for (const Tile& tile : picker_tiles(lines, list.cols, list.rows)){
        if (tried.contains(tile.cp) || std::any_of(names.begin(), names.end(), [&](const QString& name){ return same_name(name, tile.name); })){
            continue;
        }
        tried.insert(tile.cp);
        host.log(QString("battle: taking %1 CP %2 at (%3, %4)").arg(tile.name.isEmpty() ? QString("the Pokémon with") : tile.name).arg(tile.cp)
            .arg(tile.at.first).arg(tile.at.second));
        host.tap(tile.at.first, tile.at.second);
        host.sleep(1.2);
        const cv::Mat chosen = host.screenshot();
        Nav::Spot done{(int)(Nav::PICKER_DONE[0] * chosen.cols), (int)(Nav::PICKER_DONE[1] * chosen.rows)};
        for (const Vision::Button& button : Vision::wide_buttons(chosen, 0.8)){
            if (button.color == "green"){
                const Vision::Spot at = Vision::button_spot(button);
                done = {(int)(at.x * chosen.cols), (int)(at.y * chosen.rows)};
                break;
            }
        }
        host.tap(done.first, done.second);
        return QString();
    }
    host.save_picture("g_battle_swap.png", list);
    return "the list has no other Pokémon to take (see debug/g_battle_swap.png)";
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

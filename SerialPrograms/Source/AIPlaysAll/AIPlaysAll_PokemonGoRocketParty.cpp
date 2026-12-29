/*  AIPlaysAll Pokemon GO Rocket Party (the best three of your own Pokémon on the team page of Team GO Rocket)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See AIPlaysAll_PokemonGoRocketParty.h.
 *
 */

#include <algorithm>
#include <opencv2/imgproc.hpp>
#include "AIPlaysAll_PokemonGoLineups.h"
#include "AIPlaysAll_PokemonGoParty.h"
#include "AIPlaysAll_PokemonGoRocketParty.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Rocket{

namespace{

//  Places on the team page, in fractions of the screen (1768 x 2208, a phone that is unfolded, 24 December 2026).
const double TILE_BELOW = 0.075;                        //  the middle of a tile, under its CP
const double BAR_BELOW[2] = {0.105, 0.125};             //  the green bar on the tile
const double BAR_HALF = 0.0448;                         //  half of its length when it is full
const double BAR_START = 0.015;                         //  it begins this close to its left end
const double CP_Y = 0.674;                              //  the row of the CP numbers, when none is read
const double NUMBER_HALF[2] = {0.095, 0.030};           //  a CP number with some room around it (part of the width and of the height)
const double LIST_X[3] = {0.180, 0.500, 0.815};         //  the middle of the first three tiles of the list ...
const double LIST_BELOW = 0.168;                        //  ... their CP is so far under the search field ...
const double LIST_TAP = 0.050;                          //  ... and the Pokémon so far under its CP
const int ERASE = 40;                                   //  letters taken out of the search field when it is not known what is in it
const int TAKES = 2;                                    //  the tile and DONE are tapped this often when the list stays open
const int NOT_THERE = 3;                                //  so many Pokémon that could not be put in the party: something else is wrong, no more of them

//  The CP number at this place, read on its own; 0: none.  (Of a real list with "CP 505", "CP 247" and "CP 128", large and dark on white, a reading of the
//  whole screen gives one or two, another one each time.  Cut out they are all read.)
int number_at(Host& host, const cv::Mat& shot, double x, double y, int whole = 0){
    const cv::Rect all(0, 0, shot.cols, shot.rows);
    const cv::Rect cut((int)(x - NUMBER_HALF[0] * shot.cols), (int)(y - NUMBER_HALF[1] * shot.rows), (int)(2 * NUMBER_HALF[0] * shot.cols),
        (int)(2 * NUMBER_HALF[1] * shot.rows));
    const cv::Rect inside = cut & all;
    return Flow::cut_out_cp(host, inside.empty() ? cv::Mat() : shot(inside), whole);
}

//  Where the Pokémon with this CP is in the list; nothing: it is not one of the first three.
std::optional<Nav::Spot> find_in_list(Host& host, const cv::Mat& list, const Nav::Lines& lines, int search_y, int cp){
    for (const Party::Tile& tile : Party::picker_tiles(lines, list.cols, list.rows, search_y)){
        if (tile.cp == cp){
            return tile.at;
        }
    }
    const double row = search_y + LIST_BELOW * list.rows;
    for (double x : LIST_X){
        if (number_at(host, list, x * list.cols, row) == cp){
            return Nav::Spot{(int)(x * list.cols), (int)(row + LIST_TAP * list.rows)};
        }
    }
    return std::nullopt;
}

bool on_team_page(const Nav::Lines& lines){
    QStringList text;
    for (const Nav::Line& line : lines){
        text << line.text;
    }
    return is_team_page(text.join(' ').toUpper());
}

//  What came of a new Pokémon for a slot: TAKEN (the page has to say whether it is there), MISSING (the list does not have it, and is closed), or BROKEN (not
//  the screen that was expected: the walk goes on from there).
enum class Put{TAKEN, MISSING, BROKEN};

struct Search{
    std::optional<Nav::Spot> field;                     //  the search field, where it was seen
    int typed = 0;                                      //  the letters that were typed in it last
};

Put put_in(Host& host, const cv::Mat& page, const Nav::PartyCp& slot, const QString& name, int cp, Search& search){
    host.tap(slot.x, slot.y + (int)(TILE_BELOW * page.rows));
    cv::Mat list = Flow::settled(host, 1.8);
    Nav::Lines lines = host.ocr_lines(list, 0, std::nullopt);
    if (Party::cancel_word(lines, list.rows) == nullptr){                   //  (it can still slide in)
        list = Flow::settled(host, 1.5);
        lines = host.ocr_lines(list, 0, std::nullopt);
    }
    const Nav::Word* word = Party::cancel_word(lines, list.rows);
    if (word == nullptr){
        host.save_picture("g_rocket_list.png", list);
        host.log("rocket: the list of the Pokémon did not open (see debug/g_rocket_list.png)");
        return Put::BROKEN;
    }
    const Nav::Spot cancel{word->x, word->y};
    const auto leave = [&](Put how){
        host.tap(cancel.first, cancel.second);
        host.sleep(LOOK_EVERY);
        return how;
    };
    int erase = std::max(ERASE, search.typed + 2);
    if (const Nav::Word* field = Party::search_word(lines)){
        search.field = Nav::Spot{field->x, field->y};
        erase = 0;
    }
    if (!search.field.has_value()){
        host.log("rocket: the search field of the list is not seen");
        return leave(Put::BROKEN);
    }
    host.tap(search.field->first, search.field->second);
    host.sleep(1.2);
    const QString text = QString("%1&cp%2").arg(name).arg(cp);
    if (!host.type_in(text, erase)){
        host.log("rocket: the search in the list cannot be typed");
        host.back();                                    //  (the keyboard, which the tap on the field opened)
        host.sleep(1.2);
        return leave(Put::BROKEN);
    }
    search.typed = (int)text.size();
    list = Flow::settled(host, 1.8);
    lines = host.ocr_lines(list, 0, std::nullopt);
    const std::optional<Nav::Spot> tile = find_in_list(host, list, lines, search.field->second, cp);
    if (!tile.has_value()){
        host.save_picture("g_rocket_list.png", list);
        host.log(QString("rocket: the list does not have %1 CP %2 (see debug/g_rocket_list.png)").arg(name).arg(cp));
        return leave(Put::MISSING);
    }
    for (int again = 0; again < TAKES; again++){        //  (the first tap can be lost on a keyboard that is still open)
        host.tap(tile->first, tile->second);
        host.sleep(1.2);
        const cv::Mat picked = host.screenshot();
        const Nav::Spot done = Party::green_at(picked, 0.8, {(int)(DONE_X * picked.cols), cancel.second});
        host.tap(done.first, done.second);
        list = Flow::settled(host, 1.2);
        if (Party::cancel_word(host.ocr_lines(list, 0, std::nullopt), list.rows) == nullptr){
            return Put::TAKEN;
        }
    }
    host.log(QString("rocket: the list stays open after %1 CP %2 and DONE").arg(name).arg(cp));
    return leave(Put::MISSING);
}

QString party_text(const std::array<std::pair<QString, int>, 3>& party){
    QStringList out;
    for (const auto& one : party){
        out << QString("%1 CP %2").arg(one.first.isEmpty() ? QString("the one with") : one.first).arg(one.second);
    }
    return out.join(", ");
}

}   //  namespace


std::array<Nav::PartyCp, 3> party_read(Host& host, const Nav::Lines& lines, const cv::Mat& shot){
    std::array<Nav::PartyCp, 3> out;
    std::array<bool, 3> there = {false, false, false};
    int row = (int)(CP_Y * shot.rows);
    for (const Nav::PartyCp& cp : Nav::party_cps(lines, shot.rows)){
        const size_t slot = (size_t)Party::column_of(cp, shot.cols);
        out[slot] = cp;
        there[slot] = true;
        row = cp.y;
    }
    for (size_t i = 0; i < 3; i++){
        //  (a number of the whole page with a 7 in it can be a part of it: 91 for 2791)
        const double x = Party::TILE_X[i] * shot.cols;
        out[i] = Nav::PartyCp{number_at(host, shot, x, row, there[i] ? out[i].cp : 0), there[i] ? out[i].x : (int)x, there[i] ? out[i].y : row};
    }
    return out;
}

std::optional<std::array<Nav::PartyCp, 3>> party_numbers(Host& host, const Nav::Lines& lines, const cv::Mat& shot){
    const std::array<Nav::PartyCp, 3> out = party_read(host, lines, shot);
    if (std::any_of(out.begin(), out.end(), [](const Nav::PartyCp& one){ return one.cp < 10; })){
        return std::nullopt;
    }
    return out;
}

std::array<std::optional<double>, 3> party_health(const cv::Mat& shot, const std::array<Nav::PartyCp, 3>& cps){
    std::array<std::optional<double>, 3> out;
    if (shot.empty() || shot.type() != CV_8UC3){
        return out;
    }
    for (size_t i = 0; i < 3; i++){
        const int y0 = std::clamp((int)(cps[i].y + BAR_BELOW[0] * shot.rows), 0, shot.rows);
        const int y1 = std::clamp((int)(cps[i].y + BAR_BELOW[1] * shot.rows), y0, shot.rows);
        //  (the tile stands where it stands, the number over it is not read in its middle)
        const double middle = Party::TILE_X[i] * shot.cols;
        const int x0 = std::clamp((int)(middle - (BAR_HALF + BAR_START) * shot.cols), 0, shot.cols);
        const int x1 = std::clamp((int)(middle + (BAR_HALF + BAR_START) * shot.cols), x0, shot.cols);
        if (y1 <= y0 || x1 <= x0){
            continue;
        }
        cv::Mat hsv, green;
        cv::cvtColor(shot(cv::Range(y0, y1), cv::Range(x0, x1)), hsv, cv::COLOR_BGR2HSV);
        cv::inRange(hsv, cv::Scalar(65, 70, 190), cv::Scalar(85, 255, 255), green);
        int longest = 0;
        for (int y = 0; y < green.rows; y++){
            const uchar* row = green.ptr<uchar>(y);
            int x = 0;
            while (x < green.cols && row[x] == 0){
                x++;
            }
            if (x > 2 * BAR_START * shot.cols){         //  (green that does not begin at the left end is part of the Pokémon)
                continue;
            }
            int end = x;
            while (end < green.cols && row[end] != 0){
                end++;
            }
            longest = std::max(longest, end - x);
        }
        const double part = longest / (2 * BAR_HALF * shot.cols);
        if (part >= 0.05){
            out[i] = std::min(part, 1.0);
        }
    }
    return out;
}


void choose_party(Host& host, const QString& who){
    const double t0 = host.monotonic();
    Search search;
    std::optional<std::pair<size_t, std::pair<QString, int>>> placed;       //  the last one that was put in: its slot, its name and its CP
    std::pair<QString, int> again;                      //  the last one that did not come into the party
    int missing = 0;
    for (int lists = 0;; lists++){
        cv::Mat shot = Flow::settled(host, 0.5);
        Nav::Lines lines = host.ocr_lines(shot, 0, std::nullopt);
        std::optional<std::array<Nav::PartyCp, 3>> cps = on_team_page(lines) ? party_numbers(host, lines, shot) : std::nullopt;
        if (!cps.has_value()){                          //  (the page can still move)
            shot = Flow::settled(host, LOOK_EVERY);
            lines = host.ocr_lines(shot, 0, std::nullopt);
            cps = on_team_page(lines) ? party_numbers(host, lines, shot) : std::nullopt;
        }
        host.beat();
        if (host.stop() || !cps.has_value()){
            host.log("rocket: the three CP of the party are not read - the party stays as it is");
            return;
        }
        const std::array<std::optional<double>, 3> health = party_health(shot, *cps);
        const bool bars = std::any_of(health.begin(), health.end(), [](const std::optional<double>& part){ return part.has_value(); });
        Lineups::Party now;
        const std::vector<Nav::PartyCp> row(cps->begin(), cps->end());
        Nav::Lines under;                               //  (their names are under the tiles, half behind USE THIS PARTY)
        for (const Nav::Line& line : lines){
            if (line.y > row[0].y + BAR_BELOW[1] * shot.rows){
                under.push_back(line);
            }
        }
        const std::vector<std::pair<QString, int>> names = Nav::party_names(row, under, shot.cols);
        for (size_t i = 0; i < 3; i++){
            now[i].cp = (*cps)[i].cp;
            //  (no bar on one of them, and there is one on another: it has no HP left, or nearly.  No bar at all: they are not seen on this phone.)
            now[i].health = health[i].value_or(bars ? 0.0 : 1.0);
            for (const std::pair<QString, int>& one : names){
                if (one.second == now[i].cp && !Battle::find_species(one.first).isEmpty()){
                    now[i].name = one.first;
                }
            }
        }
        if (placed.has_value()){
            const auto& [slot, one] = *placed;
            if (now[slot].cp != one.second){
                host.log(QString("rocket: %1 CP %2 did not come into the party").arg(one.first).arg(one.second));
                if (again == one){                      //  (once more: a tap can be lost)
                    host.leave_out(one.first, one.second);
                    missing++;
                }
                again = one;
            }else{
                now[slot].name = one.first;
                if (now[slot].health < HURT){
                    host.log(QString("rocket: %1 CP %2 has %3% of its HP left - another one").arg(one.first).arg(one.second).arg((int)(100 * now[slot].health)));
                    host.leave_out(one.first, one.second);
                }
            }
            placed.reset();
        }
        const std::optional<Lineups::Choice> choice = host.best_party(who, now);
        if (!choice.has_value()){
            return;
        }
        size_t slot = 0;
        while (slot < 3 && choice->party[slot].second == now[slot].cp){
            slot++;
        }
        if (slot == 3){
            return;
        }
        if (missing >= NOT_THERE || lists >= LISTS || host.monotonic() - t0 > SECONDS){
            host.log(QString("rocket: %1 - the battle is fought with the party on the screen")
                .arg(missing >= NOT_THERE ? QString("%1 Pokémon could not be put in the party").arg(missing) : QString("enough time for the party")));
            return;
        }
        host.log(QString("rocket: better against %1: %2 (rated %3, the party on the screen %4)").arg(Lineups::title(who), party_text(choice->party))
            .arg(choice->score, 0, 'f', 2).arg(choice->now, 0, 'f', 2));
        const auto& [name, cp] = choice->party[slot];
        host.log(QString("rocket: slot %1: %2 CP %3 in the place of CP %4").arg(slot + 1).arg(name).arg(cp).arg(now[slot].cp));
        switch (put_in(host, shot, (*cps)[slot], name, cp, search)){
        case Put::TAKEN:
            placed = {slot, {name, cp}};
            break;
        case Put::MISSING:
            host.leave_out(name, cp);
            missing++;
            break;
        case Put::BROKEN:
            return;
        }
    }
}


}
}
}
}

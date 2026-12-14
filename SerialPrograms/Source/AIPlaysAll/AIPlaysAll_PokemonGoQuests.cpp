/*  AIPlaysAll Pokemon GO Quests (the rewards of the GO Pass in the Pokémon GO bot: see that the quest button is gold, and claim what waits)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See AIPlaysAll_PokemonGoQuests.h.  What the Python code does is followed line by line, down to the order of the taps, the waits and the log lines.
 *
 */

#include <algorithm>
#include <cmath>
#include <map>
#include <optional>
#include <set>
#include <tuple>
#include <vector>
#include <QRegularExpression>
#include <opencv2/imgproc.hpp>
#include "AIPlaysAll_PokemonGoBag.h"
#include "AIPlaysAll_PokemonGoCatch.h"
#include "AIPlaysAll_PokemonGoFlow.h"
#include "AIPlaysAll_PokemonGoQuests.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Quests{

namespace{

//  A line of the text reader that has been found: its text as the reader wrote it, and where to tap.
struct Found{
    QString text;
    int x = 0;
    int y = 0;
};

//  _tap_word(): tap the first line that holds all the words (in capitals; the line is read in capitals as well).  (Python also asks for the line not to
//  be above 'below' = 0 of the picture: a line of the reader never is.)
std::optional<Found> tap_word(Map::Host& host, const Nav::Lines& lines, const QStringList& words){
    for (const Nav::Line& line : lines){
        const QString upper = line.text.toUpper();
        const QString joined = QString(upper).remove(' ');
        bool all = true;
        for (const QString& word : words){
            //  (the reader can write two words as one: GOPASS for GO PASS)
            if (!upper.contains(word) && !joined.contains(QString(word).remove(' '))){
                all = false;
                break;
            }
        }
        if (all){
            host.tap(line.x, line.y);
            return Found{line.text, line.x, line.y};
        }
    }
    return std::nullopt;
}

//  _reward_encounter(): 'A Pokémon has appeared!' (a Pokémon of the GO Pass, 6 December): START ENCOUNTER, never LATER - the normal bot catches it, and
//  the quests are looked at again a minute after it.
bool reward_encounter(Map::Host& host, State& state, const Nav::Lines& lines){
    const std::optional<Found> found = tap_word(host, lines, {"START", "ENCOUNTER"});
    if (!found.has_value()){
        return false;
    }
    host.log(QString("quests: a Pokémon came as a reward - START ENCOUNTER at (%1, %2), the normal bot catches it").arg(found->x).arg(found->y));
    state.t = host.wall() - EVERY + 60;
    return true;
}

//  _matches(): the places of a pattern in one line, by its words: x is the middle of the first and the last word of the match.
struct Match{
    QRegularExpressionMatch m;
    int x = 0;
    int y = 0;
};
std::vector<Match> matches(const Nav::Line& line, const QRegularExpression& pattern){
    QString text;
    std::vector<size_t> owner;
    for (size_t i = 0; i < line.words.size(); i++){
        if (!text.isEmpty()){
            text += ' ';
            owner.push_back(i);
        }
        const QString upper = line.words[i].text.toUpper();
        text += upper;
        for (qsizetype c = 0; c < upper.size(); c++){
            owner.push_back(i);
        }
    }
    std::vector<Match> out;
    QRegularExpressionMatchIterator it = pattern.globalMatch(text);
    while (it.hasNext()){
        const QRegularExpressionMatch m = it.next();
        const Nav::Word& first = line.words[owner[(size_t)m.capturedStart()]];
        const Nav::Word& last = line.words[owner[(size_t)m.capturedEnd() - 1]];
        out.push_back(Match{m, (int)std::floor((first.x + last.x) / 2.0), first.y});
    }
    return out;
}

const QRegularExpression EGG_KM("(\\d+(?:[.,]\\d+)?) ?/ ?(\\d+) ?KM");
const QRegularExpression EGG_USES("(\\d+) ?USES?\\b");
const char* const EGG_INFINITE[] = {"∞", "OO", "CO", "0O", "O0", "C0"};
const char* const EGG_BUY[] = {"BUY", "PURCHASE", "POKECOIN", "POKÉCOIN", "SHOP"};

bool egg_unhatched(const Nav::Lines& lines){
    QString joined;
    for (const Nav::Line& line : lines){
        joined += line.text.toUpper().remove(' ');
    }
    return joined.contains("USEANINCUBATOR");
}

bool egg_buying(const Nav::Lines& lines){
    QStringList parts;
    for (const Nav::Line& line : lines){
        parts << line.text.toUpper();
    }
    const QString text = parts.join(' ');
    for (const char* word : EGG_BUY){
        if (text.contains(QString::fromUtf8(word))){
            return true;
        }
    }
    return false;
}

//  _tap_menu_word(): tap the first word that is like `target` between `below` and `above` (fractions of the height), `down` px below it
//  (a button of the main menu is the round icon under its label: the label itself closes the menu).
bool tap_menu_word(Map::Host& host, const Nav::Lines& lines, const QString& target, double below, double above, int h, double down = 0){
    for (const Nav::Line& line : lines){
        for (const Nav::Word& word : line.words){
            if (below * h <= word.y && word.y < above * h && Nav::like(word.text.toUpper(), target, 0.8)){
                host.tap(word.x, (int)(word.y + down));
                return true;
            }
        }
    }
    return false;
}

//  _frac_xy(): a place as fractions of the screen -> pixels of the canvas.
void tap_fraction(Map::Host& host, double fx, double fy){
    host.tap((int)(fx * CANVAS_W), (int)(fy * CANVAS_H));
}

//  _storage_full_reward(): 'Your Pokémon storage is full.' after a claim - the Pokémon of the reward does not fit (7 December, MajorLOL: the bot kept
//  trying to claim the GO Pass rewards with a full storage).  Closed with its X, never MANAGE POKÉMON or GO TO UPGRADES: nothing is sent away.
bool storage_full_reward(Map::Host& host, const Nav::Lines& lines){
    if (!Nav::storage_full_popup(lines)){
        return false;
    }
    host.log(QString("quests: 'Your Pokémon storage is full.' - the reward does not fit; closing it, the quests wait %1 hours "
                     "(make room in the Pokémon storage yourself)").arg((int)(FULL / 3600)));
    tap_fraction(host, BAG_FULL_X, BAG_FULL_Y);
    host.sleep(2.0);
    return true;
}

void close_quests(Map::Host& host){
    for (int k = 0; k < CLOSES; k++){                       //  close: the round X at the bottom
        if (host.on_map(host.screenshot())){
            break;
        }
        tap_fraction(host, CLOSE_X, CLOSE_Y);
        host.sleep(2.0);
    }
}

//  _quests_full(): the Pokémon storage is full (the popup is closed already): the quest screen is closed, the next look waits FULL.
QString quests_full(Map::Host& host, State& state){
    close_quests(host);
    state.t = host.wall() + FULL - EVERY;
    return "full";
}

//  _claim_research(): the quest screen opens on RESEARCH - TODAY.  When its orange bar CLAIM REWARD is there (the reward of the research of the day,
//  7 December: the quest button is gold for it too, and the bot only looked at the GO PASS), it is tapped.  Returns how often (-1: a Pokémon came as
//  the reward - 'catch' in Python; -2: 'Your Pokémon storage is full.' - 'full').  A bar that is still there after a tap is tapped at most RESEARCH_CLAIMS
//  times; 'Your Item Bag is full!' ends it.
int claim_research(Map::Host& host, State& state, Nav::Lines lines){
    int n = 0;
    while (n < RESEARCH_CLAIMS){
        std::optional<Found> found;
        for (const Nav::Line& line : lines){
            if (line.text.toUpper().remove(' ').contains("CLAIMREWARD")){
                found = Found{line.text, line.x, line.y};
                break;
            }
        }
        if (!found.has_value()){
            break;
        }
        n++;
        host.log(QString("quests: CLAIM REWARD of the research at (%1, %2)").arg(found->x).arg(found->y));
        host.tap(found->x, found->y);
        const cv::Mat shot = Flow::settled(host, 3.0);
        lines = host.ocr_lines(shot, 100, 2150, 0.6);
        if (Nav::bag_full_popup(lines)){                    //  (the reward does not fit: closed with its X, never MANAGE ITEMS or UPGRADE)
            host.log("quests: 'Your Item Bag is full!' - the reward of the research does not fit; closing it (the bag clean-up makes room, "
                     "or discard items yourself)");
            tap_fraction(host, BAG_FULL_X, BAG_FULL_Y);
            host.sleep(2.0);
            return n - 1;
        }
        if (storage_full_reward(host, lines)){
            return -2;
        }
        if (reward_encounter(host, state, lines)){
            return -1;
        }
        const std::pair<QString, double> klass = host.screen_class(shot);
        if (klass.first == "encounterScreen" && klass.second >= Catch::TH_CLASS){
            host.log("quests: a Pokémon came as the reward of the research - the normal bot catches it");
            state.t = host.wall() - EVERY + 60;             //  (look again a minute after it)
            return -1;
        }
    }
    return n;
}

}


bool quest_gold(const cv::Mat& img){
    const int h = img.rows;
    const int w = img.cols;
    const double cx = BUTTON_X * w;
    const double cy = BUTTON_Y * h;
    const double r = BUTTON_R * w;
    //  img[max(y0, 0):y1, max(x0, 0):x1] (numpy cuts the end at the edge of the picture)
    const int y0 = std::max((int)(cy - r), 0);
    const int y1 = std::min((int)(cy + r) + 1, h);
    const int x0 = std::max((int)(cx - r), 0);
    const int x1 = std::min((int)(cx + r) + 1, w);
    if (y1 <= y0 || x1 <= x0){
        return false;
    }
    cv::Mat hsv;
    cv::cvtColor(img(cv::Rect(x0, y0, x1 - x0, y1 - y0)), hsv, cv::COLOR_BGR2HSV);
    cv::Mat gold;                                           //  (hue 8 to 25, saturation 120 or more, value 180 or more)
    cv::inRange(hsv, cv::Scalar(8, 120, 180), cv::Scalar(25, 255, 255), gold);
    return (double)cv::countNonZero(gold) / ((double)hsv.rows * (double)hsv.cols) >= GOLD_SHARE;
}

bool quests_due(Map::Host& host, const State& state, const cv::Mat& img){
    if (!host.setting("quests", true) || host.wall() - state.t < EVERY){
        return false;
    }
    return quest_gold(img);
}

QString claim_quests(Map::Host& host, State& state){
    state.t = host.wall();
    host.log("quests: the quest button is gold - looking at the GO Pass");
    tap_fraction(host, BUTTON_X, BUTTON_Y);
    cv::Mat shot = Flow::settled(host, 2.5);
    Nav::Lines lines = host.ocr_lines(shot, 100, 2150, 0.6);
    host.save_picture("g_quest_0.png", shot);
    if (host.on_map(shot)){
        host.log("quests: the quest screen did not open");
        return "failed";
    }
    if (reward_encounter(host, state, lines)){
        return "catch";
    }
    const int research = claim_research(host, state, lines);
    if (research == -1){
        return "catch";
    }
    if (research == -2){
        return quests_full(host, state);
    }
    if (research > 0){
        shot = Flow::settled(host, 1.5);
        lines = host.ocr_lines(shot, 100, 2150, 0.6);
    }
    const int h = shot.rows;
    if (!tap_word(host, lines, {"GO PASS"}).has_value()){
        host.log(QString("quests: no GO PASS tab (%1)").arg(Nav::reads(lines, 80)));
        tap_fraction(host, CLOSE_X, CLOSE_Y);
        return "failed";
    }
    shot = Flow::settled(host, 1.5);
    lines = host.ocr_lines(shot, 100, 2150, 0.6);
    std::vector<std::optional<Found>> pages;
    for (const Nav::Line& line : lines){
        if (line.text.toUpper().remove(' ').contains("GOPASS") && line.text.contains(':') && line.y < 0.35 * h){
            pages.push_back(Found{line.text, line.x, line.y});
        }
    }
    if (pages.empty()){
        pages.push_back(std::nullopt);
    }
    bool claimed = research > 0;
    for (size_t p = 0; p < pages.size() && p < (size_t)PAGES; p++){
        const std::optional<Found>& page = pages[p];
        if (page.has_value()){
            host.tap(page->x, page->y);
            host.sleep(2.0);
        }
        bool found = false;
        for (int look = 0; look < PAGE_LOOKS; look++){      //  down the page to 'Claimable rewards' / VIEW REWARDS
            shot = host.screenshot();
            lines = host.ocr_lines(shot, 300, 2050, 0.6);
            found = tap_word(host, lines, {"VIEW", "REWARDS"}).has_value();
            if (found){
                break;
            }
            bool daily = false;
            for (const Nav::Line& line : lines){
                if (line.text.toUpper().contains("DAILY TASKS")){
                    daily = true;
                    break;
                }
            }
            if (daily){
                break;                                      //  (past the place where it would be)
            }
            host.swipe(884, 1700, 884, 900, 700);
            host.sleep(1.2);
        }
        if (!found){
            continue;
        }
        host.log(QString("quests: VIEW REWARDS on '%1'").arg(page.has_value() ? page->text : QString("the GO Pass")));
        shot = Flow::settled(host, 2.0);
        lines = host.ocr_lines(shot, 300, 2150, 0.6);
        host.save_picture("g_quest_rewards.png", shot);
        if (!tap_word(host, lines, {"CLAIM", "ALL"}).has_value()){
            host.log(QString("quests: no CLAIM ALL (%1)").arg(Nav::reads(lines, 80)));
            break;
        }
        claimed = true;
        host.log("quests: CLAIM ALL");
        host.sleep(4.0);
        shot = host.screenshot();
        lines = host.ocr_lines(shot, 300, 2150, 0.6);
        if (storage_full_reward(host, lines)){
            return quests_full(host, state);
        }
        if (reward_encounter(host, state, lines)){
            return "catch";
        }
        const std::pair<QString, double> klass = host.screen_class(shot);
        if (klass.first == "encounterScreen" && klass.second >= Catch::TH_CLASS){
            host.log("quests: a Pokémon came as a reward - the normal bot catches it");
            state.t = host.wall() - EVERY + 60;             //  (look again a minute after it)
            return "catch";
        }
        break;
    }
    close_quests(host);
    host.log(QString("quests: ") + (claimed ? "rewards claimed" : "nothing to claim in the GO Pass - looking again in an hour"));
    if (!claimed){                                          //  (the button stays gold for something else: research)
        state.t = host.wall() + NOTHING - EVERY;
    }
    return claimed ? "claimed" : "nothing";
}


std::vector<EggLabel> egg_labels(const Nav::Lines& lines, int h){
    int bonus = 10 * h;
    for (const Nav::Line& line : lines){
        if (line.text.toUpper().contains("BONUS")){
            bonus = std::min(bonus, line.y);
        }
    }
    std::vector<EggLabel> out;
    for (const Nav::Line& line : lines){
        if (line.y >= bonus){
            continue;
        }
        for (const Match& match : matches(line, EGG_KM)){
            out.push_back(EggLabel{match.m.captured(1), match.m.captured(2).toInt(), match.x, match.y});
        }
    }
    return out;
}

std::vector<Incubator> egg_incubators(const Nav::Lines& lines){
    std::optional<int> top;
    for (const Nav::Line& line : lines){
        if (line.text.toUpper().remove(' ').contains("INCUBATORS")){
            top = top.has_value() ? std::min(*top, line.y) : line.y;
        }
    }
    if (!top.has_value()){
        return {};
    }
    std::vector<Incubator> infinite;
    std::vector<Incubator> uses;
    for (const Nav::Line& line : lines){
        if (line.y <= *top){
            continue;
        }
        for (const Nav::Word& word : line.words){
            for (const char* sign : EGG_INFINITE){
                if (word.text.toUpper() == QString::fromUtf8(sign)){
                    infinite.push_back(Incubator{"the infinite one", word.x, word.y});
                    break;
                }
            }
        }
        for (const Match& match : matches(line, EGG_USES)){
            uses.push_back(Incubator{"'" + match.m.captured(0) + "'", match.x, match.y});
        }
    }
    std::stable_sort(uses.begin(), uses.end(), [](const Incubator& a, const Incubator& b){ return a.x < b.x; });
    infinite.insert(infinite.end(), uses.begin(), uses.end());
    return infinite;
}

std::optional<std::pair<int, int>> egg_tab(const Nav::Lines& lines, int h){
    std::map<QString, std::pair<int, int>> found;
    for (const Nav::Line& line : lines){
        for (const Nav::Word& word : line.words){
            if (word.y >= EGG_TABS_BAND * h){
                continue;
            }
            for (const char* name : {"EGGS", "POKEMON", "TAGS"}){
                const QString target = QString::fromLatin1(name);
                if (found.count(target) == 0 && Nav::like(word.text.toUpper(), target, 0.8)){
                    found[target] = {word.x, word.y};
                }
            }
        }
    }
    if (found.count("EGGS")){
        return found["EGGS"];
    }
    if (found.count("POKEMON") && found.count("TAGS") && found["TAGS"].first < found["POKEMON"].first){
        return std::make_pair(2 * found["POKEMON"].first - found["TAGS"].first, found["POKEMON"].second);
    }
    return std::nullopt;
}

bool still_main_menu(const Nav::Lines& lines){
    bool settings = false;
    bool items = false;
    for (const Nav::Line& line : lines){
        for (const Nav::Word& word : line.words){
            const QString text = word.text.toUpper();
            settings = settings || Nav::like(text, "SETTINGS", 0.8);
            items = items || Nav::like(text, "ITEMS", 0.8);
        }
    }
    return settings && items;
}

bool eggs_due(Map::Host& host, const EggState& state){
    return host.setting("eggs", true) && host.wall() - state.t >= EGG_EVERY;
}

QString incubate_eggs(Map::Host& host, EggState& state){
    state.t = host.wall();
    host.log("eggs: looking for an egg without an incubator");
    host.tap(884, 1985);                                    //  MENU_BTN
    cv::Mat shot = Flow::settled(host, 2.0);
    if (host.on_map(shot)){
        //  (9 Dec 2026, g_eggs_menu.png: 2 s after the tap the map was still there, the menu had not opened)
        host.log("eggs: the main menu did not open - tapping the menu button once more");
        host.tap(884, 1985);
        shot = Flow::settled(host, 2.0);
    }
    const int h = shot.rows;
    const int w = shot.cols;
    QString result = "failed";
    QString why;
    if (!tap_menu_word(host, host.ocr_lines(shot, 100, std::nullopt, 0.6), "POKEMON", 0.3, 0.9, h, Bag::ITEMS_ICON_DY * h / 2208.0)){
        why = "no POKÉMON in the main menu (debug/g_eggs_menu.png)";
        host.save_picture("g_eggs_menu.png", shot);
    }else{
        shot = Flow::settled(host, 2.5);
        for (int attempt = 0; attempt < EGG_OPEN_TRIES; attempt++){
            const Nav::Lines lines = host.ocr_lines(shot, 100, std::nullopt, 0.6);
            if (!still_main_menu(lines)){
                break;
            }
            //  (8 Dec 2026, g_eggs_tabs.png: 2.5 s after the tap the main menu was still there - a full storage opens slowly)
            if (attempt == 0){
                host.log("eggs: the main menu is still there - waiting for the Pokémon storage");
            }else{
                host.log("eggs: the main menu is still there - tapping POKÉMON once more");
                tap_menu_word(host, lines, "POKEMON", 0.3, 0.9, h, Bag::ITEMS_ICON_DY * h / 2208.0);
            }
            shot = Flow::settled(host, 2.5);
        }
        const std::optional<std::pair<int, int>> tab = egg_tab(host.ocr_lines(shot, 0, (int)(EGG_TABS_BAND * h), 1.0), h);
        if (!tab.has_value()){
            why = "no tab EGGS (debug/g_eggs_tabs.png)";
            host.save_picture("g_eggs_tabs.png", shot);
        }else{
            host.tap(tab->first, tab->second);
            shot = Flow::settled(host, 2.0);
            std::set<std::tuple<int, int, int>> tried;
            why = QString("every egg that was tapped (%1) is in an incubator already").arg(EGG_TRIES);
            result = "nothing";
            for (int attempt = 0; attempt < EGG_TRIES; attempt++){
                Nav::Lines lines = host.ocr_lines(shot, 100, std::nullopt, 0.6);
                std::vector<std::tuple<int, int, int>> eggs;        //  (km, y, x)
                for (const EggLabel& egg : egg_labels(lines, h)){
                    if (egg.walked == "0" && !tried.count(std::make_tuple(egg.km, egg.x / 40, egg.y / 40))){
                        eggs.emplace_back(egg.km, egg.y, egg.x);
                    }
                }
                std::sort(eggs.begin(), eggs.end());
                if (eggs.empty()){
                    result = "nothing";
                    why = "no egg without an incubator";
                    break;
                }
                const auto [km, y, x] = eggs[0];
                tried.insert(std::make_tuple(km, x / 40, y / 40));
                host.log(QString("eggs: the egg of %1 km at (%2, %3)").arg(km).arg(x).arg(y));
                host.tap(x, (int)(y - EGG_TAP_UP * w));
                shot = Flow::settled(host, 2.0);
                lines = host.ocr_lines(shot, 100, std::nullopt, 0.6);
                if (!egg_unhatched(lines)){
                    host.log(QString("eggs: that egg is in an incubator already (%1)").arg(Nav::reads(lines, 60)));
                    host.back();
                    shot = Flow::settled(host, 2.0);
                    continue;
                }
                const std::vector<Incubator> tiles = egg_incubators(lines);
                if (tiles.empty()){
                    result = "nothing";
                    why = "no free incubator that costs no PokéCoins";
                    state.t = host.wall() + EGG_NONE - EGG_EVERY;
                    break;
                }
                for (const Incubator& tile : tiles){
                    host.log(QString("eggs: the incubator %1 at (%2, %3)").arg(tile.name).arg(tile.x).arg(tile.y));
                    host.tap(tile.x, (int)(tile.y - EGG_TILE_UP * w));
                    shot = Flow::settled(host, 2.0);
                    lines = host.ocr_lines(shot, 100, std::nullopt, 0.6);
                    if (egg_buying(lines)){
                        break;
                    }
                    if (egg_unhatched(lines)){
                        bool tapped = false;
                        for (const Nav::Line& line : lines){
                            for (const Nav::Word& word : line.words){
                                if (word.text.toUpper() == "INCUBATE"){
                                    host.log(QString("eggs: INCUBATE at (%1, %2)").arg(word.x).arg(word.y));
                                    host.tap(word.x, word.y);
                                    shot = Flow::settled(host, 2.0);
                                    lines = host.ocr_lines(shot, 100, std::nullopt, 0.6);
                                    tapped = true;
                                    break;
                                }
                            }
                            if (tapped){
                                break;
                            }
                        }
                    }
                    if (egg_buying(lines)){
                        break;
                    }
                    if (!egg_unhatched(lines)){
                        result = "incubated";
                        why = QString("the egg of %1 km is in the incubator %2").arg(km).arg(tile.name);
                        break;
                    }
                }
                if (result != "incubated"){
                    result = "failed";
                    why = egg_buying(lines) ? "a screen to buy something came up - not touching it" : "the incubators did not take the egg";
                }
                break;
            }
        }
    }
    host.log("eggs: " + why);
    for (int k = 0; k < 4; k++){                            //  back to the map
        if (host.on_map(host.screenshot())){
            break;
        }
        host.back();
        host.sleep(1.5);
    }
    return result;
}

}
}
}
}

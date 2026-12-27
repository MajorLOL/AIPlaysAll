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
#include "AIPlaysAll_PokemonGoCards.h"
#include "AIPlaysAll_PokemonGoCatch.h"
#include "AIPlaysAll_PokemonGoFlow.h"
#include "AIPlaysAll_PokemonGoQuests.h"
#include "AIPlaysAll_PokemonGoStart.h"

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

//  The parts of `where` that have the orange of a button: hue 8 to 24, strong (saturation 130 or more) and light (`value` or more).  The letters in
//  them are filled up (`close`), what is thinner than `open` is left out.  The places are those of the whole picture.
std::vector<cv::Rect> orange_parts(const cv::Mat& img, cv::Rect where, int value, int close, int open){
    where &= cv::Rect(0, 0, img.cols, img.rows);
    if (where.width <= 0 || where.height <= 0 || img.type() != CV_8UC3){
        return {};
    }
    cv::Mat hsv;
    cv::cvtColor(img(where), hsv, cv::COLOR_BGR2HSV);
    cv::Mat orange;
    cv::inRange(hsv, cv::Scalar(8, 130, value), cv::Scalar(24, 255, 255), orange);
    cv::morphologyEx(orange, orange, cv::MORPH_CLOSE, cv::Mat::ones(close, close, CV_8U));
    cv::morphologyEx(orange, orange, cv::MORPH_OPEN, cv::Mat::ones(open, open, CV_8U));
    cv::Mat labels, stats, centroids;
    const int n = cv::connectedComponentsWithStats(orange, labels, stats, centroids);
    std::vector<cv::Rect> out;                              //  (in the order of their top rows)
    for (int i = 1; i < n; i++){
        out.emplace_back(
            where.x + stats.at<int>(i, cv::CC_STAT_LEFT), where.y + stats.at<int>(i, cv::CC_STAT_TOP),
            stats.at<int>(i, cv::CC_STAT_WIDTH), stats.at<int>(i, cv::CC_STAT_HEIGHT)
        );
    }
    return out;
}

//  The green button (VIEW REWARDS, START ENCOUNTER) under the line that has `words`: the reader does not always see its white letters.
std::optional<Start::Found> green_under(const cv::Mat& shot, const Nav::Lines& lines, const QString& words){
    for (const Nav::Line& line : lines){
        if (line.text.toUpper().remove(' ').contains(words)){
            return Start::find_pill_button(shot, line.y);
        }
    }
    return std::nullopt;
}

//  A Pokémon came as a reward, and the normal bot catches it: the quests are looked at again a minute after it.  With a full storage that can fail, and the
//  same Pokémon waits at the next look: then that one is not a minute away but FULL.
void look_after_catch(Map::Host& host, State& state){
    state.t = host.wall() - EVERY + (state.box_full ? FULL : 60);
}

//  _reward_encounter(): 'A Pokémon has appeared!' (a Pokémon of the GO Pass, 6 December): START ENCOUNTER, never LATER - the normal bot catches it, and
//  the quests are looked at again after it.
bool reward_encounter(Map::Host& host, State& state, const cv::Mat& shot, const Nav::Lines& lines){
    std::optional<Found> found = tap_word(host, lines, {"START", "ENCOUNTER"});
    if (!found.has_value()){
        //  (LATER, under it, is no button but green letters)
        if (const std::optional<Start::Found> button = green_under(shot, lines, "HASAPPEARED")){
            host.tap(button->x, button->y);
            found = Found{"START ENCOUNTER", button->x, button->y};
        }
    }
    if (!found.has_value()){
        return false;
    }
    host.log(QString("quests: a Pokémon came as a reward - START ENCOUNTER at (%1, %2), the normal bot catches it").arg(found->x).arg(found->y));
    look_after_catch(host, state);
    return true;
}

//  The same, or the Pokémon is there at once.  `as`: what it is the reward of, for the log.
bool pokemon_came(Map::Host& host, State& state, const cv::Mat& shot, const Nav::Lines& lines, const QString& as){
    if (reward_encounter(host, state, shot, lines)){
        return true;
    }
    const std::pair<QString, double> klass = host.screen_class(shot);
    if (klass.first != "encounterScreen" || klass.second < Catch::TH_CLASS){
        return false;
    }
    host.log("quests: a Pokémon came as " + as + " - the normal bot catches it");
    look_after_catch(host, state);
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

//  (24 Dec 2026, 17:09: an egg of 5 km that goes into an incubator can stand at '0 / 2,5 km', half the distance)
const QRegularExpression EGG_KM("(\\d+(?:[.,]\\d+)?) ?/ ?(\\d+(?:[.,]\\d+)?) ?KM");
const QRegularExpression EGG_USES("(\\d+) ?USES?\\b");
const char* const EGG_INFINITE[] = {"∞", "OO", "CO", "0O", "O0", "C0"};
const char* const INFINITE = "the infinite one";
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

//  'Your Pokémon storage is full.' is closed with its X, never MANAGE POKÉMON or GO TO UPGRADES: nothing is sent away.
void close_storage_full(Map::Host& host){
    tap_fraction(host, BAG_FULL_X, BAG_FULL_Y);
    host.sleep(2.0);
}

//  _storage_full_reward(): 'Your Pokémon storage is full.' after a claim - the Pokémon of the reward does not fit (7 December, MajorLOL: the bot kept
//  trying to claim the GO Pass rewards with a full storage).  `go_on`: there is more to look at that can fit.
bool storage_full_reward(Map::Host& host, const Nav::Lines& lines, bool go_on = false){
    if (!Nav::storage_full_popup(lines)){
        return false;
    }
    host.log(QString("quests: 'Your Pokémon storage is full.' - the reward does not fit; closing it, %1 "
                     "(make room in the Pokémon storage yourself)")
        .arg(go_on ? QString("the rest is looked at all the same") : QString("the quests wait %1 hours").arg((int)(FULL / 3600))));
    close_storage_full(host);
    return true;
}

void close_quests(Map::Host& host, int closes = CLOSES){
    for (int k = 0; k < closes; k++){                       //  close: the round X at the bottom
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

//  The page was scrolled down (`down` times): up again.
void scroll_up(Map::Host& host, int down){
    for (int k = 0; k < down; k++){
        host.swipe(884, 900, 884, 1700, 700);
        host.sleep(1.2);
    }
}

//  What an orange bar says: its white letters as black ones on white, without its frame and what is drawn at its ends, read as one line.  (26 December
//  2026, 20:32, g_quest_0.png: a bar at the bottom edge of the screen, its words whole.  As a part of the page, in the darkest of the three colours, the
//  reader gave '|' for them; like this it gives CLAIM REWARD, and also with a part of the round X over them.)  The place is that of its first word.
Found bar_says(Map::Host& host, const cv::Mat& shot, const cv::Rect& bar){
    const int frame = (int)(0.012 * shot.cols);
    const int end = bar.y + bar.height >= shot.rows ? 0 : frame;                    //  (cut off by the edge of the screen: no frame there)
    const cv::Rect inside(bar.x + bar.width / 5, bar.y + frame, bar.width * 3 / 5, bar.height - frame - end);
    cv::Mat letters;
    cv::threshold(darkest(shot(inside)), letters, 200, 255, cv::THRESH_BINARY);
    const cv::Rect words = cv::boundingRect(letters);
    if (words.empty()){
        return Found{QString(), inside.x, inside.y};
    }
    cv::Mat page;
    cv::copyMakeBorder(255 - letters, page, 20, 20, 20, 20, cv::BORDER_CONSTANT, cv::Scalar(255));
    return Found{host.ocr_line(page, 1).toUpper(), inside.x + words.x + words.width / 8, inside.y + words.y + words.height / 2};
}

struct Claim{
    std::optional<Found> found;                             //  CLAIM REWARD
    std::optional<cv::Rect> hidden;                         //  or an orange bar that has to stand free first: the edge of the screen or the round X is in the way
    QStringList unread;                                     //  what the orange bars say that do not say it
};

//  CLAIM REWARD: as the reader saw it, or read on an orange bar (its white letters are not in the grey picture).  `edge`: a bar that is cut off by the
//  bottom edge of the screen counts too.
Claim claim_reward(Map::Host& host, const cv::Mat& shot, const Nav::Lines& lines, bool edge){
    Claim out;
    for (const Nav::Line& line : lines){
        if (line.text.toUpper().remove(' ').contains("CLAIMREWARD")){
            out.found = Found{line.text, line.x, line.y};
            return out;
        }
    }
    for (const cv::Rect& bar : claim_bars(shot)){
        const bool cut = bar.y + bar.height >= shot.rows - 2;
        if (edge || !cut){
            const Found words = bar_says(host, shot, bar);
            if (words.text.contains("CLAIM")){
                out.found = words;
                return out;
            }
            out.unread << QString("'%1' at %2").arg(words.text).arg(bar.y);
        }
        const bool under_x = bar.y < 0.945 * shot.rows && bar.y + bar.height > 0.845 * shot.rows;       //  (the round X: rows 1872 to 2080 of 2208)
        if (!out.hidden.has_value() && (cut || under_x)){
            out.hidden = bar;
        }
    }
    return out;
}

//  What claim_research() did.
struct Research{
    int claimed = 0;                                        //  how often CLAIM REWARD was tapped
    bool pokemon = false;                                   //  a Pokémon came as the reward, and its encounter was opened
    bool bag_full = false;                                  //  the last reward does not fit: in the bag
    bool no_room = false;                                   //  ... in the Pokémon storage
    int down = 0;                                           //  so many swipes of scroll_up() bring the page back to where it was
};

//  _claim_research(): the quest screen opens on RESEARCH - TODAY.  When its orange bar CLAIM REWARD is there (the reward of the research of the day,
//  7 December: the quest button is gold for it too, and the bot only looked at the GO PASS), it is tapped.  A bar that is still there after a tap is tapped
//  at most RESEARCH_CLAIMS times; 'Your Item Bag is full!' and 'Your Pokémon storage is full.' end it.
Research claim_research(Map::Host& host, State& state, cv::Mat shot, Nav::Lines lines){
    Research out;
    if (state.box_full && state.no_room.has_value() && host.wall() - *state.no_room < FULL){
        host.log("quests: a reward of the research waits for room in the Pokémon storage - leaving it");
        out.no_room = true;
        return out;
    }
    bool moved = false;                                     //  the page has been scrolled for the bar that is next
    while (out.claimed < RESEARCH_CLAIMS){
        const Claim claim = claim_reward(host, shot, lines, moved);
        if (!claim.found.has_value()){
            if (moved || !claim.hidden.has_value()){
                if (!claim.unread.isEmpty()){
                    host.log("quests: an orange bar in the research does not say CLAIM REWARD: " + claim.unread.join(", "));
                }
                break;
            }
            moved = true;
            host.swipe(884, 1700, 884, 1700 - std::clamp(claim.hidden->y - (int)(BAR_TO * shot.rows), 200, 1100), BAR_MS);
            host.sleep(1.2);
            out.down += 2;
            shot = host.screenshot();
            lines.clear();                                  //  (the bars are read by themselves)
            continue;
        }
        moved = false;
        const cv::Mat before = shot;
        host.log(QString("quests: CLAIM REWARD of the research at (%1, %2)").arg(claim.found->x).arg(claim.found->y));
        host.tap(claim.found->x, claim.found->y);
        shot = Flow::settled(host, 3.0);
        lines = host.ocr_lines(shot, 100, 2150, 0.6);
        if (Nav::bag_full_popup(lines)){                    //  (the reward does not fit: closed with its X, never MANAGE ITEMS or UPGRADE)
            host.log("quests: 'Your Item Bag is full!' - the reward of the research does not fit; closing it (the bag clean-up makes room, "
                     "or discard items yourself)");
            tap_fraction(host, BAG_FULL_X, BAG_FULL_Y);
            host.sleep(2.0);
            out.bag_full = true;
            return out;
        }
        if (storage_full_reward(host, lines, true)){
            state.box_full = true;
            out.no_room = true;
        }else if (pokemon_came(host, state, shot, lines, "the reward of the research")){
            out.pokemon = true;
            return out;
        }else if (state.box_full && !Flow::screen_changed(before, shot, 0.01)){
            host.log("quests: CLAIM REWARD does nothing, and the Pokémon storage is full - leaving it");
            out.no_room = true;
        }
        if (out.no_room){
            state.no_room = host.wall();
            return out;
        }
        out.claimed++;
    }
    return out;
}

//  The tab GO PASS.  Its orange dot (something of it can be claimed) takes the reader's eye off the name: '@ RESEARCH' (9 of 9 times 'no GO PASS tab').
bool open_pass(Map::Host& host, const cv::Mat& shot, const Nav::Lines& lines){
    if (tap_word(host, lines, {"GO PASS"}).has_value()){
        return true;
    }
    for (const Nav::Line& line : lines){
        for (const Nav::Word& word : line.words){
            if (!Nav::like(word.text.toUpper(), "RESEARCH", 0.8)){
                continue;
            }
            if (const std::optional<Loop::Point> dot = pass_dot(shot, word.y)){
                host.log(QString("quests: the orange dot of the tab GO PASS at (%1, %2)").arg(dot->x).arg(dot->y));
                host.tap(dot->x + (int)(DOT_TO_NAME * shot.cols), dot->y);
                return true;
            }
        }
    }
    return false;
}

//  The names in the row under the tabs, as they are on the screen now.  The reader is given that row alone, in the darkest of the three colours.  In grey
//  it missed names on a screenshot of the phone (24 December): of the whole page EVENTS, which had a dot beside it (something new, or something to claim),
//  and of the top of the page (rows 100 to 700) all of them.  In the log of that visit: "the pass 'DECEMBER' is not in view any more".
std::vector<Name> read_row(Map::Host& host, const cv::Mat& shot){
    const int from = (int)((ROW_FROM - ROW_ROOM) * shot.rows);
    const int to = (int)((ROW_TO + ROW_ROOM) * shot.rows);
    return row_names(host.ocr_lines(darkest(shot), from, to, 0.6), shot.cols, shot.rows);
}

//  The one of those names that is `text`.
std::optional<Name> named(const std::vector<Name>& names, const QString& text){
    for (const Name& name : names){
        if (Nav::like(name.text, text, 0.8)){
            return name;
        }
    }
    return std::nullopt;
}

//  All of them, for the log.
QString all_names(const std::vector<Name>& names){
    QStringList out;
    for (const Name& name : names){
        out << name.text;
    }
    return out.isEmpty() ? QString("no names") : out.join(" | ");
}

//  The name `text` in that row, where it is now.  The page may have been scrolled down (`down` times) and the row with it: then up again first.
std::optional<Name> find_name(Map::Host& host, const QString& text, int down){
    for (int attempt = 0; attempt < 2; attempt++){
        const cv::Mat shot = host.screenshot();
        if (host.on_map(shot)){
            return std::nullopt;
        }
        const std::vector<Name> names = read_row(host, shot);
        if (const std::optional<Name> name = named(names, text)){
            return name;
        }
        if (down == 0 || attempt > 0){
            host.log(QString("quests: '%1' is not in the row under the tabs (%2, debug/g_quest_row.png)").arg(text, all_names(names)));
            host.save_picture("g_quest_row.png", shot);
            return std::nullopt;
        }
        scroll_up(host, down);
    }
    return std::nullopt;
}

//  Is one of these words in a line of the reader above the row `below`?  (It can write two words as one.)
bool says(const Nav::Lines& lines, const QStringList& any, int below = CANVAS_H){
    for (const Nav::Line& line : lines){
        if (line.y >= below){
            continue;
        }
        const QString text = line.text.toUpper().remove(' ');
        for (const QString& words : any){
            if (text.contains(words)){
                return true;
            }
        }
    }
    return false;
}

//  What next_pass() found.
struct NextPass{
    std::optional<Name> name;                               //  nothing: the name is not there
    bool pokemon = false;                                   //  a Pokémon came as a reward, and its encounter was opened
    bool no_room = false;                                   //  'Your Pokémon storage is full.' came, and was closed
};

//  From the list of rewards of one pass back to the page with the names of the passes, to the name `text` in their row.  26 December 2026, 00:45, 13:30 and
//  13:48: after CLAIM ALL one X was not enough (closing the rest took 13 to 16 s then, from the page of a pass it takes 9 to 10).  What the game shows after
//  CLAIM ALL has not been seen yet, so every picture is looked at first: nothing is tapped on the map or on the page of the pass (its X closes the quests),
//  and elsewhere the X that is seen there.  When none is seen three times in a row its place is tapped, as close_quests() does: a screen that goes at a tap.
NextPass next_pass(Map::Host& host, State& state, const QString& text, int down){
    NextPass out;
    QString read = all_names({});
    int taps = 0;
    int without = 0;                                        //  so many looks in a row without an X
    bool up = false;                                        //  this screen has been scrolled up
    for (int look = 0; look < PASS_LOOKS; look++){
        const cv::Mat shot = host.screenshot();
        if (host.on_map(shot)){
            host.log(QString("quests: the map is back, and '%1' has not been looked at").arg(text));
            return out;
        }
        const std::vector<Name> names = read_row(host, shot);
        out.name = named(names, text);
        if (out.name.has_value()){
            host.log(QString("quests: back at the passes (the X was tapped %1 times)").arg(taps));
            return out;
        }
        read = all_names(names);
        host.save_picture("g_quest_row.png", shot);         //  (the last one that was not the row: to see afterwards what was there)
        const Nav::Lines lines = host.ocr_lines(shot, 300, 2150, 0.6);
        if (storage_full_reward(host, lines, true)){
            out.no_room = true;
            continue;
        }
        if (pokemon_came(host, state, shot, lines, "a reward")){
            out.pokemon = true;
            return out;
        }
        const bool page = says(lines, {"RESEARCH"}, (int)(ROW_FROM * shot.rows)) || says(lines, {"CLAIMABLE", "VIEWREWARDS", "DAILYTASKS"});
        //  ('Next rank' and 'Bonuses' stand on both.  'ENDS IN' is in capitals on the list and 'Ends in' on the page: taken for the list, a page that is
        //  scrolled down got the X that closes the quests.)
        const bool list = !page && std::any_of(lines.begin(), lines.end(), [](const Nav::Line& line){ return line.text.contains("ENDS IN"); });
        if (down > 0 && !list && !up){                      //  (the page of the pass comes back as far down as it was, and the row can be above it)
            scroll_up(host, down);
            up = true;
            continue;
        }
        if (!page && taps < CLOSES){
            const std::optional<Vision::Spot> x = Cards::round_x(shot);
            without = x.has_value() ? 0 : without + 1;
            if (x.has_value() || without == 3){
                tap_fraction(host, x.has_value() ? x->x : CLOSE_X, x.has_value() ? x->y : CLOSE_Y);
                taps++;
                without = 0;
                up = false;
            }
        }
        host.sleep(2.0);                                    //  (no X: something still moves)
    }
    host.log(QString("quests: '%1' is not in the row under the tabs (%2, debug/g_quest_row.png)").arg(text, read));
    return out;
}

//  The picture of a tab of the research, to see afterwards what was there.
void keep_tab(Map::Host& host, const QString& tab, const cv::Mat& shot){
    if (tab == "TODAY"){
        host.save_picture("g_quest_today.png", shot);
    }else if (tab == "EVENTS"){
        host.save_picture("g_quest_events.png", shot);
    }else{
        host.save_picture("g_quest_special.png", shot);
    }
}

}


cv::Mat darkest(const cv::Mat& img){
    if (img.channels() < 3){
        return img;
    }
    std::vector<cv::Mat> colours;
    cv::split(img, colours);
    cv::Mat out;
    cv::min(colours[0], colours[1], out);
    cv::min(out, colours[2], out);
    return out;
}

std::optional<Loop::Point> pass_dot(const cv::Mat& img, int row){
    const int w = img.cols;
    const int reach = (int)(0.03 * w);
    for (const cv::Rect& part : orange_parts(img, cv::Rect(0, row - reach, w / 2, 2 * reach), 200, 5, 5)){
        const int small = std::min(part.width, part.height);
        const int large = std::max(part.width, part.height);
        if (0.010 * w <= small && large <= 0.035 * w && large - small <= 0.3 * large){
            return Loop::Point{part.x + part.width / 2, part.y + part.height / 2};
        }
    }
    return std::nullopt;
}

std::vector<cv::Rect> claim_bars(const cv::Mat& img){
    const int w = img.cols;
    const int top = (int)(ROW_TO * img.rows);
    std::vector<cv::Rect> out;
    for (const cv::Rect& part : orange_parts(img, cv::Rect(0, top, w, img.rows - top), 200, 25, 25)){
        if (part.width >= 0.5 * w && part.height >= 0.045 * w){
            out.push_back(part);
        }
    }
    return out;
}

std::optional<Loop::Point> claim_all_button(const cv::Mat& img){
    const int w = img.cols;
    const int top = (int)(0.80 * img.rows);
    for (const cv::Rect& part : orange_parts(img, cv::Rect(0, top, (int)(0.42 * w), img.rows - top), 215, 25, 25)){
        if (0.03 * w <= part.x && part.x <= 0.12 * w && 0.14 * w <= part.width && part.width <= 0.32 * w
            && 0.05 * w <= part.height && part.height <= 0.12 * w){
            return Loop::Point{part.x + part.width / 2, part.y + part.height / 2};
        }
    }
    return std::nullopt;
}

std::vector<Name> row_names(const Nav::Lines& lines, int w, int h){
    std::vector<Name> out;
    for (const Nav::Line& line : lines){
        if (line.y < ROW_FROM * h || line.y >= ROW_TO * h){
            continue;
        }
        const Nav::Word* first = nullptr;
        const Nav::Word* last = nullptr;
        for (const Nav::Word& word : line.words){
            //  The words of a name stand one space apart, two names much further: what is left of the way from middle to middle without half of each word.
            const double apart = last == nullptr ? w : word.x - last->x - LETTER * w * (double)(word.text.size() + last->text.size()) / 2;
            if (apart > NAMES_APART * w){
                first = &word;
                out.push_back(Name{word.text.toUpper(), word.x, line.y});
            }else{
                out.back().text += " " + word.text.toUpper();
                out.back().x = (first->x + word.x) / 2;
            }
            last = &word;
        }
    }
    return out;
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

bool quests_due(Map::Host& host, State& state, const cv::Mat& img){
    if (!host.setting("quests", true) || host.wall() - state.t < EVERY){
        return false;
    }
    state.box_full = Map::box_full_ball(img);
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
    if (reward_encounter(host, state, shot, lines)){
        return "catch";
    }
    const Research research = claim_research(host, state, shot, lines);
    if (research.pokemon){
        return "catch";
    }
    scroll_up(host, research.down);                         //  (the two tabs can have gone along)
    if (research.claimed > 0 || research.down > 0){
        shot = Flow::settled(host, 1.5);
        lines = host.ocr_lines(shot, 100, 2150, 0.6);
    }
    const int h = shot.rows;
    if (!open_pass(host, shot, lines)){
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
    //  (7 December: two passes that run at the same time, side by side: TROPICAL PARADISE | DECEMBER)
    const std::vector<Name> names = pages.empty() ? read_row(host, shot) : std::vector<Name>();
    const bool side_by_side = names.size() > 1;
    if (side_by_side){
        host.log("quests: passes side by side: " + all_names(names));
    }
    for (size_t i = 0; side_by_side && i < names.size(); i++){
        pages.push_back(Found{names[i].text, names[i].x, names[i].y});
    }
    if (pages.empty()){
        pages.push_back(std::nullopt);
    }
    bool claimed = research.claimed > 0;
    bool no_room = research.no_room;                        //  a reward does not fit in the full Pokémon storage
    bool list = false;                                      //  the list of rewards of a pass is open
    int down = 0;
    const size_t last = std::min(pages.size(), (size_t)PAGES) - 1;
    for (size_t p = 0; p <= last; p++){
        std::optional<Found> page = pages[p];
        if (side_by_side && p > 0){
            std::optional<Name> name;
            if (list){
                const NextPass next = next_pass(host, state, page->text, down);
                if (next.pokemon){
                    return "catch";
                }
                no_room = no_room || next.no_room;
                name = next.name;
            }else{
                name = find_name(host, page->text, down);
            }
            if (!name.has_value()){
                break;
            }
            page = Found{name->text, name->x, name->y};
            list = false;
        }
        if (page.has_value()){
            host.tap(page->x, page->y);
            host.sleep(2.0);
        }
        down = 0;
        bool found = false;
        for (int look = 0; look < PAGE_LOOKS; look++){      //  down the page to 'Claimable rewards' / VIEW REWARDS
            shot = host.screenshot();
            lines = host.ocr_lines(shot, 300, 2050, 0.6);
            found = tap_word(host, lines, {"VIEW", "REWARDS"}).has_value();
            if (!found){
                if (const std::optional<Start::Found> button = green_under(shot, lines, "CLAIMABLEREWARDS")){
                    host.tap(button->x - (int)(BESIDE_X * shot.cols), button->y);
                    found = true;
                }
            }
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
            down++;
        }
        if (!found){
            continue;
        }
        host.log(QString("quests: VIEW REWARDS on '%1'").arg(page.has_value() ? page->text : QString("the GO Pass")));
        list = true;
        shot = Flow::settled(host, 2.0);
        lines = host.ocr_lines(shot, 300, 2150, 0.6);
        host.save_picture("g_quest_rewards.png", shot);
        const bool read = tap_word(host, lines, {"CLAIM", "ALL"}).has_value();
        const std::optional<Loop::Point> button = read ? std::nullopt : claim_all_button(shot);
        if (button.has_value()){
            host.tap(button->x, button->y);
        }else if (!read){
            host.log(QString("quests: no CLAIM ALL (%1)").arg(Nav::reads(lines, 80)));
            if (side_by_side){
                continue;                                   //  (the next pass)
            }
            break;
        }
        host.log("quests: CLAIM ALL");
        host.sleep(4.0);
        shot = host.screenshot();
        lines = host.ocr_lines(shot, 300, 2150, 0.6);
        if (button.has_value()){
            host.save_picture("g_quest_claimed.png", shot);     //  (nobody has seen yet what the game shows after it)
        }
        if (Nav::bag_full_popup(lines)){                    //  (closed with its X, never MANAGE ITEMS or UPGRADE)
            tap_fraction(host, BAG_FULL_X, BAG_FULL_Y);
            host.sleep(2.0);
            close_quests(host);
            host.log("quests: 'Your Item Bag is full!' - not every reward of the GO Pass fits (the bag clean-up makes room, or discard items "
                     "yourself); looking again in an hour");
            state.t = host.wall() + NOTHING - EVERY;
            return "failed";
        }
        const bool more = side_by_side && p < last;         //  (the next pass can have rewards that do fit)
        if (storage_full_reward(host, lines, more)){
            if (!more){
                return quests_full(host, state);
            }
            no_room = true;
            continue;
        }
        claimed = true;
        if (pokemon_came(host, state, shot, lines, "a reward")){
            return "catch";
        }
        if (!side_by_side){
            break;
        }
    }
    if (no_room && !claimed){
        return quests_full(host, state);
    }
    close_quests(host, side_by_side && list ? CLOSES + 1 : CLOSES);     //  (the list, and what can lie over it after CLAIM ALL)
    host.log(QString("quests: ") + (claimed ? "rewards claimed" : "nothing to claim in the GO Pass - looking again in an hour"));
    if (!claimed){                                          //  (the button stays gold for something else: research)
        state.t = host.wall() + NOTHING - EVERY;
    }
    return claimed ? "claimed" : "nothing";
}

QString claim_rest(Map::Host& host, State& state){
    host.sleep(1.0);                                        //  (the map has only just come back)
    if (!quest_gold(host.screenshot())){
        return "nothing";                                   //  (it was gold for something new, and that has been seen now)
    }
    host.log("quests: the quest button is still gold - looking at the rest of the research");
    tap_fraction(host, BUTTON_X, BUTTON_Y);
    cv::Mat shot = Flow::settled(host, 2.5);
    if (host.on_map(shot)){
        host.log("quests: the quest screen did not open");
        return "failed";
    }
    if (!named(read_row(host, shot), "TODAY").has_value() && tap_word(host, host.ocr_lines(shot, 100, 700, 0.6), {"RESEARCH"}).has_value()){
        host.sleep(2.0);                                    //  (it opened on the GO PASS)
    }
    int claimed = 0;
    bool no_room = false;
    int seen = 0;
    int down = 0;
    QStringList waits;                                      //  the tabs with something to claim that is left to the person
    for (const QString& tab : QStringList{"TODAY", "EVENTS", "SPECIAL"}){
        const std::optional<Name> name = find_name(host, tab, down);
        if (!name.has_value()){
            continue;
        }
        seen++;
        host.tap(name->x, name->y);
        shot = Flow::settled(host, 1.5);
        keep_tab(host, tab, shot);
        down = 0;
        for (int look = 0; look < REST_LOOKS; look++){
            if (look > 0){
                host.swipe(884, 1700, 884, 900, 700);
                host.sleep(1.2);
                const cv::Mat next = host.screenshot();
                if (!Flow::screen_changed(shot, next, 0.01)){
                    break;                                  //  (the end of the page)
                }
                shot = next;
                down++;
            }
            if (tab != "TODAY"){
                if (claim_reward(host, shot, {}, true).found.has_value()){
                    host.log(QString("quests: %1 has a reward to claim, which is left to you (debug/g_quest_%2.png)").arg(tab, tab.toLower()));
                    keep_tab(host, tab, shot);
                    waits << tab;
                    break;
                }
                continue;
            }
            const Research research = claim_research(host, state, shot, {});
            if (research.pokemon){
                return "catch";
            }
            if (research.bag_full){
                close_quests(host);
                state.t = host.wall() + NOTHING - EVERY;
                return "failed";
            }
            claimed += research.claimed;
            down += research.down;
            no_room = research.no_room;
            if (no_room){
                break;                                      //  (on to the next tab)
            }
            if (research.claimed > 0 || research.down > 0){
                shot = host.screenshot();
            }
        }
        if (claimed > 0){
            break;                                          //  (the next look comes in 15 minutes, when the button is still gold)
        }
    }
    if (no_room && claimed == 0){
        return quests_full(host, state);
    }
    close_quests(host);
    if (seen == 0){
        return "failed";
    }
    if (claimed > 0){
        host.log("quests: rewards of the research claimed");
        state.t = host.wall();
        return "claimed";
    }
    host.log(QString("quests: %1 - looking again in %2 hours").arg(waits.isEmpty() ? QString("nothing to claim in the research either")
        : "what is left is in " + waits.join(" and ")).arg((int)(REST / 3600)));
    state.t = host.wall() + REST - EVERY;
    return "nothing";
}


std::vector<EggLabel> egg_labels(const Nav::Lines& read, int h){
    //  (24 Dec 2026, 17:09: the round X and the incubator under the eggs, y 2015 to 2108, are read as signs in the line of the km, y 1782 to 1790:
    //  '0/ , 2,5 KM 0/ 2,5 @ KM @' - only words at one height belong together)
    Nav::Lines lines;
    for (const Nav::Line& line : read){
        const size_t first = lines.size();
        for (const Nav::Word& word : line.words){
            size_t i = first;
            while (i < lines.size() && std::abs(lines[i].y - word.y) > EGG_KM_HEIGHT * h){
                i++;
            }
            if (i == lines.size()){
                lines.push_back(Nav::Line{word.text, word.x, word.y, {word}});
            }else{
                lines[i].text += ' ' + word.text;
                lines[i].words.push_back(word);
            }
        }
    }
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
            out.push_back(EggLabel{match.m.captured(1), match.m.captured(2).replace(',', '.').toDouble(), match.x, match.y});
        }
    }
    return out;
}

bool egg_incubated(const cv::Mat& img, const EggLabel& egg){
    //  (24 Dec 2026, g_eggs_after.png, 1768 px wide: the 0 of the 1 km and of the 2,5 km egg in an incubator has 925 and 932 px of RGB (24, 231, 216), from
    //  139 to 77 px left of the middle of the label; the 0 of the 5 km egg without one has none, it is (68, 105, 108))
    const int w = img.cols;
    const cv::Rect zero = cv::Rect(egg.x - (int)(0.10 * w), egg.y - (int)(0.02 * w), (int)(0.08 * w), (int)(0.04 * w)) & cv::Rect(0, 0, img.cols, img.rows);
    if (zero.width <= 0 || zero.height <= 0 || img.type() != CV_8UC3){
        return false;
    }
    cv::Mat hsv, turquoise;
    cv::cvtColor(img(zero), hsv, cv::COLOR_BGR2HSV);
    cv::inRange(hsv, cv::Scalar(80, 120, 190), cv::Scalar(96, 255, 255), turquoise);
    const int n = cv::countNonZero(turquoise);              //  (a page that is turquoise all over says nothing: the egg is opened, and its page says it)
    return 0.0001 * w * w <= n && n <= 0.0006 * w * w;
}

std::optional<int> incubators_title(const Nav::Lines& lines){
    std::optional<int> top;
    for (const Nav::Line& line : lines){
        if (line.text.toUpper().remove(' ').contains("INCUBATORS")){
            top = top.has_value() ? std::min(*top, line.y) : line.y;
        }
    }
    return top;
}

std::vector<Incubator> egg_incubators(const Nav::Lines& lines){
    const std::optional<int> top = incubators_title(lines);
    if (!top.has_value()){
        return {};
    }
    std::vector<Incubator> infinite;
    std::vector<Incubator> uses;
    for (const Nav::Line& line : lines){
        if (line.y <= *top){
            continue;
        }
        for (size_t i = 0; i < line.words.size(); i++){
            const Nav::Word& word = line.words[i];
            //  (a round sign with a number right beside it is the coin of a price: '1 USE 2 USE CO 200')
            static const QRegularExpression PRICE("^\\d+$");
            if (i + 1 < line.words.size() && line.words[i + 1].x - word.x < 0.12 * CANVAS_W && line.words[i + 1].text.contains(PRICE)){
                continue;
            }
            for (const char* sign : EGG_INFINITE){
                if (word.text.toUpper() == QString::fromUtf8(sign)){
                    infinite.push_back(Incubator{INFINITE, word.x, word.y});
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

std::optional<Incubator> infinite_incubator(const cv::Mat& img, int title){
    const int w = img.cols;
    const cv::Rect row = cv::Rect(0, title, w, (int)(EGG_ROW * w)) & cv::Rect(0, 0, img.cols, img.rows);
    if (row.width <= 0 || row.height <= 0 || img.type() != CV_8UC3){
        return std::nullopt;
    }
    cv::Mat hsv, low, high;
    cv::cvtColor(img(row), hsv, cv::COLOR_BGR2HSV);
    cv::inRange(hsv, cv::Scalar(0, 150, 120), cv::Scalar(12, 255, 255), low);
    cv::inRange(hsv, cv::Scalar(170, 150, 120), cv::Scalar(180, 255, 255), high);
    const cv::Mat red = low | high;
    //  (closed over the glass, so that the rim and the ring are one part)
    cv::Mat whole;
    cv::morphologyEx(red, whole, cv::MORPH_CLOSE, cv::Mat::ones((int)(0.13 * w), (int)(0.03 * w), CV_8U));
    cv::Mat labels, stats, centroids;
    const int n = cv::connectedComponentsWithStats(whole, labels, stats, centroids);
    for (int i = 1; i < n; i++){
        const cv::Rect part(
            stats.at<int>(i, cv::CC_STAT_LEFT), stats.at<int>(i, cv::CC_STAT_TOP),
            stats.at<int>(i, cv::CC_STAT_WIDTH), stats.at<int>(i, cv::CC_STAT_HEIGHT)
        );
        if (0.08 * w <= part.width && part.width <= 0.17 * w && 0.10 * w <= part.height && part.height <= 0.20 * w
            && cv::countNonZero(red(part)) >= 0.0006 * w * w){
            const int middle = row.y + part.y + part.height / 2;
            return Incubator{INFINITE, part.x + part.width / 2, middle + (int)(EGG_TILE_UP * w)};       //  (as with the others: the place of what is under it)
        }
    }
    return std::nullopt;
}

std::vector<Incubator> free_incubators(const cv::Mat& img, const Nav::Lines& lines){
    const std::optional<int> title = incubators_title(lines);
    if (!title.has_value()){
        return {};
    }
    std::vector<Incubator> out;
    if (const std::optional<Incubator> infinite = infinite_incubator(img, *title)){
        static const QRegularExpression NUMBER("\\d");
        bool priced = false;                                //  (or it has a number of uses: then it is in the list of those)
        for (const Nav::Line& line : lines){
            for (const Nav::Word& word : line.words){
                priced = priced || (std::abs(word.x - infinite->x) < 0.12 * img.cols && std::abs(word.y - infinite->y) < 0.08 * img.cols
                    && word.text.contains(NUMBER));
            }
        }
        if (!priced){
            out.push_back(*infinite);
        }
    }
    for (const Incubator& one : egg_incubators(lines)){
        if (one.name != INFINITE){
            out.push_back(one);
        }
    }
    return out;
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

bool eggs_due(Map::Host& host, EggState& state, const cv::Mat& img){
    if (!host.setting("eggs", true) || host.wall() - state.t < EGG_EVERY){
        return false;
    }
    if (!Map::box_full_ball(img)){
        state.full = false;
        return true;
    }
    if (!state.full){
        state.full = true;
        host.log("eggs: the Pokémon storage is full (gold ball) - the game puts no egg in an incubator then; the eggs wait until there is room");
    }
    return false;
}

namespace{

//  'Your Pokémon storage is full.' instead of the row of incubators (25 December 2026, 00:37, 02:40 and 08:14: 'the incubators did not open').  That is no
//  fault of the bot: closed, and said in `why`.  (Not the tab EGGS, where 'Bonus Storage' stands under the eggs.)
bool storage_full_egg(Map::Host& host, const Nav::Lines& lines, int h, QString& why){
    if (!Nav::storage_full_popup(lines) || !egg_labels(lines, h).empty()){
        return false;
    }
    close_storage_full(host);
    why = QString("'Your Pokémon storage is full.' - the game puts no egg in an incubator then; looking again in %1 hours (make room in the Pokémon "
                  "storage yourself)").arg((int)(EGG_NONE / 3600));
    return true;
}

//  The page of an egg of `km` km without an incubator is open, and INCUBATE is the green `button` on it: puts the egg in an incubator of the row that slides up.
//  Returns 'incubated', 'nothing' (no free one that costs nothing, or a full Pokémon storage) or 'failed'; `why` says what it was.  The row is closed again.
QString fill_incubator(Map::Host& host, cv::Mat shot, Start::Found button, double km, QString& why){
    const char* const SELLS = "a screen to buy something came up - not touching it";
    Nav::Lines lines;
    const auto look = [&]{
        shot = Flow::settled(host, 2.0);
        lines = host.ocr_lines(shot, 100, std::nullopt, 0.6);
    };
    //  (left of the middle: the round X can lie over it)
    const auto incubate = [&]{
        host.log(QString("eggs: INCUBATE at (%1, %2)").arg(button.x).arg(button.y));
        host.tap(button.x - (int)(BESIDE_X * shot.cols), button.y);
        look();
    };
    for (int attempt = 0; attempt < EGG_OPEN_TRIES; attempt++){
        incubate();
        if (egg_buying(lines) || incubators_title(lines).has_value() || !egg_unhatched(lines)){
            break;                                          //  (still the page of the egg: the tap was lost)
        }
    }
    host.save_picture("g_eggs_incubators.png", shot);       //  (what there is, to see afterwards)
    if (storage_full_egg(host, lines, shot.rows, why)){
        return "nothing";
    }
    if (egg_buying(lines)){
        why = SELLS;
        return "failed";
    }
    if (!incubators_title(lines).has_value()){
        if (!egg_unhatched(lines) && !egg_labels(lines, shot.rows).empty() && !Start::find_pill_button(shot, 0).has_value()){
            why = QString("the egg of %1 km went into an incubator at once").arg(km);
            return "incubated";
        }
        why = QString("the incubators did not open (%1, debug/g_eggs_incubators.png)").arg(Nav::reads(lines, 60));
        return "failed";
    }
    const std::vector<Incubator> tiles = free_incubators(shot, lines);
    QString result = "nothing";
    why = "no free incubator that costs no PokéCoins";
    for (const Incubator& tile : tiles){
        if (!incubators_title(lines).has_value()){
            break;
        }
        result = "failed";
        host.log(QString("eggs: the incubator %1 at (%2, %3)").arg(tile.name).arg(tile.x).arg(tile.y));
        host.tap(tile.x, (int)(tile.y - EGG_TILE_UP * shot.cols));
        bool again = false;
        for (int k = 0; k < EGG_LOOKS; k++){
            look();
            host.save_picture("g_eggs_after.png", shot);
            if (storage_full_egg(host, lines, shot.rows, why)){
                return "nothing";
            }
            if (egg_buying(lines)){
                why = SELLS;
                return "failed";
            }
            if (incubators_title(lines).has_value()){
                break;                                      //  (it did not take the egg: the next one)
            }
            if (egg_unhatched(lines)){
                //  The row has closed and the egg has no incubator: INCUBATE once more, for the one that was chosen.
                const std::optional<Start::Found> green = green_under(shot, lines, "INCUBATOR");
                if (again || !green.has_value()){
                    break;
                }
                again = true;
                button = *green;
                incubate();
            }
            if (!incubators_title(lines).has_value() && !egg_unhatched(lines) && !egg_labels(lines, shot.rows).empty()){
                why = QString("the egg of %1 km is in the incubator %2").arg(km).arg(tile.name);
                return "incubated";
            }
        }
    }
    if (result == "failed"){
        why = QString("the incubators did not take the egg (%1, debug/g_eggs_after.png)").arg(Nav::reads(lines, 60));
    }
    if (incubators_title(lines).has_value()){
        tap_fraction(host, CLOSE_X, CLOSE_Y);
        host.sleep(1.5);
    }
    return result;
}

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
            std::set<std::tuple<double, int, int>> tried;
            why = QString("every egg that was tapped (%1) is in an incubator already").arg(EGG_TRIES);
            result = "nothing";
            for (int attempt = 0; attempt < EGG_TRIES; attempt++){
                std::vector<std::tuple<double, int, int>> eggs;     //  (km, y, x)
                bool incubated = false;
                const auto look = [&](double scale){
                    for (const EggLabel& egg : egg_labels(host.ocr_lines(shot, 100, std::nullopt, scale), h)){
                        const std::tuple<double, int, int> place(egg.km, egg.x / 40, egg.y / 40);
                        if (egg.walked != "0" || tried.count(place)){
                            continue;
                        }
                        //  (24 Dec 2026, 11:45 and 12:15: the egg that had gone into the infinite incubator at 11:16 still stood at 0 km, was tapped first
                        //  and cost 22 s; a phone that lies still pays that every half hour, for each egg in an incubator)
                        if (egg_incubated(shot, egg)){
                            host.log(QString("eggs: the egg of %1 km at (%2, %3) is in an incubator already - leaving it alone").arg(egg.km).arg(egg.x).arg(egg.y));
                            tried.insert(place);
                            incubated = true;
                            continue;
                        }
                        eggs.emplace_back(egg.km, egg.y, egg.x);
                    }
                };
                look(0.6);
                if (eggs.empty() && incubated){
                    look(1.0);                      //  (24 Dec 2026, 17:09: '0/7' of the free egg next to two in an incubator was read at this size only)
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
                Nav::Lines lines = host.ocr_lines(shot, 100, std::nullopt, 0.6);
                if (!egg_unhatched(lines)){
                    host.log(QString("eggs: that egg is in an incubator already (%1)").arg(Nav::reads(lines, 60)));
                    host.back();
                    shot = Flow::settled(host, 2.0);
                    continue;
                }
                if (!incubators_title(lines).has_value()){
                    if (const std::optional<Start::Found> button = green_under(shot, lines, "INCUBATOR")){
                        result = fill_incubator(host, shot, *button, km, why);
                        if (result != "incubated"){
                            state.t = host.wall() + EGG_NONE - EGG_EVERY;
                        }
                        break;
                    }
                }
                const std::vector<Incubator> tiles = egg_incubators(lines);
                if (tiles.empty()){
                    result = "nothing";
                    why = "no free incubator that costs no PokéCoins";
                    state.t = host.wall() + EGG_NONE - EGG_EVERY;
                    break;
                }
                bool full = false;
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
                    full = storage_full_egg(host, lines, h, why);
                    if (full || egg_buying(lines)){
                        break;
                    }
                    if (!egg_unhatched(lines)){
                        result = "incubated";
                        why = QString("the egg of %1 km is in the incubator %2").arg(km).arg(tile.name);
                        break;
                    }
                }
                if (full){
                    result = "nothing";
                    state.t = host.wall() + EGG_NONE - EGG_EVERY;
                }else if (result != "incubated"){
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

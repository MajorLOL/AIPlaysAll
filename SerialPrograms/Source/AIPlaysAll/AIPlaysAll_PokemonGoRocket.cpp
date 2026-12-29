/*  AIPlaysAll Pokemon GO Rocket (Team GO Rocket at a PokéStop in the Pokémon GO bot: the way to the fight and back to the map)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See AIPlaysAll_PokemonGoRocket.h.  What the Python code does is followed line by line, down to the order of the taps, the waits and the log lines.
 *
 */

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>
#include <opencv2/imgproc.hpp>
#include <QRegularExpression>
#include "AIPlaysAll_PokemonGoCatch.h"
#include "AIPlaysAll_PokemonGoQuests.h"
#include "AIPlaysAll_PokemonGoRocket.h"
#include "AIPlaysAll_PokemonGoRocketParty.h"
#include "AIPlaysAll_PokemonGoVision.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Rocket{

namespace{

//  A word of the text reader (in capitals) and where it stands.
struct Spot{
    QString word;
    int x;
    int y;
};

//  _rocket_words(): all the words of all the lines, in capitals.
std::vector<Spot> words_of(const Nav::Lines& lines){
    std::vector<Spot> out;
    for (const Nav::Line& line : lines){
        for (const Nav::Word& word : line.words){
            out.push_back(Spot{word.text.toUpper(), word.x, word.y});
        }
    }
    return out;
}

//  next(((x, y) for wd, x, y in ws if wd == word), None)
std::optional<Spot> find_word(const std::vector<Spot>& words, const QString& word){
    for (const Spot& spot : words){
        if (spot.word == word){
            return spot;
        }
    }
    return std::nullopt;
}

//  A place on the screen, for the log: in pixels of the canvas, as the taps are.
QString place_text(double x, double y){
    return QString("(%1, %2)").arg((int)x).arg((int)y);
}

//  The word BATTLE in the lower quarter of the screen (the first one): the button of the screen before the fight.
std::optional<Spot> find_battle(const std::vector<Spot>& words, int h){
    for (const Spot& spot : words){
        if (spot.word == "BATTLE" && spot.y > BATTLE_FROM * h){
            return spot;
        }
    }
    return std::nullopt;
}

//  The green button in the lower quarter of the screen that stands over `x` (a fraction of the width), nothing when there is none.  By its place and not
//  the first green one that is found: another part of the page can be green too.
std::optional<Vision::Button> green_button(const cv::Mat& shot, double x){
    for (const Vision::Button& button : Vision::wide_buttons(shot, BATTLE_FROM)){
        if (button.color == "green" && button.x0 < x && x < button.x1){
            return button;
        }
    }
    return std::nullopt;
}

//  The button of the screen before the fight, seen in the picture instead of read.  On a wide screen (a phone that is unfolded) the round X stands over
//  the middle of its label: 'B', the X and 'E', which no text reader makes BATTLE of.  The name plate above it says Team GO Rocket, and that is read.
//  (Not in the Python code: there, and here until 22 December 2026, such a screen was not known and every fight on that phone was given up.)
std::optional<double> see_battle(const cv::Mat& shot, const std::vector<Spot>& words){
    if (!find_word(words, "ROCKET").has_value()){
        return std::nullopt;
    }
    const std::optional<Vision::Button> button = green_button(shot, BATTLE_X);
    return button.has_value() ? std::optional<double>((button->y0 + button->y1) / 2) : std::nullopt;
}

//  The text of all the lines, in capitals.
QString text_of(const Nav::Lines& lines){
    QStringList texts;
    for (const Nav::Line& line : lines){
        texts << line.text;
    }
    return texts.join(' ').toUpper();
}

//  How much of a piece of the picture (x0, y0, x1, y1 in fractions of it) has the colour that `wanted` takes (hue, saturation and brightness of OpenCV).
template <typename Wanted>
double share_of(const cv::Mat& shot, const std::array<double, 4>& piece, const Wanted& wanted){
    const cv::Point from((int)(piece[0] * shot.cols), (int)(piece[1] * shot.rows));
    const cv::Point to((int)(piece[2] * shot.cols), (int)(piece[3] * shot.rows));
    const cv::Rect part = cv::Rect(from, to) & cv::Rect(0, 0, shot.cols, shot.rows);
    if (part.empty()){
        return 0;
    }
    cv::Mat hsv;
    cv::cvtColor(shot(part), hsv, cv::COLOR_BGR2HSV);
    int count = 0;
    for (int y = 0; y < hsv.rows; y++){
        const cv::Vec3b* row = hsv.ptr<cv::Vec3b>(y);
        for (int x = 0; x < hsv.cols; x++){
            count += wanted(row[x][0], row[x][1], row[x][2]) ? 1 : 0;
        }
    }
    return (double)count / part.area();
}

//  _canvas(img, x, y): a place on the picture as a place on the canvas.
void tap_canvas(Host& host, const cv::Mat& img, double x, double y){
    host.tap((int)(x * CANVAS_W / img.cols), (int)(y * CANVAS_H / img.rows));
}

//  _frac_xy(): a place as fractions of the screen -> pixels of the canvas.
void tap_fraction(Host& host, double fx, double fy){
    host.tap((int)(fx * CANVAS_W), (int)(fy * CANVAS_H));
}

void tap_button(Host& host, const Vision::Button& button){
    const Vision::Spot at = Vision::button_spot(button);
    tap_fraction(host, at.x, at.y);
}

//  re.fullmatch(r"(CP)?\d{3,4}", word): \d of Python is every digit of every script.
bool is_cp_number(const QString& word){
    static const QRegularExpression pattern(QRegularExpression::anchoredPattern("(CP)?\\d{3,4}"), QRegularExpression::UseUnicodePropertiesOption);
    return pattern.match(word).hasMatch();
}

//  The Pokémon storage, or the page of one of its Pokémon, by their words: no place for a tap that does not know what it hits (POWER UP, EVOLVE and
//  TRANSFER are there).  The storage has the tab EGGS at the top, which the list for the party has not; a page has two of the signs of a Pokémon.
bool is_storage(const Nav::Lines& lines, const QString& text, int h){
    static const std::array<QRegularExpression, 4> signs = {
        QRegularExpression("[0-9] ?HP\\b"), QRegularExpression("[0-9] ?KG\\b"), QRegularExpression("STARDUST.*CANDY"), QRegularExpression("POWER UP"),
    };
    if (std::count_if(signs.begin(), signs.end(), [&](const QRegularExpression& sign){ return text.contains(sign); }) >= 2){
        return true;
    }
    bool eggs = false;
    bool other = false;
    for (const Nav::Line& line : lines){
        for (const Nav::Word& word : line.words){
            const QString name = word.text.toUpper();
            if (word.y < TABS_ABOVE * h){
                eggs = eggs || Nav::like(name, "EGGS", 0.8);
                other = other || Nav::like(name, "TAGS", 0.8) || Nav::like(name, "POKEMON", 0.8);
            }
        }
    }
    return eggs && other;
}

//  A button under the place of the blind tap.
bool button_at_blind_tap(const cv::Mat& shot){
    const std::vector<Vision::Button> buttons = Vision::wide_buttons(shot, BLIND_FROM);
    return std::any_of(buttons.begin(), buttons.end(), [](const Vision::Button& button){
        return button.x0 < BLIND_X && BLIND_X < button.x1 && button.y0 < BLIND_Y && BLIND_Y < button.y1;
    });
}

//  The question 'Use your Rocket Radar?' is on the screen.
bool asks_radar(const QString& text){
    return text.contains("ROCKET RADAR");
}

//  White all over: a piece of the card that such a question is written on.
bool is_card(const cv::Mat& shot, double x, double y){
    const int half = shot.cols / 200;
    const cv::Rect part = cv::Rect((int)(x * shot.cols) - half, (int)(y * shot.rows) - half, 2 * half + 1, 2 * half + 1) & cv::Rect(0, 0, shot.cols, shot.rows);
    if (part.empty()){
        return false;
    }
    const cv::Scalar mean = cv::mean(shot(part));
    return std::min({mean[0], mean[1], mean[2]}) >= CARD_WHITE;
}

//  YES of that question, seen in the picture: the reader does not see its white letters on green (a real phone, 28 December 2026).  The upper one of the
//  green buttons over the middle that have the white card around them: what is behind the card is green too.  (NO is a word without a button.)  Its left
//  edge is that of the mirror: five pictures of such windows from that phone have (162, 218, 148) at the left end, which is no green for wide_buttons()
//  (hue 54), and the button began 0.06 of the width too late there.
std::optional<Vision::Button> radar_yes(const cv::Mat& shot){
    std::optional<Vision::Button> out;
    for (const Vision::Button& button : Vision::wide_buttons(shot, RADAR_FROM)){
        const double y = (button.y0 + button.y1) / 2;
        const double left = std::min(button.x0, 2 * USE_X - button.x1);
        if (button.color == "green" && button.x0 < USE_X && USE_X < button.x1 && is_card(shot, left - CARD_BESIDE, y)
            && is_card(shot, button.x1 + CARD_BESIDE, y) && is_card(shot, USE_X, button.y1 + CARD_BESIDE)){
            out = button;                                   //  (the list goes from below to above)
        }
    }
    return out;
}

//  The name plate of a leader, read on its own: the line over TEAM GO ROCKET LEADER, its white letters black on white.  In the reading of the whole screen the
//  name is lost where it stands over the white clothes of the one that says it: LEADER FA for Leader Sierra (a real phone, 27 December 2026).
QString read_plate(Host& host, const cv::Mat& shot, const std::vector<Spot>& words){
    const auto under = std::find_if(words.begin(), words.end(), [&](const Spot& spot){ return spot.word == "ROCKET" && spot.y > PLATE_FROM * shot.rows; });
    if (under == words.end()){
        return QString();
    }
    const cv::Rect part = cv::Rect((int)(PLATE_X[0] * shot.cols), under->y - (int)(PLATE_ABOVE[0] * shot.rows), (int)((PLATE_X[1] - PLATE_X[0]) * shot.cols),
        (int)((PLATE_ABOVE[0] - PLATE_ABOVE[1]) * shot.rows)) & cv::Rect(0, 0, shot.cols, shot.rows);
    if (part.empty()){
        return QString();
    }
    cv::Mat letters;
    cv::threshold(Quests::darkest(shot(part)), letters, PLATE_WHITE, 255, cv::THRESH_BINARY_INV);
    return host.ocr_line(letters);
}

//  Off the team page and its list, when the party is not taken: CANCEL closes the list, the round button with the door at the top left closes the team
//  page.  BACK does nothing on the team page: on 24 December 2026 the game had to be started again after every walk that stopped there.
void leave_party(Host& host){
    for (int i = 0; i < LEAVE_LOOKS; i++){
        const cv::Mat shot = host.screenshot();
        if (host.on_map(shot)){
            return;
        }
        const Nav::Lines lines = host.ocr_lines(shot, 100, 2150, 0.6);
        if (is_team_page(text_of(lines))){
            tap_fraction(host, DOOR_X, DOOR_Y);
        }else if (const std::optional<Spot> cancel = find_word(words_of(lines), "CANCEL")){
            tap_canvas(host, shot, cancel->x, cancel->y);
        }else if (find_word(words_of(lines), "SEARCH").has_value()){
            host.back();                                    //  (the list, and its CANCEL is not read)
        }else{
            return;                                         //  (another screen: the step goes back from it)
        }
        host.sleep(LOOK_EVERY);
    }
}

//  Closes that question without the battle: with NO, else with BACK.  (YES can be taken late: then it is the team page or its list that is left.)
void close_radar(Host& host){
    bool answered = false;
    for (int i = 0; i < LEAVE_LOOKS; i++){
        const cv::Mat shot = host.screenshot();
        if (host.on_map(shot)){
            return;
        }
        const Nav::Lines lines = host.ocr_lines(shot, 100, 2150, 0.6);
        if (!asks_radar(text_of(lines))){
            leave_party(host);
            return;
        }
        const std::optional<Spot> no = find_word(words_of(lines), "NO");
        const std::optional<Vision::Button> yes = radar_yes(shot);
        if (!answered && (no.has_value() || yes.has_value())){
            //  (NO is not read either on that phone, but it stands so far under YES)
            const double x = no.has_value() ? no->x : USE_X * shot.cols;
            const double y = no.has_value() ? no->y : (yes->y1 + RADAR_NO_BELOW) * shot.rows;
            host.log("rocket: closing the question with NO " + place_text(x * CANVAS_W / shot.cols, y * CANVAS_H / shot.rows));
            tap_canvas(host, shot, x, y);
        }else{
            host.log("rocket: closing the question with BACK");
            host.back();
        }
        answered = !answered;                               //  (what did not help is not done twice in a row)
        host.sleep(LOOK_EVERY);
    }
}

}


//  (CHOOSE YOUR PARTY stands over every party, RECOMMENDED only on the one that the game made.)
bool is_team_page(const QString& text){
    return text.contains("USE THIS PARTY") || text.contains("RECOMMENDED") || text.contains("CHOOSE YOUR PARTY");
}

bool lost_page(const cv::Mat& shot){
    if (shot.empty()){
        return false;
    }
    const auto green = [](int hue, int saturation, int brightness){ return 50 <= hue && hue <= 95 && saturation >= 60 && brightness >= 150; };
    const auto white = [](int, int saturation, int brightness){ return saturation < 60 && brightness >= 170; };
    const auto dark = [](int, int, int brightness){ return brightness < 110; };
    //  (measured from its left to its right end: hue 59 to 83, saturation 82 to 201, brightness 218 to 203; its letters and round ends take a tenth)
    if (share_of(shot, REMATCH_BOX, green) < 0.7){
        return false;
    }
    const double letters = share_of(shot, LOST_DONE_BOX, white);
    const double y0 = LOST_DONE_BOX[1];
    const double y1 = LOST_DONE_BOX[3];
    return 0.1 <= letters && letters <= 0.8 && share_of(shot, {0.30, 0.765, 0.70, 0.810}, dark) >= 0.85        //  between the two ...
        && share_of(shot, {0.30, y0, 0.42, y1}, dark) >= 0.85 && share_of(shot, {0.58, y0, 0.70, y1}, dark) >= 0.85;        //  ... and beside DONE
}

std::optional<LostDone> lost_done(const cv::Mat& shot, const Nav::Lines& lines){
    const QString text = text_of(lines);
    if (shot.empty() || text.contains("CANCEL") || text.contains("SUMMARY")){
        return std::nullopt;
    }
    //  (alone: what the one in front of you says after the fight can have that word in it)
    static const QRegularExpression no_letter("[^A-Z]");
    for (const Nav::Line& line : lines){
        if (line.text.toUpper().remove(no_letter) != "DONE"){
            continue;
        }
        for (const Nav::Word& word : line.words){
            if (word.text.toUpper().contains("DONE")){
                return LostDone{(int)((double)word.x * CANVAS_W / shot.cols), (int)((double)word.y * CANVAS_H / shot.rows), true};
            }
        }
    }
    //  (another word at its place is another page.  What comes after a won fight nobody has seen yet: a second button there can be one that leaves the
    //  Shadow Pokémon, and it is not to be tapped.  A misread DONE stays DONE.)
    const auto another = [&](const Nav::Word& word){
        const QString name = Nav::plain(word.text.toUpper());
        return std::abs((double)word.x / shot.cols - LOST_DONE_X) < LOST_DONE_NEAR_X && std::abs((double)word.y / shot.rows - LOST_DONE_Y) < LOST_DONE_NEAR_Y
            && name.size() > 2 && !Nav::like(name, "DONE", 0.6);
    };
    for (const Nav::Line& line : lines){
        if (std::any_of(line.words.begin(), line.words.end(), another)){
            return std::nullopt;
        }
    }
    if (lost_page(shot)){
        return LostDone{(int)(LOST_DONE_X * CANVAS_W), (int)(LOST_DONE_Y * CANVAS_H), false};
    }
    return std::nullopt;
}


QString rocket_battle(Host& host){
    bool picked = false;
    bool fought = false;
    bool lost = false;                                      //  the page after a lost fight was seen ...
    int lost_looks = 0;                                     //  ... so many looks at it, its DONE not read ...
    int done_taps = 0;                                      //  ... and so many taps on that DONE
    int unknown = 0;
    int used = 0;                                           //  taps on the green USE THIS PARTY
    int party_looks = 0;                                    //  looks at the team page and its list, when their buttons are seen
    bool for_slot = false;                                  //  the list was opened for a slot that seemed to have no Pokémon
    bool tried = false;                                     //  the party was tried as it is: a slot that still seems empty is empty
    int storage_looks = 0;                                  //  looks at the Pokémon storage or the page of a Pokémon
    int button_looks = 0;                                   //  looks at a button that nothing was read of
    bool party = false;                                     //  the team page or its list was seen
    const bool picks = host.picks_party();                  //  the best three against this one are put in the party ...
    bool chosen = false;                                    //  ... and that was done
    QString who;                                            //  who it is, as far as it was said
    int radar_looks = 0;                                    //  looks at 'Use your Rocket Radar?' ...
    size_t radar_blind = 0;                                 //  ... and those at which its YES was neither read nor seen
    const bool revives = host.revives_party();              //  the party is remembered: after a lost fight it gets Revives
    const auto lost_it = [&]{
        if (!lost){
            host.party_lost();
        }
        lost = true;
    };
    //  The party on the screen goes into the fight.
    const auto goes_in = [&](const Nav::Lines& page, const cv::Mat& shot){
        if (revives){
            const std::array<Nav::PartyCp, 3> three = party_read(host, page, shot);
            host.party_fights({three[0].cp, three[1].cp, three[2].cp});
        }
    };
    //  The battle does not work out: off the team page first, where BACK does nothing.  (The step does not come back here before it saw the map.)
    const auto give_up = [&](const QString& why){
        host.log("rocket: " + why);
        if (party){
            leave_party(host);
        }
        return QString("failed");
    };
    for (int step = 0; step < STEPS; step++){
        if (host.stop()){
            return "failed";
        }
        const cv::Mat shot = host.screenshot();
        const int h = shot.rows;
        const int w = shot.cols;
        if (host.on_map(shot)){
            if (lost){
                host.log("rocket: the fight was lost - back on the map");
                return "failed";
            }
            host.log("rocket: back on the map");
            return "map";
        }
        cv::Mat small;                                      //  (the picture that the fight reader looks at: 704 wide)
        cv::resize(shot, small, cv::Size(SMALL_W, (int)std::nearbyint(h * (double)SMALL_W / w)), 0.0, 0.0, cv::INTER_AREA);
        const QString state = host.screen_state(small);
        if (state == "fight" || state == "prompt"){
            host.rocket_fight();
            fought = true;
            continue;
        }
        const Nav::Lines lines = host.ocr_lines(shot, 100, 2150, 0.6);
        const QString text = text_of(lines);
        const std::vector<Spot> ws = words_of(lines);
        const std::pair<QString, double> klass = host.screen_class(shot);
        if (klass.first == "encounterScreen" && klass.second >= Catch::TH_CLASS && fought){
            host.log("rocket: the Shadow Pokémon to catch - the normal bot catches it");
            return "catch";
        }
        host.save_picture(QString("g_rocket_s%1.png").arg(step % 20), shot);
        //  The team page and its list.  Their buttons are looked for in the picture too: the reader does not see white letters on green (USE THIS PARTY and
        //  DONE of a real phone, 24 December 2026), and SEARCH and CANCEL are enough to know the list.
        const bool team = is_team_page(text);
        const bool picker = !team && Nav::party_screen(lines, h) == "picker";
        const bool list = picker || (!team && text.contains("CANCEL") && text.contains("DONE"));
        party = party || team || list;
        //  'Your Pokémon storage is full.': the game refuses the fight.  On 25 December 2026 (03:01 to 03:24) the blind tap below hit its MANAGE POKÉMON
        //  nine times, the next one opened a Pokémon, and 24 taps went to the page of that Pokémon.
        if (Nav::storage_full_popup(lines)){
            host.log("rocket: 'Your Pokémon storage is full.' - no battle; closing it with its X (never MANAGE POKÉMON or GO TO UPGRADES)");
            tap_fraction(host, Quests::BAG_FULL_X, Quests::BAG_FULL_Y);
            host.sleep(2.0);
            return "full";
        }
        //  (The classifier alone counts before the fight only, and on a screen that is not known: what it makes of the rewards nobody has seen yet, and
        //  those are tapped on.)
        const bool summary = klass.first == "summaryScreen" && klass.second >= Catch::TH_CLASS && !fought && !team && !list
            && !asks_radar(text) && !text.contains("SUMMARY") && !find_battle(ws, h).has_value() && !see_battle(shot, ws).has_value();
        const bool storage = !team && !list && is_storage(lines, text, h);
        //  After the team page it is the list for the party, which still slides in: to the classifier that is a page with Pokémon too (0.59 to 0.69), and its
        //  CANCEL is not read yet.  It is looked at again: a blind tap would put another Pokémon in the party, and BACK would give the battle up.
        const bool opening = party && !storage && (summary || (!fought && !team && !list && find_word(ws, "SEARCH").has_value()));
        if (storage || (summary && !party)){
            if (++storage_looks > STORAGE_LOOKS){
                return give_up("the Pokémon storage does not close - stopping");
            }
            host.log("rocket: this is the Pokémon storage or the page of a Pokémon - going back, nothing is tapped here");
            host.back();
            host.sleep(LOOK_EVERY);
            continue;
        }
        if (storage_looks > 0){                             //  (the same way would end there again)
            return give_up("the way to the fight went to the Pokémon storage - leaving");
        }
        const std::optional<Vision::Button> green = team ? green_button(shot, USE_X) : list ? green_button(shot, DONE_X) : std::nullopt;
        if (team && fought){                                //  (after a lost fight: a second one would go the same way)
            lost_it();
            return give_up("a party is asked for again after the fight - no second fight, leaving");
        }
        //  The page after a lost fight.  28 December 2026, 18:20:39 to 18:23:13: it was not known, so 25 blind taps went to an empty place of it, the step
        //  tapped its green REMATCH, three fainted Pokémon stood there, and the game was started again.
        if (const std::optional<LostDone> done = fought && !team && !list ? lost_done(shot, lines) : std::nullopt){
            if (!done->read && lost_looks < LOST_LOOKS){    //  (it can be read a look later)
                lost_looks++;
            }else if (done_taps >= DONE_TRIES){
                host.log("rocket: the fight was lost, and DONE does not close its page - stopping");
                return "failed";
            }else{
                if (!lost){
                    host.log(QString("rocket: the fight was lost - DONE%1, never REMATCH (the Pokémon have fainted)").arg(done->read ? "" : " by its place"));
                }
                lost_it();
                done_taps++;
                host.tap(done->x, done->y);
            }
            host.sleep(LOOK_EVERY);
            continue;
        }
        if ((green.has_value() || picker || opening) && ++party_looks > PARTY_LOOKS){
            return give_up(QString("the party was not taken in %1 looks - leaving").arg(PARTY_LOOKS));
        }
        if (picks && !fought && !team && !list){
            QString said = Lineups::who(lines);
            if (said.isEmpty() && who.isEmpty() && !asks_radar(text)){
                Nav::Lines with_plate = lines;
                with_plate.push_back(Nav::Line{read_plate(host, shot, ws), 0, 0, {}});
                said = Lineups::who(with_plate);
            }
            if (!said.isEmpty() && said != who){
                who = said;
                host.log("rocket: this is " + Lineups::title(who));
            }
        }
        if (picks && !chosen && team && green.has_value()){
            chosen = true;
            if (who.isEmpty()){
                host.log("rocket: it was not read who this is - the party stays as it is");
            }else{
                choose_party(host, who);
            }
            continue;                                       //  (whatever came of it: the next look sees what is on the screen)
        }
        if (asks_radar(text)){
            //  28 December 2026: 70 taps in five minutes on one empty piece of the card, twice in one run.
            if (++radar_looks > RADAR_LOOKS){
                close_radar(host);
                return give_up("'Use your Rocket Radar?' does not take YES - leaving");
            }
            const std::optional<Spot> yes = find_word(ws, "YES");
            const std::optional<Vision::Button> button = yes.has_value() ? std::nullopt : radar_yes(shot);
            if (yes.has_value()){
                host.log("rocket: 'Use your Rocket Radar?' - YES");
                tap_canvas(host, shot, yes->x, yes->y);
            }else if (button.has_value()){
                const Vision::Spot at = Vision::button_spot(*button);
                host.log("rocket: 'Use your Rocket Radar?' - YES, the green button " + place_text(at.x * CANVAS_W, at.y * CANVAS_H));
                tap_button(host, *button);
            }else{
                const double y = RADAR_PLACES[radar_blind++ % RADAR_PLACES.size()];
                host.log("rocket: 'Use your Rocket Radar?' - YES is not seen, tapping where it can be " + place_text(USE_X * CANVAS_W, y * CANVAS_H));
                tap_fraction(host, USE_X, y);
            }
        }else if (team){
            const std::optional<Spot> use = find_word(ws, "USE");
            std::vector<Spot> cps;                          //  the numbers of the Pokémon in the slots (CP2699 ...), above USE THIS PARTY
            for (const Spot& spot : ws){
                if (is_cp_number(spot.word) && (!use.has_value() || spot.y < use->y)){
                    cps.push_back(spot);
                }
            }
            std::vector<int> filled;
            for (int i = 0; i < 3; i++){
                for (const Spot& cp : cps){
                    if (std::abs((double)cp.x / w - PARTY_X.at(i)) < PARTY_SLOT_NEAR){
                        filled.push_back(i);
                        break;
                    }
                }
            }
            std::vector<int> empty;
            for (int i = 0; i < 3; i++){
                if (std::find(filled.begin(), filled.end(), i) == filled.end()){
                    empty.push_back(i);
                }
            }
            //  A number that is not read looks like an empty slot.  With a green button the party is tried as it is first: choosing would put the first
            //  Pokémon of the list in the place of a good one.
            for_slot = !cps.empty() && !empty.empty() && filled.size() < 3 && !picked && (!green.has_value() || used >= USE_TRIES);
            if (for_slot){
                tried = tried || used >= USE_TRIES;
                int lowest = cps.front().y;
                for (const Spot& cp : cps){
                    lowest = std::max(lowest, cp.y);
                }
                const int y = lowest + (int)(PARTY_BELOW * h);
                host.log(QString("rocket: the party has %1 Pokémon - choosing a third one for slot %2").arg((int)filled.size()).arg(empty.front() + 1));
                tap_canvas(host, shot, PARTY_X.at(empty.front()) * w, y);
            }else if (green.has_value()){
                used++;
                goes_in(lines, shot);
                host.log(QString("rocket: USE THIS PARTY, the green button (%1 Pokémon read)").arg((int)filled.size()));
                tap_button(host, *green);
            }else if (use.has_value()){
                goes_in(lines, shot);
                host.log(QString("rocket: USE THIS PARTY (%1 Pokémon)").arg(filled.empty() ? QString("?") : QString::number((int)filled.size())));
                tap_canvas(host, shot, use->x, use->y);
            }else{
                tap_fraction(host, 0.50, 0.70);
            }
        }else if (list){
            const std::optional<Spot> done = find_word(ws, "DONE");
            //  (A green DONE: the party is full, unless it was tried as it is.  Neither read nor green: the button is not there yet, a look later it is.)
            if (!picked && (green.has_value() ? for_slot && tried : text.contains("DONE"))){
                host.log("rocket: the list of Pokémon - the first one");
                tap_fraction(host, LIST_FIRST_X, LIST_FIRST_Y);
                picked = true;
            }else if (green.has_value()){
                host.log(QString("rocket: DONE, the green button%1").arg(picked ? "" : " (the party stays as it is)"));
                tap_button(host, *green);
                tried = true;
            }else if (done.has_value()){
                host.log("rocket: DONE");
                tap_canvas(host, shot, done->x, done->y);
            }
        }else if (text.contains("SUMMARY")){
            host.log("rocket: the summary - tapping on");
            tap_fraction(host, 0.50, 0.85);
        }else if (!fought && find_battle(ws, h).has_value()){
            const Spot battle = *find_battle(ws, h);
            host.log("rocket: BATTLE");
            tap_canvas(host, shot, BATTLE_X * w, battle.y);
        }else if (const std::optional<double> battle_y = fought ? std::nullopt : see_battle(shot, ws)){
            host.log("rocket: BATTLE (the green button: the round X is over its label)");
            tap_canvas(host, shot, BATTLE_X * w, *battle_y * h);
        }else if (!opening){                                //  speech bubbles, the rewards, the VS screen
            unknown++;
            if (unknown > UNKNOWN_SCREENS){
                host.log("rocket: too many screens that are not known - stopping");
                return "failed";
            }
            //  (a button there whose words are not read yet: it can be MANAGE POKÉMON, a look later it is known)
            if (button_looks < BUTTON_LOOKS && button_at_blind_tap(shot)){
                button_looks++;
            }else{
                tap_fraction(host, BLIND_X, BLIND_Y);
            }
        }
        host.sleep(LOOK_EVERY);
    }
    return "failed";
}


}
}
}
}

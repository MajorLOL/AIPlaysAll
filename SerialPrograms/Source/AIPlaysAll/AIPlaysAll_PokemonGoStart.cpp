/*  AIPlaysAll Pokemon GO Start (starting the game and the battles of a run, of the Pokémon GO bot)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See the header.  The numbers, the order of what is looked at and the words of the log lines are those of gamebot.py
 *  (news_popup, safety_notice, find_pill_button, startup_screen, auto_battle, battle_app, battle_league, battle_count) and of
 *  spin_stop.py (find_green_button, restart_game); the checks hold the port to the order of what was read and done.
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <opencv2/imgproc.hpp>
#include "AIPlaysAll_PokemonGoStart.h"
#include "AIPlaysAll_PokemonGoCards.h"
#include "AIPlaysAll_PokemonGoRepairs.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Start{

const Point DISMISS_BTN = {884, 2098};
const Point NOTICE_OK_BTN = {884, 2005};
const Point WEEKLY_CLOSE_BTN = {884, 1990};
const char* const MAIN_PACKAGE = "com.nianticlabs.pokemongo";
const char* const BATTLE_LEAGUE = "Great League";
const int BATTLE_COUNT = 5;
const int HATCH_Y0 = 120;
const int HATCH_Y1 = 520;
const double HATCH_TAP_X = 0.5;
const double HATCH_TAP_Y = 0.5;

namespace{

const double START_SECONDS = 100;           //  the most time that the start of the game may take
const int LEAGUE_LETTERS = 40;
const int COUNT_MOST = 50;

//  f"{x:.Nf}" of Python.
QString fixed(double x, int digits){
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%.*f", digits, x);
    return QString::fromLatin1(buffer);
}

//  The pixels of the picture that the (BGR) picture is looked at in: rows from `y0` on, as a mask of what the colours say.
cv::Mat green_mask(const cv::Mat& img, int y0, int saturation, int v_low, int v_high){
    cv::Mat hsv;
    cv::cvtColor(img.rowRange(y0, img.rows), hsv, cv::COLOR_BGR2HSV);
    cv::Mat mask;
    cv::inRange(hsv, cv::Scalar(45, saturation + 1, v_low + 1), cv::Scalar(95, 255, v_high), mask);
    return mask / 255;
}

}


std::optional<Found> find_pill_button(const cv::Mat& img, int y_min){
    if (img.empty() || y_min < 0 || y_min >= img.rows){
        return std::nullopt;
    }
    //  (the light green background of the gift screens is brighter, V ~255, and paler than the button: only V under 248 counts)
    cv::Mat m = green_mask(img, y_min, 62, 170, 247);
    cv::morphologyEx(m, m, cv::MORPH_OPEN, cv::Mat::ones(9, 9, CV_8U));
    cv::morphologyEx(m, m, cv::MORPH_CLOSE, cv::Mat::ones(25, 25, CV_8U));
    cv::Mat labels, stats, centroids;
    const int n = cv::connectedComponentsWithStats(m, labels, stats, centroids);
    std::optional<Found> best;
    for (int i = 1; i < n; i++){
        const int x = stats.at<int>(i, cv::CC_STAT_LEFT);
        const int y = stats.at<int>(i, cv::CC_STAT_TOP);
        const int w = stats.at<int>(i, cv::CC_STAT_WIDTH);
        const int h = stats.at<int>(i, cv::CC_STAT_HEIGHT);
        const int a = stats.at<int>(i, cv::CC_STAT_AREA);
        if (450 < w && w < 1300 && 80 < h && h < 320 && w > 2.5 * h && std::abs(x + w / 2 - 884) < 300
            && (!best.has_value() || a > best->area)){
            best = Found{x + w / 2, y + h / 2 + y_min, a};
        }
    }
    return best;
}

std::optional<Found> find_green_button(const cv::Mat& img){
    if (img.empty()){
        return std::nullopt;
    }
    const int y0 = img.rows / 2;
    cv::Mat m = green_mask(img, y0, 55, 170, 255);
    cv::morphologyEx(m, m, cv::MORPH_CLOSE, cv::Mat::ones(25, 25, CV_8U));
    cv::Mat labels, stats, centroids;
    const int n = cv::connectedComponentsWithStats(m, labels, stats, centroids);
    std::optional<Found> best;
    for (int i = 1; i < n; i++){
        const int x = stats.at<int>(i, cv::CC_STAT_LEFT);
        const int y = stats.at<int>(i, cv::CC_STAT_TOP);
        const int w = stats.at<int>(i, cv::CC_STAT_WIDTH);
        const int h = stats.at<int>(i, cv::CC_STAT_HEIGHT);
        const int a = stats.at<int>(i, cv::CC_STAT_AREA);
        const int cx = x + w / 2;
        //  only wide buttons in the middle (OK / CLAIM REWARD), never POWER UP / EVOLVE
        if (a > 20000 && w > 700 && w > 2.2 * h && h > 60 && std::abs(cx - 884) < 200 && (!best.has_value() || a > best->area)){
            best = Found{x + w / 2, y + h / 2 + y0, a};
        }
    }
    return best;
}


//  gamebot.ocr_text(): the words of a strip of the screen in capitals, white space as one space.  (The reader of the host gives ""
//  where the text reader is not there or does not answer in time; gamebot.py lets the second end that look with an error, which the
//  start-up check logs - the port goes on with the next look without that log line and the two seconds that follow it.)
QString ocr_text(Loop::Host& host, const cv::Mat& img, int y0, int y1){
    const int to = std::min(y1, img.rows);
    if (img.empty() || y0 < 0 || y0 >= to){
        return QString();
    }
    return host.ocr_line(img.rowRange(y0, to), 2).toUpper();
}

bool news_popup(Loop::Host& host, const cv::Mat& img){
    return ocr_text(host, img, 2000, 2208).contains("DISMISS");
}

bool safety_notice(Loop::Host& host, const cv::Mat& img){
    if (Cards::warning_sign(img).has_value()){  //  (since December 2026 it is a picture, without words)
        return true;
    }
    const QString t = ocr_text(host, img, 1100, 1800);
    for (const char* word : {"SURROUNDINGS", "TRESPASS", "WHILE DRIVING", "DANGEROUS AREAS"}){
        if (t.contains(QLatin1String(word))){
            return true;
        }
    }
    return false;
}


bool weekly_challenge(Loop::Host& host, const cv::Mat& img){
    const QString t = ocr_text(host, img, 1150, 1750);
    return t.contains("WEEKLY CHALLENGE") || t.contains("FIND ME A GROUP");
}


bool hatching_at_start(Loop::Host& host, const cv::Mat& img){
    QString letters;
    for (const QChar c : ocr_text(host, img, HATCH_Y0, HATCH_Y1)){
        if (c.isLetter()){
            letters += c;
        }
    }
    return letters == "OH";
}


QString weekly_done(Loop::Host& host, const cv::Mat& img){
    const QString t = ocr_text(host, img, WEEKLY_DONE_Y, 2150).remove(QRegularExpression("\\s"));
    if (t.contains("CLAIMREWARD")){
        return "claim";
    }
    if (t.contains("CONTINUE")){
        return "continue";
    }
    return QString();
}


Look startup_screen(Flow::Host& host, const cv::Mat& img, bool* egg){
    if (const std::optional<Vision::Spot> ok = Cards::warning_sign(img)){
        host.log("startup safety notice (the yellow warning sign) - tapping OK");
        host.tap((int)(ok->x * Loop::REF_W), (int)(ok->y * Loop::REF_H));
        return Look::Handled;
    }
    if (news_popup(host, img)){
        host.log("news popup at start-up - tapping DISMISS");
        host.tap(DISMISS_BTN.x, DISMISS_BTN.y);
        return Look::Handled;
    }
    if (safety_notice(host, img)){
        std::optional<Found> button = find_pill_button(img);
        if (!button.has_value()){
            button = find_green_button(img);
        }
        host.log("startup safety notice - tapping OK");
        if (button.has_value()){
            host.tap(button->x, button->y);
        }else{
            host.tap(NOTICE_OK_BTN.x, NOTICE_OK_BTN.y);
        }
        return Look::Handled;
    }
    if (host.on_map(img)){
        return Look::Map;
    }
    if (weekly_challenge(host, img)){
        host.log("Weekly Challenge screen at start-up - closing it");
        host.tap(WEEKLY_CLOSE_BTN.x, WEEKLY_CLOSE_BTN.y);
        return Look::Handled;
    }
    const QString done = weekly_done(host, img);
    if (done == "claim"){
        host.log("Weekly Challenge finished at start-up - tapping CLAIM REWARDS");
        host.tap(WEEKLY_CLOSE_BTN.x, WEEKLY_CLOSE_BTN.y);
        return Look::Handled;
    }
    if (done == "continue"){
        host.log("CONTINUE at start-up (after the Weekly Challenge: add the trainers as friends) - tapping it, no friend requests");
        host.tap(WEEKLY_CLOSE_BTN.x, WEEKLY_CLOSE_BTN.y);
        return Look::Handled;
    }
    if (hatching_at_start(host, img)){
        host.log("an egg hatches at start-up ('Oh?') - tapping the middle of the screen");
        host.tap((int)(HATCH_TAP_X * Loop::REF_W), (int)(HATCH_TAP_Y * Loop::REF_H));
        if (egg != nullptr){
            *egg = true;
        }
        return Look::Handled;
    }
    return Look::Nothing;
}


namespace{

//  A card with a button, or with a round X, that startup_screen() does not know: the reward of a finished Weekly Challenge is claimed, every other
//  card is tapped away.  Without this the start waited its whole 100 seconds in front of it.
bool close_unknown_card(Flow::Host& host, const cv::Mat& img){
    for (const Vision::Button& button : Vision::wide_buttons(img)){
        if (button.color != "green"){
            continue;
        }
        if (host.button_label(img, button).remove(QRegularExpression("[^A-Z]")).contains("CLAIMREWARD")){
            const Vision::Spot at = Vision::button_spot(button);
            host.log("Weekly Challenge finished at start-up - tapping CLAIM REWARDS");
            host.tap((int)(at.x * Loop::REF_W), (int)(at.y * Loop::REF_H));
            return true;
        }
        break;                          //  (only the lowest one)
    }
    const Nav::Lines lines = host.ocr_lines(img, 100, std::nullopt, 0.6);
    const auto word = [&](const char* text) -> const Nav::Word*{
        for (const Nav::Line& line : lines){
            for (const Nav::Word& one : line.words){
                if (Nav::like(one.text, text, 0.8)){
                    return &one;
                }
            }
        }
        return nullptr;
    };
    const Nav::Word* cancel = word("CANCEL");
    if (cancel != nullptr && word("EXIT") != nullptr){
        host.log("'Do you want to exit Pokémon GO?' at start-up - tapping CANCEL");     //  (a BACK that came when the map was there already)
        host.tap(cancel->x, cancel->y);
        return true;
    }
    //  'A mysterious Pokémon has appeared!' (START ENCOUNTER, LATER), after CONTINUE of a finished Weekly Challenge: the start waited its whole 100 seconds in
    //  front of it (27 December 2026, 01:31).  LATER, also with room in the storage: whoever starts the game goes on from the map (the bag, the battle
    //  parties, the battles), and nobody would catch that Pokémon.
    const Nav::Word* later = word("LATER");
    if (later != nullptr && word("APPEARED") != nullptr){
        host.log("the Pokémon of a reward at start-up - tapping LATER");
        host.tap(later->x, later->y);
        return true;
    }
    return Cards::close_card(host, img, lines, true);
}

//  'You and ... are now Forever Friends! 3 new bonuses unlocked!': no button and no X.
bool friends_card(const Nav::Lines& lines){
    const auto has = [&](const char* word){
        for (const Nav::Line& line : lines){
            if (line.text.contains(QLatin1String(word))){
                return true;
            }
        }
        return false;
    };
    return has("NOW") && has("FRIENDS") && (has("BONUS") || has("UNLOCKED"));
}

//  The page of a Pokémon that came out of an egg: many words, and one that only such a page has (its weight is read best: "232,5KG").  While the egg
//  hatches the reader can make words of the sparks: BACK is not for that.
bool new_pokemon_page(const Nav::Lines& lines){
    static const QRegularExpression sign("\\b([0-9]+ ?KG|CP ?[0-9]+|[0-9]+ ?HP|STARDUST|POWER UP)\\b");
    return Nav::hatched_page(lines) && std::any_of(lines.begin(), lines.end(), [](const Nav::Line& line){ return line.text.contains(sign); });
}

//  A page that only BACK closes: the page of the Pokémon that just hatched (an egg was tapped through; `backs`: BACK is used so often more for it;
//  `long_there`: the hatching is over by now, so any page with words is it) and the card of a new friendship level.  The start waited its whole
//  100 seconds in front of them (13 and 23 December).
bool close_page(Flow::Host& host, const cv::Mat& img, int& backs, bool long_there){
    const Nav::Lines lines = host.ocr_lines(img, 100, std::nullopt, 0.6);
    if (friends_card(lines)){
        host.log("a new friendship level at start-up - closing the card with BACK");
    }else if (backs > 0 && (long_there ? Nav::hatched_page(lines) : new_pokemon_page(lines))){
        host.log("the page of the hatched Pokémon at start-up - closing it with BACK");
        host.back();
        backs--;                        //  (a BACK that did not come through does not count)
        return true;
    }else{
        return false;
    }
    host.back();
    return true;
}

const int NOTHING_LOOKS = 8;            //  looks in a row (about 1.5 s each) at a screen that says nothing before all of its text is read ...
const int NOTHING_AGAIN = 4;            //  ... and then every so many
const int HATCHED_LOOKS = 2;            //  the same after an egg that was tapped through
const int HATCHED_LONG = 10;            //  ... and by then (some 15 seconds) the hatching is over
const int HATCHED_BACKS = 3;            //  BACK this often at most for the page of one hatched Pokémon

}


void restart_game(Host& host){
    host.log("restarting Pokémon GO");
    const double t_begin = host.wall();
    host.stop_game();
    const double t_stopped = host.wall() - t_begin;
    host.sleep(1);
    //  The command that starts the game can take half a minute to end while the game is starting (it waits for the app), so it is not
    //  waited for: the screenshots start straight away.
    host.start_game();
    host.sleep(2);                      //  (nothing useful to see in the first moments)
    const double t0 = host.wall();
    int on_map_frames = 0;
    int looks_at_it = 0;                //  looks in a row at a screen that is not known
    int unknown = 0;                    //  ... that has something to tap on it
    int nothing = 0;                    //  ... and at one without anything to tap
    int hatched = 0;                    //  an egg was tapped through: BACK so often at most for the page of the new Pokémon that comes after it
    cv::Mat last;
    std::optional<double> first_shot;
    bool up = false;
    while (host.wall() - t0 < START_SECONDS){
        Look result = Look::Nothing;
        try{
            const cv::Mat img = host.screenshot();
            last = img;
            if (!first_shot.has_value()){
                first_shot = host.wall() - t_begin;
            }
            bool egg = false;
            result = startup_screen(host, img, &egg);
            hatched = egg ? HATCHED_BACKS : hatched;
            looks_at_it = result == Look::Nothing ? looks_at_it + 1 : 0;
            if (looks_at_it >= 2 && host.repaired(img, Repair::AT_START)){
                looks_at_it = 0;
                result = Look::Handled;
            }
            unknown = result == Look::Nothing && Cards::something_to_tap(img) ? unknown + 1 : 0;
            if (unknown >= 2 && close_unknown_card(host, img)){
                unknown = 0;
                result = Look::Handled;
            }
            nothing = result == Look::Nothing && unknown == 0 ? nothing + 1 : 0;
            const int looks = hatched > 0 ? HATCHED_LOOKS : NOTHING_LOOKS;
            if (nothing >= looks && (nothing - looks) % NOTHING_AGAIN == 0 && close_page(host, img, hatched, nothing >= HATCHED_LONG)){
                nothing = 0;
                result = Look::Handled;
            }
        }catch (const Flow::Interrupted&){
            throw;
        }catch (const std::exception& e){
            host.log(QString("start-up check failed: %1").arg(QString::fromUtf8(e.what())));
            host.sleep(2);
            continue;
        }
        if (result == Look::Map){
            on_map_frames++;            //  twice in a row: a card that slides in a moment later is caught too
            if (on_map_frames >= 2){
                up = true;
                break;
            }
        }else{
            on_map_frames = 0;
            host.sleep(result == Look::Handled ? 0.8 : 0.3);
        }
    }
    if (!up){
        host.log("Pokémon GO did not reach the map within 100 s - carrying on");
        if (!last.empty()){
            host.save_picture("g_start_unknown.png", last);     //  (what was in the way)
        }
        on_map_frames = 0;
    }
    const Launch launch = host.start_state();
    if (launch.running){
        host.start_end();               //  (still waiting for the game: no need for it any more)
    }else if (launch.code != 0){
        const QString error = launch.error.trimmed().left(120);
        host.log(QString("WARNING: starting Pokémon GO with monkey failed (%1)")
            .arg(error.isEmpty() ? QString("return code %1").arg(launch.code) : error));
    }
    if (on_map_frames >= 2){
        host.log(QString("Pokémon GO is on the map (%1 s after starting; closing the old game took %2 s, first screenshot after %3 s)")
            .arg(fixed(host.wall() - t_begin, 0), fixed(t_stopped, 1), fixed(first_shot.value_or(0.0), 0)));
    }
}


void keep_older(const QString& folder, const QString& name, int most){
    const QFileInfo old(folder + "/" + name);
    if (!old.exists()){
        return;
    }
    QFile::rename(old.filePath(), folder + "/" + old.completeBaseName() + old.lastModified().toString("-yyyyMMdd-HHmmss") + "." + old.suffix());
    const QStringList kept = QDir(folder).entryList({old.completeBaseName() + "-20*." + old.suffix()}, QDir::Files, QDir::Name);
    for (qsizetype i = 0; i + most < kept.size(); i++){
        QFile::remove(folder + "/" + kept[i]);
    }
}


Choice choose(const Settings& settings, bool done_today){
    Choice choice;
    choice.wanted = settings.battle && !done_today;
    choice.app = settings.app.isEmpty() ? QString(MAIN_PACKAGE) : settings.app;
    QString league = settings.league.value_or(QString(BATTLE_LEAGUE));
    if (league.isEmpty()){
        league = BATTLE_LEAGUE;
    }
    choice.league = league.trimmed().left(LEAGUE_LETTERS);
    choice.count = std::min(std::max(settings.count.value_or(BATTLE_COUNT), 1), COUNT_MOST);
    return choice;
}

AutoBattle auto_battle(Flow::Host& host, const QString& package, const Settings& settings, bool done_today,
                       const TeamLoader& load_team, const Runner& run, const std::function<void()>& before){
    AutoBattle out;
    const Choice choice = choose(settings, done_today);
    if (!choice.wanted || package != choice.app){
        if (settings.battle && package == choice.app && done_today){
            host.log("battle: the battles of today are done (the BATTLE button was grey) - spinning and catching");
        }
        return out;
    }
    if (before){
        before();
    }
    std::vector<Battle::Mon> team;
    try{
        team = load_team();
    }catch (const Flow::Interrupted&){
        throw;
    }catch (const std::exception& e){
        host.log(QString("battle: the battle engine could not be loaded (%1) - no battles").arg(QString::fromUtf8(e.what())));
        return out;
    }
    QStringList labels;
    for (const Battle::Mon& mon : team){
        labels << mon.label();
    }
    host.log(QString("battle: %1 battle(s) in '%2' with %3").arg(choice.count).arg(choice.league, labels.join(", ")));
    host.beat();
    const Flow::Run res = run ? run(host, team, choice.count) : Flow::battle_run(host, team, choice.count);
    const bool catch_reward = res.catch_reward.value_or(false);
    const bool leave = res.leave.value_or(false);
    host.log(QString("battle: done - %1 fought, %2 won").arg(res.fought).arg(res.wins)
        + (catch_reward ? QString(" - the normal bot catches the Pokémon of the reward, then the battles go on")
            : leave ? QString(" - the normal bot goes on from the screen that is there") : QString()));
    out.resume = catch_reward;
    host.beat();
    out.fought = res.fought;
    return out;
}


std::vector<std::pair<QString, std::vector<double>>> start_constants(){
    return {
        {"DISMISS_BTN", {(double)DISMISS_BTN.x, (double)DISMISS_BTN.y}},
        {"NOTICE_OK_BTN", {(double)NOTICE_OK_BTN.x, (double)NOTICE_OK_BTN.y}},
        {"BATTLE_COUNT", {(double)BATTLE_COUNT}},
        {"HATCH_STRIP", {(double)HATCH_Y0, (double)HATCH_Y1}},
        {"HATCH_TAP", {HATCH_TAP_X, HATCH_TAP_Y}},
    };
}


}
}
}
}

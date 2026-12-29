/*  AIPlaysAll Pokemon GO Step (one step of the Pokémon GO bot: which screen is it, what is done with it)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include "AIPlaysAll_PokemonGoCards.h"
#include "AIPlaysAll_PokemonGoRevive.h"
#include "AIPlaysAll_PokemonGoRocket.h"
#include "AIPlaysAll_PokemonGoStart.h"
#include "AIPlaysAll_PokemonGoThrow.h"
#include "AIPlaysAll_PokemonGoSight.h"
#include "AIPlaysAll_PokemonGoStep.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Step{

namespace{

//  f"{x:.0f}" of Python.
QString whole(double x){
    char buffer[512];
    std::snprintf(buffer, sizeof(buffer), "%.0f", x);
    return QString::fromLatin1(buffer);
}

//  gamebot._shown(): the name of a screen in the log ("onbekend", the screen that is not recognised, in English).
QString shown(const QString& name){
    return name == "onbekend" ? QString("unknown screen") : name;
}

bool is_menu_like(const QString& name){
    return name == "menusScreen" || name == "rewardScreen" || name == "onbekend";
}

bool is_home(const QString& name){
    return name == "mapScreen" || name == "encounterScreen" || name == "pokestopScreen";
}

}


double heat_wait(Host& host, State& state){
    Heat& heat = state.heat;
    if (!host.setting("heat_pause", true)){
        heat.since.reset();
        return 0;
    }
    const double now = host.wall();
    if (now - heat.t < (heat.since.has_value() ? HEAT_PAUSED_EVERY : HEAT_EVERY)){
        return heat.since.has_value() ? HEAT_PAUSED_EVERY : 0;
    }
    heat.t = now;
    const std::pair<std::optional<double>, std::optional<double>> read = host.read_heat();
    heat.phone = read.first;
    heat.pi = read.second;
    const std::optional<double>& phone = heat.phone;
    const std::optional<double>& pi = heat.pi;
    if (!heat.since.has_value()){
        QStringList hot;
        if (phone.has_value() && *phone >= HEAT_PHONE){
            hot << QString("the phone's battery is %1 °C").arg(whole(*phone));
        }
        if (pi.has_value() && *pi >= HEAT_PI){
            hot << QString("the Pi is %1 °C").arg(whole(*pi));
        }
        if (!hot.isEmpty()){
            heat.since = now;
            host.log(QString("heat: %1 - pausing until it is below %2 / %3 °C").arg(hot.join(" and "), whole(HEAT_PHONE_OK), whole(HEAT_PI_OK)));
            return HEAT_PAUSED_EVERY;
        }
        return 0;
    }
    const bool cool = (!phone.has_value() || *phone <= HEAT_PHONE_OK) && (!pi.has_value() || *pi <= HEAT_PI_OK);
    if (cool || now - *heat.since > HEAT_MAX_PAUSE){
        QString text = QString("heat: going on after %1 min").arg(whole((now - *heat.since) / 60));
        if (!cool){
            text += " (the longest pause is over, although it is still warm)";
        }
        if (phone.has_value()){
            text += QString(" - phone %1 °C").arg(whole(*phone));
        }
        if (pi.has_value()){
            text += QString(", Pi %1 °C").arg(whole(*pi));
        }
        host.log(text);
        heat.since.reset();
        return 0;
    }
    return HEAT_PAUSED_EVERY;
}


bool leave_group_screen(Host& host, const cv::Mat& img, int tries){
    const Nav::Lines lines = host.ocr_lines(img, 150, 2150);
    QStringList parts;
    for (const Nav::Line& line : lines){
        parts << line.text;
    }
    const QString text = parts.join(" ");
    const bool question = text.contains("GROUP WITH OTHER TRAINERS") || (text.contains("ARE YOU SURE") && text.contains("GROUP"));
    const bool screen = text.contains("FIND ME A GROUP") || text.contains("WEEKLY CHALLENGE") || text.contains("JOIN GROUP");
    if (!(question || screen)){
        return weekly_result(host, lines, tries) || Cards::close_card(host, img, lines, tries >= 2);
    }
    if (screen && !question){               //  (an invitation for the Weekly Challenge has no X and BACK does not close it: MAYBE LATER)
        if (const std::optional<Cards::WayOut> no = Cards::refusal(img, lines, [&](const cv::Mat& line){ return host.ocr_line(line, 1); })){
            host.log(QString("Weekly Challenge / group screen - tapping %1 at (%2, %3)").arg(no->what).arg(no->at.x).arg(no->at.y));
            host.tap(no->at.x, no->at.y);
            return true;
        }
    }
    std::optional<Point> cancel;
    for (const Nav::Line& line : lines){
        for (const Nav::Word& word : line.words){
            if (!cancel.has_value() && word.text == "CANCEL"){
                cancel = Point{word.x, word.y};
            }
        }
    }
    if (cancel.has_value()){
        host.log("group question - tapping CANCEL (not joining)");
        host.tap(cancel->x, cancel->y);
    }else if (question){
        host.log("group question - going back (not joining)");
        host.back();
    }else if (tries >= 2 && tries % 2 == 0){
        if (tries == 2){
            host.save_picture("g_group_screen.png", img);
        }
        host.log("Weekly Challenge / group screen - the X did not close it, going back (debug/g_group_screen.png)");
        host.back();
    }else{
        host.log("Weekly Challenge / group screen - closing it");
        host.tap(PARTY_CLOSE_BTN.x, PARTY_CLOSE_BTN.y);
    }
    return true;
}

bool weekly_result(Host& host, const Nav::Lines& lines, int tries){
    std::optional<Nav::Line> claim;
    std::optional<Nav::Line> go_on;
    for (const Nav::Line& line : lines){
        if (line.y < WEEKLY_CLAIM_Y){
            continue;
        }
        QString joined = QString(line.text).remove(' ');
        if (!claim.has_value() && joined.contains("CLAIMREWARD")){
            claim = line;
        }
        if (line.y < Start::WEEKLY_DONE_Y){
            continue;
        }
        //  (Python: t.replace(" ", "").strip("!."))
        while (!joined.isEmpty() && (joined.front() == '!' || joined.front() == '.')){
            joined.remove(0, 1);
        }
        while (!joined.isEmpty() && (joined.back() == '!' || joined.back() == '.')){
            joined.chop(1);
        }
        if (!go_on.has_value() && joined == "CONTINUE"){
            go_on = line;
        }
    }
    if (claim.has_value()){
        if (tries >= WEEKLY_DONE_TRIES){
            host.log(QString("Weekly Challenge: CLAIM REWARDS did not work %1 times (a full bag?) - going back").arg(tries));
            host.back();
        }else{
            host.log(QString("Weekly Challenge finished - tapping CLAIM REWARDS at (%1, %2)").arg(claim->x).arg(claim->y));
            host.tap(claim->x, claim->y);
        }
        return true;
    }
    if (go_on.has_value()){
        host.log(QString("a screen with only CONTINUE at the bottom (after the Weekly Challenge: add the trainers as friends) - tapping CONTINUE "
                         "at (%1, %2), no friend requests").arg(go_on->x).arg(go_on->y));
        host.tap(go_on->x, go_on->y);
        return true;
    }
    return false;
}

bool is_rocket_text(Host& host, const cv::Mat& img){
    const QString t = Start::ocr_text(host, img, 1300, 2208);
    for (const char* word : {"TEAM GO ROCKET", "GRUNT", "BATTLE PARTY", "USE THIS PARTY"}){
        if (t.contains(QLatin1String(word))){
            return true;
        }
    }
    return false;
}

bool storage_full(Host& host, const cv::Mat& img){
    const QString t = Start::ocr_text(host, img, 450, 700);
    return t.contains("STORAGE") && t.contains("FULL");
}

void pause_catching(Host& host, Map::State& map){
    map.catching = false;
    host.log(QString("POKÉMON STORAGE FULL - transfer some Pokémon; catching paused for %1 min").arg((int)(STORAGE_FULL_WAIT / 60)));
    host.resume_catch_later(STORAGE_FULL_WAIT);
}

void resume_catching(Host& host, Map::State& map){
    map.catching = true;
    host.log("catching re-enabled");
}


namespace{

//  The PokéStop that was tapped a moment ago is left alone for a while.  False when there is none.
bool leave_stop(Host& host, Map::State& map, double seconds){
    if (!map.stop_tap.has_value() || host.wall() - map.stop_tap->until > STOP_TAP_TIME){
        return false;
    }
    map.cooldown.push_back(Map::Cool{map.stop_tap->x, map.stop_tap->y, host.wall() + seconds});
    return true;
}

//  The game says that the storage is full: catching pauses.
void rest_for_storage(Host& host, Map::State& map){
    //  (24 December 2026, 17:15 to 17:41: eight taps on one stop with Team GO Rocket, and it never opened)
    if (host.setting("sight_filters", false) && leave_stop(host, map, ROCKET_COOLDOWN)){
        host.log(QString("the storage is full, says the game at the PokéStop (%1, %2) - stop skipped for %3 min")
            .arg(map.stop_tap->x).arg(map.stop_tap->y).arg((int)(ROCKET_COOLDOWN / 60)));
    }
    if (map.catching){
        pause_catching(host, map);
    }
}

}


double step(Host& host, Map::State& map, State& state){
    const double heat = heat_wait(host, state);
    if (heat != 0){
        return heat;
    }
    if (!host.screen_ok()){                 //  e.g. a foldable was folded during the run: the layout is not supported
        if (host.layout_adapt("the screen has another shape than the canvas")){
            return 3;
        }
        host.wait_unsupported();
        return 5;
    }
    host.layout_watch();
    //  is the phone awake and unlocked?  Asking Android takes a while, so only do it when the last look did not show a normal game screen, or
    //  now and then.
    if (!state.health.ok || host.wall() - state.health.t > HEALTH_EVERY){
        if (!host.power_state().contains("mWakefulness=Awake")){
            host.key_wakeup();
            host.sleep(2);
        }
        host.unlock();
        state.health.t = host.wall();
    }
    const double t_step = host.wall();
    const double t_shot = t_step;
    cv::Mat img;
    if (!map.handoff.img.empty() && host.wall() - map.handoff.t < HANDOFF_MAX_AGE){
        img = map.handoff.img;              //  looked at a moment ago while waiting for the catch result: no new screenshot
        map.handoff.img = cv::Mat();
    }else{
        map.handoff.img = cv::Mat();
        if (map.rotation.armed.has_value()){
            img = host.unlock_game(host.quick_screenshot_grab([&]{ Map::fire_rotation(host, map); }));
        }else{
            img = host.unlock_game(host.quick_screenshot());
        }
    }
    const double shot_cost = host.wall() - t_shot;

    std::pair<QString, double> seen = host.screen_class(img);
    QString name = seen.first;
    if (seen.second < Catch::TH_CLASS){
        name = "onbekend";
    }
    if (host.quick_live() && name != "mapScreen" && name != "encounterScreen"){
        img = host.unlock_game(host.screenshot());          //  (a picture of the video is not sharp enough to read text)
        seen = host.screen_class(img);
        name = seen.first;
        if (seen.second < Catch::TH_CLASS){
            name = "onbekend";
        }
    }
    if (name != "mapScreen" && !host.on_map(img)){          //  (a swipe started for a picture that turned out not to be the map: forget it)
        map.rotation.fired.reset();
        map.rotation.armed.reset();
    }
    if (state.fight_left && (name == "mapScreen" || host.on_map(img))){
        state.grunt_left = false;
        state.fight_left = false;
    }
    state.health.ok = is_home(name);
    if (state.same_screen.name.has_value() && *state.same_screen.name == name){
        state.same_screen.count++;
    }else{
        state.same_screen.name = name;
        state.same_screen.count = 1;
    }

    //  away from the map / catch screen / PokéStop for minutes (e.g. going round in circles between two menus)?  Then start the game again.
    if (is_home(name)){
        state.away_since.reset();
    }else if (!state.away_since.has_value()){
        state.away_since = host.wall();
    }else if (host.wall() - *state.away_since > AWAY_LIMIT){
        host.log(QString("not back on the map for %1 min (now '%2') - restarting Pokémon GO").arg((int)(AWAY_LIMIT / 60)).arg(shown(name)));
        host.save_picture("g_stuck.png", img);
        host.restart_game();
        state.away_since.reset();
        state.same_screen.name.reset();
        state.same_screen.count = 0;
        return 5;
    }

    //  stuck?  (not the map, and the same screen 12 times already)
    if (name != "mapScreen" && state.same_screen.count > STUCK_COUNT){
        host.log(QString("stuck on '%1' - restarting Pokémon GO").arg(shown(name)));
        host.restart_game();
        state.same_screen.name.reset();
        state.same_screen.count = 0;
        return 5;
    }

    //  The list of a Revive is still open: the bot was stopped in the middle of it, or the phone was gone for a moment.  Its green button is REVIVE ALL.
    if (Revive::is_list(host, img)){
        host.log("the list of the Revives is still open - closing it, never REVIVE ALL");
        Revive::close_list(host, img);
        return 2;
    }

    //  did the previous step tap a "Pokémon" without the catch screen opening (e.g. your buddy, or storage full)?  Then skip that spot for longer.
    Map::LastTap& last = map.last_tap;
    const bool tapped_pokemon = last.kind.has_value() && *last.kind == "pokemon";
    if (tapped_pokemon && name == "mapScreen" && last.alt.has_value() && !last.alt->empty()){
        const Point alt = last.alt->front();            //  the tap before did not open it: try lower down
        last.alt->erase(last.alt->begin());
        host.log(QString("no encounter yet - tapping lower (%1, %2)").arg(alt.x).arg(alt.y));
        host.tap(alt.x, alt.y);
        return 3;
    }
    //  An unknown screen after a tap on a Pokémon is most likely its catch screen, which is still opening (22 December 2026: 7.5 s after the tap instead of
    //  3.5): look again, because BACK (what an unknown screen gets below) runs away from the Pokémon.
    if (name == "encounterScreen"){
        state.opening.seen = map.enc.start == 0 ? host.wall() : -1e9;
    }
    if (name != "onbekend"){
        state.opening.looks = 0;
    }else if (host.setting("sight_filters", false) && state.opening.looks < OPENING_LOOKS && !host.on_map(img)
              && (tapped_pokemon || host.wall() - state.opening.seen < OPENING_TIME)){
        state.opening.looks++;
        host.log(QString("the screen after the tap is not known yet - looking again (%1 of %2)").arg(state.opening.looks).arg(OPENING_LOOKS));
        return OPENING_WAIT;
    }
    if (tapped_pokemon && name != "encounterScreen"){
        if (host.sight() != nullptr){
            host.sight()->outcome(host.wall(), false, name);
        }
        const Point xy = *last.xy;
        const double now = host.wall();
        if (name == "pokestopScreen"){                  //  (it was a PokéStop: what comes up after its spin is there too)
            map.stop_tap = Map::Cool{xy.x, xy.y, now};
        }
        std::erase_if(map.misses, [&](const Map::Cool& m){ return now - m.until >= MISS_MEMORY; });
        const bool again = std::any_of(map.misses.begin(), map.misses.end(), [&](const Map::Cool& m){
            return std::abs(xy.x - m.x) < 150 && std::abs(xy.y - m.y) < 150;
        });
        map.misses.push_back(Map::Cool{xy.x, xy.y, now});
        const double wait = again ? MISS_COOLDOWN : COOLDOWN;
        map.cooldown.push_back(Map::Cool{xy.x, xy.y, now + wait, false, !last.clear});
        host.log(QString("no encounter after tapping (%1, %2) [%3] - skipping for %4 min").arg(xy.x).arg(xy.y).arg(shown(name)).arg((int)(wait / 60))
            + (again ? " (nothing opened there before either)" : ""));
        if (last.near && host.setting("buddy", false)){     //  probably your buddy, not a wild Pokémon
            map.near_until = host.wall() + NEAR_BLOCK;
            host.log(QString("that was next to the trainer - leaving Pokémon there alone for %1 min").arg((int)(NEAR_BLOCK / 60)));
        }
        host.save_picture("g_pokemon_na_tik.png", img);
    }
    //  A new screen of the game that a repair knows (AIPlaysAll_PokemonGoRepairs.h), before what this build makes of it.
    if (host.repaired(img, name)){
        //  (what such a screen means for the rest of the run stays the same, whoever closed it)
        if (name == "rewardScreen" || name == "summaryScreen" || name == "onbekend"){
            Catch::mark_caught(host, map);              //  (only after a throw)
        }
        if (is_menu_like(name) && storage_full(host, img)){
            rest_for_storage(host, map);
        }
        last.kind.reset();
        last.xy.reset();
        last.alt.reset();
        return 3;
    }
    //  With a full storage the game refuses the fight (24 taps on such a stop on 9 and 24 December 2026, no battle, and 12 times two and a half minutes
    //  of screens that are not known): the stop is spun, and the grunt is left.
    const bool filters = host.setting("sight_filters", false);
    const bool fights = host.setting("rocket_fight", true);
    bool no_fight = fights && filters && (map.storage_full || host.wall() < map.rocket_rest_until);
    //  (the page after a lost fight, when the battle did not get away from it, or a run starts on it: see below.  Without a battle of this run its picture
    //  has to say so first: the reader takes long.)
    const auto lost_done = [&]{
        return state.fight_left || (!is_home(name) && Rocket::lost_page(img)) ? Rocket::lost_done(img, host.ocr_lines(img, 100, 2150, 0.6)) : std::nullopt;
    };
    if ((name == "rocketScreen" || (is_menu_like(name) && is_rocket_text(host, img))) && fights && !no_fight && !state.grunt_left && !lost_done().has_value()){
        host.log("Team GO Rocket at the stop - battling");
        host.save_picture("g_rocket.png", img);
        //  Where the tap was that brought this grunt (after the spin of a PokéStop the last tap is forgotten).
        std::optional<Point> from;
        if (tapped_pokemon){
            from = last.xy;
        }else if (map.stop_tap.has_value() && host.wall() - map.stop_tap->until <= STOP_TAP_TIME){
            from = Point{map.stop_tap->x, map.stop_tap->y};
        }
        QString res;
        bool broken = false;                                //  the phone gave no answer: that says nothing about the battle
        try{
            res = host.rocket_battle();
        }catch (const Flow::Interrupted&){                  //  (the person stopped the bot: Python's `except Exception` does not take that)
            throw;
        }catch (const std::exception& e){
            host.log(QString("rocket: error %1").arg(QString::fromUtf8(e.what())));
            res = "failed";
            broken = true;
        }
        if (res != "failed" && res != "full"){
            map.rocket_fails = 0;
            return 1;
        }
        if (filters){
            //  25 December 2026: the tap on the PokéStop was forgotten after its spin, so nothing was left alone, and at three stops the same grunt was
            //  fought three times.  Now his stop rests, and he is left until the map was seen.  (After an error the battle is gone on with: only that knows
            //  the way off the team page, where BACK does nothing.)
            no_fight = res == "full";
            if (no_fight){
                map.rocket_rest_until = host.wall() + STORAGE_FULL_WAIT;
                map.rocket_rest_failed = false;
                host.log(QString("no battles with Team GO Rocket for %1 min: the Pokémon storage is full").arg((int)(STORAGE_FULL_WAIT / 60)));
            }else if (!broken && ++map.rocket_fails >= ROCKET_FAILS){
                //  28 December 2026: a leader took five minutes twice in one run.  His stop rests, but by its place on the screen: with every turn of the
                //  camera it stands somewhere else, and there he was fought again and again.
                map.rocket_rest_until = host.wall() + ROCKET_COOLDOWN;
                map.rocket_rest_failed = true;
                host.log(QString("no battles with Team GO Rocket for %1 min: %2 in a row did not work out").arg((int)(ROCKET_COOLDOWN / 60)).arg(map.rocket_fails));
            }
            if (from.has_value()){
                map.cooldown.push_back(Map::Cool{from->x, from->y, host.wall() + (no_fight ? STOP_AGAIN : ROCKET_COOLDOWN)});
            }
            img = host.unlock_game(host.screenshot());
            seen = host.screen_class(img);
            name = seen.second < Catch::TH_CLASS ? QString("onbekend") : seen.first;
            state.fight_left = name != "mapScreen" && !host.on_map(img);
            state.lost_looks = 0;
            state.grunt_left = !broken && state.fight_left;
        }else{
            if (last.kind.has_value() && *last.kind == "stop"){     //  (it went wrong: leave that stop alone for a while)
                const Point xy = *last.xy;
                map.cooldown.push_back(Map::Cool{xy.x, xy.y, host.wall() + ROCKET_COOLDOWN});
            }
            name = host.screen_class(host.screenshot()).first;
        }
    }
    //  The page after a lost fight is still there.  Its green button is REMATCH, and what is done below with a screen that is not known taps such a button
    //  (28 December 2026, 18:22:54: three fainted Pokémon, and the game was started again).
    if (const std::optional<Rocket::LostDone> done = lost_done()){
        if (state.lost_looks == 0){
            host.party_lost();
        }
        const bool back = state.lost_looks++ % 2 == 0;      //  (not by same_screen: the classifier can say something else of it with every look)
        host.log(QString("the page after the lost fight with Team GO Rocket is still there - %1, never REMATCH").arg(back ? "BACK" : "DONE"));
        if (back){
            host.back();
        }else{
            host.tap(done->x, done->y);
        }
        last.kind.reset();
        last.xy.reset();
        last.alt.reset();
        return 3;
    }
    if (name == "rocketScreen" || (is_menu_like(name) && is_rocket_text(host, img))){
        if (no_fight){
            leave_stop(host, map, STOP_AGAIN);      //  (until it can be spun again)
        }else if (last.kind.has_value() && *last.kind == "stop"){
            const Point xy = *last.xy;
            map.cooldown.push_back(Map::Cool{xy.x, xy.y, host.wall() + ROCKET_COOLDOWN});
        }
        host.log(QString("Team Rocket - not battling, leaving (stop skipped for %1 min)").arg((int)((no_fight ? STOP_AGAIN : ROCKET_COOLDOWN) / 60))
            + (!no_fight ? "" : map.storage_full || !map.rocket_rest_failed ? ": the Pokémon storage is full" : ": the last battles did not work out"));
        host.save_picture("g_rocket.png", img);
        for (int i = 0; i < 3; i++){                //  back out of the dialogue / battle party screen
            host.back();
            host.sleep(1.5);
            const std::pair<QString, double> now = host.screen_class(host.screenshot());
            if (now.first == "mapScreen" && now.second >= Catch::TH_CLASS){
                break;
            }
        }
        last.kind.reset();
        last.xy.reset();
        last.alt.reset();
        return 3;
    }
    if (tapped_pokemon && name == "encounterScreen"){
        if (host.sight() != nullptr){
            host.sight()->outcome(host.wall(), true, name);
        }
    }
    last.kind.reset();
    last.xy.reset();
    last.alt.reset();

    if (name == "mapScreen" && (host.layout_state() == "new" || host.layout_state() == "adapting")){
        host.layout_verify(img);                    //  first map picture of this run: is the game drawn as expected?
        const QString layout = host.layout_state();
        if (layout == "adapting" || layout == "adapted" || !host.screen_ok()){
            return 1.0;                             //  (the display changed, or is still being checked: look at the game again)
        }
    }
    if (name == "mapScreen"){
        //  The map is seen, so the last Pokémon is caught or gone.  Its balls were counted on for the Pokémon that a quest gives, which opens from the
        //  menu, without a look at the map in between: that catch was not counted (25 December 2026, 22:47: "ball 3" was its first one).
        Map::reset_encounter(host, map);
    }
    if (name == "mapScreen" && host.quests_due(img)){
        QString res;
        try{
            res = host.claim_quests();
        }catch (const Flow::Interrupted&){
            throw;
        }catch (const std::exception& e){
            host.log(QString("quests: error %1").arg(QString::fromUtf8(e.what())));
            res = "failed";
        }
        if (res != "failed"){
            return 1.0;
        }
    }
    if (name == "mapScreen" && host.eggs_due(img)){
        QString res;
        try{
            res = host.incubate_eggs();
        }catch (const Flow::Interrupted&){
            throw;
        }catch (const std::exception& e){
            host.log(QString("eggs: error %1").arg(QString::fromUtf8(e.what())));
            res = "failed";
        }
        if (res != "failed"){
            return 1.0;
        }
    }
    if (name == "mapScreen"){
        map.perf.shot += shot_cost;
        map.perf.t_step = t_step;
        const double wait = host.do_map(img);
        map.perf.total += host.wall() - t_step;     //  (without the wait that follows)
        return wait;
    }
    if (name == "pokestopScreen"){
        return host.do_pokestop(img);
    }
    if (name == "encounterScreen"){
        return host.do_encounter(img);
    }
    if (name == "eggScreen"){
        host.tap(CENTER.x, CENTER.y);
        return 3;
    }
    if (name == "summaryScreen"){                   //  Pokémon summary after catching
        Catch::mark_caught(host, map);
        host.back();
        return Throw::AFTER_TAP_WAIT;
    }
    if (name != "encounterScreen" && name != "mapScreen" && Start::news_popup(host, img)){
        host.log("news popup - tapping DISMISS");
        host.tap(Start::DISMISS_BTN.x, Start::DISMISS_BTN.y);
        return 1.5;                                 //  (several cards can follow each other)
    }
    if ((is_menu_like(name) || name == "summaryScreen") && leave_group_screen(host, img, state.same_screen.count)){
        return 3;
    }
    if (is_menu_like(name) && Start::safety_notice(host, img)){
        Point btn = Start::NOTICE_OK_BTN;
        if (const std::optional<Start::Found> pill = Start::find_pill_button(img)){
            btn = Point{pill->x, pill->y};
        }else if (const std::optional<Start::Found> green = Start::find_green_button(img)){
            btn = Point{green->x, green->y};
        }
        host.log("startup safety notice - tapping OK");
        host.tap(btn.x, btn.y);
        return 3;
    }
    if (is_menu_like(name) && storage_full(host, img)){
        host.save_picture("g_opslag_vol.png", img);
        host.back();                                //  close the notification (never tap MANAGE POKÉMON)
        rest_for_storage(host, map);
        return 3;
    }
    if (name == "menusScreen"){                     //  only click away "you are going too fast", otherwise go back
        if (!Catch::tap_button(host, img, true)){
            if (map.enc.throws > 0){                //  after a throw it is the "TOTAL XP" screen, where BACK does nothing (12 times BACK, "stuck", 25 December 2026)
                std::optional<Point> btn = Catch::catch_result_button(host, map, img);
                if (!btn.has_value() && state.same_screen.count > 2){       //  (its OK looks different: the detector, once BACK did nothing twice)
                    btn = Catch::result_button_seen(host, img);
                }
                if (btn.has_value()){
                    Catch::tap_catch_result(host, map, *btn, name);
                    return 1.5;
                }
            }
            host.back();
        }
        return 3;
    }
    if (name == "rewardScreen" || name == "onbekend"){
        if (map.enc.throws > 0){
            Catch::mark_caught(host, map);          //  "TOTAL XP" with OK after a throw = caught
            const std::optional<Point> btn = Catch::catch_result_button(host, map, img);
            if (btn.has_value()){
                Catch::tap_catch_result(host, map, *btn, name);
                return 1.5;
            }
        }
        if (Catch::tap_button(host, img)){
            return Throw::AFTER_TAP_WAIT;
        }
        if (const std::optional<Start::Found> green = Start::find_green_button(img)){      //  old method as a fallback
            host.tap(green->x, green->y);
            return Throw::AFTER_TAP_WAIT;
        }
        if (name == "onbekend" && host.on_map(img)){
            return host.do_map(img);
        }
        host.back();
        return 3;
    }
    //  rocketScreen, areneScreen and the rest: back
    host.back();
    return 3;
}


}
}
}
}

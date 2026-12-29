/*  AIPlaysAll Pokemon GO Map (a step on the map of the Pokémon GO bot: a Pokémon, a PokéStop, the camera)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <opencv2/imgproc.hpp>
#include "AIPlaysAll_PokemonGoMap.h"
#include "AIPlaysAll_PokemonGoSight.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Map{

using Brain::Detection;


namespace{

//  gamebot.py
const double TH_STOP = 0.3;                         //  a PokéStop this sure is one
const double CLEAR = 0.5;                           //  so sure is the look at the whole screen of a Pokémon that is clear (Cool::only_unclear) ...
const int CLEAR_REACH = 60;                         //  ... and so many pixels from the middle of the hit it can be at most
const double GONE_COOLDOWN = 45;                    //  s: a spot where the second look saw nothing is not looked at again right away
const double TAP_UP = 0.22;                         //  a hovering Pokémon floats above its ground: tapped this much of its height higher
const int ROTATE = 1;                               //  turning the camera when there is nothing in view is on
const double ROTATE_TURN[2] = {365, 415};           //  degrees a round of turning goes round
const double ROTATE_REVERSE = 0.3;                  //  the share of the rounds that go from right to left
const double ROTATE_LEN[2] = {570, 830};            //  px: the length of a swipe
const double ROTATE_Y[2] = {780, 1020};             //  px: the height of a swipe
const double ROTATE_DRIFT = 40;                     //  px: how far a swipe may go up or down
const double ROTATE_SPEED[2] = {0.9, 1.5};          //  px per ms
const double ROTATE_PAUSE[2] = {1.6, 2.2};          //  s: the wait for the camera to come to rest
const double ROTATE_LONG_PAUSE[3] = {0.06, 2.8, 5.0};   //  the share of the swipes that is followed by a longer pause, and how long
const double ROTATE_LAG = 0.35;                     //  s: from the picture to the start of a swipe that was started with it
const double ROTATE_REST = 0.5;                     //  s: the camera needs this long to come to rest after a swipe
const double SHOT_LAG = 0.25;                       //  s: from asking for a screenshot to the moment it is taken
const double ROTATE_JITTER[2] = {0.0, 0.4};
const double IDLE_RANGE[2] = {6.0, 11.0};           //  s: the wait when a round is done
const double GIFT_INTERVAL = 3600;                  //  s
const int GIFT_TRIES = 3;                           //  the daily run: a round of the gifts that did not come off comes again, up to this many rounds ...
const double GIFT_AGAIN = 600;                      //  ... and this many s after the last one ended (only in C++)
const double MENU_CHECK_INTERVAL = 600;             //  s
const double STOP_LOAD = 0.5;                       //  s: let the stop screen finish loading
const double SPIN_FIRST_LOOK = 0.8;                 //  s after the swipe until the first look at the ring ...
const double SPIN_POLL_UNTIL = 4.5;                 //  ... then looking again straight away until this many s after the swipe
const double RING_HALF = 0.2;                       //  this much of the ring is purple at the end of the looks, and it was not before the swipe: spun as well
const double RING_ROSE = 0.15;                      //  (only in C++, with the sight filters: see do_pokestop())
const int PINK_Y[2] = {1030, 1175};                 //  px: the lines of a pink message over the photo of the stop
const double STOP_CLOSE_DELAY = 0.4;                //  s between 'ring is purple' and closing the stop
const double AFTER_STOP_TAP = 2.0;                  //  s between tapping a stop on the map and the next look
const int SPIN_FAILS = 2;                           //  this many stops in a row that take no spin (only in C++, with the sight filters) ...
const double SPIN_REST = 600;                       //  ... and the stops are left alone for this many s: seven times in December 2026 the game took no
                                                    //  spin for 5 to 57 minutes, of a stop right next to the trainer, while Pokémon were caught as usual
const int VOTE_PICTURES = 2;                        //  the vote over pictures: this many new screenshots after the first (only in C++)
const double VOTE_PAUSE = 0.3;                      //  s between two pictures of the vote
//  Where a tap hardly ever opens a Pokémon (only in C++, with the sight filters).  The 1652 taps of 5 - 24 December 2026: of the 59 above FAR_Y one
//  opened (of the 79 between y 1000 and 1050 it was 58), so what is seen there stands too far away; of the 17 this low in front of the trainer one
//  opened (of the 21 up to 55 pixels higher it was 10).  Why the game does not take those is not known; a Bidoof that did not open there on
//  24 December did open as soon as the camera had turned.  Of the 10 on the trainer himself, this close to his middle, none opened.
const int FAR_Y = 900;
const int LOW_Y = 1795;
const int LOW_DX = 210;
const int TRAINER_DX = 60;
const double FOOT_STOP = 0.3;                       //  how sure an enlarged look or a new picture is of a PokéStop before its foot is left alone ...
const double WHOLE_STOP = 0.4;                      //  ... and the look at the whole screen, before only its own box of that stop counts

//  spin_stop.py
const int PLAYER_X = 884;                           //  the place of the player on the map
const int PLAYER_Y = 1480;
const int SPIN_X1 = 450;                            //  the swipe over the photo of a stop
const int SPIN_X2 = 1320;
const int SPIN_Y = 1066;
const int BAG_FULL_WAIT = 1800;                     //  s: no spinning after the message that the bag is full
const int RING_CENTER_X = 883;                      //  the ring around the photo in the stop screen
const int RING_CENTER_Y = 1066;
const int RING_R_LOW = 395;
const int RING_R_HIGH = 445;

//  f"{x:.Nf}" of Python.
QString fixed(double x, int digits){
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%.*f", digits, x);
    return QString::fromLatin1(buffer);
}

bool stop_like(const std::string& label){
    return label == "pokestop" || label == "unable_pokestop" || label == "rocket_pokestop" || label == "gym";
}

//  How many pixels of the part `rows` x `cols` of the (BGR) picture have a colour that `ok(h, s, v)` says yes to.
template <class F>
long long count_colour(const cv::Mat& img, int y0, int y1, int x0, int x1, F ok){
    y0 = std::max(y0, 0);
    x0 = std::max(x0, 0);
    y1 = std::min(y1, img.rows);
    x1 = std::min(x1, img.cols);
    if (y0 >= y1 || x0 >= x1){
        return 0;
    }
    cv::Mat hsv;
    cv::cvtColor(img(cv::Range(y0, y1), cv::Range(x0, x1)), hsv, cv::COLOR_BGR2HSV);
    long long n = 0;
    for (int y = 0; y < hsv.rows; y++){
        const cv::Vec3b* row = hsv.ptr<cv::Vec3b>(y);
        for (int x = 0; x < hsv.cols; x++){
            if (ok(row[x][0], row[x][1], row[x][2])){
                n++;
            }
        }
    }
    return n;
}

//  The sight filters (only in C++, from what the sight diary showed): the big orange-red "R" of Team GO Rocket over a stop is not a
//  Pokémon.  Its colour (hue 3-12, saturation 110-210, bright) covers 40% of its box; real Pokémon that were caught: at most 21%.
bool rocket_letter(const cv::Mat& img, const Detection& o){
    const int y0 = o.cy - o.h / 2;
    const int y1 = o.cy + o.h / 2;
    const int x0 = o.cx - o.w / 2;
    const int x1 = o.cx + o.w / 2;
    const long long all = (long long)(std::min(y1, img.rows) - std::max(y0, 0)) * (std::min(x1, img.cols) - std::max(x0, 0));
    if (all <= 0){
        return false;
    }
    const long long n = count_colour(img, y0, y1, x0, x1, [](int h, int s, int v){
        return 3 <= h && h <= 12 && 110 <= s && s <= 210 && v >= 170;
    });
    return n >= 0.3 * all;
}

//  What stands at the foot of a PokéStop is not a Pokémon either: since 22 December 2026 the game puts a golden decoration on a heap of snow
//  there, and the detector takes it for one.  Of the 294 taps on a "Pokémon" of that day and the next 55 were on this spot, and every one of
//  them opened the PokéStop; of the 612 taps of the two weeks before none was.
//  (Not in the disc itself: what one look takes for a small stop can be the Pokémon that another look sees at the same place.)
bool at_the_foot(int x, int y, const Detection& stop){
    const int below = y - stop.cy;
    return stop.label.find("pokestop") != std::string::npos && std::abs(x - stop.cx) < 0.35 * stop.w
        && below > 0.35 * stop.h && below < 0.8 * stop.h;
}

int floor_half(int n){
    return n >= 0 ? n / 2 : -((-n + 1) / 2);
}

}


//  ---- the readers of pixels

double ring_share(const cv::Mat& img){
    //  (the pixels with a distance to the middle between the two radii: the squares of whole numbers are compared, which is what the
    //  distance of the Python code comes to)
    const int y0 = std::max(RING_CENTER_Y - RING_R_HIGH, 0);
    const int y1 = std::min(RING_CENTER_Y + RING_R_HIGH + 1, img.rows);
    const int x0 = std::max(RING_CENTER_X - RING_R_HIGH, 0);
    const int x1 = std::min(RING_CENTER_X + RING_R_HIGH + 1, img.cols);
    if (y0 >= y1 || x0 >= x1){
        return 0.0;
    }
    cv::Mat hsv;
    cv::cvtColor(img(cv::Range(y0, y1), cv::Range(x0, x1)), hsv, cv::COLOR_BGR2HSV);
    long long total = 0;
    long long purple = 0;
    for (int y = 0; y < hsv.rows; y++){
        const cv::Vec3b* row = hsv.ptr<cv::Vec3b>(y);
        for (int x = 0; x < hsv.cols; x++){
            const long long dx = x + x0 - RING_CENTER_X;
            const long long dy = y + y0 - RING_CENTER_Y;
            const long long d2 = dx * dx + dy * dy;
            if (d2 > (long long)RING_R_LOW * RING_R_LOW && d2 < (long long)RING_R_HIGH * RING_R_HIGH){
                total++;
                if (row[x][0] >= 125 && row[x][0] <= 165 && row[x][1] > 80){
                    purple++;
                }
            }
        }
    }
    //  (the part of the ring that is on the picture; the mean of nothing is not a number: none)
    return total > 0 ? (double)purple / (double)total : 0.0;
}

bool ring_spun(const cv::Mat& img){
    return ring_share(img) > 0.4;
}

bool bag_full(const cv::Mat& img){
    const long long pink = count_colour(img, 1065, 1140, 580, 1200, [](int h, int s, int v){
        return h >= 150 && h <= 178 && s > 50 && v > 140;
    });
    const long long total = (long long)(std::min(1140, img.rows) - 1065) * (std::min(1200, img.cols) - 580);
    return total > 0 && (double)pink / (double)total > 0.3;
}

bool box_full_ball(const cv::Mat& img){
    const long long gold = count_colour(img, 1920, 2050, 820, 940, [](int h, int s, int v){
        return h >= 12 && h <= 35 && s > 110 && v > 150;
    });
    return gold > 300;
}

bool looks_spun(const cv::Mat& img, const Detection& stop){
    const int y0 = std::max(stop.cy - floor_half(stop.h), 0);
    const int y1 = stop.cy + floor_half(stop.h);
    const int x0 = std::max(stop.cx - floor_half(stop.w), 0);
    const int x1 = stop.cx + floor_half(stop.w);
    if (std::min(y1, img.rows) <= y0 || std::min(x1, img.cols) <= x0){
        return false;
    }
    const cv::Rect part(x0, y0, std::min(x1, img.cols) - x0, std::min(y1, img.rows) - y0);
    cv::Mat hsv;
    cv::cvtColor(img(part), hsv, cv::COLOR_BGR2HSV);
    long long blue = 0;
    long long purple = 0;
    for (int y = 0; y < hsv.rows; y++){
        const cv::Vec3b* row = hsv.ptr<cv::Vec3b>(y);
        for (int x = 0; x < hsv.cols; x++){
            const int h = row[x][0];
            const int s = row[x][1];
            const int v = row[x][2];
            if (h >= 92 && h <= 108 && s > 165){
                blue++;
            }
            if (h >= 128 && h <= 150 && s > 70 && v > 120){
                purple++;
            }
        }
    }
    return purple > blue;
}


//  ---- turning the camera

std::pair<Swipe, double> rotate_swipe(Host& host, int direction){
    double length = host.uniform(ROTATE_LEN[0], ROTATE_LEN[1]);
    double x0 = host.uniform(0.18, 0.26) * Loop::REF_W;
    const double y0 = host.uniform(ROTATE_Y[0], ROTATE_Y[1]);
    const double drift = host.uniform(-ROTATE_DRIFT, ROTATE_DRIFT);
    const double y1 = std::min(std::max(y0 + drift, 700.0), 1100.0);
    const double ms = length / host.uniform(ROTATE_SPEED[0], ROTATE_SPEED[1]);
    if (direction < 0){                                 //  the other way round: from the right side
        x0 = Loop::REF_W - x0;
        length = -length;
    }
    const double share = ROTATE_LONG_PAUSE[0];
    double pause;
    if (host.unit() < share){
        pause = host.uniform(ROTATE_LONG_PAUSE[1], ROTATE_LONG_PAUSE[2]);
    }else{
        pause = host.uniform(ROTATE_PAUSE[0], ROTATE_PAUSE[1]);
    }
    Swipe swipe;
    swipe.x1 = (int)x0;
    swipe.y1 = (int)y0;
    swipe.x2 = (int)(x0 + length);
    swipe.y2 = (int)y1;
    swipe.ms = (int)ms;
    return {swipe, pause};
}

void fire_rotation(Host& host, State& state){
    const std::optional<Swipe> armed = state.rotation.armed;
    state.rotation.armed.reset();
    if (!armed.has_value() || host.wall() - state.rotation.armed_at > 20){
        return;
    }
    Fired fired;
    fired.t = host.wall();
    fired.swipe = *armed;
    state.rotation.fired = fired;
    host.swipe_async(armed->x1, armed->y1, armed->x2, armed->y2, armed->ms);
}

double settle_left(Host& host, const Fired& fired){
    const int ms = fired.swipe.ms;
    return std::max(fired.t + ROTATE_LAG + ms / 1000.0 + ROTATE_REST - SHOT_LAG - host.wall(), 0.0);
}

bool undo_rotation(Host& host, State& state, const std::optional<Fired>& fired){
    state.rotation.fired.reset();
    state.rotation.armed.reset();
    if (!fired.has_value()){
        return false;
    }
    const Swipe& s = fired->swipe;
    host.sleep(std::max(fired->t + ROTATE_LAG + s.ms / 1000.0 + 0.1 - host.wall(), 0.0));       //  let that swipe end first
    host.log("camera had already started turning - turning back to look again");
    host.swipe(s.x2, s.y2, s.x1, s.y1, s.ms);
    host.sleep(ROTATE_REST);
    state.rotation.steps = 0;
    return true;
}

bool cooled(Host& host, State& state, int x, int y, bool weak, bool clear){
    const double now = host.wall();
    std::vector<Cool> keep;
    for (const Cool& c : state.cooldown){
        if (c.until > now){
            keep.push_back(c);
        }
    }
    state.cooldown.swap(keep);
    for (const Cool& c : state.cooldown){
        if ((weak || !c.only_weak) && !(clear && c.only_unclear) && std::abs(x - c.x) < 150 && std::abs(y - c.y) < 150){
            return true;
        }
    }
    return false;
}

void reset_encounter(Host& host, State& state){
    Encounter& enc = state.enc;
    if (enc.caught && enc.t_throw != 0.0 && enc.t_result != 0.0){       //  how long did the catch take, start to finish?
        const double now = host.wall();
        host.log(QString("catch timeline: last ball -> result screen seen %1 s, -> back on the map %2 s (%3 s in total)")
            .arg(fixed(enc.t_result - enc.t_throw, 1), fixed(now - enc.t_result, 1), fixed(now - enc.t_throw, 1)));
    }
    if (enc.throws > 0 && !enc.caught){
        const QString counted = host.count("fled");
        host.log(QString("Pokémon fled or gone after %1 ball(s) %2").arg(enc.throws).arg(counted));
    }
    enc = Encounter();
    state.throw_hit.reset();
}


//  ---- the bag

bool may_clean_bag(Host& host, const State& state){
    return host.setting("bag_clean", true)
        && (state.bag_cleaned.value_or(0.0) + BAG_CLEAN_EVERY < host.wall() || (state.storage_full && state.bag_gave));
}

int clean_bag_now(Host& host, State& state){
    int gone;
    try{
        gone = host.clean_bag();
    }catch (const Flow::Interrupted&){
        throw;
    }catch (const std::exception& e){
        host.log(QString("bag clean-up: error ") + QString::fromUtf8(e.what()));
        host.bag_to_map();
        gone = 0;
    }
    state.bag_gave = gone != 0;
    return gone;
}


//  ---- the map

//  The start of a run (MajorLOL, 5 Dec 2026): first the bag - is there room?  When it is full, it is cleaned up now
//  (down to the numbers that are set, never all of it), before the gifts and before any catching.
static void bag_first(Host& host, State& state){
    if (!host.setting("bag_clean", true)){              //  (the option 'Clean up a full bag' is off: nothing to do first)
        return;
    }
    host.check_menu_full();
    if (!state.bag_is_full){
        return;
    }
    state.bag_cleaned = host.wall();
    host.log("the bag is full at the start - cleaning it up first, then the gifts and the catching");
    if (clean_bag_now(host, state) != 0){
        state.bag_is_full = false;
    }
}

void bag_before_battles(Host& host, State& state){
    if (host.wanted("bag_first") && !state.bag_start.has_value()){
        state.bag_start = host.wall();
        bag_first(host, state);
    }
}

namespace{

//  Is it time for the gifts?  Once an hour; the daily run has one round for each app.  (Until 24 December 2026 that was its only try: in the logs of
//  three weeks 30 of the 92 rounds did not find the friend list (2), lost it on the way (19), read no friend on it (5) or ended in an error (4).
//  None of them came back, and after 28 of them the app was played for more than ten minutes more.)
bool gifts_due(Host& host, const State& state){
    if (!host.wanted("daily_cycle")){
        return host.wall() - state.gift_last > GIFT_INTERVAL;
    }
    return state.gift_last == 0.0 || (state.gift_fails > 0 && state.gift_fails < GIFT_TRIES && host.wall() - state.gift_failed > GIFT_AGAIN);
}

void gifts(Host& host, State& state){
    const auto failed = [&]{
        if (!host.wanted("daily_cycle")){
            return;                                     //  (the next round comes within the hour anyway)
        }
        state.gift_fails++;
        state.gift_failed = host.wall();
        host.log(state.gift_fails < GIFT_TRIES
            ? QString("gifts: this round did not come off - trying again in %1 min").arg((int)(GIFT_AGAIN / 60))
            : QString("gifts: %1 rounds did not come off - no more gifts for this app in this run").arg(state.gift_fails));
    };
    state.gift_last = host.wall();
    bool done;
    try{
        done = host.gifts_round();
    }catch (const Flow::Interrupted&){
        throw;
    }catch (const std::exception&){                     //  (no picture of the phone, for example: that ends this step)
        failed();
        throw;
    }
    if (done){
        state.gift_fails = 0;
    }else{
        failed();
    }
}

}

double do_map(Host& host, State& state, Brain::Eyes& eyes, const cv::Mat& img){
    reset_encounter(host, state);
    std::optional<Fired> fired = state.rotation.fired;      //  fast looking: a swipe was started right after this picture was taken
    state.rotation.fired.reset();
    if (host.wanted("bag_first") && !state.bag_start.has_value()){     //  first thing of a run (and of each app): room in the bag?
        state.bag_start = host.wall();
        bag_first(host, state);
        return 3;
    }
    if ((host.wanted("gifts_open") || host.wanted("gifts_send")) && gifts_due(host, state)){
        gifts(host, state);
        return 3;
    }
    //  the trainer itself (head and body) is never tapped.  A Pokémon at the trainer's feet is: it is a real wild one when the tap
    //  opens a catch screen; when it does not (your buddy walks there too) that area is left alone for a while.
    const int px = PLAYER_X;
    const int py = PLAYER_Y;
    const bool buddy_walks = host.setting("buddy", false);      //  'My buddy walks along' (off: everything next to the trainer is wild)
    const bool filters = host.setting("sight_filters", false);  //  the sight filters (only in C++): the feet of the trainer, the Rocket "R"

    auto on_trainer = [&](const Detection& o){
        if (filters && std::abs(o.cx - px) < 110 && 40 <= o.cy - py && o.cy - py < 180){
            return true;                                //  (his feet and shadow: no tap there ever opened a catch screen)
        }
        return std::abs(o.cx - px) < 110 && -300 < o.cy - py && o.cy - py < 40;
    };
    auto beside_trainer = [&](int x, int y){
        return std::abs(x - px) < 200 && -300 < y - py && y - py < 260;
    };

    //  At the foot of a PokéStop that any look saw: also of one that stands behind the trainer (it is not opened itself, so scan() drops it), and
    //  of one that only an enlarged look or a look at the new picture found.  Those two count from FOOT_STOP on (the run of 24 December 2026, 11:55:
    //  the trainer himself was a "PokéStop" of 0.21), and not where the look at the whole screen has the same stop: its box is the better one (11:21:
    //  the enlarged one was so much taller that a Sizzlipede in front of the stop stood at its foot).
    auto at_a_foot = [&](int x, int y){
        return std::any_of(eyes.raw.begin(), eyes.raw.end(), [&](const Brain::RawHit& h){
            if (!at_the_foot(x, y, h.found)){
                return false;
            }
            return h.source == 'w' || (h.found.score >= FOOT_STOP && std::none_of(eyes.raw.begin(), eyes.raw.end(), [&](const Brain::RawHit& w){
                return w.source == 'w' && w.found.score >= WHOLE_STOP && w.found.label.find("pokestop") != std::string::npos
                    && std::abs(h.found.cx - w.found.cx) < 130 && std::abs(h.found.cy - w.found.cy) < 200;
            }));
        });
    };
    //  Did the look at the whole screen see this Pokémon clearly?
    auto is_clear = [&](int x, int y){
        return std::any_of(eyes.raw.begin(), eyes.raw.end(), [&](const Brain::RawHit& h){
            return h.source == 'w' && h.found.label == "pokemon" && h.found.score >= CLEAR && std::abs(h.found.cx - x) < CLEAR_REACH && std::abs(h.found.cy - y) < CLEAR_REACH;
        });
    };
    //  Why the place where the "Pokémon" is now, on the newest picture, is not tapped (empty: it is).
    auto left_alone = [&](int x, int y){
        if (!filters){
            return QString();
        }
        if (at_a_foot(x, y)){
            return QString("it is the foot of a PokéStop");
        }
        if (y >= LOW_Y && std::abs(x - px) < LOW_DX){
            return QString("a tap this low hardly ever opens anything (it can when the camera has turned)");
        }
        if (std::abs(x - px) < TRAINER_DX && -300 < y - py && y - py < 40){     //  (scan() leaves him out, but the looks after it can end on him)
            return QString("it is the trainer");
        }
        return QString();
    };

    typedef std::pair<std::vector<Detection>, std::vector<Detection>> Scan;
    std::vector<Detection> weak;                        //  Pokémon that are not sure enough, but would be tapped otherwise (for the vote)
    std::optional<Detection> refused;                   //  the surest one that only its place keeps from a tap (or a vote), and why (for the diary)
    const char* refused_why = "";
    auto scan = [&](bool tiles){
        weak.clear();
        refused.reset();
        Scan out;
        for (const Detection& o : eyes.map_objects(img, tiles)){
            const bool dropped = o.label == "pokemon" ? on_trainer(o) : (std::abs(o.cx - px) < 130 && -280 < o.cy - py && o.cy - py < 160);
            if (!dropped){
                out.first.push_back(o);
            }
        }
        std::vector<Detection> stop_boxes;
        for (const Detection& o : out.first){
            if (stop_like(o.label)){
                stop_boxes.push_back(o);
            }
        }
        auto on_stop = [&](const Detection& o){         //  a "Pokémon" that is really (part of) a stop or gym
            for (const Detection& b : stop_boxes){
                if (std::abs(o.cx - b.cx) < b.w / 2.0 && std::abs(o.cy - b.cy) < b.h / 2.0){
                    return true;
                }
            }
            return false;
        };
        auto wanted = [&](const Detection& o, bool vote){
            if (o.cy >= 1820 || o.cx >= 1400                    //  the buttons on the right / at the bottom
                || on_stop(o) || cooled(host, state, o.cx, o.cy, vote, filters && !vote && is_clear(o.cx, o.cy))
                || (buddy_walks && beside_trainer(o.cx, o.cy) && host.wall() < state.near_until)
                || (filters && rocket_letter(img, o))){
                return false;
            }
            const char* why = !filters ? nullptr : o.cy < FAR_Y ? "too_far" : at_a_foot(o.cx, o.cy) ? "stop_foot" : nullptr;
            if (why == nullptr){
                return true;
            }
            if (!refused.has_value() || o.score > refused->score){
                refused = o;
                refused_why = why;
            }
            return false;
        };
        for (const Detection& o : out.first){
            if (o.label == "pokemon" && o.score >= eyes.th.pokemon && wanted(o, false)){
                out.second.push_back(o);
            }
        }
        //  the weak ones: every look's Pokémon from th.vote on (the whole screen and the enlarged middle), with the same filters
        for (const Brain::RawHit& h : eyes.raw){
            const Detection& o = h.found;
            if (o.label == "pokemon" && o.score >= eyes.th.vote && o.score < eyes.th.pokemon && !on_trainer(o) && wanted(o, true)){
                weak.push_back(o);
            }
        }
        std::stable_sort(weak.begin(), weak.end(), [](const Detection& a, const Detection& b){ return a.score > b.score; });
        return out;
    };

    const double t_det = host.wall();
    Scan seen = scan(false);
    const bool looking = state.catching && host.wanted("catch")      //  not when only spinning stops
        && !(state.storage_full && (host.wanted("daily_cycle") || host.wanted("spin_only_when_full")));
    if (seen.second.empty() && looking){
        //  nothing found: look again, more thoroughly (12 enlarged looks).  Every other camera position is enough: neighbouring views
        //  overlap, and a weak hit (something that might be a Pokémon) is always worth the thorough look.
        //  (sight filters: a small "PokéStop out of reach" can be a Pokémon - a Porygon was seen as one - so then the thorough look too)
        bool small_stop = false;
        for (const Detection& o : seen.first){
            small_stop = small_stop || (filters && o.label == "unable_pokestop" && o.w < 200 && o.h < 220);
        }
        if (eyes.hint || state.rotation.steps % 2 == 0 || small_stop){
            seen = scan(true);
        }
    }
    Sight::Diary* diary = host.sight();
    if (diary != nullptr){
        diary->look(host.wall(), img, eyes.raw, seen.second.empty() && looking && (eyes.hint || state.rotation.steps % 2 == 0));
        if (looking && refused.has_value()){
            diary->event(refused_why, refused->cx, refused->cy, refused->score);
        }
    }
    //  the vote over pictures (only in C++): nothing sure enough, but a weak hit; is it there in every picture?
    std::optional<Brain::Seen> voted;
    if (seen.second.empty() && looking && !weak.empty() && host.setting("sight_vote", false)){
        const Detection cand = weak.front();
        if (undo_rotation(host, state, fired)){         //  the camera was turning already: back first, then look
            fired.reset();
        }
        int yes = 0;
        std::optional<Brain::Seen> last;
        for (int i = 0; i < VOTE_PICTURES; i++){
            if (i > 0){
                host.sleep(VOTE_PAUSE);
            }
            const std::optional<Brain::Seen> one = eyes.vote_look(host.quick_screenshot(), last.has_value() ? last->x : cand.cx,
                                                                  last.has_value() ? last->y : cand.cy, eyes.th.vote);
            if (!one.has_value()){
                break;
            }
            yes++;
            last = one;
        }
        const QString why = yes == VOTE_PICTURES ? left_alone(last->x, last->y) : QString();
        if (yes == VOTE_PICTURES && why.isEmpty()){
            host.log(QString("weak Pokémon on map (%1, %2) [%3] seen in all %4 pictures - tapping it")
                .arg(cand.cx).arg(cand.cy).arg(fixed(cand.score, 2)).arg(VOTE_PICTURES + 1));
            voted = last;
            Detection now = cand;
            now.cx = last->x;
            now.cy = last->y;
            seen.second.push_back(now);
            if (diary != nullptr){
                diary->event("vote_yes", cand.cx, cand.cy, cand.score);
            }
        }else{
            host.log(QString("weak Pokémon on map (%1, %2) [%3] seen in %4 of %5 pictures%6 - left alone")
                .arg(cand.cx).arg(cand.cy).arg(fixed(cand.score, 2)).arg(yes + 1).arg(VOTE_PICTURES + 1)
                .arg(why.isEmpty() ? QString() : ", but " + why));
            state.cooldown.push_back(Cool{cand.cx, cand.cy, host.wall() + GONE_COOLDOWN, why.isEmpty()});
            if (diary != nullptr){
                diary->event("vote_no", cand.cx, cand.cy, cand.score);
            }
        }
    }
    const std::vector<Detection>& objs = seen.first;
    const std::vector<Detection>& pokemon = seen.second;
    state.perf.detect += host.wall() - t_det;
    state.perf.looks += 1;
    std::vector<Detection> rockets;
    for (const Detection& o : objs){
        if (o.label == "rocket_pokestop" && o.score >= 0.4){
            rockets.push_back(o);
        }
    }
    auto rocket_near = [&](const Detection& o){
        for (const Detection& r : rockets){
            if (std::abs(o.cx - r.cx) < 250 && std::abs(o.cy - r.cy) < 350){
                return true;
            }
        }
        return false;
    };
    //  Team GO Rocket at a stop: with "rocket_fight" that stop is opened first (the grunt starts the battle), otherwise left alone.
    const bool fight_rockets = host.wanted("rocket_fight");
    std::vector<Detection> stops;
    if (fight_rockets){
        for (const Detection& r : rockets){
            if (!cooled(host, state, r.cx, r.cy)){
                stops.push_back(r);
            }
        }
    }
    const bool resting = state.stops_rest_until > host.wall();      //  (they take no spin for now: see do_pokestop())
    for (const Detection& o : objs){
        if (!resting && o.label == "pokestop" && o.score >= TH_STOP && (fight_rockets || !rocket_near(o)) && !cooled(host, state, o.cx, o.cy) && !looks_spun(img, o)){
            stops.push_back(o);
        }
    }

    const bool full = box_full_ball(img);
    if (full != state.storage_full){
        state.storage_full = full;
        if (full){
            host.log(QString("POKÉMON STORAGE FULL (gold ball)")
                + (host.wanted("spin_only_when_full") ? " - only spinning PokéStops until there is room again" : ""));
        }else{
            host.log("Pokémon storage has room again - catching re-enabled");
        }
    }
    const bool daily = host.wanted("daily_cycle");
    if (full && (daily || host.wanted("close_when_full")) && host.wall() - state.menu_check_last > MENU_CHECK_INTERVAL){
        state.menu_check_last = host.wall();
        host.check_menu_full();                         //  is the bag full as well?
        host.check_all_full();
        return 2;
    }
    const bool catch_on = state.catching && host.wanted("catch") && !(full && (daily || host.wanted("spin_only_when_full")));
    const bool spin_on = state.spin && host.wanted("spin");
    if (((catch_on && !pokemon.empty()) || (spin_on && !stops.empty())) && undo_rotation(host, state, fired)){
        return 0.3;
    }
    const bool rocket_first = spin_on && !stops.empty() && stops[0].label == "rocket_pokestop";        //  the battles come first, then the catching
    if (catch_on && !pokemon.empty() && !rocket_first){
        state.rotation.steps = 0;                       //  found: stop turning
        const double sc = pokemon[0].score;
        const int x = pokemon[0].cx;
        const int y = pokemon[0].cy;
        const bool clear = !filters || is_clear(x, y);
        const double t_2 = host.wall();
        const cv::Mat img2 = voted.has_value() ? cv::Mat() : host.quick_screenshot();     //  (a weak hit that won the vote was looked at enough)
        state.perf.shot += host.wall() - t_2;
        const std::optional<Brain::Seen> found = voted.has_value() ? voted : eyes.second_look(img2, x, y);
        if (!found.has_value()){
            if (diary != nullptr){
                diary->event("gone", x, y, sc);
            }
            const double best = eyes.second_best;
            host.log(QString("Pokémon on map (%1, %2) [%3] gone at second look (%4) - looking again")
                .arg(x).arg(y).arg(fixed(sc, 2), best != 0.0 ? "best score there now " + fixed(best, 2) : QString("nothing there now")));
            state.cooldown.push_back(Cool{x, y, host.wall() + GONE_COOLDOWN});      //  not the same spot again and again
            cv::Mat dbg = img.clone();                  //  both looks, to see afterwards what it was
            cv::circle(dbg, cv::Point(x, y), 90, cv::Scalar(0, 0, 255), 6);
            host.save_picture("g_look1.png", dbg);
            host.save_picture("g_look2.png", img2);
            return 1;
        }
        const int fx = found->x;                        //  where it is right now
        const int fy = found->y;
        const QString why = left_alone(fx, fy);         //  (the new picture can show a stop that the first one did not)
        if (!why.isEmpty()){
            if (diary != nullptr){
                diary->event("gone", x, y, sc);
            }
            host.log(QString("Pokémon on map (%1, %2) [%3], but %4 - left alone").arg(fx).arg(fy).arg(fixed(sc, 2), why));
            state.cooldown.push_back(Cool{fx, fy, host.wall() + GONE_COOLDOWN});
            return 1;
        }
        const int bw = found->w;
        const int bh = found->h;
        const bool next_to = beside_trainer(fx, fy);
        int tx, ty;
        if (next_to){                                   //  next to the trainer: tap the side of it that is away from him
            tx = fx + (fx < px ? -1 : 1) * (int)(0.12 * bw);
            ty = fy + (int)(0.05 * bh);
        }else{
            tx = fx;
            ty = fy - (int)(TAP_UP * bh);               //  a hovering Pokémon floats above its ground
        }
        host.log(QString("Pokémon on map (%1, %2) [%3]%4 - tapping").arg(fx).arg(fy).arg(fixed(sc, 2), QString(next_to ? " next to the trainer" : "")));
        cv::Mat dbg = (voted.has_value() ? img : img2).clone();
        cv::circle(dbg, cv::Point(tx, ty), 60, cv::Scalar(0, 0, 255), 8);
        host.save_picture("g_pokemon_kaart.png", dbg);
        if (diary != nullptr){
            diary->event("tap", fx, fy, sc);
        }
        host.tap(tx, ty);
        state.cooldown.push_back(Cool{fx, fy, host.wall() + 60, false, !clear});    //  not the same spot again right away
        state.stop_tap.reset();
        state.last_tap.kind = QString("pokemon");
        state.last_tap.xy = Point{fx, fy};
        state.last_tap.near = next_to;
        state.last_tap.clear = clear;
        state.last_tap.alt = std::vector<Point>{Point{fx, fy}, Point{fx, fy + (int)(0.3 * bh)}};
        return 3;
    }
    if (spin_on && !stops.empty()){
        state.rotation.steps = 0;
        const double sc = stops[0].score;
        const int x = stops[0].cx;
        const int y = stops[0].cy;
        host.log(QString("PokéStop on map (%1, %2) [%3] - opening").arg(x).arg(y).arg(fixed(sc, 2))
            + (stops[0].label != "rocket_pokestop" ? QString()
               : filters && !full && state.rocket_rest_failed && host.wall() < state.rocket_rest_until ? QString(" (Team GO Rocket is there: no battle for now)")
               : filters && (full || host.wall() < state.rocket_rest_until) ? QString(" (Team GO Rocket is there: no battle while the storage is full)")
               : QString(" (Team GO Rocket is there: battling it)")));
        state.last_tap.kind = QString("stop");
        state.last_tap.xy = Point{x, y};
        state.stop_tap = Cool{x, y, host.wall()};
        state.rocket_stop = stops[0].label == "rocket_pokestop" || rocket_near(stops[0]);
        host.tap(x, y);
        state.cooldown.push_back(Cool{x, y, host.wall() + 60});
        return AFTER_STOP_TAP;
    }

    //  nothing to do in view: turn the camera a little and look again
    Rotation& rot = state.rotation;
    if (catch_on && ROTATE && rot.steps == 0){          //  a new round: how far round, which way
        rot.turned = 0.0;
        rot.goal = host.uniform(ROTATE_TURN[0], ROTATE_TURN[1]) * 700 / 45;
        rot.dir = host.unit() < ROTATE_REVERSE ? -1 : 1;
        rot.armed.reset();
        fired.reset();
    }
    if (catch_on && ROTATE && (fired.has_value() || rot.turned < rot.goal)){
        rot.steps += 1;
        if (rot.steps == 1){
            const int n = std::max(state.perf.looks, 1);       //  how long did the looks since the last round take?
            const double rest = std::max(state.perf.total - state.perf.shot - state.perf.detect, 0.0);
            QString text = QString("no Pokémon in view - rotating camera (round of %1 degrees, %2)")
                .arg(fixed(rot.goal * 45 / 700, 0), QString(rot.dir < 0 ? "right to left" : "left to right"));
            if (state.perf.looks >= 3){
                text += QString(" (last %1 looks: %2 s each = screenshot %3 s + detection %4 s + other %5 s + camera wait %6 s)")
                    .arg(state.perf.looks)
                    .arg(fixed(state.perf.total / n + state.perf.wait / n, 1), fixed(state.perf.shot / n, 1), fixed(state.perf.detect / n, 1),
                         fixed(rest / n, 1), fixed(state.perf.wait / n, 1));
            }
            host.log(text);
            const double now = host.wall();
            state.perf.looks = 0;
            state.perf.shot = 0.0;
            state.perf.detect = 0.0;
            state.perf.wait = 0.0;
            state.perf.total = -(now - state.perf.t_step.value_or(now));
            host.save_picture("g_map_none.png", img);       //  what the bot saw when it found nothing
        }
        const bool fast = host.setting("fast_look", true);
        if (!fired.has_value()){                        //  first look of a round (or fast looking is off): turn now
            const std::pair<Swipe, double> turn = rotate_swipe(host, rot.dir);
            const Swipe& swipe = turn.first;
            if (!fast){                                 //  the old way: turn, wait, look
                rot.turned += std::abs(swipe.x2 - swipe.x1);
                host.swipe(swipe.x1, swipe.y1, swipe.x2, swipe.y2, swipe.ms);
                state.perf.wait += turn.second;
                return turn.second;
            }
            Fired now;
            now.t = host.wall();
            now.swipe = swipe;
            fired = now;
            host.swipe_async(swipe.x1, swipe.y1, swipe.x2, swipe.y2, swipe.ms);
        }
        rot.turned += std::abs(fired->swipe.x2 - fired->swipe.x1);
        if (rot.turned < rot.goal){                     //  more to come: it starts when the next picture has been taken
            rot.armed = rotate_swipe(host, rot.dir).first;
            rot.armed_at = host.wall();
        }
        //  cooldowns stay: whatever is always at the same screen position (such as something near the player) is not tapped again and
        //  again; real Pokémon move along with the camera.
        double wait = settle_left(host, *fired) + host.uniform(ROTATE_JITTER[0], ROTATE_JITTER[1]);
        if (host.unit() < ROTATE_LONG_PAUSE[0]){        //  now and then a longer look away
            wait += host.uniform(ROTATE_LONG_PAUSE[1], ROTATE_LONG_PAUSE[2]);
        }
        state.perf.wait += wait;
        return wait;                                    //  the camera has to come to rest first
    }
    rot.steps = 0;                                      //  round done: wait a little
    return host.uniform(IDLE_RANGE[0], IDLE_RANGE[1]);
}


//  ---- the stop

double do_pokestop(Host& host, State& state, const cv::Mat& img){
    if (ring_spun(img)){                                //  already spun (purple): just close it
        state.spin_fails = 0;
        host.log("stop already spun - closing");
        host.back();
        return 1.5;
    }
    const bool filters = host.setting("sight_filters", false);
    const double ring_before = ring_share(img);
    //  The ring does not always turn purple all over.  27 December 2026: 5 stops of that day "failed" while the map showed each of them purple a few
    //  seconds later and their items were in the bag; on the picture that was kept of such a stop 0.38 of the ring was purple, the other half blue.
    const auto half_spun = [&](const cv::Mat& shot){
        const double share = ring_share(shot);
        return filters && share > RING_HALF && share > ring_before + RING_ROSE;
    };
    const auto spun = [&](double t_swipe){
        state.spin_fails = 0;
        const QString counted = host.count("stops");
        host.log(QString("stop spun ✔ %1 - spin took %2 s").arg(counted, fixed(host.wall() - t_swipe, 1)));
    };
    const auto no_spin = [&](const QString& what, const cv::Mat& shot){
        host.log(what);
        if (!filters || state.rocket_stop){
            return;
        }
        host.save_picture("g_spin_failed.png", shot);
        state.spin_fails++;
        if (state.spin_fails >= SPIN_FAILS){            //  (still so after the rest: one try, and then the next rest)
            state.stops_rest_until = host.wall() + SPIN_REST;
            host.log(QString("the PokéStops take no spin now (%1 times in a row) - leaving them alone for %2 min").arg(state.spin_fails).arg((int)(SPIN_REST / 60)));
        }
    };
    host.sleep(STOP_LOAD);                              //  let the stop load
    cv::Mat last;
    for (int attempt = 1; attempt < 5; attempt++){
        const double t_swipe = host.wall();
        host.swipe(SPIN_X1, SPIN_Y, SPIN_X2, SPIN_Y, 180);
        host.sleep(SPIN_FIRST_LOOK);
        while (true){                                   //  no fixed wait: look until the ring turns purple
            const cv::Mat shot = host.screenshot();
            last = shot;
            const bool late = host.wall() - t_swipe > SPIN_POLL_UNTIL;
            if (ring_spun(shot) || (late && half_spun(shot))){
                spun(t_swipe);
                host.sleep(STOP_CLOSE_DELAY);
                host.back();
                return 1.5;
            }
            if (bag_full(shot)){
                const QString words = filters ? Nav::reads(host.ocr_lines(shot, PINK_Y[0], PINK_Y[1]), 60) : QString();
                host.back();
                if (filters){
                    //  It is not always the bag: 14 of the 45 clean-ups that this message started in December 2026 found room in it (1284 of 1625 items,
                    //  on 9 December), and on the 26th an app was closed for it.  The other one is 'Try again later', the answer to a second swipe over a
                    //  stop that was just spun.  The main menu says whether the bag is full.
                    host.sleep(2.0);
                    host.bag_to_map();                  //  (a Grunt can come up when his stop closes, 6 December, 22:00: he would get the tap for the menu)
                    state.bag_is_full = !half_spun(shot);           //  (what the message says, for when the main menu is not read)
                    host.check_menu_full();
                    if (!state.bag_is_full && half_spun(shot)){
                        spun(t_swipe);
                        return 1.5;
                    }
                    if (!state.bag_is_full){
                        no_spin(QString("spin refused (the game says '%1', and the bag is not full)").arg(words), shot);
                        return 5;
                    }
                }
                if (may_clean_bag(host, state)){
                    state.bag_cleaned = host.wall();
                    if (filters){
                        host.log("BAG FULL at the PokéStop - cleaning up the bag now");
                    }
                    host.sleep(2.0);
                    if (clean_bag_now(host, state) != 0){
                        state.bag_is_full = false;
                        return 2;
                    }
                }
                host.log(QString("BAG FULL - clean up your bag; skipping stops for %1 min").arg(BAG_FULL_WAIT / 60));
                state.spin = false;
                state.bag_is_full = true;
                host.resume_spin_later();
                host.check_all_full();
                return 3;
            }
            if (late){
                break;
            }
        }
    }
    no_spin(filters
        ? QString("spin failed (%1% of the ring is purple, %2% before the swipes) - closing stop")
            .arg(fixed(100 * ring_share(last), 0), fixed(100 * ring_before, 0))
        : QString("spin failed (too far away?) - closing stop"), last);
    host.back();
    return 5;
}


std::vector<std::pair<QString, std::vector<double>>> map_constants(){
    typedef std::vector<double> V;
    std::vector<std::pair<QString, V>> out;
    out.push_back({"TH_POKEMON", V{Brain::TH_POKEMON}});
    out.push_back({"TH_STOP", V{TH_STOP}});
    out.push_back({"TH_WEAK", V{Brain::TH_WEAK}});
    out.push_back({"TH_TILE", V{Brain::TH_TILE}});
    out.push_back({"ZOOM_BOX", V{(double)Brain::ZOOM_X0, (double)Brain::ZOOM_Y0, (double)Brain::ZOOM_X1, (double)Brain::ZOOM_Y1}});
    out.push_back({"TILE", V{(double)Brain::TILE}});
    out.push_back({"TILE_X", V(Brain::TILE_X, Brain::TILE_X + 4)});
    out.push_back({"TILE_Y", V(Brain::TILE_Y, Brain::TILE_Y + 3)});
    out.push_back({"GONE_COOLDOWN", V{GONE_COOLDOWN}});
    out.push_back({"TAP_UP", V{TAP_UP}});
    out.push_back({"ROTATE", V{(double)ROTATE}});
    out.push_back({"ROTATE_TURN", V(ROTATE_TURN, ROTATE_TURN + 2)});
    out.push_back({"ROTATE_REVERSE", V{ROTATE_REVERSE}});
    out.push_back({"ROTATE_LEN", V(ROTATE_LEN, ROTATE_LEN + 2)});
    out.push_back({"ROTATE_Y", V(ROTATE_Y, ROTATE_Y + 2)});
    out.push_back({"ROTATE_DRIFT", V{ROTATE_DRIFT}});
    out.push_back({"ROTATE_SPEED", V(ROTATE_SPEED, ROTATE_SPEED + 2)});
    out.push_back({"ROTATE_PAUSE", V(ROTATE_PAUSE, ROTATE_PAUSE + 2)});
    out.push_back({"ROTATE_LONG_PAUSE", V(ROTATE_LONG_PAUSE, ROTATE_LONG_PAUSE + 3)});
    out.push_back({"ROTATE_LAG", V{ROTATE_LAG}});
    out.push_back({"ROTATE_REST", V{ROTATE_REST}});
    out.push_back({"SHOT_LAG", V{SHOT_LAG}});
    out.push_back({"ROTATE_JITTER", V(ROTATE_JITTER, ROTATE_JITTER + 2)});
    out.push_back({"IDLE_RANGE", V(IDLE_RANGE, IDLE_RANGE + 2)});
    out.push_back({"GIFT_INTERVAL", V{GIFT_INTERVAL}});
    out.push_back({"MENU_CHECK_INTERVAL", V{MENU_CHECK_INTERVAL}});
    out.push_back({"STOP_LOAD", V{STOP_LOAD}});
    out.push_back({"SPIN_FIRST_LOOK", V{SPIN_FIRST_LOOK}});
    out.push_back({"SPIN_POLL_UNTIL", V{SPIN_POLL_UNTIL}});
    out.push_back({"STOP_CLOSE_DELAY", V{STOP_CLOSE_DELAY}});
    out.push_back({"AFTER_STOP_TAP", V{AFTER_STOP_TAP}});
    out.push_back({"BAG_CLEAN_EVERY", V{BAG_CLEAN_EVERY}});
    out.push_back({"S.PLAYER", V{(double)PLAYER_X, (double)PLAYER_Y}});
    out.push_back({"S.SPIN_X1", V{(double)SPIN_X1}});
    out.push_back({"S.SPIN_X2", V{(double)SPIN_X2}});
    out.push_back({"S.SPIN_Y", V{(double)SPIN_Y}});
    out.push_back({"S.BAG_FULL_WAIT", V{(double)BAG_FULL_WAIT}});
    out.push_back({"S.RING_CENTER", V{(double)RING_CENTER_X, (double)RING_CENTER_Y}});
    out.push_back({"S.RING_R", V{(double)RING_R_LOW, (double)RING_R_HIGH}});
    return out;
}


}
}
}
}

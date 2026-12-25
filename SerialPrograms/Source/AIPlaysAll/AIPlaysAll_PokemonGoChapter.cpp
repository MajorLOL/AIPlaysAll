/*  AIPlaysAll Pokemon GO Chapter (one part of the bot on its own)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See AIPlaysAll_PokemonGoChapter.h.  What run_chapter() of the Python code does is followed line by line.
 *
 */

#include <algorithm>
#include <exception>
#include <functional>
#include <opencv2/imgproc.hpp>
#include "AIPlaysAll_PokemonGoChapter.h"
#include "AIPlaysAll_PokemonGoFlow.h"
#include "AIPlaysAll_PokemonGoPhone.h"
#include "AIPlaysAll_PokemonGoRocketFight.h"
#include "AIPlaysAll_PokemonGoTeams.h"
#include "AIPlaysAll_PokemonGoThrow.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Chapter{

namespace{

//  (chapters.py: the ones that the C++ bot has.)
const std::vector<Info> CHAPTERS{
    {"screen",       "What the bot sees",                    "Any screen"},
    {"video",        "Live video",                           "Any screen"},
    {"look",         "Looking: video against screenshots",   "The map"},
    {"checks",       "All checks without taps",              "Any screen (the map for the last one)"},
    {"play",         "Normal play for 3 minutes",            "The map"},
    {"rocket",       "Rocket battle",                        "A grunt or leader talking, at the stop"},
    {"rocket_fight", "The Rocket fight on the screen",       "A Rocket fight that is going on"},
    {"catch",        "Catch this Pokémon",                   "An encounter"},
    {"throw",        "One throw",                            "An encounter"},
    {"bag",          "Clean up the bag",                     "The map"},
    {"quests",       "Claim GO Pass rewards",                "The map"},
    {"storage",      "Pokémon storage: look",                "The map"},
    {"gifts",        "Gifts",                                "The map"},
};

//  '{x:.2f}' of Python.
QString two(double value){
    return QString::number(value, 'f', 2);
}

//  What the part says when it did not do what it is for: it has not been on the screen it needs, or something went wrong.
Result screen_chapter(Bot::PhoneBot& bot){
    const cv::Mat img = bot.screenshot();
    const std::pair<QString, double> seen = bot.screen_class(img);
    cv::Mat marked = img.clone();
    const std::vector<Models::Detection> found = seen.first == "mapScreen" ? bot.map_objects(img) : bot.encounter_objects(img);
    for (const Models::Detection& one : found){
        const QString label = QString::fromStdString(one.label);
        bot.log(QString("  %1 [%2] at (%3, %4) %5x%6").arg(label, two(one.score)).arg(one.cx).arg(one.cy).arg(one.w).arg(one.h));
        cv::rectangle(marked, cv::Point(one.cx - one.w / 2, one.cy - one.h / 2), cv::Point(one.cx + one.w / 2, one.cy + one.h / 2), cv::Scalar(0, 0, 255), 5);
        cv::putText(marked, (label + " " + two(one.score)).toStdString(), cv::Point(one.cx - one.w / 2, one.cy - one.h / 2 - 10),
                    cv::FONT_HERSHEY_SIMPLEX, 1.4, cv::Scalar(0, 0, 255), 3);
    }
    bot.save_picture("g_test.png", marked);
    Result result;
    result.ok = true;
    result.how = QString("screen %1 [%2], %3 things found (g_test.png)").arg(seen.first, two(seen.second)).arg(found.size());
    return result;
}

//  stream_test() of gamebot.py: the live video of the phone for 8 seconds, as in a battle; how many pictures came.  No taps.
Result video_chapter(Bot::PhoneBot& bot){
    Result result;
    Phone::AgentHost& phone = bot.phone();
    //  (a video of its own, as stream_test() starts one: the count starts at 0)
    if (Phone::AgentStream* old = phone.live_stream()){
        old->close();
    }
    Phone::AgentStream* stream = phone.live_stream();
    if (stream == nullptr){
        bot.log("streamtest: the live video could not be started (the option 'Look with the live video of the phone' is off, or see the line above)");
        result.how = "the live video did not work (see the lines above)";
        return result;
    }
    const double t0 = Phone::now_seconds();
    double first = -1;
    long long seq = -1;
    cv::Mat last;
    while (Phone::now_seconds() - t0 < VIDEO_SECONDS && !bot.stop()){
        long long got_seq = -1;
        double when = 0;
        cv::Mat picture;
        if (!stream->wait_picture(seq, 1.0, got_seq, when, picture)){
            if (!stream->healthy() && !stream->starting()){
                break;
            }
            continue;
        }
        seq = got_seq;
        if (first < 0){
            first = std::max(0.0, when - t0);
        }
        last = picture;
    }
    const long long n = stream->frames();
    if (last.empty()){
        bot.log(QString("streamtest: NO pictures in %1 s: %2").arg((int)VIDEO_SECONDS).arg(stream->describe()));
        stream->close();
        result.how = "the live video did not work (see the lines above)";
        return result;
    }
    bot.log(QString("streamtest: %1 pictures in %2 s (%3 per second), the first after %4 s, size %5x%6")
        .arg(n).arg((int)VIDEO_SECONDS).arg(QString::number(n / VIDEO_SECONDS, 'f', 1)).arg(QString::number(first, 'f', 1))
        .arg(last.cols).arg(last.rows));
    bot.save_picture("g_stream.png", last);
    bot.log("streamtest: picture saved as g_stream.png; " + stream->describe());
    stream->close();
    result.ok = true;
    result.how = "the live video works";
    return result;
}

//  The part 'look' of run_chapter(): ten pictures of the live video and three screenshots, how long each took and what the bot finds on
//  the map in both.  No taps.
Result look_chapter(Bot::PhoneBot& bot){
    struct Timed{
        cv::Mat img;
        double seconds;
    };
    const auto timed = [&](const std::function<cv::Mat()>& take){
        const double t = Phone::now_seconds();
        cv::Mat img = take();
        return Timed{img, Phone::now_seconds() - t};
    };
    std::vector<Timed> videos;
    for (int c = 0; c < 10; c++){
        videos.push_back(timed([&]{ return bot.quick_screenshot(); }));
    }
    const bool live_ok = bot.quick_live();
    std::vector<Timed> shots;
    for (int c = 0; c < 3; c++){
        shots.push_back(timed([&]{ return bot.screenshot(); }));
    }
    double t = Phone::now_seconds();
    const std::vector<Models::Detection> found_video = live_ok ? bot.map_objects(videos.back().img) : std::vector<Models::Detection>();
    const double t_detect = Phone::now_seconds() - t;
    const std::vector<Models::Detection> found_shot = bot.map_objects(shots.back().img);
    if (live_ok){
        bot.save_picture("g_look_video.png", videos.back().img);
    }
    bot.save_picture("g_look_shot.png", shots.back().img);
    const auto names = [](const std::vector<Models::Detection>& found){
        QStringList list;
        for (size_t c = 0; c < found.size() && c < 6; c++){
            list << QString::fromStdString(found[c].label) + " " + two(found[c].score);
        }
        return list.isEmpty() ? QString("nothing") : list.join(", ");
    };
    const auto average = [](const std::vector<Timed>& list){
        double sum = 0;
        for (const Timed& one : list){
            sum += one.seconds;
        }
        return sum / (double)list.size();
    };
    bot.log(QString("TEST look: screenshots %1 s each, finds: %2").arg(two(average(shots)), names(found_shot)));
    Result result;
    if (live_ok){
        bot.log(QString("TEST look: live video %1 s a picture, finds: %2 (detection %3 s; g_look_video.png and g_look_shot.png)")
            .arg(two(average(videos)), names(found_video), two(t_detect)));
        result.ok = true;
        result.how = QString("live video %1 s a picture, screenshot %2 s").arg(two(average(videos)), two(average(shots)));
    }else{
        result.how = QString("the live video does not run (option 'Look with the live video of the phone' off, or see the lines above) - screenshot %1 s")
            .arg(two(average(shots)));
    }
    return result;
}

Result throw_chapter(Bot::PhoneBot& bot){
    Result result;
    const QString name = bot.screen_class(bot.quick_screenshot()).first;
    if (name != "encounterScreen" || !Throw::ball_ready(bot.screenshot())){
        result.how = "no ball ready on an encounter screen (" + name + ")";
        return result;
    }
    std::optional<bool> hit;
    const double released = bot.throw_ball(hit);
    result.ok = released != 0.0;
    result.how = QString("thrown - ") + (hit.has_value() ? (*hit ? "a clear hit" : "not a clear hit") : "where it came down was not seen") + " (see the lines above)";
    return result;
}

Result catch_chapter(Bot::PhoneBot& bot){
    Result result;
    const QString name = bot.screen_class(bot.screenshot()).first;
    if (name != "encounterScreen"){
        result.how = "no encounter on the screen (" + name + ")";
        return result;
    }
    const int steps = chapter_steps(bot, CATCH_SECONDS, true);
    result.ok = true;
    result.how = QString("%1 steps until the map").arg(steps);
    return result;
}

Result rocket_chapter(Bot::PhoneBot& bot){
    Result result;
    const QString res = bot.rocket_battle();
    if (res == "catch"){
        const int steps = chapter_steps(bot, CATCH_SECONDS, true);
        result.how = QString("fought, then %1 steps to catch the Shadow Pokémon").arg(steps);
    }else{
        result.how = res == "map" ? QString("back on the map") : res == "full" ? QString("the Pokémon storage is full: the game refuses the battle") : QString("the battle did not go through (see the lines above)");
    }
    result.ok = res == "map" || res == "catch";
    return result;
}

}


const std::vector<Info>& available(){
    return CHAPTERS;
}

const Info* find(const QString& key){
    for (const Info& one : CHAPTERS){
        if (key == QLatin1String(one.key)){
            return &one;
        }
    }
    return nullptr;
}

QString keys(){
    QStringList list;
    for (const Info& one : CHAPTERS){
        list << QString::fromLatin1(one.key);
    }
    return list.join(", ");
}


int chapter_steps(Bot::PhoneBot& bot, double seconds, bool until_map){
    const double t_end = bot.wall() + seconds;
    int steps = 0;
    while (bot.wall() < t_end && !bot.stop()){
        if (until_map && steps > 0){
            if (bot.screen_class(bot.screenshot()).first == "mapScreen"){
                break;
            }
        }
        double wait = 0.0;
        try{
            bot.timers();
            wait = Step::step(bot, bot.map_state(), bot.step_state());
        }catch (const Flow::Interrupted&){
            throw;
        }catch (const std::exception& e){
            bot.log(QString("error: ") + QString::fromUtf8(e.what()));
            wait = 5;
        }
        steps++;
        bot.sleep(std::min(wait, std::max(0.0, t_end - bot.wall())));
    }
    return steps;
}


Result run(Bot::PhoneBot& bot, const QString& key){
    const Info* info = find(key);
    Result result;
    if (info == nullptr){
        bot.log(QString("TEST %1: no such test - there are: %2").arg(key, keys()));
        result.how = "no such test";
        return result;
    }
    bot.log(QString("TEST %1: started - %2 (start screen: %3)").arg(key, QString::fromUtf8(info->title), QString::fromUtf8(info->start)));
    if (key == "checks"){
        //  What the bot sees, the live video and looking, one after the other, each as a part of its own (its own lines, its own start).
        QStringList how;
        int done = 0;
        bool all = true;
        for (const char* part : {"screen", "video", "look"}){
            if (bot.stop()){
                break;
            }
            const bool ok = run(bot, QString::fromLatin1(part)).ok;
            done++;
            all = all && ok;
            how << QString::fromUtf8(find(QString::fromLatin1(part))->title) + (ok ? " done" : " FAILED");
        }
        result.ok = done == 3 && all;
        result.how = how.join(", ");
        bot.log(QString("TEST %1: %2 - %3").arg(key, result.ok ? "done" : "failed", result.how));
        return result;
    }
    //  (The display size that this part changed is put back when it ends, however it ends.)
    bool started = false;
    try{
        bot.layout_start();
        started = true;
        try{
            bot.save_picture("g_test_start.png", bot.screenshot());
        }catch (const Flow::Interrupted&){
            throw;
        }catch (const std::exception& e){
            bot.log(QString("TEST %1: no screenshot (%2)").arg(key, QString::fromUtf8(e.what())));
        }
        if (key == "screen"){
            result = screen_chapter(bot);
        }else if (key == "video"){
            result = video_chapter(bot);
        }else if (key == "look"){
            result = look_chapter(bot);
        }else if (key == "play"){
            bot.map_state().gift_last = bot.wall();         //  (the gifts have a test of their own: not the first minute of this one)
            const int steps = chapter_steps(bot, PLAY_SECONDS, false);
            result.ok = true;
            result.how = QString("%1 steps in %2 minutes").arg(steps).arg((int)(PLAY_SECONDS / 60));
        }else if (key == "throw"){
            result = throw_chapter(bot);
        }else if (key == "catch"){
            result = catch_chapter(bot);
        }else if (key == "rocket"){
            result = rocket_chapter(bot);
        }else if (key == "rocket_fight"){
            const int seconds = RocketFight::rocket_fight(bot);
            result.ok = true;
            result.how = QString("the fight took %1 s").arg(seconds);
        }else if (key == "bag"){
            const int gone = bot.clean_bag();
            result.ok = true;
            result.how = QString("%1 kinds of items discarded").arg(gone);
        }else if (key == "quests"){
            const QString res = bot.claim_quests();
            result.ok = res != "failed";
            result.how = res;
        }else if (key == "storage"){
            const Teams::StorageLook res = Teams::storage_look(bot);
            result.ok = res.ok;
            result.how = !res.ok ? res.why
                : (res.used.has_value() ? QString("searched; %1 of %2 places used").arg(*res.used).arg(res.max.value_or(0)) : QString("searched"))
                    + " - see debug/g_storage_result.png";
        }else if (key == "gifts"){
            result.ok = bot.gifts_round();
            result.how = result.ok ? "round over (see the gift lines above)" : "the round did not come off (see the gift lines above)";
        }
    }catch (const Flow::Interrupted&){
        result.ok = false;
        result.how = "stopped";
    }catch (const std::exception& e){
        bot.log(QString("TEST %1: error %2").arg(key, QString::fromUtf8(e.what())));
        result.ok = false;
        result.how = QString("error ") + QString::fromUtf8(e.what());
    }
    if (started){
        try{
            bot.save_picture("g_test_end.png", bot.screenshot());
        }catch (const std::exception&){
        }
    }
    try{
        bot.layout_end();
    }catch (const std::exception&){
    }
    bot.log(QString("TEST %1: %2 - %3").arg(key, result.ok ? "done" : "failed", result.how));
    return result;
}


}
}
}
}

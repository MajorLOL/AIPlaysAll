/*  AIPlaysAll Wait Times
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <cmath>
#include <ctime>
#include <map>
#include <mutex>
#include <thread>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Time.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/Hardware/Hardware.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoSession.h"
#include "CommonFramework/VideoPipeline/Backends/VideoFrameQt.h"
#include "AIPlaysAll_WaitTimes.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

//  The factor of the hardware and of a game stay within these.
const double MAX_HARDWARE_FACTOR = 2.0;
const double MAX_FACTOR = 3.0;
//  A wait that used more of its timeout than this raises the factor.
const double CLOSE_PART = 0.7;
//  What the game alone (the waits) can raise the factor to: a wait that
//  needed all of its timeout, with 30% to spare. A wait can last as long as
//  the factor allows, so a wait that saw its thing later than written says
//  nothing about how much later the game would be: something that came
//  late (a look whether a wild battle comes after a door, which saw the
//  town as a text box after 21 s) raised the factor to what it used, the
//  next run waited longer still, and so on (AutoStory x1.43 on 5 December,
//  x2.29 and x3.00 on 7 December 2026, with the hardware at x1.00). More
//  than this: the hardware (up to x2) or the setting "Wait times".
const double MAX_LEARNED = 1.0 / CLOSE_PART;
//  A run with at least this many waits says enough by itself: what it
//  needed is kept as it is (also lower than before).
const size_t WAITS_TO_DECIDE = 30;
//  Shorter timeouts are left out of what is learned: they are a look
//  whether something is there, not a wait for it.
const std::chrono::milliseconds SHORTEST_LEARNED(400);

const char* const FILE_NAME = "AIPlaysAll-WaitTimes.json";


//  What runs now. One program at a time is the usual case; with more, the
//  last one that started sets the factor, and it is 1 again when none runs.
struct RunState{
    std::mutex lock;
    int programs = 0;
    double hardware = 1.0;
    double learned = 1.0;       //  Of the program that started last.
    double fixed = 0;           //  > 0: the setting has a fixed factor.
    //  For what is kept at the end.
    size_t waits = 0;
    size_t close = 0;
    double most_used = 0;
    double needed = 1.0;        //  The most that a wait of this run needed.
};
RunState& state(){
    static RunState state;
    return state;
}
std::atomic<double>& current_factor(){
    static std::atomic<double> factor(1.0);
    return factor;
}

double clamp(double x, double low, double high){
    return std::max(low, std::min(high, x));
}

void update_factor_locked(RunState& run){
    double factor = 1.0;
    if (run.programs > 0){
        factor = run.fixed > 0
            ? run.fixed
            : clamp(std::max(run.hardware, run.learned), 1.0, MAX_FACTOR);
    }
    current_factor().store(factor, std::memory_order_relaxed);
}

std::string number(double x, int decimals = 0){
    char text[32];
    snprintf(text, sizeof(text), "%.*f", decimals, x);
    return text;
}

std::string today(){
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char text[24] = {};
    std::strftime(text, sizeof(text), "%Y-%m-%d %H:%M", &local);
    return text;
}

std::string file_path(){
    return SETTINGS_PATH() + FILE_NAME;
}
JsonObject read_file(){
    //  Not there before the first run: no FileException (it went to stderr
    //  as an error in each first run's log, build 158).
    try{
        if (!Filesystem::exists(Filesystem::Path(file_path()))){
            return JsonObject();
        }
    }catch (...){}
    try{
        JsonValue json = load_json_file(file_path());
        JsonObject* object = json.to_object();
        if (object != nullptr){
            return std::move(*object);
        }
    }catch (...){}
    return JsonObject();
}
void write_file(JsonObject&& object){
    try{
        JsonValue(std::move(object)).dump(file_path());
    }catch (...){}
}

double middle(std::vector<double> values){
    if (values.empty()){
        return 0;
    }
    std::sort(values.begin(), values.end());
    return values[values.size() / 2];
}


//  One frame that the source handed on: when (ms from the start of the
//  measurement) and its own time in the stream (QVideoFrame::startTime(),
//  -1 when the driver gives none).
struct FrameSeen{
    double ms;
    int64_t start;
};

//  The frames a second that the card really sends, from the frames handed on
//  while it was measured. The count of the session (fps_source()) counts each
//  call: a frame handed on twice counts twice (build 160 logged 250 and 295
//  fps for an HD60 X set to 120). Here a frame counts once:
//  -   one with the same or an older time in the stream as the last one
//      counted is the same picture again;
//  -   without a time in the stream, one that comes less than half a frame
//      after the last one counted (at the fps the card is set to) is too.
//  And it is never more than the card is set to ("nominal", 0: not known).
double unique_frames_a_second(const std::vector<FrameSeen>& frames, double nominal){
    const double shortest = nominal > 0 ? 500.0 / nominal : 2.0;
    size_t count = 0;
    double first = 0;
    FrameSeen last{0, -1};
    for (const FrameSeen& frame : frames){
        if (count > 0){
            if (frame.start >= 0 && last.start >= 0){
                if (frame.start <= last.start){
                    continue;
                }
            }else if (frame.ms - last.ms < shortest){
                continue;
            }
        }else{
            first = frame.ms;
        }
        last = frame;
        count++;
    }
    if (count < 3 || last.ms <= first){
        return 0;
    }
    const double fps = (double)(count - 1) * 1000.0 / (last.ms - first);
    return nominal > 0 ? std::min(fps, nominal) : fps;
}

//  Keeps the frames the source hands on while the hardware is measured.
class FrameCounter : public VideoFrameListener{
public:
    FrameCounter(VideoFeed& video)
        : m_video(video)
        , m_origin(current_time())
    {
        m_video.add_frame_listener(*this);
    }
    ~FrameCounter(){
        m_video.remove_frame_listener(*this);
    }
    FrameCounter(const FrameCounter&) = delete;
    void operator=(const FrameCounter&) = delete;

    virtual void on_frame(std::shared_ptr<const VideoFrame> frame) override{
        if (!frame){
            return;
        }
        FrameSeen seen;
        seen.ms = std::chrono::duration<double, std::milli>(frame->timestamp - m_origin).count();
        const QVideoFrame* qt_frame = to_QVideoFrame(*frame);
        seen.start = qt_frame == nullptr ? -1 : qt_frame->startTime();
        std::lock_guard<std::mutex> lg(m_lock);
        if (m_frames.size() < 4000){
            m_frames.push_back(seen);
        }
    }
    std::vector<FrameSeen> frames(){
        std::lock_guard<std::mutex> lg(m_lock);
        return m_frames;
    }

private:
    VideoFeed& m_video;
    const WallClock m_origin;
    std::mutex m_lock;
    std::vector<FrameSeen> m_frames;
};

//  The frames a second the card is set to (0: not known).
double nominal_fps(VideoFeed& video){
    try{
        VideoSession* session = dynamic_cast<VideoSession*>(&video);
        if (session != nullptr){
            Resolution resolution;
            VideoFormat format = VideoFormat::OTHER;
            FramesPerSecond fps = 0;
            session->current_stream_format(resolution, format, fps);
            return (double)fps;
        }
    }catch (...){}
    return 0;
}


#ifdef _WIN32
uint64_t file_time(const FILETIME& time){
    return ((uint64_t)time.dwHighDateTime << 32) | time.dwLowDateTime;
}
struct CpuTimes{
    uint64_t idle = 0;
    uint64_t total = 0;
    bool known = false;
};
CpuTimes cpu_times(){
    CpuTimes times;
    FILETIME idle, kernel, user;
    if (GetSystemTimes(&idle, &kernel, &user)){
        times.idle = file_time(idle);
        //  The kernel's time has the idle time in it.
        times.total = file_time(kernel) + file_time(user);
        times.known = true;
    }
    return times;
}
#endif


HardwareMeasurement measure(VideoFeed& video){
    HardwareMeasurement measured;
    try{
        ProcessorSpecs specs = get_processor_specs();
        measured.cpu = specs.name;
        measured.threads = specs.threads;
    }catch (...){}

#ifdef _WIN32
    const CpuTimes before = cpu_times();
#endif
    std::vector<double> convert, age;
    FrameCounter counter(video);
    const WallClock limit = current_time() + std::chrono::milliseconds(1500);
    for (int c = 0; c < 8 && current_time() < limit; c++){
        //  A new frame each time: at 30 frames a second one comes every 33 ms.
        std::this_thread::sleep_for(std::chrono::milliseconds(45));
        const WallClock start = current_time();
        VideoSnapshot snapshot = video.snapshot_latest_blocking();
        const WallClock done = current_time();
        if (!snapshot){
            continue;
        }
        measured.picture = true;
        measured.width = (int)snapshot->width();
        measured.height = (int)snapshot->height();
        convert.push_back(std::chrono::duration<double, std::milli>(done - start).count());
        if (snapshot.timestamp != WallClock::min() && snapshot.timestamp <= done){
            age.push_back(std::chrono::duration<double, std::milli>(done - snapshot.timestamp).count());
        }
    }
    const std::vector<FrameSeen> frames = counter.frames();
#ifdef _WIN32
    const CpuTimes after = cpu_times();
    if (before.known && after.known && after.total > before.total){
        const double total = (double)(after.total - before.total);
        const double idle = (double)(after.idle - before.idle);
        measured.cpu_busy = clamp(100.0 * (1.0 - idle / total), 0, 100);
    }
#endif
    measured.convert_ms = middle(convert);
    measured.age_ms = middle(age);
    measured.fps_nominal = nominal_fps(video);
    measured.fps = unique_frames_a_second(frames, measured.fps_nominal);
    if (measured.fps <= 0){
        //  Too few frames in the time measured: the count of the session,
        //  never above what the card is set to.
        try{
            measured.fps = video.fps_source();
        }catch (...){}
        if (measured.fps_nominal > 0){
            measured.fps = std::min(measured.fps, measured.fps_nominal);
        }
    }
    return measured;
}

JsonObject measurement_json(const HardwareMeasurement& measured, double factor, const std::string& program){
    JsonObject json;
    json["date"] = today();
    json["program"] = program;
    json["picture"] = measured.picture;
    json["cpu"] = measured.cpu;
    json["threads"] = (int64_t)measured.threads;
    json["fps"] = std::round(measured.fps * 10) / 10;
    json["fps_nominal"] = std::round(measured.fps_nominal);
    json["width"] = (int64_t)measured.width;
    json["height"] = (int64_t)measured.height;
    json["convert_ms"] = std::round(measured.convert_ms * 10) / 10;
    json["age_ms"] = std::round(measured.age_ms);
    json["cpu_busy"] = std::round(measured.cpu_busy);
    json["factor"] = std::round(factor * 100) / 100;
    JsonArray advice;
    for (const std::string& code : hardware_advice(measured)){
        advice.push_back(code);
    }
    json["advice"] = std::move(advice);
    return json;
}

std::string console_slug(){
    try{
        const auto& option = GlobalSettings::instance().GAME_CONSOLE;
        const EnumEntry* entry = option.database().find(option.current_value());
        if (entry != nullptr){
            return entry->slug;
        }
    }catch (...){}
    return "none";
}

}   //  namespace



namespace{
//  A timeout times a factor. Apart from the factor of the run, so the
//  self-test can check it while a program runs (build 0.3.0.38: the check
//  of wait_timeout() itself failed in an installation where AutoStory ran).
std::chrono::milliseconds scaled_timeout(std::chrono::milliseconds timeout, double factor){
    //  (A day or more is a wait without an end: left as it is.)
    if (!(factor > 1.0) || timeout.count() <= 0 || timeout >= std::chrono::hours(24)){
        return timeout;
    }
    return std::chrono::milliseconds((int64_t)std::ceil((double)timeout.count() * factor));
}
}
std::chrono::milliseconds wait_timeout(std::chrono::milliseconds timeout){
    return scaled_timeout(timeout, current_factor().load(std::memory_order_relaxed));
}
double wait_factor(){
    return current_factor().load(std::memory_order_relaxed);
}

double factor_for_wait(double used_part){
    if (!(used_part > CLOSE_PART)){
        return 1.0;
    }
    return clamp(used_part / CLOSE_PART, 1.0, MAX_LEARNED);
}

void wait_ended(std::chrono::milliseconds timeout, std::chrono::milliseconds took){
    if (timeout < SHORTEST_LEARNED){
        return;
    }
    RunState& run = state();
    std::lock_guard<std::mutex> lg(run.lock);
    if (run.programs <= 0){
        return;
    }
    const double used = (double)took.count() / (double)timeout.count();
    run.waits++;
    run.most_used = std::max(run.most_used, used);
    const double needed = factor_for_wait(used);
    if (needed > 1.0){
        run.close++;
        run.needed = std::max(run.needed, needed);
        if (needed > run.learned){
            run.learned = needed;
            update_factor_locked(run);
        }
    }
}


double hardware_factor(const HardwareMeasurement& measured){
    if (!measured.picture){
        return 1.0;
    }
    double factor = 1.0;
    //  A picture that comes late: everything that is looked for is seen later.
    factor += clamp((measured.age_ms - 60) / 300, 0, 0.5);
    //  A slow conversion: the looks of the program come further apart.
    factor += clamp((measured.convert_ms - 15) / 60, 0, 0.5);
    if (measured.fps > 0 && measured.fps < 25){
        factor += 0.25;
    }
    if (measured.cpu_busy > 85){
        factor += 0.25;
    }
    if (measured.threads > 0 && measured.threads <= 4){
        factor += 0.1;
    }
    return clamp(factor, 1.0, MAX_HARDWARE_FACTOR);
}

std::vector<std::string> hardware_advice(const HardwareMeasurement& measured){
    std::vector<std::string> advice;
    if (!measured.picture){
        advice.emplace_back("no_picture");
        return advice;
    }
    if (measured.height > 1080){
        advice.emplace_back("above_1080p");
    }
    //  120 frames a second is twice the work for each second, and no console
    //  sends more than 60: only worth it on a computer that has time to spare.
    if (measured.fps > 65 && measured.convert_ms > 15){
        advice.emplace_back("fps_high");
    }
    if (measured.fps > 0 && measured.fps < 25){
        advice.emplace_back("low_fps");
    }
    if (measured.convert_ms > 25){
        advice.emplace_back("slow_convert");
    }
    if (measured.age_ms > 150){
        advice.emplace_back("late_picture");
    }
    if (measured.cpu_busy > 85){
        advice.emplace_back("cpu_busy");
    }
    return advice;
}

std::string hardware_advice_text(const std::string& code, const HardwareMeasurement& measured){
    if (code == "no_picture"){
        return "No picture came from the capture card: choose it under the video (the program waits as written).";
    }
    if (code == "above_1080p"){
        return "The picture is " + std::to_string(measured.width) + "x" + std::to_string(measured.height) +
            ": set the capture card to 1080p under the video. The programs read 1080p, a larger picture is only more work.";
    }
    if (code == "fps_high"){
        return "The capture card sends " + number(measured.fps) + " frames a second and this computer needs " +
            number(measured.convert_ms) + " ms for each: set it to 1080p60 under the video (60 is enough for every console), that is half the work.";
    }
    if (code == "low_fps"){
        return "The capture card sends only " + number(measured.fps) +
            " frames a second: put it in a USB 3 port (blue), or a lower resolution under the video.";
    }
    if (code == "slow_convert"){
        return "This computer needs " + number(measured.convert_ms) +
            " ms to convert a picture: close the preview in OBS and other programs that use the card or the processor.";
    }
    if (code == "late_picture"){
        return "The picture is " + number(measured.age_ms) +
            " ms old when the program can use it: a capture card without passthrough delay, 60 frames a second, and fewer programs on the computer help.";
    }
    if (code == "cpu_busy"){
        return "The processor was " + number(measured.cpu_busy) +
            "% busy: close what is not needed (a browser with video, a game, OBS's preview).";
    }
    return code;
}



ProgramWaitTimes::ProgramWaitTimes(Logger& logger, const std::string& program_id, VideoFeed* video)
    : m_logger(logger)
{
    try{
        GlobalSettings& settings = GlobalSettings::instance();
        const WaitTimesMode mode = settings.WAIT_TIMES;
        double fixed = 0;
        switch (mode){
        case WaitTimesMode::AS_WRITTEN: fixed = 1.0; break;
        case WaitTimesMode::X1_5:       fixed = 1.5; break;
        case WaitTimesMode::X2:         fixed = 2.0; break;
        case WaitTimesMode::X3:         fixed = 3.0; break;
        default: break;
        }

        m_key = program_id + "|" + console_slug();
        JsonObject saved = read_file();

        double hardware = 1.0;
        if (fixed == 0 && video != nullptr){
            const HardwareMeasurement measured = measure(*video);
            hardware = hardware_factor(measured);
            std::string line = "Wait times, this computer: ";
            if (measured.picture){
                line += "picture " + std::to_string(measured.width) + "x" + std::to_string(measured.height) +
                    " at " + number(measured.fps) + " fps" +
                    (measured.fps_nominal > 0 ? " (card set to " + number(measured.fps_nominal) + ")" : std::string()) + ", " + number(measured.convert_ms) + " ms to get, " +
                    number(measured.age_ms) + " ms old when used";
            }else{
                line += "no picture";
            }
            if (!measured.cpu.empty()){
                line += "; " + measured.cpu;
                if (measured.threads > 0){
                    line += ", " + std::to_string(measured.threads) + " threads";
                }
            }
            if (measured.cpu_busy >= 0){
                line += ", " + number(measured.cpu_busy) + "% busy";
            }
            line += ". Factor of the hardware: x" + number(hardware, 2) + ".";
            logger.log(line, COLOR_BLUE);
            for (const std::string& code : hardware_advice(measured)){
                logger.log("Advice: " + hardware_advice_text(code, measured), COLOR_ORANGE);
            }
            saved["hardware"] = measurement_json(measured, hardware, program_id);
            write_file(saved.clone());
        }

        double learned = 1.0;
        if (const JsonObject* programs = saved.get_object("programs")){
            if (const JsonObject* entry = programs->get_object(m_key)){
                //  Kept by an older build up to x3: it comes down to what the
                //  game can raise it to now.
                learned = clamp(entry->get_double_default("factor", 1.0), 1.0, MAX_LEARNED);
            }
        }

        RunState& run = state();
        {
            std::lock_guard<std::mutex> lg(run.lock);
            run.programs++;
            run.hardware = hardware;
            run.learned = learned;
            run.fixed = fixed;
            run.waits = 0;
            run.close = 0;
            run.most_used = 0;
            run.needed = 1.0;
            update_factor_locked(run);
        }
        m_start_learned = learned;
        m_active = true;
        if (fixed > 0){
            logger.log("Wait times: fixed at x" + number(fixed, 1) + " (Settings, \"Wait times\").", COLOR_BLUE);
        }else{
            logger.log(
                "Wait times: x" + number(wait_factor(), 2) + " (hardware x" + number(hardware, 2) +
                ", learned for this program on this console x" + number(learned, 2) +
                "). The timeouts of the program are this much longer; it grows by itself when the game is slower (at most x" + number(MAX_LEARNED, 2) + ").",
                COLOR_BLUE
            );
        }
    }catch (...){
        //  Never a reason not to run the program: it waits as written.
    }
}

ProgramWaitTimes::~ProgramWaitTimes(){
    if (!m_active){
        return;
    }
    try{
        RunState& run = state();
        double learned;
        size_t waits, close;
        double most_used;
        double needed;
        bool fixed;
        {
            std::lock_guard<std::mutex> lg(run.lock);
            learned = run.learned;
            waits = run.waits;
            needed = run.needed;
            close = run.close;
            most_used = run.most_used;
            fixed = run.fixed > 0;
            run.programs = std::max(0, run.programs - 1);
            if (run.programs == 0){
                run.hardware = 1.0;
                run.learned = 1.0;
                run.fixed = 0;
            }
            update_factor_locked(run);
        }
        if (fixed){
            return;
        }

        //  What this run needed, not the most of every run before: a run
        //  with enough waits keeps what it needed itself (lower too); a
        //  short one only raises it.
        if (waits >= WAITS_TO_DECIDE){
            learned = needed;
        }else{
            learned = std::max(m_start_learned, needed);
        }
        //  A run with many waits that were all quick: the game is not slow
        //  (any more), the factor comes down a bit.
        if (close == 0 && waits >= WAITS_TO_DECIDE && most_used < 0.5){
            learned = std::max(1.0, learned * 0.9);
        }
        learned = clamp(learned, 1.0, MAX_LEARNED);

        JsonObject saved = read_file();
        JsonObject* programs = saved.get_object("programs");
        if (programs == nullptr){
            saved["programs"] = JsonObject();
            programs = saved.get_object("programs");
        }
        JsonObject entry;
        if (const JsonObject* old = programs->get_object(m_key)){
            entry = old->clone();
        }
        const double before = entry.get_double_default("factor", 1.0);
        entry["factor"] = std::round(learned * 100) / 100;
        entry["runs"] = entry.get_integer_default("runs", 0) + 1;
        entry["waits"] = (int64_t)waits;
        entry["close"] = (int64_t)close;
        entry["date"] = today();
        (*programs)[m_key] = std::move(entry);
        write_file(std::move(saved));

        if (std::abs(learned - before) >= 0.01){
            m_logger.log(
                "Wait times: " + std::to_string(close) + " of " + std::to_string(waits) +
                " waits needed most of their time; kept for this program on this console: x" +
                number(learned, 2) + " (was x" + number(before, 2) + ").",
                COLOR_BLUE
            );
        }
    }catch (...){}
}



int wait_times_tests(std::string& report){
    int failures = 0;
    auto check = [&](bool ok, const char* what){
        if (!ok){
            failures++;
            report += std::string("WaitTimes: ") + what + "\n";
        }
    };

    check(factor_for_wait(0.2) == 1.0, "a quick wait changes nothing");
    check(factor_for_wait(0.7) == 1.0, "70% of the timeout changes nothing");
    check(std::abs(factor_for_wait(0.91) - 1.3) < 1e-9, "91% of the timeout needs x1.3");
    check(factor_for_wait(1.4) == MAX_LEARNED, "a wait longer than written needs at most all of it with 30% to spare");
    check(factor_for_wait(10) == MAX_LEARNED, "a wait that came very late does not raise it further (x3.00 on 7 December)");
    check(MAX_LEARNED < MAX_HARDWARE_FACTOR, "the game alone raises it less than a slow computer");

    HardwareMeasurement fast;
    fast.picture = true;
    fast.fps = 60;
    fast.width = 1920;
    fast.height = 1080;
    fast.convert_ms = 6;
    fast.age_ms = 40;
    fast.threads = 12;
    fast.cpu_busy = 30;
    check(hardware_factor(fast) == 1.0, "a fast computer waits as written");
    check(hardware_advice(fast).empty(), "a fast computer gets no advice");

    //  The build 0.2.0.137 report: an i5-9500T and an HD60 X at 1080p120.
    HardwareMeasurement slow = fast;
    slow.fps = 120;
    slow.convert_ms = 37;
    slow.age_ms = 120;
    slow.threads = 6;
    slow.cpu_busy = 90;
    const double factor = hardware_factor(slow);
    check(factor > 1.5 && factor <= MAX_HARDWARE_FACTOR, "a slow computer waits longer, at most x2");
    const std::vector<std::string> advice = hardware_advice(slow);
    check(std::find(advice.begin(), advice.end(), "fps_high") != advice.end(), "120 fps on a slow computer: advise 60");
    check(std::find(advice.begin(), advice.end(), "slow_convert") != advice.end(), "a slow conversion is said");
    check(std::find(advice.begin(), advice.end(), "cpu_busy") != advice.end(), "a busy processor is said");

    HardwareMeasurement none;
    check(hardware_factor(none) == 1.0, "no picture: as written");
    check(hardware_advice(none) == std::vector<std::string>{"no_picture"}, "no picture is said");

    //  Frames counted once (build 160: 250-295 fps on an HD60 X set to 120).
    {
        //  Each frame handed on twice, with its time in the stream: 60 a second.
        std::vector<FrameSeen> twice;
        for (int c = 0; c < 30; c++){
            twice.push_back({c * 1000.0 / 60, c * 16667LL});
            twice.push_back({c * 1000.0 / 60 + 0.3, c * 16667LL});
        }
        check(std::abs(unique_frames_a_second(twice, 120) - 60) < 0.5, "a frame handed on twice counts once");
        //  The same without a time in the stream.
        for (FrameSeen& frame : twice){
            frame.start = -1;
        }
        check(std::abs(unique_frames_a_second(twice, 120) - 60) < 0.5, "a frame handed on twice counts once, without a stream time");
        //  Never above what the card is set to.
        std::vector<FrameSeen> fast_frames;
        for (int c = 0; c < 60; c++){
            fast_frames.push_back({c * 4.0, c * 4000LL});
        }
        check(unique_frames_a_second(fast_frames, 120) == 120, "never above the fps the card is set to");
        check(std::abs(unique_frames_a_second(fast_frames, 0) - 250) < 0.5, "not known: as counted");
        check(unique_frames_a_second({}, 60) == 0, "no frames: not known");
    }

    //  The timeout itself, with the factor given: the self-test runs while
    //  a program may run (and has its own factor), so never the factor of
    //  this run here.
    {
        using std::chrono::milliseconds;
        check(scaled_timeout(milliseconds(2000), 1.0) == milliseconds(2000), "no program: as written");
        check(scaled_timeout(milliseconds(2000), 1.5) == milliseconds(3000), "x1.5: 2000 ms becomes 3000 ms");
        check(scaled_timeout(milliseconds(2001), 1.5) == milliseconds(3002), "a part of a millisecond is rounded up");
        check(scaled_timeout(milliseconds(2000), 0.5) == milliseconds(2000), "never shorter than written");
        check(scaled_timeout(milliseconds(0), 3.0) == milliseconds(0), "no timeout stays no timeout");
        check(scaled_timeout(std::chrono::hours(24), 3.0) == std::chrono::hours(24), "a wait without an end stays as it is");
    }

    return failures;
}


}
}

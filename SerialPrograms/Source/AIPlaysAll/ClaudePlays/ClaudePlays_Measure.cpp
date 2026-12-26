/*  AIPlaysAll AI Plays: measuring the timing on a console of a session
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <chrono>
#include <ctime>
#include <QJsonDocument>
#include <QJsonObject>
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "AIPlaysAll/AIPlaysAll_RunHealth.h"
#include "ClaudePlays_Measure.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


const char* const MEASURE_TIMING_LABEL =
    "<b>Measure the timing first:</b><br>With a menu on the screen that DOWN and UP move in. Before "
    "the AI starts, the program presses DOWN and UP a few times (the cursor ends where it was) and "
    "measures how late the picture shows a press and how short a press can be. That timing is used for "
    "this session and kept for this console (a wired and a wireless board each have their own): the next "
    "sessions use it without measuring, until you measure again. The two boxes below go before it.";
const char* const STEADINESS_TEST_LABEL =
    "<b>Test the reaction time strictly:</b><br>With the same menu on the screen. The program presses "
    "DOWN and UP 100 times and measures each time from the moment the button goes down until the picture "
    "changes. It checks that not one press was missed and that the slowest 1% of the pictures came less "
    "than 50 ms after the usual time. It takes about a minute. The result is in the log and in the "
    "self-test, for a wired and a wireless board apart: do the test once with each to compare them. Only "
    "a test: the session goes on either way.";
const char* const PRESS_MS_LABEL =
    "<b>Press of a direction (ms):</b><br>How long UP, DOWN, LEFT and RIGHT are held; a button is held 30 "
    "ms longer. 0: the console's own (in the log at the start). Shorter is faster, but a press that is too "
    "short does not arrive.";
const char* const VIDEO_DELAY_MS_LABEL =
    "<b>Extra wait for the picture (ms):</b><br>How much longer the program waits after an action before "
    "it looks whether the picture changed: for a picture that comes late (Remote Play, an HDMI adapter). "
    "0: the console's own.";
const char* const KNOWN_GAME_LABEL =
    "<b>Which game:</b><br>For a well-known game the program tells the AI its controls by default, and "
    "makes the presses long enough for a game that runs at few frames a second. Another game: say "
    "which under \"About the game\", or the AI finds out from the screen.";


IntegerEnumDropdownDatabase known_games_database(const std::vector<const KnownGame*>& games){
    IntegerEnumDropdownDatabase database;
    database.add(0, "none", "Another one (say which under \"About the game\")", true);
    size_t index = 1;
    for (const KnownGame* known : games){
        database.add(index++, known->slug, known->name, true);
    }
    return database;
}
const KnownGame* chosen_known_game(const std::vector<const KnownGame*>& games, size_t index){
    return index > 0 && index <= games.size() ? games[index - 1] : nullptr;
}


ConsoleProbe::ConsoleProbe(PlayConsole& console)
    : m_console(console)
{}
void ConsoleProbe::press(bool down, int ms){
    start_press(down, ms);
    //  Until the press is over (a look waits for everything sent).
    m_console.screen([](const ImageViewRGB32&){});
}
void ConsoleProbe::start_press(bool down, int ms){
    PadInput input;
    if (m_console.layout().directions_are_stick){
        input.stick_y = down ? -1 : 1;
    }else{
        input.buttons.push_back(down ? "DOWN" : "UP");
    }
    m_console.hold(input, std::chrono::milliseconds(ms));
}
void ConsoleProbe::wait(int ms){
    m_console.wait(std::chrono::milliseconds(ms));
    m_console.screen([](const ImageViewRGB32&){});
}
void ConsoleProbe::pause(int ms){
    m_console.let_pass(std::chrono::milliseconds(ms));
}
bool ConsoleProbe::mark(){
    m_marked = ScreenThumb();
    m_console.screen([&](const ImageViewRGB32& frame){
        m_marked = screen_thumb(frame);
    });
    return m_marked.valid();
}
double ConsoleProbe::changed(){
    ScreenThumb now;
    m_console.screen_now([&](const ImageViewRGB32& frame){
        now = screen_thumb(frame);
    });
    if (!now.valid()){
        return -1;
    }
    return thumb_difference(m_marked, now);
}
double ConsoleProbe::now_ms(){
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
}


std::string timing_text(const InputTiming& timing){
    return "presses of " + std::to_string(timing.press_ms) + " ms (directions " +
        std::to_string(timing.direction_ms) + " ms), " + std::to_string(timing.gap_ms) + " ms after each" +
        (timing.video_delay_ms > 0
            ? ", the picture looked at " + std::to_string(timing.video_delay_ms) + " ms later"
            : std::string());
}

InputTiming timing_by_hand(InputTiming timing, uint32_t press_ms, uint32_t video_delay_ms){
    if (press_ms > 0){
        timing.direction_ms = (int)press_ms;
        timing.press_ms = (int)press_ms + 30;
    }
    if (video_delay_ms > 0){
        timing.video_delay_ms = (int)video_delay_ms;
    }
    return timing;
}

std::string measured_name(const std::string& console_code, const std::string& route){
    return console_code.empty() || route.empty() ? console_code : console_code + " " + route;
}

namespace{

//  What is kept under "name", or else for its console with any controller:
//  that is how it was kept until 24 December 2026. "found" says which of the
//  two it is: the old one can come from the other kind of board.
const JsonObject* kept_measurement(const JsonObject& saved, const std::string& name, std::string& found){
    found = name;
    const JsonObject* entry = saved.get_object(name);
    if (entry == nullptr){
        found = name.substr(0, name.find(' '));
        entry = saved.get_object(found);
    }
    return entry;
}

std::string saved_timing_path(){
    return SETTINGS_PATH() + "ClaudePlays-Timing.json";
}

//  The measurements kept, one for each console code. Empty when there is
//  no file, or it cannot be read (a new measurement then starts it over).
JsonObject read_saved(){
    try{
        JsonValue json = load_json_file(saved_timing_path());
        JsonObject* object = json.to_object();
        if (object != nullptr){
            return std::move(*object);
        }
    }catch (...){}
    return JsonObject();
}

std::string local_time(const char* format){
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char text[32] = {};
    std::strftime(text, sizeof(text), format, &local);
    return text;
}
std::string today(){
    return local_time("%Y-%m-%d");
}

}   //  namespace


JsonObject saved_measurement_json(const Calibration& measured, const std::string& date){
    JsonObject entry;
    entry["delay_ms"] = (int64_t)measured.delay_ms;
    entry["shortest_press_ms"] = (int64_t)measured.shortest_press_ms;
    entry["date"] = date;
    return entry;
}
bool saved_measurement_from_json(const JsonObject& entry, Calibration& measured, std::string& date){
    const int64_t delay = entry.get_integer_default("delay_ms", -1);
    const int64_t shortest = entry.get_integer_default("shortest_press_ms", -1);
    if (delay < 0 || delay > 5000 || shortest < 0 || shortest > 1000){
        return false;
    }
    measured = Calibration();
    measured.measured = true;
    measured.delay_ms = (int)delay;
    measured.shortest_press_ms = (int)shortest;
    date = entry.get_string_default("date", "");
    return true;
}


const char* const STEADINESS_FILE = "ClaudePlays-Steadiness.json";

JsonObject saved_steadiness_json(const Steadiness& result, const std::string& when){
    JsonObject entry;
    entry["passed"] = result.passed;
    entry["presses"] = (int64_t)result.presses;
    entry["missed"] = (int64_t)result.missed;
    entry["median_ms"] = (int64_t)result.median_ms;
    entry["p99_ms"] = (int64_t)result.p99_ms;
    entry["date"] = when;
    entry[REACTION_COUNTS_FROM] = REACTION_FROM_PRESS;
    return entry;
}

Steadiness steadiness_test(
    PlayConsole& console, const std::string& name, int press_ms,
    const std::function<void(const std::string& text, bool passed)>& log
){
    ConsoleProbe probe(console);
    Steadiness result = steadiness(probe, 100, press_ms);
    log("Reaction time test" + (name.empty() ? std::string() : " (" + name + ")") + ": " + result.report, result.passed);
    if (!result.tested || name.empty()){
        return result;
    }
    //  With the time of day: two boards are compared on one day, and the
    //  last test is the one that counts (newest_reaction()).
    const std::string when = local_time("%Y-%m-%d %H:%M");
    //  The lamp of the programs page shows it from now on.
    {
        ReactionTime reaction;
        reaction.known = true;
        reaction.console = name;
        reaction.date = when;
        reaction.presses = result.presses;
        reaction.missed = result.missed;
        reaction.median_ms = result.median_ms;
        reaction.p99_ms = result.p99_ms;
        reaction.passed = result.passed;
        run_health_reaction(reaction);
    }
    //  Kept for the self-test: the last result under each name.
    try{
        const std::string path = SETTINGS_PATH() + STEADINESS_FILE;
        JsonObject saved;
        try{
            JsonValue json = load_json_file(path);
            JsonObject* object = json.to_object();
            if (object != nullptr){
                saved = std::move(*object);
            }
        }catch (...){}
        saved[name] = saved_steadiness_json(result, when);
        JsonValue(std::move(saved)).dump(path);
    }catch (...){}
    return result;
}


InputTiming measured_timing(
    PlayConsole& console, const std::string& name, const InputTiming& timing,
    const std::function<void(const std::string& text, bool measured)>& log
){
    ConsoleProbe probe(console);
    const Calibration measured = calibrate(probe);
    log("Timing: " + measured.report, measured.measured);
    if (!measured.measured){
        return timing;
    }
    const InputTiming result = calibrated_timing(timing, measured);
    //  Kept for the next sessions on this console with this controller.
    bool kept = false;
    if (!name.empty()){
        try{
            JsonObject saved = read_saved();
            saved[name] = saved_measurement_json(measured, today());
            JsonValue(std::move(saved)).dump(saved_timing_path());
            kept = true;
        }catch (...){}
    }
    log(
        "Timing from the measurement: " + timing_text(result) + (kept
            ? ". Kept for \"" + name + "\": the next sessions on it use it without measuring."
            : ". It could not be kept (the settings folder cannot be written)."),
        true
    );
    return result;
}

InputTiming saved_timing(
    const std::string& name, const InputTiming& timing,
    const std::function<void(const std::string& text)>& log
){
    const JsonObject saved = read_saved();
    std::string found;
    const JsonObject* entry = kept_measurement(saved, name, found);
    Calibration measured;
    std::string date;
    if (entry == nullptr || !saved_measurement_from_json(*entry, measured, date)){
        return timing;
    }
    const InputTiming result = calibrated_timing(timing, measured);
    log(
        "Timing measured on this console (" + found +
        (found == name ? std::string() : ", by an older version that did not say with which kind of controller; now: " + name) +
        ")" + (date.empty() ? std::string() : " on " + date) + ": " +
        timing_text(result) + ". Measure the timing first to measure it again."
    );
    return result;
}


int measure_tests(std::string& report){
    int failed = 0;
    auto expect = [&](bool ok, const std::string& what){
        if (!ok){
            failed++;
            report += (report.empty() ? "" : " ") + what + ".";
        }
    };

    //  A console with a board: it only counts what is asked of it.
    class Counting : public PlayConsole{
    public:
        int held = 0;
        int waited = 0;
        int passed = 0;
        int looked = 0;
        int looked_now = 0;

        virtual const PadLayout& layout() const override{
            return pro_controller_layout();
        }
        virtual void hold(const PadInput&, std::chrono::milliseconds) override{
            held++;
        }
        virtual void mash(const std::string&, std::chrono::milliseconds) override{}
        virtual void wait(std::chrono::milliseconds) override{
            waited++;
        }
        virtual bool screen(const std::function<void(const ImageViewRGB32&)>&) override{
            looked++;
            return false;
        }
        virtual bool screen_now(const std::function<void(const ImageViewRGB32&)>&) override{
            looked_now++;
            return false;
        }
        virtual void let_pass(std::chrono::milliseconds) override{
            passed++;
        }
        virtual std::string read_text(const ImageViewRGB32&) override{
            return std::string();
        }
    };
    {
        //  While a press lasts: nothing that waits for its end (screen()),
        //  nothing more to the board (wait()).
        Counting console;
        ConsoleProbe probe(console);
        probe.start_press(true, 110);
        probe.changed();
        probe.pause(4);
        probe.changed();
        expect(
            console.held == 1 && console.looked_now == 2 && console.passed == 1 && console.looked == 0 && console.waited == 0,
            "the picture is not looked at while the button is still down"
        );
        //  And press() does wait for the end.
        probe.press(false, 110);
        expect(console.held == 2 && console.looked == 1, "a press does not wait for its end");
    }

    //  What is kept: each kind of controller its own, and what was kept
    //  before that for the console still counts.
    expect(
        measured_name("switch", "wired") == "switch wired" && measured_name("vita", "") == "vita" && measured_name("", "wired").empty(),
        "the names of what is measured are wrong"
    );
    {
        Calibration first;
        first.delay_ms = 10;
        first.shortest_press_ms = 50;
        Calibration second = first;
        second.delay_ms = 90;
        JsonObject saved;
        saved["switch"] = saved_measurement_json(first, "2026-12-01");
        saved[measured_name("switch", "wireless")] = saved_measurement_json(second, "2026-12-24");
        std::string found;
        auto delay_of = [&](const std::string& name){
            const JsonObject* entry = kept_measurement(saved, name, found);
            Calibration measured;
            std::string date;
            return entry != nullptr && saved_measurement_from_json(*entry, measured, date) ? measured.delay_ms : -1;
        };
        expect(delay_of("switch wireless") == 90 && found == "switch wireless", "a measurement with a wireless board is not found");
        expect(
            delay_of("switch wired") == 10 && found == "switch",
            "a measurement from before the kind of controller is not used, or taken for one with a wired board"
        );
        expect(delay_of("ps4 wired") == -1, "a measurement of another console is used");
    }

    //  The strict test: what is kept is what the lamp reads. A wireless and
    //  a wired board on one day: the last one tested counts, not the worst.
    {
        std::vector<int> bad(100, 90);
        bad[3] = -1;
        bad[5] = 240;
        JsonObject saved;
        saved[measured_name("switch", "wireless")] = saved_steadiness_json(judge_steadiness(bad), "2026-12-24 10:05");
        saved[measured_name("switch", "wired")] = saved_steadiness_json(judge_steadiness(std::vector<int>(100, 80)), "2026-12-24 10:20");
        const std::string text = JsonValue(std::move(saved)).dump();
        const ReactionTime newest = newest_reaction(QJsonDocument::fromJson(QByteArray::fromStdString(text)).object());
        expect(newest.known, "a kept result of the strict test is not read");
        expect(
            newest.console == "switch wired" && newest.passed && newest.missed == 0 && newest.median_ms == 80,
            "of two boards tested on one day not the last one counts (" + newest.console + ")"
        );
    }
    return failed;
}


}
}
}

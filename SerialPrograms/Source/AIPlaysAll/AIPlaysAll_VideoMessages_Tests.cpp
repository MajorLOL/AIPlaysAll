/*  AIPlaysAll Video Messages Tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The lines are the ones that programs write; the keys and names in them are
 *  made up.
 *
 */

#include <atomic>
#include <chrono>
#include <string>
#include <thread>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/ScopeExit.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/Logging/GlobalLogger.h"
#include "Common/Cpp/Logging/TaggedLogger.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "CommonFramework/VideoPipeline/VideoOverlayOption.h"
#include "CommonFramework/VideoPipeline/VideoOverlaySession.h"
#include "AIPlaysAll_Scrub.h"
#include "AIPlaysAll_VideoMessages.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace VideoMessages;
using std::chrono::milliseconds;
using std::chrono::seconds;

namespace{


struct LastLine final : public Logger{
    using Logger::log;
    virtual void log(const std::string& msg, Color, LogLevel) override{ line = msg; }
    std::string line;
};

std::string joined(const std::vector<OverlayLogLine>& rows){
    std::string ret;
    for (const OverlayLogLine& row : rows){
        ret += (ret.empty() ? "" : "|") + row.message;
    }
    return ret;
}


//  Which line it is, and at which level it shows.
class Test_Kinds final : public UnitTest{
public:
    Test_Kinds() : UnitTest("AIPlaysAll::VideoMessages: which lines at which level"){}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        //  As Pokemon Automation's own logger writes it.
        LastLine last;
        TaggedLogger console(last, "Console 12");
        TaggedLogger controller(console, "1");
        TaggedLogger program(last, "Program");
        TaggedLogger global(last, "Global");

        console.log("Text: with a [tag]: in it", COLOR_BLUE);
        TaggedLine line = read_tags(last.line);
        if (line.from != TaggedLine::From::Console || line.console != 12 || line.text != "Text: with a [tag]: in it"){
            return "console: " + last.line;
        }
        TaggedLogger(controller).log("Hello");
        TaggedLogger second(console, "1");
        second.log("Hello");
        line = read_tags(last.line);
        if (line.from != TaggedLine::From::Console || line.console != 12 || line.text != "Hello"){
            return "controller: " + last.line;
        }
        program.log("");
        line = read_tags(last.line);
        if (line.from != TaggedLine::From::Program || !line.text.empty()){
            return "program: " + last.line;
        }
        global.log("Hello");
        for (const std::string& other : {
            last.line, std::string(), std::string("no tags"), std::string(" - ["), std::string(" - [Console 1]"),
            std::string(" - [Console 1"), std::string(" - [Console x]: a"), std::string(" - [Console 123456]: a"),
            std::string(" - [Console ]: a"), std::string(" - [Programs]: a"),
        }){
            if (read_tags(other).from != TaggedLine::From::Other){
                return "not a line of a program: " + other;
            }
        }

        struct Case{
            const char* text;
            Color color;
            LogLevel level;
            Kind kind;
        };
        for (const Case& test : std::vector<Case>{
            {"Unable to find the box.", COLOR_RED, LogLevel::Info, Kind::Error},
            {"Unable to find the box.", COLOR_RED, LogLevel::Error, Kind::Error},
            {"Memory corruption", Color(), LogLevel::Critical, Kind::Error},
            {"Program stopped with an exception!", COLOR_RED, LogLevel::Info, Kind::Never},
            {"Not read, trying again.", COLOR_ORANGE, LogLevel::Info, Kind::Warning},
            {"Not read, trying again.", COLOR_ORANGE, LogLevel::Warning, Kind::Warning},
            {"Not read, trying again.", COLOR_BLUE, LogLevel::Warning, Kind::Warning},
            {"Shiny found!", COLOR_BLUE, LogLevel::Info, Kind::Main},
            {"Shiny found!", COLOR_GREEN, LogLevel::Info, Kind::Main},
            {"Shiny found!", COLOR_YELLOW, LogLevel::Info, Kind::Main},
            {"Current Stats: Encounters: 3 - Shinies: 1", Color(), LogLevel::Info, Kind::Stats},
            {"Starting Regice Encounter: 624", Color(), LogLevel::Info, Kind::Detail},
            {"Wait times: x1.00 (hardware x1.00)", COLOR_BLUE, LogLevel::Info, Kind::Detail},
            {"DialogTracker: Dialog off -> on. 4.2 seconds", COLOR_PURPLE, LogLevel::Info, Kind::Detail},
            {"DigitReader: \"40\" -> 40", COLOR_BLUE, LogLevel::Debug, Kind::Never},
            {"DigitReader: \"40\" -> 40", COLOR_RED, LogLevel::Verbose, Kind::Never},
            {"issue_buttons(): A, delay = 80ms", COLOR_DARKGREEN, LogLevel::Info, Kind::Never},
            {"wait_for_all()", COLOR_DARKGREEN, LogLevel::Info, Kind::Never},
            {"BlackScreenWatcher: Count = 200, Mean = 0.1 ms, Stddev = 0.1 ms", Color(), LogLevel::Info, Kind::Never},
            {"EventNotification(Shiny): Sending notification.", COLOR_BLUE, LogLevel::Info, Kind::Never},
        }){
            if (kind_of(test.text, test.color, test.level) != test.kind){
                return std::string("kind of: ") + test.text;
            }
        }

        //  Each level has the lines of the one before it.
        const std::vector<Kind> kinds{Kind::Never, Kind::Detail, Kind::Stats, Kind::Main, Kind::Warning, Kind::Error};
        const auto shown = [&](VideoMessageLevel level){
            std::string ret;
            for (Kind kind : kinds){
                ret += is_shown(level, kind) ? '1' : '0';
            }
            return ret;
        };
        if (
            shown(VideoMessageLevel::Off) != "000000" || shown(VideoMessageLevel::Errors) != "000001" ||
            shown(VideoMessageLevel::Important) != "001111" || shown(VideoMessageLevel::Everything) != "011111"
        ){
            return "the levels";
        }
        return true;
    }
};


//  One line, readable, and nothing private in it.
class Test_Text final : public UnitTest{
public:
    Test_Text() : UnitTest("AIPlaysAll::VideoMessages: the text and what is private"){}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        //  Made here, not written out: GitHub reports what has the form of a key
        //  as a leaked one, also when it is made up.
        const std::string fill(20, 'A');
        const std::string webhook = "https://discord.com/api/webhooks/" + std::string(18, '4') + "/" + fill + fill;
        const std::string api_key = "sk-ant-" + fill;

        const std::vector<std::pair<std::string, std::string>> cases{
            {"<b>Starting Program: PokemonFRLG:AutoStory</b>", "Starting Program: PokemonFRLG:AutoStory"},
            {"Encounter Stats:\n  Shiny: no\n", "Encounter Stats:"},
            {"\n\n  second   line\tof it\r\nthird", "second line of it"},
            {"one<br>two", "one"},
            {"HP < 10 and level > 5", "HP < 10 and level > 5"},
            {"", ""},
            {" \n ", ""},
            {"OperationFailedExceptionWithScreenshot: Unable to find the menu.\nLocation: x", "Unable to find the menu."},
            {"UserSetupError: No picture.", "No picture."},
            {"UserSetupError: ", "UserSetupError:"},
            {"Error: 3", "Error: 3"},
            //  Private things.
            {"Sent to " + webhook + " now", "Sent to <webhook address> now"},
            {"key " + api_key + " refused", "key <api key> refused"},
            {"password: hunter22 is wrong", "password: <hidden> is wrong"},
            {"Saving screenshot to: C:/Users/Some Body/AIPlaysAll/a.png", "Saving screenshot to: C:/Users/<user>/AIPlaysAll/a.png"},
            {"Saved in /home/somebody/a.png", "Saved in /home/<user>/a.png"},
            {"<b>token = abcdefgh</b>", "token = <hidden>"},
        };
        for (const auto& [text, wanted] : cases){
            const std::string cleaned = clean_text(text, Kind::Detail);
            if (cleaned != wanted){
                return "\"" + text + "\" became \"" + cleaned + "\"";
            }
        }
        if (clean_text("Current Stats: Encounters: 3 - Shinies: 1", Kind::Stats) != "Encounters: 3 - Shinies: 1"){
            return "the counts";
        }
        if (!clean_text("Current Stats: ", Kind::Stats).empty()){
            return "no counts";
        }
        //  A key that the program knows has no shape of its own.
        scrub_secret("Zq7xNotARealKey42");
        if (clean_text("Connected with Zq7xNotARealKey42.", Kind::Main).find("Zq7x") != std::string::npos){
            return "a key that the program knows";
        }
        //  The key is taken out before the line is cut, so no part of it stays.
        const std::string at_the_end = "A line that is a little longer than its box on the video, " + api_key;
        for (size_t rows = 1; rows < 8; rows++){
            for (const std::string& row : make_rows(clean_text(at_the_end, Kind::Error), rows)){
                if (row.find("sk-") != std::string::npos || row.find("AAA") != std::string::npos){
                    return "a part of a key: " + row;
                }
            }
        }
        if (!clean_text(std::string(30000, 'a'), Kind::Error).empty()){
            return "a line without an end";
        }
        return true;
    }
};


class Test_Rows final : public UnitTest{
public:
    Test_Rows() : UnitTest("AIPlaysAll::VideoMessages: long lines in rows"){}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        if (make_rows("Shiny found!", 3) != std::vector<std::string>{"Shiny found!"}){
            return "a short line";
        }
        if (!make_rows("", 3).empty() || !make_rows("   ", 3).empty()){
            return "nothing";
        }
        const std::string text = "Shiny detected by its colors! Its sound was not heard.";
        std::string together;
        const std::vector<std::string> rows = make_rows(text, 9);
        for (const std::string& row : rows){
            if (row.size() > 30){
                return "too wide: " + row;
            }
            together += together.empty() ? row : row.substr(1);
        }
        if (rows.size() < 2 || rows.size() > 3 || rows[0].front() == ' ' || rows[1].substr(0, 2) != "  " || together != text){
            return "the rows: " + together;
        }

        //  Cut.
        const std::vector<std::string> two = make_rows(text + " " + text, 2);
        if (two.size() != 2 || two[0].back() == '.' || two[1].size() < 6 || two[1].substr(two[1].size() - 3) != "..." || two[1].size() > 30){
            return "two rows";
        }

        //  A word without an end, and letters of more than one byte.
        const std::vector<std::string> path = make_rows("Saved: UserSettings/Screenshots/20261227-101112131415-Shiny.png", 2);
        if (path.size() != 2 || path[1].substr(path[1].size() - 3) != "..."){
            return "a path";
        }
        std::string japanese;
        for (int c = 0; c < 40; c++){
            japanese += "\xe3\x83\x9d";     //  KATAKANA LETTER PO
        }
        const std::vector<std::string> wide = make_rows(japanese, 3);
        if (wide.size() != 3){
            return "Japanese";
        }
        for (const std::string& row : wide){
            size_t letters = 0;
            for (size_t c = 0; c < row.size(); c++){
                if (row[c] == ' ' || row[c] == '.'){
                    continue;
                }
                if (row.compare(c, 3, "\xe3\x83\x9d") != 0){
                    return "half a letter";
                }
                c += 2;
                letters++;
            }
            if (letters == 0 || letters > 11){
                return "Japanese is as wide as " + std::to_string(letters) + " letters";
            }
        }
        return true;
    }
};


//  What comes twice, too much at once, and what the program shows itself.
class Test_Filter final : public UnitTest{
public:
    Test_Filter() : UnitTest("AIPlaysAll::VideoMessages: repeats, floods and the program's own lines"){}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        const WallClock start = current_time();

        //  Again and again, once a second: at once, and then less and less often
        //  with how many times.
        {
            MessageFilter filter;
            std::string all;
            for (int c = 0; c < 100; c++){
                const WallClock now = start + seconds(c);
                for (const std::vector<OverlayLogLine>& rows : {
                    filter.add(Kind::Error, COLOR_RED, "No video", now), filter.poll(now),
                }){
                    for (const OverlayLogLine& row : rows){
                        all += std::to_string(c) + "=" + row.message + " ";
                    }
                }
            }
            if (all != "0=No video 15=(x16) No video 45=(x46) No video "){
                return "again and again: " + all;
            }
            //  After a while it is news again.
            const WallClock later = start + seconds(1000);
            filter.poll(later);
            filter.poll(later + seconds(1));
            if (joined(filter.add(Kind::Error, COLOR_RED, "No video", later + seconds(2))) != "No video"){
                return "after a while";
            }
        }

        //  Two lines in turn count as two.
        {
            MessageFilter filter;
            size_t shown = 0;
            for (int c = 0; c < 10; c++){
                shown += filter.add(Kind::Main, COLOR_BLUE, c % 2 ? "Open" : "Closed", start + seconds(c)).size();
            }
            if (shown != 2 || !filter.waiting()){
                return "two in turn";
            }
        }

        //  A flood: a few, and how many more there were. Errors still come.
        {
            MessageFilter filter;
            size_t shown = 0;
            for (int c = 0; c < 1000; c++){
                shown += filter.add(Kind::Detail, Color(), "line " + std::to_string(c), start + milliseconds(c)).size();
                shown += filter.poll(start + milliseconds(c)).size();
            }
            if (shown < 5 || shown > 10){
                return "a flood shows " + std::to_string(shown);
            }
            if (filter.add(Kind::Error, COLOR_RED, "It stopped", start + milliseconds(1000)).size() != 1){
                return "an error in a flood";
            }
            const std::string more = joined(filter.poll(start + seconds(8)));
            if (more != "... " + std::to_string(1000 - shown) + " more in the log" || filter.waiting()){
                return "how many more: " + more;
            }
        }

        //  The counts: the newest, not more than twice a minute; and at the end.
        {
            MessageFilter filter;
            std::string all;
            for (int c = 0; c < 70; c++){
                filter.add(Kind::Stats, Color(), "Eggs: " + std::to_string(c / 2), start + seconds(c));
                const std::string rows = joined(filter.poll(start + seconds(c)));
                all += rows.empty() ? "" : rows + " ";
            }
            all += joined(filter.poll(start + seconds(71), true));
            if (all != "Eggs: 0 Eggs: 15 Eggs: 30 Eggs: 34"){
                return "the counts: " + all;
            }
        }

        //  What the program puts on the video itself, before or just after.
        struct Case{
            Kind kind;
            const char* own;
            const char* line;
            bool shown;
        };
        for (const Case& test : std::vector<Case>{
            {Kind::Main, "Got pidgey", "Got for the POKeDEX: pidgey (caught).", false},
            {Kind::Main, "The game is saved", "The shiny Pokemon caught is saved.", true},
            {Kind::Detail, "- Starting Program -", "Starting Program: PokemonFRLG:AutoStory", false},
            {Kind::Main, "- Program Finished -", "Program finished normally!", false},
            {Kind::Detail, "Unload to column 3", "Unload party to column 3.", false},
            {Kind::Main, "Wild battle 12: won, HP 80%", "Got for the POKeDEX: pidgey (caught).", true},
            {Kind::Error, "- Program Error -", "Unable to start the program: an error.", true},
            {Kind::Error, "Shiny!", "Shiny found, but the ball menu did not open.", true},
            {Kind::Error, "The bag did not open", "The bag did not open.", false},
        }){
            for (const milliseconds offset : {milliseconds(-1500), milliseconds(100)}){
                MessageFilter filter;
                filter.own_line(test.own, start + offset);
                if (filter.add(test.kind, COLOR_BLUE, test.line, start).empty() == test.shown){
                    return std::string("next to \"") + test.own + "\": " + test.line;
                }
            }
            MessageFilter filter;
            filter.own_line(test.own, start - seconds(10));
            if (filter.add(test.kind, COLOR_BLUE, test.line, start).empty()){
                return std::string("long after \"") + test.own + "\": " + test.line;
            }
        }
        return true;
    }
};


//  From the log to a video, with the threads: a level that changes while the
//  program runs, "Log", and the end.
class Test_Console final : public UnitTest{
public:
    Test_Console() : UnitTest("AIPlaysAll::VideoMessages: from the log to the video"){}

    static bool wait_for(CancellableScope& scope, VideoOverlaySession& overlay, const std::string& wanted){
        for (int c = 0; c < 200; c++){
            for (const OverlayLogLine& row : overlay.log_texts()){
                if (row.message == wanted){
                    return true;
                }
            }
            scope.wait_for(milliseconds(20));
        }
        return false;
    }

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        //  (The setting is the user's: back at the end.)
        const VideoMessageLevel before = VIDEO_MESSAGES();
        ScopeExit restore([&]{ VIDEO_MESSAGES().set(before); });

        TaggedLogger log1(global_logger_raw(), "Console 9001");
        TaggedLogger log2(global_logger_raw(), "Console 9002");
        VideoOverlayOption option1;
        VideoOverlayOption option2;
        VideoOverlaySession overlay1(log1, option1);
        VideoOverlaySession overlay2(log2, option2);

        VIDEO_MESSAGES().set(VideoMessageLevel::Errors);
        {
            ConsoleMessages messages1(9001, overlay1);
            ConsoleMessages messages2(9002, overlay2);
            log1.log("Main 1", COLOR_BLUE);
            log1.log("Red 1", COLOR_RED);
            log2.log("Red 2", COLOR_RED);
            if (!wait_for(scope, overlay1, "Red 1") || !wait_for(scope, overlay2, "Red 2")){
                return "an error does not come";
            }
            if (overlay1.log_texts().size() != 1 || overlay2.log_texts().size() != 1){
                return "more than its own error";
            }
            if (overlay1.enabled_log()){
                return "Errors only turned the log on";
            }

            //  While it runs. The second console's log was turned off by hand.
            overlay2.set_enabled_log(true);
            overlay2.set_enabled_log(false);
            VIDEO_MESSAGES().set(VideoMessageLevel::Important);
            log1.log("Main 2", COLOR_BLUE);
            log1.log("Plain 2");
            if (!wait_for(scope, overlay1, "Main 2") || overlay1.log_texts().size() != 2){
                return "Important";
            }
            if (!overlay1.enabled_log() || overlay2.enabled_log()){
                return "Important and \"Log\"";
            }
            //  Why a program stops: on every console, once, in the log or not.
            log1.log("OperationFailedException: The menu did not open.", COLOR_RED);
            program_error("The menu did not open.");
            if (!wait_for(scope, overlay2, "The menu did not open.") || !wait_for(scope, overlay1, "The menu did not open.")){
                return "why the program stops";
            }
            scope.wait_for(milliseconds(600));
            if (overlay1.log_texts().size() != 3 || overlay2.log_texts().size() != 2){
                return "why the program stops, twice";
            }

            VIDEO_MESSAGES().set(VideoMessageLevel::Everything);
            log1.log("Plain 3");
            log1.log("issue_buttons(): A", COLOR_DARKGREEN);
            log1.log("Debug 3", LogLevel::Debug);
            if (!wait_for(scope, overlay1, "Plain 3") || overlay1.log_texts().size() != 4){
                return "Everything";
            }

            //  Many threads at once, while the level goes up and down, a listener
            //  that writes in the log itself, and a program that adds its own.
            std::atomic<bool> stop(false);
            std::vector<AsyncTask> tasks;
            ScopeExit join([&]{
                stop = true;
                tasks.clear();
            });
            for (int t = 0; t < 4; t++){
                tasks.emplace_back(GlobalThreadPools::unlimited_normal().dispatch_now_blocking([&, t]{
                    for (int c = 0; !stop; c++){
                        (t % 2 ? log1 : log2).log("Thread " + std::to_string(t) + ": " + std::to_string(c), c % 3 ? COLOR_BLUE : COLOR_RED);
                        if (c % 10 == 0){
                            overlay1.add_log("Own " + std::to_string(c));
                        }
                        std::this_thread::sleep_for(milliseconds(1));
                    }
                }));
            }
            for (int c = 0; c < 20; c++){
                VIDEO_MESSAGES().set(c % 2 ? VideoMessageLevel::Everything : VideoMessageLevel::Off);
                scope.wait_for(milliseconds(20));
            }
            VIDEO_MESSAGES().set(VideoMessageLevel::Everything);

            //  A program that ends while others still write.
            const WallClock start = current_time();
            {
                ConsoleMessages messages3(9001, overlay1);
                scope.wait_for(milliseconds(30));
            }
            if (current_time() - start > seconds(3)){
                return "it does not end";
            }
        }

        //  The last line before the end is there after it, and nothing after that.
        overlay1.clear_log();
        {
            ConsoleMessages messages1(9001, overlay1);
            log1.log("The end", COLOR_RED);
        }
        log1.log("After the end", COLOR_RED);
        if (joined(overlay1.log_texts()) != "The end"){
            return "the end: " + joined(overlay1.log_texts());
        }

        //  A line of the program without a color can be read on the dark box.
        overlay1.add_log("- Starting Program -", Color());
        if (overlay1.log_texts()[0].color != COLOR_WHITE){
            return "black on black";
        }

        //  "Log" that was turned off by hand is in the file of the settings.
        VideoOverlayOption loaded;
        loaded.load_json(option2.to_json());
        if (!loaded.log_turned_off || loaded.log){
            return "turned off by hand is not kept";
        }
        loaded.load_json(option1.to_json());
        if (loaded.log_turned_off || !loaded.log){
            return "turned on is not kept";
        }
        return true;
    }
};


}


void add_tests_VideoMessages(UnitTestDatabase& database){
    database.add<Test_Kinds>();
    database.add<Test_Text>();
    database.add<Test_Rows>();
    database.add<Test_Filter>();
    database.add<Test_Console>();
}



}
}

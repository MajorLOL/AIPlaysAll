/*  AIPlaysAll: recorded runs, replayed as tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  ReplayFrameSource and replay_until() are from dayfine's fork of Pokemon
 *  Automation (Pokemon_FrameReplay.cpp, MIT).
 *
 */

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <format>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "AIPlaysAll_FrameReplay.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

using namespace std::chrono_literals;

//  The time a frame file's name gives ("1250.png" -> 1250), or -1 when the
//  name is not all digits or the file not a .png.
long long frame_time_of(const Filesystem::Path& file){
    if (file.extension().string() != ".png"){
        return -1;
    }
    const std::string stem = file.stem().string();
    if (stem.empty() || stem.size() > 9){
        return -1;
    }
    for (char c : stem){
        if (!std::isdigit((unsigned char)c)){
            return -1;
        }
    }
    return std::stoll(stem);
}

}   //  namespace


ReplayFrameSource::ReplayFrameSource(std::vector<ReplayFrame> frames)
    : m_frames(std::move(frames))
{
    std::stable_sort(m_frames.begin(), m_frames.end(), [](const ReplayFrame& a, const ReplayFrame& b){
        return a.at < b.at;
    });
}

ReplayFrameSource ReplayFrameSource::from_folder(const std::string& folder){
    std::vector<ReplayFrame> frames;
    if (Filesystem::is_directory(folder)){
        for (const Filesystem::Path& file : Filesystem::list_directory(folder)){
            const long long ms = frame_time_of(file);
            if (ms >= 0){
                ReplayFrame frame;
                frame.at = Milliseconds(ms);
                frame.file = file.string();
                frames.push_back(std::move(frame));
            }
        }
    }
    if (frames.empty()){
        throw FileException(nullptr, PA_CURRENT_FUNCTION, "No <ms>.png frames to replay.", folder);
    }
    return ReplayFrameSource(std::move(frames));
}

Milliseconds ReplayFrameSource::last_frame() const{
    return m_frames.empty() ? Milliseconds(0) : m_frames.back().at;
}

VideoSnapshot ReplayFrameSource::frame_at(Milliseconds at, WallClock origin) const{
    auto after = std::upper_bound(m_frames.begin(), m_frames.end(), at, [](Milliseconds time, const ReplayFrame& frame){
        return time < frame.at;
    });
    if (after == m_frames.begin()){
        return VideoSnapshot();
    }
    ReplayFrame& frame = *(after - 1);
    if (!frame.image){
        frame.image = std::make_shared<const ImageRGB32>(frame.file);
    }
    VideoSnapshot out;
    out.frame = frame.image;
    out.timestamp = origin + at;
    return out;
}


ReplayHit replay_until(
    const ReplayFrameSource& source, ReplayWindow window,
    const std::vector<VisualInferenceCallback*>& callbacks,
    WallClock origin, Milliseconds period
){
    for (Milliseconds now = window.start; now < window.end; now += period){
        const VideoSnapshot frame = source.frame_at(now, origin);
        if (!frame){
            continue;
        }
        for (size_t c = 0; c < callbacks.size(); c++){
            if (callbacks[c]->process_frame(frame)){
                ReplayHit hit;
                hit.index = (int)c;
                hit.at = now;
                return hit;
            }
        }
    }
    return ReplayHit{};
}



//  --  The cases  ------------------------------------------------------------

namespace{

const WallClock T0 = WallClock() + std::chrono::hours(1);

std::unique_ptr<VisualInferenceCallback> make_watcher(const std::string& name){
    if (name == "black_screen_over"){
        return std::make_unique<BlackScreenOverWatcher>();
    }
    if (name == "black_screen"){
        return std::make_unique<BlackScreenWatcher>();
    }
    if (name == "white_screen_over"){
        return std::make_unique<WhiteScreenOverWatcher>();
    }
    return nullptr;
}

}   //  namespace


std::string run_replay_case(const std::string& folder){
    const std::string file = folder + "/case.json";
    JsonValue json;
    try{
        json = load_json_file(file);
    }catch (Exception& e){
        return "case.json cannot be read: " + e.message();
    }
    const JsonObject* object = json.to_object();
    if (object == nullptr){
        return "case.json is not an object.";
    }
    const std::string watcher_name = object->get_string_default("watcher");
    std::unique_ptr<VisualInferenceCallback> watcher = make_watcher(watcher_name);
    if (!watcher){
        return "Unknown watcher \"" + watcher_name + "\".";
    }
    const std::string expect = object->get_string_default("expect");
    if (expect != "stops" && expect != "no_stop"){
        return "\"expect\" must be \"stops\" or \"no_stop\".";
    }
    ReplayWindow window;
    window.start = Milliseconds(object->get_integer_default("start_ms", 0));
    window.end = Milliseconds(object->get_integer_default("end_ms", 0));
    if (window.end <= window.start){
        return "\"end_ms\" must be after \"start_ms\".";
    }

    std::unique_ptr<ReplayFrameSource> source;
    try{
        source = std::make_unique<ReplayFrameSource>(ReplayFrameSource::from_folder(folder));
    }catch (Exception& e){
        return e.message();
    }
    const ReplayHit hit = replay_until(*source, window, {watcher.get()}, T0);
    if (expect == "no_stop"){
        return hit.index < 0
            ? std::string()
            : std::format("The watcher stopped at {} ms; it should not have.", hit.at.count());
    }
    if (hit.index < 0){
        return "The watcher did not stop.";
    }
    const int64_t at_min = object->get_integer_default("at_min_ms", window.start.count());
    const int64_t at_max = object->get_integer_default("at_max_ms", window.end.count());
    if (hit.at.count() < at_min || hit.at.count() > at_max){
        return std::format("The watcher stopped at {} ms, not between {} and {} ms.", hit.at.count(), at_min, at_max);
    }
    return std::string();
}

std::string find_replay_cases(){
    if (const char* folder = std::getenv("AIPLAYSALL_FRAME_REPLAY")){
        if (Filesystem::is_directory(folder)){
            return folder;
        }
    }
    std::string up;
    for (int level = 0; level <= 4; level++){
        for (const char* where : {"FrameReplay", "SerialPrograms/FrameReplay"}){
            const std::string folder = up + where;
            if (Filesystem::is_directory(folder)){
                return folder;
            }
        }
        up += "../";
    }
    return std::string();
}



//  --  The unit tests  -------------------------------------------------------

namespace{

std::shared_ptr<const ImageRGB32> textured_frame(){
    auto image = std::make_shared<ImageRGB32>(64, 36);
    for (size_t y = 0; y < image->height(); y++){
        for (size_t x = 0; x < image->width(); x++){
            image->pixel(x, y) = (x + y) % 2 == 0 ? 0xff306030 : 0xffd0e0a0;
        }
    }
    return image;
}
std::shared_ptr<const ImageRGB32> black_frame(){
    auto image = std::make_shared<ImageRGB32>(64, 36);
    image->fill(0xff000000);
    return image;
}
ReplayFrame frame(Milliseconds at, std::shared_ptr<const ImageRGB32> image){
    ReplayFrame out;
    out.at = at;
    out.image = std::move(image);
    return out;
}

//  A door: the overworld, black from 1000 to 1500 ms, the overworld again.
ReplayFrameSource door_recording(){
    return ReplayFrameSource({
        frame(1500ms, textured_frame()),
        frame(0ms, textured_frame()),
        frame(1000ms, black_frame()),
    });
}


class Test_FrameReplay : public UnitTest{
public:
    Test_FrameReplay()
        : UnitTest("AIPlaysAll::FrameReplay - recorded frames replayed through a watcher")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const ReplayFrameSource source = door_recording();
        if (source.size() != 3 || source.last_frame() != 1500ms){
            return "The recording does not hold its three frames in order.";
        }
        const VideoSnapshot black = source.frame_at(1499ms, T0);
        if (!black || black.frame->pixel(5, 5) != 0xff000000 || black.timestamp != T0 + 1499ms){
            return "The frame at 1499 ms is not the black one, stamped 1499 ms.";
        }
        if (source.frame_at(1500ms, T0).frame->pixel(0, 0) == 0xff000000){
            return "The frame at 1500 ms is not the overworld.";
        }
        if (ReplayFrameSource({frame(200ms, black_frame())}).frame_at(100ms, T0)){
            return "A frame shows before the first one.";
        }
        try{
            ReplayFrameSource::from_folder("FrameReplay/no such recording/");
            return "A missing folder gave a recording.";
        }catch (FileException&){}

        //  Watched from before the black: the end of it is seen.
        BlackScreenOverWatcher over;
        const ReplayHit hit = replay_until(source, {0ms, 8000ms}, {&over}, T0);
        if (hit.index != 0 || hit.at < 1500ms || hit.at > 1700ms){
            return std::format("The end of the black was seen at {} ms (index {}), not 1500 to 1700 ms.", hit.at.count(), hit.index);
        }
        //  Watched from after the black: nothing.
        BlackScreenOverWatcher late;
        if (replay_until(source, {1600ms, 8000ms}, {&late}, T0).index != -1){
            return "A watcher started after the black saw it end.";
        }
        //  The first of two callbacks that stops is the one that counts.
        BlackScreenWatcher dark;
        BlackScreenOverWatcher over2;
        const ReplayHit first = replay_until(source, {0ms, 8000ms}, {&over2, &dark}, T0);
        if (first.index != 1 || first.at < 1000ms || first.at > 1250ms){
            return std::format("The black was seen by callback {} at {} ms, not by the second at 1000 to 1250 ms.", first.index, first.at.count());
        }
        return true;
    }
};

class Test_FrameReplayCases : public UnitTest{
public:
    Test_FrameReplayCases()
        : UnitTest("AIPlaysAll::FrameReplay - the recorded cases")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        const std::string folder = find_replay_cases();
        if (folder.empty()){
            return UnitTestResult(UnitTestResult::SKIPPED, "No folder FrameReplay found.");
        }
        std::string failures;
        size_t count = 0;
        for (const Filesystem::Path& item : Filesystem::list_directory(folder)){
            if (!Filesystem::is_directory(item) || !Filesystem::exists(item / "case.json")){
                continue;
            }
            count++;
            const std::string result = run_replay_case(item.string());
            logger.log("FrameReplay " + item.filename().string() + ": " + (result.empty() ? "as expected" : result));
            if (!result.empty()){
                failures += item.filename().string() + ": " + result + " ";
            }
        }
        if (count == 0){
            return UnitTestResult(UnitTestResult::SKIPPED, "No cases in " + folder + ".");
        }
        if (!failures.empty()){
            return failures;
        }
        return true;
    }
};

}   //  namespace


void add_tests_FrameReplay(UnitTestDatabase& database){
    database.add<Test_FrameReplay>();
    database.add<Test_FrameReplayCases>();
}


}
}

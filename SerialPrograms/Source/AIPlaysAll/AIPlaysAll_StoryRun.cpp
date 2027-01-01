/*  AIPlaysAll: the FireRed / LeafGreen AutoStory in the built-in mGBA, on its own
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <string.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <deque>
#include <filesystem>
#include <format>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <string_view>
#include <system_error>
#include <thread>
#include <QApplication>
#include <QCoreApplication>
#include <QString>
#include "Common/Cpp/Concurrency/VirtualClock.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Filesystem/FileIO.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/Time.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonFramework/VideoPipeline/Sources/VideoSource_MgbaLink.h"
#include "Controllers/ControllerSession.h"
#include "NintendoSwitch/Controllers/MgbaLink/NintendoSwitch_MgbaLink_Descriptor.h"
#include "NintendoSwitch/Framework/NintendoSwitch_SingleSwitchProgramSession.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Settings.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStory.h"
#include "AIPlaysAll_FrlgMemory.h"
#include "AIPlaysAll_InstancePaths.h"
#include "AIPlaysAll_MgbaBuiltIn.h"
#include "AIPlaysAll_StoryProgress.h"
#include "AIPlaysAll_StoryRun.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


const char* const PLAY_STORY_OPTION = "--play-story";


namespace{

namespace fs = std::filesystem;
using std::chrono::milliseconds;

const int EXIT_FINISHED = 0;
const int EXIT_FAILED = 1;
const int EXIT_NOT_STARTED = 2;

//  UTF-8 text <-> a path (also on Windows, where string() is not UTF-8).
fs::path utf8_path(const std::string& text){
    return fs::path(std::u8string(text.begin(), text.end()));
}
std::string path_utf8(const fs::path& path){
    const std::u8string text = path.u8string();
    return std::string(text.begin(), text.end());
}

int64_t to_ms(WallDuration duration){
    return std::chrono::duration_cast<milliseconds>(duration).count();
}
//  "3:05:09"
std::string clock_text(int64_t ms){
    const int64_t s = std::max<int64_t>(ms, 0) / 1000;
    return std::format("{}:{:02}:{:02}", s / 3600, s / 60 % 60, s % 60);
}

//  One line, without what Markdown reads in a table.
std::string cell_text(std::string text){
    for (char& c : text){
        if (c == '\n' || c == '\r'){
            c = ' ';
        }else if (c == '|'){
            c = '/';
        }
    }
    return text;
}

//  What makes two failures the same one: without the numbers in them.
std::string failure_key(const StoryRunEntry& entry){
    std::string key = entry.part_id + "\n";
    for (char c : entry.why){
        if (c < '0' || c > '9'){
            key += c;
        }
    }
    return key;
}

std::string folder_name(size_t number, const std::string& part_id, size_t step){
    return std::format("{:04}-{}-{:02}", number, part_id.empty() ? "start" : part_id, step);
}

}


//  ---------------------------------------------------------------------
//  The pure part: run.json, the entries, the report
//  ---------------------------------------------------------------------

StoryRunPlan parse_story_run_plan(const JsonObject& json, std::string& error){
    StoryRunPlan plan;
    error.clear();
    auto number = [&](const std::string& name, const JsonValue& value, double& out, double min, double max){
        double read = 0;
        if (!value.read_float(read) || !(read >= min && read <= max)){
            error = std::format("\"{}\" is not a number from {} to {}.", name, min, max);
            return;
        }
        out = read;
    };
    for (const auto& item : json){
        const std::string& name = item.first;
        const JsonValue& value = item.second;
        if (name == "game" || name == "start"){
            const std::string* text = value.to_string();
            if (text == nullptr || text->empty()){
                error = "\"" + name + "\" is not a text.";
            }else{
                (name == "game" ? plan.game : plan.start) = *text;
            }
        }else if (name == "options"){
            const JsonObject* options = value.to_object();
            if (options == nullptr){
                error = "\"options\" is not a list of options between { and }.";
            }else{
                plan.options = options->clone();
            }
        }else if (name == "real_time"){
            if (!value.read_boolean(plan.real_time)){
                error = "\"real_time\" is not true or false.";
            }
        }else if (name == "work_rate"){
            number(name, value, plan.work_rate, 0.05, 10);
        }else if (name == "stop_after_minutes"){
            number(name, value, plan.stop_after_minutes, 0, 1e6);
        }else if (name == "stop_after_game_hours"){
            number(name, value, plan.stop_after_game_hours, 0, 1e6);
        }else if (name == "stop_without_save_hours"){
            number(name, value, plan.stop_without_save_hours, 0, 1e6);
        }else{
            error = "\"" + name + "\" is not known.";
        }
        if (!error.empty()){
            return plan;
        }
    }
    if (plan.game.empty()){
        error = "\"game\" is missing: the file of your own FireRed or LeafGreen (.gba).";
    }
    return plan;
}


JsonObject story_run_entry_json(const StoryRunEntry& entry){
    JsonObject json;
    json["kind"] = entry.failure ? "failure" : "checkpoint";
    json["number"] = (int64_t)entry.number;
    json["name"] = entry.name;
    json["part"] = entry.part_id;
    json["step"] = (int64_t)entry.step;
    json["doing"] = entry.doing;
    json["played_ms"] = entry.played_ms;
    json["first_played_ms"] = entry.first_played_ms;
    json["clock_ms"] = entry.clock_ms;
    json["memory"] = entry.memory;
    if (entry.failure){
        json["why"] = entry.why;
        json["checkpoint"] = entry.checkpoint;
    }
    return json;
}
std::optional<StoryRunEntry> parse_story_run_entry(const JsonObject& json){
    StoryRunEntry entry;
    const std::string kind = json.get_string_default("kind");
    entry.failure = kind == "failure";
    entry.name = json.get_string_default("name");
    const int64_t number = json.get_integer_default("number");
    if ((!entry.failure && kind != "checkpoint") || entry.name.empty() || number <= 0){
        return std::nullopt;
    }
    entry.number = (size_t)number;
    entry.part_id = json.get_string_default("part");
    entry.step = (size_t)std::max<int64_t>(0, json.get_integer_default("step"));
    entry.doing = json.get_string_default("doing");
    entry.played_ms = json.get_integer_default("played_ms");
    entry.first_played_ms = json.get_integer_default("first_played_ms", entry.played_ms);
    entry.clock_ms = json.get_integer_default("clock_ms");
    entry.memory = json.get_string_default("memory");
    entry.why = json.get_string_default("why");
    entry.checkpoint = json.get_string_default("checkpoint");
    return entry;
}

const StoryRunEntry* find_story_checkpoint(const std::vector<StoryRunEntry>& entries, const std::string& start){
    const StoryRunEntry* found = nullptr;
    const bool is_number = !start.empty() && start.size() <= 9 &&
        std::all_of(start.begin(), start.end(), [](char c){ return c >= '0' && c <= '9'; });
    const size_t number = is_number ? (size_t)std::stoul(start) : 0;
    for (const StoryRunEntry& entry : entries){
        if (entry.failure){
            continue;
        }
        if (start == "last" ? (found == nullptr || entry.number > found->number)
            : is_number ? entry.number == number
            : entry.name == start
        ){
            found = &entry;
        }
    }
    return found;
}


std::string story_run_report(const StoryRunState& state, const std::vector<StoryRunEntry>& entries){
    std::string text = "# The Auto Story in the built-in mGBA\n\n";
    text += "- Game: " + state.game + "\n";
    text += "- Started from: " + state.started + "\n";
    text += std::format(
        "- Played in this run: {} in {} of real time ({:.1f} times as fast as a console)\n",
        clock_text(state.played_ms), clock_text(state.real_ms),
        state.real_ms > 0 ? (double)state.played_ms / (double)state.real_ms : 0.0
    );
    if (!state.end.empty()){
        text += "- Ended: " + state.end + "\n";
    }
    if (!state.now.empty()){
        text += (state.end.empty() ? "- Now: " : "- Was at: ") + state.now + "\n";
    }

    //  The failures of this run, the same ones together.
    struct Group{
        const StoryRunEntry* first;
        const StoryRunEntry* last;
        size_t count;
    };
    std::vector<Group> groups;
    std::map<std::string, size_t> known;
    size_t failures = 0;
    size_t saves = 0;
    const StoryRunEntry* last_save = nullptr;
    for (const StoryRunEntry& entry : entries){
        if (entry.number < state.first_number){
            continue;
        }
        if (!entry.failure){
            saves++;
            last_save = &entry;
            continue;
        }
        failures++;
        const auto place = known.emplace(failure_key(entry), groups.size());
        if (place.second){
            groups.push_back(Group{&entry, &entry, 1});
        }else{
            groups[place.first->second].last = &entry;
            groups[place.first->second].count++;
        }
    }
    text += std::format("- Saves kept: {}, failures: {}\n", saves, failures);
    if (last_save != nullptr){
        text += "- The last save: checkpoints/" + last_save->name + " (after " + clock_text(last_save->played_ms) + ")";
        text += (last_save->memory.empty() ? "" : ". " + cell_text(last_save->memory)) + "\n";
    }

    std::stable_sort(groups.begin(), groups.end(), [](const Group& a, const Group& b){ return a.count > b.count; });
    text += "\n## What failed\n\n";
    if (groups.empty()){
        text += "Nothing so far.\n";
    }else{
        text += "| Times | From the save at | What went wrong | Doing | Look at | Again from |\n|---|---|---|---|---|---|\n";
        for (const Group& group : groups){
            text += std::format(
                "| {} | {}, step {} | {} | {} | failures/{} | {} |\n",
                group.count, group.first->part_id, group.first->step,
                cell_text(group.first->why), cell_text(group.first->doing), group.last->name,
                group.last->checkpoint.empty() ? "a new game" : group.last->checkpoint
            );
        }
    }

    //  How long each part took: from the save at its start to the next part's.
    text += "\n## The parts\n\n| Part | Reached after | Saves | Failures |\n|---|---|---|---|\n";
    struct Part{
        std::string id;
        int64_t played_ms;
        size_t saves;
        size_t failures;
    };
    std::vector<Part> parts;
    for (const StoryRunEntry& entry : entries){
        if (entry.number < state.first_number){
            continue;
        }
        auto part = std::find_if(parts.begin(), parts.end(), [&](const Part& p){ return p.id == entry.part_id; });
        if (part == parts.end()){
            parts.push_back(Part{entry.part_id, entry.first_played_ms, 0, 0});
            part = parts.end() - 1;
        }
        (entry.failure ? part->failures : part->saves)++;
    }
    for (const Part& part : parts){
        text += std::format(
            "| {} | {} | {} | {} |\n",
            part.id.empty() ? "(the start)" : part.id, clock_text(part.played_ms), part.saves, part.failures
        );
    }
    return text;
}


//  ---------------------------------------------------------------------
//  The run
//  ---------------------------------------------------------------------

std::optional<std::string> story_run_folder(int argc, char* argv[]){
    for (int i = 1; i < argc; i++){
        if (strcmp(argv[i], PLAY_STORY_OPTION) == 0){
            return i + 1 < argc ? QString::fromLocal8Bit(argv[i + 1]).toStdString() : std::string();
        }
    }
    return std::nullopt;
}


namespace{

StoryRunPlan& the_plan(){
    static StoryRunPlan plan;
    return plan;
}
fs::path& the_folder(){
    static fs::path folder;
    return folder;
}

//  On Windows this program has no console: the report has to say it. It also
//  takes the place of the report of the run before.
void write_not_started(const fs::path& folder, const std::string& why){
    std::error_code ec;
    if (!fs::is_directory(folder, ec) || (!fs::exists(folder / "run.json", ec) && fs::exists(folder / "report.md", ec))){
        return;     //  Not a folder of ours: its report.md is someone else's.
    }
    const std::string text = "# The Auto Story in the built-in mGBA\n\nNot started: " + why + "\n";
    FileIO io;
    if (io.open(Filesystem::Path(folder / "report.md"), FileMode::WRITE | FileMode::BINARY)){
        io.write(text.data(), text.size());
    }
}

}

bool prepare_story_run(const std::string& folder){
    if (folder.empty()){
        std::cerr << PLAY_STORY_OPTION << " requires a folder with a run.json in it." << std::endl;
        return false;
    }
    std::error_code ec;
    const fs::path path = fs::absolute(utf8_path(folder), ec);
    const std::string file = path_utf8(path / "run.json");
    std::string error;
    try{
        const JsonValue json = load_json_file(file);
        if (json.is_object()){
            the_plan() = parse_story_run_plan(json.to_object_throw(file), error);
        }else{
            error = "this is not valid JSON (a comma or a quote too many or too few?).";
        }
    }catch (const Exception& e){
        error = e.message();
    }
    if (!error.empty()){
        std::cerr << file << ": " << error << std::endl;
        write_not_started(path, "run.json: " + error);
        return false;
    }
    the_folder() = path;
    if (!set_data_folder(path_utf8(path))){
        std::cerr << PLAY_STORY_OPTION << ": the folders of the program were in use already." << std::endl;
        return false;
    }
    if (!the_plan().real_time){
        start_virtual_clock(the_plan().work_rate);
    }
    return true;
}


namespace{


//  The last minute of the game, a picture for each second.
class LastMinute{
public:
    static constexpr uint64_t FRAMES_APART = 60;
    static constexpr size_t COLUMNS = 10;
    static constexpr size_t ROWS = 6;

    void add(MgbaBuiltIn::Frame frame){
        if (!frame.pixels){
            return;
        }
        std::lock_guard<std::mutex> lg(m_lock);
        //  (A number below the last one: the game was reset or a state loaded.)
        if (!m_frames.empty() && frame.number >= m_frames.back().number &&
            frame.number - m_frames.back().number < FRAMES_APART
        ){
            return;
        }
        m_frames.push_back(std::move(frame));
        while (m_frames.size() > COLUMNS * ROWS){
            m_frames.pop_front();
        }
    }
    //  Row by row, the newest at the end. False: nothing to save.
    bool save(const std::string& file) const{
        std::deque<MgbaBuiltIn::Frame> frames;
        {
            std::lock_guard<std::mutex> lg(m_lock);
            frames = m_frames;
        }
        if (frames.empty()){
            return false;
        }
        const size_t w = frames.back().width;
        const size_t h = frames.back().height;
        const size_t rows = (frames.size() + COLUMNS - 1) / COLUMNS;
        ImageRGB32 sheet(COLUMNS * (w + 2), rows * (h + 2));
        sheet.fill(0xff000000);
        for (size_t i = 0; i < frames.size(); i++){
            const MgbaBuiltIn::Frame& frame = frames[i];
            if (frame.width != w || frame.height != h){
                continue;
            }
            const size_t left = i % COLUMNS * (w + 2);
            const size_t top = i / COLUMNS * (h + 2);
            for (size_t y = 0; y < h; y++){
                for (size_t x = 0; x < w; x++){
                    sheet.pixel(left + x, top + y) = (*frame.pixels)[y * w + x];
                }
            }
        }
        return sheet.save(file);
    }

private:
    mutable std::mutex m_lock;
    std::deque<MgbaBuiltIn::Frame> m_frames;
};


//  What the game's memory says: the team, the badges, the money and the place.
std::string memory_words(MgbaBuiltIn& emulator){
    using namespace FrlgMemory;
    const ReadMemory read = [&](uint32_t address, size_t bytes){
        return emulator.read_memory(address, bytes);
    };
    std::string text;
    try{
        text = describe(read_snapshot(read), false);
        const std::vector<uint8_t> pointer = read(SAVE_BLOCK_POINTERS_ENGLISH, 4);
        const uint32_t block = pointer[0] | pointer[1] << 8 | pointer[2] << 16 | (uint32_t)pointer[3] << 24;
        if (block >= 0x02000000 && block < 0x02040000){
            //  SaveBlock1: the position (two 16-bit numbers), the map's group
            //  and number.
            const std::vector<uint8_t> place = read(block, 6);
            text += std::format(
                "{}Map {}.{} at ({}, {}).",
                text.empty() ? "" : " ", place[4], place[5],
                (int16_t)(place[0] | place[1] << 8), (int16_t)(place[2] | place[3] << 8)
            );
        }
    }catch (const Exception& e){
        text += "(not read: " + e.message() + ")";
    }
    return text;
}


class StoryRunner{
public:
    StoryRunner(QApplication& application, const StoryRunPlan& plan, const fs::path& folder)
        : m_plan(plan)
        , m_folder(folder)
        , m_logger(global_logger_tagged())
    {
        (void)application;
    }

    int run();

private:
    //  Files.
    void load_entries();
    void write_file(const fs::path& file, std::string_view data);
    void copy_program_files(const fs::path& from, const fs::path& to);
    std::string prepare_start();
    void write_report();

    //  The program tells (on its own thread).
    void on_moment(const StoryMoment& moment);
    void on_saved(const StoryMoment& moment);
    void on_failed(const StoryMoment& moment);

    //  Until "done()", the program's events, for "limit" of real time.
    template <typename Done>
    bool wait_for(milliseconds limit, const Done& done);

    static std::string doing();
    int64_t played_ms() const{ return m_played_before + to_ms(current_time() - m_start); }

private:
    const StoryRunPlan& m_plan;
    const fs::path m_folder;
    Logger& m_logger;

    NintendoSwitch::SingleSwitchProgramSession* m_session = nullptr;
    std::shared_ptr<MgbaBuiltIn> m_emulator;
    LastMinute m_last_minute;

    WallClock m_start;
    std::chrono::steady_clock::time_point m_real_start;
    int64_t m_played_before = 0;
    std::optional<JsonValue> m_start_options;

    //  Written by the program's thread too.
    std::mutex m_lock;
    std::vector<StoryRunEntry> m_entries;
    size_t m_next_number = 1;
    StoryRunState m_state;
    std::string m_checkpoint;           //  The save the game goes back to
    WallClock m_last_save;

    //  The program was told to stop. A save it notes on the way out may still
    //  be half written in the emulator.
    std::atomic<bool> m_stopping{false};
};


//  As it is, byte for byte (string_to_file() is for text only).
void StoryRunner::write_file(const fs::path& file, std::string_view data){
    FileIO io;
    if (!io.open(Filesystem::Path(file), FileMode::WRITE | FileMode::BINARY) ||
        io.write(data.data(), data.size()) != data.size()
    ){
        m_logger.log("Story run: could not write " + path_utf8(file) + ".", COLOR_RED);
    }
}

void StoryRunner::load_entries(){
    for (const char* kind : {"checkpoints", "failures"}){
        std::error_code ec;
        for (const fs::directory_entry& item : fs::directory_iterator(m_folder / kind, ec)){
            const fs::path about = item.path() / "about.json";
            if (!fs::exists(about, ec)){
                continue;
            }
            try{
                const JsonValue json = load_json_file(path_utf8(about));
                std::optional<StoryRunEntry> entry = parse_story_run_entry(json.to_object_throw());
                if (entry){
                    m_entries.push_back(std::move(*entry));
                }
            }catch (const Exception& e){
                m_logger.log("Story run: " + path_utf8(about) + ": " + e.message(), COLOR_RED);
            }
        }
    }
    std::sort(m_entries.begin(), m_entries.end(), [](const StoryRunEntry& a, const StoryRunEntry& b){
        return a.number < b.number;
    });
    m_next_number = m_entries.empty() ? 1 : m_entries.back().number + 1;
    m_state.first_number = m_next_number;
}

//  The files the AutoStory keeps next to the settings.
void StoryRunner::copy_program_files(const fs::path& from, const fs::path& to){
    std::error_code ec;
    fs::create_directories(to, ec);
    for (const fs::directory_entry& item : fs::directory_iterator(from, ec)){
        const std::string name = path_utf8(item.path().filename());
        if (name.starts_with("PokemonFRLG-") && item.is_regular_file(ec)){
            fs::copy_file(item.path(), to / item.path().filename(), fs::copy_options::overwrite_existing, ec);
            if (ec){
                m_logger.log("Story run: could not copy " + name + ": " + ec.message(), COLOR_RED);
            }
        }
    }
}

//  Puts the save and the files of the start in place. Returns what is wrong.
std::string StoryRunner::prepare_start(){
    const fs::path save = m_folder / "game.sav";
    const fs::path settings = utf8_path(SETTINGS_PATH());
    const StoryRunEntry* from = m_plan.start == "new" ? nullptr : find_story_checkpoint(m_entries, m_plan.start);
    if (from == nullptr && m_plan.start != "new" && m_plan.start != "last"){
        return "There is no checkpoint \"" + m_plan.start + "\".";
    }

    //  What is there now is of another moment of the story.
    std::error_code ec;
    if (fs::exists(save, ec)){
        fs::rename(save, m_folder / "game-before-this-run.sav", ec);
        if (ec){
            return "Could not move game.sav: " + ec.message();
        }
    }
    std::vector<fs::path> old_files;
    for (const fs::directory_entry& item : fs::directory_iterator(settings, ec)){
        if (path_utf8(item.path().filename()).starts_with("PokemonFRLG-")){
            old_files.push_back(item.path());
        }
    }
    for (const fs::path& file : old_files){
        fs::remove(file, ec);
    }

    if (from == nullptr){
        m_state.started = "a new game";
        return "";
    }
    const fs::path checkpoint = m_folder / "checkpoints" / utf8_path(from->name);
    fs::copy_file(checkpoint / "game.sav", save, fs::copy_options::overwrite_existing, ec);
    if (ec){
        return "Could not copy the save of checkpoint " + from->name + ": " + ec.message();
    }
    copy_program_files(checkpoint / "UserSettings", settings);
    try{
        m_start_options = load_json_file(path_utf8(checkpoint / "options.json"));
    }catch (const Exception& e){
        return e.message();
    }
    //  The program's files have times in them (the round of the League that
    //  was lost, ...), and the clock of the run that made this checkpoint was
    //  ahead of the real one: go on from there.
    if (VirtualClock* clock = virtual_clock()){
        clock->skip_to(WallClock(std::chrono::duration_cast<WallDuration>(milliseconds(from->clock_ms))));
    }
    m_played_before = from->played_ms;
    m_checkpoint = from->name;
    m_state.started = "checkpoint " + from->name;
    return "";
}


std::string StoryRunner::doing(){
    const StoryProgress progress = story_progress();
    if (progress.part_id.empty()){
        return "";
    }
    return std::format(
        "{} ({}), step {} of {}{}{}",
        progress.part, progress.part_id, progress.step, progress.step_count,
        progress.doing.empty() ? "" : ": ", progress.doing
    );
}

void StoryRunner::write_report(){
    std::string text;
    {
        std::lock_guard<std::mutex> lg(m_lock);
        m_state.played_ms = to_ms(current_time() - m_start);
        m_state.real_ms = std::chrono::duration_cast<milliseconds>(std::chrono::steady_clock::now() - m_real_start).count();
        const std::string now = doing();
        if (!now.empty()){
            m_state.now = now;
        }
        text = story_run_report(m_state, m_entries);
    }
    write_file(m_folder / "report.md", text);
}


void StoryRunner::on_moment(const StoryMoment& moment){
    try{
        if (moment.kind == StoryMoment::Kind::SAVED){
            if (m_stopping.load(std::memory_order_acquire)){
                m_logger.log("Story run: saved while it was stopped: not a checkpoint, the one before stays the last.");
                return;
            }
            on_saved(moment);
        }else{
            on_failed(moment);
        }
    }catch (const std::exception& e){
        m_logger.log(std::string("Story run: ") + e.what(), COLOR_RED);
    }catch (const Exception& e){
        //  (Never into the program: it goes on as it would without us.)
        m_logger.log("Story run: " + e.message(), COLOR_RED);
    }
}

void StoryRunner::on_saved(const StoryMoment& moment){
    StoryRunEntry entry;
    entry.part_id = moment.part_id;
    entry.step = moment.step;
    entry.doing = doing();
    entry.played_ms = played_ms();
    entry.first_played_ms = entry.played_ms;
    entry.clock_ms = to_ms(current_time().time_since_epoch());
    entry.memory = memory_words(*m_emulator);

    //  Training saves at the same step again and again: only the newest stays.
    std::string replaces;
    {
        std::lock_guard<std::mutex> lg(m_lock);
        m_last_save = current_time();
        entry.number = m_next_number++;
        if (!m_entries.empty()){
            const StoryRunEntry& last = m_entries.back();
            if (!last.failure && last.number >= m_state.first_number &&
                last.part_id == entry.part_id && last.step == entry.step
            ){
                replaces = last.name;
                entry.first_played_ms = last.first_played_ms;
            }
        }
    }
    entry.name = folder_name(entry.number, entry.part_id, entry.step);

    const fs::path folder = m_folder / "checkpoints" / utf8_path(entry.name);
    std::error_code ec;
    fs::create_directories(folder, ec);
    const std::vector<uint8_t> save = m_emulator->save_data();
    write_file(folder / "game.sav", std::string_view((const char*)save.data(), save.size()));
    write_file(folder / "options.json", m_session->to_json().dump());
    copy_program_files(utf8_path(SETTINGS_PATH()), folder / "UserSettings");
    //  Last: a folder with it is whole.
    write_file(folder / "about.json", story_run_entry_json(entry).dump());

    {
        std::lock_guard<std::mutex> lg(m_lock);
        m_checkpoint = entry.name;
        if (!replaces.empty()){
            std::erase_if(m_entries, [&](const StoryRunEntry& old){ return old.name == replaces; });
        }
        m_entries.push_back(entry);
    }
    if (!replaces.empty()){
        fs::remove_all(m_folder / "checkpoints" / utf8_path(replaces), ec);
    }
    m_logger.log("Story run: checkpoint " + entry.name + " after " + clock_text(entry.played_ms) + ". " + entry.memory, COLOR_BLUE);
}

void StoryRunner::on_failed(const StoryMoment& moment){
    StoryRunEntry entry;
    entry.failure = true;
    entry.part_id = moment.part_id;
    entry.step = moment.step;
    entry.why = moment.why;
    entry.doing = doing();
    entry.played_ms = played_ms();
    entry.first_played_ms = entry.played_ms;
    entry.clock_ms = to_ms(current_time().time_since_epoch());
    entry.memory = memory_words(*m_emulator);
    {
        std::lock_guard<std::mutex> lg(m_lock);
        entry.number = m_next_number++;
        entry.checkpoint = m_checkpoint;
    }
    entry.name = folder_name(entry.number, entry.part_id, entry.step);

    const fs::path folder = m_folder / "failures" / utf8_path(entry.name);
    std::error_code ec;
    fs::create_directories(folder, ec);
    const std::string state = m_emulator->command("SAVE " + path_utf8(folder / "game.state"));
    if (state.starts_with("ERR")){
        m_logger.log("Story run: no save state of the failure: " + state, COLOR_RED);
    }
    m_last_minute.add(m_emulator->latest_frame());
    m_last_minute.save(path_utf8(folder / "last-minute.png"));
    if (!moment.picture.empty()){
        fs::copy_file(utf8_path(moment.picture), folder / utf8_path(moment.picture).filename(), ec);
    }
    write_file(folder / "about.json", story_run_entry_json(entry).dump());
    {
        std::lock_guard<std::mutex> lg(m_lock);
        m_entries.push_back(entry);
    }
    m_logger.log("Story run: failure " + entry.name + " after " + clock_text(entry.played_ms) + ": " + entry.why, COLOR_RED);
}


template <typename Done>
bool StoryRunner::wait_for(milliseconds limit, const Done& done){
    const auto end = std::chrono::steady_clock::now() + limit;
    while (!done()){
        if (std::chrono::steady_clock::now() >= end){
            return false;
        }
        QCoreApplication::processEvents();
        //  (Of real time: this thread does not take part in the clock.)
        std::this_thread::sleep_for(milliseconds(5));
    }
    return true;
}


int StoryRunner::run(){
    using namespace NintendoSwitch;

    auto refuse = [&](const std::string& why){
        m_logger.log("Story run: not started: " + why, COLOR_RED);
        std::cerr << PLAY_STORY_OPTION << ": not started: " << why << std::endl;
        write_not_started(m_folder, why);
        return EXIT_NOT_STARTED;
    };

    //  While this thread gets the game and the program ready, the others only
    //  wait: without this the clock would run off (19 minutes in half a second).
    std::optional<ClockThread> getting_ready(std::in_place);

    std::error_code ec;
    fs::remove(m_folder / "stop", ec);
    fs::create_directories(m_folder / "checkpoints", ec);
    fs::create_directories(m_folder / "failures", ec);
    load_entries();
    std::string error = prepare_start();
    if (!error.empty()){
        return refuse(error);
    }
    m_real_start = std::chrono::steady_clock::now();
    m_start = current_time();
    const VirtualClock* clock = virtual_clock();
    const VirtualClock::Stats clock_before = clock != nullptr ? clock->stats() : VirtualClock::Stats();

    //  The emulator first, with the save in the folder: the video source finds
    //  the one that runs.
    const std::string game = path_utf8(m_folder / utf8_path(m_plan.game));
    m_emulator = builtin_mgba(game, path_utf8(m_folder / "game.sav"));
    if (!m_emulator->ok()){
        return refuse(m_emulator->error());
    }
    const std::string code = m_emulator->game_code();
    m_state.game = m_emulator->game_title() + " (" + code + ")";

    //  These two do not follow the settings folder by themselves.
    GlobalSettings::instance().STATS_FILE.set(SETTINGS_PATH() + "PA-Stats.txt");
    GlobalSettings::instance().TEMP_FOLDER.set(path_utf8(m_folder / "TempFiles") + "/");
    //  Not fitted to how busy this computer is or to earlier runs: what fails
    //  must fail again from its checkpoint.
    GlobalSettings::instance().WAIT_TIMES.set(WaitTimesMode::AS_WRITTEN);
    PokemonFRLG::GameSettings::instance().DEVICE.set(PokemonFRLG::GameSettings::Device::GbaEmulator);
    const std::unique_ptr<PanelDescriptor> panel =
        make_SingleSwitchProgram<PokemonFRLG::AutoStory>();
    SingleSwitchProgramSession session(dynamic_cast<const SingleSwitchProgramDescriptor&>(*panel));
    m_session = &session;
    {
        JsonValue json = m_start_options ? std::move(*m_start_options) : session.to_json();
        JsonObject* options = json.to_object();
        if (options == nullptr){
            return refuse("The options of the checkpoint are not readable.");
        }
        const JsonValue known_json = session.to_json();
        const JsonObject& known = known_json.to_object_throw();
        //  Not the picture and the controller of the checkpoint: they name the
        //  game file by its full path, so a checkpoint copied to another folder
        //  would start a second emulator there, without its save.
        if (const JsonValue* console = known.get_value("ConsoleSetup")){
            (*options)["ConsoleSetup"] = console->clone();
        }
        (*options)["NEW_GAME"] = !m_start_options;
        //  The cartridge says which of the two it is.
        const std::string version = code.starts_with("BPR") ? "firered" : code.starts_with("BPG") ? "leafgreen" : "";
        if (!version.empty()){
            const JsonValue* asked = m_plan.options.get_value("GAME_VERSION");
            if (asked != nullptr && *asked != JsonValue(version)){
                return refuse("The game file is " + version + ", but the option \"GAME_VERSION\" is " + asked->dump() + ".");
            }
            (*options)["GAME_VERSION"] = version;
        }else{
            m_state.game += ", which is not FireRed or LeafGreen";
        }
        for (const auto& item : m_plan.options){
            if (known.get_value(item.first) == nullptr){
                std::string names;
                for (const auto& name : known){
                    names += (names.empty() ? "" : ", ") + name.first;
                }
                return refuse("The Auto Story has no option \"" + item.first + "\". It has: " + names + ".");
            }
            (*options)[item.first] = item.second.clone();
        }
        session.load_json(json);
        //  A value the option does not know is left out without a word.
        const JsonValue now_json = session.to_json();
        for (const auto& item : m_plan.options){
            const JsonValue& now = now_json.to_object_throw().get_value_throw(item.first);
            double number_now = 0, number_asked = 0;
            const bool same_number =
                now.read_float(number_now) && item.second.read_float(number_asked) && number_now == number_asked;
            if (now != item.second && !same_number){
                return refuse(
                    "The option \"" + item.first + "\" cannot be " + item.second.dump() + "; it stays " + now.dump() + "."
                );
            }
        }
    }

    set_story_follower([this](const StoryMoment& moment){ on_moment(moment); });
    m_last_save = current_time();
    session.system().video().set_source(std::make_shared<VideoSourceDescriptor_MgbaBuiltIn>(game));
    session.system().controller(0).set_device(std::make_shared<ControllerDescriptor_MgbaLink>());
    int code_out = EXIT_FAILED;
    getting_ready.reset();
    if (!wait_for(std::chrono::seconds(60), [&]{
        return session.system().controller(0).ready() && (bool)session.system().video().snapshot();
    })){
        error = "The emulator gave no picture or took no buttons within a minute.";
    }else if (running_builtin_mgba() != m_emulator){
        error = "Another game took the place of this one in the emulator.";
    }else{
        error = session.start_program();
    }
    if (!error.empty()){
        code_out = refuse(error);
    }else{
        //  Until it ends, or until it is asked to.
        std::string stop_why;
        auto next_report = std::chrono::steady_clock::now();
        auto next_look = next_report;
        wait_for(std::chrono::hours(24 * 365), [&]{
            m_last_minute.add(m_emulator->latest_frame());
            const auto now = std::chrono::steady_clock::now();
            if (now >= next_report){
                next_report = now + std::chrono::seconds(20);
                write_report();
            }
            if (now >= next_look && stop_why.empty()){
                next_look = now + std::chrono::seconds(1);
                const double played = (double)to_ms(current_time() - m_start) / 3600000;
                const double real = (double)std::chrono::duration_cast<milliseconds>(now - m_real_start).count() / 60000;
                WallClock last_save;
                {
                    std::lock_guard<std::mutex> lg(m_lock);
                    last_save = m_last_save;
                }
                const double without_save = (double)to_ms(current_time() - last_save) / 3600000;
                std::error_code look;
                if (fs::exists(m_folder / "stop", look)){
                    stop_why = "stopped by the file \"stop\"";
                }else if (m_plan.stop_after_minutes > 0 && real >= m_plan.stop_after_minutes){
                    stop_why = std::format("stopped after {} minutes, as asked", m_plan.stop_after_minutes);
                }else if (m_plan.stop_after_game_hours > 0 && played >= m_plan.stop_after_game_hours){
                    stop_why = std::format("stopped after {} hours of the game, as asked", m_plan.stop_after_game_hours);
                }else if (m_plan.stop_without_save_hours > 0 && without_save >= m_plan.stop_without_save_hours){
                    stop_why = std::format("stuck: {} hours of the game without a save", m_plan.stop_without_save_hours);
                    on_moment({StoryMoment::Kind::FAILED, "", 0, stop_why, ""});
                    code_out = EXIT_FAILED;
                }
                if (!stop_why.empty()){
                    m_logger.log("Story run: " + stop_why + ".", COLOR_BLUE);
                    m_stopping.store(true, std::memory_order_release);
                    session.stop_program();
                }
            }
            return session.current_state() == ProgramState::STOPPED;
        });
        const std::string failed = session.last_error();
        if (stop_why.empty() && !failed.empty()){
            //  Not a step of the story that failed (the new game, the check at
            //  the start): nobody told of it yet.
            bool told;
            {
                std::lock_guard<std::mutex> lg(m_lock);
                told = !m_entries.empty() && m_entries.back().failure && failed.find(m_entries.back().why) != std::string::npos;
            }
            if (!told){
                on_moment({StoryMoment::Kind::FAILED, "", 0, failed, ""});
            }
        }
        std::string end;
        if (!stop_why.empty()){
            end = stop_why;
            code_out = stop_why.starts_with("stuck") ? EXIT_FAILED : EXIT_FINISHED;
        }else if (!failed.empty()){
            end = "the program stopped with an error: " + cell_text(failed);
            code_out = EXIT_FAILED;
        }else{
            //  The AutoStory ends without a reason when it is done. With one, it
            //  gave up: options it could not set, or too much memory in use.
            const std::string reason = program_run().reason;
            if (reason.empty()){
                end = "the story went as far as asked";
                code_out = EXIT_FINISHED;
            }else{
                on_moment({StoryMoment::Kind::FAILED, "", 0, reason, ""});
                end = "the program ended early: " + cell_text(reason);
                code_out = EXIT_FAILED;
            }
        }
        {
            std::lock_guard<std::mutex> lg(m_lock);
            m_state.end = end;
        }
        write_report();
        m_logger.log("Story run ended: " + end, code_out == EXIT_FINISHED ? COLOR_BLUE : COLOR_RED);
        if (clock != nullptr){
            const VirtualClock::Stats stats = clock->stats();
            m_logger.log(std::format(
                "Story run: {} on the clock in {} of real time; it skipped {} in {} steps.",
                clock_text(to_ms(stats.elapsed - clock_before.elapsed)), clock_text(to_ms(stats.real - clock_before.real)),
                clock_text(to_ms(stats.jumped - clock_before.jumped)), stats.jumps - clock_before.jumps
            ));
        }
    }

    session.try_shutdown();
    set_story_follower({});
    m_session = nullptr;
    m_emulator.reset();
    return code_out;
}

}


int run_story(QApplication& application){
    int code;
    {
        StoryRunner runner(application, the_plan(), the_folder());
        code = runner.run();
    }
    stop_builtin_mgba();
    return code;
}


//  ---------------------------------------------------------------------
//  Tests
//  ---------------------------------------------------------------------

namespace{

class Test_StoryRun : public UnitTest{
public:
    Test_StoryRun()
        : UnitTest("AIPlaysAll::StoryRun - the plan, the checkpoints and the report")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += (failures.empty() ? "" : "; ") + what;
            }
        };

        std::string error;
        auto plan_of = [&](const std::string& text){
            const JsonValue json = parse_json(text);
            return parse_story_run_plan(json.to_object_throw(), error);
        };
        StoryRunPlan plan = plan_of("{\"game\": \"a.gba\", \"options\": {\"RETRIES\": 2}, \"stop_after_game_hours\": 1.5, \"real_time\": true}");
        check(error.empty(), "a good plan: " + error);
        check(plan.game == "a.gba" && plan.start == "last" && plan.real_time && plan.stop_after_game_hours == 1.5, "what it says");
        check(plan.options.get_integer_default("RETRIES") == 2, "its options");
        plan_of("{}");
        check(error.find("\"game\" is missing") == 0, "no game: " + error);
        plan_of("{\"game\": \"a.gba\", \"strat\": \"new\"}");
        check(error == "\"strat\" is not known.", "a typing mistake: " + error);
        plan_of("{\"game\": \"a.gba\", \"work_rate\": 0}");
        check(error.find("\"work_rate\" is not a number from") == 0, "a clock that stands still: " + error);

        std::vector<StoryRunEntry> entries;
        auto add = [&](bool failure, const std::string& part, size_t step, int64_t minutes, const std::string& why){
            StoryRunEntry entry;
            entry.failure = failure;
            entry.number = entries.size() + 1;
            entry.part_id = part;
            entry.step = step;
            entry.name = folder_name(entry.number, part, step);
            entry.played_ms = minutes * 60000;
            entry.first_played_ms = entry.played_ms;
            entry.why = why;
            entry.doing = "Walk | a";
            entry.checkpoint = failure ? "0001-C0_01-01" : "";
            entries.push_back(entry);
        };
        add(false, "C0_01", 1, 10, "");
        add(true, "C0_01", 1, 12, "Player does not move after 3 tries.");
        add(true, "C0_01", 1, 14, "No text box.");
        add(true, "C0_01", 1, 16, "Player does not move after 4 tries.");
        add(false, "C1_02", 5, 90, "");
        entries.back().first_played_ms = 61 * 60000;    //  The training there saved more than once.
        entries.back().clock_ms = 1798000000000;

        const std::optional<StoryRunEntry> read = parse_story_run_entry(story_run_entry_json(entries[1]));
        check(read && read->failure && read->number == 2 && read->name == entries[1].name && read->why == entries[1].why &&
            read->checkpoint == entries[1].checkpoint && read->played_ms == entries[1].played_ms, "an entry there and back");
        const std::optional<StoryRunEntry> save = parse_story_run_entry(story_run_entry_json(entries[4]));
        check(save && !save->failure && save->first_played_ms == 61 * 60000 && save->played_ms == 90 * 60000 &&
            save->clock_ms == 1798000000000, "a save there and back");
        check(!parse_story_run_entry(JsonObject()), "not an entry");

        const StoryRunEntry* found = find_story_checkpoint(entries, "last");
        check(found != nullptr && found->name == "0005-C1_02-05", "the last checkpoint");
        found = find_story_checkpoint(entries, "1");
        check(found != nullptr && found->name == "0001-C0_01-01", "a checkpoint by its number");
        check(find_story_checkpoint(entries, "0005-C1_02-05") == &entries[4], "a checkpoint by its name");
        check(find_story_checkpoint(entries, "2") == nullptr, "a failure is no checkpoint");
        check(find_story_checkpoint({}, "last") == nullptr, "none yet");

        StoryRunState state;
        state.game = "POKEMON FIRE (BPRE)";
        state.started = "a new game";
        state.now = "somewhere";
        state.played_ms = 3600000;
        state.real_ms = 600000;
        state.first_number = 1;
        const std::string report = story_run_report(state, entries);
        check(report.find("1:00:00 in 0:10:00 of real time (6.0 times as fast") != std::string::npos, "the speed: " + report);
        check(report.find("Saves kept: 2, failures: 3") != std::string::npos, "the counts: " + report);
        const size_t twice = report.find("| 2 | C0_01, step 1 | Player does not move after 3 tries. | Walk / a | failures/0004-C0_01-01 | 0001-C0_01-01 |");
        const size_t once = report.find("| 1 | C0_01, step 1 | No text box.");
        check(twice != std::string::npos && once != std::string::npos && twice < once, "the failures: " + report);
        check(report.find("| C1_02 | 1:01:00 | 1 | 0 |") != std::string::npos, "the parts: " + report);
        state.first_number = 5;
        check(story_run_report(state, entries).find("Nothing so far.") != std::string::npos, "only this run");

        return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
    }
};

}

void add_tests_StoryRun(UnitTestDatabase& database){
    database.add<Test_StoryRun>();
}


}
}

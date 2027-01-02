/*  AIPlaysAll: where a story program is, for the stream
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cctype>
#include <chrono>
#include <map>
#include <mutex>
#include "Common/Cpp/Time.h"
#include "AIPlaysAll_Twitch.h"
#include "AIPlaysAll_StoryProgress.h"
#include "AIPlaysAll_StuckWatch.h"
#include "AIPlaysAll_TimeLeft.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

std::mutex& progress_lock(){
    static std::mutex lock;
    return lock;
}
StoryProgress& progress_now(){
    static StoryProgress progress;
    return progress;
}
int64_t now_ms(){
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        current_time().time_since_epoch()
    ).count();
}

}


void story_progress_start(const std::string& game, const std::vector<std::string>& badges){
    //  (How long the story still takes.)
    TimeLeft::story_started(game);
    std::lock_guard<std::mutex> lg(progress_lock());
    StoryProgress& progress = progress_now();
    progress = StoryProgress();
    progress.running = true;
    progress.game = game;
    progress.badges = badges;
    progress.badges_had.assign(badges.size(), false);
    progress.badges_won_when.assign(badges.size(), 0);
    progress.started_when = now_ms();
}

void story_progress_part(
    int chapter, const std::string& id, const std::string& title,
    size_t number, size_t count, size_t badges_had
){
    TimeLeft::story_part(id, title, number, count);
    std::lock_guard<std::mutex> lg(progress_lock());
    StoryProgress& progress = progress_now();
    progress.chapter = chapter;
    progress.part_id = id;
    progress.part = title;
    progress.part_number = number;
    progress.part_count = count;
    progress.step = 0;
    progress.step_count = 0;
    progress.doing.clear();
    const bool first = progress.first_part_number == 0;
    const int64_t now = now_ms();
    progress.badges_won_when.resize(progress.badges_had.size(), 0);
    for (size_t i = 0; i < progress.badges_had.size(); i++){
        const bool had = i < badges_had;
        if (!first && had && !progress.badges_had[i]){
            progress.badges_won_when[i] = now;
        }
        if (!had){
            progress.badges_won_when[i] = 0;
        }
        progress.badges_had[i] = had;
    }
    if (first){
        progress.first_part_number = number;
        progress.first_chapter = chapter;
        progress.first_part = title;
    }
    if (progress.badges_at_start < 0){
        progress.badges_at_start = (int)std::min(badges_had, progress.badges_had.size());
    }
}

void story_progress_step(size_t step, size_t count, const std::string& doing){
    TimeLeft::story_step(step, count);
    std::lock_guard<std::mutex> lg(progress_lock());
    StoryProgress& progress = progress_now();
    progress.step = step;
    progress.step_count = count;
    progress.doing = doing;
}

void story_progress_saved(const std::string& where){
    std::lock_guard<std::mutex> lg(progress_lock());
    StoryProgress& progress = progress_now();
    progress.saved_at = where;
    progress.saved_when = now_ms();
    //  Saved: whatever went wrong before is behind.
    progress.note.clear();
}

void story_progress_note(const std::string& note){
    std::lock_guard<std::mutex> lg(progress_lock());
    progress_now().note = note;
}

void story_progress_badge(const std::string& badge){
    std::lock_guard<std::mutex> lg(progress_lock());
    StoryProgress& progress = progress_now();
    if (!progress.running){
        return;
    }
    for (size_t i = 0; i < progress.badges.size() && i < progress.badges_had.size(); i++){
        if (progress.badges[i] != badge){
            continue;
        }
        if (!progress.badges_had[i]){
            progress.badges_had[i] = true;
            progress.badges_won_when.resize(progress.badges_had.size(), 0);
            progress.badges_won_when[i] = now_ms();
        }
        return;
    }
}

namespace{
StoryProgress& progress_last(){
    static StoryProgress progress;
    return progress;
}
}

void story_progress_end(){
    TimeLeft::story_ended();
    std::lock_guard<std::mutex> lg(progress_lock());
    if (progress_now().running){
        progress_last() = progress_now();
        progress_last().running = false;
    }
    progress_now() = StoryProgress();
}

StoryProgress last_story_progress(){
    std::lock_guard<std::mutex> lg(progress_lock());
    return progress_now().running ? progress_now() : progress_last();
}

StoryProgress story_progress(){
    std::lock_guard<std::mutex> lg(progress_lock());
    return progress_now();
}


namespace{
std::function<void(const StoryMoment&)>& story_follower(){
    static std::function<void(const StoryMoment&)> follower;
    return follower;
}
}
void set_story_follower(std::function<void(const StoryMoment& moment)> follower){
    std::lock_guard<std::mutex> lg(progress_lock());
    story_follower() = std::move(follower);
}
void story_moment(const StoryMoment& moment){
    std::function<void(const StoryMoment&)> follower;
    {
        std::lock_guard<std::mutex> lg(progress_lock());
        follower = story_follower();
    }
    if (follower){
        follower(moment);
    }
}


namespace{
ProgramRun& run_now(){
    static ProgramRun run;
    return run;
}
}

void program_run_started(const std::string& title){
    std::lock_guard<std::mutex> lg(progress_lock());
    ProgramRun& run = run_now();
    run.running = true;
    run.title = title;
    run.started_when = now_ms();
    run.reason.clear();
}
void program_run_ended(ProgramRunEnd end, const std::string& reason){
    std::lock_guard<std::mutex> lg(progress_lock());
    ProgramRun& run = run_now();
    run.running = false;
    run.ended_when = now_ms();
    run.end = end;
    run.reason = reason;
}
ProgramRun program_run(){
    std::lock_guard<std::mutex> lg(progress_lock());
    return run_now();
}

std::string reason_for_viewers(const std::string& reason, size_t max){
    std::string line = reason.substr(0, reason.find_first_of("\r\n"));
    //  Never a path, an address or a link on the stream.
    if (line.find('\\') != std::string::npos || line.find(":/") != std::string::npos || line.find('@') != std::string::npos){
        return "";
    }
    //  Whitespace at both ends.
    const size_t first = line.find_first_not_of(" \t");
    if (first == std::string::npos){
        return "";
    }
    line = line.substr(first, line.find_last_not_of(" \t") - first + 1);
    if (line.size() <= max){
        return line;
    }
    //  Cut at the last space before "max" (a word is not cut in two), and
    //  never inside a character of more than one byte.
    size_t cut = max >= 3 ? max - 3 : 0;
    const size_t space = line.rfind(' ', cut);
    if (space != std::string::npos && space > cut / 2){
        cut = space;
    }
    while (cut > 0 && ((unsigned char)line[cut] & 0xC0) == 0x80){
        cut--;
    }
    line.resize(cut);
    while (!line.empty() && (line.back() == ' ' || line.back() == ',' || line.back() == '.' || line.back() == ':')){
        line.pop_back();
    }
    return line + "...";
}


namespace{

RunResets& resets_now(){
    static RunResets resets;
    return resets;
}

}

void run_resets_start(const std::string& program, int retries){
    std::lock_guard<std::mutex> lg(progress_lock());
    RunResets& resets = resets_now();
    resets = RunResets();
    resets.known = true;
    resets.running = true;
    resets.program = program;
    resets.retries = retries;
}

void run_resets_count(){
    {
        std::lock_guard<std::mutex> lg(progress_lock());
        resets_now().resets++;
    }
    //  For the warning when a run keeps going back (AIPlaysAll_StuckWatch.h).
    note_run_recovery("Back to the last save");
}

void run_resets_end(){
    std::lock_guard<std::mutex> lg(progress_lock());
    resets_now().running = false;
}

RunResets run_resets(){
    std::lock_guard<std::mutex> lg(progress_lock());
    return resets_now();
}


namespace{

std::map<std::string, std::string>& titles_now(){
    static std::map<std::string, std::string> titles;
    return titles;
}

}

void remember_program_title(const std::string& identifier, const std::string& title){
    if (identifier.empty() || title.empty()){
        return;
    }
    std::lock_guard<std::mutex> lg(progress_lock());
    titles_now()[identifier] = title;
}

std::string program_title(const std::string& identifier){
    std::lock_guard<std::mutex> lg(progress_lock());
    const auto iter = titles_now().find(identifier);
    return iter == titles_now().end() ? std::string() : iter->second;
}


size_t badges_had_count(const StoryProgress& progress){
    size_t had = 0;
    for (size_t i = 0; i < progress.badges.size() && i < progress.badges_had.size(); i++){
        had += progress.badges_had[i] ? 1 : 0;
    }
    return had;
}

std::string short_duration(int64_t ms){
    const int64_t seconds = std::max<int64_t>(0, ms / 1000);
    const int64_t h = seconds / 3600;
    const int64_t m = seconds / 60 % 60;
    const int64_t s = seconds % 60;
    if (h > 0){
        return std::to_string(h) + "h " + std::to_string(m) + "m";
    }
    if (m > 0){
        return std::to_string(m) + "m " + std::to_string(s) + "s";
    }
    return std::to_string(s) + "s";
}

std::string story_run_summary(const StoryProgress& progress){
    if (progress.first_part_number == 0){
        return "";
    }
    const auto place = [](int chapter, const std::string& part){
        return chapter > 0 ? "Chapter " + std::to_string(chapter) + ": " + part : part;
    };
    std::string text = progress.part_number == progress.first_part_number
        ? "Stayed at " + place(progress.chapter, progress.part)
        : place(progress.first_chapter, progress.first_part) + " to " + place(progress.chapter, progress.part);
    std::string won;
    size_t count = 0;
    for (size_t i = 0; i < progress.badges.size() && i < progress.badges_won_when.size(); i++){
        const int64_t when = progress.badges_won_when[i];
        if (when <= 0){
            continue;
        }
        count++;
        won += won.empty() ? "" : ", ";
        won += progress.badges[i];
        if (progress.started_when > 0 && when > progress.started_when){
            won += " at " + short_duration(when - progress.started_when);
        }
    }
    if (count > 0){
        text += ", " + std::to_string(count) + (count == 1 ? " new badge (" : " new badges (") + won + ")";
    }else if (!progress.badges.empty()){
        text += ", no new badge";
    }
    if (!progress.badges.empty()){
        text += ", " + std::to_string(badges_had_count(progress)) + "/" + std::to_string(progress.badges.size()) + " badges";
    }
    return text;
}

std::vector<size_t> BadgeWatch::new_badges(const StoryProgress& progress){
    std::vector<size_t> out;
    if (!progress.running || progress.part_number == 0){
        return out;
    }
    const size_t had = badges_had_count(progress);
    if (progress.started_when != m_started){
        //  (From the badges it had at its first part, also when this is
        //  called first a moment after a badge.)
        m_started = progress.started_when;
        m_seen = progress.badges_at_start >= 0 ? (size_t)progress.badges_at_start : had;
    }
    for (size_t i = m_seen; i < had && i < progress.badges.size(); i++){
        out.push_back(i);
    }
    m_seen = had;
    return out;
}


std::string badge_of_title(const std::string& title){
    const std::string BADGE = " Badge";
    size_t at = title.find(BADGE);
    while (at != std::string::npos){
        //  " Badge" as a word ("Badges" too, not "Badger").
        const size_t after = at + BADGE.size();
        const bool word_end = after >= title.size() || !std::isalpha((unsigned char)title[after]) || title[after] == 's';
        size_t begin = at;
        while (begin > 0 && std::isalpha((unsigned char)title[begin - 1])){
            begin--;
        }
        if (word_end && begin < at && std::isupper((unsigned char)title[begin])){
            return title.substr(begin, at - begin);
        }
        at = title.find(BADGE, at + 1);
    }
    return "";
}


namespace{

std::string number(size_t value){
    return std::to_string(value);
}

std::string ago(int64_t ms){
    const int64_t minutes = ms / 60000;
    if (minutes < 1){
        return "just now";
    }
    if (minutes < 60){
        return std::to_string(minutes) + " min ago";
    }
    return std::to_string(minutes / 60) + " h " + std::to_string(minutes % 60) + " min ago";
}

}

std::string story_progress_json(const StoryProgress& progress, int64_t now){
    using Twitch::json_escaped;
    std::string out = "{\"running\":";
    out += progress.running ? "true" : "false";
    if (!progress.running){
        return out + "}";
    }
    out += ",\"game\":\"" + json_escaped(progress.game) + "\"";
    out += ",\"chapter\":" + std::to_string(progress.chapter);
    out += ",\"part\":\"" + json_escaped(progress.part) + "\"";
    out += ",\"part_id\":\"" + json_escaped(progress.part_id) + "\"";
    out += ",\"part_number\":" + number(progress.part_number);
    out += ",\"part_count\":" + number(progress.part_count);
    out += ",\"step\":" + number(progress.step);
    out += ",\"step_count\":" + number(progress.step_count);
    out += ",\"doing\":\"" + json_escaped(progress.doing) + "\"";
    out += ",\"saved_at\":\"" + json_escaped(progress.saved_at) + "\"";
    out += ",\"saved_ago_ms\":" + std::to_string(progress.saved_when > 0 ? std::max<int64_t>(0, now - progress.saved_when) : -1);
    out += ",\"running_ms\":" + std::to_string(progress.started_when > 0 ? std::max<int64_t>(0, now - progress.started_when) : 0);
    out += ",\"badges\":[";
    for (size_t i = 0; i < progress.badges.size(); i++){
        out += i == 0 ? "" : ",";
        out += "{\"name\":\"" + json_escaped(progress.badges[i]) + "\",\"had\":";
        out += i < progress.badges_had.size() && progress.badges_had[i] ? "true}" : "false}";
    }
    out += "]";
    out += ",\"note\":\"" + json_escaped(progress.note) + "\"";
    return out + "}";
}

std::string story_progress_text(const StoryProgress& progress, int64_t now){
    if (!progress.running){
        return "";
    }
    std::string out = progress.game + "\n";
    if (!progress.part.empty()){
        out += (progress.chapter > 0 ? "Chapter " + std::to_string(progress.chapter) + ": " : std::string()) + progress.part;
        if (progress.step_count > 0){
            out += " (step " + number(progress.step) + " of " + number(progress.step_count) + ")";
        }
        out += "\n";
    }
    if (!progress.doing.empty()){
        out += progress.doing + "\n";
    }
    if (!progress.badges.empty()){
        size_t had = 0;
        std::string names;
        for (size_t i = 0; i < progress.badges.size(); i++){
            if (i < progress.badges_had.size() && progress.badges_had[i]){
                had++;
                names += (names.empty() ? ": " : ", ") + progress.badges[i];
            }
        }
        out += "Badges " + number(had) + "/" + number(progress.badges.size()) + names + "\n";
    }
    out += progress.saved_when > 0
        ? "Last save: " + progress.saved_at + ", " + ago(now - progress.saved_when) + "\n"
        : std::string("Not saved yet in this run\n");
    if (!progress.note.empty()){
        out += progress.note + "\n";
    }
    return out;
}


std::string story_progress_test_failures(){
    std::string failures;
    auto check = [&](bool ok, const std::string& what){
        if (!ok){
            failures += "Story progress: " + what + "\n";
        }
    };

    check(badge_of_title("Defeat Brock (Boulder Badge)") == "Boulder", "badge in brackets");
    check(badge_of_title("Lt. Surge: trainers, trash can puzzle, Thunder Badge") == "Thunder", "badge at the end");
    check(badge_of_title("Quiz and Blaine (Volcano Badge); decline Bill's invitation") == "Volcano", "badge in the middle");
    check(badge_of_title("Boulder Badge + TM39") == "Boulder", "badge at the start");
    check(badge_of_title("Rival on Route 22, the badge guards on Route 23").empty(), "\"the badge guards\" is no badge");
    check(badge_of_title("Champion again, Hall of Fame").empty(), "no badge");
    check(badge_of_title(" Badge").empty(), "a badge without a name");

    //  A reason on the stream: one line, short, never a path.
    check(reason_for_viewers("Player does not move.\nmore") == "Player does not move.", "first line: " + reason_for_viewers("Player does not move.\nmore"));
    check(reason_for_viewers("  \n") .empty(), "an empty reason");
    check(reason_for_viewers("Could not open C:\\Users\\x\\file.txt").empty(), "no path on the stream");
    check(reason_for_viewers("See https://example.com").empty(), "no link on the stream");
    {
        const std::string cut = reason_for_viewers(std::string(40, 'a') + " " + std::string(40, 'b') + " " + std::string(40, 'c'), 90);
        check(cut.size() <= 90 && cut.size() > 40 && cut.substr(cut.size() - 3) == "...", "cut at a word: " + cut);
    }

    //  A badge counted at once (the leader hands it over), and again by the
    //  next part as before.
    {
        story_progress_start("test", {"Boulder", "Cascade"});
        story_progress_part(1, "C1_05_BROCK", "Defeat Brock (Boulder Badge)", 1, 2, 0);
        story_progress_badge("Boulder");
        StoryProgress now = story_progress();
        check(now.badges_had.size() == 2 && now.badges_had[0] && !now.badges_had[1], "the badge at once");
        check(now.badges_won_when.size() == 2 && now.badges_won_when[0] > 0, "when it was won");
        story_progress_badge("Earth");
        check(badges_had_count(story_progress()) == 1, "not a badge of the story");
        story_progress_part(2, "C2_01", "Mt. Moon", 2, 2, 1);
        now = story_progress();
        check(badges_had_count(now) == 1 && now.badges_won_when[0] > 0, "the next part keeps it");
        story_progress_end();
        story_progress_badge("Cascade");
        check(!story_progress().running && badges_had_count(story_progress()) == 0, "nothing after the end");
    }

    {
        StoryProgress progress;
        check(story_progress_json(progress, 0) == "{\"running\":false}", "nothing runs: " + story_progress_json(progress, 0));
        check(story_progress_text(progress, 0).empty(), "nothing runs: no text");
    }
    {
        StoryProgress progress;
        progress.running = true;
        progress.game = "Pokemon FireRed: Auto Story";
        progress.chapter = 1;
        progress.part = "Defeat Brock (Boulder Badge)";
        progress.part_id = "C1_05_BROCK";
        progress.part_number = 12;
        progress.part_count = 150;
        progress.step = 5;
        progress.step_count = 12;
        progress.doing = "Battle: \"Brock\" <b>";
        progress.saved_at = "Train on Route 2, step 3";
        progress.saved_when = 1000;
        progress.started_when = 500;
        progress.badges = {"Boulder", "Cascade"};
        progress.badges_had = {true, false};
        const std::string json = story_progress_json(progress, 1000 + 3 * 60000);
        check(json.find("\"part\":\"Defeat Brock (Boulder Badge)\"") != std::string::npos, "json part: " + json);
        check(json.find("\"step\":5,\"step_count\":12") != std::string::npos, "json step: " + json);
        check(json.find("\"saved_ago_ms\":180000") != std::string::npos, "json saved: " + json);
        check(json.find("{\"name\":\"Boulder\",\"had\":true},{\"name\":\"Cascade\",\"had\":false}") != std::string::npos, "json badges: " + json);
        check(json.find("<") == std::string::npos && json.find("\\\"Brock\\\"") != std::string::npos, "json escaped: " + json);
        const std::string text = story_progress_text(progress, 1000 + 3 * 60000);
        check(text.find("Chapter 1: Defeat Brock (Boulder Badge) (step 5 of 12)") != std::string::npos, "text part: " + text);
        check(text.find("Badges 1/2: Boulder") != std::string::npos, "text badges: " + text);
        check(text.find("Last save: Train on Route 2, step 3, 3 min ago") != std::string::npos, "text save: " + text);
        progress.saved_when = 0;
        check(story_progress_json(progress, 5000).find("\"saved_ago_ms\":-1") != std::string::npos, "not saved yet");
    }
    return failures;
}


}
}

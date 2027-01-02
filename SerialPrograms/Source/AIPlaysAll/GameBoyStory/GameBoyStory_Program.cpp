/*  AIPlaysAll: the Auto Story of the Game Boy Pokemon games (mGBA only)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <functional>
#include <memory>
#include <random>
#include <utility>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/PersistentSettings.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/Tools/ErrorDumper.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "CommonFramework/VideoPipeline/VideoSession.h"
#include "CommonFramework/VideoPipeline/VideoSourceDescriptor.h"
#include "Controllers/MgbaLink/MgbaLink_Protocol.h"
#include "Pokemon/Pokemon_Strings.h"
#include "AIPlaysAll/AIPlaysAll_AutoRestart.h"
#include "AIPlaysAll/AIPlaysAll_CollectionImport.h"
#include "AIPlaysAll/AIPlaysAll_Commentary.h"
#include "AIPlaysAll/AIPlaysAll_MgbaBuiltIn.h"
#include "AIPlaysAll/AIPlaysAll_PartCounts.h"
#include "AIPlaysAll/AIPlaysAll_StoryProgress.h"
#include "AIPlaysAll/AIPlaysAll_Twitch.h"
#include "GameBoyStory_Engine.h"
#include "GameBoyStory_GoldSilverCrystalData.h"
#include "GameBoyStory_RedBlueYellowData.h"
#include "GameBoyStory_Program.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace GameBoyStory{

using namespace NintendoSwitch;


//
//  The stories
//

const Family& red_blue_yellow(){
    static const Family family{
        1, {&RED_BLUE_STORY, &YELLOW_STORY},
        "PokemonRBY:AutoStory", " RBY", "Pokemon Red, Blue or Yellow", ".gb",
    };
    return family;
}
const Family& gold_silver_crystal(){
    static const Family family{
        2, {&GOLD_SILVER_STORY, &CRYSTAL_STORY},
        "PokemonGSC:AutoStory", " GSC", "Pokemon Gold, Silver or Crystal", ".gbc",
    };
    return family;
}


namespace{

std::string in_small(const std::string& text){
    std::string ret;
    for (const char letter : text){
        ret += letter >= 'A' && letter <= 'Z' ? (char)(letter - 'A' + 'a') : letter;
    }
    return ret;
}
//  "CHARMANDER" -> "Charmander"
std::string nice_name(const std::string& name){
    std::string ret = in_small(name);
    if (!ret.empty()){
        ret[0] = name[0];
    }
    return ret;
}

IntegerEnumDropdownDatabase starter_database(const Family& family){
    IntegerEnumDropdownDatabase ret;
    const StoryScript& story = *family.stories.front();
    for (size_t c = 0; c < story.starter_count; c++){
        ret.add(c, in_small(story.starters[c]), nice_name(story.starters[c]));
    }
    return ret;
}
//  0 is the entry that is there besides the segments.
IntegerEnumDropdownDatabase segment_database(
    const std::vector<ListedSegment>& segments, const std::string& first_slug, const std::string& first
){
    IntegerEnumDropdownDatabase ret;
    ret.add(0, first_slug, first);
    for (size_t c = 0; c < segments.size(); c++){
        const ListedSegment& one = segments[c];
        ret.add(c + 1, in_small(one.id), one.id + ": " + one.title + (one.only_in.empty() ? "" : " (" + one.only_in + ")"));
    }
    return ret;
}

std::string needs_mgba(const Family& family){
    return
        "This program needs the built-in mGBA with your own English " + family.games + ".\n\n"
        "Under Video Input, pick \"Built-in mGBA (experimental)\" and choose the file of your game (" + family.file + "); as the "
        "controller, \"TCP: mGBA Link\" with its default address.";
}

double speed_of(Speed speed){
    switch (speed){
    case Speed::FASTEST:    return 0;
    case Speed::FOUR_TIMES: return 4;
    case Speed::CONSOLE:    return 1;
    }
    return 0;
}

const double FRAMES_PER_SECOND = 4194304.0 / 70224.0;


//  The built-in mGBA, played by the engine.
class DrivenConsole final : public StoryConsole, public ClaudePlays::GameBus{
public:
    //  "speed": how many times as fast as the console; 0: as fast as it goes.
    //  "check" is called now and then, and throws to end the run.
    DrivenConsole(
        std::unique_ptr<MgbaBuiltIn::Drive> drive, CancellableScope& scope,
        double speed, std::function<void()> check
    )
        : m_drive(std::move(drive))
        , m_scope(scope)
        , m_frames_per_second(speed * FRAMES_PER_SECOND)
        , m_check(std::move(check))
        , m_paced_from(current_time())
        , m_checked(m_paced_from)
    {
        if (speed <= 0){
            //  A thousand frames a second and more: some hundreds are enough to
            //  show 60 of them.
            m_drive->skip_pictures(7);
        }
    }

    //  --- The console
    virtual const ClaudePlays::PadLayout& layout() const override{ return ClaudePlays::game_boy_layout(); }
    virtual void hold(const ClaudePlays::PadInput& input, std::chrono::milliseconds duration) override{
        run(keys_of(input.buttons), frames_of(duration));
    }
    virtual void mash(const std::string& button, std::chrono::milliseconds duration) override{
        const uint16_t keys = keys_of({button});
        for (uint32_t left = frames_of(duration); left > 0;){
            const uint32_t pressed = std::min<uint32_t>(left, 5);
            run(keys, pressed);
            left -= pressed;
            const uint32_t released = std::min<uint32_t>(left, 5);
            run(0, released);
            left -= released;
        }
    }
    virtual void wait(std::chrono::milliseconds duration) override{
        run(0, frames_of(duration));
    }
    //  Everything that the story needs is in the memory.
    virtual bool screen(const std::function<void(const ImageViewRGB32&)>&) override{ return false; }
    virtual std::string read_text(const ImageViewRGB32&) override{ return std::string(); }
    virtual void reset() override{
        m_scope.throw_if_cancelled();
        m_drive->reset();
    }
    virtual uint64_t frames() const override{ return m_frames; }

    //  --- The memory
    virtual std::vector<uint8_t> read(uint32_t address, size_t bytes) override{
        return bytes == 0 ? std::vector<uint8_t>() : m_drive->read(address, bytes);
    }
    virtual std::vector<uint8_t> read_bank(uint16_t bank, uint16_t address, size_t bytes) override{
        return bytes == 0 ? std::vector<uint8_t>() : m_drive->read(MgbaLink::banked_address(bank, address), bytes);
    }

private:
    std::unique_ptr<MgbaBuiltIn::Drive> m_drive;
    CancellableScope& m_scope;
    const double m_frames_per_second;
    const std::function<void()> m_check;
    uint64_t m_frames = 0;
    WallClock m_paced_from;
    uint64_t m_paced = 0;
    WallClock m_checked;

    //  At least one: a press of nothing is no press.
    static uint32_t frames_of(std::chrono::milliseconds duration){
        return (uint32_t)std::max<long long>(1, std::llround((double)duration.count() * FRAMES_PER_SECOND / 1000));
    }
    //  See MgbaCore::set_keys().
    static uint16_t keys_of(const std::vector<std::string>& buttons){
        static const std::vector<std::pair<std::string, uint16_t>> KEYS = {
            {"A", (uint16_t)1}, {"B", (uint16_t)2}, {"SELECT", (uint16_t)4}, {"START", (uint16_t)8},
            {"RIGHT", (uint16_t)16}, {"LEFT", (uint16_t)32}, {"UP", (uint16_t)64}, {"DOWN", (uint16_t)128},
        };
        uint16_t ret = 0;
        for (const std::string& button : buttons){
            for (const std::pair<std::string, uint16_t>& key : KEYS){
                ret = button == key.first ? (uint16_t)(ret | key.second) : ret;
            }
        }
        return ret;
    }

    void run(uint16_t keys, uint32_t count){
        const uint32_t most = m_frames_per_second > 0 ? 1 : 8;
        while (count > 0){
            m_scope.throw_if_cancelled();
            const uint32_t some = std::min(count, most);
            m_drive->run(keys, some);
            m_frames += some;
            count -= some;
            const WallClock now = current_time();
            if (now < m_checked || now - m_checked >= std::chrono::milliseconds(500)){
                m_checked = now;
                m_check();
            }
            if (m_frames_per_second <= 0){
                continue;
            }
            m_paced += some;
            const WallClock due = m_paced_from + std::chrono::microseconds(
                (int64_t)((double)m_paced * 1000000 / m_frames_per_second)
            );
            if (due > now + std::chrono::seconds(1) || due < now - std::chrono::milliseconds(200)){
                //  The clock of the computer was set, or it could not keep up.
                m_paced_from = now;
                m_paced = 0;
            }else if (due > now){
                m_scope.wait_until(due);
            }
        }
    }
};

}


//
//  The programs
//

struct AutoStory_Descriptor::Stats : public StatsTracker{
    Stats()
        : segments(m_stats["Segments"])
        , steps(m_stats["Steps"])
        , battles(m_stats["Battles"])
        , losses(m_stats["Lost Battles"])
        , caught(m_stats["Caught"])
        , saves(m_stats["Saves"])
        , resets(m_stats["Resets"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Segments");
        m_display_order.emplace_back("Steps");
        m_display_order.emplace_back("Battles");
        m_display_order.emplace_back("Lost Battles", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Caught", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Saves");
        m_display_order.emplace_back("Resets", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& segments;
    std::atomic<uint64_t>& steps;
    std::atomic<uint64_t>& battles;
    std::atomic<uint64_t>& losses;
    std::atomic<uint64_t>& caught;
    std::atomic<uint64_t>& saves;
    std::atomic<uint64_t>& resets;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> AutoStory_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}

AutoStory_Descriptor::AutoStory_Descriptor(const Family& family)
    : SingleSwitchProgramDescriptor(
        family.identifier,
        Pokemon::STRING_POKEMON + family.category, "Auto Story",
        "",
        "Play the story from a new game to the Hall of Fame, in the built-in mGBA. Experimental.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
    , m_family(family)
{}
std::unique_ptr<GameConsole::ConsoleProgramInstance> AutoStory_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<AutoStory>(m_family);
}

void add_red_blue_yellow_story(std::vector<PanelEntry>& list){
    list.emplace_back("---- Story ----");
    list.emplace_back(std::make_unique<AutoStory_Descriptor>(red_blue_yellow()));
}
void add_gold_silver_crystal_story(std::vector<PanelEntry>& list){
    list.emplace_back("---- Story ----");
    list.emplace_back(std::make_unique<AutoStory_Descriptor>(gold_silver_crystal()));
}


AutoStory::AutoStory(const Family& family)
    : m_family(family)
    , m_segments(listed_segments(family.stories))
    , SETUP(
        family.generation == 1
        ?
        "<b>What it needs:</b> no console, capture card or board, but your own English Pokemon Red, Blue or Yellow in the "
        "built-in mGBA. Under Video Input, pick <i>Built-in mGBA (experimental)</i> and choose the file of your game (.gb); as "
        "the controller, <i>TCP: mGBA Link</i> with its default address.<br><br>"
        "The program plays with buttons only. It reads from the memory of the game where it is and what is done, so it can go "
        "on from any save, also one of your own. It saves in the game after each part. After a lost battle it trains and tries "
        "again; when something goes wrong it resets the game and goes on from the last save.<br><br>"
        "Experimental: tested on a model of these games, not with the real ones yet."
        :
        "<b>What it needs:</b> no console, capture card or board, but your own English Pokemon Gold, Silver or Crystal in the "
        "built-in mGBA. Under Video Input, pick <i>Built-in mGBA (experimental)</i> and choose the file of your game (.gbc); as "
        "the controller, <i>TCP: mGBA Link</i> with its default address.<br><br>"
        "The program plays with buttons only. It reads from the memory of the game where it is and what is done, so it can go "
        "on from any save, also one of your own. It saves in the game after each part. After a lost battle it trains and tries "
        "again; when something goes wrong it resets the game and goes on from the last save.<br><br>"
        "Experimental: tested on a model of these games, not with the real ones yet."
    )
    , STARTER(
        family.generation == 1
        ? "<b>Starter:</b><br>For a new game. In Yellow it is always Pikachu."
        : "<b>Starter:</b><br>For a new game.",
        starter_database(family),
        LockMode::LOCK_WHILE_RUNNING,
        0
    )
    , NEW_GAME(
        "<b>Start a new game (the save on the cartridge is replaced):</b><br>"
        "Off: it goes on where the game is now, or from its save. When there is no save, a new game begins in any case. "
        "The program switches this off once the new game has saved.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , START_SEGMENT(
        "<b>Start at segment:</b><br>By itself the program finds the first part that is not done.",
        segment_database(m_segments, "automatic", "The first one that is not done"),
        LockMode::LOCK_WHILE_RUNNING,
        0
    )
    , END_SEGMENT(
        "<b>End after segment:</b>",
        segment_database(m_segments, "all", "The end of the story"),
        LockMode::LOCK_WHILE_RUNNING,
        0
    )
    , EXTRA_LEVELS(
        "<b>Extra levels when training:</b><br>Train this many levels above what the story plans "
        "(safer battles, longer training).",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 20
    )
    , RETRIES(
        "<b>Tries per save:</b><br>When something goes wrong, reset and go on from the last save "
        "this many times before stopping.",
        LockMode::LOCK_WHILE_RUNNING,
        3, 0, 20
    )
    , BATTLE_TRIES(
        "<b>Lost battles per segment:</b><br>After a lost battle the first Pokemon of the team trains some levels and the "
        "program tries again, this many times before stopping.",
        LockMode::LOCK_WHILE_RUNNING,
        10, 0, 100
    )
    , SAVE_AFTER_HEALING(
        "<b>Also save after healing:</b><br>In every Pokemon Center, not only after each segment.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , RESTART_AFTER_ERROR(
        "<b>Start again by itself after an error:</b><br>When the program stops because something in the game "
        "went wrong, the programs page presses Start again after a minute and the story goes on from the save. "
        "At most 3 times an hour. Never after Stop, or in a new game before its first save.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , SPEED(
        "<b>Speed:</b><br>How fast the game runs. As fast as it goes takes one core of the processor.",
        {
            {Speed::FASTEST,    "fastest",  "As fast as the computer can"},
            {Speed::FOUR_TIMES, "4x",       "4x"},
            {Speed::CONSOLE,    "1x",       "1x (the console's own)"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Speed::FASTEST
    )
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(SETUP);
    PA_ADD_OPTION(STARTER);
    PA_ADD_OPTION(NEW_GAME);
    PA_ADD_OPTION(START_SEGMENT);
    PA_ADD_OPTION(END_SEGMENT);
    PA_ADD_OPTION(EXTRA_LEVELS);
    PA_ADD_OPTION(RETRIES);
    PA_ADD_OPTION(BATTLE_TRIES);
    PA_ADD_OPTION(SAVE_AFTER_HEALING);
    PA_ADD_OPTION(RESTART_AFTER_ERROR);
    PA_ADD_OPTION(SPEED);
    PA_ADD_OPTION(NOTIFICATIONS);
}


namespace{

//  What the engine tells: to the log, the counters, the stream and the messages.
class Reporter final : public EngineListener{
public:
    Reporter(
        SingleSwitchProgramEnvironment& env, AutoStory_Descriptor::Stats& stats, const StoryScript& story,
        EventNotificationOption& status, std::function<void()> has_saved
    )
        : m_env(env)
        , m_stats(stats)
        , m_story(story)
        , m_status(status)
        , m_has_saved(std::move(has_saved))
        , m_begun(current_time())
    {}

    virtual void log(const std::string& text, Tone tone) override{
        m_env.log(text, tone == Tone::BAD ? COLOR_RED : tone == Tone::GOOD ? COLOR_BLUE : COLOR_BLACK);
    }
    virtual void routine(const std::string& text) override{
        m_env.log(text, COLOR_GRAY);
    }
    virtual void segment(size_t index, size_t badges) override{
        const Segment& one = m_story.segments[index];
        m_env.log("Segment " + segment_words(one), COLOR_PURPLE);
        m_env.console.overlay().add_log(one.title, COLOR_CYAN);
        story_progress_part(one.chapter, one.id, one.title, index + 1, m_story.segment_count, badges);
        m_index = index;
        m_begun = current_time();
    }
    virtual void segment_done(size_t index, uint64_t frames) override{
        const Segment& one = m_story.segments[index];
        m_stats.segments++;
        m_env.update_stats();
        m_env.log("Done: " + segment_words(one) + ", after " + game_time(frames) + " of the game.", COLOR_BLUE);
        PartCounts::note(one.title, PartCounts::Outcome::WORKED, std::string(), passed());
        send_program_status_notification(m_env, m_status, "Done: " + segment_words(one));
    }
    virtual void step(size_t number, size_t count, const std::string& doing) override{
        m_stats.steps++;
        m_env.update_stats();
        m_env.log("Step " + std::to_string(number) + " of " + std::to_string(count) + ": " + doing + ".");
        m_env.console.overlay().add_log(doing);
        story_progress_step(number, count, doing);
    }
    virtual void saved(size_t next) override{
        m_stats.saves++;
        m_env.update_stats();
        const std::string where = next < m_story.segment_count ? segment_words(m_story.segments[next]) : "the end of the story";
        m_env.log("Saved. It goes on from here with " + where + ".", COLOR_BLUE);
        story_progress_saved(next < m_story.segment_count ? m_story.segments[next].title : "The end of the story");
        m_has_saved();
    }
    virtual void badge(size_t badges) override{
        if (badges >= 1 && badges <= m_story.badge_count){
            const std::string name = m_story.badges[badges - 1];
            m_env.log("Badge " + std::to_string(badges) + " of " + std::to_string(m_story.badge_count) + ".", COLOR_BLUE);
            story_progress_badge(name);
        }
    }
    virtual void battle(bool) override{
        m_stats.battles++;
        m_env.update_stats();
    }
    virtual void lost(const std::string& where, int) override{
        m_stats.losses++;
        m_env.update_stats();
        const Segment& one = m_story.segments[m_index];
        Commentary::comment_on(Commentary::Event::BATTLE_LOST, Twitch::place_for_viewers(one.title));
        PartCounts::note(
            one.title, PartCounts::Outcome::FAILED, "Lost a battle: " + where, passed(), PartCounts::Kind::LUCK
        );
        story_progress_note("Lost a battle: the team trains and tries again");
        m_begun = current_time();
    }
    virtual void level(const std::string& species, int now) override{
        m_env.log(species + " is at level " + std::to_string(now) + ".");
    }
    virtual void caught(const std::string&) override{
        m_stats.caught++;
        m_env.update_stats();
    }
    virtual void failed(size_t index, size_t number, const std::string& why) override{
        m_stats.errors++;
        m_env.update_stats();
        const Segment& one = m_story.segments[index];
        dump_image(m_env.console.logger(), m_env.program_info(), m_env.console.video(), std::string("AutoStory-") + one.id);
        PartCounts::note(one.title, PartCounts::Outcome::FAILED, why, passed());
        story_moment({StoryMoment::Kind::FAILED, one.id, number, why, std::string()});
        m_begun = current_time();
    }
    virtual void reset(int tries, bool to_save) override{
        m_stats.resets++;
        m_env.update_stats();
        run_resets_count();
        story_progress_note(
            std::string("Something went wrong: ") + (to_save ? "back to the last save" : "the new game starts over") +
            " (try " + std::to_string(tries) + ")"
        );
    }

private:
    SingleSwitchProgramEnvironment& m_env;
    AutoStory_Descriptor::Stats& m_stats;
    const StoryScript& m_story;
    EventNotificationOption& m_status;
    const std::function<void()> m_has_saved;
    size_t m_index = 0;
    WallClock m_begun;

    int64_t passed() const{
        return std::chrono::duration_cast<std::chrono::milliseconds>(current_time() - m_begun).count();
    }
};

}


void AutoStory::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    AutoStory_Descriptor::Stats& stats = env.current_stats<AutoStory_Descriptor::Stats>();
    PartCounts::tells_its_parts();

    const std::shared_ptr<MgbaBuiltIn> emulator = running_builtin_mgba();
    const auto shows_it = [&env, &emulator]{
        const VideoSession* const video = dynamic_cast<const VideoSession*>(&env.console.video());
        return
            emulator && emulator->ok() && running_builtin_mgba() == emulator &&
            (video == nullptr || video->descriptor()->type == VideoSourceType::MgbaBuiltIn);
    };
    if (!shows_it()){
        throw UserSetupError(env.console, needs_mgba(m_family));
    }
    std::unique_ptr<MgbaBuiltIn::Drive> drive = emulator->drive();
    if (!drive){
        throw UserSetupError(env.console, "Another program already plays the game in the built-in mGBA. Stop that one first.");
    }

    DrivenConsole console(std::move(drive), scope, speed_of(SPEED), [&]{
        if (!shows_it()){
            throw UserSetupError(
                env.console,
                "The Video Input was changed while this program ran, so it stopped. Leave it on the built-in mGBA "
                "until the program is done."
            );
        }
    });
    std::string problem;
    const std::unique_ptr<GameSide> side = m_family.generation == 1
        ? make_red_blue_yellow_side(console, console, problem)
        : make_gold_silver_crystal_side(console, console, problem);
    if (side == nullptr){
        throw UserSetupError(env.console, problem + "\n\n" + needs_mgba(m_family));
    }

    //  "Pokemon Yellow": the story that is for this edition.
    const std::string game = side->name();
    const StoryScript* story = nullptr;
    for (const StoryScript* const one : m_family.stories){
        for (size_t c = 0; c < one->edition_count; c++){
            const std::string edition = std::string(" ") + one->editions[c];
            if (game.size() > edition.size() && game.compare(game.size() - edition.size(), edition.size(), edition) == 0){
                story = one;
            }
        }
    }
    if (story == nullptr){
        throw UserSetupError(env.console, "There is no story for " + game + ".");
    }
    env.log("The game: " + game + ". The story: " + story->game + " (" + story->source + "). Experimental.", COLOR_BLUE);

    const auto segment_of = [&](const IntegerEnumDropdownOption& option){
        const size_t index = option.current_value();
        if (index == 0){
            return -1;
        }
        const ListedSegment& listed = m_segments[index - 1];
        const int ret = segment_with_id(*story, listed.id);
        if (ret < 0){
            throw UserSetupError(env.console, "The segment " + listed.id + " (" + listed.only_in + ") is not in the story of " + game + ".");
        }
        return ret;
    };
    EngineOptions options;
    options.starter = STARTER.current_value() < story->starter_count ? (int)STARTER.current_value() : 0;
    options.new_game = NEW_GAME;
    options.start = options.new_game ? -1 : segment_of(START_SEGMENT);
    options.end = segment_of(END_SEGMENT);
    options.new_game_if_none = true;
    options.retries = (int)(uint8_t)RETRIES;
    options.battle_tries = (int)(uint8_t)BATTLE_TRIES;
    options.extra_levels = (int)(uint8_t)EXTRA_LEVELS;
    options.save_after_healing = SAVE_AFTER_HEALING;
    options.seed = std::random_device()();
    if (options.start >= 0 && options.end >= 0 && options.start > options.end){
        throw UserSetupError(env.console, "\"Start at segment\" comes after \"End after segment\".");
    }

    //  Where the program is, for the stream and for a start again after an error.
    const RunResetsScope resets_scope("Auto Story", options.retries);
    const StoryProgressScope progress_scope(
        game + ": Auto Story", std::vector<std::string>(story->badges, story->badges + story->badge_count)
    );
    allow_restart(
        RESTART_AFTER_ERROR && !options.new_game,
        RESTART_AFTER_ERROR ? "The new game had not saved yet, so there is no save to go on from." : ""
    );
    Reporter reporter(env, stats, *story, NOTIFICATION_STATUS_UPDATE, [&]{
        //  The next start goes on from this save, and must not delete it.
        NEW_GAME = false;
        START_SEGMENT.set_value(0);
        request_panel_settings_save();
        allow_restart(RESTART_AFTER_ERROR);
        //  "Pokemon Yellow": its version in the collection is "yellow".
        std::vector<int> numbers;
        for (const Mate& mate : side->team()){
            if (!mate.egg){
                numbers.push_back(mate.dex);
            }
        }
        std::string version = game.substr(game.rfind(' ') + 1);
        std::transform(version.begin(), version.end(), version.begin(), [](char c){ return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c; });
        Collection::numbers_registered(m_family.identifier, numbers, version);
    });

    Engine engine(*story, *side, console, options, reporter);
    const StoryEnd end = engine.run();
    if (!end.done){
        const Segment& segment = story->segments[end.segment];
        env.log("The last things that were done:", COLOR_RED);
        for (const std::string& text : engine.last()){
            env.log("    " + text, COLOR_RED);
        }
        env.update_stats();
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::NO_ERROR_REPORT,
            segment_words(segment) + (end.step > 0 ? ", step " + std::to_string(end.step) : std::string()) + ": " + end.why,
            env.console
        );
    }

    env.log("The story is done up to " + segment_words(story->segments[end.segment]) + ".", COLOR_BLUE);
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
}


}
}
}

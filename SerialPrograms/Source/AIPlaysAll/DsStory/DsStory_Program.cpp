/*  AIPlaysAll Auto Story of the DS games: the program
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stddef.h>
#include <stdint.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <exception>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QIODevice>
#include <QString>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/PathOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/Notifications/EventNotificationOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/PersistentSettings.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/Tools/ErrorDumper.h"
#include "AIPlaysAll/AIPlaysAll_AutoRestart.h"
#include "AIPlaysAll/AIPlaysAll_Commentary.h"
#include "AIPlaysAll/AIPlaysAll_PartCounts.h"
#include "AIPlaysAll/AIPlaysAll_StoryProgress.h"
#include "AIPlaysAll/AIPlaysAll_Twitch.h"
#include "DsStory_Emulator.h"
#include "DsStory_Runner.h"
#include "DsStory_Screen.h"
#include "DsStory_StoryFile.h"
#include "DsStory_Program.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DsStory{


namespace{


constexpr uint16_t TURTWIG = 387;
constexpr uint16_t CHIMCHAR = 390;
constexpr uint16_t PIPLUP = 393;

enum class Speed : uint8_t{
    FASTEST,
    FOUR_TIMES,
    TWICE,
    CONSOLE,
};
enum class Player : uint8_t{
    BOY,
    GIRL,
};
enum class ShinyChoice : uint8_t{
    CATCH,
    LIKE_OTHERS,
};

struct GameInfo{
    const char* code;           //  on the cartridge
    const char* name;
    const char* story;          //  Resources/ds-story/<story>.json
    const char* base;           //  the one that it is like, or nullptr
    //  In the order in which the story wins them.
    std::vector<std::string> badges;
};
const std::vector<GameInfo>& games(){
    static const std::vector<std::string> DIAMOND_BADGES{
        "Coal", "Forest", "Cobble", "Fen", "Relic", "Mine", "Icicle", "Beacon",
    };
    static const std::vector<GameInfo> GAMES{
        {"CPUE", "Pokemon Platinum", "platinum", nullptr, {
            "Coal", "Forest", "Relic", "Cobble", "Fen", "Mine", "Icicle", "Beacon",
        }},
        {"ADAE", "Pokemon Diamond", "diamond", nullptr, DIAMOND_BADGES},
        {"APAE", "Pokemon Pearl", "pearl", "diamond", DIAMOND_BADGES},
    };
    return GAMES;
}
const GameInfo* game_of(const std::string& code){
    for (const GameInfo& game : games()){
        if (code == game.code){
            return &game;
        }
    }
    return nullptr;
}
//  The four letters in the head of a .nds file. Empty: it can't be read.
std::string code_of_file(const std::string& path){
    QFile file(QString::fromStdString(path));
    if (path.empty() || !file.open(QIODevice::ReadOnly) || !file.seek(0x0c)){
        return std::string();
    }
    return file.read(4).toStdString();
}


std::string story_text(const char* name){
    if (name == nullptr){
        return std::string();
    }
    QFile file(QString(":/aiplaysall/ds-story/%1.json").arg(name));
    return file.open(QIODevice::ReadOnly) ? file.readAll().toStdString() : std::string();
}
StoryFile story_of(const GameInfo& game, uint16_t starter){
    return read_story(story_text(game.story), starter, story_text(game.base));
}

//  The checkpoints, for the list on the page. Without them the page still opens.
//  Pearl has the same ones as Diamond.
struct ListedCheckpoint{
    std::string id;
    std::string title;
};
std::vector<ListedCheckpoint> list_checkpoints(const GameInfo& game){
    std::vector<ListedCheckpoint> ret;
    try{
        for (const StoryCheckpoint& checkpoint : story_of(game, CHIMCHAR).checkpoints){
            ret.emplace_back(ListedCheckpoint{checkpoint.id, checkpoint.title});
        }
    }catch (const std::exception&){
        ret.clear();
    }
    return ret;
}
bool is_platinum(const GameInfo& game){
    return &game == &games()[0];
}
const std::vector<ListedCheckpoint>& checkpoints(const GameInfo& game){
    static const std::vector<ListedCheckpoint> PLATINUM = list_checkpoints(games()[0]);
    static const std::vector<ListedCheckpoint> DIAMOND = list_checkpoints(games()[1]);
    return is_platinum(game) ? PLATINUM : DIAMOND;
}
IntegerEnumDropdownDatabase checkpoint_database(const GameInfo& game){
    IntegerEnumDropdownDatabase ret;
    ret.add(0, "end", "The Hall of Fame");
    size_t index = 0;
    for (const ListedCheckpoint& checkpoint : checkpoints(game)){
        ret.add(++index, checkpoint.id, checkpoint.id + ": " + checkpoint.title);
    }
    return ret;
}
//  Empty: the first entry of the list.
std::string checkpoint_of(const GameInfo& game, const IntegerEnumDropdownOption& option){
    const std::vector<ListedCheckpoint>& list = checkpoints(game);
    const size_t index = option.current_value();
    return index == 0 || index > list.size() ? std::string() : list[index - 1].id;
}

double speed_of(Speed speed){
    switch (speed){
    case Speed::FASTEST:    return 0;
    case Speed::FOUR_TIMES: return 4;
    case Speed::TWICE:      return 2;
    case Speed::CONSOLE:    return 1;
    }
    return 0;
}

//  The game's own keyboard has more, but these are on its first two pages.
bool is_name(const std::string& name){
    return name.size() <= 7 && std::all_of(name.begin(), name.end(), [](char letter){
        return
            (letter >= 'A' && letter <= 'Z') || (letter >= 'a' && letter <= 'z') ||
            (letter >= '0' && letter <= '9');
    });
}


//
//  The states of the DS, on the disk
//

//  A state is only good for the emulator core and the game that made it, and a
//  core that gets another one may crash. So they are written in front of it.
class StateFolder{
public:
    StateFolder(Logger& logger, const std::string& folder, std::string made_by)
        : m_logger(logger)
        , m_folder(QString::fromStdString(folder))
        , m_made_by(std::move(made_by))
    {}

    void keep(const std::string& name, const std::vector<uint8_t>& state){
        const QString path = file(name);
        if (state.empty()){
            QFile::remove(path);
            return;
        }
        //  Most of a state is nothing, and the fastest level finds that too.
        const QByteArray packed = qCompress(state.data(), (qsizetype)state.size(), 1);
        const QString unfinished = path + ".new";
        QDir().mkpath(m_folder.absolutePath());
        {
            QFile out(unfinished);
            const QByteArray head = header();
            if (!out.open(QIODevice::WriteOnly) || out.write(head) != head.size() || out.write(packed) != packed.size()){
                m_logger.log("This state of the DS could not be kept: " + unfinished.toStdString(), COLOR_RED);
                return;
            }
        }
        QFile::remove(path);
        QFile::rename(unfinished, path);
    }
    std::vector<uint8_t> kept(const std::string& name) const{
        QFile in(file(name));
        if (!in.open(QIODevice::ReadOnly)){
            return {};
        }
        const QByteArray head = header();
        if (in.read(head.size()) != head){
            return {};
        }
        const QByteArray state = qUncompress(in.readAll());
        return std::vector<uint8_t>(state.begin(), state.end());
    }
    //  As the core gave it, for another emulator. Returns where it is.
    std::string export_state(const std::string& name, const std::vector<uint8_t>& state) const{
        const QString path = m_folder.absoluteFilePath(QString::fromStdString(name));
        QDir().mkpath(m_folder.absolutePath());
        QFile out(path);
        const qint64 size = (qint64)state.size();
        if (state.empty() || !out.open(QIODevice::WriteOnly) || out.write(reinterpret_cast<const char*>(state.data()), size) != size){
            return std::string();
        }
        return path.toStdString();
    }

private:
    Logger& m_logger;
    const QDir m_folder;
    const std::string m_made_by;

    QString file(const std::string& name) const{
        return m_folder.absoluteFilePath(QString::fromStdString(name + ".dsstate"));
    }
    QByteArray header() const{
        return QByteArray("AIPlaysAll DS state 1\n") + QByteArray::fromStdString(m_made_by) + QByteArray("\n");
    }
};


ImageRGB32 picture_of(const std::vector<uint32_t>& picture){
    if (picture.size() != DsConsole::WIDTH * DsConsole::HEIGHT){
        return ImageRGB32();
    }
    ImageRGB32 ret(DsConsole::WIDTH, DsConsole::HEIGHT);
    for (size_t y = 0; y < DsConsole::HEIGHT; y++){
        for (size_t x = 0; x < DsConsole::WIDTH; x++){
            ret.pixel(x, y) = picture[y * DsConsole::WIDTH + x];
        }
    }
    return ret;
}

int chapter_of(const std::string& checkpoint){
    return QString::fromStdString(checkpoint).section('.', 0, 0).toInt();
}


}   //  namespace



//
//  The program
//

struct AutoStory_Descriptor::Stats : public StatsTracker{
    Stats()
        : parts(m_stats["Parts"])
        , battles(m_stats["Battles"])
        , losses(m_stats["Lost Battles"])
        , caught(m_stats["Caught"])
        , saves(m_stats["Saves"])
        , resets(m_stats["Resets"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Parts");
        m_display_order.emplace_back("Battles");
        m_display_order.emplace_back("Lost Battles", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Caught", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Saves");
        m_display_order.emplace_back("Resets", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& parts;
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

AutoStory_Descriptor::AutoStory_Descriptor(std::string category)
    : ComputerProgramDescriptor(
        "PokemonDS:AutoStory",
        std::move(category), "Auto Story",
        "",
        "Pokemon Platinum, Diamond or Pearl from a new game to the Hall of Fame, in a DS emulator inside the program. Experimental.",
        PanelQualityStanding::EXPERIMENTAL
    )
{}


namespace{


//  What the story tells: to the log, the counters, the stream and the messages.
class Reporter final : public StoryHost{
public:
    Reporter(
        ProgramEnvironment& env, AutoStory_Descriptor::Stats& stats, const GameInfo& game, const DsEmulator& ds,
        StateFolder& states, EventNotificationOption& status, std::function<void()> has_saved
    )
        : m_env(env)
        , m_stats(stats)
        , m_game(game)
        , m_ds(ds)
        , m_states(states)
        , m_status(status)
        , m_has_saved(std::move(has_saved))
        , m_begun(current_time())
    {}

    virtual void log(const std::string& text) override{
        m_env.log(text);
    }

    virtual void progress(const StoryProgress& now) override{
        if (now.checkpoint != m_now.checkpoint){
            if (now.checkpoint_index > m_now.checkpoint_index && !m_now.checkpoint.empty()){
                part_done();
            }
            story_progress_part(
                chapter_of(now.checkpoint), now.checkpoint, now.title,
                now.checkpoint_index + 1, now.checkpoint_count, (size_t)std::max(now.badges, 0)
            );
            m_begun = current_time();
        }else if (now.badges > m_now.badges && now.badges <= (int)m_game.badges.size()){
            story_progress_badge(m_game.badges[(size_t)now.badges - 1]);
        }
        story_progress_step(now.step_index + 1, now.step_count, now.step);

        m_stats.battles += now.battles - m_now.battles;
        m_stats.caught += now.caught - m_now.caught;
        m_stats.saves += now.saves - m_now.saves;
        for (uint64_t c = m_now.resets; c < now.resets; c++){
            m_stats.resets++;
            run_resets_count();
        }
        if (now.losses > m_now.losses){
            m_stats.losses += now.losses - m_now.losses;
            Commentary::comment_on(Commentary::Event::BATTLE_LOST, Twitch::place_for_viewers(now.title));
        }
        m_now = now;
        m_env.update_stats();
    }

    virtual void failed(const std::string& problem, const std::string& state) override{
        m_stats.errors++;
        m_env.update_stats();
        log_state(state);
        const std::string part = m_now.title.empty() ? "The start" : m_now.title;
        dump_image(m_env.logger(), m_env.program_info(), "AutoStory-" + m_now.checkpoint, picture_of(m_ds.last_picture()));
        PartCounts::note(part, PartCounts::Outcome::FAILED, problem, passed());
        story_progress_note("Something went wrong: it goes back a little and tries again");
        m_begun = current_time();
    }

    virtual void keep_state(const std::string& name, const std::vector<uint8_t>& state) override{
        m_states.keep(name, state);
        if (!state.empty()){
            story_progress_saved(m_now.title.empty() ? "The start" : m_now.title);
            m_has_saved();
        }
    }
    virtual std::vector<uint8_t> kept_state(const std::string& name) override{
        return m_states.kept(name);
    }

    //  The last one is not followed by another.
    void part_done(){
        m_stats.parts++;
        PartCounts::note(m_now.title, PartCounts::Outcome::WORKED, std::string(), passed());
        send_program_status_notification(
            m_env, m_status, "Done: " + m_now.checkpoint + ": " + m_now.title, picture_of(m_ds.last_picture())
        );
    }
    void log_state(const std::string& state){
        if (!state.empty()){
            m_env.log("What the game showed: " + state, COLOR_ORANGE);
        }
    }

private:
    ProgramEnvironment& m_env;
    AutoStory_Descriptor::Stats& m_stats;
    const GameInfo& m_game;
    const DsEmulator& m_ds;
    StateFolder& m_states;
    EventNotificationOption& m_status;
    const std::function<void()> m_has_saved;
    DsStory::StoryProgress m_now;
    WallClock m_begun;

    int64_t passed() const{
        return std::chrono::duration_cast<std::chrono::milliseconds>(current_time() - m_begun).count();
    }
};


class DsAutoStory : public ComputerProgramInstance, private ConfigOption::Listener{
public:
    ~DsAutoStory(){
        GAME.remove_listener(*this);
    }
    DsAutoStory()
        : ABOUT(
            "The program plays Pokemon Platinum, Diamond or Pearl by itself: from a new game, past all eight Gyms and Team Galactic, to the "
            "Hall of Fame. It plays in a DS emulator inside the program, because a real DS has no way out for its picture and"
            " no way in for buttons.<br><br>"
            "<b>What it needs:</b> no DS, capture card or board, but two files:<br>1. <b>The emulator core.</b> The easiest "
            "way is <a href=\"https://www.retroarch.com/\">RetroArch</a>: choose Online Updater, Core Downloader there, and "
            "then a core that begins with \"Nintendo - DS (melonDS\". Its file, melonds_libretro or melondsds_libretro, is then"
            " in the folder \"cores\" of RetroArch.<br>2. <b>The game:</b> a copy of your own cartridge of Pokemon Platinum, "
            "Diamond or Pearl, the American version, as a .nds file.<br><br>"
            "<b>Your own save stays as it is.</b> The program makes a folder \"AIPlaysAll\" next to the game and plays with a "
            "copy of the save there. When it is started again, it finds by itself how far the story is. It saves in the game "
            "after each part, and when something goes wrong it goes back to there.<br><br>"
            "Experimental: played to the end in a model of each game, not with the real games yet."
        )
        , CORE(
            "<b>Emulator core:</b><br>melonDS, melonDS DS or DeSmuME, as a libretro core.",
            LockMode::LOCK_WHILE_RUNNING,
            "", "libretro core (*_libretro.dll *_libretro.so *_libretro.dylib)", "melonds_libretro"
        )
        , GAME(
            "<b>Game:</b><br>Your own Pokemon Platinum, Diamond or Pearl (American version).",
            LockMode::LOCK_WHILE_RUNNING,
            "", "DS game (*.nds)", "Pokemon Platinum.nds"
        )
        , STARTER(
            "<b>Starter:</b><br>For a new game. Going on with a save: the one that was chosen in it.",
            {
                {TURTWIG,   "turtwig",  "Turtwig"},
                {CHIMCHAR,  "chimchar", "Chimchar"},
                {PIPLUP,    "piplup",   "Piplup"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            CHIMCHAR
        )
        , NEW_GAME(
            "<b>Start a new game:</b><br>"
            "Off: it goes on from the save, or starts a new game when there is none. "
            "On: the save in the folder \"AIPlaysAll\" is put away under another name first. "
            "The program switches this off once the new game has saved.",
            LockMode::LOCK_WHILE_RUNNING,
            false
        )
        , PLAYER(
            "<b>Boy or girl:</b><br>For a new game.",
            {
                {Player::BOY,   "boy",  "Boy"},
                {Player::GIRL,  "girl", "Girl"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            Player::BOY
        )
        , NAME(
            false,
            "<b>Name of the player:</b><br>For a new game: up to 7 letters. Empty: the game chooses one.",
            LockMode::LOCK_WHILE_RUNNING,
            "", ""
        )
        , RIVAL(
            false,
            "<b>Name of the rival:</b><br>For a new game: up to 7 letters. Empty: the first name that the game offers.",
            LockMode::LOCK_WHILE_RUNNING,
            "", ""
        )
        , STOP_AFTER(
            "<b>Stop after:</b>",
            checkpoint_database(games()[0]),
            LockMode::LOCK_WHILE_RUNNING,
            0
        )
        , STOP_AFTER_DIAMOND(
            "<b>Stop after:</b>",
            checkpoint_database(games()[1]),
            LockMode::LOCK_WHILE_RUNNING,
            0
        )
        , WILD(
            "<b>Wild Pokemon on the way:</b>",
            {
                {WildPolicy::FIGHT, "fight",    "Fight them, for the experience"},
                {WildPolicy::RUN,   "run",      "Run away"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            WildPolicy::FIGHT
        )
        , SHINY(
            "<b>A shiny Pokemon on the way:</b>",
            {
                {ShinyChoice::CATCH,        "catch",        "Catch it"},
                {ShinyChoice::LIKE_OTHERS,  "like-others",  "Treat it like the others"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            ShinyChoice::CATCH
        )
        , EXTRA_LEVELS(
            "<b>Extra levels when training:</b><br>Train this many levels above what the story plans (safer battles, longer training).",
            LockMode::LOCK_WHILE_RUNNING,
            0, 0, 20
        )
        , TRIES(
            "<b>Tries per part:</b><br>When something goes wrong, go back and try again this many times before stopping.",
            LockMode::LOCK_WHILE_RUNNING,
            6, 1, 50
        )
        , SPEED(
            "<b>Speed:</b><br>As fast as the computer can takes one core of the processor.",
            {
                {Speed::FASTEST,    "fastest",  "As fast as the computer can"},
                {Speed::FOUR_TIMES, "4x",       "4x"},
                {Speed::TWICE,      "2x",       "2x"},
                {Speed::CONSOLE,    "1x",       "1x (the speed of a DS)"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            Speed::FASTEST
        )
        , RESTART_AFTER_ERROR(
            "<b>Start again by itself after an error:</b><br>When the program stops because something in the game "
            "went wrong, AIPlaysAll presses Start again after a minute and the story goes on from the save. "
            "At most 3 times an hour. Never after Stop, or in a new game before its first save.",
            LockMode::LOCK_WHILE_RUNNING,
            false
        )
        , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
        , NOTIFICATIONS({
            &NOTIFICATION_STATUS_UPDATE,
            &NOTIFICATION_PROGRAM_FINISH,
            &NOTIFICATION_ERROR_FATAL,
        })
    {
        PA_ADD_STATIC(ABOUT);
        PA_ADD_OPTION(SCREEN);
        PA_ADD_OPTION(CORE);
        PA_ADD_OPTION(GAME);
        PA_ADD_OPTION(STARTER);
        PA_ADD_OPTION(NEW_GAME);
        PA_ADD_OPTION(PLAYER);
        PA_ADD_OPTION(NAME);
        PA_ADD_OPTION(RIVAL);
        PA_ADD_OPTION(STOP_AFTER);
        PA_ADD_OPTION(STOP_AFTER_DIAMOND);
        PA_ADD_OPTION(WILD);
        PA_ADD_OPTION(SHINY);
        PA_ADD_OPTION(EXTRA_LEVELS);
        PA_ADD_OPTION(TRIES);
        PA_ADD_OPTION(SPEED);
        PA_ADD_OPTION(RESTART_AFTER_ERROR);
        PA_ADD_OPTION(NOTIFICATIONS);
        GAME.add_listener(*this);
        DsAutoStory::on_config_value_changed(this);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override;

private:
    //  The list of the game that was chosen.
    virtual void on_config_value_changed(void*) override{
        const GameInfo* game = game_of(code_of_file(GAME));
        const bool diamond = game != nullptr && !is_platinum(*game);
        STOP_AFTER.set_visibility(diamond ? ConfigOptionState::HIDDEN : ConfigOptionState::ENABLED);
        STOP_AFTER_DIAMOND.set_visibility(diamond ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
    }

private:
    StaticTextOption ABOUT;
    DsScreenOption SCREEN;
    PathOption CORE;
    PathOption GAME;
    EnumDropdownOption<uint16_t> STARTER;
    BooleanCheckBoxOption NEW_GAME;
    EnumDropdownOption<Player> PLAYER;
    StringOption NAME;
    StringOption RIVAL;
    IntegerEnumDropdownOption STOP_AFTER;
    IntegerEnumDropdownOption STOP_AFTER_DIAMOND;
    EnumDropdownOption<WildPolicy> WILD;
    EnumDropdownOption<ShinyChoice> SHINY;
    SimpleIntegerOption<uint8_t> EXTRA_LEVELS;
    SimpleIntegerOption<uint8_t> TRIES;
    EnumDropdownOption<Speed> SPEED;
    BooleanCheckBoxOption RESTART_AFTER_ERROR;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};


void DsAutoStory::program(ProgramEnvironment& env, CancellableScope& scope){
    AutoStory_Descriptor::Stats& stats = env.current_stats<AutoStory_Descriptor::Stats>();
    PartCounts::tells_its_parts();

    StorySettings settings;
    settings.starter = STARTER;
    settings.new_game.girl = PLAYER == Player::GIRL;
    settings.new_game.name = (std::string)NAME;
    settings.new_game.rival = (std::string)RIVAL;
    settings.start_new_game = NEW_GAME;
    settings.wild = WILD;
    settings.shiny = SHINY == ShinyChoice::CATCH ? ShinyPolicy::CATCH : ShinyPolicy::LIKE_OTHERS;
    settings.extra_levels = (int)(uint8_t)EXTRA_LEVELS;
    settings.tries = (uint8_t)TRIES;
    if (!is_name(settings.new_game.name) || !is_name(settings.new_game.rival)){
        throw UserSetupError(env.logger(), "A name can have up to 7 letters and digits, without spaces or accents.");
    }

    DsEmulatorOptions options;
    options.core_path = (std::string)CORE;
    options.rom_path = (std::string)GAME;
    if (options.core_path.empty() || options.rom_path.empty()){
        throw UserSetupError(
            env.logger(),
            std::string("Choose ") + (options.core_path.empty() ? "the emulator core" : "the file of your game") +
            " first: the text at the top of the page says which one."
        );
    }
    //  Before the emulator: that takes longer, and makes a folder for the game.
    const std::string code = code_of_file(options.rom_path);
    const GameInfo* const game = game_of(code);
    if (game == nullptr){
        throw UserSetupError(
            env.logger(),
            code.size() < 4
                ? "This file of the game can't be read: " + options.rom_path
                : "This is not the American Pokemon Platinum, Diamond or Pearl: the cartridge says \"" + code + "\"."
        );
    }
    env.log(std::string("The game: ") + game->name + ".");
    settings.stop_after = checkpoint_of(*game, is_platinum(*game) ? STOP_AFTER : STOP_AFTER_DIAMOND);

    StoryFile story;
    try{
        story = story_of(*game, settings.starter);
    }catch (const std::exception& error){
        throw InternalProgramError(
            &env.logger(), PA_CURRENT_FUNCTION, std::string("The story of ") + game->name + " can't be read: " + error.what()
        );
    }

    options.start_save = settings.start_new_game ? StartSave::BLANK : StartSave::KEEP;
    options.speed = speed_of(SPEED);
    options.on_frame = [&scope]{ scope.throw_if_cancelled(); };
    options.feed = SCREEN.feed();
    DsEmulator ds(env.logger(), std::move(options));

    const QFileInfo save(QString::fromStdString(ds.save_file()));
    if (!settings.start_new_game && !save.exists()){
        env.log("There is no save yet, so a new game starts.", COLOR_BLUE);
        settings.start_new_game = true;
    }
    StateFolder states(
        env.logger(), save.dir().absoluteFilePath("states").toStdString(), ds.core_name() + "\n" + ds.game_code()
    );

    //  Where the program is, for the stream and for a start again after an error.
    const RunResetsScope resets_scope("Auto Story", (int)settings.tries);
    const StoryProgressScope progress_scope(std::string(game->name) + ": Auto Story", game->badges);
    allow_restart(
        RESTART_AFTER_ERROR && !settings.start_new_game,
        RESTART_AFTER_ERROR ? "The new game had not saved yet, so there is no save to go on from." : ""
    );
    Reporter reporter(env, stats, *game, ds, states, NOTIFICATION_STATUS_UPDATE, [&]{
        //  The next start goes on from this save, and must not put it away.
        if (NEW_GAME){
            NEW_GAME = false;
            request_panel_settings_save();
        }
        allow_restart(RESTART_AFTER_ERROR);
    });

    StoryEnd end = StoryEnd::HALL_OF_FAME;
    try{
        end = play_story(ds, story, settings, reporter);
    }catch (const StoryError& error){
        reporter.log_state(error.state());
        ImageRGB32 picture = picture_of(ds.last_picture());
        if (!picture){
            throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, error.what());
        }
        throw OperationFailedExceptionWithScreenshot(
            ErrorReportMode::NO_ERROR_REPORT, error.what(), nullptr, std::move(picture)
        );
    }

    if (end == StoryEnd::LEFT_OPEN_SHINY){
        const std::string file = states.export_state("shiny.state", ds.save_state());
        throw OperationFailedExceptionWithScreenshot(
            ErrorReportMode::NO_ERROR_REPORT,
            file.empty()
                ? std::string("A shiny Pokemon, and no ball to catch it with. The program stopped, but the battle could not be kept.")
                : "A shiny Pokemon, and no ball to catch it with. The battle is kept in " + file +
                    ": load it in RetroArch with the same emulator core and the same game to go on by hand.",
            nullptr, picture_of(ds.last_picture())
        );
    }
    reporter.part_done();
    env.log(
        end == StoryEnd::HALL_OF_FAME ? "You are in the Hall of Fame." : "The story is done up to where it had to stop.",
        COLOR_BLUE
    );
    send_program_finished_notification(
        env, NOTIFICATION_PROGRAM_FINISH,
        end == StoryEnd::HALL_OF_FAME ? "You are in the Hall of Fame." : "Stopped where it had to.",
        picture_of(ds.last_picture())
    );
}


}   //  namespace

std::unique_ptr<ComputerProgramInstance> AutoStory_Descriptor::make_instance() const{
    return std::make_unique<DsAutoStory>();
}



//
//  Tests
//

namespace{


//  The stories that are in the program, for each starter.
class Test_DsStory_Stories : public UnitTest{
public:
    Test_DsStory_Stories() : UnitTest("AIPlaysAll::DsStory - The stories"){}

    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        for (const GameInfo& game : games()) for (const uint16_t starter : {TURTWIG, CHIMCHAR, PIPLUP}){
            try{
                const StoryFile story = story_of(game, starter);
                const std::vector<ListedCheckpoint>& listed = checkpoints(game);
                if (!story.complete || story.checkpoints.size() != listed.size() || story.checkpoints.size() < 100){
                    return std::string("The story of ") + game.name + " with starter " + std::to_string(starter) + " is not complete.";
                }
                if (story.game != game.story || game.badges.size() != 8 || story.checkpoints.back().badges != 8){
                    return std::string("The story of ") + game.name + " is another one.";
                }
                for (size_t c = 0; c < listed.size(); c++){
                    if (listed[c].id != story.checkpoints[c].id){
                        return std::string("The list for ") + game.name + " is another one.";
                    }
                }
                for (const StoryCheckpoint& checkpoint : story.checkpoints){
                    const int chapter = chapter_of(checkpoint.id);
                    if (chapter < 0 || chapter > 10 || checkpoint.title.empty()){
                        return "A checkpoint without a good name: " + checkpoint.id;
                    }
                }
            }catch (const std::exception& error){
                logger.log(error.what(), COLOR_RED);
                return std::string(error.what());
            }
        }
        if (!is_name("") || !is_name("Lucas7") || is_name("TooLong8") || is_name("a b") || is_name("\xc3\xa9")){
            return "is_name()";
        }
        return true;
    }
};


}   //  namespace

void add_tests_DsStoryProgram(UnitTestDatabase& database){
    database.add<Test_DsStory_Stories>();
}


}
}
}

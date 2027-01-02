/*  AIPlaysAll Pokemon GO (the programs of the phone)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <chrono>
#include <functional>
#include <thread>
#include <stdexcept>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/Options/TextEditOption.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/Tools/FileDownloader.h"
#include "ComputerPrograms/ComputerProgram.h"
#include "Pokemon/Pokemon_Strings.h"
#include "AIPlaysAll_Discord.h"
#include "AIPlaysAll_Firmware.h"
#include "AIPlaysAll_Mobile.h"
#include "AIPlaysAll_PhoneUsb.h"
#include "AIPlaysAll_PhoneView.h"
#include "AIPlaysAll_PokemonGo.h"
#include "AIPlaysAll_PokemonGoBot.h"
#include "AIPlaysAll_PokemonGoLayout.h"
#include "AIPlaysAll_PokemonGoChapter.h"
#include "AIPlaysAll_PokemonGoEvents.h"
#include "AIPlaysAll_PokemonGoFlow.h"
#include "AIPlaysAll_PokemonGoPhone.h"
#include "AIPlaysAll_PokemonGoRepairs.h"
#include "AIPlaysAll_PokemonGoTeams.h"
#include "AIPlaysAll_PokemonGoTeamsFiles.h"
#include "AIPlaysAll_PokemonGoText.h"
#include "AIPlaysAll_PokemonGoVivillon.h"
#include "AIPlaysAll_Android.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{


namespace{

//  The logger of a download that the program can do without (the calendar of the events, PvPoke's rankings): its failure is said as a
//  warning (orange), not as an error, because the file of the last time is used. Before, "Network Error: Operation timed out" stood as the
//  first error of a run in the debug report (build 0.3.0.78) while nothing went wrong.
class DownloadLogger : public Logger{
public:
    explicit DownloadLogger(Logger& inner) : m_inner(inner) {}
    using Logger::log;
    void log(const std::string& msg, Color, LogLevel) override{
        m_inner.log(msg, COLOR_ORANGE, LogLevel::Warning);
    }
private:
    Logger& m_inner;
};



//  What a program is. A SERVICE program plays with some of the bot's switches on
//  (all the others off) and stays while it runs; the others run one part of the
//  bot (one of the parts of Chapter, the battles or the teams) and end with it.
enum class Kind{
    SERVICE,        //  spin, catch, gifts, the daily run, Rocket, GO Pass
    BATTLES,        //  a set of GO Battle League battles
    TEAMS,          //  your Pokémon and the teams of the leagues
    PART,           //  any one part of the bot
    VIVILLON,       //  friends for a pattern of Vivillon, and their postcards
};

struct Preset{
    const char* identifier;
    const char* name;
    const char* description;
    bool spin;
    bool catching;
    bool gifts;
    bool rocket;
    bool quests;
    Kind kind;
    bool choose = false;    //  Auto play: what it does (spin, catch, gifts, Rocket, GO Pass) is chosen with the options
};

//  Can AIPlaysAll play this preset itself (the parts of gamebot.py that are ported to C++)?  Spinning PokéStops, catching Pokémon, the gifts,
//  the GO Pass rewards, the clean-up of a full bag, Team GO Rocket and the daily run (the apps of the phone one after the other, the battles
//  first, and the weekly teams of each app).  "Your Pokémon and teams" has its own way (run_teams()).
bool claude_can_play(const Preset& preset){
    return preset.kind == Kind::SERVICE && (preset.spin || preset.catching || preset.gifts || preset.choose);
}

const Preset PRESETS[] = {
    {
        "AIPlaysAll:PokemonGO:AutoPlay", "Auto play",
        "Plays Pokémon GO on its own on the Android phone on this computer's USB, the way you choose below: spin PokéStops, catch "
        "Pokémon, open and send gifts, battle Team GO Rocket and claim the GO Pass rewards, each on or off, with all "
        "the options of the catch, the bag and the look, and the clean-up of a full bag. AIPlaysAll itself plays "
        "(experimental), with the picture and the taps over USB. Pokémon GO must be on the map. With \"Every "
        "Pokémon GO app\" on, it plays each Pokémon GO app of the phone (each one another account) one after the other,"
        " from a start time and for at most the minutes you give, and can fight GO Battle League battles first.",
        true, true, true, false, false, Kind::SERVICE, true,
    },
    {
        "AIPlaysAll:PokemonGO:Battles", "GO Battle League",
        "Fights GO Battle League battles on the Android phone on this computer's USB: from the map to the party screen of the "
        "league (the rewards of a finished set and a new rank are collected on the way), the team of three, the fight "
        "(charged attacks, shields, switching, giving up a lost fight) and the result screen, as many battles as you "
        "set. AIPlaysAll itself plays (the picture and the taps go over USB; Tesseract must be installed on this "
        "computer). Pokémon GO must be on the map. Experimental: not tried on a real phone with AIPlaysAll yet. "
        "Fighting real trainers with a bot is against Niantic's Terms of Service.",
        false, false, false, false, false, Kind::BATTLES,
    },
    {
        "AIPlaysAll:PokemonGO:Teams", "Your Pokémon and teams",
        "Reads your Pokémon and works out the best team of three for each league (the PvPoke rankings, how the IVs fit "
        "the CP cap, Pokémon that can still be powered up or evolved under the cap): the leagues of now, a tag per "
        "league, the scan of the Pokémon storage, shadow, lucky and purified, the teams, their moves and candy, and the"
        " tags of the team members; the team of the battle league becomes the team of GO Battle League, and the team of"
        " each league becomes a saved battle party named AIPlaysAll (the game fights with it). Pick the step; the "
        "weekly round does them all. Scanning everything takes an hour or more. Pokémon GO must be on the map. "
        "AIPlaysAll itself plays (the picture and the taps go over USB; Tesseract must be installed on this "
        "computer). Experimental: not tried on a real phone "
        "with AIPlaysAll yet.",
        false, false, false, false, false, Kind::TEAMS,
    },
    {
        "AIPlaysAll:PokemonGO:Vivillon", "Vivillon friends",
        "Helps you to the pattern of Vivillon that you want, for example Ocean. Which pattern you get depends on where the postcards "
        "come from that you pin, so you need friends in that part of the world. You paste friend codes that other players gave out "
        "for this, with the country or the flag next to each code; AIPlaysAll does not look for codes itself. It sends a friend request "
        "to the players from a place that gives the pattern. Then it opens the gifts of your friends and first pins the "
        "postcards of that pattern: 3 for the first Scatterbug, 9 more for the second, 15 more for each one after that. Run it again on "
        "other days, because friends must accept first. Pokémon GO must be on the map and in English. "
        "AIPlaysAll itself plays (the picture and the taps go over USB; Tesseract must be installed on this computer). "
        "Experimental: not tried on a real phone yet.",
        false, false, false, false, false, Kind::VIVILLON,
    },
    {
        "AIPlaysAll:PokemonGO:Part", "One part of the bot",
        "Runs one part of the Pokémon GO bot on its own, from the screen the game is on: a look at what the bot sees "
        "(no taps), the live video, one GO Battle League battle or the fight that is going on, a Team GO Rocket battle,"
        " one throw, the bag, the GO Pass rewards, the Pokémon storage, gifts. AIPlaysAll itself runs it "
        "(experimental).",
        false, false, false, false, false, Kind::PART,
    },
};
constexpr size_t PRESET_COUNT = sizeof(PRESETS) / sizeof(PRESETS[0]);


//  The parts of the bot that run on their own: the chapters of chapters.py of the Python bot (removed on
//  12 December 2026), ported to C++.
struct Part{
    const char* key;
    const char* group;
    const char* title;
};
const char* const TEAMS_GROUP = "Your Pokémon and teams";
const Part PARTS[] = {
    {"screen",       "Checks",              "What the bot sees"},
    {"video",        "Checks",              "Live video"},
    {"look",         "Checks",              "Looking: video against screenshots"},
    {"checks",       "Checks",              "All checks without taps"},
    {"play",         "Checks",              "Normal play for 3 minutes"},
    {"battle_menu",  "GO Battle League",    "To the party screen"},
    {"battle_one",   "GO Battle League",    "One battle"},
    {"battle_fight", "GO Battle League",    "The fight on the screen"},
    {"battle_set",   "GO Battle League",    "All battles of the setting"},
    {"rocket",       "Team GO Rocket",      "Rocket battle"},
    {"rocket_fight", "Team GO Rocket",      "The Rocket fight on the screen"},
    {"leagues",      TEAMS_GROUP,           "Read the leagues of now"},
    {"tags",         TEAMS_GROUP,           "Make a tag for each league"},
    {"scan_test",    TEAMS_GROUP,           "Scan the first 5 Pokémon"},
    {"scan",         TEAMS_GROUP,           "Scan all your Pokémon"},
    {"scan_new",     TEAMS_GROUP,           "Scan the Pokémon of the last week"},
    {"scan_flags",   TEAMS_GROUP,           "Find shadow, lucky and purified"},
    {"teams",        TEAMS_GROUP,           "Make the teams"},
    {"check_team",   TEAMS_GROUP,           "Check the moves and candy of the teams"},
    {"tag_teams",    TEAMS_GROUP,           "Tag the team members"},
    {"parties",      TEAMS_GROUP,           "Make the battle parties"},
    {"refresh",      TEAMS_GROUP,           "The weekly round"},
    {"catch",        "Catching",            "Catch this Pokémon"},
    {"throw",        "Catching",            "One throw"},
    {"bag",          "Items and rewards",   "Clean up the bag"},
    {"quests",       "Items and rewards",   "Claim GO Pass rewards"},
    {"storage",      "Items and rewards",   "Pokémon storage: look"},
    {"gifts",        "Items and rewards",   "Gifts"},
};
constexpr size_t PART_COUNT = sizeof(PARTS) / sizeof(PARTS[0]);

size_t part_index(const char* key){
    for (size_t c = 0; c < PART_COUNT; c++){
        if (std::string(PARTS[c].key) == key){
            return c;
        }
    }
    return 0;
}

//  A list for a dropdown: the numbers of the parts are the values.
IntegerEnumDropdownDatabase part_database(bool teams_only){
    IntegerEnumDropdownDatabase database;
    for (size_t c = 0; c < PART_COUNT; c++){
        const bool teams = std::string(PARTS[c].group) == TEAMS_GROUP;
        if (teams_only && !teams){
            continue;
        }
        database.add(c, PARTS[c].key, teams_only ? PARTS[c].title : std::string(PARTS[c].group) + ": " + PARTS[c].title);
    }
    return database;
}


//  The patterns of Vivillon for a dropdown: 1 is the first of Vivillon::patterns().  `none`: 0 is no pattern.
IntegerEnumDropdownDatabase vivillon_database(bool none){
    IntegerEnumDropdownDatabase database;
    if (none){
        database.add(0, "none", "None");
    }
    const std::vector<Vivillon::Pattern>& all = Vivillon::patterns();
    for (size_t c = 0; c < all.size(); c++){
        database.add(c + 1, all[c].key, all[c].name);
    }
    return database;
}


enum class Throw{
    REALISTIC,
    OFF,
    NICE,
    GREAT,
    EXCELLENT,
};

const char* throw_slug(Throw value){
    switch (value){
    case Throw::OFF:        return "off";
    case Throw::NICE:       return "nice";
    case Throw::GREAT:      return "great";
    case Throw::EXCELLENT:  return "excellent";
    case Throw::REALISTIC:  break;
    }
    return "realistic";
}

const QRegularExpression& time_pattern(){
    static const QRegularExpression pattern("^([01]\\d|2[0-3]):[0-5]\\d$");
    return pattern;
}

//  As the agent checks them (the bot reads them from its control file).
const QRegularExpression& league_pattern(){
    static const QRegularExpression pattern("^[A-Za-z0-9][A-Za-z0-9 '\\-]{0,39}$");
    return pattern;
}
const QRegularExpression& app_pattern(){
    static const QRegularExpression pattern("^(|com\\.nianticlabs\\.pokemongo[A-Za-z0-9._]{0,60})$");
    return pattern;
}


//  The counters of a program that AIPlaysAll plays itself (the history of the days of the bot's web page, extras.COUNTERS): they go
//  to the Runs panel with each run, so the days and the battles of today are there.
struct GoStats : public StatsTracker{
    GoStats()
        : stops(m_stats["Stops"])
        , caught(m_stats["Caught"])
        , fled(m_stats["Fled"])
        , won(m_stats["Won"])
        , lost(m_stats["Lost"])
        , asked(m_stats["Friend Requests"])
        , postcards(m_stats["Postcards Pinned"])
    {
        m_display_order.emplace_back("Stops");
        m_display_order.emplace_back("Caught");
        m_display_order.emplace_back("Fled");
        m_display_order.emplace_back("Won");
        m_display_order.emplace_back("Lost");
        m_display_order.emplace_back("Friend Requests", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Postcards Pinned", HIDDEN_IF_ZERO);
    }

    std::atomic<uint64_t>& stops;
    std::atomic<uint64_t>& caught;
    std::atomic<uint64_t>& fled;
    std::atomic<uint64_t>& won;
    std::atomic<uint64_t>& lost;
    std::atomic<uint64_t>& asked;
    std::atomic<uint64_t>& postcards;
};

//  A count of the bot ("stops", "caught", "fled", "won", "lost", "asked", "postcards") in the counters of the program.
std::function<void(const QString&)> stats_counter(ProgramEnvironment& env){
    return [&env](const QString& key){
        GoStats& stats = env.current_stats<GoStats>();
        if (key == "stops"){
            stats.stops++;
        }else if (key == "caught"){
            stats.caught++;
        }else if (key == "fled"){
            stats.fled++;
        }else if (key == "won"){
            stats.won++;
        }else if (key == "lost"){
            stats.lost++;
        }else if (key == "asked"){
            stats.asked++;
        }else if (key == "postcards"){
            stats.postcards++;
        }else{
            return;
        }
        env.update_stats();
    };
}


class GoProgram_Descriptor : public ComputerProgramDescriptor{
public:
    explicit GoProgram_Descriptor(const Preset& preset)
        : ComputerProgramDescriptor(
            preset.identifier,
            Pokemon::STRING_POKEMON + " GO", preset.name,
            "",
            preset.description,
            PanelQualityStanding::EXPERIMENTAL
        )
        , m_preset(preset)
    {}

    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override;
    virtual std::unique_ptr<StatsTracker> make_stats() const override{
        return std::make_unique<GoStats>();
    }

private:
    const Preset& m_preset;
};


class GoProgram : public ComputerProgramInstance{
public:
    explicit GoProgram(const Preset& preset)
        : m_preset(preset)
        , SETUP_TEXT(
            "<b>The phone:</b> Pokémon GO runs on the Android phone that is plugged into this computer's USB (choose "
            "Android phone as the console in the setup). AIPlaysAll looks at the phone and plays, with the picture and "
            "the taps over USB. Press "
            "Stop to end it. Use a spare account: automation is against Niantic's Terms of Service."
        )
        , GUIDE_TEXT(
            "<b>Guide:</b> what Auto play does, what each option means and what to do when it gets stuck: "
            "<a href=\"https://github.com/MajorLOL/AIPlaysAll/blob/main/docs/GO-AUTOPLAY.md\">the Auto play guide</a>. "
            "Every step of a run, with the log lines and the picture it saves in PokemonGo/pictures: "
            "<a href=\"https://github.com/MajorLOL/AIPlaysAll/blob/main/docs/GO-AUTOPLAY-STEPS.md\">the steps</a>."
        )
        , PART_CHOICE(
            "<b>Part:</b><br>Which part of the bot to run, from the screen the game is on now.",
            part_database(false),
            LockMode::LOCK_WHILE_RUNNING,
            part_index("screen")
        )
        , TEAMS_CHOICE(
            "<b>Step:</b><br>What to do with your Pokémon. The weekly round does the leagues, the tags, the Pokémon "
            "of the last week, shadow, lucky and purified, the teams, their moves and candy, the tags, the "
            "battle team and the battle parties in one go.",
            part_database(true),
            LockMode::LOCK_WHILE_RUNNING,
            part_index("refresh")
        )
        , BATTLE_AUTO(
            "GO Battle League: fight the battles first, in every Pokémon GO app (each account its own battles). Against real trainers: "
            "the likeliest to be reported and banned, and never on a stream",
            LockMode::LOCK_WHILE_RUNNING, false
        )
        , SCHEDULE_ON(
            "Every Pokémon GO app of the phone (each one another account), one after the other: from the start time below, "
            "for at most the minutes below, and again the next day",
            LockMode::LOCK_WHILE_RUNNING, true
        )
        , TEAMS_WEEKLY("Keep the teams up to date: once a week the leagues, tags, new Pokémon and teams of each game", LockMode::LOCK_WHILE_RUNNING, false)
        , BATTLE_LEAGUE(
            false,
            "<b>League:</b><br>The league as the game names it (Great League, Ultra League, Master League, ...). When it is not open this week, "
            "an open one with that name in it or with the same maximum CP is played (a cup, for example).",
            LockMode::LOCK_WHILE_RUNNING,
            "Great League", "Great League"
        )
        , BATTLE_COUNT(
            "<b>Battles:</b><br>How many battles in one run, for each Pokémon GO app that fights.",
            LockMode::LOCK_WHILE_RUNNING,
            5, 1, 50
        )
        , BATTLE_APP(
            false,
            "<b>Pokémon GO app:</b><br>In Auto play every Pokémon GO app fights (each one is another account): this is the one "
            "that goes first. In the other programs it is the app that is played. Empty: the first app (com.nianticlabs.pokemongo). "
            "Otherwise the name of the app, like com.nianticlabs.pokemongo.ares.",
            LockMode::LOCK_WHILE_RUNNING,
            "", "com.nianticlabs.pokemongo"
        )
        , BATTLE_GIVE_UP("Give up a battle that is lost (when the last Pokémon cannot win any more)", LockMode::LOCK_WHILE_RUNNING, true)
        , THROW_TARGET(
            "<b>Throw:</b><br>Where the ball is aimed. Realistic: like a person does, no matter what the ring "
            "says. The others aim for that kind of throw.",
            {
                {Throw::REALISTIC,  "realistic",    "Realistic"},
                {Throw::NICE,       "nice",         "Nice"},
                {Throw::GREAT,      "great",        "Great"},
                {Throw::EXCELLENT,  "excellent",    "Excellent"},
                {Throw::OFF,        "off",          "No aiming (a plain throw)"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            Throw::REALISTIC
        )
        , CURVEBALL("Always throw a curveball", LockMode::LOCK_WHILE_RUNNING, false)
        , BUDDY("My buddy walks along on the map", LockMode::LOCK_WHILE_RUNNING, false)
        , FIND_SHINY("Tell me on Discord after catching: new shinies (needs a channel with the tag Showcase)", LockMode::LOCK_WHILE_RUNNING, true)
        , FIND_PERFECT("Tell me on Discord after catching: new 100% Pokémon (4 stars, 15/15/15)", LockMode::LOCK_WHILE_RUNNING, true)
        , FIND_XXL("Tell me on Discord after catching: new XXL Pokémon", LockMode::LOCK_WHILE_RUNNING, false)
        , FIND_XXS("Tell me on Discord after catching: new XXS Pokémon", LockMode::LOCK_WHILE_RUNNING, false)
        , SPIN_ON("Spin PokéStops", LockMode::LOCK_WHILE_RUNNING, true)
        , CATCH_ON("Catch wild Pokémon", LockMode::LOCK_WHILE_RUNNING, true)
        , ROCKET_ON("Team GO Rocket at a PokéStop: go there first, before catching, and battle it (the Shadow Pokémon is caught afterwards)", LockMode::LOCK_WHILE_RUNNING, false)
        , ROCKET_COUNTERS("Team GO Rocket: choose the best three of my own Pokémon against each Grunt or leader, from their line-ups on LeekDuck "
            "(needs a scan of my Pokémon; without one the recommended party fights)", LockMode::LOCK_WHILE_RUNNING, true)
        , ROCKET_REVIVE("Team GO Rocket: after a lost battle, give the Pokémon of my party a Max Revive from the bag, or a Revive when there is none", LockMode::LOCK_WHILE_RUNNING, true)
        , QUESTS_ON("GO Pass: claim the rewards when the quest button on the map turns gold", LockMode::LOCK_WHILE_RUNNING, false)
        , SPIN_ONLY_WHEN_FULL("Spin PokéStops when the Pokémon storage is full (catching pauses until there is room)", LockMode::LOCK_WHILE_RUNNING, false)
        , GIFTS_OPEN("Open gifts from friends", LockMode::LOCK_WHILE_RUNNING, true)
        , GIFTS_SEND("Send gifts to friends", LockMode::LOCK_WHILE_RUNNING, true)
        , VIVILLON_PIN(
            "<b>Vivillon:</b><br>Pin the postcards of this pattern to the Postcard Book before a gift is opened (experimental). "
            "None: no postcards are pinned.",
            vivillon_database(true),
            LockMode::LOCK_WHILE_RUNNING,
            0
        )
        , VIVILLON_PATTERN(
            "<b>Pattern:</b><br>The pattern of Vivillon that you want.",
            vivillon_database(false),
            LockMode::LOCK_WHILE_RUNNING,
            Vivillon::pattern_index("ocean").value_or(0) + 1
        )
        , VIVILLON_CODES(
            "<b>Friend codes:</b><br>Paste them here with the country, its flag or the name of the pattern next to each code, for example from a list on which players "
            "offer their own code. The rest of the text does no harm. Empty: no friend requests are sent, only the postcards are pinned.",
            LockMode::LOCK_WHILE_RUNNING,
            "", "1234 5678 9012 New Zealand"
        )
        , VIVILLON_UNKNOWN("Also ask the codes without a country next to them", LockMode::LOCK_WHILE_RUNNING, true)
        , VIVILLON_MOST(
            "<b>Friend requests in one run:</b><br>At most this many. A code that was asked before is passed over.",
            LockMode::LOCK_WHILE_RUNNING,
            20, 1, 100
        )
        , VIVILLON_GIFTS("Open the gifts of my friends, and pin the postcards of the pattern first", LockMode::LOCK_WHILE_RUNNING, true)
        , VIVILLON_ONLY("Open only the gifts with a postcard of the pattern (the game opens a limited number of gifts a day)", LockMode::LOCK_WHILE_RUNNING, false)
        , VIVILLON_KEEP("Keep the postcards in the Postcard Book (off: each one is taken out again right after, so that the book does not fill up)", LockMode::LOCK_WHILE_RUNNING, true)
        , DAILY_TIME(false, "<b>Daily start (HH:MM):</b><br>When the day's run begins.", LockMode::LOCK_WHILE_RUNNING, "08:00", "08:00")
        , DAILY_MAX_MIN(
            "<b>Stop after (minutes):</b><br>How long a run may take, all games together.",
            LockMode::LOCK_WHILE_RUNNING,
            480, 5, 1440
        )
        , DAILY_APP1_MIN(
            "<b>First app (minutes):</b><br>How long the first app (com.nianticlabs.pokemongo) may play in a run, "
            "then the next app plays. 0: an equal share of the time above.",
            LockMode::LOCK_WHILE_RUNNING,
            0, 0, 1440
        )
        , DAILY_APP2_MIN(
            "<b>Second app (minutes):</b><br>The same for the second app (com.nianticlabs.pokemongo.ares). "
            "0: an equal share of the time above.",
            LockMode::LOCK_WHILE_RUNNING,
            0, 0, 1440
        )
        , DAILY_NOW("Begin a run right away (otherwise it waits for the daily start)", LockMode::LOCK_WHILE_RUNNING, true)
        , EVENTS_ON(
            "Also play during Pokémon GO events (Community Day, Spotlight Hour): a run of its own when none is going, past the time limit when one is. "
            "The events come from the public calendar of LeekDuck.",
            LockMode::LOCK_WHILE_RUNNING, true
        )
        , CLOSE_WHEN_FULL("Close the game when the Pokémon storage and the bag are both full", LockMode::LOCK_WHILE_RUNNING, true)
        , BAG_CLEAN("Clean up a full bag (throws away what is above the numbers below)", LockMode::LOCK_WHILE_RUNNING, true)
        , KEEP_TEXT(
            "<b>What a clean-up keeps:</b> how many of each potion, revive, ball and berry stay in the bag; the rest is thrown away. 0: none, 9999: all of them. "
            "Each Pokémon GO app has its own numbers. The store an app came from does not say which one it is: press Start and look which account opens first, that is the first app "
            "(when the battles are not set for another app). "
            "<b>First app</b> (com.nianticlabs.pokemongo, and any other app):"
        )
        , KEEP_POTION("<b>Potion:</b>", LockMode::LOCK_WHILE_RUNNING, 0, 0, 9999)
        , KEEP_SUPER_POTION("<b>Super Potion:</b>", LockMode::LOCK_WHILE_RUNNING, 0, 0, 9999)
        , KEEP_HYPER_POTION("<b>Hyper Potion:</b>", LockMode::LOCK_WHILE_RUNNING, 0, 0, 9999)
        , KEEP_MAX_POTION("<b>Max Potion:</b>", LockMode::LOCK_WHILE_RUNNING, 30, 0, 9999)
        , KEEP_REVIVE("<b>Revive:</b>", LockMode::LOCK_WHILE_RUNNING, 9999, 0, 9999)
        , KEEP_MAX_REVIVE("<b>Max Revive:</b>", LockMode::LOCK_WHILE_RUNNING, 30, 0, 9999)
        , KEEP_POKE("<b>Poké Ball:</b>", LockMode::LOCK_WHILE_RUNNING, 400, 0, 9999)
        , KEEP_GREAT("<b>Great Ball:</b>", LockMode::LOCK_WHILE_RUNNING, 100, 0, 9999)
        , KEEP_ULTRA("<b>Ultra Ball:</b>", LockMode::LOCK_WHILE_RUNNING, 9999, 0, 9999)
        , KEEP_RAZZ("<b>Razz Berry:</b>", LockMode::LOCK_WHILE_RUNNING, 30, 0, 9999)
        , KEEP_NANAB("<b>Nanab Berry:</b>", LockMode::LOCK_WHILE_RUNNING, 30, 0, 9999)
        , KEEP_PINAP("<b>Pinap Berry:</b>", LockMode::LOCK_WHILE_RUNNING, 30, 0, 9999)
        , KEEP_GOLDEN_RAZZ("<b>Golden Razz Berry:</b>", LockMode::LOCK_WHILE_RUNNING, 30, 0, 9999)
        , KEEP_SILVER_PINAP("<b>Silver Pinap Berry:</b>", LockMode::LOCK_WHILE_RUNNING, 30, 0, 9999)
        , KEEP2_TEXT("<b>Second app</b> (com.nianticlabs.pokemongo.ares): what a clean-up keeps there.")
        , KEEP2_POTION("<b>Potion:</b>", LockMode::LOCK_WHILE_RUNNING, 0, 0, 9999)
        , KEEP2_SUPER_POTION("<b>Super Potion:</b>", LockMode::LOCK_WHILE_RUNNING, 0, 0, 9999)
        , KEEP2_HYPER_POTION("<b>Hyper Potion:</b>", LockMode::LOCK_WHILE_RUNNING, 0, 0, 9999)
        , KEEP2_MAX_POTION("<b>Max Potion:</b>", LockMode::LOCK_WHILE_RUNNING, 30, 0, 9999)
        , KEEP2_REVIVE("<b>Revive:</b>", LockMode::LOCK_WHILE_RUNNING, 9999, 0, 9999)
        , KEEP2_MAX_REVIVE("<b>Max Revive:</b>", LockMode::LOCK_WHILE_RUNNING, 30, 0, 9999)
        , KEEP2_POKE("<b>Poké Ball:</b>", LockMode::LOCK_WHILE_RUNNING, 400, 0, 9999)
        , KEEP2_GREAT("<b>Great Ball:</b>", LockMode::LOCK_WHILE_RUNNING, 100, 0, 9999)
        , KEEP2_ULTRA("<b>Ultra Ball:</b>", LockMode::LOCK_WHILE_RUNNING, 9999, 0, 9999)
        , KEEP2_RAZZ("<b>Razz Berry:</b>", LockMode::LOCK_WHILE_RUNNING, 30, 0, 9999)
        , KEEP2_NANAB("<b>Nanab Berry:</b>", LockMode::LOCK_WHILE_RUNNING, 30, 0, 9999)
        , KEEP2_PINAP("<b>Pinap Berry:</b>", LockMode::LOCK_WHILE_RUNNING, 30, 0, 9999)
        , KEEP2_GOLDEN_RAZZ("<b>Golden Razz Berry:</b>", LockMode::LOCK_WHILE_RUNNING, 30, 0, 9999)
        , KEEP2_SILVER_PINAP("<b>Silver Pinap Berry:</b>", LockMode::LOCK_WHILE_RUNNING, 30, 0, 9999)
        , HEAT_PAUSE("Pause when the phone gets too hot (43 °C), until it has cooled down", LockMode::LOCK_WHILE_RUNNING, true)
        , LIVE_LOOK("Look with the live video of the phone (a picture in a tenth of a second instead of 1 to 3 s)", LockMode::LOCK_WHILE_RUNNING, true)
        , FAST_LOOK("Look around like a person", LockMode::LOCK_WHILE_RUNNING, true)
    {
        PA_ADD_OPTION(SETUP_TEXT);
        if (preset.choose){
            PA_ADD_OPTION(GUIDE_TEXT);     //  Auto play: its guide (docs/GO-AUTOPLAY.md) and its steps
        }
        switch (preset.kind){
        case Kind::SERVICE:
            if (preset.choose){
                //  The battles first (MajorLOL, 5 December 2026): they come first in the run as well.
                PA_ADD_OPTION(BATTLE_AUTO);
                PA_ADD_OPTION(BATTLE_LEAGUE);
                PA_ADD_OPTION(BATTLE_COUNT);
                PA_ADD_OPTION(BATTLE_APP);
                PA_ADD_OPTION(BATTLE_GIVE_UP);
                PA_ADD_OPTION(ROCKET_ON);
                PA_ADD_OPTION(ROCKET_COUNTERS);
                PA_ADD_OPTION(ROCKET_REVIVE);
                PA_ADD_OPTION(SPIN_ON);
                PA_ADD_OPTION(CATCH_ON);
                PA_ADD_OPTION(QUESTS_ON);
            }
            if (preset.catching){
                PA_ADD_OPTION(THROW_TARGET);
                PA_ADD_OPTION(CURVEBALL);
                PA_ADD_OPTION(BUDDY);
                PA_ADD_OPTION(FIND_SHINY);
                PA_ADD_OPTION(FIND_PERFECT);
                PA_ADD_OPTION(FIND_XXL);
                PA_ADD_OPTION(FIND_XXS);
            }
            if (preset.catching && preset.spin){
                PA_ADD_OPTION(SPIN_ONLY_WHEN_FULL);
            }
            if (preset.gifts){
                PA_ADD_OPTION(GIFTS_OPEN);
                PA_ADD_OPTION(GIFTS_SEND);
                PA_ADD_OPTION(VIVILLON_PIN);
            }
            if (preset.choose){
                PA_ADD_OPTION(SCHEDULE_ON);
                PA_ADD_OPTION(DAILY_TIME);
                PA_ADD_OPTION(DAILY_MAX_MIN);
                PA_ADD_OPTION(DAILY_APP1_MIN);
                PA_ADD_OPTION(DAILY_APP2_MIN);
                PA_ADD_OPTION(DAILY_NOW);
                PA_ADD_OPTION(EVENTS_ON);
                PA_ADD_OPTION(TEAMS_WEEKLY);
            }
            PA_ADD_OPTION(CLOSE_WHEN_FULL);
            PA_ADD_OPTION(BAG_CLEAN);
            if (preset.choose){
                PA_ADD_OPTION(KEEP_TEXT);
                PA_ADD_OPTION(KEEP_POTION);
                PA_ADD_OPTION(KEEP_SUPER_POTION);
                PA_ADD_OPTION(KEEP_HYPER_POTION);
                PA_ADD_OPTION(KEEP_MAX_POTION);
                PA_ADD_OPTION(KEEP_REVIVE);
                PA_ADD_OPTION(KEEP_MAX_REVIVE);
                PA_ADD_OPTION(KEEP_POKE);
                PA_ADD_OPTION(KEEP_GREAT);
                PA_ADD_OPTION(KEEP_ULTRA);
                PA_ADD_OPTION(KEEP_RAZZ);
                PA_ADD_OPTION(KEEP_NANAB);
                PA_ADD_OPTION(KEEP_PINAP);
                PA_ADD_OPTION(KEEP_GOLDEN_RAZZ);
                PA_ADD_OPTION(KEEP_SILVER_PINAP);
                PA_ADD_OPTION(KEEP2_TEXT);
                PA_ADD_OPTION(KEEP2_POTION);
                PA_ADD_OPTION(KEEP2_SUPER_POTION);
                PA_ADD_OPTION(KEEP2_HYPER_POTION);
                PA_ADD_OPTION(KEEP2_MAX_POTION);
                PA_ADD_OPTION(KEEP2_REVIVE);
                PA_ADD_OPTION(KEEP2_MAX_REVIVE);
                PA_ADD_OPTION(KEEP2_POKE);
                PA_ADD_OPTION(KEEP2_GREAT);
                PA_ADD_OPTION(KEEP2_ULTRA);
                PA_ADD_OPTION(KEEP2_RAZZ);
                PA_ADD_OPTION(KEEP2_NANAB);
                PA_ADD_OPTION(KEEP2_PINAP);
                PA_ADD_OPTION(KEEP2_GOLDEN_RAZZ);
                PA_ADD_OPTION(KEEP2_SILVER_PINAP);
            }
            PA_ADD_OPTION(HEAT_PAUSE);
            PA_ADD_OPTION(LIVE_LOOK);
            PA_ADD_OPTION(FAST_LOOK);
            break;
        case Kind::BATTLES:
            PA_ADD_OPTION(BATTLE_LEAGUE);
            PA_ADD_OPTION(BATTLE_COUNT);
            PA_ADD_OPTION(BATTLE_APP);
            PA_ADD_OPTION(BATTLE_GIVE_UP);
            PA_ADD_OPTION(HEAT_PAUSE);
            PA_ADD_OPTION(LIVE_LOOK);
            break;
        case Kind::TEAMS:
            PA_ADD_OPTION(TEAMS_CHOICE);
            PA_ADD_OPTION(BATTLE_LEAGUE);
            PA_ADD_OPTION(BATTLE_APP);
            PA_ADD_OPTION(HEAT_PAUSE);
            PA_ADD_OPTION(LIVE_LOOK);
            break;
        case Kind::PART:
            PA_ADD_OPTION(PART_CHOICE);
            PA_ADD_OPTION(BATTLE_LEAGUE);
            PA_ADD_OPTION(BATTLE_COUNT);
            PA_ADD_OPTION(BATTLE_APP);
            PA_ADD_OPTION(BATTLE_GIVE_UP);
            PA_ADD_OPTION(HEAT_PAUSE);
            PA_ADD_OPTION(LIVE_LOOK);
            break;
        case Kind::VIVILLON:
            PA_ADD_OPTION(VIVILLON_PATTERN);
            PA_ADD_OPTION(VIVILLON_CODES);
            PA_ADD_OPTION(VIVILLON_UNKNOWN);
            PA_ADD_OPTION(VIVILLON_MOST);
            PA_ADD_OPTION(VIVILLON_GIFTS);
            PA_ADD_OPTION(VIVILLON_ONLY);
            PA_ADD_OPTION(VIVILLON_KEEP);
            PA_ADD_OPTION(GIFTS_SEND);
            PA_ADD_OPTION(BATTLE_APP);
            break;
        }
        //  The phone itself, live, under the options: a click is a tap, a drag a swipe.
        PA_ADD_STATIC(PHONE_VIEW);
    }

    virtual std::string check_validity() const override{
        if (m_preset.choose && !SPIN_ON && !CATCH_ON && !GIFTS_OPEN && !GIFTS_SEND && !ROCKET_ON && !QUESTS_ON){
            return "Choose at least one thing to do: spin, catch, gifts, Team GO Rocket or the GO Pass.";
        }
        if (m_preset.gifts && !GIFTS_OPEN && !GIFTS_SEND){
            return "Choose to open gifts, to send gifts, or both.";
        }
        if (m_preset.choose && (bool)BATTLE_AUTO && !SCHEDULE_ON){
            return "The GO Battle League battles are fought at the start of a run: switch on \"Every Pokémon GO app\" as well.";
        }
        if (daily_on() && !time_pattern().match(QString::fromStdString(std::string(DAILY_TIME)).trimmed()).hasMatch()){
            return "The daily start must be a time as HH:MM, like 08:00.";
        }
        if (m_preset.kind == Kind::VIVILLON && !VIVILLON_GIFTS && Vivillon::read_codes(codes_text()).codes.empty()){
            return "Paste friend codes of twelve digits, or let the gifts be opened.";
        }
        if (has_battle_options() && !league_pattern().match(league()).hasMatch()){
            return "The league must be a name like Great League (letters, digits, spaces, up to 40).";
        }
        if (has_battle_options() || m_preset.kind == Kind::VIVILLON){
            if (!app_pattern().match(app()).hasMatch()){
                return "The Pokémon GO app must be empty (the first app, com.nianticlabs.pokemongo) or a name like com.nianticlabs.pokemongo.ares.";
            }
        }
        return std::string();
    }

    //  What the bot is asked to do.
    MobileBotStart settings() const{
        MobileBotStart start;
        auto add = [&](const char* key, bool on){
            start.options.emplace_back(QString::fromLatin1(key), on);
        };
        switch (m_preset.kind){
        case Kind::SERVICE:{
            const bool spin = m_preset.choose ? (bool)SPIN_ON : m_preset.spin;
            const bool catching = m_preset.choose ? (bool)CATCH_ON : m_preset.catching;
            const bool chosen = m_preset.choose;
            const bool daily = daily_on();
            add("spin", spin);
            add("catch", catching);
            add("gifts_open", m_preset.gifts && (bool)GIFTS_OPEN);
            add("gifts_send", m_preset.gifts && (bool)GIFTS_SEND);
            add("daily_cycle", daily);
            add("rocket_fight", m_preset.rocket || (chosen && (bool)ROCKET_ON));
            add("quests", m_preset.quests || (chosen && (bool)QUESTS_ON));
            add("curveball", catching && (bool)CURVEBALL);
            add("buddy", catching && (bool)BUDDY);
            add("spin_only_when_full", catching && spin && (bool)SPIN_ONLY_WHEN_FULL);
            add("close_when_full", (bool)CLOSE_WHEN_FULL);
            add("bag_clean", (bool)BAG_CLEAN);
            add("heat_pause", (bool)HEAT_PAUSE);
            add("live_look", (bool)LIVE_LOOK);
            add("fast_look", (bool)FAST_LOOK);
            add("battle", battles_on());
            add("battle_give_up", !has_battle_options() || (bool)BATTLE_GIVE_UP);
            add("teams_weekly", daily_on() && (bool)TEAMS_WEEKLY);
            if (catching){
                start.throw_target = QString::fromLatin1(throw_slug(THROW_TARGET.get()));
            }
            if (daily){
                start.daily_time = QString::fromStdString(std::string(DAILY_TIME)).trimmed();
                start.daily_max_min = (int)DAILY_MAX_MIN.current_value();
                start.daily_now = (bool)DAILY_NOW;
            }
            break;
        }
        case Kind::BATTLES:
            add("battle", true);
            add("battle_give_up", (bool)BATTLE_GIVE_UP);
            add("heat_pause", (bool)HEAT_PAUSE);
            add("live_look", (bool)LIVE_LOOK);
            break;
        case Kind::TEAMS:
            add("heat_pause", (bool)HEAT_PAUSE);
            add("live_look", (bool)LIVE_LOOK);
            break;
        case Kind::PART:
            add("battle_give_up", (bool)BATTLE_GIVE_UP);
            add("heat_pause", (bool)HEAT_PAUSE);
            add("live_look", (bool)LIVE_LOOK);
            break;
        case Kind::VIVILLON:
            add("gifts_open", (bool)VIVILLON_GIFTS);
            add("gifts_send", (bool)VIVILLON_GIFTS && (bool)GIFTS_SEND);
            add("bag_clean", false);                    //  (what the bag keeps is chosen in Auto play)
            break;
        }
        if (has_battle_options()){
            start.battle_league = league();
            start.battle_app_given = true;
            start.battle_app = app();
            if (m_preset.kind != Kind::TEAMS){
                start.battle_count = (int)BATTLE_COUNT.current_value();
            }
        }
        return start;
    }

    //  For a part of the bot: its key.
    QString part_key() const{
        switch (m_preset.kind){
        case Kind::BATTLES: return "battle_set";
        case Kind::TEAMS:   return QString::fromLatin1(PARTS[(size_t)TEAMS_CHOICE.current_value()].key);
        case Kind::PART:    return QString::fromLatin1(PARTS[(size_t)PART_CHOICE.current_value()].key);
        case Kind::SERVICE:
        case Kind::VIVILLON:
            break;
        }
        return QString();
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        GlobalSettings& global = GlobalSettings::instance();
        QString host = QString::fromStdString(std::string(global.MOBILE_HOST)).trimmed();
        const int port = (int)global.MOBILE_PORT.current_value();
        if (host.isEmpty()){
            //  No phone in the setup yet: the phone is on this computer's USB.
            env.log("No phone in the setup yet: the phone on this computer's USB is used.");
            host = "usb";
        }
        //  GO Battle League is played against real people: the biggest risk of a ban, and not for a stream.
        if (m_preset.kind == Kind::BATTLES || battles_on()){
            env.log(
                "GO Battle League is played against real trainers. Niantic's Terms of Service forbid a bot, and a bot in "
                "battles against other players is the likeliest to be reported and banned: use an account you can afford "
                "to lose. Do not show this on a stream: Twitch does not allow cheating in online games either.",
                COLOR_ORANGE
            );
            if (battles_on()){
                env.log("Every Pokémon GO app of the phone fights its own battles, so this goes for each of its accounts.", COLOR_ORANGE);
            }
        }
        if (m_preset.kind == Kind::BATTLES){
            run_battles(env, scope, host, port);
            return;
        }
        if (claude_can_play(m_preset)){
            run_play(env, scope, host, port);
            return;
        }
        if (m_preset.kind == Kind::PART){
            if (part_key().startsWith("battle_")){
                run_battles(env, scope, host, port, part_key());
            }else if (std::string(PARTS[(size_t)PART_CHOICE.current_value()].group) == TEAMS_GROUP){
                run_teams(env, scope, host, port);          //  (a step of Your Pokémon and teams)
            }else{
                run_chapter(env, scope, host, port);
            }
            return;
        }
        if (m_preset.kind == Kind::TEAMS){
            run_teams(env, scope, host, port);
            return;
        }
        if (m_preset.kind == Kind::VIVILLON){
            run_vivillon(env, scope, host, port);
            return;
        }
        //  (Every program is one of the kinds above.)
        throw UserSetupError(env.logger(), "This Pokémon GO program has nothing to play.");
    }

    //  For the test: the switches that the program asks for.
    std::vector<std::pair<std::string, bool>> switches() const{
        std::vector<std::pair<std::string, bool>> list;
        for (const std::pair<QString, bool>& option : settings().options){
            list.emplace_back(option.first.toStdString(), option.second);
        }
        return list;
    }

private:
    bool has_battle_options() const{
        return m_preset.kind != Kind::VIVILLON && (m_preset.kind != Kind::SERVICE || m_preset.choose);
    }
    QString codes_text() const{
        return QString::fromStdString(std::string(VIVILLON_CODES));
    }
    //  The daily run: Auto play with "Every Pokémon GO app" (the apps one after the other, from the start time; it was the program Daily run).
    bool daily_on() const{
        return m_preset.kind == Kind::SERVICE && m_preset.choose && (bool)SCHEDULE_ON;
    }
    //  The minutes of each Pokémon GO app in a run ('daily_app_min' of the bot: package -> minutes; 0: an equal share of the run time).
    QString app_minutes() const{
        QJsonObject apps;
        apps[QString::fromUtf8("com.nianticlabs.pokemongo")] = (int)DAILY_APP1_MIN.current_value();
        apps[QString::fromUtf8("com.nianticlabs.pokemongo.ares")] = (int)DAILY_APP2_MIN.current_value();
        return QString::fromUtf8(QJsonDocument(apps).toJson(QJsonDocument::Compact));
    }
    //  What the clean-up of the bag keeps of the potions, revives, balls and berries ('bag_keep' of the bot: name -> number; 9999 keeps all).
    QString bag_keep() const{
        QJsonObject keep;
        keep[QString::fromUtf8("Potion")] = (int)KEEP_POTION.current_value();
        keep[QString::fromUtf8("Super Potion")] = (int)KEEP_SUPER_POTION.current_value();
        keep[QString::fromUtf8("Hyper Potion")] = (int)KEEP_HYPER_POTION.current_value();
        keep[QString::fromUtf8("Max Potion")] = (int)KEEP_MAX_POTION.current_value();
        keep[QString::fromUtf8("Revive")] = (int)KEEP_REVIVE.current_value();
        keep[QString::fromUtf8("Max Revive")] = (int)KEEP_MAX_REVIVE.current_value();
        keep[QString::fromUtf8("Poké Ball")] = (int)KEEP_POKE.current_value();
        keep[QString::fromUtf8("Great Ball")] = (int)KEEP_GREAT.current_value();
        keep[QString::fromUtf8("Ultra Ball")] = (int)KEEP_ULTRA.current_value();
        keep[QString::fromUtf8("Razz Berry")] = (int)KEEP_RAZZ.current_value();
        keep[QString::fromUtf8("Nanab Berry")] = (int)KEEP_NANAB.current_value();
        keep[QString::fromUtf8("Pinap Berry")] = (int)KEEP_PINAP.current_value();
        keep[QString::fromUtf8("Golden Razz Berry")] = (int)KEEP_GOLDEN_RAZZ.current_value();
        keep[QString::fromUtf8("Silver Pinap Berry")] = (int)KEEP_SILVER_PINAP.current_value();
        QJsonObject second;
        second[QString::fromUtf8("Potion")] = (int)KEEP2_POTION.current_value();
        second[QString::fromUtf8("Super Potion")] = (int)KEEP2_SUPER_POTION.current_value();
        second[QString::fromUtf8("Hyper Potion")] = (int)KEEP2_HYPER_POTION.current_value();
        second[QString::fromUtf8("Max Potion")] = (int)KEEP2_MAX_POTION.current_value();
        second[QString::fromUtf8("Revive")] = (int)KEEP2_REVIVE.current_value();
        second[QString::fromUtf8("Max Revive")] = (int)KEEP2_MAX_REVIVE.current_value();
        second[QString::fromUtf8("Poké Ball")] = (int)KEEP2_POKE.current_value();
        second[QString::fromUtf8("Great Ball")] = (int)KEEP2_GREAT.current_value();
        second[QString::fromUtf8("Ultra Ball")] = (int)KEEP2_ULTRA.current_value();
        second[QString::fromUtf8("Razz Berry")] = (int)KEEP2_RAZZ.current_value();
        second[QString::fromUtf8("Nanab Berry")] = (int)KEEP2_NANAB.current_value();
        second[QString::fromUtf8("Pinap Berry")] = (int)KEEP2_PINAP.current_value();
        second[QString::fromUtf8("Golden Razz Berry")] = (int)KEEP2_GOLDEN_RAZZ.current_value();
        second[QString::fromUtf8("Silver Pinap Berry")] = (int)KEEP2_SILVER_PINAP.current_value();
        QJsonObject apps;                               //  (bag_rules.for_app: one set per app; any other app uses the first)
        apps[QString::fromUtf8("com.nianticlabs.pokemongo")] = keep;
        apps[QString::fromUtf8("com.nianticlabs.pokemongo.ares")] = second;
        keep[QString::fromUtf8("apps")] = apps;
        return QString::fromUtf8(QJsonDocument(keep).toJson(QJsonDocument::Compact));
    }
    //  GO Battle League battles at the start of the run of each day.
    bool battles_on() const{
        return m_preset.choose && daily_on() && (bool)BATTLE_AUTO;
    }
    QString league() const{
        return QString::fromStdString(std::string(BATTLE_LEAGUE)).trimmed();
    }
    QString app() const{
        return QString::fromStdString(std::string(BATTLE_APP)).trimmed();
    }

    //  MajorLOL: a run that is stopped with Stop also closes Pokémon GO on the phone (the app that was played; the call to the
    //  agent does not ask whether the program stops).  Only after Stop: a run that ends by itself leaves the game as it is.
    static void close_after_stop(ProgramEnvironment& env, CancellableScope& scope, PokemonGo::Phone::AgentHost& phone){
        if (!scope.cancelled()){
            return;
        }
        try{
            phone.stop_game();
            env.log("Pokémon GO is closed on the phone (" + phone.package().toStdString() + "), because the program was stopped.");
        }catch (const std::exception& e){
            env.log(std::string("Pokémon GO could not be closed on the phone: ") + e.what(), COLOR_ORANGE);
            return;
        }
        //  MajorLOL (6 Dec 2026): its card in the recent apps goes too.  The game that was just closed is the newest card, in the middle of
        //  the overview: swiped up it is gone (the other apps stay).  The host's own sleep stops at once after Stop: a plain wait here.
        try{
            QString error;
            if (!phone.agent().key("APP_SWITCH", &error)){
                throw std::runtime_error(error.toStdString());
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1500));
            phone.swipe(PokemonGo::Layout::REF_W / 2, (int)(0.45 * PokemonGo::Layout::REF_H), PokemonGo::Layout::REF_W / 2, (int)(0.05 * PokemonGo::Layout::REF_H), 250);
            std::this_thread::sleep_for(std::chrono::milliseconds(800));
            if (!phone.agent().key("HOME", &error)){
                throw std::runtime_error(error.toStdString());
            }
            env.log("Pokémon GO is also taken out of the recent apps.");
        }catch (const std::exception& e){
            env.log(std::string("Pokémon GO could not be taken out of the recent apps: ") + e.what(), COLOR_ORANGE);
        }
    }

    //  What AIPlaysAll needs to play itself: an agent that is new enough, a phone that answers and Tesseract on this computer.
    //  Returns the tesseract program.
    QString prepare_phone(ProgramEnvironment& env, const QString& address, int port, const QString& token, bool battles, bool catching = false, bool daily = false){
        const MobileAgent agent(address, port, token);
        const std::string where = address.toStdString() + ":" + std::to_string(port);
        QString error;

        //  The phone on this computer's USB has the agent of this program itself: an "agent too old" is a matter of AIPlaysAll.
        const std::string update = "this is the agent of AIPlaysAll itself for a phone on USB: update AIPlaysAll (About, Update) and start again.";
        const std::string agent_name = PhoneUsb::is_usb(address) ? "The agent for the phone on this computer's USB" : "The agent at " + where;

        //  The agent must be one that knows the kinds of a tap and the app (0.2.0 and later).
        MobileInfo info;
        if (!agent.info(info, &error)){
            //  The phone did not let this computer in: that is for the person, and adb's own words are for the log.
            const QString ask = PhoneUsb::is_usb(address) ? phone_permission_text(error, phone_plugged_in()) : QString();
            if (!ask.isEmpty()){
                env.log("The phone on this computer's USB (" + where + "): " + error.toStdString());
                throw UserSetupError(env.logger(), ask.toStdString());
            }
            throw UserSetupError(
                env.logger(),
                (PhoneUsb::is_usb(address) ? "Cannot reach the phone on this computer's USB (" + where + "): " : "Cannot reach the agent at " + where + ": ") +
                error.toStdString()
            );
        }
        for (const char* feature : {"tap_kind", "app"}){
            if (!info.features.contains(QString::fromLatin1(feature))){
                throw UserSetupError(
                    env.logger(),
                    agent_name + " is too old (" + (info.version.isEmpty() ? std::string("0.1.0") : info.version.toStdString()) +
                    ") for AIPlaysAll to play: " + update
                );
            }
        }
        if (catching && !info.features.contains("touch")){
            throw UserSetupError(
                env.logger(),
                agent_name + " is too old (" + info.version.toStdString() + ") for AIPlaysAll to throw a ball (0.2.2 and later): " + update
            );
        }
        if (daily && !info.features.contains("app_list")){
            throw UserSetupError(
                env.logger(),
                agent_name + " is too old (" + info.version.toStdString() + ") for AIPlaysAll to play the daily run (0.2.3 and later: it lists the "
                "Pokémon GO apps of the phone): " + update
            );
        }
        if (info.width <= 0 || info.height <= 0){
            throw UserSetupError(
                env.logger(),
                "The phone on this computer's USB does not answer (is it on, unlocked, and did you allow USB debugging on it?)."
            );
        }
        env.log(
            "The phone: " + info.model.toStdString() + ", Android " + info.android.toStdString() + ", " +
            std::to_string(info.width) + " x " + std::to_string(info.height) + " (agent " + info.version.toStdString() + " at " + where + ")."
        );

        //  The text reader.
        const QString tesseract = PokemonGo::Text::Reader::find_program();
        if (tesseract.isEmpty()){
            throw UserSetupError(
                env.logger(),
                std::string(battles
                    ? "Tesseract is not installed on this computer: AIPlaysAll reads the screens of the battles with it. Install it "
                      "(on Windows the installer of UB Mannheim, into C:\\Program Files\\Tesseract-OCR) and start the program again."
                    : "Tesseract is not installed on this computer: AIPlaysAll reads the text on the screens of the game with it. Install it "
                      "(on Windows the installer of UB Mannheim, into C:\\Program Files\\Tesseract-OCR) and start the program again.")
            );
        }
        env.log("The text reader: " + tesseract.toStdString());

        return tesseract;
    }

    //  The models that AIPlaysAll runs are downloaded from GitHub when this computer does not have them (the release
    //  go-models-1, made by the workflow aiplaysall-go-models.yml).  Nothing to copy by hand.  A failure is said; the
    //  caller decides whether the program can go on without them.
    static void fetch_models(ProgramEnvironment& env, CancellableScope& scope, const QString& folder){
        //  A Stop while the phone was looked at ends the start here (it went on for 11 s in v0.2.0.86).
        scope.throw_if_cancelled();
        if (!qEnvironmentVariable("AIPLAYSALL_MODELS").isEmpty()){
            return;
        }
        const QString models = folder + "/models";
        bool all = true;
        for (const QString& name : mobile_model_files()){
            all = all && QFileInfo(models + "/" + name).size() > 0;
        }
        if (all){
            return;
        }
        env.log("Downloading the models of the bot from GitHub (about 50 MB, once)...");
        QString message;
        const bool ok = download_mobile_models(models, message, [&]{ return scope.cancelled(); });
        scope.throw_if_cancelled();
        if (ok){
            env.log(message.toStdString());
        }else{
            env.log(message.toStdString(), COLOR_RED);
        }
    }

    //  The options of the phone for AIPlaysAll: the folder of the bot and the models in it.
    PokemonGo::Phone::Options phone_options(ProgramEnvironment& env, const QString& tesseract, const QString& folder){
        PokemonGo::Phone::Options options;
        options.video = (bool)LIVE_LOOK;
        options.give_up = (bool)BATTLE_GIVE_UP;
        options.league = league();
        options.folder = folder;
        options.tesseract = tesseract;
        if (!app().isEmpty()){
            options.package = app();
        }
        options.test_logs = QString::fromStdString(RUNTIME_BASE_PATH()) + "Debug";
        options.models = qEnvironmentVariable("AIPLAYSALL_MODELS");
        if (options.models.isEmpty() && QDir(folder + "/models").exists()){
            options.models = folder + "/models";
        }
        //  New screens of the game, without a new build: fetched now and while the run goes on.
        options.repairs = std::make_shared<PokemonGo::Repair::Kit>(folder, [&env](const QString& line, bool warning){
            env.log(line.toStdString(), warning ? COLOR_ORANGE : Color());
        });
        options.repairs->start();
        return options;
    }

    //  Spin PokéStops, catch Pokémon and do the gifts with AIPlaysAll itself (the steps of gamebot.py ported to C++, over the agent).  Experimental.
    void run_play(ProgramEnvironment& env, CancellableScope& scope, const QString& address, int port){
        const QString token = mobile_token();
        const MobileBotStart start = settings();
        bool catching = false;
        for (const std::pair<QString, bool>& option : start.options){
            catching = catching || (option.first == "catch" && option.second);
        }
        const QString tesseract = prepare_phone(env, address, port, token, false, catching, daily_on());
        const QString folder = QString::fromStdString(USER_FILE_PATH()) + "PokemonGo";
        QDir().mkpath(folder);
        fetch_models(env, scope, folder);
        const PokemonGo::Phone::Options options = phone_options(env, tesseract, folder);
        if (options.models.isEmpty()){
            throw UserSetupError(
                env.logger(),
                "AIPlaysAll needs the models of the bot to see the map and the PokéStops (" + folder.toStdString() + "/models, the ONNX "
                "files). AIPlaysAll downloads them from GitHub the first time (about 50 MB): see the line about the models above."
            );
        }
        PokemonGo::Phone::AgentHost phone(
            address, port, token, options,
            [&](const QString& line){ env.log(line.toStdString()); },
            [&]{ return scope.cancelled(); }
        );
        if (!phone.has_models()){
            throw UserSetupError(env.logger(), "The models of " + options.models.toStdString() + " cannot be used: see the log above.");
        }
        scope.throw_if_cancelled();
        PokemonGo::Bot::Switches switches;
        for (const std::pair<QString, bool>& option : start.options){
            switches[option.first] = option.second;
        }
        PokemonGo::Bot::Texts texts;
        if (!start.throw_target.isEmpty()){
            texts["throw_target"] = start.throw_target;
        }
        if (m_preset.choose){
            texts["bag_keep"] = bag_keep();             //  what a clean-up of the bag keeps of the balls and berries (bag_rules.py)
        }
        if (daily_on()){
            //  The daily run: when it starts, how long it may take, whether it begins at once, and what the battles are.
            texts["daily_time"] = start.daily_time;
            texts["daily_max_min"] = QString::number(start.daily_max_min);
            texts["daily_app_min"] = app_minutes();     //  the time of each app (0: an equal share of the run time; gamebot.app_minutes)
            texts["daily_force"] = start.daily_now ? "button" : "start";
            if (start.battle_app_given){
                texts["battle_app"] = start.battle_app;
            }
            if (!start.battle_league.isEmpty()){
                texts["battle_league"] = start.battle_league;
            }
            if (start.battle_count > 0){
                texts["battle_count"] = QString::number(start.battle_count);
            }
        }
        //  The events of the game and the party against Team GO Rocket (only here: the Python bot did not know them).  Not of start.options.
        switches["events"] = daily_on() && (bool)EVENTS_ON;
        switches["rocket_counters"] = !m_preset.choose || (bool)ROCKET_COUNTERS;
        switches["rocket_revive"] = m_preset.choose && (bool)ROCKET_REVIVE;     //  (not in a test of one part: it takes something out of the bag)
        PokemonGo::Events::Calendar calendar(
            [&](const QString& url){
                try{
                    DownloadLogger logger(env.logger());
                    return QByteArray::fromStdString(FileDownloader::download_file(logger, url.toStdString(), std::chrono::seconds(20)));
                }catch (const OperationFailedException& e){
                    throw std::runtime_error(e.message());     //  (Calendar knows std::exception)
                }
            },
            folder,
            [&](const QString& line){
                //  "cannot be read": the file of the last time is used, a warning (the line names the network's error).
                env.log(line.toStdString(), line.contains("cannot be read") ? COLOR_ORANGE : Color());
            }
        );
        PokemonGo::Teams::PvPoke pvpoke = make_pvpoke(env, folder);
        PokemonGo::Lineups::Book lineups = make_lineups(env, folder);
        PokemonGo::Bot::PhoneBot bot(phone, switches, texts, folder);
        bot.set_on_count(stats_counter(env));
        bot.set_events(&calendar);
        bot.set_pvpoke(&pvpoke);
        bot.set_lineups(&lineups);
        if (m_preset.gifts && (bool)GIFTS_OPEN && VIVILLON_PIN.current_value() > 0){
            Vivillon::Wish wish;
            wish.pattern = VIVILLON_PIN.current_value() - 1;
            bot.set_vivillon(wish);
        }
        //  A full Pokémon storage: nothing is caught until the person makes room, so it is told at once (and before that, when it is almost full).
        bot.set_storage_report([&env](const QString& package, const PokemonGo::Storage::News& news){
            const std::string game = "Pokémon GO" + std::string(package.endsWith(".ares") ? " (second app)" : "");
            std::vector<std::pair<std::string, std::string>> fields{{"Game:", game}};
            if (news.places.has_value()){
                fields.emplace_back("Places used:", std::to_string(news.places->used) + " of " + std::to_string(news.places->max));
            }
            fields.emplace_back("What to do:", news.what().toStdString());
            //  (As code: Discord takes the * of 4* and 3* for its own.)
            fields.emplace_back("Search for spare ones (look before you transfer):", "`" + std::string(PokemonGo::Teams::STORAGE_SEARCH) + "`");
            env.log(game + ": " + news.title().toStdString() + ". " + news.what().toStdString(), COLOR_ORANGE);
            if (!news.again){                           //  (once a day for each app, not at each run)
                Discord::needs_person(news.title().toStdString(), fields, news.full);
            }
        });
        //  Something that only the person can take away (a lock screen with a PIN): the run waits for them.
        bot.set_person_report([&env](const QString& title, const QString& what){
            env.log(title.toStdString() + ". " + what.toStdString(), COLOR_RED);
            Discord::needs_person(title.toStdString(), {{"What to do:", what.toStdString()}}, true);
        });
        //  The shinies, the 100% Pokémon ... of the last day go to Discord (tag Showcase), with the picture of the storage: looked at when a game is
        //  closed after a catch.  Only when a channel takes them (the look costs half a minute).
        using Find = PokemonGo::Bot::PhoneBot::Find;
        std::vector<Find> finds;
        for (const std::pair<const BooleanCheckBoxOption*, Find>& one : std::initializer_list<std::pair<const BooleanCheckBoxOption*, Find>>{
            {&FIND_SHINY, Find::SHINY}, {&FIND_PERFECT, Find::PERFECT}, {&FIND_XXL, Find::XXL}, {&FIND_XXS, Find::XXS}
        }){
            if ((bool)*one.first){
                finds.emplace_back(one.second);
            }
        }
        if (!finds.empty() && Discord::webhooks_for({"Showcase"}) > 0){
            env.log("Special Pokémon: after each app with a catch, the storage is searched for \"" + PokemonGo::Bot::PhoneBot::find_search(finds).toStdString()
                + "\"; new ones go to Discord (tag Showcase).");
            bot.set_find_report(finds, [&env](
                Find find, const QString& package, const std::vector<std::pair<QString, int>>& fresh, int found, const QString& picture
            ){
                QStringList names;
                for (const std::pair<QString, int>& f : fresh){
                    names << (f.first.isEmpty() ? QString("(name not read)") : f.first.left(1) + f.first.mid(1).toLower()) + " (CP " + QString::number(f.second) + ")";
                }
                const bool shiny = find == Find::SHINY;
                const std::string kind = find == Find::PERFECT ? "100% Pokémon" : find == Find::XXL ? "XXL Pokémon" : find == Find::XXS ? "XXS Pokémon" : "shiny";
                Discord::send_message(
                    fresh.size() == 1 ? "New " + kind + "!" : std::to_string(fresh.size()) + " new " + (shiny ? "shinies" : kind) + "!",
                    shiny ? 0xffd700 : 0xe5533d,
                    {
                        {"Species:", names.join(", ").toStdString()},
                        {"Game:", "Pokémon GO" + std::string(package.endsWith(".ares") ? " (second app)" : "")},
                        {(shiny ? "Shinies" : kind) + " in the last day:", std::to_string(found)},
                    },
                    {"Showcase"}, picture.toStdString(), true
                );
                env.log("Sent to Discord (" + kind + "): " + names.join(", ").toStdString() + ".", COLOR_BLUE);
            });
        }
        if (switches["heat_pause"] && !phone.reads_heat()){
            env.log(
                "The agent cannot tell the temperature of the phone: AIPlaysAll plays without a pause when the phone gets hot.",
                COLOR_RED
            );
        }
        std::string does;
        const auto add_part = [&](const char* part){
            does += (does.empty() ? "" : ", ") + std::string(part);
        };
        if (switches["daily_cycle"]){
            const auto per_app = [](uint32_t minutes){
                return minutes == 0 ? std::string("an equal share") : std::to_string(minutes) + " min";
            };
            add_part(("plays the daily run (from " + std::string(DAILY_TIME) + ", at most " + std::to_string(DAILY_MAX_MIN.current_value()) +
                " min, the apps of the phone one after the other: the first app " + per_app(DAILY_APP1_MIN.current_value()) +
                ", the second app " + per_app(DAILY_APP2_MIN.current_value()) + ")").c_str());
        }
        if (switches["events"]){
            add_part("also plays during Community Day and Spotlight Hour (the calendar of LeekDuck)");
        }
        if (switches["battle"]){
            add_part("fights GO Battle League battles first, in each app");
        }
        if (switches["spin"]){
            add_part("spins the PokéStops");
        }
        if (switches["catch"]){
            add_part("catches the Pokémon");
        }
        if (switches["gifts_open"]){
            add_part("opens the gifts");
        }
        if (switches["gifts_send"]){
            add_part("sends gifts");
        }
        if (switches["rocket_fight"]){
            add_part(switches["rocket_counters"] ? "battles Team GO Rocket (with the best party against each of them)" : "battles Team GO Rocket");
        }
        if (switches["quests"]){
            add_part("claims the GO Pass rewards");
        }
        if (switches["bag_clean"]){
            add_part("cleans a full bag");
        }
        if (switches["daily_cycle"] && switches["teams_weekly"]){
            add_part("keeps the teams of each app up to date once a week");
        }
        env.log("AIPlaysAll itself " + does + " (experimental).");
        try{
            PokemonGo::Bot::run(bot);
        }catch (const PokemonGo::Flow::Interrupted&){
            env.log("Stopped " + bot.counts().toStdString() + ".");
            close_after_stop(env, scope, phone);
            scope.throw_if_cancelled();
            //  The bot stopped itself (e.g. the storage and the bag are full and the game was closed): the log says why.
            //  That is the end of the run, not an error.
            return;
        }catch (const PokemonGo::Bot::PhoneGone& e){
            if (phone_refuses_touches(QString::fromUtf8(e.what()))){
                throw UserSetupError(
                    env.logger(),
                    std::string("The run stopped: ") + e.what() + ". In the Developer options of the phone, turn on 'USB debugging (Security settings)' "
                    "(Xiaomi, Redmi, POCO) or 'Disable permission monitoring' (OPPO, realme, OnePlus; on newer phones 'Disable system optimization'), "
                    "then start the phone again. "
                    "Stopped " + bot.counts().toStdString() + "."
                );
            }
            //  (the game is not closed: the phone that would close it is what is gone)
            throw UserSetupError(
                env.logger(),
                std::string("The run stopped: ") + e.what() + ". Is the phone plugged into this computer's USB, on, and with USB debugging allowed? "
                "Stopped " + bot.counts().toStdString() + "."
            );
        }catch (OperationCancelledException&){
            close_after_stop(env, scope, phone);
            throw;
        }
    }

    //  One part of the bot on its own, run by AIPlaysAll itself (Chapter::run of AIPlaysAll_PokemonGoChapter, the C++ port of run_chapter() of gamebot.py).
    //  Experimental.  The battle parts go to run_battles(), the leagues, the Pokémon and the teams to run_teams().
    void run_chapter(ProgramEnvironment& env, CancellableScope& scope, const QString& address, int port){
        const QString key = part_key();
        if (PokemonGo::Chapter::find(key) == nullptr){
            throw UserSetupError(
                env.logger(),
                "AIPlaysAll cannot run the part \"" + key.toStdString() + "\" itself yet (it can run: " + PokemonGo::Chapter::keys().toStdString() +
                ", the battle parts, and the parts of Your Pokémon and teams)."
            );
        }
        const QString token = mobile_token();
        //  The parts that throw a ball need the touch of the agent (0.2.2).
        const bool throwing = key == "play" || key == "catch" || key == "throw" || key == "rocket";
        const QString tesseract = prepare_phone(env, address, port, token, false, throwing, false);
        const QString folder = QString::fromStdString(USER_FILE_PATH()) + "PokemonGo";
        QDir().mkpath(folder);
        fetch_models(env, scope, folder);
        const PokemonGo::Phone::Options options = phone_options(env, tesseract, folder);
        if (options.models.isEmpty()){
            throw UserSetupError(
                env.logger(),
                "AIPlaysAll needs the models of the bot to see the screens of the game (" + folder.toStdString() + "/models, the ONNX "
                "files). AIPlaysAll downloads them from GitHub the first time (about 50 MB): see the line about the models above."
            );
        }
        PokemonGo::Phone::AgentHost phone(
            address, port, token, options,
            [&](const QString& line){ env.log(line.toStdString()); },
            [&]{ return scope.cancelled(); }
        );
        if (!phone.has_models()){
            throw UserSetupError(env.logger(), "The models of " + options.models.toStdString() + " cannot be used: see the log above.");
        }
        scope.throw_if_cancelled();
        PokemonGo::Bot::Switches switches;
        for (const std::pair<QString, bool>& option : settings().options){
            switches[option.first] = option.second;
        }
        PokemonGo::Lineups::Book lineups = make_lineups(env, folder);
        PokemonGo::Bot::PhoneBot bot(phone, switches, PokemonGo::Bot::Texts(), folder);
        bot.set_on_count(stats_counter(env));
        bot.set_lineups(&lineups);
        env.log("The part \"" + key.toStdString() + "\" of the Pokémon GO bot, run by AIPlaysAll itself (experimental): " + m_preset.name + ".");
        PokemonGo::Chapter::Result result;
        try{
            result = PokemonGo::Chapter::run(bot, key);
        }catch (...){
            close_after_stop(env, scope, phone);
            throw;
        }
        close_after_stop(env, scope, phone);
        scope.throw_if_cancelled();
        if (!result.ok){
            throw UserSetupError(env.logger(), "The part of the bot failed: " + result.how.toStdString());
        }
        env.log("The part is done: " + result.how.toStdString());
    }

    //  Friends for a pattern of Vivillon (AIPlaysAll_PokemonGoVivillon): the friend requests, then the gifts with their postcards.  Experimental.
    void run_vivillon(ProgramEnvironment& env, CancellableScope& scope, const QString& address, int port){
        Vivillon::Wish wish;
        wish.pattern = VIVILLON_PATTERN.current_value() - 1;
        wish.keep = (bool)VIVILLON_KEEP;
        wish.only = (bool)VIVILLON_ONLY;
        const std::string pattern = Vivillon::patterns()[wish.pattern].name;
        const Vivillon::Codes read = Vivillon::read_codes(codes_text());
        const std::vector<Vivillon::Code> codes = Vivillon::chosen(read.codes, wish.pattern, (bool)VIVILLON_UNKNOWN);
        if (!read.codes.empty() || read.odd > 0){
            int part = 0;
            for (const Vivillon::Code& code : read.codes){
                part += Vivillon::fit(code, wish.pattern) == Vivillon::Fit::PART ? 1 : 0;
            }
            env.log(
                "Friend codes: " + std::to_string(read.codes.size()) + " read, " + std::to_string(codes.size()) + " of them can give " + pattern +
                " or have no country next to them." +
                (part > 0 ? " " + std::to_string(part) + " are from a country where only a part gives " + pattern +
                    ": they are left out, unless that part or the name of the pattern stands next to the code." : std::string()) +
                (read.odd > 0 ? " " + std::to_string(read.odd) + " long numbers are no friend code." : std::string())
            );
        }

        const QString token = mobile_token();
        const QString tesseract = prepare_phone(env, address, port, token, false, false, false);
        const QString folder = QString::fromStdString(USER_FILE_PATH()) + "PokemonGo";
        QDir().mkpath(folder);
        fetch_models(env, scope, folder);
        const PokemonGo::Phone::Options options = phone_options(env, tesseract, folder);
        if (options.models.isEmpty()){
            throw UserSetupError(
                env.logger(),
                "AIPlaysAll needs the models of the bot to see the screens of the game (" + folder.toStdString() + "/models, the ONNX "
                "files). AIPlaysAll downloads them from GitHub the first time (about 50 MB): see the line about the models above."
            );
        }
        PokemonGo::Phone::AgentHost phone(
            address, port, token, options,
            [&](const QString& line){ env.log(line.toStdString()); },
            [&]{ return scope.cancelled(); }
        );
        if (!phone.has_models()){
            throw UserSetupError(env.logger(), "The models of " + options.models.toStdString() + " cannot be used: see the log above.");
        }
        scope.throw_if_cancelled();
        PokemonGo::Bot::Switches switches;
        for (const std::pair<QString, bool>& option : settings().options){
            switches[option.first] = option.second;
        }
        PokemonGo::Bot::PhoneBot bot(phone, switches, PokemonGo::Bot::Texts(), folder);
        bot.set_on_count(stats_counter(env));
        bot.set_vivillon(wish);

        //  (The display size that this run changed is put back when it ends, however it ends.)
        const auto end = [&]{
            try{
                bot.layout_end();
            }catch (const std::exception& e){
                env.log(std::string("The display size of the phone was not put back: ") + e.what(), COLOR_ORANGE);
            }
            close_after_stop(env, scope, phone);
            scope.throw_if_cancelled();
        };
        Vivillon::Asked asked;
        bool gifts = true;
        try{
            bot.layout_start();
            if (!codes.empty()){
                asked = Vivillon::ask_friends(bot, codes, (int)VIVILLON_MOST.current_value());
                env.log(
                    "Friend requests: " + std::to_string(asked.sent) + " sent, " + std::to_string(asked.already) + " asked before or friends already, " +
                    std::to_string(asked.refused) + " codes that the game does not take."
                );
            }
            if ((bool)VIVILLON_GIFTS){
                gifts = bot.gifts_round();
            }
            for (const QString& line : Vivillon::summary(Vivillon::load_memory(bot), wish.pattern)){
                env.log(line.toStdString(), COLOR_BLUE);
            }
        }catch (const std::exception& e){
            end();
            throw UserSetupError(env.logger(), std::string("Vivillon friends stopped: ") + e.what());
        }catch (...){
            end();
            throw;
        }
        end();
        if (!asked.stopped.isEmpty()){
            throw UserSetupError(env.logger(), "The friend requests stopped: " + asked.stopped.toStdString() + ".");
        }
        if (!gifts){
            throw UserSetupError(env.logger(), "The gifts of the friends did not go through: see the log above.");
        }
    }

    //  PvPoke's species, formats and rankings (github.com/pvpoke/pvpoke), downloaded at most once a day into the folder of the bot.
    PokemonGo::Teams::PvPoke make_pvpoke(ProgramEnvironment& env, const QString& folder){
        return PokemonGo::Teams::PvPoke(
            [&env](const QString& url){
                try{
                    DownloadLogger logger(env.logger());
                    return QByteArray::fromStdString(FileDownloader::download_file(logger, url.toStdString(), std::chrono::seconds(60)));
                }catch (const OperationFailedException& e){
                    throw std::runtime_error(e.message());
                }
            },
            folder + "/pvpoke",
            [&env](const QString& line){
                env.log(line.toStdString(), line.contains("could not be downloaded") ? COLOR_ORANGE : Color());
            }
        );
    }

    //  The line-ups of Team GO Rocket (LeekDuck through ScrapedDuck), downloaded at most once a day into the folder of the bot.
    PokemonGo::Lineups::Book make_lineups(ProgramEnvironment& env, const QString& folder){
        return PokemonGo::Lineups::Book(
            [&env](const QString& url){
                try{
                    DownloadLogger logger(env.logger());
                    return QByteArray::fromStdString(FileDownloader::download_file(logger, url.toStdString(), std::chrono::seconds(20)));
                }catch (const OperationFailedException& e){
                    throw std::runtime_error(e.message());
                }
            },
            folder,
            [&env](const QString& line){
                env.log(line.toStdString(), line.contains("cannot be read") ? COLOR_ORANGE : Color());
            }
        );
    }

    //  Your Pokémon and teams, run by AIPlaysAll itself (AIPlaysAll_PokemonGoTeams, the C++ port of the steps of gamebot.py): the leagues, the
    //  tags, the scan of the storage, the teams (AIPlaysAll_PokemonGoCollection), their moves and tags, and the weekly round.  The collection
    //  and the teams of each app are files in the folder of the bot; the team of the battles becomes its battle_team.json.  Experimental.
    void run_teams(ProgramEnvironment& env, CancellableScope& scope, const QString& address, int port){
        const QString key = part_key();
        const QString token = mobile_token();
        const QString tesseract = prepare_phone(env, address, port, token, false, false, false);
        const QString folder = QString::fromStdString(USER_FILE_PATH()) + "PokemonGo";
        QDir().mkpath(folder);
        fetch_models(env, scope, folder);
        const PokemonGo::Phone::Options options = phone_options(env, tesseract, folder);
        if (options.models.isEmpty()){
            throw UserSetupError(
                env.logger(),
                "AIPlaysAll needs the models of the bot to see the screens of the game (" + folder.toStdString() + "/models, the ONNX "
                "files). AIPlaysAll downloads them from GitHub the first time (about 50 MB): see the line about the models above."
            );
        }
        PokemonGo::Phone::AgentHost phone(
            address, port, token, options,
            [&](const QString& line){ env.log(line.toStdString()); },
            [&]{ return scope.cancelled(); }
        );
        if (!phone.has_models()){
            throw UserSetupError(env.logger(), "The models of " + options.models.toStdString() + " cannot be used: see the log above.");
        }
        if (!app().isEmpty()){
            phone.set_package(app());
        }
        scope.throw_if_cancelled();
        PokemonGo::Teams::PvPoke pvpoke = make_pvpoke(env, folder);
        if (pvpoke.table().empty()){
            throw UserSetupError(env.logger(), "PvPoke's list of Pokémon cannot be downloaded (raw.githubusercontent.com) and there is no copy of an earlier day: the teams need it.");
        }
        PokemonGo::Bot::Switches switches;
        for (const std::pair<QString, bool>& option : settings().options){
            switches[option.first] = option.second;
        }
        PokemonGo::Bot::Texts texts;
        texts["battle_app"] = app();
        texts["battle_league"] = league();
        PokemonGo::Bot::PhoneBot bot(phone, switches, texts, folder);
        bot.set_pvpoke(&pvpoke);
        const PokemonGo::Teams::Stop stop = [&]{ return scope.cancelled(); };
        env.log("Your Pokémon and teams, run by AIPlaysAll itself (experimental): \"" + key.toStdString() + "\" for " +
                bot.package().toStdString() + ". The files are in " + folder.toStdString() + ".");
        QString how;
        bool ok = true;
        try{
            if (key == "leagues"){
                const std::vector<PokemonGo::Collection::League> got = PokemonGo::Teams::read_leagues(bot);
                QStringList said;
                for (const PokemonGo::Collection::League& lg : got){
                    said << QString("%1 (max CP %2, PvPoke %3)").arg(lg.title).arg(lg.cap).arg(lg.cup);
                }
                ok = !got.empty();
                how = said.isEmpty() ? QString("the leagues were not read") : said.join("; ");
            }else if (key == "tags"){
                const std::vector<PokemonGo::Collection::League> got = PokemonGo::Teams::read_leagues(bot);
                const QStringList made = got.empty() ? QStringList() : PokemonGo::Teams::make_league_tags(bot, got);
                ok = !got.empty() && (size_t)made.size() == got.size();
                how = made.isEmpty() ? QString("no tags made") : "tags: " + made.join(", ");
            }else if (key == "scan_test" || key == "scan" || key == "scan_new"){
                const int n = PokemonGo::Teams::scan_collection(
                    bot, key == "scan_test" ? std::optional<int>(5) : std::nullopt, key == "scan_new" ? QString("age0-7") : QString(), stop
                );
                ok = n > 0;
                how = QString("%1 Pokémon scanned (%2)").arg(n).arg(bot.package());
            }else if (key == "scan_flags"){
                QStringList said;
                for (const char* flag : {"shadow", "lucky", "purified"}){
                    said << QString("%1 %2").arg(flag).arg(PokemonGo::Teams::scan_collection(bot, std::nullopt, QString(), stop, QString::fromLatin1(flag)));
                }
                how = said.join(", ");
            }else if (key == "check_team"){
                const int n = PokemonGo::Teams::check_team(bot, stop);
                ok = n > 0;
                how = QString("moves and candy read of %1 Pokémon; the teams were made again").arg(n);
            }else if (key == "tag_teams"){
                const int n = PokemonGo::Teams::tag_team_members(bot, bot.load_teams());
                ok = n > 0;
                how = QString("%1 Pokémon tagged").arg(n);
            }else if (key == "parties"){
                bot.renew_teams();
                const int n = PokemonGo::Teams::make_battle_parties(bot, bot.load_teams(), {}, stop);
                ok = n > 0;
                how = QString("%1 battle parties named %2 hold their team").arg(n).arg(PokemonGo::Nav::PARTY_NAME);
            }else if (key == "refresh"){
                ok = PokemonGo::Teams::teams_refresh(bot, stop);
                how = ok ? QString("the weekly round is done") : QString("the leagues were not read");
            }else if (key == "teams"){
                QJsonObject c = bot.load_collection();
                if (c.value("leagues").toArray().isEmpty()){
                    PokemonGo::Teams::read_leagues(bot);
                    c = bot.load_collection();
                }
                const bool back = !PokemonGo::Teams::away_again(c, bot.now_text()).isEmpty();
                bot.make_teams(c);
                if (back){
                    bot.save_collection(c);             //  (after the teams: when these cannot be made it is tried again)
                }
                const QJsonObject t = bot.load_teams();
                bot.write_battle_team(t);
                const QJsonObject all = t.value("teams").toObject();
                for (const QString& title : PokemonGo::Teams::team_titles(t)){
                    QStringList members;
                    for (const QJsonValue& v : all.value(title).toObject().value("team").toArray()){
                        const QJsonObject e = v.toObject();
                        const QJsonObject m = e.value("mon").toObject();
                        const QJsonObject ev = e.value("eval").toObject();
                        members << QString("%1 %2 CP %3 -> %4 CP %5").arg(e.value("role").toString(), m.value("name").toString())
                            .arg(m.value("cp").toInt()).arg(ev.value("form_name").toString()).arg(ev.value("cp").toInt());
                    }
                    QStringList reserves;
                    for (const QJsonValue& v : all.value(title).toObject().value("reserves").toArray()){
                        reserves << v.toObject().value("mon").toObject().value("name").toString();
                    }
                    env.log(("teams: " + title + ": " + members.join(", ") + (reserves.isEmpty() ? QString() : " | reserves: " + reserves.join(", "))).toStdString());
                    QStringList now;
                    for (const QJsonValue& v : PokemonGo::Teams::team_to_play(t, title)){
                        const QJsonObject m = v.toObject().value("mon").toObject();
                        now << QString("%1 CP %2").arg(m.value("name").toString()).arg(m.value("cp").toInt());
                    }
                    if (!now.isEmpty()){
                        env.log(("teams: " + title + ": to fight with now: " + now.join(", ")).toStdString());
                    }
                }
                ok = !all.isEmpty();
                how = ok ? QString("the teams are made") : QString("no teams: scan your Pokémon first");
            }else{
                throw UserSetupError(env.logger(), "AIPlaysAll does not know the step \"" + key.toStdString() + "\".");
            }
        }catch (const PokemonGo::Flow::Interrupted&){
            scope.throw_if_cancelled();
            throw;
        }catch (const std::runtime_error& e){
            scope.throw_if_cancelled();
            throw UserSetupError(env.logger(), std::string("Your Pokémon and teams stopped: ") + e.what());
        }
        scope.throw_if_cancelled();
        if (!ok){
            throw UserSetupError(env.logger(), "Your Pokémon and teams: " + how.toStdString());
        }
        env.log("Done: " + how.toStdString());
    }

    //  GO Battle League, played by AIPlaysAll itself (Flow::battle_run of AIPlaysAll_PokemonGoFlow, the C++ port of
    //  gamebot.battle_run): the agent gives the picture and the taps, nothing more.  `part`: one of the battle parts of
    //  One part of the bot (battle_menu, battle_one, battle_fight, battle_set: what run_chapter() of gamebot.py does with them).
    void run_battles(ProgramEnvironment& env, CancellableScope& scope, const QString& address, int port, const QString& part = QString()){
        const QString token = mobile_token();
        const QString tesseract = prepare_phone(env, address, port, token, true);

        //  The folder of what the battles learn, and the team (the program Your Pokémon and teams makes it).
        const QString folder = QString::fromStdString(USER_FILE_PATH()) + "PokemonGo";
        QDir().mkpath(folder);
        if (!QFile::exists(folder + "/battle_team.json")){
            env.log("No battle_team.json in " + folder.toStdString() + " (the program Your Pokémon and teams makes one): the preset team is used.");
        }else if (QFile::exists(PokemonGo::Teams::teams_file(folder, app()))){
            env.log("The battle team of " + folder.toStdString() + " is used: AIPlaysAll made it from your Pokémon (Your Pokémon and teams).");
        }

        fetch_models(env, scope, folder);
        const PokemonGo::Phone::Options options = phone_options(env, tesseract, folder);
        if (options.models.isEmpty()){
            env.log("No models of the screen classifier (" + folder.toStdString() + "/models): a Pokémon to catch as a reward is not recognised.", COLOR_ORANGE);
        }

        PokemonGo::Phone::AgentHost phone(
            address, port, token, options,
            [&](const QString& line){ env.log(line.toStdString()); },
            [&]{ return scope.cancelled(); }
        );
        if (part == "battle_menu"){
            run_battle_part(env, scope, phone, part, {});
            return;
        }
        std::vector<PokemonGo::Battle::Mon> team;
        try{
            team = phone.load_team();
        }catch (const std::exception& e){
            throw UserSetupError(env.logger(), std::string("The team (battle_team.json) cannot be fought with: ") + e.what());
        }
        QStringList names;
        QStringList labels;
        for (const PokemonGo::Battle::Mon& mon : team){
            names << mon.name;
            labels << mon.label();
        }
        int won = 0;
        int lost = 0;
        PokemonGo::Phone::Hooks hooks;
        const std::function<void(const QString&)> counted = stats_counter(env);
        hooks.day_count = [&](const QString& key){
            (key == "won" ? won : lost)++;
            counted(key);
            return QString("(this run: %1 won, %2 lost)").arg(won).arg(lost);
        };
        hooks.team_names = [names]{ return names; };
        const QString teams = PokemonGo::Teams::teams_file(folder, app());
        hooks.fighters = [teams](const PokemonGo::Nav::Lines& screen){ return PokemonGo::Teams::fighters(PokemonGo::Teams::read_object(teams), screen); };
        phone.set_hooks(hooks);
        if (!part.isEmpty()){
            run_battle_part(env, scope, phone, part, team);
            return;
        }

        const int count = (int)BATTLE_COUNT.current_value();
        env.log(QString("battle: %1 battle(s) in '%2' with %3").arg(count).arg(league(), labels.join(", ")).toStdString());
        PokemonGo::Flow::Run run;
        try{
            run = PokemonGo::Flow::battle_run(phone, team, count);
        }catch (const PokemonGo::Flow::Interrupted&){
            close_after_stop(env, scope, phone);
            scope.throw_if_cancelled();
            throw;
        }catch (const std::runtime_error& e){
            close_after_stop(env, scope, phone);
            scope.throw_if_cancelled();
            throw UserSetupError(env.logger(), std::string("The battles stopped: ") + e.what());
        }
        scope.throw_if_cancelled();
        env.log(
            "Battles: " + std::to_string(run.fought) + " fought, " + std::to_string(run.wins) + " won" +
            (run.catch_reward.value_or(false) ? " - a Pokémon of the rewards is waiting to be caught" : "") +
            (run.done_today ? " - the battles are done for today" : "") + "."
        );
        if (run.fought == 0){
            throw UserSetupError(env.logger(), "No battle was fought: see the log above (the pictures are in " + folder.toStdString() + "/pictures).");
        }
    }

    //  One battle part of One part of the bot, with its 'TEST <key>: started' and 'TEST <key>: done' lines (run_chapter() of gamebot.py).
    void run_battle_part(
        ProgramEnvironment& env, CancellableScope& scope, PokemonGo::Phone::AgentHost& phone,
        const QString& key, const std::vector<PokemonGo::Battle::Mon>& team
    ){
        const Part& part = PARTS[part_index(key.toLatin1().constData())];
        env.log(QString("TEST %1: started - %2").arg(key, QString::fromUtf8(part.title)).toStdString());
        QStringList labels;
        for (const PokemonGo::Battle::Mon& mon : team){
            labels << mon.label();
        }
        bool ok = false;
        QString how;
        try{
            if (key == "battle_menu"){
                const PokemonGo::Flow::Info info = PokemonGo::Flow::open_menu(phone);
                ok = info.ok;
                how = ok ? "on the party screen '" + info.title + "'" : "the party screen was not reached: " + info.why;
            }else if (key == "battle_one" || key == "battle_set"){
                const int count = key == "battle_one" ? 1 : (int)BATTLE_COUNT.current_value();
                env.log(QString("battle: %1 battle(s) in '%2' with %3").arg(count).arg(league(), labels.join(", ")).toStdString());
                const PokemonGo::Flow::Run run = PokemonGo::Flow::battle_run(phone, team, count);
                ok = run.fought >= 1;
                how = QString("%1 fought, %2 won").arg(run.fought).arg(run.wins)
                    + (run.catch_reward.value_or(false) ? " - a Pokémon of the rewards is waiting to be caught" : "")
                    + (run.done_today ? " - the battles are done for today" : "");
            }else if (key == "battle_fight"){
                env.log(QString("battle: 1 battle(s) in '%1' with %2").arg(league(), labels.join(", ")).toStdString());
                const PokemonGo::Loop::Result fought = phone.fight(team, {});
                ok = !fought.result.isEmpty();
                how = ok
                    ? QString("result %1").arg(fought.result) + (fought.gave_up ? " (given up)" : "") + QString(" after %1 s").arg(fought.seconds)
                    : "no result: " + (fought.why.isEmpty() ? QString("?") : fought.why);
                if (fought.result == "win" || fought.result == "loss"){
                    env.log(("battle: battle 1 done: " + fought.result + (fought.gave_up ? " (given up)" : "") + " "
                        + phone.day_count(fought.result == "win" ? "won" : "lost")).toStdString());
                }
            }
        }catch (const PokemonGo::Flow::Interrupted&){
            ok = false;
            how = "stopped";
        }catch (const std::runtime_error& e){
            ok = false;
            how = QString("error ") + QString::fromUtf8(e.what());
        }
        close_after_stop(env, scope, phone);
        env.log(QString("TEST %1: %2 - %3").arg(key, ok ? "done" : "failed", how).toStdString());
        scope.throw_if_cancelled();
        if (!ok){
            throw UserSetupError(env.logger(), "The part of the bot failed: " + how.toStdString());
        }
        env.log("The part is done: " + how.toStdString());
    }

    const Preset& m_preset;
    StaticTextOption SETUP_TEXT;
    StaticTextOption GUIDE_TEXT;
    PhoneViewOption PHONE_VIEW;
    IntegerEnumDropdownOption PART_CHOICE;
    IntegerEnumDropdownOption TEAMS_CHOICE;
    BooleanCheckBoxOption BATTLE_AUTO;
    BooleanCheckBoxOption SCHEDULE_ON;
    BooleanCheckBoxOption TEAMS_WEEKLY;
    StringOption BATTLE_LEAGUE;
    SimpleIntegerOption<uint32_t> BATTLE_COUNT;
    StringOption BATTLE_APP;
    BooleanCheckBoxOption BATTLE_GIVE_UP;
    EnumDropdownOption<Throw> THROW_TARGET;
    BooleanCheckBoxOption CURVEBALL;
    BooleanCheckBoxOption BUDDY;
    BooleanCheckBoxOption FIND_SHINY;
    BooleanCheckBoxOption FIND_PERFECT;
    BooleanCheckBoxOption FIND_XXL;
    BooleanCheckBoxOption FIND_XXS;
    BooleanCheckBoxOption SPIN_ON;
    BooleanCheckBoxOption CATCH_ON;
    BooleanCheckBoxOption ROCKET_ON;
    BooleanCheckBoxOption ROCKET_COUNTERS;
    BooleanCheckBoxOption ROCKET_REVIVE;
    BooleanCheckBoxOption QUESTS_ON;
    BooleanCheckBoxOption SPIN_ONLY_WHEN_FULL;
    BooleanCheckBoxOption GIFTS_OPEN;
    BooleanCheckBoxOption GIFTS_SEND;
    IntegerEnumDropdownOption VIVILLON_PIN;
    IntegerEnumDropdownOption VIVILLON_PATTERN;
    TextEditOption VIVILLON_CODES;
    BooleanCheckBoxOption VIVILLON_UNKNOWN;
    SimpleIntegerOption<uint32_t> VIVILLON_MOST;
    BooleanCheckBoxOption VIVILLON_GIFTS;
    BooleanCheckBoxOption VIVILLON_ONLY;
    BooleanCheckBoxOption VIVILLON_KEEP;
    StringOption DAILY_TIME;
    SimpleIntegerOption<uint32_t> DAILY_MAX_MIN;
    SimpleIntegerOption<uint32_t> DAILY_APP1_MIN;
    SimpleIntegerOption<uint32_t> DAILY_APP2_MIN;
    BooleanCheckBoxOption DAILY_NOW;
    BooleanCheckBoxOption EVENTS_ON;
    BooleanCheckBoxOption CLOSE_WHEN_FULL;
    BooleanCheckBoxOption BAG_CLEAN;
    StaticTextOption KEEP_TEXT;
    SimpleIntegerOption<uint32_t> KEEP_POTION;
    SimpleIntegerOption<uint32_t> KEEP_SUPER_POTION;
    SimpleIntegerOption<uint32_t> KEEP_HYPER_POTION;
    SimpleIntegerOption<uint32_t> KEEP_MAX_POTION;
    SimpleIntegerOption<uint32_t> KEEP_REVIVE;
    SimpleIntegerOption<uint32_t> KEEP_MAX_REVIVE;
    SimpleIntegerOption<uint32_t> KEEP_POKE;
    SimpleIntegerOption<uint32_t> KEEP_GREAT;
    SimpleIntegerOption<uint32_t> KEEP_ULTRA;
    SimpleIntegerOption<uint32_t> KEEP_RAZZ;
    SimpleIntegerOption<uint32_t> KEEP_NANAB;
    SimpleIntegerOption<uint32_t> KEEP_PINAP;
    SimpleIntegerOption<uint32_t> KEEP_GOLDEN_RAZZ;
    SimpleIntegerOption<uint32_t> KEEP_SILVER_PINAP;
    StaticTextOption KEEP2_TEXT;
    SimpleIntegerOption<uint32_t> KEEP2_POTION;
    SimpleIntegerOption<uint32_t> KEEP2_SUPER_POTION;
    SimpleIntegerOption<uint32_t> KEEP2_HYPER_POTION;
    SimpleIntegerOption<uint32_t> KEEP2_MAX_POTION;
    SimpleIntegerOption<uint32_t> KEEP2_REVIVE;
    SimpleIntegerOption<uint32_t> KEEP2_MAX_REVIVE;
    SimpleIntegerOption<uint32_t> KEEP2_POKE;
    SimpleIntegerOption<uint32_t> KEEP2_GREAT;
    SimpleIntegerOption<uint32_t> KEEP2_ULTRA;
    SimpleIntegerOption<uint32_t> KEEP2_RAZZ;
    SimpleIntegerOption<uint32_t> KEEP2_NANAB;
    SimpleIntegerOption<uint32_t> KEEP2_PINAP;
    SimpleIntegerOption<uint32_t> KEEP2_GOLDEN_RAZZ;
    SimpleIntegerOption<uint32_t> KEEP2_SILVER_PINAP;
    BooleanCheckBoxOption HEAT_PAUSE;
    BooleanCheckBoxOption LIVE_LOOK;
    BooleanCheckBoxOption FAST_LOOK;
};

std::unique_ptr<ComputerProgramInstance> GoProgram_Descriptor::make_instance() const{
    return std::make_unique<GoProgram>(m_preset);
}


//  A Poké Ball on the blue and the red of the cartridge's label (the label takes
//  those colors itself, AIPlaysAll_Home.cpp): the picture is the ball alone.
ImageRGB32 pokemon_go_picture(){
    QImage image(256, 128, QImage::Format_ARGB32);
    image.fill(Qt::transparent);
    {
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing, true);
        const QPointF center(128, 64);
        const double radius = 52;
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0xff, 0xff, 0xff));
        painter.drawEllipse(center, radius, radius);
        //  The red half.
        painter.setBrush(QColor(0xe6, 0x39, 0x46));
        painter.drawChord(QRectF(center.x() - radius, center.y() - radius, 2 * radius, 2 * radius), 0, 180 * 16);
        //  The band and the button.
        painter.setBrush(QColor(0x22, 0x25, 0x30));
        painter.drawRect(QRectF(center.x() - radius, center.y() - 5, 2 * radius, 10));
        painter.drawEllipse(center, 17, 17);
        painter.setBrush(QColor(0xff, 0xff, 0xff));
        painter.drawEllipse(center, 10, 10);
        //  The outline.
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(QColor(0x22, 0x25, 0x30), 5));
        painter.drawEllipse(center, radius, radius);
    }
    return QImage_to_ImageRGB32(std::move(image));
}


}   //  namespace


PokemonGoList::PokemonGoList()
    : PanelListDescriptor(Pokemon::STRING_POKEMON + " GO")
{
    m_icon = pokemon_go_picture();
}

std::vector<PanelEntry> PokemonGoList::make_panels() const{
    std::vector<PanelEntry> ret;
    ret.emplace_back("---- " + Pokemon::STRING_POKEMON + " GO ----");
    for (const Preset& preset : PRESETS){
        ret.emplace_back(std::make_unique<GoProgram_Descriptor>(preset));
    }
    //  Claude plays the game toward a goal (AIPlaysAll_Android.cpp).
    ret.emplace_back(Android::make_pokemon_go_claude_plays());
    return ret;
}

size_t pokemon_go_program_count(){
    return PRESET_COUNT;
}

std::vector<std::string> pokemon_go_part_keys(){
    std::vector<std::string> keys;
    for (const Part& part : PARTS){
        keys.emplace_back(part.key);
    }
    return keys;
}

std::vector<std::pair<std::string, bool>> pokemon_go_switches(const std::string& program){
    for (const Preset& preset : PRESETS){
        if (program == preset.name){
            return GoProgram(preset).switches();
        }
    }
    return {};
}


}
}
}

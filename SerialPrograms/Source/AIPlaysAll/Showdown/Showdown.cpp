/*  AIPlaysAll Pokemon Showdown (the tile and its program)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <atomic>
#include <utility>
#include <QImage>
#include <QString>
#include <QStringList>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/FloatingPointOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/Options/TextEditOption.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/Tools/ProgramEnvironment.h"
#include "ComputerPrograms/ComputerProgram.h"
#include "Pokemon/Pokemon_Strings.h"
#include "AIPlaysAll/AIPlaysAll_Scrub.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_Engine.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_GameCard.h"
#include "Showdown_Client.h"
#include "Showdown_Helper.h"
#include "Showdown_Team.h"
#include "Showdown.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Showdown{

using ClaudePlays::Model;


namespace{


enum class Where{
    OWN,
    OFFICIAL,
};

//  The formats of the dropdown: 1 to 9 are the random battles of that generation.
constexpr size_t ANY_FORMAT = 0;
constexpr size_t CHAMPIONS_FORMAT = 10;
constexpr size_t OTHER_FORMAT_CHOSEN = 100;

const IntegerEnumDropdownDatabase& format_database(){
    static const IntegerEnumDropdownDatabase database = []{
        IntegerEnumDropdownDatabase out;
        out.add(ANY_FORMAT, "any", "Any random battle (only to wait for challenges)");
        for (size_t gen = 9; gen > 0; gen--){
            const std::string number = std::to_string(gen);
            out.add(gen, "gen" + number + "randombattle", "[Gen " + number + "] Random Battle");
        }
        out.add(CHAMPIONS_FORMAT, "gen9championsrandombattle", "[Gen 9 Champions] Random Battle");
        out.add(OTHER_FORMAT_CHOSEN, "other", "Another format");
        return out;
    }();
    return database;
}


struct Stats : public StatsTracker{
    Stats()
        : battles(m_stats["Battles"])
        , won(m_stats["Won"])
        , lost(m_stats["Lost"])
        , tied(m_stats["Tied"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Battles");
        m_display_order.emplace_back("Won");
        m_display_order.emplace_back("Lost");
        m_display_order.emplace_back("Tied", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& battles;
    std::atomic<uint64_t>& won;
    std::atomic<uint64_t>& lost;
    std::atomic<uint64_t>& tied;
    std::atomic<uint64_t>& errors;
};


class BattleAi_Descriptor : public ComputerProgramDescriptor{
public:
    BattleAi_Descriptor()
        : ComputerProgramDescriptor(
            "AIPlaysAll:Showdown:BattleAI",
            list_name(), "Battle AI",
            "",
            "Battles on Pokemon Showdown: against whoever challenges it on your own server, or on the official site with an account that is registered as a bot.",
            PanelQualityStanding::EXPERIMENTAL
        )
    {}
    virtual std::unique_ptr<StatsTracker> make_stats() const override{ return std::make_unique<Stats>(); }
};

class BattleAi : public ComputerProgramInstance, private ConfigOption::Listener{
public:
    using Descriptor = BattleAi_Descriptor;

    BattleAi()
        : SETUP_TEXT(
            "<b>Experimental.</b> It needs no console and no capture card: the program plays over the network, and you watch or play "
            "against it in your browser.<br>"
            "<b>Your own server:</b> install Node.js (22.18 or newer), download Pokemon Showdown from github.com/smogon/pokemon-showdown (Code, "
            "Download ZIP), unpack it, and run <b>node pokemon-showdown start --no-security</b> in its folder. The first time that takes a few minutes. "
            "Then press Start here, open http://localhost:8000 in your browser, choose a name, look up the name of the AI, and challenge it.<br>"
            "<b>The official site</b> bans bots that are not registered. To register one: type /ht in the chat there, choose \"Something else\" and \"I "
            "want to register my bot\", and wait for the answer. The rules: <a href=\"https://www.smogon.com/forums/threads/initial-policy-on-bots.3789528/\">Initial "
            "policy on bots</a>. The program never joins a tournament: help from an AI is not allowed there.<br>"
            "<b>What it can play:</b> single battles, one at a time. It declines double battles and challenges with rules of their own."
        )
        , WHERE(
            "<b>Where:</b>",
            {
                {Where::OWN,        "own",      "On my own server"},
                {Where::OFFICIAL,   "official", "On the official site (play.pokemonshowdown.com)"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            Where::OWN
        )
        , SERVER_ADDRESS(
            false,
            "<b>Address of the server:</b><br>localhost: this computer. Without a port it is 8000.",
            LockMode::LOCK_WHILE_RUNNING,
            "localhost:8000", "localhost:8000"
        )
        , REGISTERED_BOT(
            "<b>This account is registered as a bot on the official site.</b><br>Without that a bot is banned there, so the program does not start.",
            LockMode::LOCK_WHILE_RUNNING,
            false
        )
        , NAME(
            false,
            "<b>Name of the AI:</b><br>At most 18 letters and digits. On your own server any name that nobody uses; on the official site the name of the bot's account.",
            LockMode::LOCK_WHILE_RUNNING,
            "AIPlaysAll", "AIPlaysAll"
        )
        , PASSWORD(
            true,
            "<b>Password:</b><br>Of the bot's account. It only goes to the login of the official site.",
            LockMode::LOCK_WHILE_RUNNING,
            "", ""
        )
        , JOB(
            "<b>What to do:</b>",
            {
                {Job::WAIT,         "wait",         "Wait for challenges"},
                {Job::CHALLENGE,    "challenge",    "Challenge somebody"},
                {Job::LADDER,       "ladder",       "Play on the ladder"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            Job::WAIT
        )
        , FOE(
            false,
            "<b>Who to challenge:</b><br>The name on the server.",
            LockMode::LOCK_WHILE_RUNNING,
            "", ""
        )
        , ALLOWED(
            false,
            "<b>Who may challenge it:</b><br>Names with commas between them. Empty: everyone.",
            LockMode::LOCK_WHILE_RUNNING,
            "", "Name, Another name"
        )
        , FORMAT(
            "<b>Format:</b><br>In a random battle the server gives both sides a team.",
            format_database(),
            LockMode::LOCK_WHILE_RUNNING,
            ANY_FORMAT
        )
        , OTHER_FORMAT(
            false,
            "<b>Name of the format:</b><br>As it is called on the server.",
            LockMode::LOCK_WHILE_RUNNING,
            "", "[Gen 9] OU"
        )
        , TEAM(
            "<b>Team:</b><br>For a format in which you bring your own. In the Teambuilder of Pokemon Showdown: open the team, choose Import/Export, and copy the text to here.",
            LockMode::LOCK_WHILE_RUNNING,
            "", ""
        )
        , BATTLES(
            "<b>Number of battles:</b><br>One after the other. 0: until you stop the program.",
            LockMode::LOCK_WHILE_RUNNING,
            0, 0, 100000
        )
        , SECONDS(
            "<b>Seconds for each choice:</b><br>How long it calculates. Longer plays better.",
            LockMode::LOCK_WHILE_RUNNING,
            3, 0.2, 60
        )
        , THREADS(
            "<b>Threads:</b><br>How much of the processor it uses. 0: half of it.",
            LockMode::LOCK_WHILE_RUNNING,
            0, 0, 128
        )
        , TIMER(
            "<b>Start the timer of each battle</b><br>Who takes too long then loses. Off: the program only starts it when nothing happened for five minutes.",
            LockMode::LOCK_WHILE_RUNNING,
            false
        )
        , GREETING(
            false,
            "<b>Greeting:</b><br>One line in the chat when a battle starts. Empty: nothing. It never answers in the chat.",
            LockMode::LOCK_WHILE_RUNNING,
            "", "I am a bot. Good luck!"
        )
        , AI_HELPS(
            "<b>An AI helps to choose</b><br>When several options are about as good, the AI of the panel \"AI Assistant\" picks one and says why. Its "
            "service bills you for each question. Off: only the calculation, which costs nothing.",
            LockMode::LOCK_WHILE_RUNNING,
            false
        )
        , MODEL(
            "<b>Model:</b><br>(Only when Claude helps.) The smallest model is the fastest and by far the cheapest.",
            {
                {Model::HAIKU,  "haiku",    "Claude Haiku 5.5 (fastest, cheapest)"},
                {Model::SONNET, "sonnet",   "Claude Sonnet 5.6 (about 20 times the price)"},
                {Model::OPUS,   "opus",     "Claude Opus 5.6 (about 40 times the price)"},
                {Model::FABLE,  "fable",    "Claude Fable 5.2 (about 80 times the price)"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            Model::HAIKU
        )
        , MAX_COST(
            "<b>The AI may cost (US dollars):</b><br>For one run of the program, estimated from the public prices. After that the calculation plays alone. 0: no limit.",
            LockMode::LOCK_WHILE_RUNNING,
            0.50, 0, 1000
        )
        , NOTIFICATIONS({
            &NOTIFICATION_PROGRAM_FINISH,
            &NOTIFICATION_ERROR_FATAL,
        })
    {
        PA_ADD_STATIC(SETUP_TEXT);
        PA_ADD_OPTION(WHERE);
        PA_ADD_OPTION(SERVER_ADDRESS);
        PA_ADD_OPTION(REGISTERED_BOT);
        PA_ADD_OPTION(NAME);
        PA_ADD_OPTION(PASSWORD);
        PA_ADD_OPTION(JOB);
        PA_ADD_OPTION(FOE);
        PA_ADD_OPTION(ALLOWED);
        PA_ADD_OPTION(FORMAT);
        PA_ADD_OPTION(OTHER_FORMAT);
        PA_ADD_OPTION(TEAM);
        PA_ADD_OPTION(BATTLES);
        PA_ADD_OPTION(SECONDS);
        PA_ADD_OPTION(THREADS);
        PA_ADD_OPTION(TIMER);
        PA_ADD_OPTION(GREETING);
        PA_ADD_OPTION(AI_HELPS);
        PA_ADD_OPTION(MODEL);
        PA_ADD_OPTION(MAX_COST);
        PA_ADD_OPTION(NOTIFICATIONS);

        BattleAi::on_config_value_changed(this);
        WHERE.add_listener(*this);
        JOB.add_listener(*this);
        FORMAT.add_listener(*this);
        AI_HELPS.add_listener(*this);
    }
    ~BattleAi(){
        AI_HELPS.remove_listener(*this);
        FORMAT.remove_listener(*this);
        JOB.remove_listener(*this);
        WHERE.remove_listener(*this);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override;

private:
    virtual void on_config_value_changed(void*) override{
        const auto show = [](ConfigOption& option, bool visible){
            option.set_visibility(visible ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
        };
        const bool official = WHERE == Where::OFFICIAL;
        show(SERVER_ADDRESS, !official);
        show(REGISTERED_BOT, official);
        show(PASSWORD, official);
        //  (A server shows the chat of a battle only of names that are registered.)
        show(GREETING, official);
        show(FOE, JOB == Job::CHALLENGE);
        show(ALLOWED, JOB == Job::WAIT);
        const bool other = FORMAT.current_value() == OTHER_FORMAT_CHOSEN;
        show(OTHER_FORMAT, other);
        show(TEAM, other);
        show(MODEL, AI_HELPS);
        show(MAX_COST, AI_HELPS);
    }

    ClientSettings client_settings(Logger& logger) const;

    StaticTextOption SETUP_TEXT;
    EnumDropdownOption<Where> WHERE;
    StringOption SERVER_ADDRESS;
    BooleanCheckBoxOption REGISTERED_BOT;
    StringOption NAME;
    //  (This name: the log and the reports leave out what comes after it.)
    StringOption PASSWORD;
    EnumDropdownOption<Job> JOB;
    StringOption FOE;
    StringOption ALLOWED;
    IntegerEnumDropdownOption FORMAT;
    StringOption OTHER_FORMAT;
    TextEditOption TEAM;
    SimpleIntegerOption<uint32_t> BATTLES;
    FloatingPointOption SECONDS;
    SimpleIntegerOption<uint32_t> THREADS;
    BooleanCheckBoxOption TIMER;
    StringOption GREETING;
    BooleanCheckBoxOption AI_HELPS;
    EnumDropdownOption<Model> MODEL;
    FloatingPointOption MAX_COST;
    EventNotificationsOption NOTIFICATIONS;
};


ClientSettings BattleAi::client_settings(Logger& logger) const{
    ClientSettings out;
    const bool official = WHERE == Where::OFFICIAL;
    out.server = official ? official_address() : parse_address(SERVER_ADDRESS);
    out.registered_bot = official && REGISTERED_BOT;
    out.name = QString::fromStdString(NAME).simplified().toStdString();
    out.job = JOB;
    if (official){
        out.password = PASSWORD;
        out.greeting = GREETING;
    }else{
        out.message_gap_ms = 100;
    }
    out.foe = QString::fromStdString(FOE).simplified().toStdString();
    for (const QString& name : QString::fromStdString(ALLOWED).split(',', Qt::SkipEmptyParts)){
        if (!name.trimmed().isEmpty()){
            out.allowed.emplace_back(name.trimmed().toStdString());
        }
    }

    const size_t format = FORMAT.current_value();
    if (format == OTHER_FORMAT_CHOSEN){
        out.format = to_id(OTHER_FORMAT);
        if (out.format.empty()){
            throw UserSetupError(logger, "Fill in the name of the format.");
        }
        //  (A team that is still there for another format does no harm.)
        if (BattlePlayer::needs_team(out.format)){
            const PackedTeam team = pack_team(TEAM);
            if (!team.error.empty()){
                throw UserSetupError(logger, "The team: " + team.error);
            }
            out.team = team.packed;
        }
    }else if (format == CHAMPIONS_FORMAT){
        out.format = "gen9championsrandombattle";
    }else if (format != ANY_FORMAT){
        out.format = "gen" + std::to_string(format) + "randombattle";
    }

    out.battles = BATTLES;
    out.timer = TIMER;
    out.player.seconds = SECONDS;
    out.player.threads = THREADS;
    return out;
}


class ProgramHost final : public ClientHost{
public:
    ProgramHost(ProgramEnvironment& env, Helper* helper)
        : m_env(env)
        , m_stats(env.current_stats<Stats>())
        , m_helper(helper)
    {}

    virtual void log(const std::string& text, Color color) override{
        m_env.log(text, color);
    }
    virtual size_t pick(const BattlePlayer& player, const Decision& decision) override{
        return m_helper == nullptr ? 0 : m_helper->pick(player, decision);
    }
    virtual void battle_started(const std::string&, const std::string&) override{
        m_stats.battles++;
        m_env.update_stats();
    }
    virtual void battle_ended(const BattleResult& result) override{
        (result.tie ? m_stats.tied : result.won ? m_stats.won : m_stats.lost)++;
        m_env.update_stats();
    }
    virtual void battle_lost_sight_of() override{
        m_stats.errors++;
        m_env.update_stats();
    }

private:
    ProgramEnvironment& m_env;
    Stats& m_stats;
    Helper* m_helper;
};


void BattleAi::program(ProgramEnvironment& env, CancellableScope& scope){
    env.log(PROGRAM_NAME + " build " + PROGRAM_BUILD + " (Pokemon Showdown: Battle AI, experimental)", COLOR_BLUE);
    scrub_secret(QString::fromStdString(PASSWORD));

    const ClientSettings settings = client_settings(env.logger());
    const std::string why = why_not_settings(settings);
    if (!why.empty()){
        throw UserSetupError(env.logger(), why);
    }

    std::unique_ptr<Helper> helper;
    if (AI_HELPS){
        const std::string unavailable = Helper::why_unavailable(scope);
        if (!unavailable.empty()){
            throw UserSetupError(env.logger(), unavailable);
        }
        HelperSettings help;
        help.model = ClaudePlays::model_id(MODEL);
        help.max_cost = MAX_COST;
        helper = std::make_unique<Helper>(
            scope, std::move(help), [&](const std::string& text, Color color){ env.log(text, color); }
        );
    }

    ProgramHost host(env, helper.get());
    Client client(scope, host, settings);
    client.run();

    const Stats& stats = env.current_stats<Stats>();
    std::string summary = "Battles: " + std::to_string(stats.battles) + ", won: " + std::to_string(stats.won) + ", lost: " + std::to_string(stats.lost) + ".";
    if (helper){
        summary += " The AI that helped: " + helper->used() + ".";
    }
    env.log(summary, COLOR_BLUE);
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, summary);
}


}   //  namespace


std::string list_name(){
    return Pokemon::STRING_POKEMON + " Showdown";
}

ShowdownList::ShowdownList()
    : PanelListDescriptor(list_name(), "")
{
    m_icon = QImage_to_ImageRGB32(ClaudePlays::make_game_card(list_name(), qRgb(58, 79, 136)));
}
std::vector<PanelEntry> ShowdownList::make_panels() const{
    std::vector<PanelEntry> out;
    out.emplace_back("---- Battles over the network (experimental) ----");
    out.emplace_back(make_ComputerProgram<BattleAi>());
    return out;
}

std::unique_ptr<ComputerProgramInstance> make_battle_ai(){
    return std::make_unique<BattleAi>();
}


}
}
}

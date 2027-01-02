/*  AIPlaysAll Pokémon Ultra Sun and Ultra Moon: the RNG programs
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
#include <thread>
#include <QString>
#include <QStringList>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "ComputerPrograms/ComputerProgram.h"
#include "AIPlaysAll_Commentary.h"
#include "AIPlaysAll_3DS.h"
#include "AIPlaysAll_3DSLink.h"
#include "AIPlaysAll_3DSMemory.h"
#include "AIPlaysAll_UsumGame.h"
#include "AIPlaysAll_UsumRngPrograms.h"
#include "UsumStory/UsumStory_Program.h"
#include "UsumStory/UsumStory_Recorder.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ThreeDS{

using namespace UsumRng;


//  ---- What every one of these programs says

const char* const USUM_NEEDS =
    "<b>What it needs:</b> a 3DS or 2DS of any model with Luma3DS, on the same home network as this computer, and version 1.2 of "
    "the game. In the Rosalina menu (L, DOWN and SELECT) turn on two things: Miscellaneous options, \"Start InputRedirection\", "
    "and Debugger options, \"Enable debugger\". Do that after you open the game: both are off after a restart of the 3DS, and an older 3DS "
    "or 2DS restarts when this game opens or closes. Then the address of the 3DS in "
    "the setup (Settings, \"Open the setup\"). No capture card and no board. The program needs no picture; to see the screens on this "
    "page too, start ChirunoMod or NTR-HR on the 3DS. \"Connect the 3DS\" (in the list Nintendo 2DS/3DS) tests it.<br>"
    "<b>When you are done:</b> turn both off again. The 3DS can freeze when its Wi-Fi stops while they are on.";


namespace{


//  ---- The 3DS, for the hunts

double steady_ms(){
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

class LumaConsole final : public UsumRng::Console{
public:
    LumaConsole(Logger& logger, CancellableScope& scope, std::function<void(Count)> count)
        : m_logger(logger)
        , m_scope(scope)
        , m_count(std::move(count))
        , m_debugger(logger, wifi_host(logger))
        , m_pad(open_wifi_pad(logger))
    {}

    Debugger& debugger(){ return m_debugger; }

    virtual double now() override{
        return m_debugger.game_ms();
    }
    virtual double real_ms() override{
        return steady_ms();
    }
    virtual void wait(double ms) override{
        m_scope.wait_for(std::chrono::milliseconds(std::max<int64_t>(std::llround(ms), 0)));
    }
    virtual void wait_exactly(double ms) override{
        //  (Windows wakes a thread up to 16 ms late.)
        const double until = now() + ms;
        if (ms > 25){
            wait(ms - 25);
        }
        while (now() < until){
            std::this_thread::yield();
        }
        m_scope.throw_if_cancelled();
    }
    virtual void press(const Press& what, int hold_ms) override{
        PadState state;
        state.buttons = what.buttons;
        state.circle_x = what.pad_x;
        state.circle_y = what.up ? 1 : what.pad_y;
        state.touch_x = what.touch_x;
        state.touch_y = what.touch_y;
        const auto has = [&](const char* button){
            return std::find(what.buttons.begin(), what.buttons.end(), button) != what.buttons.end();
        };
        if (has("L") && has("R") && has("START") && has("SELECT")){
            //  (An older 3DS can freeze when a game starts while its picture is sent, and the
            //  page can show that picture.)
            rest_wifi_picture(RESET_REST_MS);
        }
        m_pad->hold(m_scope, state, std::chrono::milliseconds(hold_ms));
    }

    virtual bool find_game() override{
        return get_in(false);
    }
    virtual bool read(uint32_t address, size_t size, std::vector<uint8_t>& bytes, double& ms) override{
        for (int tries = 0; tries < 3; tries++){
            if (m_debugger.read(m_scope, address, size, bytes, ms)){
                return true;
            }
            if (m_debugger.connected()){
                return false;
            }
            //  Only the connection is gone. In again, when it is still the same start
            //  of the game.
            log("The connection with the 3DS was lost: " + m_debugger.error() + " The program connects again.", Say::BAD);
            try{
                if (!get_in(true)){
                    return false;
                }
            }catch (Trouble& trouble){
                throw ConnectionLost{{"The connection with the 3DS was lost. " + trouble.message}};
            }
            log("The program is in the game again.", Say::STEP);
        }
        throw ConnectionLost{{"The connection with the 3DS was lost, time after time. " + m_debugger.error()}};
    }

    virtual bool search(uint32_t address, uint32_t length, const std::vector<uint8_t>& what, uint32_t& found) override{
        return m_debugger.search(
            m_scope, address, length, QByteArray((const char*)what.data(), (qsizetype)what.size()), found
        ) && found != 0;
    }

    virtual void log(const std::string& text, Say how) override{
        m_logger.log(text, how == Say::STEP ? COLOR_BLUE : how == Say::GOOD ? COLOR_GREEN : how == Say::BAD ? COLOR_ORANGE : COLOR_BLACK);
    }
    virtual void count(Count what) override{
        if (m_count){
            m_count(what);
        }
    }

private:
    //  Into the game. False: it does not run ("same": or it was started anew since the
    //  program was in it). Else it tries for a while: a network that was gone comes
    //  back, and Luma3DS can take some time to see that the old connection is gone,
    //  and refuses a second one until then.
    bool get_in(bool same){
        const double until = steady_ms() + 30000;
        bool said = false;
        for (;; m_scope.wait_for(std::chrono::seconds(1))){
            const bool last = steady_ms() >= until;
            if (!m_debugger.connected() && !m_debugger.connect(m_scope)){
                //  (Who starts the program wants to know it at once.)
                if (last || !m_was_in){
                    throw Trouble{m_debugger.error()};
                }
                continue;
            }
            const std::vector<Process> processes = m_debugger.processes(m_scope);
            if (processes.empty()){
                if (last){
                    throw Trouble{"Luma3DS does not say what runs on the 3DS. " + m_debugger.error()};
                }
                continue;
            }
            bool refused = false;
            for (const Process& process : processes){
                if (process.name != PROCESS_NAME || (same && process.pid != m_pid)){
                    continue;
                }
                if (m_debugger.attached() && process.pid == m_pid){
                    return true;
                }
                if (m_debugger.attach(m_scope, process.pid)){
                    m_pid = process.pid;
                    m_was_in = true;
                    return true;
                }
                //  (One that has ended can still be in the list.)
                refused = true;
                if (!said){
                    said = true;
                    log(m_debugger.error() + " The program goes on trying for half a minute.", Say::BAD);
                }
            }
            if (!refused){
                return false;
            }
            if (last){
                throw Trouble{
                    !m_debugger.connected() ? m_debugger.error() :
                    "The game runs, but Luma3DS does not let the program into it. Another connection may still be in it, such as one that broke "
                    "off. In the Rosalina menu, Debugger options, choose \"Disable debugger\" and then \"Enable debugger\", and start again. A game "
                    "that stands still goes on then too."
                };
            }
        }
    }

private:
    Logger& m_logger;
    CancellableScope& m_scope;
    const std::function<void(Count)> m_count;
    Debugger m_debugger;
    const std::unique_ptr<Pad> m_pad;
    uint32_t m_pid = 0;
    bool m_was_in = false;
};


//  ---- What both programs say

const std::string RNG_EXPERIMENTAL =
    "<b>Experimental:</b> new, and not tried on a 3DS yet: tell us how it goes. ";


//  ---- Shiny RNG

struct RngStats : public StatsTracker{
    RngStats()
        : resets(m_stats["Resets"])
        , others(m_stats["Not shiny"])
        , nothing(m_stats["Nothing came"])
        , shinies(m_stats["Shinies"])
    {
        m_display_order.emplace_back("Resets");
        m_display_order.emplace_back("Not shiny");
        m_display_order.emplace_back("Nothing came", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Shinies");
    }
    std::atomic<uint64_t>& resets;
    std::atomic<uint64_t>& others;
    std::atomic<uint64_t>& nothing;
    std::atomic<uint64_t>& shinies;
};

IntegerEnumDropdownDatabase encounter_database(){
    IntegerEnumDropdownDatabase ret;
    size_t index = 0;
    for (const Encounter& encounter : encounters()){
        std::string slug;
        for (const char c : std::string(encounter.name)){
            if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')){
                slug += c;
            }else if (c >= 'A' && c <= 'Z'){
                slug += (char)(c - 'A' + 'a');
            }else if (!slug.empty() && slug.back() != '-'){
                slug += '-';
            }
        }
        while (!slug.empty() && slug.back() == '-'){
            slug.pop_back();
        }
        ret.add(
            index++, slug,
            std::string(encounter.name) + (
                encounter.version == Version::ULTRA_SUN ? " - Ultra Sun" :
                encounter.version == Version::ULTRA_MOON ? " - Ultra Moon" : ""
            )
        );
    }
    return ret;
}

//  0 for "none", then the 25 natures.
IntegerEnumDropdownDatabase nature_database(const char* none){
    IntegerEnumDropdownDatabase ret;
    ret.add(0, "none", none);
    for (size_t c = 0; c < 25; c++){
        std::string slug = nature_name(c);
        slug[0] = (char)(slug[0] - 'A' + 'a');
        ret.add(c + 1, slug, nature_name(c));
    }
    return ret;
}

class ShinyRng : public ComputerProgramInstance{
public:
    ShinyRng()
        : SETUP_TEXT(
            RNG_EXPERIMENTAL + "<br>"
            "<b>What it does:</b> it reads the random numbers of the game from the memory of the 3DS (it changes nothing there), "
            "works out when the Pokémon is shiny, and presses A at that moment. When another one comes, it finds out how much too "
            "early or too late the press was, resets the game (L + R + START + SELECT), and tries again with that.<br>"
            "<b>Before you start:</b> save right in front of the Pokémon, so that the next A starts its battle. For a legendary in "
            "an Ultra Wormhole: save as close to it as you can, looking at it, so that a small step starts the battle. Then load the "
            "save, and touch nothing.<br>"
            "<b>For a gift or a fossil:</b> give the number of presses of A until \"You received ...!\" is on the screen (\"You chose "
            "...!\" for a first partner), and have a free place in the party. The program presses B through the texts after it.<br>"
            "<b>At the end</b> the program stops at the shiny: catch it by hand, or save the game with it."
        )
        , POKEMON(
            "<b>Pokémon:</b><br>Those that can be shiny. An Ultra Beast takes longer to come the first time you meet it.",
            encounter_database(), LockMode::LOCK_WHILE_RUNNING, 0
        )
        , NATURE(
            "<b>Wanted nature:</b><br>Only a shiny with this nature. That can take many resets.",
            nature_database("Any"), LockMode::LOCK_WHILE_RUNNING, 0
        )
        , SHINY_CHARM(
            "<b>You have the Shiny Charm:</b><br>It has to be right: other Pokémon are shiny with it.",
            LockMode::LOCK_WHILE_RUNNING,
            false
        )
        , SYNCHRO_NATURE(
            "<b>Synchronize:</b><br>The nature of the first Pokémon in your party, when its ability is Synchronize.",
            nature_database("No Synchronize"), LockMode::LOCK_WHILE_RUNNING, 0
        )
        , TALK_PRESSES(
            "<b>Presses of A before the last one:</b><br>How many texts come first, from where you saved. 0: the first A starts the "
            "battle.",
            LockMode::LOCK_WHILE_RUNNING,
            0, 0, 40
        )
        , TALK_MS(
            "<b>Wait after each of those (ms):</b>",
            LockMode::LOCK_WHILE_RUNNING,
            1500, 300, 20000
        )
        , PRESS_IT(
            "<b>Press A at the moment:</b><br>Off: the program presses and resets nothing. Go on to the last text yourself before you press "
            "Start: it counts down in the log, and you press A.",
            LockMode::LOCK_WHILE_RUNNING,
            true
        )
        , RESET_FIRST(
            "<b>Reset the game first:</b><br>Off: the player stands in front of the Pokémon already.",
            LockMode::LOCK_WHILE_RUNNING,
            false
        )
        , LONGEST_WAIT(
            "<b>Longest wait for a shiny (minutes):</b><br>When none comes within this time, the game is reset for other random "
            "numbers.",
            LockMode::LOCK_WHILE_RUNNING,
            15, 1, 600
        )
        , TITLE_MS(
            "<b>Wait for the title (ms):</b><br>After a reset.",
            LockMode::LOCK_WHILE_RUNNING,
            9000, 3000, 60000
        )
        , LEAD_MS(
            "<b>Send A this much before the moment (ms):</b><br>The program learns it, and keeps it here for the next time.",
            LockMode::LOCK_WHILE_RUNNING,
            10, -200, 600
        )
        , RESETS(
            "<b>Resets:</b><br>At most this many (0: until a shiny).",
            LockMode::LOCK_WHILE_RUNNING,
            0, 0, 100000
        )
        , NOTIFICATION_SHINY("Shiny found", true, true, ImageAttachmentMode::NO_SCREENSHOT, {"Notifs", "Showcase"})
        , NOTIFICATIONS({
            &NOTIFICATION_SHINY,
            &NOTIFICATION_PROGRAM_FINISH,
            &NOTIFICATION_ERROR_FATAL,
        })
    {
        PA_ADD_OPTION(SETUP_TEXT);
        PA_ADD_STATIC(NEEDS);
        PA_ADD_OPTION(POKEMON);
        PA_ADD_OPTION(NATURE);
        PA_ADD_OPTION(SHINY_CHARM);
        PA_ADD_OPTION(SYNCHRO_NATURE);
        PA_ADD_OPTION(TALK_PRESSES);
        PA_ADD_OPTION(TALK_MS);
        PA_ADD_OPTION(PRESS_IT);
        PA_ADD_OPTION(RESET_FIRST);
        PA_ADD_OPTION(LONGEST_WAIT);
        PA_ADD_OPTION(TITLE_MS);
        PA_ADD_OPTION(LEAD_MS);
        PA_ADD_OPTION(RESETS);
        PA_ADD_OPTION(NOTIFICATIONS);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        const Encounter& encounter = encounters()[std::min(POKEMON.current_value(), encounters().size() - 1)];
        env.log(
            PROGRAM_NAME + " build " + PROGRAM_BUILD + " (Ultra Sun and Ultra Moon: Shiny RNG, " + encounter.name + ", experimental)",
            COLOR_BLUE
        );
        RngStats& stats = env.current_stats<RngStats>();
        ShinySettings settings;
        settings.encounter = &encounter;
        settings.shiny_charm = SHINY_CHARM;
        settings.synchronize = (int)SYNCHRO_NATURE.current_value() - 1;
        settings.nature = (int)NATURE.current_value() - 1;
        settings.talk_presses = (int)(uint32_t)TALK_PRESSES;
        settings.talk_ms = (int)(uint32_t)TALK_MS;
        settings.press_it = PRESS_IT;
        settings.reset_first = RESET_FIRST;
        settings.title_ms = (int)(uint32_t)TITLE_MS;
        settings.longest_wait_s = 60 * (int)(uint32_t)LONGEST_WAIT;
        settings.most_resets = (int)(uint32_t)RESETS;
        settings.lead_ms = (double)(int32_t)LEAD_MS;

        LumaConsole console(env.logger(), scope, [&](UsumRng::Console::Count what){
            using Count = UsumRng::Console::Count;
            switch (what){
            case Count::RESET:          stats.resets++;     break;
            case Count::SHINY:          stats.shinies++;    break;
            case Count::OTHER:          stats.others++;     break;
            case Count::NOTHING_CAME:   stats.nothing++;    break;
            }
            env.update_stats();
        });
        ShinyHunt hunt(console, settings);
        std::optional<SeenPokemon> shiny;
        const auto keep_the_lead = [&]{ LEAD_MS.set((int32_t)std::lround(hunt.lead_ms())); };
        try{
            shiny = hunt.run();
        }catch (Trouble& trouble){
            keep_the_lead();
            throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, trouble.message);
        }catch (...){
            //  (Stop.)
            keep_the_lead();
            throw;
        }
        keep_the_lead();
        if (!shiny){
            const std::string text = PRESS_IT ? "The resets are over, without a shiny." : "Not a shiny this time.";
            env.log(text, COLOR_ORANGE);
            send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, text);
            return;
        }

        const std::string what =
            std::string(nature_name(shiny->nature)) + " " + encounter.name + ", IVs " + ivs_text(shiny->ivs) +
            " (HP, Attack, Defense, Sp. Atk, Sp. Def, Speed)";
        const std::string next = encounter.gift
            ? "Look at the 3DS: go through the last texts, look at its summary, and save the game."
            : "Look at the 3DS, and catch it by hand.";
        env.log("Shiny! " + what + ". " + next, COLOR_GREEN);
        send_program_notification(
            env, NOTIFICATION_SHINY, COLOR_YELLOW, "Shiny found!",
            {
                {"Pokémon:", what},
                {"What now:", "The program stopped. " + next},
            },
            ""
        );
        Commentary::comment_on(Commentary::Event::SHINY, "a shiny Pokemon");
        send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, "Stopped at a shiny.");
    }

private:
    StaticTextOption SETUP_TEXT;
    StaticTextOption NEEDS{USUM_NEEDS};
    IntegerEnumDropdownOption POKEMON;
    IntegerEnumDropdownOption NATURE;
    BooleanCheckBoxOption SHINY_CHARM;
    IntegerEnumDropdownOption SYNCHRO_NATURE;
    SimpleIntegerOption<uint32_t> TALK_PRESSES;
    SimpleIntegerOption<uint32_t> TALK_MS;
    BooleanCheckBoxOption PRESS_IT;
    BooleanCheckBoxOption RESET_FIRST;
    SimpleIntegerOption<uint32_t> LONGEST_WAIT;
    SimpleIntegerOption<uint32_t> TITLE_MS;
    SimpleIntegerOption<int32_t> LEAD_MS;
    SimpleIntegerOption<uint32_t> RESETS;
    EventNotificationOption NOTIFICATION_SHINY;
    EventNotificationsOption NOTIFICATIONS;
};

class ShinyRng_Descriptor : public ComputerProgramDescriptor{
public:
    ShinyRng_Descriptor()
        : ComputerProgramDescriptor(
            "AIPlaysAll:USUMShinyRng",
            USUM_LIST_NAME, "Shiny RNG",
            "",
            "Reads the random numbers of the game, and presses A at the moment that makes a legendary, an Ultra Beast or a gift shiny.",
            PanelQualityStanding::EXPERIMENTAL
        )
    {}
    virtual std::unique_ptr<StatsTracker> make_stats() const override{
        return std::make_unique<RngStats>();
    }
    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override{
        return std::make_unique<ShinyRng>();
    }
};


//  ---- Trainer ID RNG

class TrainerIdRng : public ComputerProgramInstance{
public:
    TrainerIdRng()
        : SETUP_TEXT(
            RNG_EXPERIMENTAL + "<br>"
            "<b>What it does:</b> at the start of a new game, it goes on through the random numbers until your trainer ID is next: "
            "it types a letter, touches the key for done and presses B to go back, again and again. Then you type your name.<br>"
            "<b>Before you start:</b> begin a new game, choose the language and go on to the keyboard for your name. Leave the name "
            "empty, close the Rosalina menu with B (the game stands still while it is open), and start the program. (A game that has a save: erase that first, with UP + X + B at the title. It cannot be brought back.)<br>"
            "<b>At the end</b> the program stops at the keyboard: type your name, touch the key for done, and say yes. Do not go "
            "back any more. The program then looks which ID you got, and says what to change when it is another one.<br>"
            "A round takes about 6 seconds: an ID with 3 wanted digits takes about 2 hours, one with 4 about 18."
        )
        , TRAINER_IDS(
            false,
            "<b>Trainer ID No.:</b><br>Six digits, with a * for any digit: 777*** begins with 777. More than one with a comma in "
            "between.",
            LockMode::LOCK_WHILE_RUNNING,
            "777***", "777***, 123456"
        )
        , TSV(
            false,
            "<b>TSV:</b><br>Only an ID with this shiny value (0 to 4095). Empty: any.",
            LockMode::LOCK_WHILE_RUNNING,
            "", "1234"
        )
        , LONGEST_HOURS(
            "<b>Longest time (hours):</b><br>When no such ID comes within this time, the program says so at once.",
            LockMode::LOCK_WHILE_RUNNING,
            10, 1, 200
        )
        , JAPANESE(
            "<b>Japanese keyboard:</b><br>The key for done is at another place there.",
            LockMode::LOCK_WHILE_RUNNING,
            false
        )
        , SLOWER_MS(
            "<b>Longer waits (ms):</b><br>Added to each of the three waits of a round, for when the 3DS does not keep up.",
            LockMode::LOCK_WHILE_RUNNING,
            0, 0, 5000
        )
        , CORRECTION(
            "<b>Correction:</b><br>How many places further the game takes the ID from than expected. The program says it at the end.",
            LockMode::LOCK_WHILE_RUNNING,
            0, -100, 100
        )
        , NOTIFICATIONS({
            &NOTIFICATION_PROGRAM_FINISH,
            &NOTIFICATION_ERROR_FATAL,
        })
    {
        PA_ADD_OPTION(SETUP_TEXT);
        PA_ADD_STATIC(NEEDS);
        PA_ADD_OPTION(TRAINER_IDS);
        PA_ADD_OPTION(TSV);
        PA_ADD_OPTION(LONGEST_HOURS);
        PA_ADD_OPTION(JAPANESE);
        PA_ADD_OPTION(SLOWER_MS);
        PA_ADD_OPTION(CORRECTION);
        PA_ADD_OPTION(NOTIFICATIONS);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        env.log(PROGRAM_NAME + " build " + PROGRAM_BUILD + " (Ultra Sun and Ultra Moon: Trainer ID RNG, experimental)", COLOR_BLUE);
        TrainerIdSettings settings;
        for (const QString& part : QString::fromStdString(TRAINER_IDS).split(',', Qt::SkipEmptyParts)){
            const std::string pattern = part.trimmed().toStdString();
            if (pattern.empty()){
                continue;
            }
            if (!id_pattern_valid(pattern)){
                throw UserSetupError(env.logger(), "\"" + pattern + "\" is not a trainer ID: it has to be six digits, with a * for any digit.");
            }
            settings.patterns.emplace_back(pattern);
        }
        const QString tsv = QString::fromStdString(TSV).trimmed();
        if (!tsv.isEmpty()){
            bool ok = false;
            settings.tsv = tsv.toInt(&ok);
            if (!ok || settings.tsv < 0 || settings.tsv > 4095){
                throw UserSetupError(env.logger(), "The TSV has to be a number from 0 to 4095, or empty.");
            }
        }
        if (settings.patterns.empty() && settings.tsv < 0){
            throw UserSetupError(env.logger(), "Give a trainer ID or a TSV to look for.");
        }
        settings.japanese = JAPANESE;
        settings.slower_ms = (int)(uint32_t)SLOWER_MS;
        settings.correction = CORRECTION;
        settings.longest_minutes = 60 * (int)(uint32_t)LONGEST_HOURS;

        LumaConsole console(env.logger(), scope, nullptr);
        TrainerIdHunt hunt(console, settings);
        try{
            const std::optional<TrainerId> id = hunt.run();
            if (!id){
                send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, "No such trainer ID comes within the time.");
                return;
            }
            const std::string text = "The trainer ID is next: type your name, touch the key for done, and say yes. Do not go back.";
            env.log(text, COLOR_GREEN);
            send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, text);
            env.log("The program waits at most 60 minutes to see which ID the game gives. You can also stop it.");
            (void)hunt.look_at_the_id(*id, 60);
        }catch (Trouble& trouble){
            throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, trouble.message);
        }
    }

private:
    StaticTextOption SETUP_TEXT;
    StaticTextOption NEEDS{USUM_NEEDS};
    StringOption TRAINER_IDS;
    StringOption TSV;
    SimpleIntegerOption<uint32_t> LONGEST_HOURS;
    BooleanCheckBoxOption JAPANESE;
    SimpleIntegerOption<uint32_t> SLOWER_MS;
    SimpleIntegerOption<int32_t> CORRECTION;
    EventNotificationsOption NOTIFICATIONS;
};

class TrainerIdRng_Descriptor : public ComputerProgramDescriptor{
public:
    TrainerIdRng_Descriptor()
        : ComputerProgramDescriptor(
            "AIPlaysAll:USUMTrainerIdRng",
            USUM_LIST_NAME, "Trainer ID RNG",
            "",
            "At the start of a new game: goes on through the random numbers until the trainer ID that you want is next.",
            PanelQualityStanding::EXPERIMENTAL
        )
    {}
    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override{
        return std::make_unique<TrainerIdRng>();
    }
};


}   //  namespace



void add_usum_rng_programs(std::vector<PanelEntry>& list){
    list.emplace_back(std::make_unique<ShinyRng_Descriptor>());
    list.emplace_back(std::make_unique<TrainerIdRng_Descriptor>());
    list.emplace_back(std::make_unique<UsumStory::RecordMyWalk_Descriptor>());
}

size_t usum_rng_program_count(){
    return 3;
}

std::unique_ptr<UsumRng::Console> make_luma_console(Logger& logger, CancellableScope& scope){
    return std::make_unique<LumaConsole>(logger, scope, nullptr);
}


MemoryTest test_the_memory(Logger& logger, CancellableScope& scope, bool press_home){
    MemoryTest ret;
    LumaConsole console(logger, scope, nullptr);
    Debugger& debugger = console.debugger();
    if (!debugger.connect(scope)){
        ret.lines.emplace_back(debugger.error());
        return ret;
    }
    ret.connected = true;
    const std::string version = debugger.luma_version(scope);
    ret.lines.emplace_back("Debugger of Luma3DS: connected" + (version.empty() ? std::string(".") : ", version " + version + "."));
    const std::vector<Process> processes = debugger.processes(scope);
    ret.lines.emplace_back("Processes: " + std::to_string(processes.size()) + ".");
    try{
        for (std::string& line : look_at_the_game(console, press_home)){
            ret.lines.emplace_back(std::move(line));
        }
        if (debugger.attached()){
            for (std::string& line : UsumStory::look_at_the_story(console)){
                ret.lines.emplace_back(std::move(line));
            }
        }
    }catch (Trouble& trouble){
        ret.lines.emplace_back("Stopped: " + trouble.message);
    }
    if (!debugger.attached()){
        //  (The game can have another name in another region.)
        if (!debugger.error().empty()){
            ret.lines.emplace_back("What went wrong last: " + debugger.error());
        }
        std::string names;
        for (const Process& process : processes){
            names += (names.empty() ? "" : ", ") + process.name;
        }
        ret.lines.emplace_back("The processes on the 3DS: " + names + ".");
    }
    ret.lines.emplace_back(
        debugger.holds_the_game()
            ? "The memory is read only while the game is held."
            : "The memory was read while the game ran (or not at all)."
    );
    return ret;
}


}
}
}

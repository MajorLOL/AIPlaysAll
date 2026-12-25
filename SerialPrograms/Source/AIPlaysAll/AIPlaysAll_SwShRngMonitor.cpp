/*  AIPlaysAll: the RNG of Sword/Shield, watched on a modded Switch
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The program, its checks and its test. Only for a modded Switch; what it
 *  does and where the numbers come from: see AIPlaysAll_SwShRngMonitor.h.
 *
 */

#include <chrono>
#include <cstdio>
#include <QElapsedTimer>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Globals.h"
#include "ComputerPrograms/ComputerProgram.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Pokemon/Pokemon_Xoroshiro128Plus.h"
#include "AIPlaysAll_SysBot.h"
#include "AIPlaysAll_SwShRngMonitor.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace SwShRng{



//  ---------------------------------------------------------------------
//  Without a Switch
//  ---------------------------------------------------------------------

bool title_fits(const std::string& title_id){
    return title_id == SWORD_ID || title_id == SHIELD_ID;
}

bool state_from_bytes(const std::vector<uint8_t>& bytes, State& state){
    if (bytes.size() != MAIN_RNG_SIZE){
        return false;
    }
    State ret;
    for (size_t c = 0; c < 8; c++){
        ret.s0 |= (uint64_t)bytes[c] << (8 * c);
        ret.s1 |= (uint64_t)bytes[8 + c] << (8 * c);
    }
    state = ret;
    return true;
}

std::string state_text(const State& state){
    char text[40];
    std::snprintf(
        text, sizeof(text), "%016llX %016llX",
        (unsigned long long)state.s0, (unsigned long long)state.s1
    );
    return text;
}

bool advances_between(const State& from, const State& to, uint64_t max_advances, uint64_t& advances){
    Pokemon::Xoroshiro128Plus rng(from.s0, from.s1);
    const std::pair<bool, uint64_t> found = rng.advances_to_state(Pokemon::Xoroshiro128PlusState(to.s0, to.s1), max_advances);
    if (!found.first){
        return false;
    }
    advances = found.second;
    return true;
}

State advance(const State& state, uint64_t advances){
    Pokemon::Xoroshiro128Plus rng(state.s0, state.s1);
    for (uint64_t c = 0; c < advances; c++){
        (void)rng.next();
    }
    const Pokemon::Xoroshiro128PlusState next = rng.get_state();
    State ret;
    ret.s0 = next.s0;
    ret.s1 = next.s1;
    return ret;
}

std::string run_checks(){
    std::string failures;
    auto check = [&](bool ok, const char* what){
        if (!ok){
            failures += std::string(what) + "\n";
        }
    };

    check(title_fits(SWORD_ID) && title_fits(SHIELD_ID), "Sword and Shield title IDs");
    check(!title_fits("0100A3D008C5C000") && !title_fits(""), "other title IDs");

    //  Little endian: byte 0 is the lowest byte of s0, byte 8 that of s1.
    std::vector<uint8_t> bytes(16);
    for (size_t c = 0; c < 16; c++){
        bytes[c] = (uint8_t)(c + 1);
    }
    State state;
    check(state_from_bytes(bytes, state), "16 bytes read");
    check(state.s0 == 0x0807060504030201ull && state.s1 == 0x100F0E0D0C0B0A09ull, "little endian");
    check(state_text(state) == "0807060504030201 100F0E0D0C0B0A09", "state as text");
    State untouched;
    check(!state_from_bytes(std::vector<uint8_t>(15), untouched) && untouched.s0 == 0, "15 bytes refused");

    //  Counting advances: none, a few, many, and one that is too far.
    State start;
    start.s0 = 0x1234567890ABCDEFull;
    start.s1 = 0x82A2B175229D6A5Bull;
    uint64_t advances = 99;
    check(advances_between(start, start, 1000, advances) && advances == 0, "0 advances");
    check(advances_between(start, advance(start, 37), 1000, advances) && advances == 37, "37 advances");
    const State far = advance(start, 250000);
    check(advances_between(start, far, 2000000, advances) && advances == 250000, "250000 advances");
    check(!advances_between(start, far, 1000, advances), "further than the limit");
    check(!advances_between(far, start, 1000, advances), "backwards: not found");

    return failures;
}



//  ---------------------------------------------------------------------
//  The program
//  ---------------------------------------------------------------------

namespace{

const char* const ADDRESS_FIELD = "Address of sys-botbase";

//  How far one look may have moved: further means the game was restarted
//  (a new seed). Two million steps take a few milliseconds.
constexpr uint64_t MAX_JUMP = 2000000;

std::string number(uint64_t value){
    std::string digits = std::to_string(value);
    for (int c = (int)digits.size() - 3; c > 0; c -= 3){
        digits.insert((size_t)c, ",");
    }
    return digits;
}


class RngMonitor_Descriptor : public ComputerProgramDescriptor{
public:
    RngMonitor_Descriptor()
        : ComputerProgramDescriptor(
            "AIPlaysAll:SwShRngMonitor",
            Pokemon::STRING_POKEMON + " SwSh",
            "RNG Monitor (modded Switch only)",
            "",
            "Only for a modded Switch (custom firmware with sys-botbase): shows the RNG state of Sword/Shield and "
            "counts its advances live, read from the game's memory. Not needed without a modded Switch.",
            PanelQualityStanding::EXPERIMENTAL
        )
    {}
    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override;
};


class RngMonitor : public ComputerProgramInstance{
public:
    RngMonitor()
        : SETUP_TEXT(
            "<b><font color=\"red\">Only for a modded Switch.</font></b> This program needs a Switch with custom "
            "firmware that runs <a href=\"https://github.com/PokemonAutomation/sys-botbase-cpp\">sys-botbase 3</a> "
            "(a separate project, GPL-3.0). Most Switches are not modded: then you do not need this. Without a mod, the "
            "Seed Finder in the list above finds the RNG from the picture of the capture card.<br>"
            "<b>What it does:</b> it reads the state of the game's RNG (the one the overworld encounters use) a few "
            "times a second and logs how many advances went by: since the start, and in the last moment (what one "
            "action takes, such as closing and opening the menu). With a target, it says how far there is to go and "
            "stops when the target is reached. Only memory is read: nothing is written to the game and no button is "
            "pressed.<br>"
            "<b>What it does not do:</b> predict the encounters themselves. For that, use owoow first "
            "(<a href=\"https://github.com/LegoFigure11/owoow\">github.com/LegoFigure11/owoow</a>), disconnect it "
            "(sys-botbase 3 talks to one program at a time), type here its target advance, minus the advances that "
            "it already counted (Adv.), and start this program right away: it does not count what went by in "
            "between.<br>"
            "<b>What it needs:</b> the Switch and this computer on the same network, and Sword or Shield 1.3.2 "
            "running past its title screen.<br>"
            "<b>Experimental:</b> not tried on a Switch yet. Tell us how it goes."
        )
        , ADDRESS(
            false,
            "<b>Address of sys-botbase (optional):</b><br>The Switch's IP address, with the port if it is not "
            "6000 (System Settings, Internet, shows the IP address). Empty: the address of the modded Switch that the "
            "setup asks for (Settings, \"Open the setup\").",
            LockMode::LOCK_WHILE_RUNNING,
            "", "192.168.1.90:6000"
        )
        , INTERVAL(
            "<b>Look every (ms):</b><br>owoow looks about every 500 ms. Shorter shows smaller steps, but asks the "
            "Switch more often.",
            LockMode::LOCK_WHILE_RUNNING,
            500, 100, 5000
        )
        , TARGET(
            "<b>Target advance (0: none):</b><br>Counted from the moment the program starts. The program stops "
            "when it is reached or passed, and warns when it is close.",
            LockMode::LOCK_WHILE_RUNNING,
            0, 0, 1000000000
        )
        , WARN_BEFORE(
            "<b>Warn this many advances before the target:</b>",
            LockMode::LOCK_WHILE_RUNNING,
            200, 0, 1000000
        )
    {
        PA_ADD_OPTION(SETUP_TEXT);
        PA_ADD_OPTION(ADDRESS);
        PA_ADD_OPTION(INTERVAL);
        PA_ADD_OPTION(TARGET);
        PA_ADD_OPTION(WARN_BEFORE);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        env.log(
            PROGRAM_NAME + " build " + PROGRAM_BUILD + " (Sword/Shield: RNG Monitor, modded Switch only, experimental)",
            COLOR_BLUE
        );

        std::string host;
        uint16_t port = 6000;
        SysBot::resolve_address(env.logger(), ADDRESS, ADDRESS_FIELD, host, port);

        SysBot::Connection bot(env.logger(), scope);
        env.log("Connecting to sys-botbase at " + host + ":" + std::to_string(port) + "...");
        bot.connect(host, port);
        env.log("sys-botbase " + bot.ask("getVersion") + ".");

        const std::string title = bot.title_id();
        if (title.empty() || title == "0000000000000000"){
            throw UserSetupError(env.logger(), "No game is running on the Switch: start Pokemon Sword or Shield first.");
        }
        if (!title_fits(title)){
            throw UserSetupError(
                env.logger(),
                "The game on the Switch is " + title + ", not Pokemon Sword (" + SWORD_ID + ") or Shield (" + SHIELD_ID + ")."
            );
        }
        const std::string version = bot.game_version();
        if (version != KNOWN_VERSION){
            env.log(
                "Version " + version + " of the game: the place of the RNG is known for " + KNOWN_VERSION +
                ". Update the game if the numbers below make no sense.",
                COLOR_ORANGE
            );
        }else{
            env.log(std::string(title == SWORD_ID ? "Sword " : "Shield ") + version + ".");
        }

        const State start = read_state(bot);
        if (start.s0 == 0 && start.s1 == 0){
            throw OperationFailedException(
                ErrorReportMode::NO_ERROR_REPORT,
                "The RNG state reads as zero. Is the game past its title screen, in the overworld?"
            );
        }
        env.log("RNG state at the start: " + state_text(start) + " (advance 0).", COLOR_BLUE);

        const uint64_t target = (uint64_t)TARGET;
        const uint64_t warn_before = (uint64_t)WARN_BEFORE;
        if (target != 0){
            env.log("Target: advance " + number(target) + ".", COLOR_BLUE);
        }
        bool warned = false;

        State last = start;
        uint64_t total = 0;
        QElapsedTimer since_change;
        since_change.start();
        while (true){
            scope.wait_for(std::chrono::milliseconds((uint32_t)INTERVAL));
            scope.throw_if_cancelled();

            const State now = read_state(bot);
            if (now == last){
                continue;
            }
            uint64_t step = 0;
            if (!advances_between(last, now, MAX_JUMP, step)){
                env.log(
                    "The RNG moved more than " + number(MAX_JUMP) + " advances at once, or was set anew (the game was "
                    "restarted?). Counting again from 0 at " + state_text(now) + ".",
                    COLOR_ORANGE
                );
                last = now;
                total = 0;
                warned = false;
                since_change.restart();
                continue;
            }
            total += step;
            const qint64 ms = since_change.restart();
            last = now;

            std::string line = "Advance " + number(total) + " (+" + number(step) + " in " + std::to_string(ms) + " ms)";
            if (target != 0 && total < target){
                line += ", " + number(target - total) + " to go";
            }
            env.log(line + ".");

            if (target == 0){
                continue;
            }
            if (total == target){
                env.log("Target reached: advance " + number(target) + ". State " + state_text(now) + ".", COLOR_GREEN);
                return;
            }
            if (total > target){
                env.log(
                    "Target passed by " + number(total - target) + " (advance " + number(total) + "). Find a later "
                    "target in your RNG tool and start again.",
                    COLOR_RED
                );
                return;
            }
            if (!warned && target - total <= warn_before){
                warned = true;
                env.log("Close: " + number(target - total) + " advances to go.", COLOR_PURPLE);
            }
        }
    }

private:
    static State read_state(SysBot::Connection& bot){
        State state;
        if (!state_from_bytes(bot.peek_heap(MAIN_RNG_OFFSET, MAIN_RNG_SIZE), state)){
            throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, "The RNG state could not be read.");
        }
        return state;
    }

private:
    StaticTextOption SETUP_TEXT;
    StringOption ADDRESS;
    SimpleIntegerOption<uint32_t> INTERVAL;
    SimpleIntegerOption<uint64_t> TARGET;
    SimpleIntegerOption<uint64_t> WARN_BEFORE;
};

std::unique_ptr<ComputerProgramInstance> RngMonitor_Descriptor::make_instance() const{
    return std::make_unique<RngMonitor>();
}

}


std::unique_ptr<PanelDescriptor> make_RngMonitor(){
    return std::make_unique<RngMonitor_Descriptor>();
}



namespace{

class Test_SwShRngMonitor : public UnitTest{
public:
    Test_SwShRngMonitor()
        : UnitTest("AIPlaysAll::SwShRng - reading the RNG state of Sword/Shield and counting its advances")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::string failures = run_checks();
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_SwShRngMonitor(UnitTestDatabase& database){
    database.add<Test_SwShRngMonitor>();
}



}
}
}

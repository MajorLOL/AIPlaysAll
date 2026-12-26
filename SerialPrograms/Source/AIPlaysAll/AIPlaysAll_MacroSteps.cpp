/*  AIPlaysAll Macro Steps
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <cmath>
#include <map>
#include <set>
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "AIPlaysAll_MacroSteps.h"

namespace PokemonAutomation{
namespace AIPlaysAll{



namespace{

const EnumDropdownDatabase<MacroStepAction>& action_database(){
    static const EnumDropdownDatabase<MacroStepAction> database({
        {MacroStepAction::PLAY,     "play",     "Play the macro"},
        {MacroStepAction::WAIT,     "wait",     "Wait for the picture"},
        {MacroStepAction::IF_SEEN,  "if-seen",  "If the picture is on the screen"},
        {MacroStepAction::STOP,     "stop",     "Stop if the picture is on the screen"},
        {MacroStepAction::PAUSE,    "pause",    "Wait these seconds"},
    });
    return database;
}

std::string quoted(const std::string& name){
    return "\"" + name + "\"";
}
//  With one decimal: 10.4% is not "at most 10%". "up": of a picture that was
//  not seen, so that it never reads as the same number as what is allowed.
std::string percent(double part, bool up){
    return tostr_fixed(up ? std::ceil(part * 1000 - 0.001) / 10 : part * 100, 1) + "%";
}

//  The name without the spaces around it: a space typed by accident is not
//  another macro (macro_file_name() drops them as well).
std::string trimmed(const std::string& name){
    const size_t first = name.find_first_not_of(' ');
    if (first == std::string::npos){
        return "";
    }
    return name.substr(first, name.find_last_not_of(' ') - first + 1);
}

}


std::vector<std::string> MacroStep::macros() const{
    std::vector<std::string> ret;
    //  Not of a cell that the choice does not use: an earlier choice may have
    //  left a name there.
    const bool either = action == MacroStepAction::WAIT || action == MacroStepAction::IF_SEEN;
    if ((either || action == MacroStepAction::PLAY) && !macro.empty()){
        ret.emplace_back(macro);
    }
    if (either && !otherwise.empty()){
        ret.emplace_back(otherwise);
    }
    return ret;
}


MacroStepRow::~MacroStepRow(){
    action.remove_listener(*this);
}
MacroStepRow::MacroStepRow(EditableTableOption& parent_table)
    : EditableTableRow(parent_table)
    , action(action_database(), LockMode::LOCK_WHILE_RUNNING, MacroStepAction::PLAY)
    , picture(false, LockMode::LOCK_WHILE_RUNNING, "", "")
    , seconds(LockMode::LOCK_WHILE_RUNNING, 5, 0, 86400)
    , macro(false, LockMode::LOCK_WHILE_RUNNING, "", "")
    , otherwise(false, LockMode::LOCK_WHILE_RUNNING, "", "")
{
    PA_ADD_OPTION(action);
    PA_ADD_OPTION(picture);
    PA_ADD_OPTION(seconds);
    PA_ADD_OPTION(macro);
    PA_ADD_OPTION(otherwise);

    MacroStepRow::on_config_value_changed(this);
    action.add_listener(*this);
}
void MacroStepRow::on_config_value_changed(void*){
    const MacroStepAction choice = action;
    const bool plays = choice == MacroStepAction::PLAY;
    const bool pauses = choice == MacroStepAction::PAUSE;
    const bool either = choice == MacroStepAction::WAIT || choice == MacroStepAction::IF_SEEN;
    const auto show = [](ConfigOption& cell, bool used){
        cell.set_visibility(used ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
    };
    show(picture, !plays && !pauses);
    show(seconds, !plays);
    show(macro, plays || either);
    show(otherwise, either);
}
std::unique_ptr<EditableTableRow> MacroStepRow::clone() const{
    std::unique_ptr<MacroStepRow> ret(new MacroStepRow(parent()));
    ret->action.set(action);
    ret->picture.set(picture);
    ret->seconds.set(seconds);
    ret->macro.set(macro);
    ret->otherwise.set(otherwise);
    return ret;
}
MacroStep MacroStepRow::snapshot() const{
    MacroStep step;
    step.action = action;
    step.picture = trimmed(picture);
    step.seconds = seconds;
    step.macro = trimmed(macro);
    step.otherwise = trimmed(otherwise);
    return step;
}
void MacroStepRow::set(const MacroStep& step){
    action.set(step.action);
    picture.set(step.picture);
    seconds.set(step.seconds);
    macro.set(step.macro);
    otherwise.set(step.otherwise);
}


MacroStepTable::MacroStepTable()
    : EditableTableOption_t<MacroStepRow>(
        "<b>Steps with pictures:</b><br>"
        "For \"Play the steps with pictures\": a round does these rows from top to bottom.<br>"
        "<b>Picture</b>: the name that was in \"Name of the macro\" when you pressed Start with "
        "\"Save the screen as the goal\". Give each picture a name of its own. If you saved it with a box, only that part "
        "of the screen counts. How much may differ is the percentage above, for every picture.<br>"
        "<b>Seconds</b>: how long to look for the picture at most. 0: look once; \"Wait for the picture\" then waits as "
        "long as it takes.<br>"
        "<b>Macro</b>: what to play. In a row with a picture it plays once the picture is on the screen, and the cell may "
        "stay empty.<br>"
        "<b>Otherwise</b>: what to play when the picture was not there in time. If it is empty, \"Wait for the "
        "picture\" stops the program with an error, and \"If the picture is on the screen\" goes on with the next row.<br>"
        "After a macro the program waits a moment before it looks (a quarter of a second, longer for Remote Play and an "
        "iPhone). If the old screen can still be there by then, put \"Wait these seconds\" in between.",
        LockMode::LOCK_WHILE_RUNNING,
        true,
        50,     //  Folded from this many rows on.
        make_defaults()
    )
{}
std::vector<std::unique_ptr<EditableTableRow>> MacroStepTable::make_defaults(){
    std::vector<std::unique_ptr<EditableTableRow>> ret;
    std::unique_ptr<MacroStepRow> row(new MacroStepRow(*this));
    row->macro.set("My macro");
    ret.emplace_back(std::move(row));
    return ret;
}
std::vector<std::string> MacroStepTable::make_header() const{
    return {"What to do", "Picture (name)", "Seconds", "Macro (name)", "Otherwise"};
}
std::vector<MacroStep> MacroStepTable::steps() const{
    return snapshot<MacroStep>();
}
void MacroStepTable::set_steps(const std::vector<MacroStep>& steps){
    //  All at once, as Load Table does.
    JsonArray rows;
    for (const MacroStep& step : steps){
        MacroStepRow row(*this);
        row.set(step);
        rows.push_back(row.to_json());
    }
    load_json(JsonValue(std::move(rows)));
}


std::string macro_steps_problem(
    const std::vector<MacroStep>& steps,
    const std::function<bool(const std::string& name)>& has_macro,
    const std::function<bool(const std::string& name)>& has_picture
){
    if (steps.empty()){
        return "The table \"Steps with pictures\" has no rows.";
    }
    for (size_t c = 0; c < steps.size(); c++){
        const MacroStep& step = steps[c];
        const std::string row = "Step " + std::to_string(c + 1) + ": ";
        if (step.looks()){
            if (step.picture.empty()){
                return row + "fill in the name of the picture.";
            }
            if (!has_picture(step.picture)){
                return row + "there is no picture " + quoted(step.picture) +
                    ". Fill in that name at \"Name of the macro\", pick \"Save the screen as the goal\" and press "
                    "Start while the screen shows it.";
            }
        }
        const std::vector<std::string> macros = step.macros();
        if (macros.empty() && step.action == MacroStepAction::PLAY){
            return row + "fill in the name of the macro.";
        }
        if (macros.empty() && step.action == MacroStepAction::IF_SEEN){
            return row + "fill in what to play when the picture is on the screen, or when it is not.";
        }
        for (const std::string& macro : macros){
            if (!has_macro(macro)){
                return row + "there is no macro " + quoted(macro) + ". Record it first.";
            }
        }
        if (step.action == MacroStepAction::WAIT && step.seconds == 0 && !step.otherwise.empty()){
            return row + "with 0 seconds \"Wait for the picture\" waits as long as it takes, so " +
                quoted(step.otherwise) + " would never play. Fill in the seconds, or empty Otherwise.";
        }
    }
    return "";
}


MacroStepsEnd run_macro_steps(
    const std::vector<MacroStep>& steps, MacroStepsHost& host, std::string& why
){
    why.clear();
    for (size_t c = 0; c < steps.size(); c++){
        const MacroStep& step = steps[c];
        const std::string row = "Step " + std::to_string(c + 1) + ": ";
        if (step.action == MacroStepAction::PLAY){
            host.log(row + "playing " + quoted(step.macro) + ".");
            host.play(step.macro);
            continue;
        }
        if (step.action == MacroStepAction::PAUSE){
            host.log(row + "waiting " + std::to_string(step.seconds) + " s.");
            host.pause(step.seconds);
            continue;
        }

        const bool wait = step.action == MacroStepAction::WAIT;
        const bool until_stop = wait && step.seconds == 0;
        if (wait){
            host.log(
                row + "waiting for " + quoted(step.picture) +
                (until_stop ? std::string(".") : ", " + std::to_string(step.seconds) + " s at most.")
            );
        }
        const MacroStepsHost::Look look = host.look(step.picture, step.seconds, until_stop);
        const std::string what = look.seen
            ? row + quoted(step.picture) + " is on the screen (" + percent(look.difference, false) + " differs)"
            : row + quoted(step.picture) + " is not on the screen (at best " + percent(look.difference, true) + " differed)";

        if (look.seen && step.action == MacroStepAction::STOP){
            why = what + ".";
            return MacroStepsEnd::STOP_SEEN;
        }
        if (!look.seen && wait && step.otherwise.empty()){
            why = what + ".";
            return MacroStepsEnd::NOT_SEEN;
        }
        //  STOP plays nothing (see macros()).
        const std::string macro = step.action == MacroStepAction::STOP
            ? std::string()
            : look.seen ? step.macro : step.otherwise;
        if (macro.empty()){
            host.log(what + ": going on.");
            continue;
        }
        host.log(what + ": playing " + quoted(macro) + ".");
        host.play(macro);
    }
    return MacroStepsEnd::ROUND_OVER;
}



//  ---------------------------------------------------------------------
//  Tests
//  ---------------------------------------------------------------------

namespace{

//  A console of which the test says what is on the screen.
class ScriptedHost : public MacroStepsHost{
public:
    std::set<std::string> on_screen;
    //  A macro that brings a picture on the screen.
    std::map<std::string, std::string> brings;
    //  What was done, in order: "play A", "pause 2", "look X 5", "look X stop".
    std::string done;
    std::vector<std::string> lines;

    virtual void play(const std::string& macro) override{
        add("play " + macro);
        auto iter = brings.find(macro);
        if (iter != brings.end()){
            on_screen.insert(iter->second);
        }
    }
    virtual void pause(uint32_t seconds) override{
        add("pause " + std::to_string(seconds));
    }
    virtual Look look(const std::string& picture, uint32_t seconds, bool until_stop) override{
        add("look " + picture + " " + (until_stop ? std::string("stop") : std::to_string(seconds)));
        Look ret;
        ret.seen = on_screen.find(picture) != on_screen.end();
        ret.difference = ret.seen ? 0.04 : 0.624;
        return ret;
    }
    virtual void log(const std::string& line) override{
        lines.emplace_back(line);
    }

private:
    void add(const std::string& what){
        done += (done.empty() ? "" : ", ") + what;
    }
};

class Test_MacroSteps : public UnitTest{
public:
    Test_MacroSteps()
        : UnitTest("AIPlaysAll::MacroSteps - a macro that looks at the screen")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        const MacroStep play{MacroStepAction::PLAY, "", 5, "Walk", ""};
        const MacroStep wait{MacroStepAction::WAIT, "Battle", 20, "Fight", "Run"};
        const MacroStep wait_only{MacroStepAction::WAIT, "Battle", 0, "", ""};
        const MacroStep if_seen{MacroStepAction::IF_SEEN, "Low HP", 0, "Heal", ""};
        const MacroStep if_not{MacroStepAction::IF_SEEN, "Low HP", 0, "", "Fight"};
        const MacroStep stop{MacroStepAction::STOP, "Shiny", 1, "Walk", "Fight"};
        const MacroStep pause{MacroStepAction::PAUSE, "Shiny", 2, "Walk", "Fight"};
        std::string why;

        {
            ScriptedHost host;
            host.on_screen = {"Battle", "Low HP"};
            const MacroStepsEnd end = run_macro_steps({play, wait, if_seen, pause, stop}, host, why);
            check(end == MacroStepsEnd::ROUND_OVER, "a round to its end");
            check(why.empty(), "no reason needed at the end of a round");
            check(
                host.done == "play Walk, look Battle 20, play Fight, look Low HP 0, play Heal, pause 2, look Shiny 1",
                "seen: " + host.done
            );
            check(
                host.lines.size() == 6 &&
                host.lines[2] == "Step 2: \"Battle\" is on the screen (4.0% differs): playing \"Fight\"." &&
                host.lines[5] == "Step 5: \"Shiny\" is not on the screen (at best 62.4% differed): going on.",
                "the log says what was seen and what follows"
            );
        }
        {
            ScriptedHost host;
            const MacroStepsEnd end = run_macro_steps({wait, if_seen, if_not}, host, why);
            check(end == MacroStepsEnd::ROUND_OVER, "nothing seen, and other macros for it");
            check(
                host.done == "look Battle 20, play Run, look Low HP 0, look Low HP 0, play Fight",
                "not seen: " + host.done
            );
        }
        {
            //  A step sees what an earlier step brought.
            ScriptedHost host;
            host.brings["Walk"] = "Battle";
            const MacroStepsEnd end = run_macro_steps({play, wait}, host, why);
            check(end == MacroStepsEnd::ROUND_OVER && host.done == "play Walk, look Battle 20, play Fight", "in order: " + host.done);
        }
        {
            ScriptedHost host;
            const MacroStepsEnd end = run_macro_steps({wait_only, play}, host, why);
            check(end == MacroStepsEnd::NOT_SEEN, "a wait without another macro ends the round");
            check(host.done == "look Battle stop", "0 seconds: as long as it takes: " + host.done);
            check(why == "Step 1: \"Battle\" is not on the screen (at best 62.4% differed).", "why: " + why);
            host.done.clear();
            host.on_screen = {"Battle"};
            check(
                run_macro_steps({wait_only, play}, host, why) == MacroStepsEnd::ROUND_OVER &&
                host.done == "look Battle stop, play Walk",
                "a wait without macros goes on once it is seen: " + host.done
            );
        }
        {
            ScriptedHost host;
            host.on_screen = {"Shiny"};
            const MacroStepsEnd end = run_macro_steps({play, stop, play}, host, why);
            check(end == MacroStepsEnd::STOP_SEEN && host.done == "play Walk, look Shiny 1", "stop: " + host.done);
            check(why == "Step 2: \"Shiny\" is on the screen (4.0% differs).", "why it stopped: " + why);
        }

        const auto there = [](const std::string&){ return true; };
        const auto problem = [&](const MacroStep& step){
            return macro_steps_problem(
                {play, step},
                [](const std::string& name){ return name != "Gone"; },
                [](const std::string& name){ return name != "Gone"; }
            );
        };
        check(!macro_steps_problem({}, there, there).empty(), "no rows");
        check(macro_steps_problem({play, wait, wait_only, if_seen, if_not, stop, pause}, there, there).empty(), "good rows");
        check(problem({MacroStepAction::PLAY, "", 0, "", ""}).find("Step 2: fill in the name of the macro") == 0, "no macro");
        check(problem({MacroStepAction::PLAY, "", 0, "Gone", ""}).find("no macro \"Gone\"") != std::string::npos, "a macro that is not there");
        check(problem({MacroStepAction::PLAY, "Gone", 0, "Walk", "Gone"}).empty(), "cells that Play does not use");
        check(problem({MacroStepAction::WAIT, "", 0, "Walk", ""}).find("Step 2: fill in the name of the picture") == 0, "no picture");
        check(problem({MacroStepAction::WAIT, "Gone", 0, "Walk", ""}).find("no picture \"Gone\"") != std::string::npos, "a picture that is not there");
        check(!problem({MacroStepAction::WAIT, "Battle", 0, "Walk", "Fight"}).empty(), "a macro that can never play");
        check(problem({MacroStepAction::PAUSE, "Gone", 0, "Gone", "Gone"}).empty(), "cells that a pause does not use");
        check(problem({MacroStepAction::WAIT, "Battle", 5, "Walk", "Gone"}).find("no macro \"Gone\"") != std::string::npos, "the other macro is not there");
        check(!problem({MacroStepAction::IF_SEEN, "Battle", 0, "", ""}).empty(), "an if that does nothing");
        check(problem({MacroStepAction::STOP, "Battle", 0, "Gone", "Gone"}).empty(), "cells that Stop does not use");

        {
            //  The table: to a file and back, and a copy.
            MacroStepTable table;
            check(table.steps().size() == 1 && table.steps()[0].macro == "My macro", "the first row");
            check(table.make_header().size() == MacroStepRow(table).make_cells().size(), "a header for each cell");
            std::unique_ptr<MacroStepRow> row(new MacroStepRow(table));
            row->action.set(MacroStepAction::IF_SEEN);
            row->picture.set(" Low HP ");
            row->seconds.set(0);
            row->macro.set("Heal");
            row->otherwise.set("Fight");
            const auto shown = [&]{
                std::string cells;
                for (ConfigOption* cell : row->make_cells()){
                    cells += cell->visibility() == ConfigOptionState::ENABLED ? "x" : "-";
                }
                return cells;
            };
            check(shown() == "xxxxx", "the cells of an if: " + shown());
            row->action.set(MacroStepAction::PLAY);
            check(shown() == "x--x-", "the cells of a play: " + shown());
            row->action.set(MacroStepAction::STOP);
            check(shown() == "xxx--", "the cells of a stop: " + shown());
            row->action.set(MacroStepAction::PAUSE);
            check(shown() == "x-x--", "the cells of a pause: " + shown());
            row->action.set(MacroStepAction::IF_SEEN);

            table.append_row(std::move(row));
            table.clone_row(*table.current_refs()[1]);
            MacroStepTable other;
            other.load_json(table.to_json());
            const std::vector<MacroStep> steps = other.steps();
            check(steps.size() == 3, "the table to a file and back, with a copied row");
            for (size_t c = 1; c < steps.size(); c++){
                check(
                    steps[c].action == MacroStepAction::IF_SEEN && steps[c].picture == "Low HP" &&
                    steps[c].seconds == 0 && steps[c].macro == "Heal" && steps[c].otherwise == "Fight",
                    "the cells of row " + std::to_string(c + 1)
                );
            }
        }

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_MacroSteps(UnitTestDatabase& database){
    database.add<Test_MacroSteps>();
}



}
}

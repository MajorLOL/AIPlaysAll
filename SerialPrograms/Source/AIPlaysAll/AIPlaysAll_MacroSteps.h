/*  AIPlaysAll Macro Steps
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A macro that looks at the screen: the table "Steps with pictures" of the
 *  program Macro (AIPlaysAll_Macro.h). Each row does one thing:
 *
 *    - Play the macro.
 *    - Wait for the picture: play a macro as soon as it is on the screen (or
 *      just go on), and another one when it did not come in time.
 *    - If the picture is on the screen: the same, but going on is fine when
 *      it is not.
 *    - Stop if the picture is on the screen.
 *    - Wait these seconds.
 *
 *  The pictures are the goal pictures of the program Macro, each saved under
 *  a name of its own.
 *
 *  This file has the table and what a row means, without a console: the
 *  program plays and looks (MacroStepsHost), and so does a script in the
 *  tests.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_MacroSteps_H
#define PokemonAutomation_AIPlaysAll_MacroSteps_H

#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "Common/Cpp/Options/EditableTableOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


enum class MacroStepAction{
    PLAY,
    WAIT,
    IF_SEEN,
    STOP,
    PAUSE,
};

//  One row, as it was when the program started.
struct MacroStep{
    MacroStepAction action = MacroStepAction::PLAY;
    //  The name of the picture.
    std::string picture;
    //  How long to look for it. 0: look once; for WAIT as long as it takes.
    //  For PAUSE how long to wait.
    uint32_t seconds = 0;
    //  The macro to play (PLAY), or to play when the picture is seen.
    std::string macro;
    //  The macro to play when it is not seen.
    std::string otherwise;

    bool looks() const{
        return action == MacroStepAction::WAIT || action == MacroStepAction::IF_SEEN || action == MacroStepAction::STOP;
    }
    //  The macros this row can play.
    std::vector<std::string> macros() const;
};


class MacroStepRow : public EditableTableRow, private ConfigOption::Listener{
public:
    ~MacroStepRow();
    explicit MacroStepRow(EditableTableOption& parent_table);
    virtual std::unique_ptr<EditableTableRow> clone() const override;
    MacroStep snapshot() const;
    void set(const MacroStep& step);
    //  Only the cells that the choice uses show.
    virtual void on_config_value_changed(void* object) override;

    EnumDropdownCell<MacroStepAction> action;
    StringCell picture;
    SimpleIntegerCell<uint32_t> seconds;
    StringCell macro;
    StringCell otherwise;
};

class MacroStepTable : public EditableTableOption_t<MacroStepRow>{
public:
    MacroStepTable();
    virtual std::vector<std::string> make_header() const override;

    std::vector<MacroStep> steps() const;
    //  These rows in place of the ones that are there.
    void set_steps(const std::vector<MacroStep>& steps);

private:
    std::vector<std::unique_ptr<EditableTableRow>> make_defaults();
};


//  What is wrong with the steps, before the first press: "Step 2: ...".
//  Empty when nothing is. The two functions say if a macro and a picture of
//  that name are there.
std::string macro_steps_problem(
    const std::vector<MacroStep>& steps,
    const std::function<bool(const std::string& name)>& has_macro,
    const std::function<bool(const std::string& name)>& has_picture
);


//  What the steps need of the console.
class MacroStepsHost{
public:
    virtual ~MacroStepsHost() = default;

    //  Plays the macro to its end.
    virtual void play(const std::string& macro) = 0;
    virtual void pause(uint32_t seconds) = 0;

    struct Look{
        bool seen = false;
        //  The least that the screen differed from the picture, 0 to 1.
        double difference = 1.0;
    };
    //  Looks until the picture is on the screen, for "seconds" at most (0:
    //  once). With "until_stop" it looks as long as it takes.
    virtual Look look(const std::string& picture, uint32_t seconds, bool until_stop) = 0;

    virtual void log(const std::string& line) = 0;
};

enum class MacroStepsEnd{
    ROUND_OVER,     //  The last row was done.
    STOP_SEEN,      //  A row "Stop if ..." saw its picture.
    NOT_SEEN,       //  A row "Wait for ..." did not, and has no other macro.
};

//  Does the rows once, from top to bottom. "why" says what happened for the
//  last two ends.
MacroStepsEnd run_macro_steps(
    const std::vector<MacroStep>& steps, MacroStepsHost& host, std::string& why
);


void add_tests_MacroSteps(UnitTestDatabase& database);



}
}
#endif

/*  AIPlaysAll Macro Share Panel
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The two buttons "Make a file to share" and "Add a macro from a file" on the
 *  page of the program Macro, and their panels in the main window. What is in
 *  the file, and what is allowed in it: AIPlaysAll_MacroShare.h.
 *
 *  Before a file is made, the panel shows the macros and the pictures that go
 *  into it: only the part of each picture that counts. Before one is added,
 *  it shows who made it, what it presses and the pictures. The buttons are
 *  off while a program runs. The page of the iPhone does not have them: its
 *  macros are what was typed on a keyboard.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_MacroSharePanel_H
#define PokemonAutomation_AIPlaysAll_MacroSharePanel_H

#include <atomic>
#include <functional>
#include <QString>
#include "Common/Cpp/Options/ConfigOption.h"
#include "ClaudePlays/ClaudePlays_Games.h"
#include "AIPlaysAll_MacroShare.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//  An option that holds nothing: its widget has the buttons.
class MacroShareOption : public UiState<MacroShareOption, ConfigOption>{
public:
    //  "read": the settings of the page as they are now, with the table in
    //  "steps" whatever is chosen. "fill_in": the page gets these.
    MacroShareOption(
        ClaudePlays::GameId game,
        std::function<MacroPage()> read, std::function<void(const MacroPage&)> fill_in
    );

    virtual void report_program_state(bool program_is_running) override;

    const ClaudePlays::GameId game;
    const std::function<MacroPage()> read;
    const std::function<void(const MacroPage&)> fill_in;
    bool running() const{
        return m_running;
    }

private:
    std::atomic<bool> m_running;
};


//  The check of the two panels, without files of the user, for the test of the
//  setup: how many checks failed. "folder": where pictures of the panels go
//  (empty: nowhere).
int run_macro_share_panel_check(const QString& folder, QString& log);


}
}
#endif

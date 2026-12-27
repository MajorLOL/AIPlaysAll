/*  AIPlaysAll AI Plays: a console that is an emulator
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the controller of an mGBA (the one that is built into the program, or
 *  a separate one with bridge.lua) can do besides pressing buttons, for the
 *  PlayConsole of a session (ClaudePlays_AnyGame.h):
 *
 *  -   the memory of the game (GameBus);
 *
 *  -   the game stands still while the AI thinks, and goes on with the next
 *      buttons;
 *
 *  -   the game is kept as it is now, to put it back later: save states in a
 *      folder of their own among the temporary files, which goes when the
 *      session ends. The player's own save states are left alone. What the game
 *      itself saved goes back with it.
 *
 *  Every call here wants the commands of the controller to be through
 *  (wait_for_all_requests()): the caller does that, in its own context.
 *
 *  No Qt in this header.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_Emulator_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_Emulator_H

#include <stddef.h>
#include <array>
#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include "Common/Cpp/Time.h"
#include "ClaudePlays_AnyGame.h"
#include "ClaudePlays_Expert.h"

namespace PokemonAutomation{

class UnitTestDatabase;

namespace NintendoSwitch{
    class ProController;
    class ProController_MgbaLink;
}

namespace AIPlaysAll{
namespace ClaudePlays{


class EmulatorSide{
public:
    //  Null: the controller is not one of an mGBA.
    static std::unique_ptr<EmulatorSide> of(NintendoSwitch::ProController& controller);

    explicit EmulatorSide(NintendoSwitch::ProController_MgbaLink& controller);
    ~EmulatorSide();
    EmulatorSide(const EmulatorSide&) = delete;
    void operator=(const EmulatorSide&) = delete;

    GameBus& bus(){ return *m_bus; }

    //  PlayConsole::stand_still() and run_on().
    bool stand_still();
    void run_on();
    bool is_standing_still() const;
    //  The video shows the emulator's picture a moment later: once the game
    //  stands still, its last frame is there for sure after this long. (Zero:
    //  now, or the game does not stand still.)
    std::chrono::milliseconds picture_in() const;

    //  PlayConsole::can_go_back(), keep_place() and go_back(). A separate mGBA
    //  can do it when it writes its files on this computer: tried once.
    bool can_go_back();
    bool keep_place(size_t slot);
    //  "run_a_moment": lets the game run on for two or three frames and waits
    //  for that. (A save state has no picture: the game has to draw one. It is
    //  put back once more after that, so what the program reads is the place as
    //  it was kept.)
    bool go_back(size_t slot, const std::function<void()>& run_a_moment);

private:
    class Bus;

    std::string file_of(size_t slot);

    NintendoSwitch::ProController_MgbaLink& m_controller;
    const std::unique_ptr<GameBus> m_bus;
    WallClock m_still_since;
    //  Where the places are kept. Empty: nothing was kept yet.
    std::string m_folder;
    std::array<bool, PlayConsole::PLACES> m_kept{};
    //  Whether an mGBA can write a save state where this program finds it.
    enum class Places{ NOT_TRIED, WORK, DO_NOT_WORK } m_places = Places::NOT_TRIED;
};


void add_tests_Emulator(UnitTestDatabase& database);


}
}
}
#endif

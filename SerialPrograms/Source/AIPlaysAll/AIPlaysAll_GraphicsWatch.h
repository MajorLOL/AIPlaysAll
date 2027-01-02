/*  AIPlaysAll Graphics Watch
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The graphics card of this computer goes away while a program runs: its
 *  driver stops, or the card comes loose or gets too hot. Windows goes on with
 *  a picture of its own or none, and a program went on without a word, or
 *  stopped later with an error that says nothing of the card.
 *
 *  While a program runs, this asks Windows every 2 seconds if the card is
 *  still there:
 *
 *    - it is back soon: a driver that is installed, or that starts again by
 *      itself. The program goes on, and the log says what happened;
 *    - the screen is on another card now (a laptop that turns its fast card
 *      off): the program goes on, and that card is the one to look at;
 *    - it stays away for 2 minutes: the program stops with an error that says
 *      what to do.
 *
 *  Only asked: nothing is drawn, and no driver is loaded for it. Over Remote
 *  Desktop nothing is known of the card. Windows only; elsewhere this does
 *  nothing.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_GraphicsWatch_H
#define PokemonAutomation_AIPlaysAll_GraphicsWatch_H

#include <stdint.h>
#include <exception>
#include <functional>
#include <string>
#include <vector>
#include "Common/Cpp/Time.h"
#include "Common/Cpp/Concurrency/AsyncTask.h"
#include "Common/Cpp/Concurrency/ConditionVariable.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"

namespace PokemonAutomation{

class CancellableScope;
class Logger;

namespace AIPlaysAll{


struct GraphicsCard{
    std::string name;
    uint32_t vendor = 0;
    uint32_t device = 0;
    uint64_t start = 0;     //  Another number each time its driver starts.
    bool real = false;      //  Not the one that Windows draws with by itself.
    bool screen = false;    //  A screen is connected to it.
};
struct GraphicsCards{
    bool known = false;     //  False: it cannot be said now (Remote Desktop).
    std::vector<GraphicsCard> cards;    //  The one of the main screen first.
};


struct GraphicsWatchTimes{
    WallDuration poll = std::chrono::seconds(2);
    //  How long the card is away: longer than the installation of a driver.
    WallDuration stop = std::chrono::seconds(120);
};

//  The rules, apart from the clock and the computer.
class GraphicsWatchRules{
public:
    enum class Event{
        NONE,
        GONE,       //  the card is not there any more
        BACK,       //  it is there again (after GONE)
        RESTARTED,  //  its driver started again between two looks
        OTHER,      //  it is not there any more, and the screen is on another
        STOP,       //  it has been away for too long
    };

    explicit GraphicsWatchRules(const GraphicsWatchTimes& times);

    //  "step": the time since the last call. The first call says which card it is.
    Event poll(WallDuration step, const GraphicsCards& now);

    //  The card that is looked at (empty: none yet).
    const std::string& card() const{ return m_card.name; }
    //  It is away now.
    bool gone() const{ return m_gone; }
    //  For how long (after BACK: how long that was).
    WallDuration away() const{ return m_away; }

private:
    GraphicsWatchTimes m_times;
    bool m_chosen = false;
    GraphicsCard m_card;
    bool m_gone = false;
    bool m_stopped = false;
    WallDuration m_away = WallDuration::zero();
};


//  The cards of this computer. "fresh": do not answer from memory when Windows
//  says that nothing changed.
using GraphicsCardLister = std::function<GraphicsCards(bool fresh)>;
//  Empty on a system where it cannot be asked.
GraphicsCardLister computer_graphics_cards();


//  For the time a program runs (ProgramSession).
class GraphicsWatch{
public:
    //  "scope" is cancelled with the error.
    GraphicsWatch(
        Logger& logger, CancellableScope& scope,
        GraphicsCardLister lister = computer_graphics_cards(),
        const GraphicsWatchTimes& times = GraphicsWatchTimes()
    );
    ~GraphicsWatch();
    GraphicsWatch(const GraphicsWatch&) = delete;
    void operator=(const GraphicsWatch&) = delete;

    //  Throws the error when this stopped the program: for a program that
    //  returns when it is cancelled, and would count as finished.
    void throw_if_stopped();

private:
    void run() noexcept;
    void say(const GraphicsWatchRules& rules, GraphicsWatchRules::Event what, const std::string& before);

    Logger& m_logger;
    CancellableScope& m_scope;
    const GraphicsCardLister m_lister;
    const GraphicsWatchTimes m_times;

    Mutex m_lock;
    ConditionVariable m_cv;
    bool m_stopping = false;
    std::exception_ptr m_error;
    AsyncTask m_thread;
};


//  The error, in English ("card": "NVIDIA GeForce RTX 3060"). The programs page
//  says it in the language of the interface when it has GRAPHICS_GONE_TEXT in it.
std::string graphics_gone_error(const std::string& card);
extern const char* const GRAPHICS_GONE_TEXT;


void add_tests_GraphicsWatch(UnitTestDatabase& database);


}
}
#endif

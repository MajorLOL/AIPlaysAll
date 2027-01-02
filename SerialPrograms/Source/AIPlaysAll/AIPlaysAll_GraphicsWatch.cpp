/*  AIPlaysAll Graphics Watch
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "Common/Compiler.h"
#include <algorithm>
#include <chrono>
#include <memory>
#include <mutex>
#include <utility>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "AIPlaysAll_GraphicsWatch.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <dxgi.h>
#include <wrl/client.h>
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{


const char* const GRAPHICS_GONE_TEXT = "is gone from this computer";

static std::string gone_text(const std::string& card){
    return "The graphics card" + (card.empty() ? "" : " (" + card + ")") + " " + GRAPHICS_GONE_TEXT;
}
std::string graphics_gone_error(const std::string& card){
    return gone_text(card) + ".\n\n"
        "Windows did not find it for 2 minutes: its driver stopped, or the card came loose or got too hot. "
        "Restart the computer and press Start again.\n\n"
        "If it happens more often, install the newest driver, and check the fan and the power cable of the card.";
}


//
//  The cards of this computer
//

#ifdef _WIN32
namespace{

using Microsoft::WRL::ComPtr;

class CardsOfWindows{
public:
    GraphicsCards list(bool fresh){
        //  Over Remote Desktop Windows shows the cards of that connection.
        if (GetSystemMetrics(SM_REMOTESESSION) != 0){
            m_factory.Reset();
            return GraphicsCards();
        }
        const WallClock now = current_time();
        if (!fresh && m_factory && m_factory->IsCurrent() && now - m_listed < std::chrono::minutes(1)){
            return m_last;
        }
        m_last = ask();
        m_listed = now;
        return m_last;
    }

private:
    using CreateFactory = HRESULT (WINAPI*)(REFIID, void**);
    static CreateFactory create_factory(){
        static const CreateFactory function = []() -> CreateFactory{
            const HMODULE library = LoadLibraryExW(L"dxgi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
            return library == nullptr
                ? nullptr
                : reinterpret_cast<CreateFactory>(reinterpret_cast<void*>(GetProcAddress(library, "CreateDXGIFactory1")));
        }();
        return function;
    }

    GraphicsCards ask(){
        GraphicsCards ret;
        m_factory.Reset();
        const CreateFactory create = create_factory();
        if (create == nullptr || FAILED(create(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(m_factory.GetAddressOf())))){
            m_factory.Reset();
            return ret;
        }
        for (UINT c = 0; c < 64; c++){
            ComPtr<IDXGIAdapter1> adapter;
            const HRESULT result = m_factory->EnumAdapters1(c, adapter.GetAddressOf());
            if (result == DXGI_ERROR_NOT_FOUND){
                ret.known = true;
                break;
            }
            DXGI_ADAPTER_DESC1 about{};
            if (FAILED(result) || FAILED(adapter->GetDesc1(&about))){
                break;
            }
            GraphicsCard card;
            card.name = name_of(about.Description);
            card.vendor = about.VendorId;
            card.device = about.DeviceId;
            card.start = ((uint64_t)(uint32_t)about.AdapterLuid.HighPart << 32) | about.AdapterLuid.LowPart;
            //  (1414: Microsoft's own, which draws on the processor.)
            card.real = (about.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) == 0 && about.VendorId != 0x1414;
            ComPtr<IDXGIOutput> screen;
            card.screen = SUCCEEDED(adapter->EnumOutputs(0, screen.GetAddressOf()));
            ret.cards.push_back(std::move(card));
        }
        return ret;
    }
    static std::string name_of(const WCHAR* name){
        const int size = WideCharToMultiByte(CP_UTF8, 0, name, -1, nullptr, 0, nullptr, nullptr);
        if (size <= 1){
            return std::string();
        }
        std::string ret((size_t)size, '\0');
        WideCharToMultiByte(CP_UTF8, 0, name, -1, ret.data(), size, nullptr, nullptr);
        ret.resize((size_t)size - 1);
        return ret;
    }

    ComPtr<IDXGIFactory1> m_factory;
    GraphicsCards m_last;
    WallClock m_listed;
};

}
#endif

GraphicsCardLister computer_graphics_cards(){
#ifdef _WIN32
    const std::shared_ptr<CardsOfWindows> cards = std::make_shared<CardsOfWindows>();
    return [cards](bool fresh){ return cards->list(fresh); };
#else
    return nullptr;
#endif
}


//
//  The rules
//

GraphicsWatchRules::GraphicsWatchRules(const GraphicsWatchTimes& times)
    : m_times(times)
{}

GraphicsWatchRules::Event GraphicsWatchRules::poll(WallDuration step, const GraphicsCards& now){
    if (!now.known || m_stopped){
        return Event::NONE;
    }
    if (!m_chosen){
        //  The card of the main screen. A computer without one (a virtual
        //  machine) has nothing to look at.
        if (!now.cards.empty() && now.cards[0].real){
            m_card = now.cards[0];
            m_chosen = true;
        }
        return Event::NONE;
    }

    const auto same = std::find_if(now.cards.begin(), now.cards.end(), [this](const GraphicsCard& card){
        return card.real && card.vendor == m_card.vendor && card.device == m_card.device;
    });
    if (same != now.cards.end()){
        //  (Two of the same: the one that did not start again, if it is there.)
        const bool restarted = std::none_of(now.cards.begin(), now.cards.end(), [this](const GraphicsCard& card){
            return card.start == m_card.start;
        });
        if (restarted){
            m_card = *same;
        }
        if (m_gone){
            m_gone = false;
            return Event::BACK;
        }
        return restarted ? Event::RESTARTED : Event::NONE;
    }

    const auto other = std::find_if(now.cards.begin(), now.cards.end(), [](const GraphicsCard& card){
        return card.real && card.screen;
    });
    if (other != now.cards.end()){
        m_card = *other;
        m_gone = false;
        return Event::OTHER;
    }

    if (!m_gone){
        m_gone = true;
        m_away = WallDuration::zero();
        return Event::GONE;
    }
    //  Not more than two looks at once: after the computer slept, the clock
    //  says that the card has been away for hours.
    m_away += std::min<WallDuration>(step, 2 * m_times.poll);
    if (m_away < m_times.stop){
        return Event::NONE;
    }
    m_stopped = true;
    return Event::STOP;
}


//
//  The watch
//

GraphicsWatch::GraphicsWatch(
    Logger& logger, CancellableScope& scope,
    GraphicsCardLister lister, const GraphicsWatchTimes& times
)
    : m_logger(logger)
    , m_scope(scope)
    , m_lister(std::move(lister))
    , m_times(times)
{
    if (!m_lister){
        return;
    }
    m_thread = GlobalThreadPools::unlimited_normal().dispatch_now_blocking([this]{ run(); });
}
GraphicsWatch::~GraphicsWatch(){
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_stopping = true;
    }
    m_cv.notify_all();
    m_thread.wait_and_ignore_exceptions();
}

void GraphicsWatch::throw_if_stopped(){
    std::exception_ptr error;
    {
        std::lock_guard<Mutex> lg(m_lock);
        error = m_error;
    }
    if (error){
        std::rethrow_exception(error);
    }
}

void GraphicsWatch::run() noexcept{
    try{
        GraphicsWatchRules rules(m_times);
        WallClock last = current_time();
        while (true){
            const WallClock now = current_time();
            const WallDuration step = std::max(now - last, WallDuration::zero());
            last = now;

            const std::string before = rules.card();
            const GraphicsWatchRules::Event what = rules.poll(step, m_lister(rules.gone()));
            say(rules, what, before);

            std::unique_lock<Mutex> lg(m_lock);
            if (m_cv.wait_for(lg, m_times.poll, [this]{ return m_stopping; })){
                return;
            }
        }
    }catch (...){
        m_logger.log("GraphicsWatch: stopped by an exception.", COLOR_RED);
    }
}
void GraphicsWatch::say(const GraphicsWatchRules& rules, GraphicsWatchRules::Event what, const std::string& before){
    switch (what){
    case GraphicsWatchRules::Event::NONE:
        return;
    case GraphicsWatchRules::Event::GONE:
        m_logger.log(
            gone_text(before) + ". The program goes on while its driver starts again, and stops when it stays away for " +
            std::to_string(std::chrono::duration_cast<std::chrono::seconds>(m_times.stop).count()) + " seconds.",
            COLOR_RED
        );
        return;
    case GraphicsWatchRules::Event::BACK:
        m_logger.log(
            "The graphics card (" + rules.card() + ") is back, after " +
            std::to_string(std::chrono::duration_cast<std::chrono::seconds>(rules.away()).count()) + " seconds. The program goes on.",
            COLOR_BLUE
        );
        return;
    case GraphicsWatchRules::Event::RESTARTED:
        m_logger.log("The driver of the graphics card (" + rules.card() + ") started again. The program goes on.", COLOR_ORANGE);
        return;
    case GraphicsWatchRules::Event::OTHER:
        m_logger.log(
            gone_text(before) + ". The screen is on another one now (" + rules.card() + "). The program goes on.",
            COLOR_ORANGE
        );
        return;
    case GraphicsWatchRules::Event::STOP:{
        const std::exception_ptr error = std::make_exception_ptr(UserSetupError(m_logger, graphics_gone_error(before)));
        {
            std::lock_guard<Mutex> lg(m_lock);
            m_error = error;
        }
        m_scope.cancel(error);
        return;
    }
    }
}


//
//  Tests
//

namespace{

using std::chrono::milliseconds;
using std::chrono::seconds;

GraphicsCard test_card(const char* name, uint32_t device, uint64_t start, bool screen){
    GraphicsCard card;
    card.name = name;
    card.vendor = 0x10de;
    card.device = device;
    card.start = start;
    card.real = true;
    card.screen = screen;
    return card;
}
GraphicsCard windows_itself(){
    GraphicsCard card;
    card.name = "Microsoft Basic Render Driver";
    card.vendor = 0x1414;
    card.device = 0x8c;
    card.screen = true;
    return card;
}

class Test_GraphicsWatch_Rules : public UnitTest{
public:
    Test_GraphicsWatch_Rules()
        : UnitTest("AIPlaysAll::GraphicsWatch - the rules")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using Event = GraphicsWatchRules::Event;
        const GraphicsWatchTimes times;
        const WallDuration step = times.poll;
        const GraphicsCards unknown;
        const GraphicsCards none{true, {windows_itself()}};
        const GraphicsCards fast{true, {test_card("Fast", 1, 10, true), test_card("Slow", 2, 11, false), windows_itself()}};
        const GraphicsCards fast_again{true, {test_card("Fast", 1, 20, true), test_card("Slow", 2, 11, false), windows_itself()}};
        const GraphicsCards slow_dark{true, {windows_itself(), test_card("Slow", 2, 11, false)}};
        const GraphicsCards slow_screen{true, {test_card("Slow", 2, 11, true), windows_itself()}};

        //  The looks until something happens (at most 1000).
        const auto looks_until = [&](GraphicsWatchRules& rules, const GraphicsCards& cards, WallDuration each, Event& seen){
            for (int c = 1; c <= 1000; c++){
                seen = rules.poll(each, cards);
                if (seen != Event::NONE){
                    return c;
                }
            }
            return 0;
        };
        Event what = Event::NONE;

        {
            //  It stays: nothing is ever said.
            GraphicsWatchRules rules(times);
            if (looks_until(rules, fast, step, what) != 0 || rules.card() != "Fast"){
                return "A card that stays there is not left alone.";
            }
            //  It goes, and stays away: said at once, and the end after 2 minutes.
            if (looks_until(rules, none, step, what) != 1 || what != Event::GONE || !rules.gone()){
                return "A card that goes is not seen at once.";
            }
            if (looks_until(rules, none, step, what) != 60 || what != Event::STOP || rules.card() != "Fast"){
                return "The program does not stop after 2 minutes.";
            }
            if (looks_until(rules, none, step, what) != 0){
                return "It stops more than once.";
            }
        }
        {
            //  A card that is left without a screen does not take its place.
            GraphicsWatchRules rules(times);
            if (rules.poll(step, fast) != Event::NONE || rules.poll(step, slow_dark) != Event::GONE ||
                looks_until(rules, slow_dark, step, what) != 60 || what != Event::STOP
            ){
                return "A second card without a screen counts.";
            }
        }
        {
            //  A driver is installed: away for 100 seconds, and a second time.
            GraphicsWatchRules rules(times);
            (void)rules.poll(step, fast);
            for (int round = 0; round < 2; round++){
                if (rules.poll(step, none) != Event::GONE){
                    return "A card that goes again is not seen.";
                }
                for (int c = 0; c < 50; c++){
                    if (rules.poll(step, none) != Event::NONE){
                        return "The program does not wait for the driver.";
                    }
                }
                if (rules.poll(step, round == 0 ? fast_again : fast) != Event::BACK || rules.away() != seconds(100) || rules.gone()){
                    return "A card that is back is not seen.";
                }
            }
            if (looks_until(rules, fast, step, what) != 0){
                return "Something is said after the card is back.";
            }
            //  The driver starts again so fast that it was never seen away.
            if (rules.poll(step, fast_again) != Event::RESTARTED || rules.poll(step, fast_again) != Event::NONE){
                return "A driver that starts again is not seen, or more than once.";
            }
        }
        {
            //  A laptop turns its fast card off, and later goes on without any.
            GraphicsWatchRules rules(times);
            (void)rules.poll(step, fast);
            if (rules.poll(step, slow_screen) != Event::OTHER || rules.card() != "Slow" || looks_until(rules, slow_screen, step, what) != 0){
                return "The card that has the screen now does not take its place.";
            }
            if (rules.poll(step, none) != Event::GONE){
                return "The second card is not looked at.";
            }
        }
        {
            //  Remote Desktop: nothing is known, and the time does not count.
            GraphicsWatchRules rules(times);
            if (looks_until(rules, unknown, step, what) != 0 || !rules.card().empty()){
                return "Something is said without knowing the cards.";
            }
            (void)rules.poll(step, fast);
            if (looks_until(rules, unknown, step, what) != 0 || rules.poll(step, none) != Event::GONE || looks_until(rules, unknown, step, what) != 0){
                return "The program stops while nothing is known.";
            }
            if (rules.poll(step, fast) != Event::BACK || rules.away() != WallDuration::zero()){
                return "The time over Remote Desktop counts.";
            }
        }
        {
            //  A computer that has no card.
            GraphicsWatchRules rules(times);
            if (looks_until(rules, none, step, what) != 0 || looks_until(rules, GraphicsCards{true, {}}, step, what) != 0){
                return "Something is said on a computer without a card.";
            }
        }
        {
            //  The computer slept for a night.
            GraphicsWatchRules rules(times);
            (void)rules.poll(step, fast);
            if (rules.poll(step, none) != Event::GONE || rules.poll(std::chrono::hours(8), none) != Event::NONE){
                return "The time that the computer slept counts.";
            }
        }
        return true;
    }
};

class Test_GraphicsWatch : public UnitTest{
public:
    Test_GraphicsWatch()
        : UnitTest("AIPlaysAll::GraphicsWatch - a program stops without the card")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        GraphicsWatchTimes times;
        times.poll = milliseconds(10);
        times.stop = milliseconds(100);

        //  The cards of this computer, whatever they are.
        if (const GraphicsCardLister lister = computer_graphics_cards()){
            const GraphicsCards cards = lister(false);
            logger.log("Graphics cards: " + std::string(cards.known ? std::to_string(cards.cards.size()) : "not known"));
            for (const GraphicsCard& card : cards.cards){
                logger.log("  " + card.name + (card.real ? "" : ", of Windows itself") + (card.screen ? ", with a screen" : ""));
            }
            if (lister(false).cards.size() != cards.cards.size() || lister(true).cards.size() != cards.cards.size()){
                return "The cards are others the second time.";
            }
        }
        {
            //  The card goes after a few looks.
            const auto looks = std::make_shared<int>(0);
            CancellableHolder<CancellableScope> program(scope);
            GraphicsWatch watch(logger, program, [looks](bool){
                return (*looks)++ < 3
                    ? GraphicsCards{true, {test_card("Fast", 1, 10, true)}}
                    : GraphicsCards{true, {windows_itself()}};
            }, times);
            const WallClock start = current_time();
            while (!program.cancelled()){
                if (current_time() - start > seconds(20)){
                    return "The program did not stop without the card.";
                }
                scope.wait_for(milliseconds(5));
            }
            for (int c = 0; c < 2; c++){
                try{
                    if (c == 0){
                        program.throw_if_cancelled();
                    }else{
                        watch.throw_if_stopped();
                    }
                    return "The program stopped without an error.";
                }catch (UserSetupError& e){
                    if (e.message() != graphics_gone_error("Fast")){
                        return "Another error: " + e.message();
                    }
                }
            }
        }
        {
            //  It stays: the watch ends at once with the program, and a system
            //  that cannot be asked is left alone.
            const WallClock start = current_time();
            CancellableHolder<CancellableScope> program(scope);
            {
                GraphicsWatch watch(logger, program, [](bool){ return GraphicsCards{true, {test_card("Fast", 1, 10, true)}}; });
                GraphicsWatch nothing(logger, program, nullptr, times);
                scope.wait_for(milliseconds(50));
                watch.throw_if_stopped();
                nothing.throw_if_stopped();
            }
            if (program.cancelled() || current_time() - start > seconds(5)){
                return "A program with its card was stopped, or the watch did not end with it.";
            }
        }
        return true;
    }
};

}


void add_tests_GraphicsWatch(UnitTestDatabase& database){
    database.add<Test_GraphicsWatch_Rules>();
    database.add<Test_GraphicsWatch>();
}


}
}

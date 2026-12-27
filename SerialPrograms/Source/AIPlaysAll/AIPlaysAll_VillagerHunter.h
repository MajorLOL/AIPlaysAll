/*  AIPlaysAll Villager Hunter
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Animal Crossing: New Horizons: for a villager you want on an empty plot. It
 *  flies from the airport to a mystery island with a Nook Miles Ticket, reads
 *  the name of the villager there, stops at one of the list, and otherwise
 *  flies home and goes again.
 *
 *  What it does by itself: the talks with Orville and Wilbur, the flights, and
 *  reading who speaks. Finding the villager on the island is not something a
 *  program can do well: every island is another one, the villager walks about,
 *  and nothing on the screen says where. So by default you walk to the
 *  villager and back to Wilbur, with the keyboard or the controller of the
 *  program, and the program tells you when it is your turn. As an attempt, the
 *  program can walk around for a while itself, and calls you when that finds
 *  nobody.
 *
 *  It never invites anybody, and only picks an answer that it knows: the row
 *  with the word to fly, for the ticket or to go home, and the yes after it.
 *  With anything else on the screen it asks you, and waits.
 *
 *  Everything is read from the text on the screen (the lines with their
 *  places, OCR): the name in the name plate, and the answers at the right. The
 *  places come from descriptions of the game, not from pictures of it.
 *
 *  Experimental: not tried on a Switch yet; tested with drawn screens only.
 *
 *  What a screen means (arrange_ac_lines()) and what to do (VillagerHunt) have
 *  no console and no clock, and are tested (add_tests_VillagerHunter()).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_VillagerHunter_H
#define PokemonAutomation_AIPlaysAll_VillagerHunter_H

#include <cstdint>
#include <string>
#include <vector>
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/Options/TextEditOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Language.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonFramework/Panels/PanelTools.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "AIPlaysAll_VillagerNames.h"

namespace PokemonAutomation{

class ImageViewRGB32;

namespace AIPlaysAll{


//
//  The screen
//

//  A line of text on the screen: where, as shares of the picture, and whether
//  what is behind it is as light as the paper of the talk bubbles.
struct AcLine{
    std::string text;
    double x0 = 0;
    double y0 = 0;
    double x1 = 0;
    double y1 = 0;
    bool on_paper = false;

    double middle_x() const{ return (x0 + x1) / 2; }
    double middle_y() const{ return (y0 + y1) / 2; }
};

struct AcScreen{
    enum class Kind{
        NOTHING,    //  No talk: walking, or a scene.
        DARK,       //  Black, or one plain colour: loading.
        TALK,
        CHOICE,     //  Talk with answers to pick from.
    };
    Kind kind = Kind::NOTHING;
    //  Who speaks: the name plate at the top left of the talk.
    PlateVerdict speaker;
    //  The answers, from top to bottom.
    std::vector<std::string> rows;

    bool operator==(const AcScreen&) const = default;
};

//  What the lines of a screen say.
AcScreen arrange_ac_lines(std::vector<AcLine> lines, Language language, const std::vector<size_t>& wanted);

//  The picture of the whole screen. Reading text takes a while; it is only done
//  when the bubble of a talk can be there.
bool ac_screen_is_dark(const ImageViewRGB32& screen);
bool ac_talk_is_possible(const ImageViewRGB32& screen);
std::vector<AcLine> read_ac_lines(const ImageViewRGB32& screen, Language language);
AcScreen read_ac_screen(const ImageViewRGB32& screen, Language language, const std::vector<size_t>& wanted);


//
//  The hunt
//

//  A word of each of the three answers.
struct HuntWords{
    std::string fly;
    std::string ticket;
    std::string home;
};
//  Those that are known; the others are empty.
HuntWords known_hunt_words(Language language);

//  A piece of walking: the stick (y up), how long, and whether A is pressed
//  after it (talking to who is in front of you).
struct WalkStep{
    double x = 0;
    double y = 0;
    uint32_t ms = 0;
    bool press_a = false;
};
//  Up from the dock and then from side to side.
std::vector<WalkStep> walk_to_search();
//  Down to the sea, and along it to the dock.
std::vector<WalkStep> walk_to_dock();
//  From the gate along the counter of the airport.
std::vector<WalkStep> walk_to_counter();


class VillagerHunt{
public:
    struct Options{
        HuntWords words;
        //  The words are the English ones: then other answers can be judged too.
        bool english = true;
        uint32_t tickets = 10;
        //  The program walks around for a while.
        bool search = false;
        //  How long it waits for you.
        uint64_t patience_ms = 30 * 60000;
    };

    //  What it asks of you.
    enum class Ask{
        NONE,
        FIND_VILLAGER,      //  You walk: talk to the villager.
        NOT_FOUND,          //  The program walked, and met nobody.
        NAME_NOT_READ,
        END_THE_TALK,       //  Of somebody who is not wanted.
        GO_TO_WILBUR,
        WILBUR_ANSWERS,     //  None of them is known.
        GO_TO_ORVILLE,
        ORVILLE_ANSWERS,
    };
    enum class End{
        FOUND,
        PERHAPS_FOUND,      //  The name is close to one that is wanted.
        TICKETS_USED,
        NO_TICKET,          //  Orville does not offer to use one.
        WAITED_TOO_LONG,
        STUCK,
    };
    struct Step{
        enum class Do{
            LOOK,           //  Nothing: look again.
            PRESS_A,
            PRESS_B,
            PICK,           //  The answer "row" (0: the first), which has the cursor on the first.
            WALK,
            ASK,            //  Tell the user, and look again.
            END,
        };
        Do what = Do::LOOK;
        size_t row = 0;
        WalkStep walk;
        Ask ask = Ask::NONE;
        End end = End::STUCK;
    };

    explicit VillagerHunt(const Options& options);

    //  "now_ms": since the start.
    Step next(uint64_t now_ms, const AcScreen& screen);

    //  For the log and the counters.
    uint32_t tickets() const{ return m_tickets; }
    uint32_t islands() const{ return m_islands; }
    uint32_t villagers() const{ return m_villagers; }
    const std::string& last_villager() const{ return m_villager; }

    //  A screen counts when it was the same this many looks in a row.
    static constexpr uint32_t LOOKS = 2;
    //  Looks at a talk without a readable name before it says so.
    static constexpr uint32_t LOOKS_FOR_A_NAME = 6;
    //  Without talk and not loading: a talk is over; a flight has arrived; the
    //  same without having seen the loading.
    static constexpr uint64_t TALK_OVER_MS = 2500;
    static constexpr uint64_t ARRIVED_MS = 6000;
    static constexpr uint64_t ARRIVED_BLIND_MS = 45000;
    //  An answer that is still there this long after it was picked.
    static constexpr uint64_t PICK_AGAIN_MS = 5000;
    //  Loading this soon after an arrival still belongs to the flight.
    static constexpr uint64_t STILL_ARRIVING_MS = 40000;
    static constexpr uint32_t MOST_PRESSES = 120;
    static constexpr uint64_t LONGEST_FLIGHT_MS = 6 * 60000;

private:
    enum class State{
        COUNTER,        //  At home in the airport, to talk to Orville.
        ORVILLE,
        FLYING_OUT,
        ISLAND,
        WILBUR,         //  Home is picked.
        FLYING_HOME,
    };
    void go(State state, uint64_t now_ms);
    //  Still on the island, or not away from it after all.
    void back_to_island(uint64_t now_ms);
    //  At the airport again.
    Step at_home(uint64_t now_ms, const AcScreen& screen, uint64_t quiet_ms);

    Step press_b();
    Step pick(uint64_t now_ms, size_t row, const AcScreen& screen);
    //  The same answers after picking one: A once more, then nothing.
    bool still_picking(uint64_t now_ms, const AcScreen& screen, Step& step);
    Step ask(uint64_t now_ms, Ask ask, const AcScreen* screen = nullptr);
    //  Wait for you.
    Step wait(uint64_t now_ms) const;
    static Step end(End end);
    static Step walk(const WalkStep& step);

    Step at_counter(uint64_t now_ms, const AcScreen& screen, uint64_t quiet_ms);
    Step with_orville(uint64_t now_ms, const AcScreen& screen, uint64_t quiet_ms);
    Step flying(uint64_t now_ms, const AcScreen& screen, uint64_t quiet_ms, bool home);
    Step on_island(uint64_t now_ms, const AcScreen& screen, uint64_t quiet_ms);
    Step with_wilbur(uint64_t now_ms, const AcScreen& screen, uint64_t quiet_ms);

    Options m_options;
    State m_state = State::COUNTER;
    uint64_t m_state_since = 0;

    AcScreen m_last;
    uint32_t m_looks = 0;
    uint64_t m_quiet_since = 0;
    bool m_quiet = false;

    //  In this state.
    uint32_t m_presses = 0;
    uint32_t m_tries = 0;
    uint32_t m_fly_picks = 0;
    uint32_t m_confirms = 0;
    bool m_ticket_picked = false;
    bool m_dark = false;
    bool m_met = false;             //  Somebody, on this island.
    bool m_back = false;            //  This island is no new one: it was not left.
    bool m_can_leave = false;       //  Answers of the pilot were seen here.
    Ask m_island_ask = Ask::NONE;   //  What was asked when the island was left.
    bool m_unread_talk = false;     //  This talk's name was asked about.
    uint32_t m_unread_looks = 0;
    std::vector<WalkStep> m_walk;
    size_t m_walk_at = 0;

    std::vector<std::string> m_picked;  //  the answers it picked from
    uint64_t m_picked_at = 0;
    bool m_picked_again = false;

    Ask m_ask = Ask::NONE;
    uint64_t m_ask_since = 0;
    std::vector<std::string> m_ask_rows;

    uint32_t m_round = 0;
    uint32_t m_tickets = 0;
    uint32_t m_islands = 0;
    uint32_t m_villagers = 0;
    std::string m_villager;
};


//
//  The program
//

class AcVillagerHunter_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    AcVillagerHunter_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class AcVillagerHunter : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    AcVillagerHunter();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env,
        NintendoSwitch::ProControllerContext& context
    ) override;

private:
    enum class Finder{
        YOU,
        PROGRAM,
    };

    StaticTextOption HOW_TO;
    TextEditOption WANTED;
    OCR::LanguageOCROption LANGUAGE;
    SimpleIntegerOption<uint16_t> TICKETS;
    EnumDropdownOption<Finder> FINDER;
    SimpleIntegerOption<uint16_t> PATIENCE;
    StaticTextOption WORDS;
    StringOption WORD_FLY;
    StringOption WORD_TICKET;
    StringOption WORD_HOME;

    EventNotificationOption NOTIFICATION_FOUND;
    EventNotificationOption NOTIFICATION_YOUR_TURN;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};


//  Adds the program to the list of the game.
void add_villager_hunter_programs(std::vector<PanelEntry>& list);

void add_tests_VillagerHunter(UnitTestDatabase& database);


}
}
#endif

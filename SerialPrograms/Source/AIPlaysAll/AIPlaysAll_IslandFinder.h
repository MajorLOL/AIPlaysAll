/*  AIPlaysAll Animal Crossing: New Horizons - Island Finder
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Starts a new game again and again until one of the four islands that the
 *  game offers is as you want it. One round:
 *
 *    1. The game is closed and started from the HOME menu.
 *    2. Everything up to the choice of the island is clicked through: the
 *       talk with B, the choices with A, and your name, birthday and style
 *       are filled in (IslandFinderSteps, read_island_screen()).
 *    3. The four maps are read (read_island_map()) until the same answer
 *       comes a few times in a row (IslandChoice).
 *    4. None is good: the next round. One is good: the cursor goes to it and
 *       the program stops. It never chooses the island: that is yours to do.
 *
 *  The idea, the steps and their numbers are those of island-finder
 *  (https://github.com/loopwic/island-finder), MIT License, Copyright (c)
 *  2026 Island Finder contributors: see Licenses/island-finder-MIT.txt. That
 *  project was tried on a Switch 2 with the game in Chinese.
 *
 *  Experimental: this version was compared with the original on pictures,
 *  and was not tried on a Switch yet.
 *
 *  The steps, the choice and the typing have no controller, and are tested
 *  (add_tests_IslandFinder()).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_IslandFinder_H
#define PokemonAutomation_AIPlaysAll_IslandFinder_H

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include <opencv2/core/mat.hpp>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/FloatingPointOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "AIPlaysAll_IslandFinderMap.h"
#include "AIPlaysAll_IslandFinderScreen.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//  What to do now.
enum class IslandDo : uint8_t{
    WAIT,
    PRESS_A,
    PRESS_B,
    PRESS_PLUS,
    TYPE_NAME,
    ENTER_BIRTHDAY,
    CHOOSE_STYLE,
    READ_MAPS,
    RESTART,        //  this round is stuck: "why" says how
};
struct IslandStep{
    IslandDo what = IslandDo::WAIT;
    std::string why;
};

//  From the screens to the presses, one round at a time. Times are in
//  seconds.
class IslandFinderSteps{
public:
    void new_round(double now);

    //  "picture" is the island_screen_signature() of the same picture.
    IslandStep look(const IslandScreenResult& seen, const cv::Mat& picture, double now);

private:
    IslandStep submit(IslandScreen screen, IslandDo first, IslandDo again, double now);
    IslandStep go_on(IslandScreen screen, IslandDo press, const cv::Mat& picture);

private:
    double m_round_start = 0;

    //  The same screen this many looks in a row.
    IslandScreen m_screen = IslandScreen::UNKNOWN;
    int m_looks = 0;
    std::optional<double> m_unknown_since;
    std::optional<double> m_waiting_since;

    //  A page that was filled in must go away.
    std::optional<IslandScreen> m_submitted;
    int m_retries = 0;
    double m_retry_at = 0;
    std::array<int, (size_t)IslandScreen::UNKNOWN + 1> m_visits{};

    //  Presses that changed nothing.
    std::optional<IslandScreen> m_pressed;
    cv::Mat m_picture;
    int m_presses = 0;
};


//  The same answer about the four islands, a few times in a row.
class IslandChoice{
public:
    IslandChoice(double min_score, int same_in_a_row)
        : m_min_score(min_score)
        , m_needed(same_in_a_row)
    {}

    enum class Answer{ LOOK_AGAIN, NONE_IS_GOOD, FOUND };
    Answer add(const std::array<IslandVerdict, ISLAND_MAPS>& islands);

    //  The one that was found.
    size_t found() const{ return (size_t)m_best; }

private:
    double m_min_score;
    int m_needed;
    int m_best = -1;
    int m_hits = 0;
    std::string m_reject;
    int m_rejects = 0;
    int m_misses = 0;
};


//  A name that the program can type: 1 to 10 letters.
bool island_name_ok(const std::string& name);
//  The steps of the d-pad from one key to another: right and down count up.
struct KeySteps{
    int right = 0;
    int down = 0;
};
KeySteps keyboard_steps(char from, char to);
//  Whether what was read is the name, with the letters that look alike
//  taken as the same.
bool same_island_name(const std::string& read, const std::string& name);


void add_tests_IslandFinder(UnitTestDatabase& database);



class AcIslandFinder_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    AcIslandFinder_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class AcIslandFinder : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    AcIslandFinder();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env,
        NintendoSwitch::ProControllerContext& context
    ) override;

private:
    IslandWishes wishes() const;

    //  To the four islands. Empty when they are there, or else why not.
    std::string go_to_maps(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, NintendoSwitch::ProControllerContext& context
    );
    //  Empty when the page is filled in, or else why not.
    std::string type_name(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, NintendoSwitch::ProControllerContext& context
    );
    std::string enter_birthday(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, NintendoSwitch::ProControllerContext& context
    );

private:
    enum class Style{ LEFT, RIGHT };

    StaticTextOption HOW_TO;

    StaticTextOption WISHES;
    BooleanCheckBoxOption WANT_ROCKS;
    BooleanCheckBoxOption WANT_AIRPORT_PLAZA;
    BooleanCheckBoxOption WANT_PENINSULA;
    BooleanCheckBoxOption WANT_SECRET_BEACH;
    BooleanCheckBoxOption WANT_BEACH;
    BooleanCheckBoxOption WANT_RIVER_MOUTHS;
    FloatingPointOption MIN_SCORE;

    StringOption NAME;
    SimpleIntegerOption<uint8_t> MONTH;
    SimpleIntegerOption<uint8_t> DAY;
    EnumDropdownOption<Style> STYLE;
    BooleanCheckBoxOption CHECK_ENTRIES;

    SimpleIntegerOption<uint16_t> MAX_ROUNDS;
    SimpleIntegerOption<uint16_t> KEEP_PICTURES;

    EventNotificationOption NOTIFICATION_FOUND;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};


}
}
#endif

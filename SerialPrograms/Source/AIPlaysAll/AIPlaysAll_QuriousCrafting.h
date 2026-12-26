/*  AIPlaysAll Monster Hunter Rise: Sunbreak - Qurious Crafting
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Augments an armor piece again and again until the skills come that you
 *  asked for. One roll, from the list of materials:
 *
 *    1. Auto-select, A: "Proceed with this transaction?". A.
 *    2. "Augmentation Results" is read (AIPlaysAll_QuriousScreen.h) until it
 *       says the same twice, and compared with the wishes (judge_qurious()).
 *    3. Good: the program stops there. It never applies an augment: that is
 *       yours to do.
 *    4. Not good: B, "Keep the previous results?". The cursor is on "No",
 *       which would take the roll: only when the picture shows that it went
 *       to "Yes" does A follow. "Continue Augmenting?", A.
 *
 *  Every press waits for the page or the question that it belongs to
 *  (QuriousLoop), so a slow console or a press that is lost does no harm.
 *
 *  The results come from a fixed row in the game: loading the save again gives
 *  the same ones, and the trick with a weapon that changed the row was taken
 *  out in Ver. 11.0.2 (August 2022). So this program only rolls on.
 *
 *  The order of the questions, what is chosen on each and how the results are
 *  judged are those of sunbreak-augment-automation
 *  (https://github.com/pace-menggoyang/sunbreak-augment-automation), MIT
 *  License, Copyright (c) 2026 pace-menggoyang. That tool plays the game on a
 *  PC with a keyboard. The buttons here are what those keys do on a
 *  controller.
 *
 *  Experimental: not tried on a Switch yet.
 *
 *  The loop, the wishes and the reading of the levels have no controller, and
 *  are tested (add_tests_QuriousCrafting()).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_QuriousCrafting_H
#define PokemonAutomation_AIPlaysAll_QuriousCrafting_H

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EditableTableOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonTools/Options/StringSelectOption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "AIPlaysAll_QuriousScreen.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


enum class QuriousWant{
    MUST,       //  this skill must come
    ONE_OF,     //  some of these must come
    KEEP,       //  this skill must not go down
};
struct QuriousWish{
    std::string skill;
    QuriousWant want = QuriousWant::MUST;
    int levels = 1;
};
struct QuriousWishes{
    std::vector<QuriousWish> list;
    //  How many of the ONE_OF.
    int one_of = 1;

    bool has(QuriousWant want) const;
};

struct QuriousVerdict{
    bool good = false;
    std::string why;
};
//  Is this what was asked for?
QuriousVerdict judge_qurious(const QuriousWishes& wishes, const std::vector<QuriousRow>& rows);

//  Whether a row that was not read clearly could change the verdict.
bool qurious_row_matters(const QuriousWishes& wishes, const QuriousRow& row);


//  What to do now.
enum class QuriousDo : uint8_t{
    WAIT,
    PRESS_MATERIALS,    //  auto-select, then A
    PRESS_A,
    PRESS_B,
    PRESS_LEFT,
    PRESS_R,            //  the next page of the results
    STOP_FOUND,
    STOP_LIMIT,         //  as many rolls as were asked for
    STOP_STUCK,         //  "why" says how
};
struct QuriousStep{
    QuriousDo what = QuriousDo::WAIT;
    std::string why;
};

//  From what is on the screen to the presses. Times are in seconds.
//
//  The picture is behind the game: a capture card takes a while, and so does
//  reading it. So a press that seems to do nothing is only given again when a
//  picture from long after it still shows the same.
class QuriousLoop{
public:
    QuriousLoop(QuriousWishes wishes, uint32_t max_rolls)
        : m_wishes(std::move(wishes))
        , m_max_rolls(max_rolls)
    {}

    //  "shown" is when the picture was taken. Never the same picture twice.
    QuriousStep look(const QuriousView& view, double shown);
    //  The presses of the last step are done.
    void pressed(double now);

    //  Rolls that were read, and how many of them had no skills.
    uint32_t rolls() const{ return m_rolls; }
    uint32_t empty_rolls() const{ return m_empty_rolls; }

private:
    QuriousStep send(QuriousDo what, double now);
    QuriousStep press(QuriousDo what, double now, double again_after, int times);
    void new_roll();
    QuriousStep materials(double now);
    QuriousStep results(const QuriousView& view, double now);
    QuriousStep reject(const QuriousView& view, double now);
    QuriousStep rejected(const QuriousView& view, double now);
    QuriousStep keep_previous(const QuriousView& view, double now);

private:
    QuriousWishes m_wishes;
    uint32_t m_max_rolls;

    uint32_t m_rolls = 0;
    uint32_t m_empty_rolls = 0;
    uint32_t m_empty_in_a_row = 0;
    //  Since the last roll that was read.
    int m_errors = 0;

    //  The same screen this many looks in a row.
    QuriousScreen m_screen = QuriousScreen::OTHER;
    int m_looks = 0;
    double m_since = 0;

    //  The last press, and the screen that it was for.
    double m_last_press = -1000;
    std::optional<QuriousScreen> m_last_screen;
    //  How often something was pressed on this screen. A look that failed in
    //  between does not count as another screen.
    std::optional<QuriousScreen> m_counted;
    int m_presses = 0;

    //  A new roll was paid for, and its results are not there yet.
    bool m_paid = false;

    //  This roll is not good: how often B was pressed, and what the page was
    //  like. Then the answers to the two questions.
    int m_rejects = 0;
    std::string m_rejected_text;
    std::vector<QuriousColour> m_rejected_middle;
    int m_answers = 0;
    bool m_continued = false;

    //  The results: the page to read, and what it said so far.
    int m_page = 1;
    int m_page_presses = 0;
    double m_page_since = 0;
    std::string m_text;
    int m_same = 0;

    //  "Keep the previous results?": the answers before the cursor moved, and
    //  how often the d-pad was pressed.
    std::optional<QuriousColour> m_yes;
    std::optional<QuriousColour> m_no;
    int m_lefts = 0;
};


void add_tests_QuriousCrafting(UnitTestDatabase& database);



class QuriousWishRow : public EditableTableRow{
public:
    QuriousWishRow(EditableTableOption& parent_table);
    virtual std::unique_ptr<EditableTableRow> clone() const override;

    StringSelectCell skill;
    EnumDropdownCell<QuriousWant> want;
    SimpleIntegerCell<uint8_t> levels;
};
class QuriousWishTable : public EditableTableOption_t<QuriousWishRow>{
public:
    QuriousWishTable();
    std::vector<QuriousWish> wishes() const;
    virtual std::vector<std::string> make_header() const override;
};


class QuriousCrafting_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    QuriousCrafting_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class QuriousCrafting : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    QuriousCrafting();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env,
        NintendoSwitch::ProControllerContext& context
    ) override;

private:
    //  Presses nothing: says what is on the screen until it is stopped.
    void only_read(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, NintendoSwitch::ProControllerContext& context
    );

private:
    enum class AutoSelect{ X, Y, L, R, MINUS, PLUS };

    StaticTextOption HOW_TO;
    BooleanCheckBoxOption ONLY_READ;
    QuriousWishTable WISHES;
    SimpleIntegerOption<uint8_t> ONE_OF;
    SimpleIntegerOption<uint16_t> MAX_ROLLS;
    EnumDropdownOption<AutoSelect> AUTO_SELECT;
    SimpleIntegerOption<uint16_t> WAIT_MS;

    EventNotificationOption NOTIFICATION_FOUND;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};



}
}
#endif

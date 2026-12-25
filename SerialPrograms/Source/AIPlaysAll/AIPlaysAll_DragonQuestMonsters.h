/*  AIPlaysAll Dragon Quest Monsters: The Withered World (Dragon Quest Monsters 4)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The programs of Dragon Quest Monsters 4, in its own tile
 *  (ClaudePlays::GameOnlyList), next to AI Plays and Macro:
 *
 *    - Reload Until Found: what players do by hand for the child of a
 *      Synthesis with the right personality, for more Metal King Slimes in
 *      one battle or for a certain wrangler: save, look, and load the save
 *      again when it is not there. The way from the loaded game to the screen
 *      with the answer is a macro the player records once with the program
 *      Macro (play_macro_once(), AIPlaysAll_Macro.h); the program loads the
 *      save, plays the macro, reads the screen (OCR) and compares it with the
 *      words the player asks for. It stops with the game as it is when they
 *      are there, and never saves.
 *    - Monster Marathons: the runs of that DLC one after the other, at the
 *      highest speed and along the right side.
 *    - Auto-Battle Training: walks up and down next to a wall while the game's
 *      own Auto-Battle fights.
 *
 *  The last two do not look at the screen: they press, as a macro would, with
 *  the times as options. The first one knows no screen of the game either: it
 *  compares words, and optionally one picture the player saved with Macro.
 *  So none of them needs screenshots of the game, which were not there when
 *  this was written.
 *
 *  What the game does is taken from guides and players (December 2026), not
 *  seen: the buttons, the one save slot, Autosave, "Exit to Title", the 60
 *  seconds of a run and its speed of 1.0 to 2.0 in steps of 0.1.
 *
 *  Experimental: not tried on a Switch yet.
 *
 *  The plans and the comparing of words have no controller and no video, and
 *  are tested (add_tests_DragonQuestMonsters()).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_DragonQuestMonsters_H
#define PokemonAutomation_AIPlaysAll_DragonQuestMonsters_H

#include <cstdint>
#include <string>
#include <vector>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonFramework/Panels/PanelTools.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "AIPlaysAll_ResetPictures.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

struct MacroGoal;


//
//  The words on the screen.
//

//  One thing to look for: as it was typed, and as it is compared (without
//  spaces and signs, in small letters, OCR::normalize_utf32()).
struct DqWords{
    std::string typed;
    std::u32string letters;
};

//  "Daredevil, Cool Dude" as two of them. A comma of any script parts them;
//  what has no letter or digit is left out.
std::vector<DqWords> split_words(const std::string& typed);

//  How often "words" is in "text", without overlap. One letter in seven may be
//  wrong, too many or missing, as in a text that was read from a picture: none
//  in a word of six letters or less.
size_t count_words(const std::u32string& text, const std::u32string& words);

//  What a look at the screen says.
struct DqVerdict{
    bool readable = false;      //  there is text at all
    bool right_screen = false;  //  and the words that must always be there
    std::string found;          //  what was found, empty: nothing
};
DqVerdict judge_screen(
    const std::string& text,
    const std::vector<DqWords>& wanted, size_t min_times,
    const std::vector<DqWords>& always
);



//
//  The presses.
//

enum class DqButton : uint8_t{
    NONE,
    A,
    B,
    R,
    DASH,   //  L, held together with the left stick
};
//  The state of the controller for "ms" milliseconds: a button and the left
//  stick (right and up are +1).
struct DqStep{
    DqButton button;
    double x;
    double y;
    uint32_t ms;
};

//  How long a plan takes, in milliseconds.
uint64_t plan_ms(const std::vector<DqStep>& plan);


enum class DqSide : uint8_t{
    RIGHT,
    LEFT,
    MIDDLE,
};
struct MarathonTiming{
    DqSide side = DqSide::RIGHT;
    uint32_t speed_presses = 10;    //  R: 1.0 to 2.0 in steps of 0.1
    uint32_t run_ms = 65000;        //  the 60 seconds of a run, and a bit
    uint32_t jump_every_ms = 0;     //  0: no jumps
};
//  A again and again for "ms": from the result of a run to the next one.
std::vector<DqStep> plan_marathon_next(uint32_t ms);
//  One run: R up to the highest speed, twice in case the first ones came too
//  early, then to the side, and then the wait until it is over.
std::vector<DqStep> plan_marathon_run(const MarathonTiming& timing);


enum class DqDirection : uint8_t{
    UP,
    DOWN,
    LEFT,
    RIGHT,
};
enum class DqAfterBattle : uint8_t{
    A_AND_B,
    ONLY_A,
    ONLY_B,
};
//  One lap: away from the wall for "out_ms", back for twice as long (so the
//  player ends at the wall again, also when battles cut into the way back),
//  then the presses that go through what the game says after a battle.
std::vector<DqStep> plan_training_lap(DqDirection away, uint32_t out_ms, DqAfterBattle presses);


void add_tests_DragonQuestMonsters(UnitTestDatabase& database);

//  Adds the section of Dragon Quest Monsters 4's own programs to its list.
void add_dragon_quest_monsters_programs(std::vector<PanelEntry>& list);



class DqmReloadUntilFound_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    DqmReloadUntilFound_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class DqmReloadUntilFound : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    DqmReloadUntilFound();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;

private:
    enum class Area{ WHOLE, LEFT, RIGHT, TOP, BOTTOM, MIDDLE };

    //  From wherever the game is to the loaded save. "loaded" is the picture
    //  of it, or null. Empty when it is there, or else why not.
    std::string load_save(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope, MacroGoal* loaded
    );
    ImageFloatBox area() const;

private:
    StaticTextOption HOW_TO;

    OCR::LanguageOCROption LANGUAGE;
    StringOption MACRO;
    StringOption WANTED;
    SimpleIntegerOption<uint8_t> MIN_TIMES;
    EnumDropdownOption<Area> AREA;
    StringOption ALWAYS_THERE;
    SimpleIntegerOption<uint16_t> READ_SECONDS;

    StringOption BACK_MACRO;
    SimpleIntegerOption<uint16_t> TITLE_SECONDS;
    SimpleIntegerOption<uint16_t> LOAD_SECONDS;
    StringOption LOADED_PICTURE;
    SimpleIntegerOption<uint8_t> PICTURE_DIFFERENCE;

    SimpleIntegerOption<uint16_t> MAX_TRIES;
    ResetPicturesOption KEEP_PICTURES;

    EventNotificationOption NOTIFICATION_FOUND;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};



class DqmMonsterMarathons_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    DqmMonsterMarathons_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class DqmMonsterMarathons : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    DqmMonsterMarathons();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;
    //  Whatever is on the screen: the program does not look at it.
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    StaticTextOption HOW_TO;
    SimpleIntegerOption<uint16_t> RUNS;
    EnumDropdownOption<DqSide> SIDE;
    SimpleIntegerOption<uint8_t> SPEED_PRESSES;
    SimpleIntegerOption<uint16_t> JUMP_EVERY_MS;
    SimpleIntegerOption<uint16_t> NEXT_SECONDS;
    StringOption NEXT_MACRO;
    SimpleIntegerOption<uint16_t> RUN_SECONDS;
};



class DqmAutoBattleTraining_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    DqmAutoBattleTraining_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class DqmAutoBattleTraining : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    DqmAutoBattleTraining();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;
    //  Whatever is on the screen: the program does not look at it.
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    StaticTextOption HOW_TO;
    SimpleIntegerOption<uint16_t> MINUTES;
    EnumDropdownOption<DqDirection> AWAY;
    SimpleIntegerOption<uint16_t> OUT_MS;
    EnumDropdownOption<DqAfterBattle> AFTER_BATTLE;
};



}
}
#endif

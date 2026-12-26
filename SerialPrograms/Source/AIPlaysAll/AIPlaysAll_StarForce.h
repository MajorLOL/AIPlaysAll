/*  AIPlaysAll Mega Man Star Force
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The programs of the Mega Man Star Force Legacy Collection on the Switch,
 *  in the game's own tile (ClaudePlays::GameOnlyList), next to AI Plays and
 *  Macro:
 *
 *    - Cipher Mail: gets the rewards of all the ciphers of Star Force 1, 2 or
 *      3. In the collection they are a list, but each one takes the way
 *      through the menus and a talk.
 *    - Command Cards: the same for the item cards of Star Force 2 (Wave
 *      Command Cards) and the Wave Cards of Star Force 1.
 *    - Battle Farm: battles in Star Force 3 with one card, at a place where
 *      it always hits.
 *
 *  Where the lists are, how many entries they have, how long a reward takes
 *  and where the battles work was found out by brianuuuSonic, whose Auto
 *  Controller 2 (https://github.com/brianuuu/AutoController2, GPL-3.0) does
 *  the same on a real Switch. The ways through the menus, the times and most of
 *  the places on the screen follow its command and frame capture files; the
 *  code of these programs is new. See OTHERS.md.
 *
 *  A reward that is received makes the screen black for a moment; one that
 *  was received before does not. That is how the programs know.
 *
 *  Experimental: these programs were not tried on a Switch yet.
 *
 *  The plans and the readers have no controller in them and are tested
 *  (add_tests_StarForce()).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_StarForce_H
#define PokemonAutomation_AIPlaysAll_StarForce_H

#include <cstdint>
#include <vector>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonFramework/Panels/PanelTools.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "AIPlaysAll_MegaMan.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


enum class SfGame{
    STAR_FORCE_1,
    STAR_FORCE_2,
    STAR_FORCE_3,
};

//  How many ciphers the list of a game has.
uint16_t sf_cipher_count(SfGame game);
//  From the game to its list of ciphers.
PadPlan plan_sf_cipher_list(SfGame game);
//  How long the talk of a reward takes. The first one of Star Force 2 comes
//  with another mail.
uint32_t sf_cipher_reward_ms(SfGame game, bool first_reward);

//  The item cards of Star Force 2: how many, and from the Omega-Xis screen to
//  the list.
constexpr uint16_t SF2_ITEM_CARDS = 47;
PadPlan plan_sf2_item_cards();

//  The Wave Cards of Star Force 1, from the top of their list: 18 with five
//  of each, and one.
constexpr uint16_t SF1_WAVE_CARDS = 19;
PadPlan plan_sf1_wave_cards();

//  "count" presses down in a list.
PadPlan plan_sf_down(uint32_t count);

//  Star Force 3: into a battle (against the corner, with the assist that is
//  held on ZR), and the card at the lower right of the Custom Screen.
//  "put_back": first take back what an A picked when the screen opened.
PadPlan plan_sf3_encounter();
PadPlan plan_sf3_pick_card(bool put_back);


//  What the screen shows, in the collection's own layout (Left/Right, with
//  the game's upper screen big at the left and its lower screen small at the
//  upper right).

//  The orange bar at the top of the list of ciphers.
bool sf_cipher_list_open(const ImageViewRGB32& screen);
//  The red OK of the Custom Screen of Star Force 3, lit.
bool sf3_custom_screen_open(const ImageViewRGB32& screen);
//  The lower screen is black: a battle is over.
bool sf_lower_screen_black(const ImageViewRGB32& screen);
//  The upper screen is white: a Noise Change.
bool sf_upper_screen_white(const ImageViewRGB32& screen);
//  The talk at the bottom of the upper screen, after a Noise Change.
enum class Sf3Talk{
    NONE,
    TEXT,   //  Only text in the box.
    FACE,   //  With the picture of who talks at the left: the question.
};
Sf3Talk read_sf3_talk(const ImageViewRGB32& screen);

void add_tests_StarForce(UnitTestDatabase& database);

//  Adds the section of the game's own programs to its list.
void add_star_force_programs(std::vector<PanelEntry>& list);



class SfCipherMail_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    SfCipherMail_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class SfCipherMail : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    SfCipherMail();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, NintendoSwitch::ProControllerContext& context
    ) override;
    //  The collection has a wallpaper of its own around the game.
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    void open_list(NintendoSwitch::SingleSwitchProgramEnvironment& env, NintendoSwitch::ProControllerContext& context);
    bool list_is_closed(NintendoSwitch::SingleSwitchProgramEnvironment& env, NintendoSwitch::ProControllerContext& context);

    StaticTextOption HOW_TO;
    EnumDropdownOption<SfGame> GAME;
    SimpleIntegerOption<uint16_t> FIRST;
    BooleanCheckBoxOption CHECK_LIST;
    SimpleIntegerOption<uint16_t> EXTRA_MS;
    EventNotificationsOption NOTIFICATIONS;
};



class SfCommandCards_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    SfCommandCards_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class SfCommandCards : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    SfCommandCards();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, NintendoSwitch::ProControllerContext& context
    ) override;
    //  The collection has a wallpaper of its own around the game.
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    enum class Cards{
        SF2_ITEMS,
        SF1_WAVE,
    };

    StaticTextOption HOW_TO;
    EnumDropdownOption<Cards> CARDS;
    EventNotificationsOption NOTIFICATIONS;
};



class SfBattleFarm_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    SfBattleFarm_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class SfBattleFarm : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    SfBattleFarm();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, NintendoSwitch::ProControllerContext& context
    ) override;
    //  The collection has a wallpaper of its own around the game.
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    void refuse_noise(NintendoSwitch::SingleSwitchProgramEnvironment& env, NintendoSwitch::ProControllerContext& context);

    StaticTextOption HOW_TO;
    SimpleIntegerOption<uint16_t> BATTLES;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};



}
}
#endif

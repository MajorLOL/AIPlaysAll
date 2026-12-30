/*  Autostory
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_PokemonSV_AutoStory_H
#define PokemonAutomation_PokemonSV_AutoStory_H

#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/FloatingPointOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonTools/Options/StringSelectOption.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "PokemonSV_AutoStoryTools.h"
#include "PokemonSV_StoryTeam.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{



class AutoStory_Descriptor : public SingleSwitchProgramDescriptor{
public:
    AutoStory_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};

class AutoStory : public SingleSwitchProgramInstance, public ConfigOption::Listener{
public:
    using Descriptor = AutoStory_Descriptor;
    ~AutoStory();
    AutoStory();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

    void test_code(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

    // test the checkpoints from start to end, inclusive
    // test each checkpoints "loop" number of times
    void test_checkpoints(
        SingleSwitchProgramEnvironment& env,
        VideoStream& stream,
        ProControllerContext& context,
        int start, int end, 
        int loop, int start_loop, int end_loop
    );

    size_t get_start_segment_index();
    size_t get_end_segment_index();
    size_t get_start_checkpoint_index();
    size_t get_end_checkpoint_index();

    //  AIPlaysAll: the checkpoint to start at in the start segment, when the last save of the
    //  program is in the middle of that segment. 0 = start at the beginning of the segment.
    size_t get_start_checkpoint_in_segment();
    //  Sets the start point to a save: the start of the checkpoint with this checkpoint_text().
    void set_start_to_save(const std::string& checkpoint_text);
    //  The checkpoint to start with, in both modes.
    size_t get_first_checkpoint_index();
    //  Whether that is where the program last saved. Then it loads that save first.
    bool starts_at_last_save();
    //  Whether the programs page may start it again after an error: it needs a save to go on from.
    void allow_restart(bool saved) const;

    void run_autostory(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

    bool is_main_story_start_point_indoors();

    //  AIPlaysAll: whether a run of the tutorial plays the main story after it.
    bool goes_on_with_main_story();
    //  The last ones of the run, with the main story if it goes on with that.
    size_t get_last_segment_index();
    size_t get_last_checkpoint_index();

    AutoStoryOptions story_options();

private:
    virtual void on_config_value_changed(void* object) override;

    //  The checks before the main story.
    void check_main_story(SingleSwitchProgramEnvironment& env, ProControllerContext& context, bool indoors);
    //  From the end of the tutorial to where the main story starts.
    void go_to_main_story(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

    bool start_point_has_last_save();
    size_t last_save_in_start_segment();

    std::string start_segment_description();
    std::string end_segment_description();
    std::string start_checkpoint_description();
    std::string end_checkpoint_description();

private:
    OCR::LanguageOCROption LANGUAGE;
    
    enum class StorySection{
        TUTORIAL,
        MAIN_STORY,
    };

    EnumDropdownOption<StorySection> STORY_SECTION;

    StringSelectOption STARTPOINT_TUTORIAL;
    StringSelectOption ENDPOINT_TUTORIAL;

    StringSelectOption STARTPOINT_MAINSTORY;
    StringSelectOption ENDPOINT_MAINSTORY;

    StringSelectOption START_CHECKPOINT_TUTORIAL;
    StringSelectOption END_CHECKPOINT_TUTORIAL;

    StringSelectOption START_CHECKPOINT_MAINSTORY;
    StringSelectOption END_CHECKPOINT_MAINSTORY;

    //  AIPlaysAll: LAST_SAVE is not shown. It is the checkpoint that starts where the program
    //  last saved, or 0.
    BooleanCheckBoxOption START_AT_LAST_SAVE;
    SimpleIntegerOption<uint16_t> LAST_SAVE;

    //  AIPlaysAll
    BooleanCheckBoxOption GO_ON_WITH_MAIN_STORY;
    EnumDropdownOption<MainStoryTeam> MAIN_STORY_TEAM;
    SimpleIntegerOption<uint8_t> EXTRA_LEVELS;
    BooleanCheckBoxOption CATCH_AS_SPEEDRUNNERS;
    StaticTextOption STARTER_NOTE;

    StaticTextOption SETUP_NOTE;
    StaticTextOption MAINSTORY_NOTE;

    StaticTextOption START_DESCRIPTION;
    StaticTextOption END_DESCRIPTION;

    StaticTextOption START_CHECKPOINT_DESCRIPTION;
    StaticTextOption END_CHECKPOINT_DESCRIPTION;


    //  AIPlaysAll: the choices of a new game. 0 to 7, as in NewGameCharacter.
    enum class PlayerLook{
        LOOK_1,
        LOOK_2,
        LOOK_3,
        LOOK_4,
        LOOK_5,
        LOOK_6,
        LOOK_7,
        LOOK_8,
    };
    EnumDropdownOption<PlayerLook> PLAYER_LOOK;
    StringOption PLAYER_NAME;

    EnumDropdownOption<StarterChoice> STARTERCHOICE;

    BooleanCheckBoxOption ENABLE_ADVANCED_MODE;
    BooleanCheckBoxOption CHANGE_SETTINGS;    
    BooleanCheckBoxOption ENSURE_TIME_UNSYNCED;
    BooleanCheckBoxOption ENSURE_CORRECT_MOVES;
    BooleanCheckBoxOption ENSURE_MINIMAP_UNLOCKED;

    //  AIPlaysAll
    SimpleIntegerOption<uint16_t> SAME_FAILURE_LIMIT;
    BooleanCheckBoxOption RESTART_AFTER_ERROR;

    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
    
    SectionDividerOption m_advanced_options;
    SectionDividerOption m_advanced_options_end;

    BooleanCheckBoxOption ENABLE_TEST_CHECKPOINTS;    
    SimpleIntegerOption<uint16_t> START_CHECKPOINT;
    SimpleIntegerOption<uint16_t> END_CHECKPOINT;
    SimpleIntegerOption<uint16_t> LOOP_CHECKPOINT;
    SimpleIntegerOption<uint16_t> START_LOOP;
    SimpleIntegerOption<uint16_t> END_LOOP;


    BooleanCheckBoxOption ENABLE_MISC_TEST;    
    SimpleIntegerOption<uint16_t> FORWARD_TICKS;

    BooleanCheckBoxOption TEST_PBF_LEFT_JOYSTICK;
    FloatingPointOption X_MOVE;
    FloatingPointOption Y_MOVE;
    SimpleIntegerOption<uint64_t> HOLD;
    SimpleIntegerOption<uint64_t> RELEASE;

    BooleanCheckBoxOption TEST_PBF_JOYSTICK2;
    FloatingPointOption X_MOVE2;
    FloatingPointOption Y_MOVE2;
    SimpleIntegerOption<uint64_t> HOLD2;
    SimpleIntegerOption<uint64_t> RELEASE2;    

    BooleanCheckBoxOption TEST_CURRENT_DIRECTION;
    BooleanCheckBoxOption TEST_CHANGE_DIRECTION;
    FloatingPointOption DIR_RADIANS;

    EnumDropdownOption<FlyPoint> FLYPOINT_TYPE;
    BooleanCheckBoxOption TEST_FLYPOINT_LOCATIONS;
    BooleanCheckBoxOption TEST_MOVE_CURSOR_OFFSET_FROM_FLYPOINT;
    FloatingPointOption X_OFFSET;
    FloatingPointOption Y_OFFSET;

    BooleanCheckBoxOption TEST_YOLO_BOX;
    StringOption YOLO_PATH;
    StringOption TARGET_LABEL;
    

};

const std::vector<std::unique_ptr<AutoStory_Segment>>& ALL_AUTO_STORY_SEGMENT_LIST();

void add_tests_AutoStoryStart(UnitTestDatabase& database);



}
}
}
#endif

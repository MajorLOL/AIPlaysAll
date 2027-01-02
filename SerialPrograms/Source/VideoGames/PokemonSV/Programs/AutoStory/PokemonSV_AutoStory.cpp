/*  AutoStory
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */



#if 0
#include "CommonFramework/Exceptions/UnexpectedBattleException.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#endif


#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/ScopeExit.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/PersistentSettings.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/StaticGlobals.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonTools/StartupChecks/StartProgramChecks.h"
#include "CommonTools/StartupChecks/VideoResolutionCheck.h"
#include "ML/Inference/ML_YOLODetector.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/DateManip/NintendoSwitch_DateManip.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Pokemon/AutoStory/Pokemon_AutoStorySelect.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_IvJudgeReader.h"
#include "VideoGames/PokemonSV/PokemonSV_Settings.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_DirectionDetector.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_GameEntry.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_MenuNavigation.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_OpenClosedGame.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_WorldNavigation.h"
#include "AIPlaysAll/AIPlaysAll_AutoRestart.h"
#include "AIPlaysAll/AIPlaysAll_PartCounts.h"
#include "AIPlaysAll/AIPlaysAll_StoryProgress.h"

#include "PokemonSV_AutoStoryRun.h"
#include "PokemonSV_AutoStory_Segment_00.h"
#include "PokemonSV_AutoStory_Segment_01.h"
#include "PokemonSV_AutoStory_Segment_02.h"
#include "PokemonSV_AutoStory_Segment_03.h"
#include "PokemonSV_AutoStory_Segment_04.h"
#include "PokemonSV_AutoStory_Segment_05.h"
#include "PokemonSV_AutoStory_Segment_06.h"
#include "PokemonSV_AutoStory_Segment_07.h"
#include "PokemonSV_AutoStory_Segment_08.h"
#include "PokemonSV_AutoStory_Segment_09.h"
#include "PokemonSV_AutoStory_Segment_10.h"
#include "PokemonSV_AutoStory_Segment_11.h"
#include "PokemonSV_AutoStory_Segment_12.h"
#include "PokemonSV_AutoStory_Segment_13.h"
#include "PokemonSV_AutoStory_Segment_14.h"
#include "PokemonSV_AutoStory_Segment_15.h"
#include "PokemonSV_AutoStory_Segment_16.h"
#include "PokemonSV_AutoStory_Segment_17.h"
#include "PokemonSV_AutoStory_Segment_18.h"
#include "PokemonSV_AutoStory_Segment_19.h"
#include "PokemonSV_AutoStory_Segment_20.h"
#include "PokemonSV_AutoStory_Segment_21.h"
#include "PokemonSV_AutoStory_Segment_22.h"
#include "PokemonSV_AutoStory_Segment_23.h"
#include "PokemonSV_AutoStory_Segment_24.h"
#include "PokemonSV_AutoStory_Segment_25.h"
#include "PokemonSV_AutoStory_Segment_26.h"
#include "PokemonSV_AutoStory_Segment_27.h"
#include "PokemonSV_AutoStory_Segment_28.h"
#include "PokemonSV_AutoStory_Segment_29.h"
#include "PokemonSV_AutoStory_Segment_30.h"
#include "PokemonSV_AutoStory_Segment_31.h"
#include "PokemonSV_AutoStory_Segment_32.h"
#include "PokemonSV_AutoStory_Segment_33.h"
#include "PokemonSV_AutoStory_Segment_34.h"
#include "PokemonSV_AutoStory_Segment_35.h"
#include "PokemonSV_AutoStory_Segment_36.h"
#include "PokemonSV_AutoStory_Segment_37.h"
#include "PokemonSV_AutoStory_Segment_38.h"
#include "PokemonSV_AutoStory_Segment_39.h"
#include "PokemonSV_AutoStory_Segment_40.h"
#include "PokemonSV_StoryTraining.h"

#include "PokemonSV_AutoStory.h"

//#include <iostream>
//using std::cout;
//using std::endl;
//#include <unordered_map>
//#include <algorithm>

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

using namespace Pokemon;
using namespace ML;

static constexpr size_t INDEX_OF_LAST_TUTORIAL_SEGMENT = 9;
static constexpr size_t INDEX_OF_LAST_TUTORIAL_CHECKPOINT = 20;


std::vector<std::unique_ptr<AutoStory_Segment>> make_autoStory_segment_list(){
    std::vector<std::unique_ptr<AutoStory_Segment>> segment_list;
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_00>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_01>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_02>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_03>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_04>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_05>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_06>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_07>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_08>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_09>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_10>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_11>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_12>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_13>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_14>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_15>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_16>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_17>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_18>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_19>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_20>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_21>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_22>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_23>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_24>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_25>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_26>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_27>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_28>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_29>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_30>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_31>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_32>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_33>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_34>());

    segment_list.emplace_back(std::make_unique<AutoStory_Segment_35>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_36>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_37>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_38>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_39>());
    segment_list.emplace_back(std::make_unique<AutoStory_Segment_40>());

    
    return segment_list;
};

const std::vector<std::unique_ptr<AutoStory_Segment>>& ALL_AUTO_STORY_SEGMENT_LIST(){
    static std::vector<std::unique_ptr<AutoStory_Segment>> segment_list = make_autoStory_segment_list();
    return segment_list;
}


const std::shared_ptr<const StringSelectDatabase>& ALL_SEGMENTS_SELECT_DATABASE(){
    static const std::shared_ptr<const StringSelectDatabase> database_ptr =
        std::make_shared<StringSelectDatabase>(make_story_select_database(
            ALL_AUTO_STORY_SEGMENT_LIST(), 0, ALL_AUTO_STORY_SEGMENT_LIST().size()
        ));
    return database_ptr;
}

const std::shared_ptr<const StringSelectDatabase>& TUTORIAL_SEGMENTS_SELECT_DATABASE(){
    static const std::shared_ptr<const StringSelectDatabase> database_ptr =
        std::make_shared<StringSelectDatabase>(make_story_select_database(
        ALL_AUTO_STORY_SEGMENT_LIST(), 0, INDEX_OF_LAST_TUTORIAL_SEGMENT + 1
    ));
    return database_ptr;
}

const std::shared_ptr<const StringSelectDatabase>& MAINSTORY_SEGMENTS_SELECT_DATABASE(){
    static const std::shared_ptr<const StringSelectDatabase> database_ptr =
        std::make_shared<StringSelectDatabase>(make_story_select_database(
        ALL_AUTO_STORY_SEGMENT_LIST(), INDEX_OF_LAST_TUTORIAL_SEGMENT + 1, ALL_AUTO_STORY_SEGMENT_LIST().size()
    ));
    return database_ptr;
}

std::vector<std::unique_ptr<AutoStory_Checkpoint>> make_autoStory_checkpoint_list(){
    std::vector<std::unique_ptr<AutoStory_Checkpoint>> checkpoint_list;
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_00>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_01>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_02>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_03>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_04>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_05>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_06>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_07>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_08>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_09>());

    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_10>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_11>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_12>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_13>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_14>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_15>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_16>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_17>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_18>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_19>());

    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_20>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_21>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_22>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_23>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_24>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_25>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_26>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_27>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_28>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_29>());

    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_30>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_31>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_32>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_33>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_34>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_35>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_36>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_37>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_38>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_39>());

    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_40>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_41>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_42>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_43>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_44>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_45>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_46>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_47>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_48>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_49>());

    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_50>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_51>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_52>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_53>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_54>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_55>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_56>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_57>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_58>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_59>());

    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_60>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_61>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_62>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_63>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_64>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_65>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_66>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_67>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_68>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_69>());

    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_70>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_71>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_72>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_73>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_74>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_75>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_76>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_77>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_78>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_79>());

    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_80>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_81>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_82>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_83>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_84>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_85>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_86>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_87>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_88>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_89>());

    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_90>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_91>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_92>());

    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_93>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_94>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_95>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_96>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_97>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_98>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_99>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_100>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_101>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_102>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_103>());
    checkpoint_list.emplace_back(std::make_unique<AutoStory_Checkpoint_104>());

    return checkpoint_list;
};

const std::vector<std::unique_ptr<AutoStory_Checkpoint>>& ALL_AUTO_STORY_CHECKPOINT_LIST(){
    static std::vector<std::unique_ptr<AutoStory_Checkpoint>> checkpoint_list = make_autoStory_checkpoint_list();
    return checkpoint_list;
}

const std::shared_ptr<const StringSelectDatabase>& ALL_CHECKPOINTS_SELECT_DATABASE(){
    static const std::shared_ptr<const StringSelectDatabase> database_ptr =
        std::make_shared<StringSelectDatabase>(make_story_select_database(
        ALL_AUTO_STORY_CHECKPOINT_LIST(), 0, ALL_AUTO_STORY_CHECKPOINT_LIST().size()
    ));
    return database_ptr;
}

const std::shared_ptr<const StringSelectDatabase>& TUTORIAL_CHECKPOINTS_SELECT_DATABASE(){
    static const std::shared_ptr<const StringSelectDatabase> database_ptr =
        std::make_shared<StringSelectDatabase>(make_story_select_database(
        ALL_AUTO_STORY_CHECKPOINT_LIST(), 0, INDEX_OF_LAST_TUTORIAL_CHECKPOINT + 1
    ));
    return database_ptr;
}

const std::shared_ptr<const StringSelectDatabase>& MAINSTORY_CHECKPOINTS_SELECT_DATABASE(){
    static const std::shared_ptr<const StringSelectDatabase> database_ptr =
        std::make_shared<StringSelectDatabase>(make_story_select_database(
        ALL_AUTO_STORY_CHECKPOINT_LIST(), INDEX_OF_LAST_TUTORIAL_CHECKPOINT + 1, ALL_AUTO_STORY_CHECKPOINT_LIST().size()
    ));
    return database_ptr;
}

//  AIPlaysAll: the segment that a checkpoint is a part of. A checkpoint has the name of its
//  segment, after its own number: "012 - 07: Go to Mesagoza South".
static size_t segment_of_checkpoint(size_t checkpoint_index){
    static const std::vector<size_t> segments = []{
        std::vector<size_t> ret;
        for (const std::unique_ptr<AutoStory_Checkpoint>& checkpoint : ALL_AUTO_STORY_CHECKPOINT_LIST()){
            const std::string name = checkpoint->name();
            const size_t separator = name.find(" - ");
            const std::string segment_name = separator == std::string::npos ? "" : name.substr(separator + 3);
            size_t index = 0;
            for (const std::unique_ptr<AutoStory_Segment>& segment : ALL_AUTO_STORY_SEGMENT_LIST()){
                if (segment->name() == segment_name){
                    break;
                }
                index++;
            }
            if (index == ALL_AUTO_STORY_SEGMENT_LIST().size()){
                throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "This checkpoint is in no segment: " + name);
            }
            ret.emplace_back(index);
        }
        return ret;
    }();
    return segments.at(checkpoint_index);
}

static size_t index_of_checkpoint(const std::string& checkpoint_text){
    const std::vector<std::unique_ptr<AutoStory_Checkpoint>>& checkpoints = ALL_AUTO_STORY_CHECKPOINT_LIST();
    for (size_t index = 0; index < checkpoints.size(); index++){
        if (checkpoints[index]->checkpoint_text() == checkpoint_text){
            return index;
        }
    }
    throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "There is no checkpoint with this text: " + checkpoint_text);
}

//  Whether the player stands where a flight to a Pokemon Center ends.
static bool starts_at_pokecenter(size_t checkpoint_index){
    return ALL_AUTO_STORY_CHECKPOINT_LIST()[checkpoint_index]->start_text().find("okecenter") != std::string::npos;
}

//  For the overlay and Discord: the segment is the part of the story, the checkpoint a step of it.
static void tell_checkpoint(size_t checkpoint_index){
    const size_t checkpoints = ALL_AUTO_STORY_CHECKPOINT_LIST().size();
    const size_t segment = segment_of_checkpoint(checkpoint_index);
    size_t begin = checkpoint_index;
    while (begin > 0 && segment_of_checkpoint(begin - 1) == segment){
        begin--;
    }
    size_t end = checkpoint_index + 1;
    while (end < checkpoints && segment_of_checkpoint(end) == segment){
        end++;
    }

    const std::string id = std::to_string(segment);
    if (AIPlaysAll::story_progress().part_id != id){
        AIPlaysAll::story_progress_part(
            0, id, ALL_AUTO_STORY_SEGMENT_LIST()[segment]->name(),
            segment + 1, ALL_AUTO_STORY_SEGMENT_LIST().size(),
            badges_before_checkpoint(checkpoint_index)
        );
    }
    AIPlaysAll::story_progress_step(
        checkpoint_index - begin + 1, end - begin,
        "Goal: " + ALL_AUTO_STORY_CHECKPOINT_LIST()[checkpoint_index]->end_text()
    );
}

AutoStory_Descriptor::AutoStory_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonSV:AutoStory",
        STRING_POKEMON + " SV", "Auto Story",
        "Programs/PokemonSV/AutoStory.html",
        "Progress through the mainstory of SV.",
        PanelQualityStanding::OFFICIAL,
        ProgramControllerClass::StandardController_RequiresPrecision,
        FeedbackType::VIDEO_AUDIO,
        AllowCommandsWhenRunning::DISABLE_COMMANDS,
        {
            "PokemonSV/AreaZero",
        }
    )
{}

std::unique_ptr<StatsTracker> AutoStory_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new AutoStoryStats());
}



AutoStory::~AutoStory(){
    STORY_SECTION.remove_listener(*this);
    GO_ON_WITH_MAIN_STORY.remove_listener(*this);
    MAIN_STORY_TEAM.remove_listener(*this);
    STARTPOINT_TUTORIAL.remove_listener(*this);
    ENDPOINT_TUTORIAL.remove_listener(*this);
    STARTPOINT_MAINSTORY.remove_listener(*this);
    ENDPOINT_MAINSTORY.remove_listener(*this);    
    START_AT_LAST_SAVE.remove_listener(*this);
    LAST_SAVE.remove_listener(*this);
    ENABLE_TEST_CHECKPOINTS.remove_listener(*this);
    ENABLE_MISC_TEST.remove_listener(*this);
    TEST_PBF_LEFT_JOYSTICK.remove_listener(*this);
    TEST_PBF_JOYSTICK2.remove_listener(*this);
    TEST_CURRENT_DIRECTION.remove_listener(*this);
    TEST_CHANGE_DIRECTION.remove_listener(*this);    
}

AutoStory::AutoStory()
    : LANGUAGE(
        "<b>Game Language:</b><br>The program also chooses it for a new game.",
        PokemonSwSh::IV_READER().languages(),
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    , STORY_SECTION(
        "<b>Story Section:</b>",
        {
            {StorySection::TUTORIAL,    "tutorial",           "Tutorial"},
            {StorySection::MAIN_STORY,  "main-story",              "Main Story"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        StorySection::TUTORIAL
    )    
    , STARTPOINT_TUTORIAL(
        "<b>Start Segment:</b>", //<br>Program will start with this segment.
        TUTORIAL_SEGMENTS_SELECT_DATABASE(),
        LockMode::LOCK_WHILE_RUNNING,
        "0"
    )
    , ENDPOINT_TUTORIAL(
        "<b>End Segment:</b>", //<br>Program will stop after completing this segment.
        TUTORIAL_SEGMENTS_SELECT_DATABASE(),
        LockMode::UNLOCK_WHILE_RUNNING,
        std::to_string(INDEX_OF_LAST_TUTORIAL_SEGMENT)
    )   
    , STARTPOINT_MAINSTORY(
        "<b>Start Segment:</b>", //<br>Program will start with this segment.
        MAINSTORY_SEGMENTS_SELECT_DATABASE(),
        LockMode::UNLOCK_WHILE_RUNNING,
        std::to_string(INDEX_OF_LAST_TUTORIAL_SEGMENT+1)
    )
    , ENDPOINT_MAINSTORY(
        "<b>End Segment:</b>", //<br>Program will stop after completing this segment.
        MAINSTORY_SEGMENTS_SELECT_DATABASE(),
        LockMode::UNLOCK_WHILE_RUNNING,
        std::to_string(ALL_SEGMENTS_SELECT_DATABASE()->case_list().size()-1)
    )       
    , START_CHECKPOINT_TUTORIAL(
        "<b>Start Checkpoint:</b>", //<br>Program will start with this checkpoint.
        TUTORIAL_CHECKPOINTS_SELECT_DATABASE(),
        LockMode::LOCK_WHILE_RUNNING,
        "0"
    )
    , END_CHECKPOINT_TUTORIAL(
        "<b>End Checkpoint:</b>", //<br>Program will stop after completing this checkpoint.
        TUTORIAL_CHECKPOINTS_SELECT_DATABASE(),
        LockMode::UNLOCK_WHILE_RUNNING,
        std::to_string(INDEX_OF_LAST_TUTORIAL_CHECKPOINT)
    ) 
    , START_CHECKPOINT_MAINSTORY(
        "<b>Start Checkpoint:</b>", //<br>Program will start with this checkpoint.
        MAINSTORY_CHECKPOINTS_SELECT_DATABASE(),
        LockMode::LOCK_WHILE_RUNNING,
        std::to_string(INDEX_OF_LAST_TUTORIAL_CHECKPOINT+1)
    )
    , END_CHECKPOINT_MAINSTORY(
        "<b>End Checkpoint:</b>", //<br>Program will stop after completing this checkpoint.
        MAINSTORY_CHECKPOINTS_SELECT_DATABASE(),
        LockMode::UNLOCK_WHILE_RUNNING,
        std::to_string(ALL_CHECKPOINTS_SELECT_DATABASE()->case_list().size()-1)
    ) 
    , START_AT_LAST_SAVE(
        "<b>Go on from the Last Save:</b><br>"
        "The program last saved at this start point. On: it first loads that save, also when the game is open, "
        "and goes on from there. What was played after it is lost.<br>"
        "Off: it starts at the beginning of the start point, with the game as it is now.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , LAST_SAVE(
        "<b>Last Save:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        0
    )
    , GO_ON_WITH_MAIN_STORY(
        "<b>Go on with the Main Story: (experimental)</b><br>"
        "After the tutorial the program flies to the west of Mesagoza by itself and plays the main story too, so the whole story takes one run. "
        "Off: it stops after the tutorial.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    , MAIN_STORY_TEAM(
        "<b>Team for the Main Story:</b><br>"
        "Your starter is trained on the way, and the program chooses a move for each opponent. "
        "The Gardevoir you train yourself, and it wins with its first move.",
        {
            {MainStoryTeam::MY_STARTER, "my-starter",   "My starter (experimental)"},
            {MainStoryTeam::GARDEVOIR,  "gardevoir",    "Level 100 Gardevoir"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        MainStoryTeam::MY_STARTER
    )
    , EXTRA_LEVELS(
        "<b>Extra Levels:</b><br>"
        "Train your starter so many levels higher than planned, at each place where it trains. For when it keeps losing.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 50
    )
    , CATCH_AS_SPEEDRUNNERS(
        "<b>Catch the " + STRING_POKEMON + " of Speedrunners: (experimental)</b><br>"
        "On its way the program flies to Los Platos once, for a Flamigo from the ponds there and a Lechonk if it meets one. "
        "Before the last base of Team Star it looks for a Hawlucha or a Scyther. "
        "They join your party, and your starter goes on battling. It needs some Poké Balls and about 10 minutes.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , STARTER_NOTE{
        "Your starter has to be the first " + STRING_POKEMON + " of your party, and the right one has to be chosen at \"Starter " + STRING_POKEMON + "\". "
        "The bases of Team Star let you in with three " + STRING_POKEMON + " or more: if the party has fewer, the program catches wild ones first, so keep some Poké Balls. "
        "The program trains it at eight places in the story, heals it at the " + STRING_POKEMON + " Centers and sets its moves. "
        "From level 37 on it flies to better places for that, at Medali and in the North Province, and rides there the first time. "
        "The training takes an estimated 40 to 65 hours in all, on top of the story. "
        "Sprigatito needs the most."
    }
    , SETUP_NOTE{
        "NOTE: Make sure you have selected the correct Start Point. "
        "Make sure your player character is in the exact correct start position for that Start Point, "
        "especially if your start point is NOT at the beginning of the Tutorial/Main Story. "
        "Read the Start Point's description to help with finding the correct start position. "
        "For Start Points that are at Pokecenters, ensure that you fly there so that your character is in the exactly correct start position."
    }    
    , MAINSTORY_NOTE{
        "Ensure you have a level 100 Gardevoir with the moves in the following order: Moonblast, Mystical Fire, Psychic, Misty Terrain. "
        "Ensure PP is maxed out (Moonblast should have 24 PP). Ensure Modest nature with max Special Attack and Speed EVs, with max IVs. "
        "After vitamins, mint and hypertraining, the stats should be as follows: HP 277, Attack [doesn't matter], Defense 167, Speed 259, Sp. Def 266, Sp. Atk 383.<br>"
        "Also, make sure you have two other strong pokemon (e.g. level 100 Talonflames), ideally with a strong first move (e.g. Acrobatics for Talonflame).<br>"
        "Refer to the documentation on github for more details."
    }
    , START_DESCRIPTION(
        ""
    )
    , END_DESCRIPTION(
        ""
    ) 
    , START_CHECKPOINT_DESCRIPTION(
        ""
    )
    , END_CHECKPOINT_DESCRIPTION(
        ""
    )    
    , PLAYER_LOOK(
        "<b>Player Look:</b><br>For a new game: 1 to 4 along the top row of the game's choices, 5 to 8 along the bottom.",
        {
            {PlayerLook::LOOK_1,    "look-1",   "1: Short brown hair"},
            {PlayerLook::LOOK_2,    "look-2",   "2: Short black hair, dark skin"},
            {PlayerLook::LOOK_3,    "look-3",   "3: Brown hair with a braid"},
            {PlayerLook::LOOK_4,    "look-4",   "4: Black hair with a braid, dark skin"},
            {PlayerLook::LOOK_5,    "look-5",   "5: Short blond hair"},
            {PlayerLook::LOOK_6,    "look-6",   "6: Short brown hair, tanned skin"},
            {PlayerLook::LOOK_7,    "look-7",   "7: Blond hair with a braid"},
            {PlayerLook::LOOK_8,    "look-8",   "8: Brown hair with a braid, tanned skin"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        PlayerLook::LOOK_1
    )
    , PLAYER_NAME(
        false,
        "<b>Player Name:</b><br>For a new game. Letters and digits: at most 12, or 6 in Japanese, Korean and Chinese.",
        LockMode::LOCK_WHILE_RUNNING,
        "Player",
        "Player"
    )
    , STARTERCHOICE(
        "<b>Starter " + STRING_POKEMON + ":</b>",
        {
            {StarterChoice::SPRIGATITO,         "sprigatito",           "Sprigatito (Grass)"},
            {StarterChoice::FUECOCO,            "fuecoco",              "Fuecoco (Fire)"},
            {StarterChoice::QUAXLY,             "quaxly",               "Quaxly (Water)"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        StarterChoice::FUECOCO
    )
    , ENABLE_ADVANCED_MODE(
        "<b>Advanced mode:</b><br>"
        "Select the start/end checkpoints instead of segments. i.e. finer control over start/end points.",
        LockMode::UNLOCK_WHILE_RUNNING,
        false
    ) 
    , CHANGE_SETTINGS(
        "<b>Pre-check: Update game settings:</b><br>"
        "This is to ensure the game has the correct settings, particularly with Autosave turned off, and Camera Support off.<br>"
        "WARNING: if you disable this, make sure you manually set the in-game settings as laid out in the wiki.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    , ENSURE_TIME_UNSYNCED(
        "<b>Pre-check: Ensure time unsynced:</b><br>"
        "This is to ensure the Switch has time unsynced from the internet, so it can be changed. If it is synced, the program turns that off. This is run prior to the main story.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    , ENSURE_CORRECT_MOVES(
        "<b>Pre-check: Ensure correct moves:</b><br>"
        "This is to ensure the lead Gardevoir has the correct moves in the correct order: Moonblast, Mystical Fire, Psychic, Misty Terrain. This is run prior to the main story.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    , ENSURE_MINIMAP_UNLOCKED(
        "<b>Pre-check: Ensure the minimap is unlocked:</b><br>"
        "This is to ensure the minimap is unlocked. We use it to detect our direction.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    //  FireRed and LeafGreen stop after 3. Here some checkpoints fail often by themselves (012
    //  one time in four), and most go on after a reset. 10 in a row are then no bad luck any more.
    , SAME_FAILURE_LIMIT(
        "<b>Stop after the Same Error:</b><br>"
        "Stop when a checkpoint fails this many times in a row with the same error, "
        "or twice as many times with different errors. 0: only after 100 tries.",
        LockMode::LOCK_WHILE_RUNNING,
        10, 0, 100
    )
    , RESTART_AFTER_ERROR(
        "<b>Start again by itself after an error:</b><br>When the program stops because something in the game "
        "went wrong, the programs page presses Start again after a minute and the story goes on from the save. "
        "At most 3 times an hour. Never after Stop, or in a new game before its first save. When the board comes "
        "loose from this computer in the middle of a run, it starts again once the board is back.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , GO_HOME_WHEN_DONE(true)
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(30))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
    , m_advanced_options(
        "<font size=4><b>Advanced Options: (developer only)</b></font>"
    )
    , m_advanced_options_end(
        ""
    )    
    , ENABLE_TEST_CHECKPOINTS(
        "<b>TEST: test_checkpoints():</b>",
        LockMode::UNLOCK_WHILE_RUNNING,
        false
    )   
    , START_CHECKPOINT(
        "--Start checkpoint:<br>Start testing with this checkpoint number.",
        LockMode::UNLOCK_WHILE_RUNNING,
        0
    )    
    , END_CHECKPOINT(
        "--End checkpoint:<br>Stop testing when done this checkpoint number.",
        LockMode::UNLOCK_WHILE_RUNNING,
        11
    )     
    , LOOP_CHECKPOINT(
        "--Loop checkpoints:<br>Loop the checkpoints from \"Start loop\" to \"End loop\", inclusive. Loop these checkpoints this number of times.",
        LockMode::UNLOCK_WHILE_RUNNING,
        1, 1
    )
    , START_LOOP(
        "--Start loop:<br>Start looping with this checkpoint number.",
        LockMode::UNLOCK_WHILE_RUNNING,
        0
    )    
    , END_LOOP(
        "--End loop:<br>Stop looping when done this checkpoint number.",
        LockMode::UNLOCK_WHILE_RUNNING,
        11
    )      
    , ENABLE_MISC_TEST(
        "<b>TEST: Miscellaneous test code:</b>",
        LockMode::UNLOCK_WHILE_RUNNING,
        false
    )       
    , FORWARD_TICKS(
        "--FORWARD_TICKS:",
        LockMode::UNLOCK_WHILE_RUNNING,
        0
    )   
    , TEST_PBF_LEFT_JOYSTICK(
        "<b>TEST: pbf_move_left_joystick():</b>",
        LockMode::UNLOCK_WHILE_RUNNING,
        false
    )     
    , X_MOVE(
        "--X_MOVE:<br>x = -1 : left, x = 0 : neutral, x = +1 : right.",
        LockMode::UNLOCK_WHILE_RUNNING,
        0
    )     
    , Y_MOVE(
        "--Y_MOVE:<br>y = -1 : down, y = 0 : neutral, y = +1 : up.",
        LockMode::UNLOCK_WHILE_RUNNING,
        0
    )   
    , HOLD(
        "--HOLD (ms):",
        LockMode::UNLOCK_WHILE_RUNNING,
        0
    )    
    , RELEASE(
        "--RELEASE (ms):",
        LockMode::UNLOCK_WHILE_RUNNING,
        0
    )
    , TEST_PBF_JOYSTICK2(
        "<b>TEST2: pbf_move_joystick():</b>",
        LockMode::UNLOCK_WHILE_RUNNING,
        false
    )     
    , X_MOVE2(
        "--X_MOVE:<br>x = -1 : left, x = 0 : neutral, x = +1 : right.",
        LockMode::UNLOCK_WHILE_RUNNING,
        0
    )     
    , Y_MOVE2(
        "--Y_MOVE:<br>y = -1 : down, y = 0 : neutral, y = +1 : up.",
        LockMode::UNLOCK_WHILE_RUNNING,
        0
    )   
    , HOLD2(
        "--HOLD (ms):",
        LockMode::UNLOCK_WHILE_RUNNING,
        0
    )    
    , RELEASE2(
        "--RELEASE (ms):",
        LockMode::UNLOCK_WHILE_RUNNING,
        0
    )    
    , TEST_CURRENT_DIRECTION(
        "<b>TEST: get_current_direction():</b>",
        LockMode::UNLOCK_WHILE_RUNNING,
        false
    ) 
    , TEST_CHANGE_DIRECTION(
        "<b>TEST: change_direction():</b>",
        LockMode::UNLOCK_WHILE_RUNNING,
        false
    )         
    , DIR_RADIANS(
        "direction in radians",
        LockMode::UNLOCK_WHILE_RUNNING,
        0
    )   
    , FLYPOINT_TYPE(
        "<b>Flypoint type:</b><br>"
        "For print_flypoint_location() and move_cursor_to_position_offset_from_flypoint()",
        {
            {FlyPoint::POKECENTER,         "pokecenter",           "Pokecenter"},
            {FlyPoint::FAST_TRAVEL,            "fast-travel",              "Fast Travel"},
        },
        LockMode::UNLOCK_WHILE_RUNNING,
        FlyPoint::POKECENTER
    )   
    , TEST_FLYPOINT_LOCATIONS(
        "<b>TEST: print_flypoint_location():</b>",
        LockMode::UNLOCK_WHILE_RUNNING,
        false
    ) 
    , TEST_MOVE_CURSOR_OFFSET_FROM_FLYPOINT(
        "<b>TEST: move_cursor_to_position_offset_from_flypoint():</b>",
        LockMode::UNLOCK_WHILE_RUNNING,
        false
    )
    , X_OFFSET(
        "X offset from flypoint",
        LockMode::UNLOCK_WHILE_RUNNING,
        0
    )
    , Y_OFFSET(
        "Y offset from flypoint",
        LockMode::UNLOCK_WHILE_RUNNING,
        0
    )
    , TEST_YOLO_BOX(
        "<b>TEST: get_yolo_box():</b>",
        LockMode::UNLOCK_WHILE_RUNNING,
        false
    )
    , YOLO_PATH(
        false,
        "<b>YOLO Path:</b>", 
        LockMode::LOCK_WHILE_RUNNING, 
        "PokemonSV/AreaZero/A0-station-2.onnx",
        "<.onnx file>"
    )
    , TARGET_LABEL(
        false,
        "<b>YOLO Object Label:</b>", 
        LockMode::LOCK_WHILE_RUNNING, 
        "rock-1",
        "<target label>"
    )
{

    if (STATIC_GLOBALS.DEVELOPER_MODE){
        PA_ADD_OPTION(m_advanced_options);

        PA_ADD_OPTION(TEST_YOLO_BOX);
        PA_ADD_OPTION(YOLO_PATH);
        PA_ADD_OPTION(TARGET_LABEL);

        PA_ADD_OPTION(FLYPOINT_TYPE);
        PA_ADD_OPTION(TEST_FLYPOINT_LOCATIONS);
        PA_ADD_OPTION(TEST_MOVE_CURSOR_OFFSET_FROM_FLYPOINT);
        PA_ADD_OPTION(X_OFFSET);
        PA_ADD_OPTION(Y_OFFSET);

        PA_ADD_OPTION(TEST_CURRENT_DIRECTION);
        PA_ADD_OPTION(TEST_CHANGE_DIRECTION);
        PA_ADD_OPTION(DIR_RADIANS);    

        PA_ADD_OPTION(TEST_PBF_LEFT_JOYSTICK);
        PA_ADD_OPTION(X_MOVE);
        PA_ADD_OPTION(Y_MOVE);
        PA_ADD_OPTION(HOLD);
        PA_ADD_OPTION(RELEASE);  

        PA_ADD_OPTION(TEST_PBF_JOYSTICK2);
        PA_ADD_OPTION(X_MOVE2);
        PA_ADD_OPTION(Y_MOVE2);
        PA_ADD_OPTION(HOLD2);
        PA_ADD_OPTION(RELEASE2);              

        PA_ADD_OPTION(ENABLE_TEST_CHECKPOINTS);
        PA_ADD_OPTION(START_CHECKPOINT);
        PA_ADD_OPTION(END_CHECKPOINT);
        PA_ADD_OPTION(LOOP_CHECKPOINT);
        PA_ADD_OPTION(START_LOOP);
        PA_ADD_OPTION(END_LOOP);


        PA_ADD_OPTION(ENABLE_MISC_TEST);
        PA_ADD_OPTION(m_advanced_options_end);
    }


    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(SETUP_NOTE);
    PA_ADD_OPTION(STORY_SECTION);

    PA_ADD_OPTION(MAIN_STORY_TEAM);
    PA_ADD_OPTION(STARTER_NOTE);
    PA_ADD_OPTION(EXTRA_LEVELS);
    PA_ADD_OPTION(CATCH_AS_SPEEDRUNNERS);

    PA_ADD_OPTION(STARTPOINT_TUTORIAL);
    PA_ADD_OPTION(MAINSTORY_NOTE);
    PA_ADD_OPTION(STARTPOINT_MAINSTORY);
    PA_ADD_OPTION(START_AT_LAST_SAVE);
    PA_ADD_OPTION(LAST_SAVE);
    PA_ADD_OPTION(START_DESCRIPTION);
    PA_ADD_OPTION(ENDPOINT_TUTORIAL);
    PA_ADD_OPTION(ENDPOINT_MAINSTORY);
    PA_ADD_OPTION(END_DESCRIPTION);    

    PA_ADD_OPTION(START_CHECKPOINT_TUTORIAL);
    PA_ADD_OPTION(START_CHECKPOINT_MAINSTORY);
    PA_ADD_OPTION(START_CHECKPOINT_DESCRIPTION);
    PA_ADD_OPTION(END_CHECKPOINT_TUTORIAL);
    PA_ADD_OPTION(END_CHECKPOINT_MAINSTORY);
    PA_ADD_OPTION(END_CHECKPOINT_DESCRIPTION);
    PA_ADD_OPTION(GO_ON_WITH_MAIN_STORY);

    PA_ADD_OPTION(PLAYER_LOOK);
    PA_ADD_OPTION(PLAYER_NAME);
    PA_ADD_OPTION(STARTERCHOICE);

    PA_ADD_OPTION(SAME_FAILURE_LIMIT);
    PA_ADD_OPTION(RESTART_AFTER_ERROR);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);

    PA_ADD_OPTION(ENABLE_ADVANCED_MODE);
    PA_ADD_OPTION(CHANGE_SETTINGS);
    PA_ADD_OPTION(ENSURE_TIME_UNSYNCED);
    PA_ADD_OPTION(ENSURE_CORRECT_MOVES);
    PA_ADD_OPTION(ENSURE_MINIMAP_UNLOCKED);
    
    PA_ADD_OPTION(NOTIFICATIONS);


    AutoStory::on_config_value_changed(this);

    STORY_SECTION.add_listener(*this);
    GO_ON_WITH_MAIN_STORY.add_listener(*this);
    MAIN_STORY_TEAM.add_listener(*this);
    STARTPOINT_TUTORIAL.add_listener(*this);
    ENDPOINT_TUTORIAL.add_listener(*this);
    STARTPOINT_MAINSTORY.add_listener(*this);
    ENDPOINT_MAINSTORY.add_listener(*this);    

    START_AT_LAST_SAVE.add_listener(*this);
    LAST_SAVE.add_listener(*this);

    START_CHECKPOINT_TUTORIAL.add_listener(*this);
    END_CHECKPOINT_TUTORIAL.add_listener(*this);
    START_CHECKPOINT_MAINSTORY.add_listener(*this);
    END_CHECKPOINT_MAINSTORY.add_listener(*this);  

    ENABLE_ADVANCED_MODE.add_listener(*this); 

    ENABLE_TEST_CHECKPOINTS.add_listener(*this);
    ENABLE_MISC_TEST.add_listener(*this);
    TEST_PBF_LEFT_JOYSTICK.add_listener(*this);
    TEST_PBF_JOYSTICK2.add_listener(*this);
    TEST_CURRENT_DIRECTION.add_listener(*this);
    TEST_CHANGE_DIRECTION.add_listener(*this);
}

void AutoStory::on_config_value_changed(void* object){
    // ConfigOptionState state = (STARTPOINT_TUTORIAL.index() <= 1 && STORY_SECTION == StorySection::TUTORIAL)
    //     ? ConfigOptionState::ENABLED
    //     : ConfigOptionState::HIDDEN;
    // STARTERCHOICE.set_visibility(state);

    bool tutorial_segments = STORY_SECTION == StorySection::TUTORIAL && !ENABLE_ADVANCED_MODE;
    bool tutorial_checkpoints = STORY_SECTION == StorySection::TUTORIAL && ENABLE_ADVANCED_MODE;
    bool mainstory_segments = STORY_SECTION == StorySection::MAIN_STORY && !ENABLE_ADVANCED_MODE;
    bool mainstory_checkpoints = STORY_SECTION == StorySection::MAIN_STORY && ENABLE_ADVANCED_MODE;

    STARTPOINT_TUTORIAL.set_visibility(tutorial_segments ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
    ENDPOINT_TUTORIAL.set_visibility(tutorial_segments ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
    STARTPOINT_MAINSTORY.set_visibility(mainstory_segments ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
    ENDPOINT_MAINSTORY.set_visibility(mainstory_segments ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);

    START_CHECKPOINT_TUTORIAL.set_visibility(tutorial_checkpoints ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
    END_CHECKPOINT_TUTORIAL.set_visibility(tutorial_checkpoints ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
    START_CHECKPOINT_MAINSTORY.set_visibility(mainstory_checkpoints ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
    END_CHECKPOINT_MAINSTORY.set_visibility(mainstory_checkpoints ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);

    //  AIPlaysAll: only the start of the story makes the choices of a new game.
    const bool new_game =
        (tutorial_segments && get_start_segment_index() == 0) ||
        (tutorial_checkpoints && get_start_checkpoint_index() == 0);
    PLAYER_LOOK.set_visibility(new_game ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
    PLAYER_NAME.set_visibility(new_game ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);

    //  AIPlaysAll
    LAST_SAVE.set_visibility(ConfigOptionState::HIDDEN);
    START_AT_LAST_SAVE.set_visibility(
        start_point_has_last_save() ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN
    );

    const bool my_starter = MAIN_STORY_TEAM == MainStoryTeam::MY_STARTER;
    const bool main_story = STORY_SECTION == StorySection::MAIN_STORY;
    const bool to_the_end_of_the_tutorial = ENABLE_ADVANCED_MODE
        ? get_end_checkpoint_index() == INDEX_OF_LAST_TUTORIAL_CHECKPOINT
        : get_end_segment_index() == INDEX_OF_LAST_TUTORIAL_SEGMENT;
    GO_ON_WITH_MAIN_STORY.set_visibility(
        to_the_end_of_the_tutorial && my_starter ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN
    );
    MAIN_STORY_TEAM.set_visibility(
        main_story || to_the_end_of_the_tutorial ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN
    );
    const bool plays_with_starter = (main_story && my_starter) || goes_on_with_main_story();
    STARTER_NOTE.set_visibility(plays_with_starter ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
    EXTRA_LEVELS.set_visibility(plays_with_starter ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
    CATCH_AS_SPEEDRUNNERS.set_visibility(plays_with_starter ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
    ENSURE_CORRECT_MOVES.set_visibility(my_starter ? ConfigOptionState::HIDDEN : ConfigOptionState::ENABLED);

    MAINSTORY_NOTE.set_visibility(main_story && !my_starter ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
    START_DESCRIPTION.set_text(start_segment_description());
    END_DESCRIPTION.set_text(end_segment_description());
    START_CHECKPOINT_DESCRIPTION.set_text(start_checkpoint_description());
    END_CHECKPOINT_DESCRIPTION.set_text(end_checkpoint_description());

    START_DESCRIPTION.set_visibility(!ENABLE_ADVANCED_MODE ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
    END_DESCRIPTION.set_visibility(!ENABLE_ADVANCED_MODE ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
    START_CHECKPOINT_DESCRIPTION.set_visibility(ENABLE_ADVANCED_MODE ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
    END_CHECKPOINT_DESCRIPTION.set_visibility(ENABLE_ADVANCED_MODE ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
    // CHANGE_SETTINGS.set_visibility(ENABLE_ADVANCED_MODE ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);

    if (ENABLE_TEST_CHECKPOINTS){
        START_CHECKPOINT.set_visibility(ConfigOptionState::ENABLED);
        END_CHECKPOINT.set_visibility(ConfigOptionState::ENABLED);
        LOOP_CHECKPOINT.set_visibility(ConfigOptionState::ENABLED);
        START_LOOP.set_visibility(ConfigOptionState::ENABLED);
        END_LOOP.set_visibility(ConfigOptionState::ENABLED);
    }else{
        START_CHECKPOINT.set_visibility(ConfigOptionState::DISABLED);
        END_CHECKPOINT.set_visibility(ConfigOptionState::DISABLED);
        LOOP_CHECKPOINT.set_visibility(ConfigOptionState::DISABLED);
        START_LOOP.set_visibility(ConfigOptionState::DISABLED);
        END_LOOP.set_visibility(ConfigOptionState::DISABLED);
    }


    if (ENABLE_MISC_TEST){
        FORWARD_TICKS.set_visibility(ConfigOptionState::ENABLED);
    }else{
        FORWARD_TICKS.set_visibility(ConfigOptionState::DISABLED);
    }

    if (TEST_PBF_LEFT_JOYSTICK){
        X_MOVE.set_visibility(ConfigOptionState::ENABLED);
        Y_MOVE.set_visibility(ConfigOptionState::ENABLED);
        HOLD.set_visibility(ConfigOptionState::ENABLED);
        RELEASE.set_visibility(ConfigOptionState::ENABLED);
    }else{
        X_MOVE.set_visibility(ConfigOptionState::DISABLED);
        Y_MOVE.set_visibility(ConfigOptionState::DISABLED);
        HOLD.set_visibility(ConfigOptionState::DISABLED);
        RELEASE.set_visibility(ConfigOptionState::DISABLED);      
    }   

    if (TEST_PBF_JOYSTICK2){
        X_MOVE2.set_visibility(ConfigOptionState::ENABLED);
        Y_MOVE2.set_visibility(ConfigOptionState::ENABLED);
        HOLD2.set_visibility(ConfigOptionState::ENABLED);
        RELEASE2.set_visibility(ConfigOptionState::ENABLED);
    }else{
        X_MOVE2.set_visibility(ConfigOptionState::DISABLED);
        Y_MOVE2.set_visibility(ConfigOptionState::DISABLED);
        HOLD2.set_visibility(ConfigOptionState::DISABLED);
        RELEASE2.set_visibility(ConfigOptionState::DISABLED);      
    }     


    if (TEST_CHANGE_DIRECTION){
        DIR_RADIANS.set_visibility(ConfigOptionState::ENABLED);
    }else{
        DIR_RADIANS.set_visibility(ConfigOptionState::DISABLED);  
    }        


}






void AutoStory::test_checkpoints(
    SingleSwitchProgramEnvironment& env,
    VideoStream& stream,
    ProControllerContext& context,
    int start, int end, 
    int loop, int start_loop, int end_loop
){
    AutoStoryStats& stats = env.current_stats<AutoStoryStats>();
    // EventNotificationOption& notif_status_update = NOTIFICATION_STATUS_UPDATE;
    // Language language = LANGUAGE;
    // StarterChoice starter_choice = STARTERCHOICE;
    AutoStoryOptions options = story_options();

    // std::vector<std::function<void()>> checkpoint_list;
    // checkpoint_list.push_back([&](){checkpoint_00(env, context);});
    // checkpoint_list.push_back([&](){checkpoint_01(env, context, notif_status_update, notif_error_recoverable, stats, checkpoint_text, language);});
    // checkpoint_list.push_back([&](){checkpoint_02(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_03(env, context, notif_status_update, notif_error_recoverable, stats, checkpoint_text, language, starter_choice);});
    // checkpoint_list.push_back([&](){checkpoint_04(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_05(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_06(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_07(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_08(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_09(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_10(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_11(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_12(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_13(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_14(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_15(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_16(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_17(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_18(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_19(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_20(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_21(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_22(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_23(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_24(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_25(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_26(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_27(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_28(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_29(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_30(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_31(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_32(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_33(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_34(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_35(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_36(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_37(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_38(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_39(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_40(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_41(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_42(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_43(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_44(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_45(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_46(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_47(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_48(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_49(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_50(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_51(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_52(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_53(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_54(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_55(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_56(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_57(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_58(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_59(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_60(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_61(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_62(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_63(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_64(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_65(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_66(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_67(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_68(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_69(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_70(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_71(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_72(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_73(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_74(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_75(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_76(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_77(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_78(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_79(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_80(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_81(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_82(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_83(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_84(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_85(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_86(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_87(env, context, notif_status_update, notif_error_recoverable, stats, checkpoint_text, language, starter_choice);});
    // checkpoint_list.push_back([&](){checkpoint_88(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_89(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_90(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_91(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_92(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_93(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_94(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_95(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_96(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_97(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_98(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_99(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_100(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_101(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_102(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_103(env, context, notif_status_update, notif_error_recoverable, stats);});
    // checkpoint_list.push_back([&](){checkpoint_104(env, context, notif_status_update, notif_error_recoverable, stats);});
    // // checkpoint_list.push_back([&](){checkpoint_105(env, context, notif_status_update, notif_error_recoverable, stats);});
    
    
    if (end == 0){
        end = start;
    }
    stream.log("test_checkpoints: start: " + std::to_string(start) + ", end:" + std::to_string(end));
    for (int checkpoint = start; checkpoint <= end; checkpoint++){
        if (checkpoint == 0){
            stream.log("checkpoint_0");
            ALL_AUTO_STORY_CHECKPOINT_LIST()[checkpoint]->run_checkpoint(env, context, options, stats);
            // checkpoint_list[checkpoint]();
            continue;
        }
        bool has_minimap = true;
        if (checkpoint < 3){
            has_minimap = false;
        }
        
        const size_t DIGITS = 3;
        std::string number = std::to_string(checkpoint);
        if (number.size() < DIGITS){
            number = std::string(DIGITS - number.size(), '0') + number;
        }        
        if (checkpoint >= start_loop && checkpoint <= end_loop){
            for (int i = 0; i < loop; i++){
                if (i > 0){
                    try{
                        reset_game(env.program_info(), env.console, context);
                        enter_menu_from_overworld(env.program_info(), env.console, context, -1, MenuSide::NONE, has_minimap);
                        // we wait 5 seconds then save, so that the initial conditions are slightly different on each reset.
                        env.log("Wait 5 seconds.");
                        context.wait_for(Milliseconds(5 * 1000));
                    }catch (...){
                        // try one more time
                        reset_game(env.program_info(), env.console, context);
                        enter_menu_from_overworld(env.program_info(), env.console, context, -1, MenuSide::NONE, has_minimap);
                        // we wait 5 seconds then save, so that the initial conditions are slightly different on each reset.
                        env.log("Wait 5 seconds.");
                        context.wait_for(Milliseconds(5 * 1000));                        

                    }
                }
                stream.log("checkpoint_" + number + ": loop " + std::to_string(i));
                // checkpoint_list[checkpoint]();
                ALL_AUTO_STORY_CHECKPOINT_LIST()[checkpoint]->run_checkpoint(env, context, options, stats);
            } 
        }else{
            stream.log("checkpoint_" + number + ".");
            ALL_AUTO_STORY_CHECKPOINT_LIST()[checkpoint]->run_checkpoint(env, context, options, stats);
            // checkpoint_list[checkpoint]();            
        }
       
    }
    
}

std::string AutoStory::start_segment_description(){
    if (const size_t checkpoint_index = get_start_checkpoint_in_segment()){
        return "    Start: " + ALL_AUTO_STORY_CHECKPOINT_LIST()[checkpoint_index]->start_text();
    }
    return "    " + ALL_AUTO_STORY_SEGMENT_LIST()[get_start_segment_index()]->start_text();
}

std::string AutoStory::end_segment_description(){
    return "    " + ALL_AUTO_STORY_SEGMENT_LIST()[get_last_segment_index()]->end_text();
}

size_t AutoStory::get_start_segment_index(){
    const bool main_story = STORY_SECTION == StorySection::MAIN_STORY;
    return story_index(
        main_story,
        main_story ? STARTPOINT_MAINSTORY.index() : STARTPOINT_TUTORIAL.index(),
        INDEX_OF_LAST_TUTORIAL_SEGMENT + 1
    );
}

size_t AutoStory::get_end_segment_index(){
    const bool main_story = STORY_SECTION == StorySection::MAIN_STORY;
    return story_index(
        main_story,
        main_story ? ENDPOINT_MAINSTORY.index() : ENDPOINT_TUTORIAL.index(),
        INDEX_OF_LAST_TUTORIAL_SEGMENT + 1
    );
}

std::string AutoStory::start_checkpoint_description(){
    const size_t checkpoint_index = get_start_checkpoint_index();
    return "    Start: " + ALL_AUTO_STORY_CHECKPOINT_LIST()[checkpoint_index]->start_text();
}

std::string AutoStory::end_checkpoint_description(){
    const size_t checkpoint_index = get_last_checkpoint_index();
    return "    End: " + ALL_AUTO_STORY_CHECKPOINT_LIST()[checkpoint_index]->end_text();
}

size_t AutoStory::get_start_checkpoint_index(){
    const bool main_story = STORY_SECTION == StorySection::MAIN_STORY;
    return story_index(
        main_story,
        main_story ? START_CHECKPOINT_MAINSTORY.index() : START_CHECKPOINT_TUTORIAL.index(),
        INDEX_OF_LAST_TUTORIAL_CHECKPOINT + 1
    );
}

size_t AutoStory::get_end_checkpoint_index(){
    const bool main_story = STORY_SECTION == StorySection::MAIN_STORY;
    return story_index(
        main_story,
        main_story ? END_CHECKPOINT_MAINSTORY.index() : END_CHECKPOINT_TUTORIAL.index(),
        INDEX_OF_LAST_TUTORIAL_CHECKPOINT + 1
    );
}

bool AutoStory::goes_on_with_main_story(){
    if (STORY_SECTION != StorySection::TUTORIAL || !GO_ON_WITH_MAIN_STORY || MAIN_STORY_TEAM != MainStoryTeam::MY_STARTER){
        return false;
    }
    return ENABLE_ADVANCED_MODE
        ? get_end_checkpoint_index() == INDEX_OF_LAST_TUTORIAL_CHECKPOINT
        : get_end_segment_index() == INDEX_OF_LAST_TUTORIAL_SEGMENT;
}
size_t AutoStory::get_last_segment_index(){
    return goes_on_with_main_story()
        ? story_index(true, ENDPOINT_MAINSTORY.index(), INDEX_OF_LAST_TUTORIAL_SEGMENT + 1)
        : get_end_segment_index();
}
size_t AutoStory::get_last_checkpoint_index(){
    return goes_on_with_main_story()
        ? story_index(true, END_CHECKPOINT_MAINSTORY.index(), INDEX_OF_LAST_TUTORIAL_CHECKPOINT + 1)
        : get_end_checkpoint_index();
}

bool AutoStory::start_point_has_last_save(){
    const size_t last_save = LAST_SAVE;
    if (last_save == 0 || last_save >= ALL_AUTO_STORY_CHECKPOINT_LIST().size()){
        return false;
    }
    return ENABLE_ADVANCED_MODE
        ? last_save == get_start_checkpoint_index()
        : segment_of_checkpoint(last_save) == get_start_segment_index();
}

size_t AutoStory::last_save_in_start_segment(){
    const size_t last_save = LAST_SAVE;
    if (last_save == 0 || last_save >= ALL_AUTO_STORY_CHECKPOINT_LIST().size()){
        return 0;
    }
    const size_t segment = segment_of_checkpoint(last_save);
    const bool in_the_middle = segment_of_checkpoint(last_save - 1) == segment;
    return in_the_middle && segment == get_start_segment_index() ? last_save : 0;
}

size_t AutoStory::get_start_checkpoint_in_segment(){
    return START_AT_LAST_SAVE ? last_save_in_start_segment() : 0;
}

void AutoStory::set_start_to_save(const std::string& checkpoint_text){
    const size_t index = index_of_checkpoint(checkpoint_text);
    const size_t segment = segment_of_checkpoint(index);
    LAST_SAVE.set((uint16_t)index);
    START_AT_LAST_SAVE = true;
    //  A run can go on from the tutorial into the main story.
    STORY_SECTION.set(index <= INDEX_OF_LAST_TUTORIAL_CHECKPOINT ? StorySection::TUTORIAL : StorySection::MAIN_STORY);
    if (index <= INDEX_OF_LAST_TUTORIAL_CHECKPOINT){
        STARTPOINT_TUTORIAL.set_by_index(segment);
        START_CHECKPOINT_TUTORIAL.set_by_index(index);
    }else{
        STARTPOINT_MAINSTORY.set_by_index(segment - (INDEX_OF_LAST_TUTORIAL_SEGMENT + 1));
        START_CHECKPOINT_MAINSTORY.set_by_index(index - (INDEX_OF_LAST_TUTORIAL_CHECKPOINT + 1));
    }
}

size_t AutoStory::get_first_checkpoint_index(){
    if (ENABLE_ADVANCED_MODE){
        return get_start_checkpoint_index();
    }
    size_t index = get_start_checkpoint_in_segment();
    if (index == 0){
        while (segment_of_checkpoint(index) != get_start_segment_index()){
            index++;
        }
    }
    return index;
}

bool AutoStory::starts_at_last_save(){
    return START_AT_LAST_SAVE && start_point_has_last_save();
}

void AutoStory::allow_restart(bool saved) const{
    const bool restart = RESTART_AFTER_ERROR;
    AIPlaysAll::allow_restart(
        restart && saved,
        restart && !saved ? "The program had not saved yet, so there is no save to go on from." : ""
    );
}


AutoStoryOptions AutoStory::story_options(){
    return AutoStoryOptions{
        LANGUAGE,
        STARTERCHOICE,
        NOTIFICATION_STATUS_UPDATE,
        NOTIFICATION_ERROR_RECOVERABLE,
        NewGameCharacter{(size_t)PLAYER_LOOK.current_value(), PLAYER_NAME}
    };
}

void AutoStory::run_autostory(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    AutoStoryOptions options = story_options();

    AutoStoryStats& stats = env.current_stats<AutoStoryStats>();
    context.wait_for_all_requests();

    //  AIPlaysAll: the start point follows the saves, so that the next run goes on from the
    //  last one.
    const size_t start_segment = get_start_segment_index();
    const size_t start_in_segment = get_start_checkpoint_in_segment();
    const size_t first_checkpoint = get_first_checkpoint_index();
    const bool from_last_save = starts_at_last_save();
    std::string last_save;
    stats.m_same_failure_limit = SAME_FAILURE_LIMIT;
    stats.m_on_saved = [&](const std::string& checkpoint_text){
        set_start_to_save(checkpoint_text);
        last_save = checkpoint_text;
        //  Also in the settings file, in case the program does not end by itself.
        request_panel_settings_save();
        allow_restart(true);
        //  The save that the run started from, saved again, is no step forward. Without one, a
        //  restart that stops with an error again is the last one.
        if (!from_last_save || index_of_checkpoint(checkpoint_text) != first_checkpoint){
            AIPlaysAll::story_progress_saved(checkpoint_name_in(checkpoint_text));
        }
    };
    stats.m_on_checkpoint = [](const std::string& checkpoint_text){
        tell_checkpoint(index_of_checkpoint(checkpoint_text));
    };
    stats.m_on_checkpoint_passed = [](const std::string& checkpoint_text){
        const size_t checkpoint_index = index_of_checkpoint(checkpoint_text);
        for (const StoryBadge& badge : story_badges()){
            if (badge.checkpoint == checkpoint_index){
                AIPlaysAll::story_progress_badge(badge.name);
            }
        }
    };
    StoryTeamKeeper team(env, context, stats, NOTIFICATION_STATUS_UPDATE, EXTRA_LEVELS, CATCH_AS_SPEEDRUNNERS);
    stats.m_prepare_checkpoint = [&](const std::string& checkpoint_text){
        const size_t checkpoint_index = index_of_checkpoint(checkpoint_text);
        if (checkpoint_index > INDEX_OF_LAST_TUTORIAL_CHECKPOINT && starts_at_pokecenter(checkpoint_index)){
            team.prepare(checkpoint_index);
        }
    };
    ScopeExit report_last_save([&]{
        stats.m_prepare_checkpoint = nullptr;
        stats.m_on_saved = nullptr;
        stats.m_on_checkpoint = nullptr;
        stats.m_on_checkpoint_passed = nullptr;
        if (!last_save.empty()){
            env.log(
                "The start point is set to the last save of this run. To go on from there, press Start: "
                "the program loads that save first. The last save: " + last_save,
                COLOR_BLUE
            );
        }
    });

    if (ENABLE_ADVANCED_MODE){
        for (size_t checkpoint_index = get_start_checkpoint_index(); checkpoint_index <= get_last_checkpoint_index(); checkpoint_index++){
            if (checkpoint_index == INDEX_OF_LAST_TUTORIAL_CHECKPOINT + 1 && goes_on_with_main_story()){
                go_to_main_story(env, context);
            }
            // env.console.log("Start Checkpoint " + ALL_AUTO_STORY_CHECKPOINT_LIST()[checkpoint_index]->name(), COLOR_ORANGE);
            ALL_AUTO_STORY_CHECKPOINT_LIST()[checkpoint_index]->run_checkpoint(env, context, options, stats);
        }

    }else{
        size_t segment_index = start_segment;
        if (start_in_segment != 0){
            //  The rest of the segment that the last save is in.
            stats.m_segment++;
            env.update_stats();
            for (
                size_t checkpoint_index = start_in_segment;
                checkpoint_index < ALL_AUTO_STORY_CHECKPOINT_LIST().size() && segment_of_checkpoint(checkpoint_index) == segment_index;
                checkpoint_index++
            ){
                ALL_AUTO_STORY_CHECKPOINT_LIST()[checkpoint_index]->run_checkpoint(env, context, options, stats);
            }
            context.wait_for_all_requests();
            env.console.log("End Segment " + ALL_AUTO_STORY_SEGMENT_LIST()[segment_index]->name(), COLOR_GREEN);
            segment_index++;
        }
        for (; segment_index <= get_last_segment_index(); segment_index++){
            if (segment_index == INDEX_OF_LAST_TUTORIAL_SEGMENT + 1 && goes_on_with_main_story()){
                go_to_main_story(env, context);
            }
            ALL_AUTO_STORY_SEGMENT_LIST()[segment_index]->run_segment(env, context, options, stats);
        }

    }
}

void AutoStory::go_to_main_story(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    env.log("The tutorial is done. Flying to the west of Mesagoza, where the main story starts.", COLOR_BLUE);
    try{
        //  The last checkpoint leaves the main menu open.
        press_Bs_to_back_to_overworld(env.program_info(), env.console, context);
        //  The player is in front of the Academy. Of the Pokemon Centers this one is the closest, to
        //  the southwest.
        move_cursor_towards_flypoint_and_go_there(
            env.program_info(), env.console, context,
            {ZoomChange::KEEP_ZOOM, -1, -1, 160ms}
        );
    }catch (OperationFailedException&){
        env.log(
            "To go on yourself: fly to the Pokemon Center in the west of Mesagoza, choose \"Main Story\" and its first segment, and press Start.",
            COLOR_RED
        );
        throw;
    }
    check_main_story(env, context, false);
}

void AutoStory::test_code(SingleSwitchProgramEnvironment& env, ProControllerContext& context){


    if (TEST_YOLO_BOX){
        VideoOverlaySet overlays(env.console.overlay());
        YOLODetector yolo_detector(RESOURCE_PATH() + std::string(YOLO_PATH));
        
        // ImageFloatBox target_box =
        get_highest_confident_yolo_box(env, context, overlays, yolo_detector, TARGET_LABEL);

        context.wait_for(Milliseconds(1000));
        return;
    }


    if (TEST_FLYPOINT_LOCATIONS){
        print_flypoint_location(env.program_info(), env.console, context, FLYPOINT_TYPE);
        // print_flypoint_location(env.program_info(), env.console, context, FlyPoint::FAST_TRAVEL);
        return;
    }

    if (TEST_MOVE_CURSOR_OFFSET_FROM_FLYPOINT){
        move_cursor_to_position_offset_from_flypoint(env.program_info(), env.console, context, FLYPOINT_TYPE, {X_OFFSET, Y_OFFSET});

        return;
    }

    if (TEST_CURRENT_DIRECTION){
        DirectionDetector direction;
        // direction.change_direction(env.program_info(), env.console, context, DIR_RADIANS);
        VideoSnapshot snapshot = env.console.video().snapshot();
        env.console.log("current direction: " + std::to_string(direction.get_current_direction(env.console, snapshot)));
        return;
    }

    if (TEST_CHANGE_DIRECTION){
        DirectionDetector direction;
        direction.change_direction(env.program_info(), env.console, context, DIR_RADIANS);
        // VideoSnapshot snapshot = env.console.video().snapshot();
        // env.console.log("current direction: " + std::to_string(direction.get_current_direction(env.console, snapshot)));
        return;
    }    

    if (TEST_PBF_LEFT_JOYSTICK){
        pbf_move_left_joystick(context, {X_MOVE, Y_MOVE}, Milliseconds(HOLD), Milliseconds(RELEASE));
        return;
    } 

    if (TEST_PBF_JOYSTICK2){
        pbf_move_left_joystick(context, {X_MOVE2, Y_MOVE2}, Milliseconds(HOLD2), Milliseconds(RELEASE2));
        return;
    }            

    if (ENABLE_TEST_CHECKPOINTS){
        // test individual checkpoints
        test_checkpoints(env, env.console, context, START_CHECKPOINT, END_CHECKPOINT, LOOP_CHECKPOINT, START_LOOP, END_LOOP);
        GO_HOME_WHEN_DONE.run_end_of_program(context);
        return;
    }


    if (ENABLE_MISC_TEST){
        // walk_forward_while_clear_front_path(env.program_info(), env.console, context, FORWARD_TICKS);

        // overworld_navigation(env.program_info(), env.console, context, 
        //     NavigationStopCondition::STOP_MARKER, NavigationMovementMode::CLEAR_WITH_LETS_GO, 
        //     128, 0, 60, 10, false);

        DirectionDetector direction;

        


        // YOLODetector yolo_detector(DOWNLOADED_RESOURCE_PATH() + "PokemonSV/AreaZero/A0-station-2.onnx");
        // move_camera_yolo(env, context, CameraAxis::Y, yolo_detector, "tree-tera", 0.294444);
        // move_camera_yolo(env, context, CameraAxis::X, yolo_detector, "tree-tera", 0.604688);
        direction.change_direction(env.program_info(), env.console, context, 3.855289);
        pbf_move_left_joystick(context, {0, +1}, 1600ms, 400ms);

        direction.change_direction(env.program_info(), env.console, context, 3.056395);
        pbf_move_left_joystick(context, {0, +1}, 2000ms, 400ms);

        direction.change_direction(env.program_info(), env.console, context, 3.749788);
        pbf_move_left_joystick(context, {0, +1}, 5440ms, 400ms);

        direction.change_direction(env.program_info(), env.console, context, 1.589021);
        pbf_move_left_joystick(context, {0, +1}, 9600ms, 400ms);
        

        return;
    }

    // context.wait_for(Milliseconds(1000000));


}

void AutoStory::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    StartProgramChecks::check_performance_class_wired_or_wireless(context);
    assert_16_9_720p_min(env.logger(), env.console);

    env.current_stats<AutoStoryStats>().m_team = StoryTeam{
        story_lead(MAIN_STORY_TEAM == MainStoryTeam::MY_STARTER, STARTERCHOICE),
        LANGUAGE
    };

    // test code
    if (TEST_FLYPOINT_LOCATIONS || TEST_MOVE_CURSOR_OFFSET_FROM_FLYPOINT || ENABLE_TEST_CHECKPOINTS || ENABLE_MISC_TEST || TEST_PBF_LEFT_JOYSTICK || TEST_PBF_JOYSTICK2 || TEST_CHANGE_DIRECTION || TEST_CURRENT_DIRECTION){
        test_code(env, context);
        return;
    }

    if (ENABLE_ADVANCED_MODE){
        if (get_start_checkpoint_index() > get_end_checkpoint_index()){
            throw UserSetupError(env.logger(), "The start checkpoint cannot be later than the end segment.");
        }

    }else{
        if (get_start_segment_index() > get_end_segment_index()){
            throw UserSetupError(env.logger(), "The start segment cannot be later than the end segment.");
        }
    }

    //  AIPlaysAll: for the overlay, Discord, "What failed" and the programs page.
    const bool from_last_save = starts_at_last_save();
    allow_restart(from_last_save);
    AIPlaysAll::RunResetsScope resets_scope("Auto Story", -1);
    AIPlaysAll::PartCounts::tells_its_parts();
    AIPlaysAll::StoryProgressScope progress_scope("Pokemon Scarlet/Violet: Auto Story", story_badge_names());
    tell_checkpoint(get_first_checkpoint_index());

    //  Connect the controller.
    require_player(env.console, context, BUTTON_L);

    if (ENABLE_ADVANCED_MODE){
        env.console.log("Start Checkpoint " + ALL_AUTO_STORY_CHECKPOINT_LIST()[get_start_checkpoint_index()]->name(), COLOR_ORANGE);        
    }else{
        env.console.log("Start Segment " + ALL_AUTO_STORY_SEGMENT_LIST()[get_start_segment_index()]->name(), COLOR_ORANGE);
        if (get_start_checkpoint_in_segment() != 0){
            env.console.log(
                "Going on from the last save, in the middle of this segment. " +
                ALL_AUTO_STORY_CHECKPOINT_LIST()[get_start_checkpoint_in_segment()]->checkpoint_text(),
                COLOR_ORANGE
            );
        }
    }

    //  AIPlaysAll: a new game does this itself, since it has no save to load.
    if ((ENABLE_ADVANCED_MODE ? get_start_checkpoint_index() : get_start_segment_index()) != 0){
        const bool loaded = enter_game_if_closed(env.program_info(), env.console, context);
        //  After Stop or an error the game is past its save, and often in the middle of something.
        if (!loaded && from_last_save){
            env.console.log("The start point is the last save of the program. Loading that save first.", COLOR_BLUE);
            reset_game(env.program_info(), env.console, context);
        }
    }

    // Set settings. to ensure autosave is off.
    if (CHANGE_SETTINGS){
        if (ENABLE_ADVANCED_MODE){
            change_settings_prior_to_autostory_checkpoint_mode(env, context, get_start_checkpoint_index(), LANGUAGE);
        }else if (get_start_checkpoint_in_segment() != 0){
            change_settings_prior_to_autostory_checkpoint_mode(env, context, get_start_checkpoint_in_segment(), LANGUAGE);
        }else{
            change_settings_prior_to_autostory_segment_mode(env, context, get_start_segment_index(), LANGUAGE);
        }
    }

    if (STORY_SECTION == StorySection::MAIN_STORY){
        check_main_story(env, context, is_main_story_start_point_indoors());
    }

    run_autostory(env, context);
    
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}

void AutoStory::check_main_story(SingleSwitchProgramEnvironment& env, ProControllerContext& context, bool indoors){
    if (ENSURE_TIME_UNSYNCED){
        env.console.log("Ensure time is not synchronized to the internet.");
        pbf_press_button(context, BUTTON_HOME, 160ms, GameSettings::instance().GAME_TO_HOME_DELAY1);
        ensure_time_unsynced(env, context);
        go_home(env.console, context);
        resume_game_from_home(env.console, context, true);
    }

    if (ENSURE_CORRECT_MOVES && MAIN_STORY_TEAM == MainStoryTeam::GARDEVOIR){
        env.console.log("Ensure lead Gardevoir has the correct moves.");
        confirm_lead_pokemon_moves(env, context, LANGUAGE);
    }

    if (ENSURE_MINIMAP_UNLOCKED){
        env.console.log("Ensure the N symbol on minimap is visible.");
        context.wait_for_all_requests();
        
        DirectionDetector direction;
        double current = direction.get_current_direction(env.console, env.console.video().snapshot());
        if (current < 0){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "change_direction(): Unable to detect current direction. Something (e.g. a marker) is covering the N symbol on the minimap. "
                "Try moving the marker on the map.",
                env.console
            );
        }

        if (indoors){
            env.console.log("Can't confirm if minimap unlocked while indoors.");
        }else{
            env.console.log("Ensure the minimap is unlocked.");
            confirm_minimap_unlocked(env, context);
        }

    }
}

bool AutoStory::is_main_story_start_point_indoors(){

    bool start_indoors = false;
    const size_t start_in_segment = ENABLE_ADVANCED_MODE ? 0 : get_start_checkpoint_in_segment();
    if (ENABLE_ADVANCED_MODE || start_in_segment != 0){  // checkpoint mode
        size_t checkpoint_index = ENABLE_ADVANCED_MODE ? get_start_checkpoint_index() : start_in_segment;

        start_indoors = 
            checkpoint_index == 44 ||
            checkpoint_index == 46 ||
            checkpoint_index == 52 ||
            checkpoint_index == 62 ||
            checkpoint_index == 63 ||
            checkpoint_index == 72 ||
            checkpoint_index == 74 ||
            checkpoint_index == 76 ||
            checkpoint_index == 77 ||
            checkpoint_index == 88 ||
            checkpoint_index == 89 ||
            checkpoint_index == 91 ||
            checkpoint_index >= 94;  // all of area zero is considered indoors
    }else{  // segment mode
        size_t segment_index = get_start_segment_index();

        start_indoors = segment_index >= 35; // all of area zero is considered indoors
        // all previous main story segments start outdoors
    }

    return start_indoors;

}



namespace{

//  Every save sets the start point, in both modes, and the settings keep it.
class Test_AutoStoryStart : public UnitTest{
public:
    Test_AutoStoryStart() : UnitTest("PokemonSV::AutoStory - the start point follows the saves") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        const auto& checkpoints = ALL_AUTO_STORY_CHECKPOINT_LIST();
        const auto& segments = ALL_AUTO_STORY_SEGMENT_LIST();
        for (size_t index = 1; index < checkpoints.size(); index++){
            const std::string name = checkpoints[index]->name();
            const size_t segment = segment_of_checkpoint(index);
            const size_t before = segment_of_checkpoint(index - 1);
            if (segment != before && segment != before + 1){
                return "Not in the order of the story: " + name;
            }
            const bool main_story = index > INDEX_OF_LAST_TUTORIAL_CHECKPOINT;
            if (main_story != (segment > INDEX_OF_LAST_TUTORIAL_SEGMENT)){
                return "In the wrong section: " + name;
            }

            JsonValue saved;
            {
                AutoStory program;
                program.set_start_to_save(checkpoints[index]->checkpoint_text());
                saved = program.to_json();
            }
            JsonObject& options = saved.to_object_throw();

            AutoStory program;
            program.load_json(saved);
            if (program.get_start_segment_index() != segment){
                return "The start segment is wrong: " + name;
            }
            if (program.get_start_checkpoint_in_segment() != (segment == before ? index : 0)){
                return "The start in the segment is wrong: " + name;
            }
            if (program.get_first_checkpoint_index() != index || !program.starts_at_last_save()){
                return "It does not start at the save: " + name;
            }
            options["ENABLE_ADVANCED_MODE"] = true;
            program.load_json(saved);
            if (program.get_start_checkpoint_index() != index || !program.starts_at_last_save()){
                return "The start checkpoint is wrong: " + name;
            }

            //  Another start segment, or this one from its beginning.
            options["ENABLE_ADVANCED_MODE"] = false;
            options["START_AT_LAST_SAVE"] = false;
            program.load_json(saved);
            if (program.get_start_segment_index() != segment || program.get_start_checkpoint_in_segment() != 0){
                return "It does not start at the beginning of the segment: " + name;
            }
            if (program.starts_at_last_save()){
                return "It loads the save, though that is off: " + name;
            }
            options["ENABLE_ADVANCED_MODE"] = true;
            program.load_json(saved);
            if (program.get_start_checkpoint_index() != index || program.starts_at_last_save()){
                return "It loads the save, though that is off, with a start checkpoint: " + name;
            }
            options["ENABLE_ADVANCED_MODE"] = false;
            options["START_AT_LAST_SAVE"] = true;
            options[main_story ? "STARTPOINT_MAINSTORY" : "STARTPOINT_TUTORIAL"] =
                std::to_string(segment == INDEX_OF_LAST_TUTORIAL_SEGMENT || segment + 1 == segments.size() ? segment - 1 : segment + 1);
            program.load_json(saved);
            if (program.get_start_checkpoint_in_segment() != 0 || program.starts_at_last_save()){
                return "The last save is used for another segment: " + name;
            }
        }
        AutoStory program;
        return program.get_start_segment_index() == 0 && program.get_start_checkpoint_in_segment() == 0 && !program.starts_at_last_save();
    }
};

//  From the tutorial into the main story, and where the starter is trained.
class Test_AutoStoryMainStory : public UnitTest{
public:
    Test_AutoStoryMainStory() : UnitTest("PokemonSV::AutoStory - the tutorial goes on with the main story") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        const auto& checkpoints = ALL_AUTO_STORY_CHECKPOINT_LIST();
        const size_t last_segment = ALL_AUTO_STORY_SEGMENT_LIST().size() - 1;
        AutoStory program;
        if (!program.goes_on_with_main_story() || program.get_last_segment_index() != last_segment || program.get_last_checkpoint_index() != checkpoints.size() - 1){
            return std::string("A new program does not play the whole story.");
        }
        JsonValue saved = program.to_json();
        auto last_of = [&](const std::string& option, JsonValue value, bool advanced) -> size_t{
            JsonValue json = saved.clone();
            json.to_object_throw()["ENABLE_ADVANCED_MODE"] = advanced;
            json.to_object_throw()[option] = std::move(value);
            AutoStory other;
            other.load_json(json);
            return advanced ? other.get_last_checkpoint_index() : other.get_last_segment_index();
        };
        for (bool advanced : {false, true}){
            const size_t end_of_tutorial = advanced ? INDEX_OF_LAST_TUTORIAL_CHECKPOINT : INDEX_OF_LAST_TUTORIAL_SEGMENT;
            if (last_of("GO_ON_WITH_MAIN_STORY", false, advanced) != end_of_tutorial){
                return std::string("It goes on, though that is off.");
            }
            if (last_of("MAIN_STORY_TEAM", "gardevoir", advanced) != end_of_tutorial){
                return std::string("It goes on without the time to train a Gardevoir.");
            }
            if (last_of(advanced ? "END_CHECKPOINT_TUTORIAL" : "ENDPOINT_TUTORIAL", "3", advanced) != 3){
                return std::string("It goes on past the end that was chosen.");
            }
        }

        //  The save where the main story starts sets the section too.
        program.set_start_to_save(checkpoints[INDEX_OF_LAST_TUTORIAL_CHECKPOINT + 1]->checkpoint_text());
        if (program.goes_on_with_main_story() || program.get_first_checkpoint_index() != INDEX_OF_LAST_TUTORIAL_CHECKPOINT + 1 || program.get_last_segment_index() != last_segment){
            return std::string("The start of the main story.");
        }

        for (size_t checkpoint = 0; checkpoint < checkpoints.size() + 20; checkpoint++){
            if (story_training_goal(StoryLead::SKELEDIRGE, checkpoint) == 0){
                continue;
            }
            if (checkpoint >= checkpoints.size() || !starts_at_pokecenter(checkpoint)){
                return "Training, but not at a Pokemon Center: " + std::to_string(checkpoint);
            }
        }
        for (size_t checkpoint = 0; checkpoint < checkpoints.size() + 20; checkpoint++){
            const bool is_base = checkpoint < checkpoints.size() && checkpoint > INDEX_OF_LAST_TUTORIAL_CHECKPOINT &&
                checkpoints[checkpoint]->end_text().find("Team Star") != std::string::npos && starts_at_pokecenter(checkpoint);
            if ((story_catching_place(checkpoint) != nullptr) != is_base){
                return "Catching for a base of Team Star: " + std::to_string(checkpoint);
            }
        }
        return true;
    }
};

//  Each badge is told at a checkpoint of its own gym, Titan or base.
class Test_AutoStoryBadges : public UnitTest{
public:
    Test_AutoStoryBadges() : UnitTest("PokemonSV::AutoStory - the badges of the story") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        const std::vector<StoryBadge>& badges = story_badges();
        if (badges.size() != 18){
            return "There are 8 gyms, 5 Titans and 5 bases.";
        }
        for (size_t c = 0; c < badges.size(); c++){
            const StoryBadge& badge = badges[c];
            if (badges_before_checkpoint(badge.checkpoint) != c || badges_before_checkpoint(badge.checkpoint + 1) != c + 1){
                return "Not in the order of the story: " + badge.name;
            }
            const std::string segment = ALL_AUTO_STORY_SEGMENT_LIST()[segment_of_checkpoint(badge.checkpoint)]->name();
            const bool titan = badge.name.ends_with(" Titan");
            const std::string last_word = badge.name.substr(badge.name.rfind(' ') + 1);
            if (segment.find(titan ? "itan" : "(" + last_word + ")") == std::string::npos){
                return badge.name + " is not won in this segment: " + segment;
            }
        }
        return true;
    }
};

}

void add_tests_AutoStoryStart(UnitTestDatabase& database){
    database.add<Test_AutoStoryStart>();
    database.add<Test_AutoStoryMainStory>();
    database.add<Test_AutoStoryBadges>();
}



}
}
}

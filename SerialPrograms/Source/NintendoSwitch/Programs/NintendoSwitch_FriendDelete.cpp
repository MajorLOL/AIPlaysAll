/*  Friend Delete
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/OCR/OCR_PaddleOCR.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch_FriendRequestDecline.h"
#include "NintendoSwitch_FriendDelete.h"

namespace PokemonAutomation{
namespace NintendoSwitch{


FriendDelete_Descriptor::FriendDelete_Descriptor()
    : SingleSwitchProgramDescriptor(
        "NintendoSwitch:FriendDelete",
        "Nintendo Switch", "Friend Delete",
        "Programs/NintendoSwitch/FriendDelete.html",
        "Mass delete/block all those unwanted friends.",
        PanelQualityStanding::OFFICIAL_BELOW_STANDARDS,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::NONE,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}


FriendDelete::~FriendDelete(){
    MODE.remove_listener(*this);
}
FriendDelete::FriendDelete()
    : MODE(
        "<b>What to Do:</b>",
        {
            {Mode::DELETE_FRIENDS,      "delete-friends",   "Delete friends"},
            {Mode::DECLINE_REQUESTS,    "decline-requests", "Decline friend requests"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Mode::DELETE_FRIENDS
    )
    , FRIENDS_TO_DELETE(
        "<b>Number of Friends to Delete:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        3, 0, 300
    )
    , BLOCK_FRIENDS(
        "<b>Block Friends:</b><br>Block instead of delete!",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , VIEW_FRIEND_DELAY0(
        "<b>View Friend Delay:</b><br>Delay from opening a friend to when you can press buttons.",
        LockMode::LOCK_WHILE_RUNNING,
        "2000 ms"
    )
    , DELETE_FRIEND_DELAY0(
        "<b>Delete Friend Delay:</b><br>Delay to delete the friend.",
        LockMode::LOCK_WHILE_RUNNING,
        "8000 ms"
    )
    , FINISH_DELETE_DELAY0(
        "<b>Finish Delete Delay:</b><br>Delay after deleting a friend.",
        LockMode::LOCK_WHILE_RUNNING,
        "2000 ms"
    )
    , DECLINE_TEXT(
        "<b>What you need:</b><br>"
        "Open the friend requests that you received: your user page on the HOME menu, then Add Friend. "
        "Put the cursor on the first request and start. "
        "The program declines them from there, one after the other: it can't choose who. "
        "Video output is required.<br>"
        "It reads the buttons on the screen and stops at a page that it doesn't know.<br>"
        "Not tested on a console yet."
    )
    , REQUESTS_TO_DECLINE(
        "<b>Number of Friend Requests to Decline:</b><br>It also stops when there are no more.",
        LockMode::LOCK_WHILE_RUNNING,
        3, 0, 300
    )
    , CONSOLE_LANGUAGE(
        "<b>Console Language:</b><br>The language of the menus of the Switch itself.",
        {
            Language::English,
            Language::Japanese,
            Language::Spanish,
            Language::French,
            Language::German,
            Language::Italian,
            Language::Korean,
            Language::ChineseSimplified,
            Language::ChineseTraditional,
        },
        LockMode::LOCK_WHILE_RUNNING
    )
    , ACCEPT_BUTTON(
        false,
        "<b>Button to Accept:</b><br>"
        "Open a friend request and look at its buttons. "
        "Type the words of the button to become friends, as your Switch shows them. The program stays away from it.",
        LockMode::LOCK_WHILE_RUNNING,
        "Become Friends", "Become Friends"
    )
    , DECLINE_BUTTON(
        false,
        "<b>Button to Decline:</b><br>The words of the button to decline the request, as your Switch shows them.",
        LockMode::LOCK_WHILE_RUNNING,
        "Decline Request", "Decline Request"
    )
{
    PA_ADD_OPTION(MODE);
    PA_ADD_OPTION(FRIENDS_TO_DELETE);
    PA_ADD_OPTION(BLOCK_FRIENDS);
    PA_ADD_OPTION(VIEW_FRIEND_DELAY0);
    PA_ADD_OPTION(DELETE_FRIEND_DELAY0);
    PA_ADD_OPTION(FINISH_DELETE_DELAY0);

    PA_ADD_STATIC(DECLINE_TEXT);
    PA_ADD_OPTION(REQUESTS_TO_DECLINE);
    PA_ADD_OPTION(CONSOLE_LANGUAGE);
    PA_ADD_OPTION(ACCEPT_BUTTON);
    PA_ADD_OPTION(DECLINE_BUTTON);

    FriendDelete::on_config_value_changed(this);

    MODE.add_listener(*this);
}
void FriendDelete::on_config_value_changed(void* object){
    const bool decline = MODE == Mode::DECLINE_REQUESTS;
    const ConfigOptionState for_delete = decline ? ConfigOptionState::HIDDEN : ConfigOptionState::ENABLED;
    const ConfigOptionState for_decline = decline ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN;

    FRIENDS_TO_DELETE.set_visibility(for_delete);
    BLOCK_FRIENDS.set_visibility(for_delete);
    VIEW_FRIEND_DELAY0.set_visibility(for_delete);
    DELETE_FRIEND_DELAY0.set_visibility(for_delete);
    FINISH_DELETE_DELAY0.set_visibility(for_delete);

    DECLINE_TEXT.set_visibility(for_decline);
    REQUESTS_TO_DECLINE.set_visibility(for_decline);
    CONSOLE_LANGUAGE.set_visibility(for_decline);
    ACCEPT_BUTTON.set_visibility(for_decline);
    DECLINE_BUTTON.set_visibility(for_decline);
}
void FriendDelete::decline_requests(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    if (!env.console.video().snapshot()){
        throw UserSetupError(env.logger(), "Declining friend requests needs video: the program reads the screen before it presses a button.");
    }

    if (!OCR::paddle_ocr_language_available(CONSOLE_LANGUAGE)){
        throw UserSetupError(env.logger(), "Declining friend requests: there is no text recognition for this Console Language.");
    }

    //  Connect the controller.
    pbf_press_button(context, BUTTON_ZL, 80ms, 1000ms);
    context.wait_for_all_requests();

    const FriendRequests::Result result = FriendRequests::decline_requests(
        env.console, context, CONSOLE_LANGUAGE,
        ACCEPT_BUTTON, DECLINE_BUTTON,
        REQUESTS_TO_DECLINE
    );
    const std::string count = "Declined friend requests: " + std::to_string(result.declined);
    env.log(count, COLOR_BLUE);
    if (!result.ok){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::NO_ERROR_REPORT,
            result.message + " " + count + ".",
            env.console
        );
    }
}
void FriendDelete::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    if (MODE == Mode::DECLINE_REQUESTS){
        decline_requests(env, context);
        return;
    }

    ConsoleType console_type = env.console.state().console_type();
    bool scroll_down;
    if (is_switch2(console_type)){
        scroll_down = true;
    }else if (is_switch1(console_type)){
        scroll_down = false;
    }else{
        throw UserSetupError(env.logger(), "Please choose a console type: Switch 1 or Switch 2");
    }

    pbf_press_button(context, BUTTON_ZL, 80ms, 160ms);

    for (uint16_t c = 0; c < FRIENDS_TO_DELETE; c++){
        pbf_press_button(context, BUTTON_A, 40ms, VIEW_FRIEND_DELAY0);      //  View friend
        pbf_press_dpad(context, DPAD_DOWN, 48ms, 48ms);
        pbf_press_dpad(context, DPAD_DOWN, 48ms, 48ms);
        pbf_press_button(context, BUTTON_A, 80ms, 720ms);                   //  Click on Options
        if (scroll_down){
            pbf_press_dpad(context, DPAD_DOWN, 80ms, 160ms);
        }
        if (BLOCK_FRIENDS){
            pbf_press_dpad(context, DPAD_DOWN, 80ms, 160ms);
        }
        pbf_press_button(context, BUTTON_A, 80ms, 720ms);                   //  Click on Remove/Block Friend
        if (BLOCK_FRIENDS){
            pbf_press_button(context, BUTTON_A, 80ms, VIEW_FRIEND_DELAY0);  //  Confirm
        }
        pbf_press_button(context, BUTTON_A, 80ms, DELETE_FRIEND_DELAY0);    //  Confirm
        pbf_press_button(context, BUTTON_A, 80ms, FINISH_DELETE_DELAY0);    //  Finish delete friend.
    }
}






}
}

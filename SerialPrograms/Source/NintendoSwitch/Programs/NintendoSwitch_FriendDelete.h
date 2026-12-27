/*  Friend Delete
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_NintendoSwitch_FriendDelete_H
#define PokemonAutomation_NintendoSwitch_FriendDelete_H

#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/Options/TimeDurationOption.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"

namespace PokemonAutomation{
namespace NintendoSwitch{


class FriendDelete_Descriptor : public SingleSwitchProgramDescriptor{
public:
    FriendDelete_Descriptor();
};



//  AIPlaysAll: a language without data only matters when requests are declined, so
//  it doesn't stop the program from deleting friends.
class ConsoleLanguageOption : public OCR::LanguageOCROption{
public:
    using OCR::LanguageOCROption::LanguageOCROption;
    virtual std::string check_validity() const override{
        return std::string();
    }
};

class FriendDelete : public SingleSwitchProgramInstance, private ConfigOption::Listener{
public:
    using Descriptor = FriendDelete_Descriptor;
    ~FriendDelete();
    FriendDelete();
    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    virtual void on_config_value_changed(void* object) override;
    void decline_requests(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

private:
    //  AIPlaysAll: decline the friend requests that wait instead.
    enum class Mode{
        DELETE_FRIENDS,
        DECLINE_REQUESTS,
    };
    EnumDropdownOption<Mode> MODE;

    SimpleIntegerOption<uint16_t> FRIENDS_TO_DELETE;
    BooleanCheckBoxOption BLOCK_FRIENDS;
    MillisecondsOption VIEW_FRIEND_DELAY0;
    MillisecondsOption DELETE_FRIEND_DELAY0;
    MillisecondsOption FINISH_DELETE_DELAY0;

    //  AIPlaysAll
    StaticTextOption DECLINE_TEXT;
    SimpleIntegerOption<uint16_t> REQUESTS_TO_DECLINE;
    ConsoleLanguageOption CONSOLE_LANGUAGE;
    StringOption ACCEPT_BUTTON;
    StringOption DECLINE_BUTTON;
};




}
}
#endif




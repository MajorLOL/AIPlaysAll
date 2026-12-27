/*  AIPlaysAll Switch Pi: the setup
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <QSettings>
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "AIPlaysAll_CaptureCards.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_OldSettings.h"
#include "AIPlaysAll_SwitchPi.h"
#include "AIPlaysAll_SwitchPiController.h"
#include "AIPlaysAll_SwitchPiSetup.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

namespace{

constexpr const char* KEPT_ADDRESS = "switch_pi_address";
constexpr const char* KEPT_USE = "switch_pi";

QString setup_store(){
    return QString::fromStdString(settings_store("Setup"));
}
QVariant kept(const char* name){
    return QSettings(setup_store(), QSettings::IniFormat).value(instance_setting_key(name));
}

}


QString kept_switch_pi(){
    if (is_test_run()){
        return QString();
    }
    return kept(KEPT_ADDRESS).toString();
}
bool switch_pi_token_kept(const QString& address){
    if (is_test_run()){
        return false;
    }
    const std::optional<SwitchPi::Address> where = SwitchPi::read_address(address.toStdString());
    return where && !SwitchPi::kept_token(*where).empty();
}

bool check_switch_pi(const QString& address, const QString& token, QString& message){
    const std::optional<SwitchPi::Address> where = SwitchPi::read_address(address.toStdString());
    SwitchPi::Answer answer;
    if (where){
        std::string typed = token.trimmed().toStdString();
        if (typed.empty() && !is_test_run()){
            typed = SwitchPi::kept_token(*where);
        }
        answer = SwitchPi::ask(GlobalThreadPools::unlimited_realtime(), nullptr, *where, typed);
    }else{
        answer.outcome.problem = SwitchPi::Problem::ADDRESS;
    }
    if (answer.outcome.problem == SwitchPi::Problem::LOST){
        //  A program connects again by itself, and says so. This does not.
        answer.outcome.problem = SwitchPi::Problem::NOT_FOUND;
    }

    SwitchPi::ProblemText text = SwitchPi::problem_text(answer.outcome, where.value_or(SwitchPi::Address()));
    bool ok = answer.outcome.ok();
    if (ok){
        text = SwitchPi::console_text(answer.console);
        ok = answer.console != SwitchPi::Console::FAILED;
    }
    if (ok){
        //  One line: the page shows no more of what is right.
        message =
            tr_ui("The Raspberry Pi answers, and the token is right.") + " " +
            (text.advice.isEmpty() ? text.what : text.advice);
        return true;
    }
    message = text.what;
    if (!text.advice.isEmpty()){
        message += "\n" + text.advice;
    }
    return false;
}

bool keep_switch_pi(const QString& address, const QString& token, QString& error){
    const std::optional<SwitchPi::Address> where = SwitchPi::read_address(address.toStdString());
    if (!where){
        error = SwitchPi::problem_text({SwitchPi::Problem::ADDRESS, ""}, SwitchPi::Address()).what;
        //  Its place is in the middle of a sentence.
        if (error.endsWith('.') || error.endsWith(QChar(0x3002))){
            error.chop(1);
        }
        return false;
    }
    if (is_test_run()){
        return true;
    }
    if (!token.trimmed().isEmpty()){
        SwitchPi::keep_token(*where, token.toStdString());
    }
    QSettings settings(setup_store(), QSettings::IniFormat);
    settings.setValue(instance_setting_key(KEPT_ADDRESS), QString::fromStdString(where->to_string()));
    settings.setValue(instance_setting_key(KEPT_USE), true);
    return true;
}
void leave_switch_pi(){
    if (is_test_run()){
        return;
    }
    QSettings settings(setup_store(), QSettings::IniFormat);
    settings.remove(instance_setting_key(KEPT_USE));
}

std::shared_ptr<ControllerDescriptor> setup_switch_pi(){
    if (setup_choices_off() || is_test_run() || current_console_code() != "switch"){
        return nullptr;
    }
    if (!kept(KEPT_USE).toBool()){
        return nullptr;
    }
    return std::make_shared<SwitchPi_Descriptor>(kept_switch_pi().toStdString());
}



}
}

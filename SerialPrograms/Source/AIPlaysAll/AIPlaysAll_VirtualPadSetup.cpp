/*  AIPlaysAll Virtual Pad: Setup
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
#include "AIPlaysAll_VirtualPad.h"
#include "AIPlaysAll_VirtualPadSetup.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

namespace{

constexpr const char* KEPT = "virtual_pad";

Viiper::Pad pad_for(const QString& console){
    return console == "psremote" ? Viiper::Pad::DUALSHOCK_4 : Viiper::Pad::XBOX_360;
}

}


bool takes_virtual_pad(const QString& console){
    return console == "psremote" || console == "xboxremote" || console == "steam";
}

bool check_virtual_pad(const QString& console, QString& message){
    Viiper::VirtualPad pad(GlobalThreadPools::unlimited_realtime(), pad_for(console), Viiper::DEFAULT_PORT);
    Viiper::Outcome outcome = pad.open(nullptr);
    if (outcome.ok()){
        message = tr_ui("VIIPER %1 answers, and this computer takes the virtual controller.")
            .arg(QString::fromStdString(pad.version()));
        return true;
    }
    if (outcome.problem == Viiper::Problem::LOST){
        //  A program connects again by itself, and says so. This does not.
        outcome.problem = Viiper::Problem::REFUSED;
    }
    const ProblemText text = problem_text(outcome, Viiper::DEFAULT_PORT);
    message = (text.what + " " + text.advice).trimmed();
    return false;
}

void keep_virtual_pad(bool use){
    if (is_test_run()){
        return;
    }
    QSettings settings(QString::fromStdString(settings_store("Setup")), QSettings::IniFormat);
    if (use){
        settings.setValue(instance_setting_key(KEPT), true);
    }else{
        settings.remove(instance_setting_key(KEPT));
    }
}

std::shared_ptr<ControllerDescriptor> setup_virtual_pad(){
    if (setup_choices_off() || is_test_run()){
        return nullptr;
    }
    const QString console = current_console_code();
    if (!takes_virtual_pad(console)){
        return nullptr;
    }
    const QSettings settings(QString::fromStdString(settings_store("Setup")), QSettings::IniFormat);
    if (!settings.value(instance_setting_key(KEPT)).toBool()){
        return nullptr;
    }
    return std::make_shared<VirtualPad_Descriptor>(pad_for(console));
}



}
}

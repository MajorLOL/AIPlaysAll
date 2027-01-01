/*  AIPlaysAll Old Settings
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <exception>
#include <QSettings>
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "AIPlaysAll_OldSettings.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


const char* const OLD_SETTINGS_FILE_NAMES[1] = {
    "SerialPrograms-Settings.json",
};

namespace{

const char ORGANIZATION[] = "AIPlaysAll";

}


bool take_over_old_settings(const std::string& folder, const std::string& new_file_name, std::string* taken_from){
    if (new_file_name.empty()){
        return false;
    }
    try{
        //  The paths are UTF-8, as every path of the program is.
        const Filesystem::Path new_path(folder + new_file_name);
        if (Filesystem::exists(new_path)){
            return false;
        }
        for (const char* old_name : OLD_SETTINGS_FILE_NAMES){
            //  SerialPrograms itself takes nothing from itself.
            if (new_file_name == old_name){
                return false;
            }
            const Filesystem::Path old_path(folder + old_name);
            if (!Filesystem::is_regular_file(old_path)){
                continue;
            }
            //  copy_file() does not overwrite: it stops with an error if the
            //  new file has appeared in the meantime.
            if (!Filesystem::copy_file(old_path, new_path)){
                return false;
            }
            if (taken_from != nullptr){
                *taken_from = old_name;
            }
            return true;
        }
        return false;
    }catch (const std::exception&){
        return false;
    }
}


std::string list_name_now(const std::string& name){
    return name == "Nintendo 3DS" ? "Nintendo 2DS/3DS" : name;
}

std::string program_name_now(const std::string& name){
    const size_t colon = name.find(": ");
    if (colon != std::string::npos && list_name_now(name.substr(0, colon)) != name.substr(0, colon)){
        return list_name_now(name.substr(0, colon)) + name.substr(colon);
    }
    for (const std::string old_name : {"AutoStory", "AutoStory (Emerald)"}){
        if (name == old_name || name.ends_with(": " + old_name)){
            return name.substr(0, name.size() - old_name.size()) + "Auto Story";
        }
    }
    return name;
}

std::string settings_store(const char* application){
    return QSettings(QSettings::IniFormat, QSettings::UserScope, ORGANIZATION, application).fileName().toStdString();
}



}
}

/*  PokemonLZA AutoStory - Files of your own
 *
 *  AIPlaysAll: see the header.
 *
 */

#include <format>
#include <string>
#include <utility>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Filesystem/FileIO.h"
#include "Common/Cpp/Filesystem/FilePath.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "PokemonLZA_AutoStoryFiles.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


std::string own_story_folder(){
    return USER_FILE_PATH() + "LegendsZA-Story/";
}

OwnStoryFiles read_own_story_files(const std::string& folder){
    OwnStoryFiles ret;
    //  Only to check the files: nothing is run with it.
    PlzaConsoleHooks no_hooks;
    for (const Filesystem::Path& path : Filesystem::list_directory(Filesystem::Path(folder))){
        const std::string name = path.filename().string();
        if (!name.ends_with(".json")){
            continue;
        }
        std::string text;
        if (!file_to_string(path.string(), text)){
            ret.problems.push_back(std::format("{}: the file cannot be read", name));
            continue;
        }
        //  Notepad may have written a byte order mark.
        if (text.starts_with("\xef\xbb\xbf")){
            text.erase(0, 3);
        }
        ret.plans.emplace_back(name, std::move(text));
        try{
            load_plza_story(no_hooks, ret.plans);
        }catch (const ParseException& error){
            //  A built-in part after it can be the one that no longer fits.
            ret.problems.push_back(
                error.message().starts_with(name + ": ")
                    ? error.message()
                    : std::format("{}: the built-in story does not fit after it: {}", name, error.message())
            );
            ret.plans.pop_back();
        }
    }
    return ret;
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation

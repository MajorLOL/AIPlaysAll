/*  AIPlaysAll Old Settings
 *
 *  Part of AIPlaysAll (Claude GG before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <exception>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "AIPlaysAll_OldSettings.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


const char* const OLD_SETTINGS_FILE_NAMES[2] = {
    "ClaudeGG-Settings.json",
    "SerialPrograms-Settings.json",
};

namespace{

const char OLD_PREFIX[] = "ClaudeGG-";
const char NEW_PREFIX[] = "AIPlaysAll-";

const char OLD_ORGANIZATION[] = "ClaudeGG";
const char NEW_ORGANIZATION[] = "AIPlaysAll";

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
            //  A program that still has an old name takes nothing from
            //  itself, and nothing from a name that is older still than its
            //  own (that one took it over when it was new).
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


int take_over_renamed_files(const std::string& folder){
    const QDir directory(QString::fromStdString(folder));
    const QStringList names = directory.entryList(
        QStringList{QString(OLD_PREFIX) + "*"}, QDir::Files | QDir::Hidden, QDir::Name
    );
    int moved = 0;
    for (const QString& name : names){
        //  The name test of entryList() does not care about case.
        if (!name.startsWith(OLD_PREFIX, Qt::CaseSensitive)){
            continue;
        }
        //  The settings are copied by take_over_old_settings(), and an old
        //  build that is started again still needs them; a log is not taken.
        if (name == OLD_SETTINGS_FILE_NAMES[0] || name.endsWith(".log", Qt::CaseInsensitive)){
            continue;
        }
        const QString new_name = NEW_PREFIX + name.mid((qsizetype)sizeof(OLD_PREFIX) - 1);
        const QString to = directory.filePath(new_name);
        if (QFileInfo::exists(to)){
            continue;
        }
        if (QFile::rename(directory.filePath(name), to)){
            moved++;
        }
    }
    return moved;
}



std::string settings_store(const char* application){
    const QString path = QSettings(QSettings::IniFormat, QSettings::UserScope, NEW_ORGANIZATION, application).fileName();
    if (!QFile::exists(path)){
        const QString old_path = QSettings(QSettings::IniFormat, QSettings::UserScope, OLD_ORGANIZATION, application).fileName();
        if (QFile::exists(old_path)){
            (void)QDir().mkpath(QFileInfo(path).absolutePath());
            (void)QFile::copy(old_path, path);
        }
    }
    return path.toStdString();
}



}
}

/*  AIPlaysAll Favorites
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <string>
#include <QFile>
#include <QSettings>
#include <QTemporaryDir>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll_Favorites.h"
#include "AIPlaysAll_InstancePaths.h"
#include "AIPlaysAll_Instances.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

QString favorites_file(){
    return QString::fromStdString(path_with_slash(shared_base_path())) + "UserSettings/AIPlaysAll-Favorites.ini";
}

std::set<QString> read_favorites(const QString& file){
    const QSettings settings(file, QSettings::IniFormat);
    std::set<QString> ids;
    for (const QString& id : settings.allKeys()){
        if (settings.value(id).toBool()){
            ids.insert(id);
        }
    }
    return ids;
}

bool write_favorite(const QString& file, const QString& id, bool favorite){
    QSettings settings(file, QSettings::IniFormat);
    if (favorite){
        settings.setValue(id, true);
    }else{
        settings.remove(id);
    }
    settings.sync();
    return settings.status() == QSettings::NoError;
}

}


std::set<QString> favorites(){
    return is_test_run() ? std::set<QString>() : read_favorites(favorites_file());
}

bool set_favorite(const QString& id, bool favorite){
    return is_test_run() || write_favorite(favorites_file(), id, favorite);
}



namespace{

class Test_Favorites : public UnitTest{
public:
    Test_Favorites()
        : UnitTest("AIPlaysAll::Favorites")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        QTemporaryDir temp;
        if (!temp.isValid()){
            return "There is no temporary folder.";
        }
        const QString file = temp.filePath("UserSettings/Favorites.ini");
        const QString den = "PokemonSwSh:MaxLair-Standard";
        const QString odd = QString::fromUtf8("Pok\xc3\xa9mon: a/b (50%), c=d");

        std::string failures;
        auto check = [&](bool ok, const char* what){
            if (!ok){
                failures += (failures.empty() ? "" : ", ") + std::string(what);
            }
        };
        check(read_favorites(file).empty(), "none without a file");
        check(write_favorite(file, den, true) && write_favorite(file, odd, true), "two stars");
        check(read_favorites(file) == std::set<QString>{den, odd}, "both are read again");

        check(write_favorite(file, odd, false), "a star taken away");
        check(read_favorites(file) == std::set<QString>{den}, "the other one stays");

        //  Another installation has given a star meanwhile.
        const QString other = "PokemonSV:AutoStory";
        {
            QFile text(file);
            const QByteArray lines = "[General]\nPokemonSwSh%3AMaxLair-Standard=true\nPokemonSV%3AAutoStory=true\n";
            check(text.open(QIODevice::WriteOnly) && text.write(lines) == lines.size(), "the file of the other");
        }
        check(write_favorite(file, odd, true), "a star after that");
        check(read_favorites(file) == std::set<QString>{den, odd, other}, "the star of the other installation stays");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_Favorites(UnitTestDatabase& database){
    database.add<Test_Favorites>();
}



}
}

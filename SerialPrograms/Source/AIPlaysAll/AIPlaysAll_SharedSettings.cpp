/*  AIPlaysAll Shared Settings
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <string>
#include <utility>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>
#include <QTimer>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Logging/GlobalLogger.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonFramework/Options/Environment/ThemeSelectorOption.h"
#include "CommonFramework/PersistentSettings.h"
#include "AIPlaysAll_InstancePaths.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_SharedSettings.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

namespace{

const char* const LOOK = "look";
const char* const LANGUAGE = "language";
const char* const WITH_WINDOWS = "start_with_windows";

QJsonObject object_in(const QString& path){
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)){
        return QJsonObject();
    }
    QByteArray content = file.readAll();
    if (content.startsWith("\xef\xbb\xbf")){
        content.remove(0, 3);
    }
    return QJsonDocument::fromJson(content).object();
}

QString slug_of(const IntegerEnumDropdownCell& option){
    return QString::fromStdString(option.database().find(option.current_value())->slug);
}
void take_slug(IntegerEnumDropdownCell& option, const QString& slug){
    const EnumEntry* entry = option.database().find_slug(slug.toStdString());
    if (entry != nullptr && entry->enabled){
        option.set_value(entry->enum_value);
    }
}

}


SharedSettings::SharedSettings(QString file, Role role)
    : m_file(std::move(file))
    , m_role(role)
{}

QJsonObject SharedSettings::read() const{
    return object_in(m_file);
}
bool SharedSettings::write(const QJsonObject& shared) const{
    QDir().mkpath(QFileInfo(m_file).absolutePath());
    QSaveFile file(m_file);
    if (!file.open(QIODevice::WriteOnly)){
        return false;
    }
    file.write(QJsonDocument(shared).toJson());
    //  (False while another window reads it: written at the next step.)
    return file.commit();
}

QJsonObject SharedSettings::step(const QJsonObject& own){
    QJsonObject shared = read();
    QJsonObject take;
    QJsonObject give;
    for (auto item = own.begin(); item != own.end(); ++item){
        const QString name = item.key();
        const QString mine = item.value().toString();
        const QString now = shared.value(name).toString();
        const QString last = m_last.value(name).toString();
        if (m_role == Role::FOLLOWS){
            if (!now.isEmpty() && now != mine){
                take[name] = now;
            }
        }else if (now.isEmpty()){
            if (m_role == Role::FIRST || (!last.isEmpty() && mine != last)){
                give[name] = mine;
            }else{
                m_last[name] = mine;
            }
        }else if (now != last){
            m_last[name] = now;
            if (now != mine){
                take[name] = now;
            }
        }else if (mine != last){
            give[name] = mine;
        }
    }
    if (!give.isEmpty()){
        for (auto item = give.begin(); item != give.end(); ++item){
            shared[item.key()] = item.value();
        }
        if (write(shared)){
            for (auto item = give.begin(); item != give.end(); ++item){
                m_last[item.key()] = item.value();
            }
        }
    }
    return take;
}


bool any_starts_with_windows(const QStringList& settings_files){
    for (const QString& path : settings_files){
        if (object_in(path).value("20-GlobalSettings").toObject().value("START_WITH_WINDOWS").toBool()){
            return true;
        }
    }
    return false;
}


void start_shared_settings(){
    if (is_test_run()){
        return;
    }
    const std::string base = shared_base_path();
    //  (A window that only shows the installations does not write their settings.)
    static const bool ONLY_SHOWS = is_overview_process();
    static SharedSettings shared(
        QDir(QString::fromStdString(base)).filePath("UserSettings/AIPlaysAll-Shared.json"),
        ONLY_SHOWS ? SharedSettings::Role::FOLLOWS : is_main_instance() ? SharedSettings::Role::FIRST : SharedSettings::Role::OTHER
    );
#ifdef _WIN32
    if (!ONLY_SHOWS && is_main_instance() && !shared.read().contains(WITH_WINDOWS)){
        const QString name = QFileInfo(QString::fromStdString(PROGRAM_SETTING_JSON_PATH())).fileName();
        QStringList files;
        for (const InstanceInfo& info : InstanceRegistry(base).list(QDateTime::currentMSecsSinceEpoch(), false)){
            files << QString::fromStdString(instance_data_path(base, info.id.toStdString())) + "UserSettings/" + name;
        }
        if (any_starts_with_windows(files)){
            GlobalSettings::instance().START_WITH_WINDOWS = true;
        }
    }
#endif
    const auto step = []() -> bool{
        GlobalSettings& settings = GlobalSettings::instance();
        QJsonObject own;
        own[LOOK] = slug_of(*settings.THEME);
        own[LANGUAGE] = slug_of(settings.LANGUAGE);
#ifdef _WIN32
        //  (The list of Windows is installation 1's to change.)
        if (!ONLY_SHOWS){
            own[WITH_WINDOWS] = (bool)settings.START_WITH_WINDOWS ? "on" : "off";
        }
#endif
        const QJsonObject take = shared.step(own);
        if (take.isEmpty()){
            return false;
        }
        if (take.contains(LOOK)){
            take_slug(*settings.THEME, take.value(LOOK).toString());
        }
        if (take.contains(LANGUAGE)){
            take_slug(settings.LANGUAGE, take.value(LANGUAGE).toString());
        }
        if (take.contains(WITH_WINDOWS)){
            settings.START_WITH_WINDOWS = take.value(WITH_WINDOWS).toString() == "on";
        }
        global_logger_tagged().log(
            "Settings: the same as in the other consoles now: " +
            QJsonDocument(take).toJson(QJsonDocument::Compact).toStdString(),
            COLOR_BLUE
        );
        return true;
    };
    step();
    QTimer* timer = new QTimer(QCoreApplication::instance());
    timer->setInterval(1000);
    QObject::connect(timer, &QTimer::timeout, timer, [step]{
        if (step() && !ONLY_SHOWS){
            PERSISTENT_SETTINGS().write();
        }
    });
    timer->start();
}


}
}

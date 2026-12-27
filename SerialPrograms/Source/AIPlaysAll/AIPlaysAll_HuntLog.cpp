/*  AIPlaysAll Hunt Log
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <utility>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QTemporaryDir>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Logging/Logger.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_HuntLog.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

//  A number of the file that cannot be below zero.
uint64_t count_of(const QJsonObject& json, const char* key){
    return (uint64_t)std::max<qint64>(0, json.value(key).toInteger());
}
int64_t time_of(const QJsonObject& json, const char* key){
    return std::max<qint64>(0, json.value(key).toInteger());
}

}


HuntLog& HuntLog::instance(){
    static HuntLog log(is_test_run() ? std::string() : SETTINGS_PATH() + "AIPlaysAll-HuntLog.json");
    return log;
}

HuntLog::HuntLog(std::string path)
    : m_path(std::move(path))
    , m_last_save(std::chrono::steady_clock::now() - std::chrono::hours(1))
{
    if (m_path.empty()){
        return;
    }
    QFile file(QString::fromStdString(m_path));
    if (!file.open(QIODevice::ReadOnly)){
        return;     //  The first time.
    }
    const QByteArray bytes = file.readAll();
    file.close();
    if (!from_bytes(bytes)){
        //  Not thrown away: the next save would write over it.
        const QString aside = QString::fromStdString(m_path) + ".broken";
        QFile::remove(aside);
        QFile::rename(QString::fromStdString(m_path), aside);
        global_logger_tagged().log("The hunt log could not be read. It is kept as " + aside.toStdString() + ".", COLOR_RED);
    }
}
HuntLog::~HuntLog(){
    try{
        save(true);
    }catch (...){}
}


HuntPhase HuntLog::phase(const std::string& hunt) const{
    std::lock_guard<std::mutex> lg(m_lock);
    const auto iter = m_hunts.find(hunt);
    return iter == m_hunts.end() ? HuntPhase() : iter->second;
}
void HuntLog::set_phase(const std::string& hunt, const HuntPhase& phase){
    std::lock_guard<std::mutex> lg(m_lock);
    HuntPhase& mine = m_hunts[hunt];
    m_changed |= !(mine == phase);
    mine = phase;
}

void HuntLog::saw(const std::string& game, const std::string& species, bool shiny){
    if (species.empty()){
        return;
    }
    std::lock_guard<std::mutex> lg(m_lock);
    SpeciesLog& log = m_games[game].species[species];
    log.seen++;
    log.shiny += shiny ? 1 : 0;
    log.last = QDateTime::currentMSecsSinceEpoch();
    m_changed = true;
}
std::map<std::string, SpeciesLog> HuntLog::species(const std::string& game) const{
    std::lock_guard<std::mutex> lg(m_lock);
    const auto iter = m_games.find(game);
    return iter == m_games.end() ? std::map<std::string, SpeciesLog>() : iter->second.species;
}
void HuntLog::forget_species(const std::string& game){
    std::lock_guard<std::mutex> lg(m_lock);
    const auto iter = m_games.find(game);
    if (iter != m_games.end() && !iter->second.species.empty()){
        iter->second.species.clear();
        m_changed = true;
    }
}

std::set<std::string> HuntLog::wishes(const std::string& game) const{
    std::lock_guard<std::mutex> lg(m_lock);
    const auto iter = m_games.find(game);
    return iter == m_games.end() ? std::set<std::string>() : iter->second.wishes;
}
void HuntLog::set_wishes(const std::string& game, std::set<std::string> species){
    std::lock_guard<std::mutex> lg(m_lock);
    std::set<std::string>& mine = m_games[game].wishes;
    if (mine != species){
        mine = std::move(species);
        m_changed = true;
    }
}


void HuntLog::save(bool now){
    if (m_path.empty()){
        return;
    }
    std::lock_guard<std::mutex> lg(m_lock);
    const auto time = std::chrono::steady_clock::now();
    if (!m_changed || (!now && time - m_last_save < std::chrono::seconds(30))){
        return;
    }
    m_last_save = time;     //  Also when it fails: not again at every battle.
    const QString path = QString::fromStdString(m_path);
    QDir().mkpath(QFileInfo(path).absolutePath());
    const QByteArray bytes = to_bytes_locked();
    QSaveFile file(path);
    if (file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit()){
        m_changed = false;
        return;
    }
    global_logger_tagged().log("The hunt log could not be written: " + file.errorString().toStdString(), COLOR_RED);
}


QByteArray HuntLog::to_bytes() const{
    std::lock_guard<std::mutex> lg(m_lock);
    return to_bytes_locked();
}
QByteArray HuntLog::to_bytes_locked() const{
    QJsonObject hunts;
    for (const auto& item : m_hunts){
        QJsonObject json;
        json["looked"] = (qint64)item.second.looked;
        json["ran_ms"] = (qint64)item.second.ran_ms;
        json["all_looked"] = (qint64)item.second.all_looked;
        json["all_ran_ms"] = (qint64)item.second.all_ran_ms;
        json["shinies"] = (qint64)item.second.shinies;
        json["last_shiny"] = (qint64)item.second.last_shiny;
        hunts[QString::fromStdString(item.first)] = json;
    }
    QJsonObject games;
    for (const auto& item : m_games){
        QJsonObject species;
        for (const auto& one : item.second.species){
            QJsonObject json;
            json["seen"] = (qint64)one.second.seen;
            json["shiny"] = (qint64)one.second.shiny;
            json["last"] = (qint64)one.second.last;
            species[QString::fromStdString(one.first)] = json;
        }
        QJsonArray wishes;
        for (const std::string& slug : item.second.wishes){
            wishes.append(QString::fromStdString(slug));
        }
        QJsonObject game;
        game["species"] = species;
        game["wishes"] = wishes;
        games[QString::fromStdString(item.first)] = game;
    }
    QJsonObject json;
    json["hunts"] = hunts;
    json["games"] = games;
    return QJsonDocument(json).toJson(QJsonDocument::Indented);
}
bool HuntLog::from_bytes(const QByteArray& bytes){
    const QJsonDocument document = QJsonDocument::fromJson(bytes);
    if (!document.isObject() || !document.object().value("hunts").isObject()){
        return false;
    }
    std::map<std::string, HuntPhase> hunts;
    const QJsonObject json_hunts = document.object().value("hunts").toObject();
    for (auto iter = json_hunts.begin(); iter != json_hunts.end(); ++iter){
        const QJsonObject json = iter.value().toObject();
        HuntPhase phase;
        phase.looked = count_of(json, "looked");
        phase.ran_ms = time_of(json, "ran_ms");
        phase.all_looked = std::max(phase.looked, count_of(json, "all_looked"));
        phase.all_ran_ms = std::max(phase.ran_ms, time_of(json, "all_ran_ms"));
        phase.shinies = count_of(json, "shinies");
        phase.last_shiny = time_of(json, "last_shiny");
        hunts[iter.key().toStdString()] = phase;
    }
    std::map<std::string, Game> games;
    const QJsonObject json_games = document.object().value("games").toObject();
    for (auto iter = json_games.begin(); iter != json_games.end(); ++iter){
        Game& game = games[iter.key().toStdString()];
        const QJsonObject species = iter.value().toObject().value("species").toObject();
        for (auto one = species.begin(); one != species.end(); ++one){
            const QJsonObject json = one.value().toObject();
            SpeciesLog& log = game.species[one.key().toStdString()];
            log.seen = count_of(json, "seen");
            log.shiny = count_of(json, "shiny");
            log.last = time_of(json, "last");
        }
        for (const QJsonValue& slug : iter.value().toObject().value("wishes").toArray()){
            if (slug.isString() && !slug.toString().isEmpty()){
                game.wishes.insert(slug.toString().toStdString());
            }
        }
    }
    std::lock_guard<std::mutex> lg(m_lock);
    m_hunts = std::move(hunts);
    m_games = std::move(games);
    return true;
}



namespace{

class Test_HuntLog : public UnitTest{
public:
    Test_HuntLog()
        : UnitTest("AIPlaysAll::HuntLog")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        QTemporaryDir folder;
        if (!folder.isValid()){
            return "No temporary folder.";
        }
        const std::string path = folder.filePath("sub/log.json").toStdString();

        HuntPhase phase;
        phase.looked = 3211;
        phase.ran_ms = 51600000;
        phase.all_looked = 12000;
        phase.all_ran_ms = 199000000;
        phase.shinies = 2;
        phase.last_shiny = 1798000000000;
        {
            HuntLog log(path);
            if (!(log.phase("PokemonFRLG:ShinyHuntRepel") == HuntPhase())){
                return "A new log is not empty.";
            }
            log.set_phase("PokemonFRLG:ShinyHuntRepel", phase);
            log.saw("PokemonFRLG", "pidgey", false);
            log.saw("PokemonFRLG", "pidgey", true);
            log.saw("PokemonFRLG", "", true);
            log.saw("PokemonFRLG", "abra", false);
            log.set_wishes("PokemonFRLG", {"scyther", "abra"});
            log.save(false);
            if (!QFile::exists(QString::fromStdString(path))){
                return "The first save did not write the file.";
            }
            log.saw("PokemonFRLG", "pidgey", false);
            //  Not written now (within half a minute), but at the end.
            log.save(false);
            if (HuntLog(path).species("PokemonFRLG")["pidgey"].seen != 2){
                return "It was written twice within half a minute.";
            }
        }
        {
            const HuntLog log(path);
            if (!(log.phase("PokemonFRLG:ShinyHuntRepel") == phase)){
                return "The phase of the hunt came back different.";
            }
            std::map<std::string, SpeciesLog> species = log.species("PokemonFRLG");
            if (species.size() != 2 || species["pidgey"].seen != 3 || species["pidgey"].shiny != 1 ||
                species["abra"].seen != 1 || species["abra"].shiny != 0
            ){
                return "The species came back different: " + log.to_bytes().toStdString();
            }
            if (log.wishes("PokemonFRLG") != std::set<std::string>{"abra", "scyther"} || !log.wishes("PokemonRSE").empty()){
                return "The wish list came back different.";
            }
        }
        //  A broken file is kept, not written over.
        {
            QFile file(QString::fromStdString(path));
            if (!file.open(QIODevice::WriteOnly) || file.write("{\"hunts\":") <= 0){
                return "The test could not write its file.";
            }
        }
        {
            HuntLog log(path);
            log.saw("PokemonFRLG", "abra", false);
        }
        if (!QFile::exists(QString::fromStdString(path) + ".broken")){
            return "A broken file was not kept.";
        }
        if (HuntLog(path).species("PokemonFRLG")["abra"].seen != 1){
            return "Nothing was written after a broken file.";
        }
        return true;
    }
};

}

void add_tests_HuntLog(UnitTestDatabase& database){
    database.add<Test_HuntLog>();
}


}
}

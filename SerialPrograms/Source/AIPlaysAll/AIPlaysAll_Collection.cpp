/*  AIPlaysAll Collection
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
#include <QLockFile>
#include <QSaveFile>
#include <QTemporaryDir>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Logging/Logger.h"
#include "AIPlaysAll_InstancePaths.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_Collection.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Collection{


namespace{

int count_of(const QJsonObject& json, const char* key){
    return (int)std::clamp<qint64>(json.value(key).toInteger(), 0, 100000);
}
int64_t time_of(const QJsonObject& json, const char* key){
    return std::max<qint64>(0, json.value(key).toInteger());
}
std::string text_of(const QJsonObject& json, const char* key){
    return json.value(key).toString().toStdString();
}

std::string installation_of(const std::string& id){
    return id.empty() ? current_instance() : id;
}

//  What both know of a species, when two saves turn out to be one.
void join(Species& mine, const Species& other){
    mine.boxes = std::max(mine.boxes, other.boxes);
    mine.shiny = std::max(mine.shiny, other.shiny);
    mine.caught |= other.caught;
    mine.last = std::max(mine.last, other.last);
}

}


std::set<std::string> Save::owned() const{
    std::set<std::string> out;
    for (const auto& item : species){
        if (item.second.have()){
            out.insert(item.first);
        }
    }
    return out;
}
std::set<std::string> Save::spare(int leave) const{
    std::set<std::string> out;
    for (const auto& item : species){
        if (item.second.boxes > leave){
            out.insert(item.first);
        }
    }
    return out;
}


//  ---------------------------------------------------------------------
//  The file
//  ---------------------------------------------------------------------

Store::Store(std::string path)
    : m_path(std::move(path))
{}

Store& Store::instance(){
    static Store store(is_test_run()
        ? std::string()
        : path_with_slash(shared_base_path()) + "UserSettings/AIPlaysAll-Collection.json"
    );
    return store;
}

uint64_t Store::number() const{
    std::lock_guard<std::mutex> lg(m_lock);
    return m_number;
}

Save& Store::Data::save(SaveId id){
    id.installation = installation_of(id.installation);
    if (id.version.empty()){
        const auto chosen = versions.find({id.installation, id.game});
        if (chosen != versions.end()){
            id.version = chosen->second;
        }
    }
    Save& save = saves[id];
    save.id = id;
    return save;
}

Store::Data Store::read_locked() const{
    if (m_path.empty()){
        return m_memory;
    }
    Data data;
    QFile file(QString::fromStdString(m_path));
    if (!file.open(QIODevice::ReadOnly)){
        return data;    //  The first time.
    }
    const QByteArray bytes = file.readAll();
    file.close();
    if (!from_bytes(data, bytes)){
        //  Not thrown away: the next change would write over it.
        const QString aside = QString::fromStdString(m_path) + ".broken";
        QFile::remove(aside);
        QFile::rename(QString::fromStdString(m_path), aside);
        global_logger_tagged().log("The collection could not be read. It is kept as " + aside.toStdString() + ".", COLOR_RED);
        return Data();
    }
    return data;
}
Store::Data Store::read() const{
    std::lock_guard<std::mutex> lg(m_lock);
    return read_locked();
}

bool Store::change(const std::function<bool(Data& data)>& change){
    std::lock_guard<std::mutex> lg(m_lock);
    if (m_path.empty()){
        if (change(m_memory)){
            m_number++;
        }
        return true;
    }
    const QString path = QString::fromStdString(m_path);
    QDir().mkpath(QFileInfo(path).absolutePath());
    //  The other installations write in it too. The lock of one that crashed
    //  is broken by Qt, which sees that its process is gone.
    QLockFile lock(path + ".lock");
    lock.setStaleLockTime(15000);
    if (!lock.tryLock(5000)){
        global_logger_tagged().log("The collection is in use by another installation: this change is not kept.", COLOR_RED);
        return false;
    }
    Data data = read_locked();
    if (!change(data)){
        return true;
    }
    const QByteArray bytes = to_bytes(data);
    QSaveFile file(path);
    if (file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit()){
        m_number++;
        return true;
    }
    global_logger_tagged().log("The collection could not be written: " + file.errorString().toStdString(), COLOR_RED);
    return false;
}

QByteArray Store::to_bytes(const Data& data){
    QJsonArray saves;
    for (const auto& item : data.saves){
        const Save& save = item.second;
        QJsonObject species;
        for (const auto& one : save.species){
            QJsonObject json;
            json["boxes"] = one.second.boxes;
            json["shiny"] = one.second.shiny;
            json["caught"] = one.second.caught;
            json["last"] = (qint64)one.second.last;
            species[QString::fromStdString(one.first)] = json;
        }
        QJsonObject json;
        json["installation"] = QString::fromStdString(item.first.installation);
        json["game"] = QString::fromStdString(item.first.game);
        json["version"] = QString::fromStdString(item.first.version);
        json["boxes_read"] = (qint64)save.boxes_read;
        json["species"] = species;
        saves.append(json);
    }
    QJsonArray versions;
    for (const auto& item : data.versions){
        QJsonObject json;
        json["installation"] = QString::fromStdString(item.first.first);
        json["game"] = QString::fromStdString(item.first.second);
        json["version"] = QString::fromStdString(item.second);
        versions.append(json);
    }
    QJsonObject json;
    json["saves"] = saves;
    json["versions"] = versions;
    return QJsonDocument(json).toJson(QJsonDocument::Indented);
}
bool Store::from_bytes(Data& data, const QByteArray& bytes){
    const QJsonDocument document = QJsonDocument::fromJson(bytes);
    if (!document.isObject() || !document.object().value("saves").isArray()){
        return false;
    }
    Data out;
    for (const QJsonValue& value : document.object().value("saves").toArray()){
        const QJsonObject json = value.toObject();
        const SaveId id{text_of(json, "installation"), text_of(json, "game"), text_of(json, "version")};
        if (id.installation.empty() || id.game.empty()){
            continue;
        }
        Save& save = out.saves[id];
        save.id = id;
        save.boxes_read = time_of(json, "boxes_read");
        const QJsonObject species = json.value("species").toObject();
        for (auto one = species.begin(); one != species.end(); ++one){
            const QJsonObject fields = one.value().toObject();
            Species& entry = save.species[one.key().toStdString()];
            entry.boxes = count_of(fields, "boxes");
            entry.shiny = std::min(entry.boxes, count_of(fields, "shiny"));
            entry.caught = fields.value("caught").toBool();
            entry.last = time_of(fields, "last");
        }
    }
    for (const QJsonValue& value : document.object().value("versions").toArray()){
        const QJsonObject json = value.toObject();
        const std::string version = text_of(json, "version");
        if (!version.empty()){
            out.versions[{text_of(json, "installation"), text_of(json, "game")}] = version;
        }
    }
    data = std::move(out);
    return true;
}


//  ---------------------------------------------------------------------
//  What the programs and the page call
//  ---------------------------------------------------------------------

namespace{

bool change_caught(Store& store, const SaveId& id, const std::string& slug, bool shiny, int step){
    if (id.game.empty() || slug.empty()){
        return true;
    }
    return store.change([&](Store::Data& data){
        Species& entry = data.save(id).species[slug];
        entry.boxes = std::max(0, entry.boxes + step);
        entry.shiny = std::clamp(entry.shiny + (shiny ? step : 0), 0, entry.boxes);
        entry.caught = true;
        entry.last = QDateTime::currentMSecsSinceEpoch();
        return true;
    });
}
bool change_registered(Store& store, const SaveId& id, const std::set<std::string>& slugs){
    if (id.game.empty() || slugs.empty()){
        return true;
    }
    return store.change([&](Store::Data& data){
        Save& save = data.save(id);
        bool changed = false;
        for (const std::string& slug : slugs){
            if (slug.empty()){
                continue;
            }
            Species& entry = save.species[slug];
            if (!entry.caught){
                entry.caught = true;
                entry.last = QDateTime::currentMSecsSinceEpoch();
                changed = true;
            }
        }
        return changed;
    });
}
bool change_boxes(Store& store, const SaveId& id, const std::map<std::string, Count>& counts, bool all){
    if (id.game.empty()){
        return true;
    }
    return store.change([&](Store::Data& data){
        Save& save = data.save(id);
        const int64_t now = QDateTime::currentMSecsSinceEpoch();
        if (all){
            save.boxes_read = now;
            for (auto& item : save.species){
                item.second.caught |= item.second.boxes > 0;
                item.second.boxes = 0;
                item.second.shiny = 0;
            }
        }
        for (const auto& item : counts){
            if (item.first.empty() || item.second.all <= 0){
                continue;
            }
            Species& entry = save.species[item.first];
            entry.boxes = std::max(entry.boxes, item.second.all);
            entry.shiny = std::min(entry.boxes, std::max(entry.shiny, item.second.shiny));
            entry.caught = true;
            entry.last = now;
        }
        return true;
    });
}
bool change_mark(Store& store, const SaveId& id, const std::string& slug, bool have){
    if (id.game.empty() || slug.empty()){
        return true;
    }
    return store.change([&](Store::Data& data){
        Save& save = data.save(id);
        if (!have){
            return save.species.erase(slug) > 0;
        }
        Species& entry = save.species[slug];
        const bool changed = !entry.caught;
        entry.caught = true;
        if (changed){
            entry.last = QDateTime::currentMSecsSinceEpoch();
        }
        return changed;
    });
}
bool change_version(Store& store, const std::string& installation_id, const std::string& game, const std::string& version){
    const std::string installation = installation_of(installation_id);
    if (game.empty()){
        return true;
    }
    return store.change([&](Store::Data& data){
        std::string& chosen = data.versions[{installation, game}];
        if (chosen == version){
            return false;
        }
        chosen = version;
        if (version.empty()){
            data.versions.erase({installation, game});
            return true;
        }
        const auto nameless = data.saves.find(SaveId{installation, game, std::string()});
        if (nameless != data.saves.end()){
            const Save old = std::move(nameless->second);
            data.saves.erase(nameless);
            Save& save = data.save(SaveId{installation, game, version});
            save.boxes_read = std::max(save.boxes_read, old.boxes_read);
            for (const auto& item : old.species){
                join(save.species[item.first], item.second);
            }
        }
        return true;
    });
}
std::vector<Save> all_saves(const Store& store){
    std::vector<Save> out;
    Store::Data data = store.read();
    for (auto& item : data.saves){
        out.push_back(std::move(item.second));
    }
    return out;
}

}


std::vector<Save> saves(){
    return all_saves(Store::instance());
}
std::string version(const std::string& installation, const std::string& game){
    const Store::Data data = Store::instance().read();
    const auto chosen = data.versions.find({installation_of(installation), game});
    return chosen == data.versions.end() ? std::string() : chosen->second;
}
bool caught(const SaveId& id, const std::string& slug, bool shiny){
    return change_caught(Store::instance(), id, slug, shiny, 1);
}
bool gave_away(const SaveId& id, const std::string& slug, bool shiny){
    return change_caught(Store::instance(), id, slug, shiny, -1);
}
bool registered(const SaveId& id, const std::set<std::string>& slugs){
    return change_registered(Store::instance(), id, slugs);
}
bool set_boxes(const SaveId& id, const std::map<std::string, Count>& counts, bool all){
    return change_boxes(Store::instance(), id, counts, all);
}
bool mark(const SaveId& id, const std::string& slug, bool have){
    return change_mark(Store::instance(), id, slug, have);
}
bool set_version(const std::string& installation, const std::string& game, const std::string& version){
    return change_version(Store::instance(), installation, game, version);
}
bool forget(const SaveId& id){
    return Store::instance().change([&](Store::Data& data){
        SaveId whole = id;
        whole.installation = installation_of(id.installation);
        return data.saves.erase(whole) > 0;
    });
}



//  ---------------------------------------------------------------------
//  Tests
//  ---------------------------------------------------------------------

namespace{

class Test_Collection : public UnitTest{
public:
    Test_Collection()
        : UnitTest("AIPlaysAll::Collection")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        (void)logger;
        (void)scope;
        QTemporaryDir folder;
        if (!folder.isValid()){
            return "No temporary folder.";
        }
        const std::string path = folder.filePath("sub/collection.json").toStdString();
        const SaveId fire{"1", "PokemonFRLG", "firered"};
        const SaveId nameless{"2", "PokemonSwSh", ""};

        {
            //  Two installations, each with the file open.
            Store one(path);
            Store two(path);
            if (!all_saves(one).empty()){
                return "A new collection is not empty.";
            }
            change_caught(one, fire, "pidgey", false, 1);
            change_caught(two, nameless, "zigzagoon", true, 1);
            change_caught(one, fire, "pidgey", true, 1);
            change_caught(one, fire, "", false, 1);
            change_registered(one, fire, {"abra", "pidgey"});
            const std::vector<Save> all = all_saves(two);
            if (all.size() != 2 || all[0].id != fire || all[1].id != nameless){
                return "Two installations do not see each other's Pokemon.";
            }
            const Species pidgey = all[0].species.at("pidgey");
            if (pidgey.boxes != 2 || pidgey.shiny != 1 || !pidgey.caught || pidgey.last == 0){
                return "Two caught Pidgey are not two.";
            }
            if (all[0].owned() != std::set<std::string>{"abra", "pidgey"} || all[0].spare() != std::set<std::string>{"pidgey"}){
                return "What the save has and can give away is wrong.";
            }
        }
        {
            Store store(path);
            //  Traded away: still registered, never below zero.
            for (int c = 0; c < 3; c++){
                change_caught(store, fire, "pidgey", true, -1);
            }
            const Species pidgey = all_saves(store)[0].species.at("pidgey");
            if (pidgey.boxes != 0 || pidgey.shiny != 0 || !pidgey.have()){
                return "A traded Pokemon is not registered any more, or is below zero.";
            }
            //  Some boxes: what was not seen stays. All of them: it is gone.
            change_boxes(store, fire, {{"rattata", {3, 1}}}, false);
            change_boxes(store, fire, {{"spearow", {2, 0}}, {"", {5, 0}}}, false);
            Save save = all_saves(store)[0];
            if (save.species.at("rattata").boxes != 3 || save.species.at("spearow").boxes != 2 || save.boxes_read != 0 || save.species.count("") != 0){
                return "Reading some of the boxes lost what is in the others.";
            }
            change_boxes(store, fire, {{"spearow", {1, 1}}}, true);
            save = all_saves(store)[0];
            if (save.species.at("rattata").boxes != 0 || !save.species.at("rattata").have() || save.species.at("spearow").boxes != 1 ||
                save.species.at("spearow").shiny != 1 || save.boxes_read == 0
            ){
                return "Reading all boxes did not replace what was known.";
            }
            //  The player's own ticks.
            change_mark(store, fire, "mew", true);
            change_mark(store, fire, "rattata", false);
            save = all_saves(store)[0];
            if (!save.species.at("mew").have() || save.species.at("mew").boxes != 0 || save.species.count("rattata") != 0){
                return "The player's own tick is not kept.";
            }
            //  The version is chosen later: what was kept goes along.
            change_version(store, "2", "PokemonSwSh", "sword");
            change_caught(store, nameless, "wooloo", false, 1);
            const std::vector<Save> all = all_saves(store);
            if (all.size() != 2 || all[1].id.version != "sword" || all[1].owned() != std::set<std::string>{"wooloo", "zigzagoon"}){
                return "Choosing the version lost what was kept without one.";
            }
            const uint64_t number = store.number();
            change_version(store, "2", "PokemonSwSh", "sword");
            change_registered(store, fire, {"mew"});
            if (store.number() != number){
                return "Nothing changed, and it was written all the same.";
            }
        }
        //  A broken file is kept, not written over.
        {
            QFile file(QString::fromStdString(path));
            if (!file.open(QIODevice::WriteOnly) || file.write("{\"saves\":") <= 0){
                return "The test could not write its file.";
            }
        }
        Store store(path);
        change_caught(store, fire, "abra", false, 1);
        if (!QFile::exists(QString::fromStdString(path) + ".broken")){
            return "A broken file was not kept.";
        }
        if (all_saves(store).size() != 1){
            return "Nothing was written after a broken file.";
        }
        return true;
    }
};

}

void add_tests(UnitTestDatabase& database){
    database.add<Test_Collection>();
}


}
}
}

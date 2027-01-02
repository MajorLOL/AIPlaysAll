/*  AIPlaysAll Collection Data
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Logging/Logger.h"
#include "Pokemon/Pokemon_TradeGuide.h"
#include "Pokemon/Resources/Pokemon_PokemonNames.h"
#include "AIPlaysAll_CollectionData.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Collection{


namespace{

const char* const PATH = ":/aiplaysall/collection/collection.json";

std::string text_at(const QJsonArray& list, int index){
    return list.at(index).toString().toStdString();
}
std::vector<std::string> texts_of(const QJsonArray& list){
    std::vector<std::string> out;
    out.reserve((size_t)list.size());
    for (const QJsonValue& item : list){
        out.push_back(item.toString().toStdString());
    }
    return out;
}

Record record_of(const QJsonArray& list){
    Record record;
    const QString kind = list.at(0).toString();
    if (kind == "evolve"){
        record.kind = Record::Kind::EVOLVE;
        record.from = text_at(list, 1);
        record.how = text_at(list, 2);
        record.level = list.at(3).toInt();
        record.item = text_at(list, 3);
    }else if (kind == "breed"){
        record.kind = Record::Kind::BREED;
        record.from = text_at(list, 1);
    }else if (kind == "version"){
        record.kind = Record::Kind::VERSION;
        record.from = text_at(list, 1);
    }else{
        record.how = text_at(list, 1);
        record.place = text_at(list, 2);
        record.chance = list.at(3).toInt();
        record.note = text_at(list, 4);
    }
    return record;
}

VersionInfo version_of(const QJsonObject& json){
    VersionInfo version;
    version.id = json.value("id").toString().toStdString();
    version.name = json.value("name").toString().toStdString();
    for (const QJsonValue& item : json.value("lists").toArray()){
        const QJsonArray list = item.toArray();
        version.lists.push_back({text_at(list, 0), texts_of(list.at(1).toArray())});
    }
    const QJsonObject get = json.value("get").toObject();
    for (auto iter = get.begin(); iter != get.end(); ++iter){
        std::vector<Record>& records = version.get[iter.key().toStdString()];
        for (const QJsonValue& item : iter.value().toArray()){
            records.push_back(record_of(item.toArray()));
        }
    }
    for (const QJsonValue& item : json.value("one_of").toArray()){
        version.one_of.push_back(texts_of(item.toArray()));
    }
    return version;
}

}


std::vector<std::string> VersionInfo::slugs() const{
    std::vector<std::string> out;
    for (const DexList& list : lists){
        out.insert(out.end(), list.slugs.begin(), list.slugs.end());
    }
    return out;
}
bool VersionInfo::has(const std::string& slug) const{
    return std::any_of(lists.begin(), lists.end(), [&](const DexList& list){
        return std::find(list.slugs.begin(), list.slugs.end(), slug) != list.slugs.end();
    });
}
const std::vector<Record>& VersionInfo::records(const std::string& slug) const{
    static const std::vector<Record> NONE;
    const auto iter = get.find(slug);
    return iter == get.end() ? NONE : iter->second;
}
bool VersionInfo::obtainable(const std::string& slug) const{
    const std::vector<Record>& all = records(slug);
    return std::any_of(all.begin(), all.end(), [](const Record& record){
        return record.kind != Record::Kind::VERSION && record.how != "event";
    });
}

const VersionInfo* GameInfo::version(const std::string& id) const{
    for (const VersionInfo& one : versions){
        if (one.id == id){
            return &one;
        }
    }
    return nullptr;
}


CollectionData::CollectionData(const QByteArray& json){
    const QJsonObject root = QJsonDocument::fromJson(json).object();
    m_national = texts_of(root.value("national").toArray());
    for (size_t c = 0; c < m_national.size(); c++){
        m_number[m_national[c]] = (int)c + 1;
    }
    const QJsonObject from = root.value("evolves_from").toObject();
    for (auto iter = from.begin(); iter != from.end(); ++iter){
        m_from[iter.key().toStdString()] = iter.value().toString().toStdString();
    }
    for (const QJsonValue& item : root.value("games").toArray()){
        const QJsonObject object = item.toObject();
        GameInfo game;
        game.key = object.value("key").toString().toStdString();
        game.name = object.value("name").toString().toStdString();
        for (const QJsonValue& version : object.value("versions").toArray()){
            game.versions.push_back(version_of(version.toObject()));
        }
        m_games.push_back(std::move(game));
    }
    if (!m_games.empty()){
        GameInfo home;
        home.key = HOME_KEY;
        home.name = "HOME";
        home.versions.push_back({"home", "HOME", {{"National", m_national}}, {}, {}});
        m_games.push_back(std::move(home));
    }
}

const CollectionData& CollectionData::instance(){
    static const CollectionData data([]{
        QFile file(PATH);
        if (!file.open(QIODevice::ReadOnly)){
            global_logger_tagged().log("Collection: the list of the games is not in the program.", COLOR_RED);
            return QByteArray();
        }
        return file.readAll();
    }());
    return data;
}

const GameInfo* CollectionData::game(const std::string& key) const{
    for (const GameInfo& one : m_games){
        if (one.key == key){
            return &one;
        }
    }
    return nullptr;
}
int CollectionData::number(const std::string& slug) const{
    const auto iter = m_number.find(slug);
    return iter == m_number.end() ? 0 : iter->second;
}
const std::string& CollectionData::evolves_from(const std::string& slug) const{
    static const std::string NONE;
    const auto iter = m_from.find(slug);
    return iter == m_from.end() ? NONE : iter->second;
}
std::set<std::string> CollectionData::line_of(const std::string& slug) const{
    std::set<std::string> line{slug};
    for (bool more = true; more;){
        more = false;
        for (const auto& [child, parent] : m_from){
            if (line.count(parent) != 0 && line.insert(child).second){
                more = true;
            }
        }
    }
    return line;
}


QString species_name(const std::string& slug){
    try{
        if (const Pokemon::PokemonNames* names = Pokemon::get_pokemon_name_nothrow(slug); names != nullptr){
            return QString::fromStdString(names->display_name());
        }
    }catch (...){
        //  The resources are not there yet.
    }
    QStringList words = QString::fromStdString(slug).split('-', Qt::SkipEmptyParts);
    for (QString& word : words){
        word[0] = word[0].toUpper();
    }
    return words.join(' ');
}

QString version_name(const GameInfo& game, const std::string& version){
    const VersionInfo* one = game.version(version);
    return QString::fromStdString(one == nullptr ? game.name : one->name);
}



//  ---------------------------------------------------------------------
//  Tests
//  ---------------------------------------------------------------------

namespace{

class Test_CollectionData : public UnitTest{
public:
    Test_CollectionData()
        : UnitTest("AIPlaysAll::CollectionData")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        (void)logger;
        (void)scope;
        const CollectionData& data = CollectionData::instance();
        if (data.games().size() != 16 || data.national().size() < 1025){
            return "The list of the games is not whole: " + std::to_string(data.games().size()) + " games.";
        }
        if (!CollectionData("{\"games\":").games().empty()){
            return "A broken list gives games.";
        }
        static const std::set<std::string> AT{
            "wild", "water", "fish", "tree", "rock", "gift", "static", "raid", "snag", "npc", "adventure", "roams", "event", "here"
        };
        static const std::set<std::string> EVOLVE{"level", "item", "hold", "trade", "trade-item", "friendship", "special"};
        static const std::set<std::string> NOTES{"", "swarm", "radar", "radio", "morning", "day", "night"};
        for (const GameInfo& game : data.games()){
            for (const VersionInfo& version : game.versions){
                const std::string where = version.id + ": ";
                std::set<std::string> seen;
                for (const std::string& slug : version.slugs()){
                    if (data.number(slug) == 0){
                        return where + "not a Pokemon: " + slug;
                    }
                    if (!seen.insert(slug).second){
                        return where + "twice in the lists: " + slug;
                    }
                }
                for (const auto& [slug, records] : version.get){
                    if (seen.count(slug) == 0 || records.empty()){
                        return where + "a way for what is not in the lists: " + slug;
                    }
                    for (const Record& record : records){
                        bool good = false;
                        switch (record.kind){
                        case Record::Kind::AT:
                            good = AT.count(record.how) != 0 && NOTES.count(record.note) != 0 && record.chance >= 0 && record.chance <= 100;
                            break;
                        case Record::Kind::EVOLVE:
                            good = EVOLVE.count(record.how) != 0 && data.evolves_from(slug) == record.from &&
                                (record.how != "level" || (record.level > 1 && record.level < 100)) &&
                                ((record.how != "item" && record.how != "hold" && record.how != "trade-item") || !record.item.empty());
                            break;
                        case Record::Kind::BREED:
                            good = data.evolves_from(record.from) == slug;
                            break;
                        case Record::Kind::VERSION:
                            good = record.from != version.id && game.version(record.from) != nullptr;
                            break;
                        }
                        if (!good){
                            return where + "a way that makes no sense for " + slug;
                        }
                    }
                }
                for (const std::vector<std::string>& group : version.one_of){
                    for (const std::string& slug : group){
                        if (!version.has(slug)){
                            return where + "a choice of what is not in the game: " + slug;
                        }
                    }
                }
            }
        }
        //  The guide of the trades has the same versions, and says the same of
        //  what only one of them has.
        for (const Pokemon::TradeGuide::Game& guide : Pokemon::TradeGuide::games()){
            const GameInfo* game = data.game(guide.id);
            if (game == nullptr){
                return "The trades know another game: " + guide.id;
            }
            for (const Pokemon::TradeGuide::Version& other : guide.versions){
                const VersionInfo* mine = other.id.empty() ? nullptr : game->version(other.id);
                if (mine == nullptr){
                    if (other.id.empty()){
                        continue;
                    }
                    return "The trades know another version: " + other.id;
                }
                for (const std::string& slug : other.only){
                    if (!mine->obtainable(slug)){
                        return other.id + ": only this version has it, and it has no way: " + slug;
                    }
                }
                for (const VersionInfo& version : game->versions){
                    for (const std::string& slug : other.only){
                        //  (The raids and the islands of Sword and Shield have some of them in both.)
                        if (version.id != other.id && game->key != "PokemonSwSh" && version.obtainable(slug)){
                            return version.id + ": " + slug + " is only in " + other.id;
                        }
                    }
                }
            }
        }
        //  Some that are known for sure.
        const VersionInfo& fire = *data.game("PokemonFRLG")->version("firered");
        if (fire.lists[0].slugs.size() != 151 || fire.records("sandshrew").at(0).from != "leafgreen" || fire.obtainable("mew") ||
            fire.records("alakazam").at(0).how != "trade" || fire.records("pidgeotto").size() < 2 || fire.records("gible").size() != 0
        ){
            return "FireRed is not as the game is.";
        }
        if (data.number("farfetch-d") != 83 || data.line_of("oddish") != std::set<std::string>{"oddish", "gloom", "vileplume", "bellossom"}){
            return "The numbers or the evolutions are wrong.";
        }
        if (species_name("mr-mime").isEmpty() || version_name(*data.game("PokemonFRLG"), "") != "FireRed / LeafGreen"){
            return "The names are wrong.";
        }
        return true;
    }
};

}

void add_tests_CollectionData(UnitTestDatabase& database){
    database.add<Test_CollectionData>();
}


}
}
}

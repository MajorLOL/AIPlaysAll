/*  AIPlaysAll Collection Import
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <functional>
#include <QString>
#include "Common/Cpp/Json/JsonValue.h"
#include "CommonFramework/PersistentSettings.h"
#include "CommonFramework/Logging/Logger.h"
#include "Pokemon/Pokemon_CollectedPokemonInfo.h"
#include "VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_GoalsAndCatches.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll_Collection.h"
#include "AIPlaysAll_CollectionData.h"
#include "AIPlaysAll_CollectionImport.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Collection{

namespace{

//  "PokemonSV:AutoStory" -> "PokemonSV"; empty: no game of the collection.
std::string game_of(const std::string& program){
    const std::string game = program.substr(0, program.find(':'));
    return CollectionData::instance().game(game) == nullptr ? std::string() : game;
}
//  The save of that game on this installation. A game with one version: that one.
SaveId id_of(const std::string& game, const std::string& version){
    const GameInfo* info = CollectionData::instance().game(game);
    const bool one = version.empty() && info != nullptr && info->versions.size() == 1;
    return {std::string(), game, one ? info->versions.front().id : version};
}
//  "qwilfish-hisuian" -> "qwilfish"; empty: no Pokemon.
std::string species_of(std::string slug){
    const CollectionData& data = CollectionData::instance();
    while (!slug.empty() && data.number(slug) == 0){
        const size_t at = slug.rfind('-');
        slug.resize(at == std::string::npos ? 0 : at);
    }
    return slug;
}
std::string species_of(const Pokemon::CollectedPokemonInfo& pokemon){
    const std::string slug = species_of(pokemon.name_slug);
    const std::vector<std::string>& national = CollectionData::instance().national();
    const size_t number = pokemon.national_dex_number;
    return !slug.empty() ? slug : number >= 1 && number <= national.size() ? national[number - 1] : std::string();
}
QString letters_of(const QString& name){
    QString out;
    for (const QChar& c : name.toLower()){
        if (c.isLetterOrNumber()){
            out += c == QChar(0xe9) ? QChar('e') : c;
        }else if (c == QChar(0x2640)){
            out += "female";
        }else if (c == QChar(0x2642)){
            out += "male";
        }
    }
    return out;
}

void quietly(const std::function<void()>& work){
    try{
        work();
    }catch (...){
        global_logger_tagged().log("The collection could not be told what this program caught.", COLOR_RED);
    }
}

std::map<std::string, Count> counts_of(const std::vector<std::optional<Pokemon::CollectedPokemonInfo>>& boxes){
    std::map<std::string, Count> counts;
    for (const std::optional<Pokemon::CollectedPokemonInfo>& pokemon : boxes){
        const std::string slug = pokemon.has_value() ? species_of(*pokemon) : std::string();
        if (!slug.empty()){
            Count& count = counts[slug];
            count.all++;
            count.shiny += pokemon->shiny ? 1 : 0;
        }
    }
    return counts;
}

}


std::string slug_of_name(const std::string& name){
    const QString letters = letters_of(QString::fromStdString(name));
    if (letters.isEmpty()){
        return std::string();
    }
    for (const std::string& slug : CollectionData::instance().national()){
        if (letters_of(QString::fromStdString(slug)) == letters || letters_of(species_name(slug)) == letters){
            return slug;
        }
    }
    return std::string();
}

void program_caught(const std::string& program, const std::set<std::string>& slugs, const std::string& version){
    quietly([&]{
        const std::string game = game_of(program);
        const std::string slug = slugs.size() == 1 ? species_of(*slugs.begin()) : std::string();
        if (!game.empty() && !slug.empty()){
            caught(id_of(game, version), slug);
        }
    });
}

void names_registered(const std::string& program, const std::vector<std::string>& names, const std::string& version){
    quietly([&]{
        const std::string game = game_of(program);
        std::set<std::string> slugs;
        for (const std::string& name : names){
            slugs.insert(slug_of_name(name));
        }
        slugs.erase(std::string());
        if (!game.empty() && !slugs.empty()){
            registered(id_of(game, version), slugs);
        }
    });
}

void numbers_registered(const std::string& program, const std::vector<int>& numbers, const std::string& version){
    quietly([&]{
        const std::string game = game_of(program);
        const std::vector<std::string>& national = CollectionData::instance().national();
        std::set<std::string> slugs;
        for (int number : numbers){
            if (number >= 1 && number <= (int)national.size()){
                slugs.insert(national[(size_t)number - 1]);
            }
        }
        if (!game.empty() && !slugs.empty()){
            registered(id_of(game, version), slugs);
        }
    });
}

void boxes_seen(const std::string& program, const std::vector<std::optional<Pokemon::CollectedPokemonInfo>>& boxes, bool all){
    quietly([&]{
        const std::string game = game_of(program);
        const std::map<std::string, Count> counts = counts_of(boxes);
        //  (Nothing at all: nothing could be read, rather than empty boxes.)
        if (!game.empty() && !counts.empty()){
            set_boxes(id_of(game, std::string()), counts, all);
        }
    });
}

void table_saved(
    const std::string& program, const std::string& version,
    const std::map<std::string, Tally>& before, const std::map<std::string, Tally>& now
){
    quietly([&]{
        const std::string game = game_of(program);
        if (game.empty()){
            return;
        }
        const SaveId id = id_of(game, version);
        std::set<std::string> had;
        for (const auto& item : now){
            if (item.second.caught <= 0 && item.second.shiny <= 0){
                continue;
            }
            const auto old = before.find(item.first);
            const Tally was = old == before.end() ? Tally() : old->second;
            const int more = std::min(item.second.caught - was.caught, 30);
            const int shinies = item.second.shiny - was.shiny;
            if (more <= 0){
                had.insert(item.first);
            }
            for (int c = 0; c < more; c++){
                caught(id, item.first, c < shinies);
            }
        }
        registered(id, had);
    });
}

void import_known(){
    quietly([]{
        const JsonValue* options = PERSISTENT_SETTINGS().panels.get_value("PokemonFRLG:AutoStory");
        if (options == nullptr){
            return;
        }
        std::set<std::string> slugs;
        for (const auto& item : NintendoSwitch::PokemonFRLG::story_catches(*options)){
            if (item.second.caught > 0 || item.second.shiny > 0){
                slugs.insert(item.first);
            }
        }
        if (slugs.empty()){
            return;
        }
        const JsonObject* object = options->to_object();
        const std::string* version = object == nullptr ? nullptr : object->get_string("GAME_VERSION");
        const GameInfo* game = CollectionData::instance().game("PokemonFRLG");
        registered(
            {std::string(), "PokemonFRLG", version != nullptr && game != nullptr && game->version(*version) != nullptr ? *version : std::string()}, slugs
        );
    });
}



//  ---------------------------------------------------------------------
//  Tests
//  ---------------------------------------------------------------------

namespace{

class Test_CollectionImport : public UnitTest{
public:
    Test_CollectionImport()
        : UnitTest("AIPlaysAll::CollectionImport")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        (void)logger;
        (void)scope;
        const std::pair<const char*, const char*> names[]{
            {"PIDGEY", "pidgey"}, {"MR.MIME", "mr-mime"}, {"Mr. Mime", "mr-mime"}, {"FARFETCH'D", "farfetch-d"}, {"Ho-Oh", "ho-oh"},
            {"HO-OH", "ho-oh"}, {"NIDORAN\xe2\x99\x80", "nidoran-f"}, {"NIDORAN", ""}, {"a Pokemon", ""}, {"", ""}, {"Porygon2", "porygon2"},
        };
        for (const auto& name : names){
            const std::string slug = slug_of_name(name.first);
            if (slug != name.second){
                return std::string(name.first) + " is not " + slug + ".";
            }
        }
        if (game_of("PokemonSV:AutoStory") != "PokemonSV" || game_of("PokemonHome") != HOME_KEY || !game_of("Balatro:ClaudePlays").empty()){
            return "The game of a program is wrong.";
        }
        if (species_of(std::string("qwilfish-hisuian")) != "qwilfish" || species_of(std::string("mr-mime")) != "mr-mime" || !species_of(std::string("egg")).empty()){
            return "The species of a form is wrong.";
        }
        std::vector<std::optional<Pokemon::CollectedPokemonInfo>> boxes(4);
        boxes[0].emplace();
        boxes[0]->name_slug = "pidgey";
        boxes[2].emplace();
        boxes[2]->national_dex_number = 16;
        boxes[2]->shiny = true;
        boxes[3].emplace();     //  Its name could not be read.
        const std::map<std::string, Count> counts = counts_of(boxes);
        if (counts.size() != 1 || counts.at("pidgey").all != 2 || counts.at("pidgey").shiny != 1){
            return "The boxes are counted wrong.";
        }
        return true;
    }
};

}

void add_tests_CollectionImport(UnitTestDatabase& database){
    database.add<Test_CollectionImport>();
}


}
}
}

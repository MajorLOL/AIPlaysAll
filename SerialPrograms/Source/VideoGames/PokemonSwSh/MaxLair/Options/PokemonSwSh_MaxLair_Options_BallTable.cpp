/*  Max Lair Options (Ball per Pokemon)
 *
 *  AIPlaysAll: a ball for some Pokemon that are not the boss.
 *
 */

#include <map>
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Pokemon/Resources/Pokemon_PokemonNames.h"
#include "VideoGames/PokemonSwSh/Resources/PokemonSwSh_PokemonSprites.h"
#include "VideoGames/PokemonSwSh/Resources/PokemonSwSh_MaxLairDatabase.h"
#include "PokemonSwSh_MaxLair_Options_BallTable.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{
namespace MaxLairInternal{
using namespace Pokemon;


std::string find_ball_for_opponent(
    const std::vector<std::pair<std::string, std::string>>& table,
    const std::set<std::string>& opponent
){
    std::string ret;
    bool first = true;
    for (const std::string& slug : opponent){
        auto iter = maxlair_slugs().find(slug);
        const std::string& name = iter == maxlair_slugs().end() ? slug : iter->second.name_slug;
        std::string ball;
        for (const auto& row : table){
            if (row.first == name){
                ball = row.second;
                break;
            }
        }
        if (first){
            ret = std::move(ball);
            first = false;
        }else if (ret != ball){
            return std::string();
        }
    }
    return ret;
}


//  Everything that can be caught before the boss, by the name in the game. So
//  forms with the same name are one entry.
StringSelectDatabase make_maxlair_pokemon_database(){
    std::map<std::string, StringSelectEntry> entries;
    for (const std::string& slug : all_rental_slugs()){
        const MaxLairSlugs& slugs = get_maxlair_slugs(slug);
        const std::string& name = get_pokemon_name(slugs.name_slug).display_name();
        const SpriteDatabase::Sprite* sprite = ALL_POKEMON_SPRITES().get_nothrow(slugs.name_slug);
        if (sprite == nullptr && !slugs.sprite_slugs.empty()){
            sprite = ALL_POKEMON_SPRITES().get_nothrow(*slugs.sprite_slugs.begin());
        }
        entries.emplace(
            name,
            sprite == nullptr
                ? StringSelectEntry(slugs.name_slug, name)
                : StringSelectEntry(slugs.name_slug, name, sprite->icon)
        );
    }
    StringSelectDatabase ret;
    for (auto& item : entries){
        ret.add_entry(std::move(item.second));
    }
    return ret;
}
const std::shared_ptr<const StringSelectDatabase>& MAXLAIR_POKEMON_SELECT_DATABASE(){
    static const std::shared_ptr<const StringSelectDatabase> database =
        std::make_shared<StringSelectDatabase>(make_maxlair_pokemon_database());
    return database;
}


PokemonBallRow::PokemonBallRow(EditableTableOption& parent_table)
    : EditableTableRow(parent_table)
    , pokemon(MAXLAIR_POKEMON_SELECT_DATABASE(), LockMode::LOCK_WHILE_RUNNING, 0)
    , ball(LockMode::LOCK_WHILE_RUNNING, "poke-ball")
{
    add_option(pokemon, "Pokemon");
    add_option(ball, "Ball");
}
std::unique_ptr<EditableTableRow> PokemonBallRow::clone() const{
    std::unique_ptr<PokemonBallRow> ret(new PokemonBallRow(parent()));
    ret->pokemon.set_by_index(pokemon.index());
    ret->ball.set_by_index(ball.index());
    return ret;
}


PokemonBallTable::PokemonBallTable()
    : EditableTableOption_t<PokemonBallRow>(
        "<b>Ball per " + STRING_POKEMON + ":</b><br>"
        "The ball for some " + STRING_POKEMON + " that are not the boss. This is for all your Switches. "
        "A " + STRING_POKEMON + " that is not in this table gets the Normal Ball of that Switch. "
        "It gets that one too if you have run out of the ball in this table.",
        LockMode::LOCK_WHILE_RUNNING
    )
{}
std::string PokemonBallTable::find_ball(const std::set<std::string>& opponent) const{
    std::vector<std::pair<std::string, std::string>> table;
    for (const std::unique_ptr<PokemonBallRow>& row : copy_snapshot()){
        table.emplace_back(row->pokemon.slug(), row->ball.slug());
    }
    return find_ball_for_opponent(table, opponent);
}
std::vector<std::string> PokemonBallTable::make_header() const{
    return std::vector<std::string>{STRING_POKEMON, STRING_POKEBALL};
}




class Test_MaxLairBallTable : public UnitTest{
public:
    Test_MaxLairBallTable(std::string name, std::set<std::string> opponent, std::string expected)
        : UnitTest("PokemonSwSh::MaxLairBallTable - " + name)
        , m_opponent(std::move(opponent))
        , m_expected(std::move(expected))
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  Through the option itself, the way the settings are saved and loaded.
        PokemonBallTable table;
        if (!table.find_ball(m_opponent).empty()){
            return "The table is not empty by default";
        }
        for (const auto& item : std::vector<std::pair<std::string, std::string>>{
            {"ditto", "love-ball"},
            {"lycanroc", "moon-ball"},
            {"lycanroc", "dusk-ball"},
            {"pelipper", "heal-ball"},
            {"politoed", "heal-ball"},
        }){
            std::unique_ptr<PokemonBallRow> row(new PokemonBallRow(table));
            std::string error = row->pokemon.set_by_slug(item.first) + row->ball.set_by_slug(item.second);
            if (!error.empty()){
                return error;
            }
            table.append_row(std::move(row));
        }
        PokemonBallTable copy;
        copy.load_json(table.to_json());
        std::string ball = copy.find_ball(m_opponent);
        if (ball != m_expected){
            return "Expected '" + m_expected + "', got '" + ball + "'";
        }
        return true;
    }

private:
    std::set<std::string> m_opponent;
    std::string m_expected;
};

void add_tests_MaxLairBallTable(UnitTestDatabase& database){
    using Slugs = std::set<std::string>;
    database.add<Test_MaxLairBallTable>("in the table", Slugs{"ditto"}, "love-ball");
    database.add<Test_MaxLairBallTable>("not in the table", Slugs{"absol"}, "");
    database.add<Test_MaxLairBallTable>("not read", Slugs{}, "");
    database.add<Test_MaxLairBallTable>("first row wins", Slugs{"lycanroc-midnight"}, "moon-ball");
    database.add<Test_MaxLairBallTable>("two forms", Slugs{"lycanroc-midday", "lycanroc-midnight"}, "moon-ball");
    database.add<Test_MaxLairBallTable>("not sure and the same ball", Slugs{"pelipper", "politoed"}, "heal-ball");
    database.add<Test_MaxLairBallTable>("not sure and it matters", Slugs{"pelipper", "ditto"}, "");
    database.add<Test_MaxLairBallTable>("not sure and one has no ball", Slugs{"absol", "ditto"}, "");
}



}
}
}
}

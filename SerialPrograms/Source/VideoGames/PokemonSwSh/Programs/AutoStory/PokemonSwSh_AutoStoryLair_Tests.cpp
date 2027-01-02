/*  PokemonSwSh AutoStory: tests: three strong Pokemon from the Max Lair
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <format>
#include <functional>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/Logging/Logger.h"
#include "Pokemon/AutoStory/Engine/Pokemon_StoryEngine.h"
#include "VideoGames/PokemonSwSh/Resources/PokemonSwSh_MaxLairDatabase.h"
#include "PokemonSwSh_AutoStoryLair.h"
#include "PokemonSwSh_AutoStoryLairConsole.h"
#include "PokemonSwSh_AutoStoryMenus.h"
#include "PokemonSwSh_AutoStoryParty.h"
#include "PokemonSwSh_AutoStoryPlan.h"
#include "PokemonSwSh_AutoStory_MadeUpGame.h"
#include "PokemonSwSh_AutoStory_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;
using namespace StoryTests;


namespace{


using Members = std::vector<StoryPartyMember>;

std::string list_of(const Members& party){
    std::string ret;
    for (const StoryPartyMember& member : party){
        ret += std::format(
            "{}{} {}", ret.empty() ? "" : ", ",
            member.species.empty() ? "?" : member.species, member.level ? std::to_string(*member.level) : "?"
        );
    }
    return ret;
}

//  What the player has when the Max Lair is explained.
Members two_of_the_story(){
    return {{.level = 21, .species = "drizzile"}, {.level = 14, .species = "slowpoke"}};
}


//
//  A made-up game with a party screen
//

//  The party behind the second tile of the X menu. Y takes a Pokemon, and A or
//  another Y puts it down.
class LairGame : public MadeUpGame{
public:
    using MadeUpGame::MadeUpGame;

    Members party = two_of_the_story();
    //  What cannot be read.
    bool reads_party = true;
    bool reads_names = true;
    bool reads_cursor = true;
    //  What is read wrong: in which opening of the party, from 1, and after how
    //  many swaps.
    std::function<void(StoryParty& seen, size_t opening, size_t swaps)> misread;
    //  A only opens the menu of a Pokemon, also when another one was taken.
    bool only_y_puts_down = false;
    bool nothing_puts_down = false;
    //  The party does not open.
    bool no_party = false;
    size_t swaps = 0;

    virtual void press(Button button, Milliseconds hold, Milliseconds release) override{
        if (!m_party_shows){
            if (showing == Showing::X_MENU && button == BUTTON_A && tile == X_MENU_POKEMON && !no_party){
                m_party_shows = true;
                m_openings++;
                m_cursor = 0;
                m_taken.reset();
                m_menu = false;
            }
            MadeUpGame::press(button, hold, release);
            return;
        }
        if (m_menu){
            m_menu = button != BUTTON_B;
        }else if (m_taken && (button == BUTTON_Y || (button == BUTTON_A && !only_y_puts_down))){
            if (!nothing_puts_down){
                swaps++;
                std::swap(party[*m_taken], party[m_cursor]);
            }
            m_taken.reset();
        }else if (button == BUTTON_Y){
            m_taken = m_cursor;
        }else if (button == BUTTON_A){
            m_menu = true;
        }else if (button == BUTTON_B && m_taken){
            m_taken.reset();
        }else if (button == BUTTON_B){
            m_party_shows = false;
            MadeUpGame::press(button, hold, release);
            return;
        }
        wait(hold + release);
    }
    virtual void dpad(DpadPosition direction, Milliseconds hold, Milliseconds release) override{
        if (m_party_shows && !m_menu){
            m_cursor = (m_cursor + party.size() + (direction == DPAD_DOWN) - (direction == DPAD_UP)) % party.size();
        }
        MadeUpGame::dpad(direction, hold, release);
    }
    virtual StoryParty read_party(bool with_text) override{
        StoryParty ret;
        if (!m_party_shows || !reads_party){
            return ret;
        }
        ret.shows = true;
        ret.members = party;
        for (StoryPartyMember& member : ret.members){
            if (!with_text){
                member = StoryPartyMember();
            }else if (!reads_names){
                member.species.clear();
            }
        }
        //  The one that was taken has another color.
        if (reads_cursor && m_cursor != m_taken){
            ret.cursor = m_cursor;
        }
        if (with_text && misread){
            misread(ret, m_openings, swaps);
        }
        return ret;
    }

    void close_all(){
        m_party_shows = false;
    }

private:
    bool m_party_shows = false;
    size_t m_openings = 0;
    bool m_menu = false;
    size_t m_cursor = 0;
    std::optional<size_t> m_taken;
};


//
//  Which one to take
//

UnitTestResult check_worth(CancellableScope&){
    //  Each name of the wish list has to be one of the data of the Max Lair, or
    //  nobody would ever be it.
    size_t known = 0;
    for (const std::string& species : MaxLairInternal::all_rental_slugs()){
        known += story_lair_value(species) > 10;
    }
    if (known != 92){
        return std::format("{} species of the Max Lair are on the wish list", known);
    }
    for (const char* better : {"krookodile", "nidoking", "tentacruel"}){
        for (const std::string& species : MaxLairInternal::all_rental_slugs()){
            const int value = story_lair_value(species);
            if (value > story_lair_value(better) && value < 95){
                return species + " is worth more than " + better;
            }
        }
    }

    struct Case{ StoryLairSpecies species; std::vector<std::string> owned; int score; };
    for (const Case& test : {
        Case{{"krookodile"}, {}, 100},
        //  Both are weak to Water and Ice.
        Case{{"nidoking"}, {"krookodile"}, 95 - 12},
        Case{{"tentacruel"}, {"krookodile"}, 95},
        //  Ground and Psychic with Nidoking.
        Case{{"tentacruel"}, {"krookodile", "nidoking"}, 95 - 12},
        Case{{"krookodile"}, {"krookodile"}, 60},
        Case{{"pyukumuku"}, {}, 10},
        //  It can be either.
        Case{{"krookodile", "pyukumuku"}, {}, 10},
        Case{{}, {}, 10},
        //  The one of the party has the name of all its forms.
        Case{{"basculin-red-striped"}, {"basculin"}, 60 - 12},
        //  A name that the player gave it.
        Case{{"krookodile"}, {""}, 100},
        //  Never below nothing.
        Case{{"machoke"}, {"machoke", "machoke"}, 0},
        Case{{"suicune"}, {}, -1},
        Case{{"suicune", "krookodile"}, {}, -1},
    }){
        const int score = story_lair_score(test.species, test.owned);
        if (score != test.score){
            return std::format("{}: {} instead of {}", test.species.empty() ? "?" : *test.species.begin(), score, test.score);
        }
    }

    int before = 100;
    for (size_t adventure = 0; adventure < 8; adventure++){
        const int least = least_story_lair_score(adventure, 8);
        if (least > before){
            return "a later adventure is pickier";
        }
        before = least;
    }
    if (before != 0 || least_story_lair_score(0, 1) != 0 || least_story_lair_score(0, 8) <= 10){
        return "how picky it is, is wrong";
    }
    return true;
}

UnitTestResult check_choice(CancellableScope&){
    struct Case{
        const char* name;
        std::vector<StoryLairSpecies> caught;
        size_t total;
        std::vector<std::string> owned;
        int least;
        std::optional<size_t> row;
    };
    for (const Case& test : {
        Case{"the best", {{"machoke"}, {"tentacruel"}, {"jolteon"}}, 3, {}, 60, 1},
        Case{"the first of two alike", {{"swampert"}, {"blaziken"}}, 2, {}, 0, 0},
        Case{"none is good enough", {{"machoke"}, {"starmie"}}, 2, {}, 70, std::nullopt},
        Case{"all is good enough at the end", {{"machoke"}}, 1, {"machoke"}, 0, 0},
        Case{"another one than before", {{"krookodile"}, {"jolteon"}}, 2, {"krookodile"}, 0, 1},
        Case{"never the boss", {{"machoke"}, {"klang"}, {"gloom"}, {"suicune"}}, 4, {}, 0, 0},
        Case{"not the fourth, whoever it is", {{"machoke"}, {"klang"}, {"gloom"}, {"krookodile"}}, 4, {}, 60, std::nullopt},
        Case{"a boss in another row", {{"suicune"}, {"klang"}}, 2, {}, 0, 1},
        Case{"not known which is which", {{"machoke"}, {"machoke"}, {"starmie"}}, 2, {}, 60, 1},
        Case{"nothing known, with the boss", {}, 4, {}, 60, 2},
        Case{"nothing caught", {}, 0, {}, 0, std::nullopt},
    }){
        const StoryLairPick pick{.owned = test.owned, .least = test.least};
        const std::optional<size_t> row = choose_story_lair_catch(pick, test.caught, test.total);
        if (row != test.row){
            return std::format("{}: {}", test.name, row ? std::to_string(*row) : "none");
        }
    }

    const StoryLairPick pick{.least = 45};
    if (!worth_a_story_ball(pick, {}, {"starmie"}, false) ||
        !worth_a_story_ball(pick, {{"starmie"}}, {"krookodile"}, false)
    ){
        return "a good one gets no ball";
    }
    if (worth_a_story_ball(pick, {}, {"machoke"}, false) || worth_a_story_ball(pick, {{"starmie"}}, {"magneton"}, false)){
        return "a ball for one that would not be taken";
    }
    if (worth_a_story_ball(pick, {}, {"suicune"}, false) || worth_a_story_ball(StoryLairPick{}, {}, {}, true)){
        return "a ball for the boss";
    }
    return true;
}


//
//  Adventures
//

UnitTestResult check_adventures(CancellableScope& scope){
    //  What each adventure brings: its Pokemon, or "" for none.
    struct Case{
        const char* name;
        StoryLairCatch lair;
        std::vector<std::string> brings;
        std::function<void(LairGame& game)> with;
        std::string result;
        size_t adventures;
    };
    const StoryLairCatch first{.want = 1, .max_adventures = 4, .before = 0};
    const StoryLairCatch second{.want = 1, .max_adventures = 4, .before = 1};
    const StoryLairCatch third{.want = 1, .max_adventures = 4, .before = 2};
    auto strong_one = [](LairGame& game){ game.party.push_back({.level = 65, .species = "krookodile"}); };
    auto all_three = [](LairGame& game){
        for (const char* species : {"krookodile", "nidoking", "klang"}){
            game.party.push_back({.level = 65, .species = species});
        }
    };
    const std::vector<Case> cases{
        {"the first one", first, {"krookodile"}, {}, "done", 1},
        {"after two without", first, {"", "", "starmie"}, {}, "done", 3},
        {"never one", first, {"", "", "", ""}, {}, "lair_no_catch", 4},
        {"the second one", second, {"nidoking"}, strong_one, "done", 1},
        //  The game saved by itself, and then the checkpoint started again.
        {"it is there already", first, {}, strong_one, "done", 0},
        {"one is missing from before", second, {"nidoking", "jolteon"}, {}, "done", 2},
        {"three at once", {.want = 3, .max_adventures = 12}, {"nidoking", "", "jolteon", "klang"}, {}, "done", 4},
        {"a party that cannot be read", second, {"", "nidoking"}, [&](LairGame& game){
            strong_one(game);
            game.reads_party = false;
        }, "done", 2},
        {"levels that cannot be read", first, {"nidoking"}, [](LairGame& game){
            for (StoryPartyMember& member : game.party){
                member.level.reset();
            }
        }, "done", 1},
        {"a party that does not open", first, {"nidoking"}, [](LairGame& game){ game.no_party = true; }, "done", 1},
        {"a full party", first, {}, [](LairGame& game){ game.party.resize(6, {.level = 12, .species = "wooloo"}); }, "party_full", 0},
        {"it failed", first, {"", "!"}, {}, "lair_stuck", 2},
        //  Something said that it was taken, but it is not there.
        {"not in the party", first, {"?", "nidoking"}, {}, "done", 2},
        {"never in the party", first, {"?", "", "?", "nidoking"}, {}, "lair_not_in_party", 3},
        {"one that came along unseen", first, {"", "+nidoking"}, {}, "done", 2},
        //  All three are there, and one too many could not be undone.
        {"a level that is not read at first", third, {}, [&](LairGame& game){
            all_three(game);
            game.misread = [](StoryParty& seen, size_t opening, size_t){
                if (opening == 1){
                    seen.members[4].level.reset();
                }
            };
        }, "done", 0},
        {"a row that is not seen at first", third, {}, [&](LairGame& game){
            all_three(game);
            game.misread = [](StoryParty& seen, size_t opening, size_t){
                if (opening == 1){
                    seen.members.pop_back();
                }
            };
        }, "done", 0},
        {"a level that is never read", third, {}, [&](LairGame& game){
            all_three(game);
            game.misread = [](StoryParty& seen, size_t, size_t){ seen.members[4].level.reset(); };
        }, "party_level_not_read", 0},
        {"a level that is always read wrong", third, {}, [&](LairGame& game){
            all_three(game);
            game.misread = [](StoryParty& seen, size_t, size_t){ seen.members[4].level = 5; };
        }, "party_full", 0},
        //  It says nothing about the strong ones.
        {"the level of the first is never read", second, {"nidoking"}, [&](LairGame& game){
            strong_one(game);
            game.misread = [](StoryParty& seen, size_t, size_t){ seen.members[0].level.reset(); };
        }, "done", 1},
        {"the level of a strong one is never read", second, {"nidoking"}, [&](LairGame& game){
            strong_one(game);
            game.misread = [](StoryParty& seen, size_t, size_t){ seen.members[2].level.reset(); };
        }, "done", 1},
    };
    for (const Case& test : cases){
        LairGame game(scope);
        if (test.with){
            test.with(game);
        }
        size_t adventures = 0;
        std::string wrong;
        int least = 101;
        const StoryResult result = catch_in_max_lair(game, test.lair, [&](
            SwShStoryBackend&, const StoryLairPick& pick, bool& took
        ) -> StoryResult{
            if (adventures >= test.brings.size()){
                wrong = "too many adventures";
                return Pokemon::StoryFailure{.code = "too_many", .detail = "too many"};
            }
            if (game.showing != Showing::WORLD){
                wrong = "it did not start where the player can walk";
            }
            if (adventures > 0 && test.brings[adventures - 1].empty() && pick.least > least){
                wrong = "pickier after an adventure without one";
            }
            least = pick.least;
            if (pick.first != (adventures == 0)){
                wrong = "which adventure is the first of this try";
            }
            const std::string& brings = test.brings[adventures++];
            if (brings == "!"){
                return Pokemon::StoryFailure{.code = "lair_stuck", .detail = "stuck"};
            }
            const bool unseen = brings.starts_with('+');
            took = !brings.empty() && !unseen;
            if (!brings.empty() && brings != "?"){
                const bool levels = game.party[0].level.has_value();
                game.party.push_back({
                    .level = levels ? std::optional<size_t>(65) : std::nullopt, .species = brings.substr(unseen ? 1 : 0)
                });
            }
            //  The scientist says something about it.
            game.start_text(2);
            return mash_story(game, StoryMash{.with_b = true});
        });
        if (code_of(result) != test.result || adventures != test.adventures || !wrong.empty() || game.showing != Showing::WORLD){
            return std::format("{}: {}, {} adventures {}", test.name, text_of(result), adventures, wrong);
        }
    }
    return true;
}


//
//  The order of the party
//

UnitTestResult check_order(CancellableScope& scope){
    const StoryPartyMember sobble{.level = 21, .species = "drizzile"};
    const StoryPartyMember slowpoke{.level = 14, .species = "slowpoke"};
    const StoryPartyMember krookodile{.level = 65, .species = "krookodile"};
    const StoryPartyMember magneton{.level = 65, .species = "magneton"};
    const StoryPartyMember klang{.level = 65, .species = "klang"};
    const std::string wanted = list_of({krookodile, slowpoke, magneton, sobble, klang});
    struct Case{ const char* name; Members party; std::function<void(LairGame& game)> with; std::string result; size_t swaps; };
    for (const Case& test : {
        Case{"the best one came first", {sobble, slowpoke, krookodile, magneton, klang}, {}, wanted, 2},
        Case{"the best one came second", {sobble, slowpoke, magneton, krookodile, klang}, {}, wanted, 1},
        Case{"the best one came last", {sobble, slowpoke, klang, magneton, krookodile}, {}, wanted, 3},
        Case{"done before", {krookodile, slowpoke, magneton, sobble, klang}, {}, wanted, 0},
        Case{"Y puts down", {sobble, slowpoke, magneton, krookodile, klang}, [](LairGame& game){ game.only_y_puts_down = true; }, wanted, 1},
        Case{"the cursor does not show", {sobble, slowpoke, klang, magneton, krookodile}, [](LairGame& game){ game.reads_cursor = false; }, wanted, 3},
        //  The first and the fourth, as a player is told to.
        Case{"no names", {sobble, slowpoke, krookodile, magneton, klang}, [](LairGame& game){ game.reads_names = false; },
            list_of({krookodile, slowpoke, magneton, sobble, klang}), 2},
        Case{"no names, done before", {klang, slowpoke, magneton, sobble, krookodile}, [](LairGame& game){ game.reads_names = false; },
            list_of({klang, slowpoke, magneton, sobble, krookodile}), 0},
        Case{"one is missing", {sobble, slowpoke, krookodile, magneton}, {}, "party_not_as_expected", 0},
        Case{"one too many", {sobble, slowpoke, krookodile, magneton, klang, sobble}, {}, "party_not_as_expected", 0},
        Case{"a weak one", {sobble, slowpoke, krookodile, magneton, sobble}, {}, "party_not_as_expected", 0},
        Case{"a row that is not seen at first", {sobble, slowpoke, krookodile, magneton, klang}, [](LairGame& game){
            game.misread = [](StoryParty& seen, size_t opening, size_t){
                if (opening == 1){
                    seen.members.pop_back();
                }
            };
        }, wanted, 2},
        Case{"a level that is read wrong at first", {sobble, slowpoke, krookodile, magneton, klang}, [](LairGame& game){
            game.misread = [](StoryParty& seen, size_t opening, size_t){
                if (opening == 1){
                    seen.members[3].level = 5;
                }
            };
        }, wanted, 2},
        //  The party does not look as it was thought to, but the two did swap. They
        //  may not be swapped back.
        Case{"another level before the swap", {sobble, slowpoke, magneton, krookodile, klang}, [](LairGame& game){
            game.misread = [](StoryParty& seen, size_t, size_t swaps){
                if (swaps == 0){
                    seen.members[0].level = 27;
                }
            };
        }, wanted, 1},
        Case{"nothing puts down", {sobble, slowpoke, krookodile, magneton, klang}, [](LairGame& game){
            game.nothing_puts_down = true;
        }, "party_not_swapped", 0},
        //  Two of the same level, and the name of one cannot be read.
        Case{"nothing puts down, and no name of one", {magneton, slowpoke, krookodile, sobble, klang}, [](LairGame& game){
            game.nothing_puts_down = true;
            game.misread = [](StoryParty& seen, size_t, size_t){
                for (StoryPartyMember& member : seen.members){
                    member.species = member.species == "magneton" ? "" : member.species;
                }
            };
        }, "party_not_swapped", 0},
        Case{"no name of one", {magneton, slowpoke, krookodile, sobble, klang}, [](LairGame& game){
            game.misread = [](StoryParty& seen, size_t, size_t){
                for (StoryPartyMember& member : seen.members){
                    member.species = member.species == "magneton" ? "" : member.species;
                }
            };
        }, list_of({krookodile, slowpoke, magneton, sobble, klang}), 1},
    }){
        LairGame game(scope);
        game.party = test.party;
        if (test.with){
            test.with(game);
        }
        const StoryResult result = order_story_lair_party(game);
        const std::string got = result ? code_of(result) : list_of(game.party);
        //  Another one loads the save.
        const bool stays = test.result == "party_not_swapped";
        if (got != test.result || game.swaps != test.swaps || (game.showing != Showing::WORLD && !stays)){
            return std::format("{}: {} after {} swaps", test.name, got, game.swaps);
        }
    }

    //  A level that was not read follows from the others.
    StoryParty party{.shows = true, .members = {sobble, slowpoke, krookodile, magneton, klang}};
    party.members[1].level.reset();
    party.members[3].level.reset();
    const std::optional<std::vector<size_t>> order = story_lair_party_order(party);
    if (order != std::vector<size_t>{2, 1, 3, 0, 4}){
        return "the order with two levels that were not read";
    }
    if (swaps_for_order({0, 1, 2}) != std::vector<std::pair<size_t, size_t>>{} ||
        swaps_for_order({2, 0, 1}) != std::vector<std::pair<size_t, size_t>>{{0, 2}, {1, 2}}
    ){
        return "the swaps are wrong";
    }
    return true;
}


//
//  The way out
//

//  The cave: the player in front of the scientist, and the way out in the south.
//  Behind it is Slippery Slope, whose name the game does not know here, so another
//  one stands for it.
class LairCave : public LairGame{
public:
    bool english = true;
    //  What the save screen calls both places. Empty: it cannot be read.
    std::string place_inside;
    std::string place_outside;
    virtual bool is_english() const override{
        return english;
    }
    virtual std::string read_save_place() override{
        return showing == Showing::SAVE_PROMPT ? (y > -4300 ? place_inside : place_outside) : std::string();
    }

    LairCave(CancellableScope& scope, double exit_x)
        : LairGame(scope)
    {
        walls = {
            //  The scientist and the walls to the north, the west and the east.
            {-9000, 200, 9000, 9000}, {-9000, -4000, -3000, 9000}, {3000, -4000, 9000, 9000},
            //  The south, with a gap.
            {-9000, -9000, exit_x - 250, -4000}, {exit_x + 250, -9000, 9000, -4000},
        };
        areas = {{-9000, -99999, 9000, -4300, "Bridge Field"}};
        triggers = {{-9000, -99999, 9000, -4300, Showing::FADE}};
    }
    bool is_outside() const{
        //  Right behind the door.
        return y <= -4300 && y > -4700;
    }
};

UnitTestResult check_way_out(CancellableScope& scope){
    struct Case{ const char* name; double exit_x; std::function<void(LairCave& cave)> with; };
    for (const Case& test : {
        Case{"straight on", 0, {}},
        Case{"to the east", 1200, {}},
        Case{"to the west", -1500, {}},
        Case{"Peony talks on the way", 0, [](LairCave& cave){
            cave.triggers.insert(cave.triggers.begin(), {-9000, -2000, 9000, -1900, Showing::TEXT, 12});
        }},
        Case{"Peony lies in the way", 0, [](LairCave& cave){
            cave.walls.push_back({-1500, -3200, 1500, -3000});
            cave.talk = [&cave]{
                if (cave.y < -2500 && cave.walls.size() > 5){
                    cave.walls.pop_back();
                    cave.start_text(8);
                }
            };
        }},
        Case{"no name of the place", 0, [](LairCave& cave){ cave.areas.clear(); }},
        Case{"the names of both places", 0, [](LairCave& cave){
            cave.triggers.insert(cave.triggers.begin(), {-9000, -2000, 9000, -1900, Showing::TEXT, 12});
            cave.place_inside = "Max Lair";
            cave.place_outside = "Slippery Slope";
            cave.areas.clear();
        }},
        Case{"a name that is hard to read", 0, [](LairCave& cave){ cave.place_outside = "SIipqery 5Iope ."; }},
        //  Both places are in the Crown Tundra.
        Case{"the name of the whole area", 0, [](LairCave& cave){
            cave.triggers.insert(cave.triggers.begin(), {-9000, -2000, 9000, -1900, Showing::TEXT, 12});
            cave.place_inside = cave.place_outside = "Crown Tundra";
        }},
        Case{"another language", 0, [](LairCave& cave){
            cave.triggers.insert(cave.triggers.begin(), {-9000, -2000, 9000, -1900, Showing::TEXT, 12});
            cave.english = false;
            cave.place_inside = "Dyna-Tunnel";
            cave.place_outside = "Gleitende Gleise";
        }},
    }){
        for (const bool console : {false, true}){
            LairCave cave(scope, test.exit_x);
            if (console){
                cave.like_a_console();
            }
            if (test.with){
                test.with(cave);
            }
            const StoryResult result = leave_max_lair(cave);
            if (result || !cave.is_outside() || cave.showing != Showing::WORLD){
                return std::format(
                    "{}{}: {}, at ({:.0f}, {:.0f})", test.name, console ? " on a console" : "",
                    text_of(result), cave.x, cave.y
                );
            }
        }
    }
    LairCave closed(scope, 99999);
    const StoryResult result = leave_max_lair(closed);
    return code_of(result) == "lair_not_left" ? UnitTestResult(true) : UnitTestResult("no way out: " + text_of(result));
}


//
//  The checkpoints
//

UnitTestResult check_checkpoints(CancellableScope& scope){
    //  What the game holds when it saves.
    struct Save{ Members party; double x; double y; };

    LairCave game(scope, 300);
    Save save{game.party, 0, 0};
    //  Each adventure: what comes along, "" for none, and "!" for one that fails
    //  after the game saved by itself with a Pokemon in the party.
    const std::vector<std::string> adventures{"", "magneton", "!krookodile", "klang"};
    size_t adventure = 0;
    std::string told;
    const SwShStoryHooks hooks{
        .backend = &game,
        .max_lair = [&](SwShStoryBackend& backend, const StoryLairCatch& lair){
            told += std::format("{}+{} ", lair.before, lair.want);
            return catch_in_max_lair(backend, lair, [&](SwShStoryBackend&, const StoryLairPick&, bool& took) -> StoryResult{
                std::string brings = adventure < adventures.size() ? adventures[adventure] : std::string();
                adventure++;
                const bool fails = brings.starts_with("!");
                if (fails){
                    brings.erase(0, 1);
                }
                if (!brings.empty()){
                    took = true;
                    game.party.push_back({.level = 65, .species = brings});
                }
                if (fails){
                    save = Save{game.party, game.x, game.y};
                    game.showing = Showing::UNKNOWN;
                    return Pokemon::StoryFailure{.code = "lair_stuck", .detail = "stuck"};
                }
                return std::nullopt;
            });
        },
    };
    std::vector<Pokemon::StoryCheckpoint> checkpoints = load_swsh_story(hooks);
    const auto id_of = [](const Pokemon::StoryCheckpoint& checkpoint){ return checkpoint.id; };
    const auto from = std::ranges::find(checkpoints, "01.26", id_of);
    const auto to = std::ranges::find(checkpoints, "02.01", id_of);
    if (from == checkpoints.begin() || from == checkpoints.end() || (from - 1)->id != "01.25" || to - from != 4){
        return "the checkpoints of the Max Lair are not between 01.25 and 02.01";
    }

    std::string saved;
    std::string next = from->id;
    Pokemon::StoryGame story;
    story.attempts_per_checkpoint = 2;
    story.save = [&](Pokemon::StoryBackend&, const Pokemon::StoryCheckpoint& passed) -> StoryResult{
        save = Save{game.party, game.x, game.y};
        saved += passed.id + " ";
        next = (std::ranges::find(checkpoints, passed.id, id_of) + 1)->id;
        return std::nullopt;
    };
    story.reload = [&](Pokemon::StoryBackend&, const Pokemon::StoryCheckpoint&) -> std::optional<std::string>{
        game.party = save.party;
        game.x = save.x;
        game.y = save.y;
        game.close_all();
        game.showing = Showing::WORLD;
        return next;
    };
    Pokemon::RunState state;
    const std::optional<Pokemon::CheckpointFailure> failure = Pokemon::run_checkpoints(
        game, std::span<Pokemon::StoryCheckpoint>(from, to), story, state
    );
    if (failure){
        return std::format("{}: {}", failure->checkpoint_id, failure->failure);
    }
    //  The one of the adventure that failed was in the save, so it counts.
    if (saved != "01.26 01.27 01.28 01.29 " || adventure != 4 || told != "0+1 1+1 1+1 2+1 "){
        return std::format("saved {}, {} adventures, steps {}", saved, adventure, told);
    }
    const std::string party = list_of(game.party);
    if (party != "krookodile 65, slowpoke 14, magneton 65, drizzile 21, klang 65" || !game.is_outside()){
        return std::format("{}, at ({:.0f}, {:.0f})", party, game.x, game.y);
    }
    return true;
}

UnitTestResult check_who_catches(CancellableScope&){
    const SwShStoryHooks hooks;
    std::string ids;
    for (const StoryStrongThree three : {StoryStrongThree::PROGRAM, StoryStrongThree::PLAYER}){
        const std::vector<Pokemon::StoryCheckpoint> all = load_swsh_story(hooks);
        std::vector<Pokemon::StoryCheckpoint> played = load_swsh_story(hooks);
        const std::vector<size_t> places = keep_story_played(played, three);
        if (places.size() != played.size()){
            return "the places do not fit the checkpoints";
        }
        for (size_t c = 0; c < places.size(); c++){
            if (all[places[c]].id != played[c].id){
                return played[c].id + " is at another place";
            }
        }
        for (const Pokemon::StoryCheckpoint& checkpoint : played){
            if ("01.25" <= checkpoint.id && checkpoint.id <= "02.01"){
                ids += checkpoint.id + (own_part_after(checkpoint.id, three).empty() ? " " : "! ");
            }
        }
    }
    return ids == "01.25 01.26 01.27 01.28 01.29 02.01 01.25! 02.01 " ? UnitTestResult(true) : UnitTestResult(ids);
}


//
//  Into a save in front of somebody
//

//  The player is there a moment before the Y-Comm icon shows, and an A then talks
//  to the scientist, whose question a few more would answer.
class SaveBeforeScientist : public MadeUpGame{
public:
    using MadeUpGame::MadeUpGame;
    size_t answered = 0;

    virtual void press(Button button, Milliseconds hold, Milliseconds release) override{
        const bool text = showing == Showing::TEXT;
        MadeUpGame::press(button, hold, release);
        answered += text && button == BUTTON_A;
    }
    virtual StoryScreen read_screen() override{
        StoryScreen ret = MadeUpGame::read_screen();
        if (showing == Showing::WORLD && !m_talked){
            ret.y_comm = false;
        }
        return ret;
    }
    void talks(){
        m_talked = true;
        start_text(3);
    }

private:
    bool m_talked = false;
};

UnitTestResult check_save_before_scientist(CancellableScope& scope){
    SaveBeforeScientist game(scope);
    game.showing = Showing::TITLE;
    game.talk = [&]{ game.talks(); };
    const StoryResult result = enter_story_save(game);
    return !result && game.showing == Showing::WORLD && game.answered == 0
        ? UnitTestResult(true)
        : UnitTestResult(std::format("{}, {} answers", text_of(result), game.answered));
}


//
//  Screens
//

UnitTestResult check_party_screen(CancellableScope&){
    Logger& logger = global_logger_command_line();
    const ImageRGB32 frame = load_test_image("PokemonSwSh/PartyMenuDetector/party-menu-1.png");
    const StoryParty party = read_story_party(logger, frame, Language::English);
    //  One Pokemon and five eggs, which have no level.
    if (!party.shows || party.members.size() != 6 || party.cursor != 0 || party.levels() != 1 ||
        party.members[0] != StoryPartyMember{.level = 99, .species = "volcarona"}
    ){
        return std::format("{} rows: {}", party.members.size(), list_of(party.members));
    }
    const StoryParty rows = read_story_party(logger, frame, std::nullopt);
    if (rows.members.size() != 6 || rows.cursor != 0 || rows.levels() != 0){
        return "the party without its texts is read wrong";
    }
    //  A new image still has the pixels of the one that had its memory before.
    ImageRGB32 empty(1920, 1080);
    empty.fill(0xff000000);
    if (read_story_party(logger, empty, Language::English).shows){
        return "a party in an empty picture";
    }
    return true;
}

//  A drawing of the rows of the last screen: the one with the cursor is black.
UnitTestResult check_catch_cursor(CancellableScope&){
    for (size_t total = 1; total <= 4; total++){
        for (size_t cursor = 0; cursor < total; cursor++){
            ImageRGB32 frame(1920, 1080);
            frame.fill(0xffc02060);
            for (size_t row = 0; row < total; row++){
                const size_t top = 400 + row * 144;
                for (size_t y = top; y < top + 100; y++){
                    for (size_t x = 1000; x < 1800; x++){
                        frame.pixel(x, y) = row == cursor ? 0xff000000 : 0xffffffff;
                    }
                }
            }
            if (read_lair_catch_cursor(frame, total) != cursor){
                return std::format("row {} of {}", cursor + 1, total);
            }
        }
    }
    ImageRGB32 other(1920, 1080);
    other.fill(0xffc02060);
    return !read_lair_catch_cursor(other, 4);
}

UnitTestResult check_lair_args(CancellableScope&){
    const SwShStoryHooks hooks;
    Pokemon::StoryActions actions = swsh_story_actions(hooks);
    auto taken = [&](const char* args){
        try{
            actions.at("max_lair_catch")(parse_json(args).to_object_throw());
            return true;
        }catch (const ParseException&){
            return false;
        }
    };
    return
        taken(R"({"want": 1, "max_adventures": 8})") && taken(R"({"want": 1, "max_adventures": 8, "before": 2})") &&
        !taken(R"({"want": 0, "max_adventures": 8})") && !taken(R"({"want": 1})") &&
        !taken(R"({"want": 1, "max_adventures": 8, "before": 6})") &&
        !taken(R"({"want": 1, "max_adventures": 8, "boss": true})");
}


}   //  namespace


void add_tests_AutoStoryLair(UnitTestDatabase& database){
    database.add<Test>("Max Lair: what a Pokemon is worth", check_worth);
    database.add<Test>("Max Lair: which one to take", check_choice);
    database.add<Test>("Max Lair: adventures", check_adventures);
    database.add<Test>("Max Lair: the order of the party", check_order);
    database.add<Test>("Max Lair: the way out", check_way_out);
    database.add<Test>("Max Lair: the checkpoints", check_checkpoints);
    database.add<Test>("Max Lair: who catches them", check_who_catches);
    database.add<Test>("Max Lair: args of the step", check_lair_args);
    database.add<Test>("Max Lair: the cursor on the last screen", check_catch_cursor);
    database.add<Test>("into the save in front of somebody", check_save_before_scientist);
    database.add<Test>("the party screen", check_party_screen);
}



}
}
}

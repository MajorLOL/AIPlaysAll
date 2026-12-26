/*  Pokemon FRLG Egg Breeder Tests
 *
 *  AIPlaysAll's own.
 *
 *  The Egg Breeder's session, played on a simulated Four Island: its walls and
 *  doors, the Day-Care Man on his two places, the eggs by the steps of the
 *  player, the save and the reset. With inputs that get lost, pictures that do
 *  not tell where the player is, text boxes that are none and menus that do
 *  not open. Whatever goes wrong: a Pokemon that is wanted is never reset away.
 *
 */

#include <stdlib.h>
#include <algorithm>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "Tests/ImageUnitTest.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_PartyMenuDetector.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryPlace.h"
#include "PokemonFRLG_EggSession.h"
#include "PokemonFRLG_EggBreeder_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


namespace{

//  Rows 12 to 22 of the map FourIsland, x = 0 to 33 (pokefirered,
//  data/layouts/FourIsland/map.bin): "." can be walked on.
constexpr int ISLAND_TOP = 12;
const char* const ISLAND[] = {
    "#####...##.####..#......##########",
    "#####...########.#.####.########..",
    "#####...#..........####.########..",
    "#####...#....................###..",
    "#####...#....................###..",
    "#####...#.......#####........###..",
    "#####...#.....#######........###..",
    "#####...#....########........###..",
    "#####...#.......#####........#####",
    "#####...#....................##.##",
    "#####...#.......................##",
};
constexpr int ISLAND_ROWS = 11;


//  A thing that must not happen: the test fails.
class TestFailed : public std::runtime_error{
public:
    using std::runtime_error::runtime_error;
};


struct IslandPokemon{
    bool egg = false;
    int cycles = 0;
    std::string species = "mankey";
    std::string nature = "hardy";
    EggGender gender = EggGender::MALE;
    bool shiny = false;
    //  It hatched during this run.
    bool hatched_here = false;
};

struct IslandSave{
    int x = 18;
    int y = 21;
    std::vector<IslandPokemon> party;
    bool egg_waiting = false;
    EggGender egg_gender = EggGender::MALE;
    int daycare_steps = 0;
    int hatch_steps = 0;
};

struct IslandRules{
    //  Percent, per try. -1: no parents, -2: only one.
    int compatibility = 50;
    int egg_cycles = 20;
    //  One in so many is shiny.
    int shiny_odds = 8192;
    //  One in so many: an input that is lost, a run that stops halfway, a
    //  picture that does not tell, a black screen for nothing, an error of a
    //  menu, a summary that cannot be read. 0: never.
    int lost_input = 0;
    int short_run = 0;
    int unclear_place = 0;
    int false_scene = 0;
    int menu_error = 0;
    int unreadable = 0;
    int nature_not_read = 0;
    //  An egg hatches and nobody notices: the buttons of the run get through
    //  its scene.
    int missed_scene = 0;
    //  The man gives an egg, and it looks as if he had none.
    int egg_not_noticed = 0;
    //  An error right after one hatched (at the picture of it).
    int hatched_error = 0;
    //  The picture never tells near the man.
    bool man_never_clear = false;
};


class Island final : public EggIO{
public:
    Island(Logger& logger, uint32_t seed, const IslandRules& rules, const EggConfig& config)
        : m_logger(logger)
        , m_dice(seed * 2654435761u + 12345u)
        , m_rules(rules)
        , m_config(config)
    {}

    IslandSave now;
    IslandSave saved;
    bool was_saved = false;
    uint64_t saves = 0;
    uint64_t steps = 0;
    uint64_t scenes = 0;
    //  Doors that were walked into.
    uint64_t doors = 0;
    uint64_t recoveries = 0;
    std::vector<std::string> log_lines;

    void add(int count, bool egg, int cycles = 20){
        for (int i = 0; i < count; i++){
            IslandPokemon pokemon;
            pokemon.egg = egg;
            pokemon.cycles = cycles;
            now.party.emplace_back(pokemon);
        }
    }
    int eggs() const{
        return (int)std::count_if(now.party.begin(), now.party.end(), [](const IslandPokemon& x){ return x.egg; });
    }

    virtual void log(const std::string& text, EggLog) override{
        log_lines.emplace_back(text);
    }
    [[noreturn]] virtual void fail(const std::string& text) override{
        throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, text);
    }
    [[noreturn]] virtual void fail_setup(const std::string& text) override{
        throw UserSetupError(m_logger, text);
    }

    virtual bool run(EggMove direction, int tiles) override{
        need_overworld("a run");
        return move(direction, tiles) || false_scene();
    }
    virtual bool step(EggMove direction) override{
        need_overworld("a step");
        return move(direction, 1) || false_scene();
    }
    virtual int laps(EggMove first, int tiles, int legs, bool& scene) override{
        need_overworld("the laps");
        const EggMove back = first == EggMove::RIGHT ? EggMove::LEFT : EggMove::RIGHT;
        for (int i = 0; i < legs; i++){
            if (move(i % 2 == 0 ? first : back, tiles) || false_scene()){
                scene = true;
                return i;
            }
        }
        scene = false;
        return legs;
    }

    virtual EggPlace place(int x, int y) override{
        need_overworld("a look at the place");
        EggPlace ret;
        if (m_inside || one_in(m_rules.unclear_place) || (m_rules.man_never_clear && x == EggPlaces::MAN_X)){
            return ret;
        }
        //  (Only so far around the tile is looked at.)
        const int dx = now.x - x;
        const int dy = now.y - y;
        if (std::abs(dx) <= 4 && std::abs(dy) <= 4){
            ret.clear = true;
            ret.dx = dx;
            ret.dy = dy;
        }
        return ret;
    }

    virtual EggTalk talk(std::string& text) override{
        need_overworld("the button A");
        if (m_inside){
            //  The Day-Care Lady would take a Pokemon.
            throw TestFailed("A was pressed inside a building.");
        }
        int x = now.x;
        int y = now.y;
        ahead(m_facing, x, y);
        if (x != EggPlaces::MAN_X || y != man_y()){
            return EggTalk::NOBODY;
        }
        if (one_in(m_rules.menu_error)){
            fail("The text did not end. (test)");
        }
        if (now.egg_waiting){
            if (now.party.size() >= 6){
                //  "You have no room for it..." The egg stays there. Only with
                //  an egg that was not noticed.
                if (m_rules.egg_not_noticed == 0){
                    throw TestFailed("An egg was accepted with a full party.");
                }
                return EggTalk::EGG;
            }
            IslandPokemon egg;
            egg.egg = true;
            egg.cycles = m_rules.egg_cycles;
            egg.gender = now.egg_gender;
            static const char* const NATURES[] = {"adamant", "bold", "calm", "timid", "jolly"};
            egg.nature = NATURES[below(5)];
            egg.shiny = one_in(m_rules.shiny_odds);
            now.party.emplace_back(egg);
            now.egg_waiting = false;
            if (one_in(m_rules.egg_not_noticed)){
                return below(2) == 0 ? EggTalk::NO_EGG : EggTalk::NOBODY;
            }
            return EggTalk::EGG;
        }
        switch (m_rules.compatibility){
        case -2:    text = "ah, it's you! good to see you. your mankey's doing fine."; break;
        case -1:    text = "i'm the day-care man. ... have a word with my wife."; break;
        case 0:     text = "the two prefer to play with other pokemon than each other."; break;
        case 20:    text = "the two don't seem to like each other much."; break;
        case 50:    text = "the two seem to get along."; break;
        default:    text = "the two seem to get along very well."; break;
        }
        return EggTalk::NO_EGG;
    }

    virtual void finish_scene() override{
        m_scene = false;
        if (one_in(m_rules.menu_error)){
            fail("Not back in the overworld. (test)");
        }
    }

    virtual int party_count() override{
        need_overworld("the party");
        if (one_in(m_rules.menu_error)){
            fail("The party menu did not open. (test)");
        }
        return (int)now.party.size();
    }
    virtual EggLook look(int slot) override{
        need_overworld("a summary");
        EggLook ret;
        if (one_in(m_rules.menu_error)){
            fail("The summary did not open. (test)");
        }
        if (slot < 1 || slot > (int)now.party.size()){
            throw TestFailed("A look at party slot " + std::to_string(slot) + ".");
        }
        if (one_in(m_rules.unreadable)){
            return ret;
        }
        const IslandPokemon& pokemon = now.party[(size_t)slot - 1];
        ret.kind = pokemon.egg ? EggLook::Kind::EGG : EggLook::Kind::POKEMON;
        if (!pokemon.egg){
            ret.species = pokemon.species;
            ret.gender = pokemon.gender;
            ret.nature = one_in(m_rules.nature_not_read) ? std::string() : pokemon.nature;
            ret.level = 5;
            ret.shiny = pokemon.shiny;
        }
        return ret;
    }

    virtual void save() override{
        need_overworld("the save");
        if (m_inside && saves == 0 && m_config.goal == EggGoal::BREED_UNTIL_WANTED){
            throw TestFailed("The save for the resets was made inside a building.");
        }
        saved = now;
        was_saved = true;
        saves++;
    }
    virtual void reset() override{
        if (!was_saved){
            throw TestFailed("A reset without a save.");
        }
        //  The one thing that must never happen.
        for (const IslandPokemon& pokemon : now.party){
            if (pokemon.hatched_here && is_wanted(pokemon)){
                throw TestFailed(
                    std::string("A wanted one was reset away: ") + pokemon.nature +
                    (pokemon.shiny ? ", shiny." : ".")
                );
            }
        }
        now = saved;
        for (IslandPokemon& pokemon : now.party){
            pokemon.hatched_here = false;
        }
        m_scene = false;
        m_inside = false;
        m_facing = EggMove::DOWN;
        m_man_on_lawn = now.egg_waiting;
    }

    virtual void stats_changed(const EggStats&) override{}
    virtual void hatched(int slot, const EggLook& look, EggVerdict) override{
        if (now.party[(size_t)slot - 1].egg || look.kind != EggLook::Kind::POKEMON){
            throw TestFailed("Party slot " + std::to_string(slot) + " was reported as hatched, and is an egg.");
        }
        if (one_in(m_rules.hatched_error)){
            fail("The picture of the one that hatched. (test)");
        }
    }
    virtual void recovered(const std::string&) override{
        recoveries++;
    }

    bool is_wanted(const IslandPokemon& pokemon) const{
        EggLook look;
        look.kind = EggLook::Kind::POKEMON;
        look.nature = pokemon.nature;
        look.gender = pokemon.gender;
        look.shiny = pokemon.shiny;
        return egg_verdict(look, m_config.wanted) == EggVerdict::WANTED;
    }

private:
    int below(int n){
        m_dice ^= m_dice << 13;
        m_dice ^= m_dice >> 17;
        m_dice ^= m_dice << 5;
        return (int)(m_dice % (uint32_t)n);
    }
    bool one_in(int n){
        return n > 0 && below(n) == 0;
    }

    //  With the scene of an egg on the screen every button is one too many: B
    //  is pressed by finish_scene() alone.
    void need_overworld(const std::string& what){
        //  (Far more than any of the runs takes: a session that goes on for
        //  ever fails, it does not hang.)
        if (++m_actions > 1000000){
            throw TestFailed("The session does not come to an end.");
        }
        if (m_scene){
            throw TestFailed("The scene of an egg was on the screen at " + what + ".");
        }
    }
    bool false_scene(){
        if (!one_in(m_rules.false_scene)){
            return false;
        }
        scenes++;
        return true;
    }

    int man_y() const{
        return m_man_on_lawn ? 14 : 13;
    }
    static void ahead(EggMove move, int& x, int& y){
        switch (move){
        case EggMove::UP:       y--; break;
        case EggMove::DOWN:     y++; break;
        case EggMove::LEFT:     x--; break;
        case EggMove::RIGHT:    x++; break;
        }
    }
    bool is_free(int x, int y) const{
        if (x == EggPlaces::MAN_X && y == man_y()){
            return false;
        }
        if (y < ISLAND_TOP || y >= ISLAND_TOP + ISLAND_ROWS || x < 0 || x >= 34){
            return false;
        }
        return ISLAND[y - ISLAND_TOP][x] == '.';
    }

    //  True: an egg hatches on the way.
    bool move(EggMove direction, int tiles){
        if (one_in(m_rules.lost_input)){
            return false;
        }
        if (m_inside){
            return false;
        }
        m_facing = direction;
        if (tiles > 1 && one_in(m_rules.short_run)){
            tiles = below(tiles);
        }
        for (int i = 0; i < tiles; i++){
            int x = now.x;
            int y = now.y;
            ahead(direction, x, y);
            if (direction == EggMove::UP && y == 13 && x == 12){
                m_inside = true;
            }
            if (direction == EggMove::UP && ((y == 14 && x == 25) || (y == 20 && x == 18))){
                m_inside = true;
            }
            if (m_inside){
                //  The door of a house: a black screen.
                scenes++;
                doors++;
                return true;
            }
            if (!is_free(x, y)){
                return false;
            }
            now.x = x;
            now.y = y;
            if (one_step()){
                if (one_in(m_rules.missed_scene)){
                    return false;
                }
                m_scene = true;
                scenes++;
                return true;
            }
        }
        return false;
    }
    //  ShouldEggHatch() and TryProduceOrHatchEgg() of the game.
    bool one_step(){
        steps++;
        if (m_rules.compatibility > 0){
            now.daycare_steps = (now.daycare_steps + 1) & 0xff;
            if (now.daycare_steps == 0 && !now.egg_waiting && below(100) < m_rules.compatibility){
                now.egg_waiting = true;
                now.egg_gender = below(2) == 0 ? EggGender::MALE : EggGender::FEMALE;
            }
        }
        now.hatch_steps = (now.hatch_steps + 1) & 0xff;
        if (now.hatch_steps != 0){
            return false;
        }
        for (IslandPokemon& pokemon : now.party){
            if (!pokemon.egg){
                continue;
            }
            if (pokemon.cycles == 0){
                pokemon.egg = false;
                pokemon.hatched_here = true;
                return true;
            }
            pokemon.cycles--;
        }
        return false;
    }

private:
    Logger& m_logger;
    uint32_t m_dice;
    const IslandRules m_rules;
    const EggConfig m_config;

    EggMove m_facing = EggMove::DOWN;
    bool m_man_on_lawn = false;
    bool m_inside = false;
    bool m_scene = false;
    uint64_t m_actions = 0;
};


//  "Text" of an error, or empty.
std::string setup_error(Logger& logger, const IslandRules& rules, const EggConfig& config, int party, int eggs, bool elsewhere = false){
    Island island(logger, 5, rules, config);
    island.add(party, false);
    island.add(eggs, true);
    if (elsewhere){
        island.now.x = 5;
        island.now.y = 18;
    }
    try{
        run_egg_session(island, config);
    }catch (UserSetupError& e){
        return e.message();
    }
    return "";
}


class Test_EggSession : public UnitTest{
public:
    Test_EggSession()
        : UnitTest("PokemonFRLG::EggSession")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        try{
            std::string error = keep(logger);
            if (error.empty()){
                error = hatch_party(logger);
            }
            if (error.empty()){
                error = until_wanted(logger);
            }
            if (error.empty()){
                error = waiting_egg(logger);
            }
            if (error.empty()){
                error = unclear(logger);
            }
            if (error.empty()){
                error = error_after_find(logger);
            }
            if (error.empty()){
                error = setup(logger);
            }
            if (!error.empty()){
                return error;
            }
        }catch (TestFailed& e){
            return std::string(e.what());
        }catch (Exception& e){
            return "Stopped by " + e.to_str();
        }
        return true;
    }

private:
    static std::string keep(Logger& logger){
        for (uint32_t seed = 1; seed <= 40; seed++){
            for (int eggs : {0, 1, 3}){
                IslandRules rules;
                rules.compatibility = seed % 3 == 0 ? 20 : seed % 3 == 1 ? 50 : 70;
                rules.egg_cycles = seed % 2 == 0 ? 20 : 40;
                EggConfig config;
                config.goal = EggGoal::BREED_AND_KEEP;
                config.eggs = eggs;
                Island island(logger, seed, rules, config);
                island.add(2, false);
                if (seed % 4 == 0){
                    //  From the door of the Day Care.
                    island.now.x = 12;
                    island.now.y = 14;
                }
                const EggResult result = run_egg_session(island, config);
                const uint64_t wanted = eggs == 0 ? 4 : (uint64_t)eggs;
                const std::string what = "keep " + std::to_string(eggs) + ", seed " + std::to_string(seed) + ": " + result.summary;
                if (result.end != EggResult::End::DONE || result.stats.eggs != wanted || result.stats.hatched != wanted){
                    return "Not all hatched: " + what;
                }
                if (island.now.party.size() != 2 + (size_t)wanted || island.eggs() != 0){
                    return "The party is wrong: " + what;
                }
                if (island.saves != 1 || result.stats.resets != 0){
                    return "Not saved once: " + what;
                }
                //  An egg of 20 cycles is about 5,400 steps, four tries at 20%
                //  are 5,000: far more than that is walking for nothing.
                if (island.steps > (uint64_t)(rules.egg_cycles + 1) * 256 + 40 * 256){
                    return "Too many steps (" + std::to_string(island.steps) + "): " + what;
                }
            }
        }
        return "";
    }

    static std::string hatch_party(Logger& logger){
        for (uint32_t seed = 1; seed <= 20; seed++){
            IslandRules rules;
            rules.compatibility = -1;
            EggConfig config;
            config.goal = EggGoal::HATCH_PARTY;
            Island island(logger, seed, rules, config);
            island.add(1, false);
            island.add(1, true, 3);
            island.add(1, false);
            island.add(2, true, (int)seed);
            const EggResult result = run_egg_session(island, config);
            if (island.eggs() != 0 || result.stats.hatched != 3 || result.stats.eggs != 0){
                return "The eggs in the party: " + result.summary;
            }
        }
        return "";
    }

    static std::string until_wanted(Logger& logger){
        uint64_t resets = 0;
        for (uint32_t seed = 1; seed <= 60; seed++){
            IslandRules rules;
            rules.shiny_odds = seed % 5 == 0 ? 8 : 8192;
            EggConfig config;
            config.goal = EggGoal::BREED_UNTIL_WANTED;
            config.eggs = (int)(seed % 4);
            if (seed % 5 != 0){
                config.wanted = {{EggGender::FEMALE, "adamant"}, {EggGender::UNKNOWN, "timid"}};
            }
            Island island(logger, seed, rules, config);
            island.add(1 + (int)(seed % 3), false);
            if (seed % 7 == 0){
                island.add(1, true, 4);
            }
            const EggResult result = run_egg_session(island, config);
            resets += result.stats.resets;
            const std::string what = "until wanted, seed " + std::to_string(seed) + ": " + result.summary;
            const bool found = std::any_of(
                island.now.party.begin(), island.now.party.end(),
                [&](const IslandPokemon& x){ return x.hatched_here && island.is_wanted(x); }
            );
            if (result.end != EggResult::End::FOUND || !found){
                return "Not found: " + what;
            }
            if (island.saves != 2){
                return "Saved " + std::to_string(island.saves) + " times: " + what;
            }
        }
        if (resets == 0){
            return "There was not one reset.";
        }

        //  The number of resets is kept to.
        IslandRules rules;
        EggConfig config;
        config.goal = EggGoal::BREED_UNTIL_WANTED;
        config.eggs = 1;
        config.wanted = {{EggGender::UNKNOWN, "modest"}};
        config.max_resets = 7;
        Island island(logger, 3, rules, config);
        island.add(1, false);
        const EggResult result = run_egg_session(island, config);
        if (result.end != EggResult::End::RESET_LIMIT || result.stats.resets != 7 || island.saves != 1){
            return "The limit of the resets: " + result.summary;
        }
        return "";
    }

    //  An egg waits as the game is saved: always a male one. A female is
    //  found, with one egg per reset.
    static std::string waiting_egg(Logger& logger){
        for (uint32_t seed = 1; seed <= 20; seed++){
            IslandRules rules;
            EggConfig config;
            config.goal = EggGoal::BREED_UNTIL_WANTED;
            config.eggs = 1;
            config.wanted = {{EggGender::FEMALE, "bold"}};
            config.max_resets = 200;
            Island island(logger, seed, rules, config);
            island.add(4, false);
            island.now.egg_waiting = true;
            const EggResult result = run_egg_session(island, config);
            if (result.end != EggResult::End::FOUND){
                return "With an egg that waited at the save: " + result.summary;
            }
        }
        return "";
    }

    //  An error right after the wanted one hatched: found and saved all the
    //  same.
    static std::string error_after_find(Logger& logger){
        for (uint32_t seed = 1; seed <= 20; seed++){
            IslandRules rules;
            rules.hatched_error = 1;
            EggConfig config;
            config.goal = EggGoal::BREED_UNTIL_WANTED;
            config.wanted = {{}};
            Island island(logger, seed, rules, config);
            island.add(2, false);
            const EggResult result = run_egg_session(island, config);
            if (result.end != EggResult::End::FOUND || island.saves != 2 || result.stats.resets != 0){
                return "An error after a wanted one hatched: " + result.summary;
            }
        }
        return "";
    }

    //  The nature is not read: nobody knows, so it is not reset, and not saved
    //  either.
    static std::string unclear(Logger& logger){
        IslandRules rules;
        rules.nature_not_read = 1;
        EggConfig config;
        config.goal = EggGoal::BREED_UNTIL_WANTED;
        config.wanted = {{EggGender::UNKNOWN, "modest"}};
        Island island(logger, 1, rules, config);
        island.add(1, false);
        const EggResult result = run_egg_session(island, config);
        if (result.end != EggResult::End::UNCLEAR || result.stats.resets != 0 || island.saves != 1){
            return "A nature that was not read: " + result.summary;
        }
        return "";
    }

    static std::string setup(Logger& logger){
        IslandRules rules;
        EggConfig keep;
        EggConfig until;
        until.goal = EggGoal::BREED_UNTIL_WANTED;
        EggConfig hatch;
        hatch.goal = EggGoal::HATCH_PARTY;

        auto has = [](const std::string& text, const char* words){
            return text.find(words) != std::string::npos;
        };
        if (!has(setup_error(logger, rules, keep, 6, 0), "party is full")){
            return "A full party.";
        }
        if (!has(setup_error(logger, rules, until, 5, 0), "two places")){
            return "A party with one free place.";
        }
        if (!has(setup_error(logger, rules, hatch, 3, 0), "no egg in the party")){
            return "No egg.";
        }
        if (!has(setup_error(logger, rules, keep, 1, 0, true), "Start the program right after")){
            return "The wrong place.";
        }
        rules.compatibility = 0;
        if (!has(setup_error(logger, rules, keep, 1, 0), "do not make eggs")){
            return "Parents that do not get along.";
        }
        rules.compatibility = -1;
        if (!has(setup_error(logger, rules, until, 1, 0), "no Pokemon at the Day Care")){
            return "No parents.";
        }
        rules.compatibility = -2;
        if (!has(setup_error(logger, rules, keep, 1, 0), "only one Pokemon")){
            return "One parent.";
        }
        return "";
    }
};


//  Everything that can go wrong, at once. An error may stop the program, but
//  nothing that is wanted is lost, and most of the runs get there.
class Test_EggSessionTrouble : public UnitTest{
public:
    Test_EggSessionTrouble()
        : UnitTest("PokemonFRLG::EggSession - with errors")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        IslandRules all;
        all.shiny_odds = 30;
        all.lost_input = 60;
        all.short_run = 150;
        all.unclear_place = 12;
        all.false_scene = 1500;
        all.menu_error = 250;
        all.unreadable = 200;
        all.nature_not_read = 60;
        all.missed_scene = 25;
        const Runs mixed = play(logger, "everything at once", all, 300);
        if (!mixed.error.empty()){
            return mixed.error;
        }
        if (mixed.ended < 150 || mixed.recoveries == 0 || mixed.scenes == 0){
            return "Too few runs got to their end: " + std::to_string(mixed.ended) + " of 300.";
        }

        //  Eggs that hatch and nobody notices, and an error soon after it:
        //  nothing may be reset before the eggs were looked at.
        IslandRules unseen;
        unseen.shiny_odds = 5;
        unseen.egg_cycles = 5;
        unseen.menu_error = 40;
        unseen.missed_scene = 3;
        const Runs missed = play(logger, "eggs that hatch unseen", unseen, 300);
        if (!missed.error.empty()){
            return missed.error;
        }
        if (missed.recoveries == 0){
            return "There was no error to put right.";
        }

        //  Eggs that the session does not know of.
        IslandRules unknown;
        unknown.shiny_odds = 5;
        unknown.egg_cycles = 5;
        unknown.egg_not_noticed = 6;
        unknown.missed_scene = 4;
        unknown.hatched_error = 10;
        const Runs untracked = play(logger, "eggs that were taken unnoticed", unknown, 300);
        if (!untracked.error.empty()){
            return untracked.error;
        }
        if (untracked.ended < 200){
            return "With eggs that were taken unnoticed: only " + std::to_string(untracked.ended) + " of 300 runs to their end.";
        }

        //  And summaries that are read badly on top of it: one that nobody
        //  has judged may not pass for one that is not wanted.
        IslandRules unread;
        unread.compatibility = 20;
        unread.shiny_odds = 100000;
        unread.egg_cycles = 5;
        unread.egg_not_noticed = 2;
        unread.unreadable = 6;
        unread.nature_not_read = 1;
        const Runs unjudged = play(logger, "eggs that were taken unnoticed and are read badly", unread, 400);
        if (!unjudged.error.empty()){
            return unjudged.error;
        }
        if (unjudged.recoveries == 0){
            return "With eggs that are read badly: there was no error to put right.";
        }

        //  Inputs that get lost: hardly ever into a house.
        IslandRules lost;
        lost.shiny_odds = 30;
        lost.lost_input = 15;
        lost.short_run = 40;
        const Runs walks = play(logger, "inputs that get lost", lost, 300);
        if (!walks.error.empty()){
            return walks.error;
        }
        if (walks.ended < 280 || walks.doors > 8){
            return "With inputs that get lost: " + std::to_string(walks.ended) + " of 300 runs to their end, " +
                std::to_string(walks.doors) + " doors walked into.";
        }
        return true;
    }

private:
    struct Runs{
        int ended = 0;
        uint64_t recoveries = 0;
        uint64_t scenes = 0;
        uint64_t doors = 0;
        std::string error;
    };
    static Runs play(Logger& logger, const std::string& name, IslandRules rules, uint32_t seeds){
        Runs ret;
        for (uint32_t seed = 1; seed <= seeds; seed++){
            rules.man_never_clear = rules.unclear_place > 0 && seed % 10 == 0;
            EggConfig config;
            config.goal = seed % 6 == 0 ? EggGoal::BREED_AND_KEEP : EggGoal::BREED_UNTIL_WANTED;
            config.wanted = {{EggGender::FEMALE, "adamant"}};
            Island island(logger, seed, rules, config);
            island.add(1 + (int)(seed % 3), false);
            try{
                const EggResult result = run_egg_session(island, config);
                if (result.end == EggResult::End::RESET_LIMIT){
                    ret.error = "The limit of the resets, without one";
                }
                ret.ended++;
            }catch (TestFailed& e){
                ret.error = e.what();
            }catch (UserSetupError&){
                //  (The corner not seen three times in a row.)
            }catch (OperationFailedException&){
            }
            if (!ret.error.empty()){
                ret.error = "With " + name + ", seed " + std::to_string(seed) + ": " + ret.error;
                return ret;
            }
            ret.recoveries += island.recoveries;
            ret.scenes += island.scenes;
            ret.doors += island.doors;
        }
        logger.log(
            "Egg Breeder on a simulated island with " + name + ": " + std::to_string(ret.ended) + " of " +
            std::to_string(seeds) + " runs to their end, the others stopped by an error; " +
            std::to_string(ret.recoveries) + " errors put right by a reset, " + std::to_string(ret.doors) +
            " doors walked into.",
            COLOR_BLUE
        );
        return ret;
    }
};


class Test_EggVerdict : public UnitTest{
public:
    Test_EggVerdict()
        : UnitTest("PokemonFRLG::EggSession - what is wanted, and what the man says")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        auto look = [](EggGender gender, const std::string& nature, bool shiny = false){
            EggLook ret;
            ret.kind = EggLook::Kind::POKEMON;
            ret.gender = gender;
            ret.nature = nature;
            ret.shiny = shiny;
            return ret;
        };
        using V = EggVerdict;
        const std::vector<EggWanted> rows = {{EggGender::FEMALE, "adamant"}, {EggGender::UNKNOWN, "timid"}};
        const std::vector<EggWanted> any = {{}};
        const std::vector<EggWanted> male = {{EggGender::MALE, ""}};
        struct Case{ EggLook look; const std::vector<EggWanted>& rows; V verdict; };
        const std::vector<EggWanted> none;
        const std::vector<Case> cases = {
            {look(EggGender::FEMALE, "adamant"), rows, V::WANTED},
            {look(EggGender::MALE, "adamant"), rows, V::NOT_WANTED},
            {look(EggGender::MALE, "timid"), rows, V::WANTED},
            {look(EggGender::FEMALE, "bold"), rows, V::NOT_WANTED},
            {look(EggGender::MALE, "bold", true), rows, V::WANTED},
            {look(EggGender::MALE, ""), rows, V::UNCLEAR},
            {look(EggGender::UNKNOWN, "adamant"), rows, V::UNCLEAR},
            {look(EggGender::UNKNOWN, "bold"), rows, V::NOT_WANTED},
            {look(EggGender::UNKNOWN, "timid"), rows, V::WANTED},
            {look(EggGender::MALE, "bold"), none, V::NOT_WANTED},
            {look(EggGender::UNKNOWN, ""), none, V::NOT_WANTED},
            {look(EggGender::UNKNOWN, "", true), none, V::WANTED},
            {look(EggGender::UNKNOWN, "bold"), any, V::WANTED},
            {look(EggGender::UNKNOWN, "bold"), male, V::UNCLEAR},
            {look(EggGender::MALE, ""), male, V::WANTED},
        };
        for (size_t i = 0; i < cases.size(); i++){
            if (egg_verdict(cases[i].look, cases[i].rows) != cases[i].verdict){
                return "What is wanted: case " + std::to_string(i);
            }
        }

        using D = DaycareParents;
        const std::vector<std::pair<std::string, D>> texts = {
            {"ah, it's you! your ditto and mankey are doing fine. the two seem to get along very well.", D::MANY},
            {"ah, it's you! your ditto and mankey are doing fine. the two seem to get along.", D::SOME},
            {"Ah, it's you! Your DITTO and MANKEY are doing fine. The two don't seem to like each other much.", D::FEW},
            {"the two dont seem tolike eachother much", D::FEW},
            {"the two prefer to play with other pokemon than each other.", D::NO_EGGS},
            {"the two prefer toplay with other pok mon than each other", D::NO_EGGS},
            {"ah, it's you! good to see you. your mankey's doing fine.", D::ONE},
            {"i'm the day-care man. i help take care of the precious pokemon of trainers. if you'd like me to raise "
                "your pokemon, have a word with my wife.", D::NONE},
            {"", D::UNKNOWN},
            {"ah, it's you! your ditto and mankey are doing fine.", D::UNKNOWN},
        };
        for (const auto& item : texts){
            if (read_daycare_parents(item.first) != item.second){
                return "What the man says: " + item.first;
            }
        }
        return true;
    }
};


//  The picture tells the tiles that the session looks for apart from the ones
//  around them, with the player and the man drawn where they stand.
class Test_EggPlaces : public UnitTest{
public:
    Test_EggPlaces()
        : UnitTest("PokemonFRLG::EggSession - the places on Four Island")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using namespace AutoStoryPlace;
        const std::pair<int, int> asked[] = {
            {EggPlaces::CORNER_X, EggPlaces::CORNER_Y},
            {EggPlaces::CORNER_X, EggPlaces::LINE_Y},
            {EggPlaces::MAN_X, EggPlaces::CORNER_Y},
        };
        for (const auto& tile : asked){
            for (int dy = -1; dy <= 2; dy++){
                for (int dx = -2; dx <= 3; dx++){
                    const int x = tile.first + dx;
                    const int y = tile.second + dy;
                    if (y < 14 || y > 16 || x < 9 || x > (y == 14 ? 18 : 28)){
                        continue;
                    }
                    for (int man : {13, 14}){
                        AutoStoryScroll::Screen screen;
                        if (!draw(screen, x, y, man)){
                            return std::string("Four Island is not in the map data.");
                        }
                        const Place place = find_place(screen, "Four Island", tile.first, tile.second);
                        if (!place.known || !place.clear || place.x != dx || place.y != dy){
                            return "The player on (" + std::to_string(x) + ", " + std::to_string(y) + "), looked for at (" +
                                std::to_string(tile.first) + ", " + std::to_string(tile.second) + "): " + place.summary();
                        }
                    }
                }
            }
        }
        return true;
    }

private:
    static bool draw(AutoStoryScroll::Screen& screen, int x, int y, int man){
        using namespace AutoStoryPlace;
        int16_t cells[CELLS_X * CELLS_Y];
        if (!view_from(cells, "Four Island", x, y)){
            return false;
        }
        //  A person is 16 by 32 pixels, the feet on their tile: the player's
        //  is the eighth of 15 to the right and the fifth of 10 down.
        auto person = [&](int tile_x, int tile_y){
            const int left = 7 * 16 + (tile_x - x) * 16;
            const int bottom = 5 * 16 + 8 + (tile_y - y) * 16;
            for (int cy = 0; cy < CELLS_Y; cy++){
                for (int cx = 0; cx < CELLS_X; cx++){
                    const int px = cx * CELL_PIXELS + CELL_PIXELS / 2;
                    const int py = cy * CELL_PIXELS + CELL_PIXELS / 2;
                    if (px >= left && px < left + 16 && py >= bottom - 24 && py < bottom){
                        cells[cy * CELLS_X + cx] = 90;
                    }
                }
            }
        };
        person(x, y);
        person(EggPlaces::MAN_X, man);
        for (int py = 0; py < AutoStoryScroll::SCREEN_HEIGHT; py++){
            for (int px = 0; px < AutoStoryScroll::SCREEN_WIDTH; px++){
                const int cell = cells[(py / CELL_PIXELS) * CELLS_X + px / CELL_PIXELS];
                screen.pixels[(size_t)py * AutoStoryScroll::SCREEN_WIDTH + (size_t)px] =
                    (uint8_t)(std::max(0, cell) * 9 / 10 + 10);
            }
        }
        return true;
    }
};


//  The cursor of the party menu: seen on its place, and on no other one.
class Test_EggPartySlot : public ImageUnitTest{
public:
    Test_EggPartySlot(const std::string& image, int slot)
        : ImageUnitTest("PokemonFRLG::EggSession - the party slot - " + image, {image})
        , m_slot(slot)
    {}
    virtual UnitTestResult run_on_images(
        Logger&, CancellableScope&, const std::vector<ImageRGB32>& images
    ) const override{
        for (int slot = 1; slot <= 6; slot++){
            const bool seen = PartySlotDetector(COLOR_RED, (PartySlot)(slot - 1)).detect(images[0]);
            if (seen != (slot == m_slot)){
                return "Party slot " + std::to_string(slot) + (seen ? " is" : " is not") + " seen as the selected one.";
            }
        }
        return true;
    }

private:
    int m_slot;
};


}   //  namespace


void add_tests_EggBreeder(UnitTestDatabase& database){
    database.add<Test_EggSession>();
    database.add<Test_EggSessionTrouble>();
    database.add<Test_EggVerdict>();
    database.add<Test_EggPlaces>();
    const std::pair<const char*, int> parties[] = {
        {"Party/Party_1", 1},
        {"Party/Party_2", 1},
        {"Party/Party_5", 1},
        {"Party/Party_6", 1},
        {"Party/JPN_HeldItem", 1},
        {"Party/Party_6_With_Held_Items", 4},
        {"PartySlotDetector/elgato-EmptySlot_False", 1},
        {"PartySlotDetector/elgato-PartySlotDetector_False", 1},
        {"PartySlotDetector/elgato-PartySlotDetector_True", 6},
        {"PartySlotDetector/SirGArilla-PartySlotDetector_True", 6},
        {"PartyMemberMenuReader/PartyList_eng", 1},
        {"PartyMemberMenuReader/OddishSweetScentCut_eng", 2},
        {"PartyMemberMenuReader/PidgeyFly_eng", 3},
    };
    for (const auto& party : parties){
        database.add<Test_EggPartySlot>(std::string("PokemonFRLG/") + party.first + ".png", party.second);
    }
}


}
}
}

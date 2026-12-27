/*  Pokemon RSE Egg Hunt Tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <optional>
#include <random>
#include <string>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "PokemonRSE_EggHuntSession.h"
#include "PokemonRSE_EggHunt_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


namespace{


struct World{
    EggHuntPlace place = EggHuntPlace::DAY_CARE;
    int party = 1;              //  at the save
    int shiny_odds = 15;        //  1 in so many; 0: none
    int egg_chance = 50;        //  percent, every 256 steps
    int cycles = 20;
    bool memory = false;        //  as on mGBA
    bool egg_waits = false;     //  at the save
    bool already_given = false;
    bool silent = false;        //  nobody ever answers
    std::string parents = "ah, it's you! your a and b are doing fine. the two seem to get along.";
    //  Percent of the times.
    int lost_talks = 0;
    int unclear_looks = 0;
    int unclear_numbers = 0;
    int missed_scenes = 0;
    int errors = 0;
};

//  What fail_setup() throws here.
struct SetupProblem{
    std::string text;
};


class MadeUpHoenn final : public EggHuntIO{
public:
    MadeUpHoenn(const World& world, uint32_t seed)
        : m_world(world)
        , m_rng(seed)
    {
        load();
    }

    //  What the session did wrong. Empty: nothing.
    const std::string& wrong() const{ return m_wrong; }
    uint64_t resets() const{ return m_resets; }
    size_t looked_at() const{ return m_looked; }

    bool shiny_in(int slot, bool egg) const{
        return slot >= 1 && slot <= (int)m_party.size() &&
            m_party[(size_t)slot - 1].shiny && m_party[(size_t)slot - 1].egg == egg;
    }
    virtual void log(const std::string&, EggHuntLog) override{}
    [[noreturn]] virtual void fail(const std::string& text) override{
        throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, text);
    }
    [[noreturn]] virtual void fail_setup(const std::string& text) override{
        throw SetupProblem{text};
    }

    virtual void reset() override{
        for (const Mon& mon : m_party){
            if (mon.hatched && !mon.looked){
                blame("a Pokemon that hatched was reset away unseen");
            }
            if (mon.shiny && mon.looked){
                blame("a shiny was reset away");
            }
        }
        m_resets++;
        load();
    }

    virtual bool go_to_giver() override{
        if (m_world.place != EggHuntPlace::DAY_CARE){
            blame("a walk to the giver in Lavaridge Town");
        }
        maybe_error();
        const bool scene = m_at == At::LINE && steps(12);
        m_at = At::GIVER;
        return scene;
    }
    virtual bool go_to_line() override{
        maybe_error();
        const bool scene = m_at != At::LINE && steps(14);
        m_at = At::LINE;
        return scene;
    }
    virtual bool walk(int wanted, int& made) override{
        if (m_at != At::LINE){
            blame("a walk that does not start on the line");
        }
        maybe_error();
        for (made = 0; made < wanted;){
            made++;
            if (steps(1)){
                return true;
            }
        }
        return false;
    }

    virtual EggHuntTalk talk(std::string& text) override{
        if (m_at == At::LINE){
            blame("a talk from the line");
        }
        maybe_error();
        text.clear();
        if (m_world.silent || chance(m_world.lost_talks)){
            return EggHuntTalk::NOBODY;
        }
        if (m_world.place == EggHuntPlace::LAVARIDGE){
            if (m_given){
                return EggHuntTalk::NO_EGG;
            }
            m_given = true;
            hand_over(roll_shiny());
            return EggHuntTalk::EGG;
        }
        if (!m_waiting){
            text = m_world.parents;
            return EggHuntTalk::NO_EGG;
        }
        hand_over(*m_waiting);
        m_waiting.reset();
        m_counter = 0;
        return EggHuntTalk::EGG;
    }

    virtual int party_count() override{
        maybe_error();
        return (int)m_party.size();
    }
    virtual EggHuntLook look(int slot) override{
        using Kind = EggHuntLook::Kind;
        using Shiny = EggHuntLook::Shiny;
        maybe_error();
        EggHuntLook ret;
        if (slot < 1 || slot > (int)m_party.size() || chance(m_world.unclear_looks)){
            return ret;
        }
        Mon& mon = m_party[(size_t)slot - 1];
        ret.kind = mon.egg ? Kind::EGG : Kind::POKEMON;
        if (m_world.memory || (!mon.egg && !chance(m_world.unclear_numbers))){
            ret.shiny = mon.shiny ? Shiny::YES : Shiny::NO;
            mon.looked = true;
        }
        return ret;
    }
    virtual void back_to_field() override{
        maybe_error();
    }

    virtual void stats_changed(const EggHuntStats&) override{}
    virtual void looked(int, const EggHuntLook&) override{ m_looked++; }
    virtual void recovered(const std::string&) override{}

private:
    struct Mon{
        bool egg = false;
        bool shiny = false;
        int cycles = 0;
        bool hatched = false;
        bool looked = false;
    };
    enum class At{ SAVE, GIVER, LINE };

    void blame(const std::string& text){
        if (m_wrong.empty()){
            m_wrong = text;
        }
    }
    bool chance(int percent){
        return percent > 0 && (int)(m_rng() % 100) < percent;
    }
    void maybe_error(){
        if (chance(m_world.errors)){
            fail("made up");
        }
    }
    bool roll_shiny(){
        return m_world.shiny_odds > 0 && m_rng() % (uint32_t)m_world.shiny_odds == 0;
    }

    void load(){
        m_party.assign((size_t)m_world.party, Mon());
        m_waiting.reset();
        if (m_world.egg_waits){
            m_waiting = false;
        }
        m_given = m_world.already_given;
        m_counter = 100;
        m_parent_steps = 30;
        m_at = At::SAVE;
    }
    void hand_over(bool shiny){
        if (m_party.size() >= 6){
            blame("an egg for a full party");
            return;
        }
        Mon egg;
        egg.egg = true;
        egg.shiny = shiny;
        egg.cycles = m_world.cycles;
        m_party.push_back(egg);
    }

    //  TryProduceOrHatchEgg() of the game. True: the scene of an egg was seen.
    bool steps(int count){
        bool scene = false;
        for (int k = 0; k < count; k++){
            m_parent_steps++;
            if (m_world.place == EggHuntPlace::DAY_CARE && !m_waiting && m_parent_steps % 256 == 255 &&
                chance(m_world.egg_chance)
            ){
                m_waiting = roll_shiny();
            }
            m_counter = (m_counter + 1) % 256;
            if (m_counter != 255){
                continue;
            }
            for (Mon& mon : m_party){
                if (!mon.egg){
                    continue;
                }
                if (mon.cycles > 0){
                    mon.cycles--;
                    continue;
                }
                mon.egg = false;
                mon.hatched = true;
                scene = scene || !chance(m_world.missed_scenes);
                break;
            }
        }
        return scene;
    }

private:
    const World m_world;
    std::minstd_rand m_rng;
    std::vector<Mon> m_party;
    std::optional<bool> m_waiting;      //  At the man; its shininess.
    bool m_given = false;
    int m_counter = 0;
    int m_parent_steps = 0;
    At m_at = At::SAVE;
    uint64_t m_resets = 0;
    size_t m_looked = 0;
    std::string m_wrong;
};



//  Hunts with all that can go wrong, until a shiny.
class Test_EggHunt : public UnitTest{
public:
    Test_EggHunt()
        : UnitTest("PokemonRSE::run_egg_hunt() - never a Pokemon reset away unseen")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope& scope) const override{
        int shinies = 0;
        int stopped = 0;
        for (EggHuntPlace place : {EggHuntPlace::DAY_CARE, EggHuntPlace::LAVARIDGE}){
            for (bool memory : {false, true}){
                for (int trouble = 0; trouble < 4; trouble++){
                    for (uint32_t seed = 1; seed <= 60; seed++){
                        scope.throw_if_cancelled();
                        World world;
                        world.place = place;
                        world.memory = memory;
                        world.party = 1 + (int)(seed % 5);
                        world.cycles = seed % 3 == 0 ? 10 : 20;
                        world.egg_chance = seed % 2 == 0 ? 50 : 20;
                        world.lost_talks = trouble * 10;
                        world.unclear_looks = trouble * 8;
                        world.missed_scenes = trouble * 10;
                        world.errors = trouble == 3 ? 2 : 0;
                        const std::string error = play(world, seed, shinies, stopped);
                        if (!error.empty()){
                            return std::string(place == EggHuntPlace::DAY_CARE ? "Day Care" : "Lavaridge Town") +
                                (memory ? ", memory" : "") + ", trouble " + std::to_string(trouble) +
                                ", seed " + std::to_string(seed) + ": " + error + ".";
                        }
                    }
                }
            }
        }
        //  An error that stops the hunt is rare.
        if (stopped * 10 > shinies){
            return "Stopped by errors " + std::to_string(stopped) + " times, and " + std::to_string(shinies) + " shinies.";
        }
        return true;
    }

private:
    static std::string play(const World& world, uint32_t seed, int& shinies, int& stopped){
        MadeUpHoenn hoenn(world, seed);
        EggHuntConfig config;
        config.place = world.place;
        config.eggs = (int)(seed % 4);
        EggHuntResult result;
        try{
            result = run_egg_hunt(hoenn, config);
        }catch (OperationFailedException&){
            stopped++;
            return hoenn.wrong();
        }catch (SetupProblem& e){
            return "setup: " + e.text;
        }
        if (!hoenn.wrong().empty()){
            return hoenn.wrong();
        }
        if (result.end != EggHuntResult::End::SHINY){
            return "no shiny at the end";
        }
        if (!hoenn.shiny_in(result.slot, result.egg)){
            return "the shiny is not in party slot " + std::to_string(result.slot);
        }
        if (world.memory != result.egg){
            return world.memory ? "waited for an egg that was known" : "knew of an egg";
        }
        if (result.stats.shinies != 1 || result.stats.eggs < 1 || hoenn.looked_at() < result.stats.hatched){
            return "the numbers are wrong";
        }
        shinies++;
        return std::string();
    }
};


//  How a hunt ends without a shiny.
class Test_EggHuntEnds : public UnitTest{
public:
    Test_EggHuntEnds()
        : UnitTest("PokemonRSE::run_egg_hunt() - full party, waiting egg, no parents, limits")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string error;
        const auto check = [&](const char* what, const World& world, const char* wanted, uint64_t max_resets = 0){
            MadeUpHoenn hoenn(world, 7);
            EggHuntConfig config;
            config.place = world.place;
            config.max_resets = max_resets;
            std::string end;
            try{
                const EggHuntResult result = run_egg_hunt(hoenn, config);
                end = result.end == EggHuntResult::End::SHINY ? "shiny"
                    : result.end == EggHuntResult::End::UNCLEAR ? "unclear"
                    : "limit " + std::to_string(result.stats.resets) + ", eggs " + std::to_string(result.stats.eggs) +
                        ", looked at " + std::to_string(hoenn.looked_at());
            }catch (SetupProblem& e){
                end = "setup: " + e.text;
            }catch (OperationFailedException& e){
                end = "error: " + e.message();
            }
            if (!hoenn.wrong().empty()){
                end = hoenn.wrong();
            }
            if (end.compare(0, std::string(wanted).size(), wanted) != 0 && error.empty()){
                error = std::string(what) + ": " + end;
            }
        };

        World none;
        none.shiny_odds = 0;
        {
            World world = none;
            check("three resets", world, "limit 3, eggs 20, looked at 20", 3);
            world.place = EggHuntPlace::LAVARIDGE;
            check("three resets, Lavaridge Town", world, "limit 3, eggs 4, looked at 4", 3);
        }
        {
            World world = none;
            world.party = 6;
            check("a full party", world, "setup: The party is full");
        }
        {
            World world = none;
            world.egg_waits = true;
            check("an egg that waits", world, "setup: An egg was waiting");
        }
        {
            World world = none;
            world.parents = "I'm the DAY-CARE MAN. ... have a word with my wife.";
            check("no parents", world, "setup: The Day-Care Man says that there are no Pokemon");
            world.parents = "The two prefer to play with other POKeMON than each other.";
            check("parents without eggs", world, "setup: The Day-Care Man says that the two Pokemon");
            //  Not read (another language).
            world.parents = "";
            world.egg_chance = 0;
            check("no eggs at all", world, "error: The Day-Care Man had no egg");
        }
        {
            World world = none;
            world.silent = true;
            check("nobody there", world, "setup: The Day-Care Man does not answer");
            world.place = EggHuntPlace::LAVARIDGE;
            check("nobody there, Lavaridge Town", world, "setup: Nobody answers");
            world.silent = false;
            world.already_given = true;
            check("the egg was taken before", world, "setup: She offers no egg");
        }
        {
            //  (An egg of more cycles than there are.)
            World world = none;
            world.cycles = 200;
            check("an egg that does not hatch", world, "error: The egg in party slot 2 did not hatch");
        }
        for (EggHuntPlace place : {EggHuntPlace::DAY_CARE, EggHuntPlace::LAVARIDGE}){
            World world = none;
            world.place = place;
            world.unclear_numbers = 100;
            check("a number that is never read", world, "unclear");
        }
        if (!error.empty()){
            return error;
        }
        return true;
    }
};


}   //  namespace


void add_tests_EggHunt(UnitTestDatabase& database){
    database.add<Test_EggHunt>();
    database.add<Test_EggHuntEnds>();
}



}
}
}

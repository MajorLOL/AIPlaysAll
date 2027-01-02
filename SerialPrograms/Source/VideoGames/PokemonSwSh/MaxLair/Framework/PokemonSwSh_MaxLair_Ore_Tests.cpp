/*  Max Lair Dynite Ore Tests
 *
 *  AIPlaysAll: tests of when to stop and when to earn ore.
 *
 */

#include <algorithm>
#include <functional>
#include <random>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "VideoGames/PokemonSwSh/MaxLair/Framework/PokemonSwSh_MaxLair_Ore.h"
#include "PokemonSwSh_MaxLair_Ore_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{
namespace MaxLairInternal{
namespace{


using Decision = OreKeeper::Decision;


class Test_MaxLairOre : public UnitTest{
public:
    Test_MaxLairOre(std::string name, std::function<std::string()> function)
        : UnitTest("PokemonSwSh::MaxLairOre - " + name)
        , m_function(std::move(function))
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string error = m_function();
        return error.empty() ? UnitTestResult(true) : UnitTestResult(std::move(error));
    }
private:
    std::function<std::string()> m_function;
};


//  What the program did before there were options: stop when it reads less than 20.
std::string test_default(){
    OreKeeper ore;
    if (ore.on_ask_to_pay(379) != Decision::PAY){ return "379 did not pay"; }
    if (ore.on_ask_to_pay(20) != Decision::PAY){ return "20 did not pay"; }
    if (ore.earning()){ return "Earns ore by default"; }
    if (ore.on_ask_to_pay(19) != Decision::STOP){ return "19 did not stop"; }
    if (ore.on_ask_to_pay(0) != Decision::STOP){ return "0 did not stop"; }
    if (ore.earning()){ return "Earns ore by default"; }
    return "";
}
std::string test_keep(){
    OreLimits limits;
    limits.keep = 100;
    OreKeeper ore;
    ore.set_limits(limits);
    if (ore.on_ask_to_pay(110) != Decision::PAY){ return "110 did not pay"; }
    if (ore.on_ask_to_pay(109) != Decision::STOP){ return "109 did not stop"; }
    limits.keep = 0;
    ore.set_limits(limits);
    if (ore.on_ask_to_pay(10) != Decision::PAY){ return "10 did not pay"; }
    if (ore.on_ask_to_pay(9) != Decision::STOP){ return "9 did not stop"; }
    return "";
}
std::string test_unreadable(){
    OreKeeper ore;
    if (ore.on_ask_to_pay(-1) != Decision::UNREADABLE){ return "Pays without knowing the ore"; }
    if (ore.on_ask_to_pay(41) != Decision::PAY){ return "41 did not pay"; }
    //  From here on it can't read. It paid at most 10 each time.
    if (ore.on_ask_to_pay(-1) != Decision::PAY){ return "31 did not pay"; }
    if (ore.on_ask_to_pay(-1) != Decision::PAY){ return "21 did not pay"; }
    if (ore.on_ask_to_pay(-1) != Decision::STOP){ return "11 did not stop"; }
    return "";
}
std::string test_pay_always(){
    OreLimits limits;
    limits.pay_always = true;
    OreKeeper ore;
    ore.set_limits(limits);
    if (ore.on_ask_to_pay(-1) != Decision::PAY){ return "Does not pay without knowing the ore"; }
    if (!ore.last_seen().unknown){ return "Knows the ore without having read it"; }
    for (int16_t quantity : {(int16_t)40, (int16_t)6, (int16_t)0}){
        if (ore.on_ask_to_pay(quantity) != Decision::PAY){ return std::to_string(quantity) + " did not pay"; }
        if (ore.last_seen().quantity != quantity){ return "Forgot that there is " + std::to_string(quantity); }
    }
    return "";
}
std::string test_earning(){
    OreLimits limits;
    limits.earn_below = 50;
    limits.earn_until = 60;
    OreKeeper ore;
    ore.set_limits(limits);
    if (ore.on_ask_to_pay(50) != Decision::PAY || ore.earning()){ return "Earns ore at 50"; }
    if (ore.on_ask_to_pay(49) != Decision::PAY || !ore.earning()){ return "Does not earn ore at 49"; }
    //  39 is sure now.
    ore.on_adventure_finished(4);   //  45
    ore.on_adventure_finished(0);   //  45
    ore.on_adventure_finished(3);   //  48
    ore.on_adventure_finished(4);   //  54
    ore.on_adventure_finished(1);   //  55
    ore.on_adventure_finished(4);   //  61
    if (ore.earning()){ return "Still earns ore at 61"; }
    if (ore.on_ask_to_pay(55) != Decision::PAY || ore.earning()){ return "Earns ore at 55"; }
    if (ore.on_ask_to_pay(45) != Decision::PAY || !ore.earning()){ return "Does not earn ore at 45"; }
    if (ore.on_ask_to_pay(70) != Decision::PAY || ore.earning()){ return "Still earns ore at 70"; }
    return "";
}
std::string test_validity(){
    struct Case{
        uint16_t keep, below, until;
        bool ok;
    };
    for (const Case& item : {
        Case{10, 0, 1, true},
        Case{989, 0, 100, true},
        Case{10, 30, 31, true},
        Case{10, 29, 100, false},
        Case{10, 30, 30, false},
        Case{0, 20, 100, true},
        Case{500, 519, 999, false},
        Case{500, 520, 999, true},
    }){
        OreLimits limits;
        limits.keep = item.keep;
        limits.earn_below = item.below;
        limits.earn_until = item.until;
        if (limits.check_validity().empty() != item.ok){
            return "Wrong answer for " + std::to_string(item.keep) + "/" +
                std::to_string(item.below) + "/" + std::to_string(item.until);
        }
    }
    return "";
}


//  Play many adventures against a small model of the game's own rules:
//      - Leaving early is free twice, then 3 ore, and 1 more each time up to 10.
//      - Finishing starts that over and gives ore.
//  The ore must never get below the limit. With earning turned on, the program
//  must be able to go on forever.
struct GameResult{
    bool stopped = false;
    int lowest = 0;
    size_t adventures = 0;
    size_t resets = 0;
};
GameResult play(const OreLimits& limits, int ore, uint32_t seed, size_t adventures){
    std::mt19937 rng(seed);
    OreKeeper keeper;
    keeper.set_limits(limits);
    GameResult ret;
    ret.lowest = ore;
    size_t left_early = 0;
    bool seen_before = false;
    for (; ret.adventures < adventures; ret.adventures++){
        if (left_early >= 2){
            int fee = (int)std::min<size_t>(left_early + 1, MAX_ORE_FEE);
            //  Sometimes it can't be read. The first time it must be.
            int16_t seen = seen_before && rng() % 20 == 0 ? (int16_t)-1 : (int16_t)ore;
            seen_before = true;
            if (keeper.on_ask_to_pay(seen) != Decision::PAY){
                ret.stopped = true;
                return ret;
            }
            ore -= fee;
            ret.lowest = std::min(ret.lowest, ore);
        }
        size_t caught = std::min<size_t>(rng() % 6, 4);
        if (caught > 0 && !keeper.earning()){
            left_early++;
            ret.resets++;
            continue;
        }
        left_early = 0;
        ore = std::min(ore + (int)minimum_ore_reward(caught) + (int)(rng() % 3), 999);
        if (caught > 0){
            keeper.on_adventure_finished(caught);
        }
    }
    return ret;
}
std::string test_game(){
    for (uint32_t seed = 0; seed < 200; seed++){
        OreLimits limits;
        limits.keep = (uint16_t)(seed % 50);

        //  Losing on the first raid gives the fee a rest now and then. So this
        //  can go on for long, but not forever.
        GameResult result = play(limits, 300, seed, 100000);
        if (result.lowest < limits.keep){
            return "Went below the limit: " + std::to_string(result.lowest);
        }
        if (!result.stopped){
            return "Never stopped";
        }

        limits.earn_below = (uint16_t)(limits.keep + 20);
        limits.earn_until = (uint16_t)(limits.keep + 60);
        result = play(limits, 300, seed, 20000);
        if (result.lowest < limits.keep){
            return "Went below the limit while earning: " + std::to_string(result.lowest);
        }
        if (result.stopped){
            return "Stopped after " + std::to_string(result.adventures) + " adventures with earning";
        }
        if (result.resets < result.adventures / 4){
            return "Only " + std::to_string(result.resets) + " resets";
        }
    }
    return "";
}


}



void add_tests_MaxLairOre(UnitTestDatabase& database){
    database.add<Test_MaxLairOre>("default", test_default);
    database.add<Test_MaxLairOre>("keep", test_keep);
    database.add<Test_MaxLairOre>("unreadable", test_unreadable);
    database.add<Test_MaxLairOre>("pay always", test_pay_always);
    database.add<Test_MaxLairOre>("earning", test_earning);
    database.add<Test_MaxLairOre>("validity", test_validity);
    database.add<Test_MaxLairOre>("game", test_game);
}


}
}
}
}

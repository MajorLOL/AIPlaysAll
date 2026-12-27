/*  BDSP SID Search Tests
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The IDs come from a separate script that has the RNG and the formula of the ID on its own, and
 *  only ever goes forward: it starts 5000 numbers before STATE. They are not from a console.
 *
 */

#include <stddef.h>
#include <stdint.h>
#include <optional>
#include <set>
#include <string>
#include <vector>
#include <QTemporaryDir>
#include "Common/Cpp/Filesystem/FileIO.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "PokemonBDSP_SidSearch.h"
#include "PokemonBDSP_SidSearch_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using Pokemon::Xorshift128State;


namespace{


const Xorshift128State STATE(0xC9B47572, 0xA33E9DD3, 0x233B508B, 0x67023DE1);

struct KnownId{
    int64_t advances;
    uint32_t shown;
    uint32_t hidden;
    uint16_t tid;
    uint16_t sid;
};
const KnownId KNOWN_IDS[] = {
    {    0, 438358, 2373, 52118, 36215},
    {    1, 169902, 3673,  8174, 56048},
    {    2, 171891,  599, 41779,  9142},
    {  137, 470060,  430, 29612,  6568},
    {  999, 867533, 1586, 44365, 24213},
    { 6999, 583319, 4259,  5463, 64996},
    {   -1, 683809, 3875, 15841, 59138},
    {   -2, 573451, 2738, 20619, 41787},
    {   -3, 306195,  591, 40403,  9022},
    {   -4, 563314, 1236, 30066, 18868},
    {   -5, 988569,  714, 56345, 10909},
    {  -40, 157935, 1074, 22895, 16390},
    {-4999, 597170,  978, 13618, 14932},
};


class Test_KnownIds : public UnitTest{
public:
    Test_KnownIds()
        : UnitTest("PokemonBDSP::SidSearch - KnownIds")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        for (const KnownId& known : KNOWN_IDS){
            const std::string name = "The ID at " + std::to_string(known.advances) + ": ";
            const uint64_t distance = (uint64_t)(known.advances < 0 ? -known.advances : known.advances);

            const std::vector<SidMatch> matches = search_sids(STATE, {known.shown}, distance);
            if (matches.size() != 1){
                return name + std::to_string(matches.size()) + " matches instead of 1.";
            }
            const SidMatch& match = matches[0];
            if (match.advances != known.advances){
                return name + "found at " + std::to_string(match.advances) + ".";
            }
            if (match.id.shown() != known.shown || match.id.hidden() != known.hidden){
                return name + "the ID is " + std::to_string(match.id.full) + ".";
            }
            if (match.id.tid() != known.tid || match.id.sid() != known.sid){
                return name + "TID " + std::to_string(match.id.tid()) + ", SID " + std::to_string(match.id.sid()) + ".";
            }

            //  One less, and it is out of reach.
            if (distance > 0 && !search_sids(STATE, {known.shown}, distance - 1).empty()){
                return name + "found too near.";
            }
        }
        return true;
    }
};


class Test_NearestFirst : public UnitTest{
public:
    Test_NearestFirst()
        : UnitTest("PokemonBDSP::SidSearch - NearestFirst")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  Two IDs that show the same six digits.
        std::vector<SidMatch> matches = search_sids(STATE, {387626}, 6000);
        if (matches.size() != 2 || matches[0].advances != 531 || matches[1].advances != -4977){
            return "387626 must be found at 531 and then at -4977.";
        }
        if (matches[0].id.shown() != 387626 || matches[1].id.shown() != 387626 || matches[0].id.sid() == matches[1].id.sid()){
            return "387626 must be found as two different IDs.";
        }

        //  More numbers were on the screen, and only one of them is an ID.
        matches = search_sids(STATE, {123456, 470060, 999999}, 500);
        if (matches.size() != 1 || matches[0].advances != 137){
            return "470060 must be found between other numbers.";
        }
        if (!search_sids(STATE, {123456}, 500).empty() || !search_sids(STATE, {}, 500).empty()){
            return "Found an ID that is not there.";
        }
        return true;
    }
};


class Test_CoincidenceChance : public UnitTest{
public:
    Test_CoincidenceChance()
        : UnitTest("PokemonBDSP::SidSearch - CoincidenceChance")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        struct Case{
            int64_t advances;
            size_t ids;
            double low;
            double high;
        };
        for (const Case& item : {
            Case{     0, 1, 0.0000009, 0.0000011},
            Case{   200, 1, 0.000400,  0.000402},
            Case{  -200, 1, 0.000400,  0.000402},
            Case{   200, 3, 0.001200,  0.001204},
            Case{ 20000, 1, 0.0391,    0.0393},
        }){
            const double chance = sid_coincidence_chance(item.advances, item.ids);
            if (chance < item.low || chance > item.high){
                return "At " + std::to_string(item.advances) + ": " + std::to_string(chance);
            }
        }
        return true;
    }
};


class Test_SixDigitNumbers : public UnitTest{
public:
    Test_SixDigitNumbers()
        : UnitTest("PokemonBDSP::SidSearch - SixDigitNumbers")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        struct Case{
            const char* text;
            std::set<uint32_t> numbers;
        };
        const Case CASES[] = {
            {"", {}},
            {"ID No. 438358", {438358}},
            {"ID No.438358", {438358}},
            {"ID No.\n012345\nMoney\n3,000", {12345}},
            {"IDNo438358", {438358}},
            {"438358 170000\n438358", {438358, 170000}},
            //  Too short, too long, or with a mark in it.
            {"12345 1234567", {}},
            {"\xE2\x82\xBD" "1,234,567 12:34 11/19/2021", {}},
            //  The last characters of the text.
            {"x123456", {123456}},
            {"123456x", {123456}},
        };
        for (const Case& item : CASES){
            if (six_digit_numbers(item.text) != item.numbers){
                return std::string("Wrong numbers in: ") + item.text;
            }
        }
        if (shown_id_to_string(12345) != "012345" || shown_id_to_string(438358) != "438358"){
            return "An ID No. must have six digits.";
        }
        return true;
    }
};


class Test_ParseRngState : public UnitTest{
public:
    Test_ParseRngState()
        : UnitTest("PokemonBDSP::SidSearch - ParseRngState")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        for (const char* text : {
            "C9B47572A33E9DD3 233B508B67023DE1",
            //  As RngStateDisplay shows them.
            "C9B47572A33E9DD3 / 233B508B67023DE1",
            "[0xC9B47572, 0xA33E9DD3, 0x233B508B, 0x67023DE1]",
            "c9b47572 a33e9dd3 233b508b 67023de1",
            "0xc9b47572a33e9dd3\n0x233b508b67023de1\n",
            //  Lines of the log.
            "2026-12-26 14:24:57.123456 - [Switch] - PokeFinder seeds: C9B47572A33E9DD3 233B508B67023DE1",
            "2026-12-26 14:24:57.123456 - [Switch] - State: [0xC9B47572, 0xA33E9DD3, 0x233B508B, 0x67023DE1]",
            "State: [0xC9B47572, 0xA33E9DD3, 0x233B508B, 0x67023DE1]\nPokeFinder seeds: C9B47572A33E9DD3 233B508B67023DE1",
        }){
            const std::optional<Xorshift128State> state = parse_rng_state(text);
            if (!state || *state != STATE){
                return std::string("Not read: ") + text;
            }
        }

        //  Without the zeros in front.
        const std::optional<Xorshift128State> seeds = parse_rng_state("12 A33E9DD3");
        if (!seeds || *seeds != Xorshift128State(0, 0x12, 0, 0xA33E9DD3)){
            return "Seeds without zeros in front are not read.";
        }
        const std::optional<Xorshift128State> words = parse_rng_state("1, 2, 0xAB, 4");
        if (!words || *words != Xorshift128State(1, 2, 0xAB, 4)){
            return "Words without zeros in front are not read.";
        }

        for (const char* text : {
            "",
            "-",
            "C9B47572A33E9DD3",
            "C9B47572A33E9DD3 233B508B67023DE1 C9B47572A33E9DD3 233B508B67023DE1",
            "C9B47572A33E9DD3F 233B508B67023DE1",
            "C9B47572 A33E9DD3 233B508B",
            "0000000000000000 0000000000000000",
            "0 0 0 0",
            "no seed here",
        }){
            if (parse_rng_state(text)){
                return std::string("Read a state in: ") + text;
            }
        }
        return true;
    }
};


class Test_SavedIntroState : public UnitTest{
public:
    Test_SavedIntroState()
        : UnitTest("PokemonBDSP::SidSearch - SavedIntroState")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const QTemporaryDir folder;
        if (!folder.isValid()){
            return "Could not make a temporary folder.";
        }
        const std::string file = folder.filePath("PokemonBDSP-IntroSeed.json").toStdString();

        if (load_intro_state(file)){
            return "Read a state from a file that is not there.";
        }
        save_intro_state(file, {STATE, "2026-12-26 14:24:57"});
        const std::optional<SavedIntroState> saved = load_intro_state(file);
        if (!saved || saved->state != STATE || saved->found_at != "2026-12-26 14:24:57"){
            return "The state that was saved does not come back.";
        }

        //  Something else in that file.
        string_to_file(file, "{\"PokeFinderSeeds\": 12}");
        if (load_intro_state(file)){
            return "Read a state from a number.";
        }
        string_to_file(file, "not JSON");
        if (load_intro_state(file)){
            return "Read a state from a file that is not JSON.";
        }
        return true;
    }
};


}  //  namespace



void add_tests_SidSearch(UnitTestDatabase& database){
    database.add<Test_KnownIds>();
    database.add<Test_NearestFirst>();
    database.add<Test_CoincidenceChance>();
    database.add<Test_SixDigitNumbers>();
    database.add<Test_ParseRngState>();
    database.add<Test_SavedIntroState>();
}



}
}
}

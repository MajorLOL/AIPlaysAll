/*  Lottery Tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The numbers expected here come from another program (in Python), that does what the game does with the plain loops
 *  of the game.
 *
 */

#include <algorithm>
#include <string>
#include <vector>
#include "PokemonRSE_Lottery_Tests.h"
#include "PokemonRSE_LotteryCore.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


namespace{


class Test_LotteryDigits : public UnitTest{
public:
    Test_LotteryDigits()
        : UnitTest("PokemonRSE::Lottery - Digits")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        struct Case{
            uint16_t number;
            uint16_t trainer_id;
            int digits;
        };
        for (const Case& x : std::vector<Case>{
            {12345, 12345, 5}, {22345, 12345, 4}, {12745, 12345, 2}, {12346, 12345, 0}, {12335, 12345, 1},
            {42, 42, 5}, {10042, 42, 4}, {0, 0, 5}, {60000, 0, 4}, {65535, 65535, 5}, {1, 10001, 4},
        }){
            const int digits = lottery_digits(x.number, x.trainer_id);
            if (digits != x.digits){
                return std::to_string(x.number) + " with " + std::to_string(x.trainer_id) + ": " + std::to_string(digits) + " digits";
            }
        }
        if (lottery_text(42) != "00042" || lottery_text(0) != "00000" || lottery_text(65535) != "65535"){
            return "Wrong text of a number";
        }

        const std::vector<uint16_t> THREE{12345, 42, 60001};
        const LotteryTicket ticket = best_ticket(3342, THREE);
        if (ticket.digits != 2 || ticket.trainer_id != 42){
            return "Wrong ticket";
        }
        const std::vector<size_t> EXPECTED{1966, 198, 21, 3};
        const std::vector<size_t> EXPECTED2{655, 66, 7, 2};
        for (int digits = 2; digits <= 5; digits++){
            if (lottery_chance(THREE, digits) != EXPECTED[static_cast<size_t>(digits - 2)]){
                return "Wrong chance for " + std::to_string(digits) + " digits";
            }
            if (lottery_chance({12345, 2345}, digits) != EXPECTED2[static_cast<size_t>(digits - 2)]){
                return "Wrong chance for " + std::to_string(digits) + " digits, IDs that look alike";
            }
        }
        return true;
    }
};


class Test_LotteryNumbers : public UnitTest{
public:
    Test_LotteryNumbers()
        : UnitTest("PokemonRSE::Lottery - Numbers")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        struct Case{
            uint32_t advance;
            uint32_t days;
            uint16_t number;
        };
        for (const Case& x : std::vector<Case>{
            {0, 1, 12345}, {1, 1, 65247}, {1234, 1, 38269}, {1234, 2, 60530}, {5000, 7, 7560}, {30000, 1, 13614},
            {77777, 365, 6501},
        }){
            const uint16_t number = emerald_lottery_number(x.advance, x.days);
            if (number != x.number){
                return "Advance " + std::to_string(x.advance) + ", " + std::to_string(x.days) + " days: " + std::to_string(number);
            }
            const std::vector<uint32_t> back = lottery_advances(x.number, x.days, x.advance, x.advance + 100);
            if (back.empty() || back[0] != x.advance){
                return "Advance " + std::to_string(x.advance) + " is not found back";
            }
        }

        struct Moment{
            uint32_t advance;
            uint16_t number;
            int digits;
            uint16_t trainer_id;
        };
        const auto check = [](uint32_t days, int digits, const std::vector<Moment>& expected) -> std::string{
            const std::vector<LotteryMoment> found =
                find_lottery_moments({12345, 42, 60001}, days, digits, 1200, 200000, expected.size());
            if (found.size() != expected.size()){
                return "Found " + std::to_string(found.size()) + " moments";
            }
            for (size_t c = 0; c < expected.size(); c++){
                const LotteryMoment& x = found[c];
                const Moment& y = expected[c];
                if (x.advance != y.advance || x.number != y.number
                    || x.ticket.digits != y.digits || x.ticket.trainer_id != y.trainer_id
                ){
                    return "Moment " + std::to_string(c) + ": advance " + std::to_string(x.advance) + ", number "
                        + std::to_string(x.number);
                }
            }
            return "";
        };
        std::string error = check(1, 5, {{18625, 12345, 5, 12345}, {27354, 42, 5, 42}, {45425, 12345, 5, 12345}});
        if (error.empty()){
            error = check(3, 4, {{4341, 40001, 4, 60001}, {4586, 40001, 4, 60001}, {5944, 52345, 4, 12345}, {6073, 42, 5, 42}});
        }
        if (!error.empty()){
            return error;
        }
        //  The first and the last of the reach count too.
        if (find_lottery_moments({12345}, 1, 5, 0, 0, 10).size() != 1 || !find_lottery_moments({12345}, 1, 5, 1, 100, 10).empty()){
            return "The ends of the reach are wrong";
        }
        return true;
    }
};


class Test_LotteryFirst : public UnitTest{
public:
    Test_LotteryFirst()
        : UnitTest("PokemonRSE::Lottery - First number of a save")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        struct Case{
            bool emerald;
            uint16_t tid;
            uint16_t sid;
            FirstLotteryNumbers numbers;
        };
        for (const Case& x : std::vector<Case>{
            {true, 12345, 30900, {25206, 25206, 34508, 34508}},
            {true, 33007, 52385, {8832, 33079, 33079, 33079}},
            {true, 4, 5259, {46062, 28650, 28650, 28650}},
            //  Two phrases that are as trendy as each other.
            {true, 500, 64764, {36423, 36423, 16445, 16445}},
            {false, 6486, 5026, {47509, 58261, 58261, 22691}},
            {false, 1805, 38927, {14, 56880, 57836, 57836}},
            {false, 61256, 63883, {51394, 51394, 47643, 47643}},
        }){
            const std::vector<FirstLotteryNumbers> found = first_lottery_numbers(x.emerald, x.tid, x.sid);
            if (std::find(found.begin(), found.end(), x.numbers) == found.end()){
                return "Not found for Trainer ID " + std::to_string(x.tid);
            }
            if (found.size() > 8){
                return "Too many starts for Trainer ID " + std::to_string(x.tid);
            }
        }
        return true;
    }
};


class Test_LotteryIds : public UnitTest{
public:
    Test_LotteryIds()
        : UnitTest("PokemonRSE::Lottery - Trainer IDs")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::vector<uint16_t> ids;
        std::string error;
        if (!parse_lottery_ids(" 12345, 00042;65535\n12345 0", ids, error) || ids != std::vector<uint16_t>{12345, 42, 65535, 0}){
            return "A good list is not read";
        }
        for (const char* wrong : {"", " , ", "65536", "123456", "12a", "-5", "12.5", "000001"}){
            if (parse_lottery_ids(wrong, ids, error)){
                return std::string("This is read: \"") + wrong + "\"";
            }
            if (error.empty()){
                return std::string("Nothing is said about: \"") + wrong + "\"";
            }
        }
        return true;
    }
};


}   //  namespace


void add_tests_lottery(UnitTestDatabase& database){
    database.add<Test_LotteryDigits>();
    database.add<Test_LotteryNumbers>();
    database.add<Test_LotteryFirst>();
    database.add<Test_LotteryIds>();
}


}
}
}

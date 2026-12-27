/*  Lottery Core
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <array>
#include <utility>
#include "PokemonRSE_LotteryCore.h"
#include "PokemonRSE_RngCore.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


int lottery_digits(uint16_t number, uint16_t trainer_id){
    int ret = 0;
    while (ret < 5 && number % 10 == trainer_id % 10){
        number /= 10;
        trainer_id /= 10;
        ret++;
    }
    return ret;
}
std::string lottery_prize(int digits){
    switch (digits){
    case 2: return "PP Up";
    case 3: return "Exp. Share";
    case 4: return "Max Revive";
    case 5: return "Master Ball";
    default: return "";
    }
}
std::string lottery_text(uint16_t number){
    const std::string ret = std::to_string(number);
    return std::string(5 - ret.size(), '0') + ret;
}

LotteryTicket best_ticket(uint16_t number, const std::vector<uint16_t>& trainer_ids){
    LotteryTicket ret;
    for (const uint16_t id : trainer_ids){
        const int digits = lottery_digits(number, id);
        if (digits > ret.digits){
            ret = LotteryTicket{digits, id};
        }
    }
    return ret;
}
size_t lottery_chance(const std::vector<uint16_t>& trainer_ids, int digits){
    size_t ret = 0;
    for (uint32_t number = 0; number < 65536; number++){
        ret += best_ticket(static_cast<uint16_t>(number), trainer_ids).digits >= digits ? 1 : 0;
    }
    return ret;
}


uint16_t lottery_number(uint16_t random, uint32_t days){
    //  Its other 16 bits are thrown away in the end, and say nothing about these.
    uint32_t ret = random;
    for (uint32_t day = 0; day < days; day++){
        ret = (ret * 1103515245 + 12345) & 0xffff;
    }
    return static_cast<uint16_t>(ret);
}
uint16_t emerald_lottery_number(uint32_t advance, uint32_t days){
    return lottery_number(rng_output(rng_state(EMERALD_SEED, static_cast<uint64_t>(advance) + 1)), days);
}

namespace{

template <typename Use>
void all_lottery_numbers(uint32_t days, uint32_t first, uint32_t last, const Use& use){
    //  All days in one step: an old save has thousands of them.
    const uint32_t add = lottery_number(0, days);
    const uint32_t multiply = lottery_number(1, days) - add;
    uint32_t state = rng_state(EMERALD_SEED, first);
    for (uint64_t advance = first; advance <= last; advance++){
        state = rng_next(state);
        if (!use(static_cast<uint32_t>(advance), static_cast<uint16_t>(rng_output(state) * multiply + add))){
            return;
        }
    }
}

}   //  namespace

std::vector<LotteryMoment> find_lottery_moments(
    const std::vector<uint16_t>& trainer_ids, uint32_t days, int min_digits,
    uint32_t first, uint32_t last, size_t max_results
){
    std::vector<LotteryMoment> ret;
    all_lottery_numbers(days, first, last, [&](uint32_t advance, uint16_t number){
        const LotteryTicket ticket = best_ticket(number, trainer_ids);
        if (ticket.digits >= min_digits){
            ret.emplace_back(LotteryMoment{advance, number, ticket});
        }
        return ret.size() < max_results;
    });
    return ret;
}
std::vector<uint32_t> lottery_advances(uint16_t number, uint32_t days, uint32_t first, uint32_t last){
    std::vector<uint32_t> ret;
    all_lottery_numbers(days, first, last, [&](uint32_t advance, uint16_t other){
        if (number == other){
            ret.emplace_back(advance);
        }
        return true;
    });
    return ret;
}



namespace{

//  Between the IDs and the lottery a new game makes the five trendy phrases of Dewford, and sorts them.
uint16_t number_after_trends(RngStream random){
    //  How trendy, and how trendy it can get.
    std::array<std::pair<int, int>, 5> trends;
    for (std::pair<int, int>& trend : trends){
        random.skip(4);     //  First word, which list for the second word, second word, on its way up or down.
        int most = random.next() % 98;
        if (most > 50){
            most = random.next() % 98;
            if (most > 80){
                most = random.next() % 98;
            }
        }
        trend.first = random.next() % (most + 1) + 30;
        trend.second = most + 30;
        random.skip(1);
    }
    for (size_t i = 0; i < trends.size(); i++){
        for (size_t j = i + 1; j < trends.size(); j++){
            if (trends[j] > trends[i] || (trends[j] == trends[i] && (random.next() & 1) != 0)){
                std::swap(trends[i], trends[j]);
            }
        }
    }
    return random.next();
}

}   //  namespace

std::vector<FirstLotteryNumbers> first_lottery_numbers(bool emerald, uint16_t tid, uint16_t sid){
    //  Where the generator is after the IDs.
    std::vector<uint32_t> states;
    if (emerald){
        //  The Trainer ID is the seed. The Secret ID comes after the rest of the introduction: ten minutes at most.
        uint32_t state = tid;
        for (int c = 0; c < 36000; c++){
            state = rng_next(state);
            if (rng_output(state) == sid){
                states.emplace_back(state);
            }
        }
    }else{
        //  Right after each other, the Secret ID first.
        for (uint32_t low = 0; low < 65536; low++){
            const uint32_t state = rng_next((static_cast<uint32_t>(sid) << 16) | low);
            if (rng_output(state) == tid){
                states.emplace_back(state);
            }
        }
    }

    std::vector<FirstLotteryNumbers> ret;
    for (const uint32_t state : states){
        FirstLotteryNumbers numbers{};
        for (size_t pictures = 0; pictures < numbers.size(); pictures++){
            numbers[pictures] = number_after_trends(RngStream(rng_skip(state, static_cast<int64_t>(pictures))));
        }
        ret.emplace_back(numbers);
    }
    return ret;
}



bool parse_lottery_ids(const std::string& text, std::vector<uint16_t>& ids, std::string& error){
    ids.clear();
    size_t at = 0;
    while (at < text.size()){
        if (text.find_first_of(",; \t\r\n", at) == at){
            at++;
            continue;
        }
        const size_t end = std::min(text.find_first_of(",; \t\r\n", at), text.size());
        const std::string word = text.substr(at, end - at);
        at = end;
        uint32_t id = 0;
        bool good = word.size() <= 5;
        for (const char c : word){
            good = good && c >= '0' && c <= '9';
            id = good ? id * 10 + static_cast<uint32_t>(c - '0') : 0;
        }
        if (!good || id > 65535){
            error = "\"" + word + "\" is not a Trainer ID. It is a number from 00000 to 65535. Put commas between them.";
            return false;
        }
        if (std::find(ids.begin(), ids.end(), static_cast<uint16_t>(id)) == ids.end()){
            ids.emplace_back(static_cast<uint16_t>(id));
        }
    }
    if (ids.empty()){
        error = "Write at least one Trainer ID, for example 12345.";
        return false;
    }
    return true;
}


}
}
}

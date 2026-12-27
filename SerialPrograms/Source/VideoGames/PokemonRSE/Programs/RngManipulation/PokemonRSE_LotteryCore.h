/*  Lottery Core
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The lottery of Lilycove's Department Store in Ruby, Sapphire and Emerald, only calculated. The rules come from the
 *  decompiled games (pret/pokeemerald and pret/pokeruby: lottery_corner.c, clock.c, new_game.c, dewford_trend.c),
 *  written anew here.
 *
 *  The number is 0 to 65535. The game takes a new one when it sees that the day has changed: a fresh Random(), put
 *  through a second generator once for each day that has passed. Nothing in the save says beforehand what it will be.
 *  A save that is loaded on a later day takes it while it loads, in every load again until the player saves.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_LotteryCore_H
#define PokemonAutomation_PokemonRSE_LotteryCore_H

#include <stddef.h>
#include <stdint.h>
#include <array>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


//  How many digits are the same, counted from the last one, up to the first that differs. 0 to 5.
int lottery_digits(uint16_t number, uint16_t trainer_id);
//  "Master Ball". Nothing for less than two digits.
std::string lottery_prize(int digits);
//  With five digits: "00123".
std::string lottery_text(uint16_t number);

struct LotteryTicket{
    int digits = 0;
    uint16_t trainer_id = 0;
};
//  The game looks for the Pokemon with the most digits.
LotteryTicket best_ticket(uint16_t number, const std::vector<uint16_t>& trainer_ids);

//  Of the 65536 numbers there are, how many give this many digits or more.
size_t lottery_chance(const std::vector<uint16_t>& trainer_ids, int digits);


//  The number after "days" days, from what Random() gave.
uint16_t lottery_number(uint16_t random, uint32_t days);

//  Emerald, which starts at the same place after every reset: the number when "advance" random numbers were taken
//  before it.
uint16_t emerald_lottery_number(uint32_t advance, uint32_t days);

struct LotteryMoment{
    uint32_t advance = 0;
    uint16_t number = 0;
    LotteryTicket ticket;
};
//  From "first" to "last", the soonest first.
std::vector<LotteryMoment> find_lottery_moments(
    const std::vector<uint16_t>& trainer_ids, uint32_t days, int min_digits,
    uint32_t first, uint32_t last, size_t max_results
);
//  All advances from "first" to "last" that give this number.
std::vector<uint32_t> lottery_advances(uint16_t number, uint32_t days, uint32_t first, uint32_t last);


//  The number that a new save starts with, until the first new day. It is drawn a moment after the IDs, and the game
//  takes one random number for each picture in between: for 0, 1, 2 and 3 pictures.
using FirstLotteryNumbers = std::array<uint16_t, 4>;
//  More than one when more than one start fits these IDs, none when no save has them.
std::vector<FirstLotteryNumbers> first_lottery_numbers(bool emerald, uint16_t tid, uint16_t sid);


//  "12345, 00042". False: "error" says what is wrong.
bool parse_lottery_ids(const std::string& text, std::vector<uint16_t>& ids, std::string& error);


}
}
}
#endif

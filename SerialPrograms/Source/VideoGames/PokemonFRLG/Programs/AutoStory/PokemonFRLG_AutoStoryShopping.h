/*  Pokemon FRLG AutoStory Shopping
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  What a Poke Mart purchase of the story costs and how many to buy: the
 *  price of each item the story buys (pokefirered src/data/items.json), the
 *  count the money and the bag allow, and the presses on "How many would
 *  you like?" that set it in one purchase. No pictures and no controller:
 *  story_buy() reads the money, these decide.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_AutoStoryShopping_H
#define PokemonAutomation_PokemonFRLG_AutoStoryShopping_H

#include <cstddef>
#include <string>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


//  The most one purchase can be (shop.c Task_BuyHowManyDialogueInit).
constexpr int MART_MOST_PER_PURCHASE = 99;
//  The most of one item the bag holds (item.c AddBagItem).
constexpr int BAG_MOST_OF_ONE = 999;

//  The price of the item that `what` names: a step's label ("BuyMaxPotions",
//  "BuyXSpecial") or an item's name ("THUNDER STONE"). 0 if not known: then
//  the purchase goes as before, without the money.
int mart_price(const std::string& what);

//  The most "How many would you like?" goes up to with `money`: money /
//  price, 99 at most. 0: not even one (the clerk says "You don't have enough
//  money.").
int mart_most(size_t money, int price);

//  How many to buy in one purchase: `wanted` (0 or less: as many as the
//  money allows), no more than the money allows, and no more than the bag
//  has room for when `in_bag` (how many of it the bag has) is known (0 or
//  more).
int mart_count(size_t money, int price, int wanted, int in_bag = -1);

//  The money there is to spend when `keep` of it stays for something else.
//  `at_least`: this much may be spent all the same, as far as there is money.
size_t mart_money_above(size_t money, int keep, int at_least = 0);

//  "As many balls as the money allows, but keep some of it": this many balls
//  come before what is kept. Without the healing items a League is lost and
//  tried again; without balls the story ends: the POKeDEX (C15_01_ENOUGH), and
//  ZAPDOS and ARTICUNO after 25 tries (ULTRA BALLs, so 36000 comes first there).
constexpr int MART_BALLS_BEFORE_KEPT = 30;

//  The presses ('U' up, 'D' down, 'R' right, 'L' left) that take the
//  quantity from 1 to `target`, the most being `most`; empty for 1. The
//  game (menu_helpers.c AdjustQuantityAccordingToDPadInput): UP +1, past
//  the most round to 1; DOWN -1, below 1 round to the most; RIGHT +10,
//  stopping at the most; LEFT -10, stopping at 1.
//  The fewest presses that never go round or stop at an end, so that the money
//  read wrong never buys more than `target`: read too high (a most lower than
//  `most`) ends below it, read too low still ends at it.
//  `all_the_money`: as many as the money allows are wanted. Then, with
//  `target` the most: one DOWN, which the game takes to the most whatever the
//  money is. Never for a wanted number: 5 POKE BALLs with 1087 read and about
//  8700 there were about 43 (a tester's Spanish FireRed, 28 Dec 2026).
std::string mart_quantity_presses(int target, int most, bool all_the_money);

//  Where `presses` take the quantity from 1, the most being `most`.
int mart_quantity_after(const std::string& presses, int most);

//  How many a purchase bought, from the money before and after it; -1 if
//  the two don't fit a purchase of 0 to `asked` at `price`.
int mart_bought(size_t before, size_t after, int price, int asked);

//  How many to buy in a second purchase, after one that was to buy `asked`
//  and bought `bought` (as mart_bought() gives it): the rest, as far as the
//  `money` that is left allows. 0 if all were bought, or if it isn't known.
int mart_missing(size_t money, int price, int asked, int bought);


//  Registers the unit tests of the above.
void add_tests_AutoStoryShopping(UnitTestDatabase& database);


} // namespace PokemonFRLG
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif

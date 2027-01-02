/*  Donut Making
 *
 *  From: https://github.com/PokemonAutomation/
 *        https://github.com/MajorLOL/AIPlaysAll
 *
 *  Donuts at Ansha in Hotel Z as a step of a bigger program. The way to her, her
 *  menu and the wait for the donut come out of Pokemon Automation's Donut Maker,
 *  which uses them from here. New are the choice of the berries, the special
 *  donuts of the story and make_donuts(), which puts it all together.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_DonutMaking_H
#define PokemonAutomation_PokemonLZA_DonutMaking_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>
#include "CommonFramework/Language.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"

namespace PokemonAutomation{
    class ImageViewRGB32;
    class Logger;
namespace NintendoSwitch{
namespace PokemonLZA{


//
//  The berries and what a donut gets from them
//

//  In the order of the game: sweet, spicy, sour, bitter, fresh.
using DonutFlavors = std::array<uint16_t, 5>;

struct DonutBerry{
    const char* slug;
    DonutFlavors flavors;
    uint16_t level_boost;
    uint16_t calories;
    //  What one is worth: a regular berry its price in 100 P$. A Hyper Berry, which
    //  is not for sale, costs more, and a strong one more for each of its points.
    uint16_t cost;
};

//  All 66, in the order of DONUT_BERRIES_SLUGS().
const std::vector<DonutBerry>& DONUT_BERRY_TABLE();
//  nullptr for a name that is not a berry.
const DonutBerry* find_donut_berry(const std::string& slug);

//  {slug, how many}
using DonutBerryList = std::map<std::string, uint8_t>;
using DonutBerryBag = std::map<std::string, uint16_t>;

constexpr uint8_t MIN_DONUT_BERRIES = 3;
//  With Hyperspace Butter. The story starts with 3 and gives one more at a time.
constexpr uint8_t MAX_DONUT_BERRIES = 8;

struct DonutValues{
    DonutFlavors flavors{};
    uint16_t flavor_score = 0;
    uint8_t stars = 0;
    uint16_t level_boost = 0;
    uint16_t calories = 0;
};

//  The flavor score that `stars` (0 to 5) take.
uint16_t flavor_score_for_stars(uint8_t stars);
//  Unknown berries count for nothing.
DonutValues donut_values(const DonutBerryList& berries);


//
//  The special donuts of the story
//

//  In the order of Ansha's menu, from the top.
enum class SpecialDonut{
    BAD_DREAMS,     //  Bad Dreams Cruller (Darkrai)
    OMEGA,          //  Omega Old-Fashioned Donut (Groudon)
    ALPHA,          //  Alpha Old-Fashioned Donut (Kyogre)
    DELTA,          //  Delta Old-Fashioned Donut (Rayquaza)
};
constexpr std::array<SpecialDonut, 4> SPECIAL_DONUTS{
    SpecialDonut::BAD_DREAMS, SpecialDonut::OMEGA, SpecialDonut::ALPHA, SpecialDonut::DELTA,
};

struct SpecialDonutInfo{
    std::string name;
    //  More of a flavor is fine.
    DonutFlavors least;
    //  Known to do, of 8 berries.
    std::vector<DonutBerryList> recipes;
};
const SpecialDonutInfo& special_donut_info(SpecialDonut donut);


//
//  Which berries to use
//

struct DonutWish{
    //  How many berries the story allows by now.
    uint8_t max_berries = MIN_DONUT_BERRIES;
    //  At least so much.
    uint8_t stars = 0;
    uint16_t level_boost = 0;
    uint16_t calories = 0;
    //  When the bag can't give that: the most stars that it can. Rather a weaker
    //  one than one with berries of `keep_for`.
    bool weaker_is_fine = false;
    //  This one instead, which takes its own flavors on top of the above.
    std::optional<SpecialDonut> special;
    //  Later donuts, the first one first. Their berries are only used when there
    //  is no other way, and then as few as possible.
    std::vector<SpecialDonut> keep_for;
};

//  The cheapest berries that do; of equally cheap ones those with the most
//  calories. None when the bag has no such berries.
std::optional<DonutBerryList> choose_donut_berries(const DonutBerryBag& bag, const DonutWish& wish);


//
//  What the screen tells
//

//  Settles what the reader took the rows of the berry list for: the list has the
//  order of DONUT_BERRIES_SLUGS(), so what breaks it is a misread row. The result
//  has an empty name for a row that stays unknown.
std::vector<std::string> settle_berry_rows(const std::vector<std::set<std::string>>& rows);

//  The "x52" at the berry of a row (0 to 7) of the berry list.
std::optional<uint16_t> read_berry_count(Logger& logger, const ImageViewRGB32& screen, size_t row);

//  The whole berry list, page by page from its top until it is there again.
//  `read_page`: the berries on the screen; those in `known` need no new count.
//  `wait`: for a picture that comes late.
DonutBerryBag read_berry_pages(
    const std::function<DonutBerryBag(const DonutBerryBag& known)>& read_page,
    const std::function<void()>& next_page,
    const std::function<void()>& wait
);

//  How many berries are in the order, next to the berry list.
uint8_t read_order_size(const ImageViewRGB32& screen);

//  The card of the "New Donut!" screen.
uint8_t read_new_donut_stars(const ImageViewRGB32& screen);
std::optional<uint16_t> read_new_donut_level_boost(Logger& logger, const ImageViewRGB32& screen);
std::optional<uint16_t> read_new_donut_calories(Logger& logger, const ImageViewRGB32& screen);


//
//  Ansha's small menu
//

//  Its rows are counted from the ordinary donut (0) up; the special donuts stand
//  above it, with the cursor on the top one at first.
enum class AnshaMenuMove{
    PRESS_A,
    GO_UP,
    GO_DOWN,
    //  The special donut is not in the menu.
    NOT_OFFERED,
};
//  `top`: the highest row that the cursor was seen on. `tried_up`: it was sent up
//  from the ordinary donut already.
AnshaMenuMove ansha_menu_move(std::optional<SpecialDonut> special, size_t row, size_t top, bool tried_up);


//
//  The steps at Ansha
//

enum class DonutEnd{
    MADE,
    //  The bag has no berries for it.
    NOT_ENOUGH_BERRIES,
    HOTEL_NOT_REACHED,
    ANSHA_NOT_FOUND,
    //  The special donut is not in Ansha's menu: too early in the story, or made already.
    RECIPE_NOT_OFFERED,
    MENU_NOT_UNDERSTOOD,
};

struct DonutProblem{
    DonutEnd end;
    std::string message;
};

//  These return what went wrong, and nothing when all went well. Like the other
//  routines they can throw an OperationFailedException as well.

//  Flies to Hotel Z, goes in and stops in front of Ansha. A flight that fails
//  leaves the map open. `clear_filters`: sets the list of travel spots to show all.
[[nodiscard]] std::optional<DonutProblem> walk_to_ansha(
    ConsoleHandle& console, ProControllerContext& context,
    Language language,
    bool clear_filters = false
);

//  In front of Ansha: talks to her until the berry list shows.
[[nodiscard]] std::optional<DonutProblem> open_berry_menu(
    ConsoleHandle& console, ProControllerContext& context,
    std::optional<SpecialDonut> special = std::nullopt
);

//  After the order is sent: until the card of the donut shows, with its powers.
[[nodiscard]] std::optional<DonutProblem> wait_for_new_donut(ConsoleHandle& console, ProControllerContext& context);

//  Out of any menu or talk, with B.
[[nodiscard]] std::optional<DonutProblem> leave_to_overworld(ConsoleHandle& console, ProControllerContext& context);


//
//  All of it
//

struct DonutOrder{
    DonutWish wish;
    //  When not empty: these berries, whatever the wish says about them. Names of
    //  DONUT_BERRIES_SLUGS(), 3 to 8 berries.
    DonutBerryList berries;
    size_t amount = 1;
};

struct MadeDonut{
    DonutBerryList berries;
    //  Worked out from the berries.
    DonutValues values;
    //  As on the card of the donut.
    uint8_t stars = 0;
    std::optional<uint16_t> level_boost;
    std::optional<uint16_t> calories;
};

struct DonutRun{
    //  Of the last donut; the ones before it are in `donuts`.
    DonutEnd end = DonutEnd::MADE;
    std::string message;
    std::vector<MadeDonut> donuts;
    //  What is left in the bag, when it was read. A number that was not readable
    //  counts as 1.
    std::optional<DonutBerryBag> bag;
    //  The player can walk again. If not, a talk or a scene is still on the screen.
    bool in_overworld = true;
};

//  From anywhere in the city where the map offers fast travel: to Ansha, and then
//  one donut after the other. Ends in front of her. What can go wrong in the game
//  comes back in DonutRun, not as an exception.
DonutRun make_donuts(
    ConsoleHandle& console, ProControllerContext& context,
    Language language,
    const DonutOrder& order
);


//  The same with the game apart from it. An OperationFailedException of a hook
//  counts as its problem.
struct DonutHooks{
    std::function<std::optional<DonutProblem>(bool clear_filters)> walk_to_ansha;
    //  The prompt of somebody to talk to shows.
    std::function<bool()> sees_button_A;
    std::function<std::optional<DonutProblem>(std::optional<SpecialDonut> special)> open_berry_menu;
    std::function<DonutBerryBag()> read_bag;
    //  A message when one is not in the list.
    std::function<std::optional<std::string>(const DonutBerryList& berries)> add_berries;
    std::function<uint8_t()> order_size;
    //  Until the card of the donut shows.
    std::function<std::optional<DonutProblem>()> send_order;
    //  Fills in what the card says.
    std::function<void(MadeDonut& donut)> read_donut;
    std::function<std::optional<DonutProblem>()> leave;
    std::function<void(const std::string& message)> log;
};
DonutRun make_donuts(const DonutHooks& hooks, const DonutOrder& order);




}
}
}
#endif

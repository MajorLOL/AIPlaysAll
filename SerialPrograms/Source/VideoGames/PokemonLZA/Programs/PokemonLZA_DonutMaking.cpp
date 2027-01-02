/*  Donut Making
 *
 *  From: https://github.com/PokemonAutomation/
 *        https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <chrono>
#include <format>
#include <iterator>
#include <map>
#include <memory>
#include <numeric>
#include <utility>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/Images/BinaryImage_FilterRgb32.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"
#include "CommonTools/OCR/OCR_NumberReader.h"
#include "Kernels/Waterfill/Kernels_Waterfill_Session.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "VideoGames/PokemonLZA/Inference/Donuts/PokemonLZA_DonutBerriesDetector.h"
#include "VideoGames/PokemonLZA/Inference/Donuts/PokemonLZA_FlavorPowerScreenDetector.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_ButtonDetector.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_DialogDetector.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_OverworldPartySelectionDetector.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_PixelShares.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_SelectionArrowDetector.h"
#include "VideoGames/PokemonLZA/Resources/PokemonLZA_Locations.h"
#include "PokemonLZA_BasicNavigation.h"
#include "PokemonLZA_DonutBerrySession.h"
#include "PokemonLZA_DonutMaking.h"
#include "PokemonLZA_FastTravelNavigation.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;


//
//  The berries and what a donut gets from them
//

//  The flavors, level boosts and calories are from
//  https://serebii.net/legendsz-a/anshasdonuts.shtml
const std::vector<DonutBerry>& DONUT_BERRY_TABLE(){
    static const std::vector<DonutBerry> TABLE{
        //                       Sw  Sp  So  Bi  Fr   Lv  Cal  cost
        {"cheri-berry",         { 0, 10,  0,  0,  0},  1,  60,  1},
        {"chesto-berry",        { 0,  0,  0,  0, 10},  1,  60,  1},
        {"pecha-berry",         {10,  0,  0,  0,  0},  1,  60,  1},
        {"rawst-berry",         { 0,  0,  0, 10,  0},  1,  60,  1},
        {"aspear-berry",        { 0,  0, 10,  0,  0},  1,  60,  1},
        {"oran-berry",          { 0,  5,  5,  5,  5},  1,  60,  1},
        {"persim-berry",        { 5,  5,  5,  0,  5},  1,  60,  1},
        {"lum-berry",           { 5,  5,  0,  5,  5},  2,  65,  6},
        {"sitrus-berry",        { 5,  0,  5,  5,  5},  2,  65,  4},
        {"pomeg-berry",         {10, 10,  0, 10,  0},  2,  65,  2},
        {"kelpsy-berry",        { 0,  0, 10, 10, 10},  2,  65,  2},
        {"qualot-berry",        {10, 10, 10,  0,  0},  2,  65,  2},
        {"hondew-berry",        { 0, 10,  0, 10, 10},  2,  65,  2},
        {"grepa-berry",         {10,  0, 10,  0, 10},  2,  65,  2},
        {"tamato-berry",        { 0, 15,  0,  0, 10},  2,  65,  2},
        {"occa-berry",          {10, 15,  0,  0,  0},  3,  70,  2},
        {"passho-berry",        { 0,  0,  0, 10, 15},  3,  70,  2},
        {"wacan-berry",         {15,  0, 10,  0,  0},  3,  70,  2},
        {"rindo-berry",         { 0, 10,  0, 15,  0},  3,  70,  2},
        {"yache-berry",         { 0,  0, 15,  0, 10},  3,  70,  2},
        {"chople-berry",        { 0, 15,  0, 10,  0},  3,  70,  2},
        {"kebia-berry",         { 0,  0, 10,  0, 15},  3,  70,  2},
        {"shuca-berry",         {15, 10,  0,  0,  0},  3,  70,  2},
        {"coba-berry",          { 0,  0,  0, 15, 10},  3,  70,  2},
        {"payapa-berry",        {10,  0, 15,  0,  0},  3,  70,  2},
        {"tanga-berry",         { 0, 20, 10,  0,  0},  3,  70,  2},
        {"charti-berry",        { 0, 10,  0,  0, 20},  3,  70,  2},
        {"kasib-berry",         {20,  0,  0,  0, 10},  3,  70,  2},
        {"haban-berry",         {10,  0,  0, 20,  0},  3,  70,  2},
        {"colbur-berry",        { 0,  0, 20, 10,  0},  3,  70,  2},
        {"babiri-berry",        { 0, 25,  0,  0, 10},  3,  70,  2},
        {"chilan-berry",        {10,  0,  0,  0, 25},  3,  70,  2},
        {"roseli-berry",        {25,  0,  0, 10,  0},  3,  70,  2},
        {"hyper-cheri-berry",   { 0, 40,  0,  0,  0},  5,  80,  8},
        {"hyper-chesto-berry",  { 0,  0,  0,  0, 40},  3, 100,  8},
        {"hyper-pecha-berry",   {40,  0,  0,  0,  0},  2, 100,  8},
        {"hyper-rawst-berry",   { 0,  0,  0, 40,  0},  3, 110,  8},
        {"hyper-aspear-berry",  { 0,  0, 40,  0,  0},  4,  90,  8},
        {"hyper-oran-berry",    {10, 20, 15, 15,  0},  6,  90, 14},
        {"hyper-persim-berry",  { 0, 15, 15, 10, 20},  4, 110, 14},
        {"hyper-lum-berry",     {20, 15, 10,  0, 15},  3, 110, 14},
        {"hyper-sitrus-berry",  {15, 10,  0, 20, 15},  4, 120, 14},
        {"hyper-pomeg-berry",   {30, 35,  0,  0,  5},  7, 140, 18},
        {"hyper-kelpsy-berry",  { 5,  0,  0, 30, 35},  5, 160, 18},
        {"hyper-qualot-berry",  {35,  0, 30,  5,  0},  4, 160, 18},
        {"hyper-hondew-berry",  { 0,  5, 35,  0, 30},  6, 150, 18},
        {"hyper-grepa-berry",   { 0, 60, 25,  0,  5},  8, 140, 26},
        {"hyper-tamato-berry",  { 5, 25,  0,  0, 60},  6, 180, 26},
        {"hyper-occa-berry",    {60,  0,  0,  5, 25},  5, 180, 26},
        {"hyper-passho-berry",  {25,  0,  5, 60,  0},  6, 200, 26},
        {"hyper-wacan-berry",   { 0,  5, 60, 25,  0},  7, 160, 26},
        {"hyper-rindo-berry",   {15, 55,  0,  5, 25},  9, 210, 32},
        {"hyper-yache-berry",   {25,  0,  5, 15, 55},  7, 250, 32},
        {"hyper-chople-berry",  {55,  5, 15, 25,  0},  6, 250, 32},
        {"hyper-kebia-berry",   { 0, 15, 25, 55,  5},  7, 270, 32},
        {"hyper-shuca-berry",   { 5, 25, 55,  0, 15},  8, 230, 32},
        {"hyper-coba-berry",    {10, 95,  0, 10,  5}, 10, 240, 45},
        {"hyper-payapa-berry",  { 5,  0, 10, 10, 95},  8, 300, 45},
        {"hyper-tanga-berry",   {95, 10, 10,  5,  0},  7, 300, 45},
        {"hyper-charti-berry",  { 0, 10,  5, 95, 10},  8, 330, 45},
        {"hyper-kasib-berry",   {10,  5, 95,  0, 10},  9, 270, 45},
        {"hyper-haban-berry",   {85,  0,  0,  0, 65},  8, 370, 70},
        {"hyper-colbur-berry",  { 0,  0, 65,  0, 85},  9, 370, 70},
        {"hyper-babiri-berry",  { 0,  0, 65, 85,  0},  9, 400, 70},
        {"hyper-chilan-berry",  { 0, 85,  0, 65,  0},  9, 370, 70},
        {"hyper-roseli-berry",  { 0, 65, 85,  0,  0}, 10, 340, 70},
    };
    return TABLE;
}

const DonutBerry* find_donut_berry(const std::string& slug){
    static const std::map<std::string, const DonutBerry*> BY_SLUG = []{
        std::map<std::string, const DonutBerry*> ret;
        for (const DonutBerry& berry : DONUT_BERRY_TABLE()){
            ret.emplace(berry.slug, &berry);
        }
        return ret;
    }();
    const auto iter = BY_SLUG.find(slug);
    return iter == BY_SLUG.end() ? nullptr : iter->second;
}

namespace{

//  The third and fourth also fit how far the next star is filled in the pictures
//  of the berry list (scores of 300, 400, 490 and 500).
constexpr std::array<uint16_t, 6> STAR_SCORES{0, 120, 240, 350, 700, 960};

uint16_t flavor_score(const DonutFlavors& flavors){
    return std::accumulate(flavors.begin(), flavors.end(), uint16_t(0), [](uint16_t sum, uint16_t x){
        return static_cast<uint16_t>(sum + x);
    });
}

size_t place_in_list(const DonutBerry& berry){
    return static_cast<size_t>(&berry - DONUT_BERRY_TABLE().data());
}

size_t berries_in(const DonutBerryList& berries){
    size_t ret = 0;
    for (const auto& [slug, count] : berries){
        ret += count;
    }
    return ret;
}

}  // namespace

uint16_t flavor_score_for_stars(uint8_t stars){
    return STAR_SCORES[std::min<size_t>(stars, STAR_SCORES.size() - 1)];
}

DonutValues donut_values(const DonutBerryList& berries){
    DonutValues ret;
    uint32_t level_boost = 0;
    uint32_t calories = 0;
    for (const auto& [slug, count] : berries){
        const DonutBerry* berry = find_donut_berry(slug);
        if (berry == nullptr){
            continue;
        }
        for (size_t c = 0; c < ret.flavors.size(); c++){
            ret.flavors[c] = static_cast<uint16_t>(ret.flavors[c] + count * berry->flavors[c]);
        }
        level_boost += count * berry->level_boost;
        calories += count * berry->calories;
    }
    ret.flavor_score = flavor_score(ret.flavors);
    while (ret.stars < 5 && ret.flavor_score >= STAR_SCORES[ret.stars + 1]){
        ret.stars++;
    }
    //  10% more for each star, rounded down.
    ret.level_boost = static_cast<uint16_t>(level_boost * (10 + ret.stars) / 10);
    ret.calories = static_cast<uint16_t>(calories * (10 + ret.stars) / 10);
    return ret;
}


//
//  The special donuts of the story
//

const SpecialDonutInfo& special_donut_info(SpecialDonut donut){
    static const std::map<SpecialDonut, SpecialDonutInfo> DONUTS{
        {SpecialDonut::BAD_DREAMS, {
            "Bad Dreams Cruller", {310, 100, 310, 40, 40}, {
                {
                    {"hyper-kasib-berry", 3}, {"hyper-tanga-berry", 1}, {"hyper-coba-berry", 1},
                    {"hyper-chople-berry", 1}, {"hyper-occa-berry", 2},
                },
                {
                    {"hyper-tanga-berry", 2}, {"hyper-kasib-berry", 1}, {"hyper-chople-berry", 2},
                    {"hyper-shuca-berry", 3},
                },
            },
        }},
        {SpecialDonut::OMEGA, {
            "Omega Old-Fashioned Donut", {260, 160, 160, 20, 260}, {
                {
                    {"hyper-colbur-berry", 1}, {"hyper-haban-berry", 1}, {"hyper-kasib-berry", 1},
                    {"hyper-tanga-berry", 1}, {"hyper-coba-berry", 1}, {"hyper-rindo-berry", 1},
                    {"hyper-yache-berry", 2},
                },
                {
                    {"hyper-haban-berry", 2}, {"hyper-tamato-berry", 1}, {"hyper-rindo-berry", 1},
                    {"hyper-chople-berry", 1}, {"hyper-shuca-berry", 3},
                },
            },
        }},
        {SpecialDonut::ALPHA, {
            "Alpha Old-Fashioned Donut", {50, 50, 210, 180, 370}, {
                {
                    {"hyper-rindo-berry", 1}, {"hyper-chople-berry", 1}, {"hyper-payapa-berry", 1},
                    {"hyper-charti-berry", 2}, {"hyper-colbur-berry", 3},
                },
                {
                    {"hyper-colbur-berry", 3}, {"hyper-tamato-berry", 2}, {"hyper-passho-berry", 3},
                },
            },
        }},
        {SpecialDonut::DELTA, {
            "Delta Old-Fashioned Donut", {120, 40, 340, 40, 390}, {
                {
                    {"hyper-rindo-berry", 1}, {"hyper-passho-berry", 1}, {"hyper-tanga-berry", 1},
                    {"hyper-colbur-berry", 5},
                },
                {
                    {"hyper-colbur-berry", 4}, {"hyper-tamato-berry", 1}, {"hyper-chople-berry", 2},
                    {"hyper-shuca-berry", 1},
                },
            },
        }},
    };
    return DONUTS.at(donut);
}


//
//  Which berries to use
//

namespace{

//  The five flavors, and then:
enum : size_t{
    NEED_SCORE = 5,
    NEED_LEVEL,
    NEED_CALORIES,
    NEED_BERRIES,
    NEEDS,
};
using Needs = std::array<int32_t, NEEDS>;

struct BerryKind{
    const DonutBerry* berry;
    size_t supply;
    int64_t cost;
    Needs gives{};
    //  What it still costs after what it is worth for the needs.
    double net = 0;
};

//  The cheapest berries that cover all needs: a search over all choices that leaves
//  out a branch as soon as nothing in it can be cheaper than the best so far. For
//  that each need gets a price, and a berry its cost less the prices of what it
//  gives; whatever prices, no choice costs less than the needs at their prices plus
//  the lowest of these net costs.
class CheapestBerries{
public:
    CheapestBerries(std::vector<BerryKind> kinds, const Needs& needs, size_t max_berries)
        : m_needs(needs)
        , m_max_berries(max_berries)
        , m_kinds(std::move(kinds))
    {
        for (BerryKind& kind : m_kinds){
            for (size_t c = 0; c < NEEDS; c++){
                //  More than what is needed is worth nothing.
                kind.gives[c] = std::min(kind.gives[c], needs[c]);
            }
            m_best = std::max(m_best, kind.cost);
        }
        //  More than any choice costs.
        m_best = m_best * (int64_t)max_berries + 1;
        find_prices();

        m_twin.assign(m_kinds.size(), SIZE_MAX);
        for (size_t c = 0; c < m_kinds.size(); c++){
            for (size_t i = c; i-- > 0;){
                if (m_kinds[i].cost == m_kinds[c].cost && m_kinds[i].gives == m_kinds[c].gives){
                    m_twin[c] = i;
                    break;
                }
            }
        }

        m_most.resize(m_kinds.size());
        Needs most{};
        for (size_t c = m_kinds.size(); c-- > 0;){
            for (size_t i = 0; i < NEEDS; i++){
                most[i] = std::max(most[i], m_kinds[c].gives[i]);
            }
            m_most[c] = most;
        }
    }

    std::optional<std::pair<DonutBerryList, int64_t>> find(){
        m_left = m_needs;
        m_taken.assign(m_kinds.size(), 0);
        double at_prices = 0;
        for (size_t c = 0; c < NEEDS; c++){
            at_prices += m_prices[c] * m_needs[c];
        }
        search(0, m_max_berries, at_prices, 0);
        if (m_choice.empty()){
            return std::nullopt;
        }
        DonutBerryList ret;
        for (size_t c = 0; c < m_kinds.size(); c++){
            if (m_choice[c] > 0){
                uint8_t& count = ret[m_kinds[c].berry->slug];
                count = static_cast<uint8_t>(count + m_choice[c]);
            }
        }
        return std::make_pair(std::move(ret), m_best);
    }

private:
    //  The lowest net costs of up to `berries` berries, from `begin` on.
    double lowest(size_t begin, size_t berries) const{
        double ret = 0;
        for (size_t c = begin; c < m_kinds.size() && berries > 0 && m_kinds[c].net < 0; c++){
            const size_t taken = std::min(berries, m_kinds[c].supply - (m_taken.empty() ? 0 : m_taken[c]));
            ret += static_cast<double>(taken) * m_kinds[c].net;
            berries -= taken;
        }
        return ret;
    }

    void set_prices(const std::array<double, NEEDS>& prices){
        for (BerryKind& kind : m_kinds){
            kind.net = static_cast<double>(kind.cost);
            for (size_t c = 0; c < NEEDS; c++){
                kind.net -= prices[c] * kind.gives[c];
            }
        }
        std::stable_sort(m_kinds.begin(), m_kinds.end(), [](const BerryKind& x, const BerryKind& y){
            return x.net < y.net;
        });
    }

    //  The prices that put the lowest cost as high as they can: up for a need that
    //  the cheapest berries at these prices leave open, down for one they overdo.
    void find_prices(){
        std::array<double, NEEDS> prices{};
        double best_cost = -1;
        double step = 1;
        size_t since = 0;
        for (size_t round = 0; round < 400; round++){
            set_prices(prices);
            double cost = lowest(0, m_max_berries);
            std::array<double, NEEDS> open{};
            for (size_t c = 0; c < NEEDS; c++){
                cost += prices[c] * m_needs[c];
                open[c] = m_needs[c] > 0 ? 1 : 0;
            }
            if (cost > best_cost){
                best_cost = cost;
                m_prices = prices;
                since = 0;
            }else if (++since >= 15){
                since = 0;
                step /= 2;
            }
            size_t berries = m_max_berries;
            for (size_t c = 0; c < m_kinds.size() && berries > 0 && m_kinds[c].net < 0; c++){
                const size_t taken = std::min(berries, m_kinds[c].supply);
                for (size_t i = 0; i < NEEDS; i++){
                    if (m_needs[i] > 0){
                        open[i] -= static_cast<double>(taken) * m_kinds[c].gives[i] / m_needs[i];
                    }
                }
                berries -= taken;
            }
            double length = 0;
            for (double x : open){
                length += x * x;
            }
            if (length < 1e-9 || best_cost >= static_cast<double>(m_best)){
                break;
            }
            const double up = step * (static_cast<double>(m_best) - cost) / length;
            for (size_t c = 0; c < NEEDS; c++){
                if (m_needs[c] > 0){
                    prices[c] = std::max(0., prices[c] + up * open[c] / m_needs[c]);
                }
            }
        }
        set_prices(m_prices);
    }

    void search(size_t begin, size_t berries, double base, int64_t cost){
        if (std::all_of(m_left.begin(), m_left.end(), [](int32_t x){ return x <= 0; })){
            //  Every berry costs something, so more of them is never better.
            if (cost < m_best){
                m_best = cost;
                m_choice = m_taken;
            }
            return;
        }
        if (berries == 0){
            return;
        }
        for (size_t c = begin; c < m_kinds.size(); c++){
            if (++m_looks > MAX_LOOKS){
                return;
            }
            //  Both only get worse further on in the list.
            if (base + lowest(c, berries) > static_cast<double>(m_best) - 0.999){
                return;
            }
            for (size_t i = 0; i < NEEDS; i++){
                if (m_left[i] > (int32_t)berries * m_most[c][i]){
                    return;
                }
            }
            const BerryKind& kind = m_kinds[c];
            if (m_taken[c] >= kind.supply){
                continue;
            }
            if (m_twin[c] != SIZE_MAX && m_taken[m_twin[c]] < m_kinds[m_twin[c]].supply){
                //  The same as with its twin.
                continue;
            }
            m_taken[c]++;
            for (size_t i = 0; i < NEEDS; i++){
                m_left[i] -= kind.gives[i];
            }
            search(c, berries - 1, base + kind.net, cost + kind.cost);
            m_taken[c]--;
            for (size_t i = 0; i < NEEDS; i++){
                m_left[i] += kind.gives[i];
            }
        }
    }

private:
    //  A bag that just can't do it may take very long to prove. After this the best
    //  so far has to do.
    static constexpr size_t MAX_LOOKS = 20'000'000;

    const Needs m_needs;
    const size_t m_max_berries;
    std::vector<BerryKind> m_kinds;
    std::array<double, NEEDS> m_prices{};
    //  The one before it that is worth just the same here.
    std::vector<size_t> m_twin;
    //  The most that one berry from here on gives.
    std::vector<Needs> m_most;

    Needs m_left{};
    std::vector<size_t> m_taken;
    std::vector<size_t> m_choice;
    int64_t m_best = 0;
    size_t m_looks = 0;
};

//  So much more a berry costs that is kept for a later donut: more than any donut
//  of the others.
constexpr int64_t KEPT_BERRY_COST = 1000;

//  `kept`: of the bag, for later donuts.
std::optional<DonutBerryList> cheapest_donut(const DonutBerryBag& bag, const DonutBerryBag& kept, const DonutWish& wish){
    const size_t max_berries = std::clamp(wish.max_berries, MIN_DONUT_BERRIES, MAX_DONUT_BERRIES);
    std::vector<BerryKind> kinds;
    for (const auto& [slug, count] : bag){
        const DonutBerry* berry = find_donut_berry(slug);
        if (berry == nullptr){
            continue;
        }
        const auto iter = kept.find(slug);
        const size_t keep = iter == kept.end() ? 0 : std::min(iter->second, count);
        BerryKind kind{.berry = berry, .supply = std::min<size_t>(count - keep, max_berries), .cost = 0};
        std::copy(berry->flavors.begin(), berry->flavors.end(), kind.gives.begin());
        kind.gives[NEED_SCORE] = flavor_score(berry->flavors);
        kind.gives[NEED_LEVEL] = berry->level_boost;
        kind.gives[NEED_CALORIES] = berry->calories;
        kind.gives[NEED_BERRIES] = 1;
        //  The calories only decide between equally cheap ones.
        constexpr int64_t MORE_THAN_ALL_CALORIES = 4000;
        kind.cost = berry->cost * MORE_THAN_ALL_CALORIES - berry->calories;
        if (kind.supply > 0){
            kinds.push_back(kind);
        }
        kind.supply = std::min<size_t>(keep, max_berries);
        kind.cost += KEPT_BERRY_COST * MORE_THAN_ALL_CALORIES;
        if (kind.supply > 0){
            kinds.push_back(kind);
        }
    }

    Needs needs{};
    needs[NEED_BERRIES] = MIN_DONUT_BERRIES;
    if (wish.special){
        const DonutFlavors& least = special_donut_info(*wish.special).least;
        std::copy(least.begin(), least.end(), needs.begin());
    }

    std::optional<std::pair<DonutBerryList, int64_t>> best;
    for (uint8_t stars = std::min<uint8_t>(wish.stars, 5); stars <= 5; stars++){
        needs[NEED_SCORE] = flavor_score_for_stars(stars);
        //  What it takes before the bonus of the stars.
        const auto before_bonus = [&](int32_t x){
            return (x * 10 + 9 + stars) / (10 + stars);
        };
        needs[NEED_LEVEL] = before_bonus(wish.level_boost);
        needs[NEED_CALORIES] = before_bonus(wish.calories);
        std::optional<std::pair<DonutBerryList, int64_t>> found = CheapestBerries(kinds, needs, max_berries).find();
        if (found && (!best || found->second < best->second)){
            best = std::move(found);
        }
        if (wish.level_boost == 0 && wish.calories == 0){
            //  More stars than asked for only cost more.
            break;
        }
    }
    if (!best){
        return std::nullopt;
    }
    return std::move(best->first);
}

//  The berries to keep for later donuts: what each takes of what the ones before it
//  leave. When the bag can't give one yet, what it has of the recipe that it is
//  nearest to.
DonutBerryBag berries_to_keep(DonutBerryBag bag, const DonutWish& wish){
    DonutBerryBag ret;
    for (SpecialDonut donut : wish.keep_for){
        if (donut == wish.special){
            continue;
        }
        DonutBerryList berries;
        if (const std::optional<DonutBerryList> found = cheapest_donut(bag, {}, DonutWish{.max_berries = MAX_DONUT_BERRIES, .special = donut})){
            berries = *found;
        }else{
            for (DonutBerryList recipe : special_donut_info(donut).recipes){
                for (auto& [slug, count] : recipe){
                    const auto iter = bag.find(slug);
                    count = iter == bag.end() ? uint8_t(0) : static_cast<uint8_t>(std::min<uint16_t>(count, iter->second));
                }
                if (berries_in(recipe) > berries_in(berries)){
                    berries = std::move(recipe);
                }
            }
        }
        for (const auto& [slug, count] : berries){
            if (count > 0){
                bag[slug] = static_cast<uint16_t>(bag[slug] - count);
                ret[slug] = static_cast<uint16_t>(ret[slug] + count);
            }
        }
    }
    return ret;
}

}  // namespace

std::optional<DonutBerryList> choose_donut_berries(const DonutBerryBag& bag, const DonutWish& wish){
    const DonutBerryBag kept = berries_to_keep(bag, wish);
    if (wish.weaker_is_fine && !kept.empty()){
        DonutBerryBag rest = bag;
        for (const auto& [slug, count] : kept){
            rest[slug] = static_cast<uint16_t>(rest[slug] - count);
            if (rest[slug] == 0){
                rest.erase(slug);
            }
        }
        DonutWish without = wish;
        without.keep_for.clear();
        const std::optional<DonutBerryList> ret = choose_donut_berries(rest, without);
        if (ret && donut_values(*ret).stars > 0){
            return ret;
        }
    }
    std::optional<DonutBerryList> ret = cheapest_donut(bag, kept, wish);
    if (ret || !wish.weaker_is_fine){
        return ret;
    }
    DonutWish weaker = wish;
    if (wish.level_boost > 0 || wish.calories > 0){
        //  The stars may not be what is missing.
        weaker.stars = 5;
    }
    weaker.level_boost = 0;
    weaker.calories = 0;
    for (weaker.stars = std::min<uint8_t>(weaker.stars, 5);; weaker.stars--){
        ret = cheapest_donut(bag, kept, weaker);
        if (ret || weaker.stars == 0){
            return ret;
        }
    }
}


//
//  What the screen tells
//

std::vector<std::string> settle_berry_rows(const std::vector<std::set<std::string>>& rows){
    //  The longest way down the rows through names that follow each other.
    struct Name{
        size_t row;
        size_t place;
        size_t length = 1;
        size_t before = SIZE_MAX;
    };
    std::vector<Name> names;
    size_t last = SIZE_MAX;
    for (size_t row = 0; row < rows.size(); row++){
        for (const std::string& slug : rows[row]){
            const DonutBerry* berry = find_donut_berry(slug);
            if (berry == nullptr){
                continue;
            }
            Name name{.row = row, .place = place_in_list(*berry)};
            for (size_t c = 0; c < names.size(); c++){
                if (names[c].row < row && names[c].place < name.place && names[c].length >= name.length){
                    name.length = names[c].length + 1;
                    name.before = c;
                }
            }
            names.push_back(name);
            if (last == SIZE_MAX || names[last].length < name.length){
                last = names.size() - 1;
            }
        }
    }

    std::vector<std::string> ret(rows.size());
    for (; last != SIZE_MAX; last = names[last].before){
        ret[names[last].row] = DONUT_BERRY_TABLE()[names[last].place].slug;
    }
    return ret;
}

DonutBerryBag read_berry_pages(
    const std::function<DonutBerryBag(const DonutBerryBag& known)>& read_page,
    const std::function<void()>& next_page,
    const std::function<void()>& wait
){
    //  All 66 kinds are 9 pages.
    constexpr size_t MAX_LOOKS = 30;
    constexpr size_t MAX_SAME = 3;
    //  The places of the first and the last berry, the last one plus 1.
    const auto range = [](const DonutBerryBag& berries){
        std::pair<size_t, size_t> ret{SIZE_MAX, 0};
        for (const auto& [slug, count] : berries){
            if (const DonutBerry* berry = find_donut_berry(slug)){
                ret.first = std::min(ret.first, place_in_list(*berry));
                ret.second = std::max(ret.second, place_in_list(*berry) + 1);
            }
        }
        return ret;
    };

    DonutBerryBag ret;
    size_t end = 0;
    size_t same = 0;
    for (size_t look = 0; look < MAX_LOOKS; look++){
        const DonutBerryBag page = read_page(ret);
        const auto [page_begin, page_end] = range(page);
        const size_t known = ret.size();
        ret.insert(page.begin(), page.end());
        if (ret.size() > known || page_end > end){
            same = 0;
        }else if (page_end < end && page_begin == range(ret).first){
            //  At the top again.
            break;
        }else{
            //  The picture comes late, the press was lost, or this is all there is.
            same++;
            if (same == MAX_SAME){
                break;
            }
            if (same == 1){
                wait();
                continue;
            }
        }
        if (!page.empty()){
            end = page_end;
        }
        next_page();
    }
    return ret;
}

namespace{

//  Boxes in pixels of 1920x1080.
ImageFloatBox pixel_box(double x, double y, double width, double height){
    return ImageFloatBox(x / 1920, y / 1080, width / 1920, height / 1080);
}

using ColorFilters = std::vector<std::pair<uint32_t, uint32_t>>;

const ColorFilters& DARK_TEXT(){
    static const ColorFilters FILTERS{
        {0xff000000, 0xff606080},
        {0xff000000, 0xff7070a0},
        {0xff000000, 0xff8080a0},
        {0xff000000, 0xff9090b0},
    };
    return FILTERS;
}
const ColorFilters& BRIGHT_TEXT(){
    static const ColorFilters FILTERS{
        {0xffa0a0a0, 0xffffffff},
        {0xffb0b0b0, 0xffffffff},
        {0xffc0c0c0, 0xffffffff},
        {0xffd0d0d0, 0xffffffff},
    };
    return FILTERS;
}

//  The number in `box` without the smaller letters next to it ("Lv.+108", "3,240 Cal.").
std::optional<uint16_t> read_tall_number(Logger& logger, const ImageViewRGB32& screen, const ImageFloatBox& box){
    using namespace Kernels::Waterfill;
    const ImageViewRGB32 image = extract_box_reference(screen, box);
    PackedBinaryMatrix matrix = compress_rgb32_to_binary_range(image, 0xff000000, 0xff8080a0);
    std::vector<WaterfillObject> objects;
    size_t tallest = 0;
    {
        const std::unique_ptr<WaterfillSession> session = make_WaterfillSession(matrix);
        const auto iter = session->make_iterator(20);
        WaterfillObject object;
        while (objects.size() < 32 && iter->find_next(object, false)){
            tallest = std::max(tallest, object.height());
            objects.push_back(object);
        }
    }
    //  Digits are some 32 pixels high, the capitals next to them 26.
    if (tallest < image.height() / 2){
        return std::nullopt;
    }
    size_t left = image.width();
    size_t right = 0;
    for (const WaterfillObject& object : objects){
        if (object.height() * 10 >= tallest * 9){
            left = std::min(left, object.min_x);
            right = std::max(right, object.max_x);
        }
    }
    left -= std::min<size_t>(left, 2);
    right = std::min(right + 2, image.width());
    const int number = OCR::read_number_waterfill_multifilter(
        logger, GlobalThreadPools::computation_normal(),
        image.sub_image(left, 0, right - left, image.height()),
        DARK_TEXT(), true, true, SIZE_MAX, tallest * tallest / 10
    );
    if (number <= 0 || number > 9999){
        return std::nullopt;
    }
    return static_cast<uint16_t>(number);
}

//  Where the digits behind the "x" of a count start. 0: not known.
size_t left_of_count(const ImageViewRGB32& image, bool dark_text){
    using namespace Kernels::Waterfill;
    PackedBinaryMatrix matrix = dark_text
        ? compress_rgb32_to_binary_range(image, 0xff000000, 0xff8080a0)
        : compress_rgb32_to_binary_range(image, 0xffa0a0a0, 0xffffffff);
    const std::unique_ptr<WaterfillSession> session = make_WaterfillSession(matrix);
    const auto iter = session->make_iterator(20);
    size_t left = image.width();
    WaterfillObject object;
    while (iter->find_next(object, false)){
        //  Digits are 17 of the 27 pixels high, the "x" 12.
        if (object.height() * 27 < 15 * image.height()){
            continue;
        }
        if (object.height() * 27 > 21 * image.height()){
            //  Grown together with the picture of the berry.
            return 0;
        }
        left = std::min(left, object.min_x);
    }
    return left == image.width() ? 0 : left - std::min<size_t>(left, 1);
}

}  // namespace

std::optional<uint16_t> read_berry_count(Logger& logger, const ImageViewRGB32& screen, size_t row){
    const ImageFloatBox box = pixel_box(57, 314 + 92.9 * (double)row, 58, 27);
    //  The row of the cursor is white, the others are dark.
    const bool selected = white_share(screen, box) > 0.4;
    const ImageViewRGB32 image = extract_box_reference(screen, box);
    //  A "1" is so thin that a smaller limit is needed for it, and that one lets the "x" through.
    const size_t left = left_of_count(image, selected);
    const int number = OCR::read_number_waterfill_multifilter(
        logger, GlobalThreadPools::computation_normal(),
        image.sub_image(left, 0, image.width() - left, image.height()),
        selected ? DARK_TEXT() : BRIGHT_TEXT(),
        true, true, SIZE_MAX, image.height() * image.height() / (left == 0 ? 20 : 40)
    );
    if (number <= 0 || number > 999){
        return std::nullopt;
    }
    return static_cast<uint16_t>(number);
}

uint8_t read_order_size(const ImageViewRGB32& screen){
    uint8_t ret = 0;
    for (size_t c = 0; c < MAX_DONUT_BERRIES; c++){
        //  An empty place is a pale blue disc. The palest berry is a Pecha Berry.
        const double colored = share_of(screen, pixel_box(747 + 72 * (double)c, 716, 36, 32), [](Color pixel){
            const auto [low, high] = std::minmax({pixel.red(), pixel.green(), pixel.blue()});
            return high - low > 70;
        });
        ret = static_cast<uint8_t>(ret + (colored > 0.2 ? 1 : 0));
    }
    return ret;
}

uint8_t read_new_donut_stars(const ImageViewRGB32& screen){
    uint8_t ret = 0;
    for (size_t c = 0; c < 5; c++){
        const double gold = share_of(screen, pixel_box(802 + 54.2 * (double)c, 624, 20, 20), [](Color pixel){
            return pixel.red() > 120 && pixel.red() > pixel.blue() + 60 && pixel.green() > pixel.blue() + 30;
        });
        ret = static_cast<uint8_t>(ret + (gold > 0.5 ? 1 : 0));
    }
    return ret;
}

std::optional<uint16_t> read_new_donut_level_boost(Logger& logger, const ImageViewRGB32& screen){
    return read_tall_number(logger, screen, pixel_box(830, 745, 248, 50));
}

std::optional<uint16_t> read_new_donut_calories(Logger& logger, const ImageViewRGB32& screen){
    return read_tall_number(logger, screen, pixel_box(830, 892, 248, 50));
}


//
//  Ansha's small menu
//

AnshaMenuMove ansha_menu_move(std::optional<SpecialDonut> special, size_t row, size_t top, bool tried_up){
    size_t wanted = 0;
    if (special){
        if (top == 0){
            return tried_up ? AnshaMenuMove::NOT_OFFERED : AnshaMenuMove::GO_UP;
        }
        //  Two at a time are only known of Omega, and Alpha below it.
        wanted = special == SpecialDonut::ALPHA ? 1 : top;
    }
    if (row == wanted){
        return AnshaMenuMove::PRESS_A;
    }
    return row < wanted ? AnshaMenuMove::GO_UP : AnshaMenuMove::GO_DOWN;
}


//
//  The steps at Ansha
//

std::optional<DonutProblem> walk_to_ansha(
    ConsoleHandle& console, ProControllerContext& context,
    Language language,
    bool clear_filters
){
    const FastTravelState travel_status = open_map_and_fly_to(
        console, context, language, Location::HOTEL_Z, false, clear_filters
    );
    if (travel_status != FastTravelState::SUCCESS){
        return DonutProblem{DonutEnd::HOTEL_NOT_REACHED, "Cannot fast travel to Hotel Z."};
    }
    context.wait_for(100ms); // Wait for player control to return
    console.log_info("Detected overworld. Fast traveled to Hotel Zone");

    int ret = run_towards_gate_with_A_button(console, context, 0, +1, Seconds(5));
    if (ret == 1){  // day night change happens during running
        // As day night change has ended, try running towards door again
        if (run_towards_gate_with_A_button(console, context, 0, +1, Seconds(5)) != 0){
            return DonutProblem{DonutEnd::HOTEL_NOT_REACHED, "Cannot reach Hotel Z gate after day/night change."};
        }
    }else if (ret != 0){
        return DonutProblem{DonutEnd::HOTEL_NOT_REACHED, "Cannot reach Hotel Z gate after fast travel."};
    }

    // Mash button A to enter the hotel.
    pbf_mash_button(context, BUTTON_A, Seconds(2));
    context.wait_for_all_requests();
    WallClock start_time = current_time();
    // We use 50s here to account for day night change
    wait_until_overworld(console, context, 50s);
    console.log_info("Detected overworld after entering zone.");
    WallClock end_time = current_time();
    const auto duration = end_time - start_time;
    // Due to day/night change may eating the mashing button A sequence, we may still be outside the hotel!
    if (duration >= 10s){
        // mash A again to make sure we are inside the hotel
        pbf_mash_button(context, BUTTON_A, Seconds(2));
        context.wait_for_all_requests();
        wait_until_overworld(console, context, 50s);
    }

    // we are now inside the hotel

    // Roll forward twice
    pbf_press_button(context, BUTTON_Y, 100ms, 1s);
    pbf_press_button(context, BUTTON_Y, 100ms, 1s);
    pbf_move_left_joystick(context, {-1, 0}, 500ms, 100ms);
    context.wait_for_all_requests();
    return std::nullopt;
}

std::optional<DonutProblem> open_berry_menu(
    ConsoleHandle& console, ProControllerContext& context,
    std::optional<SpecialDonut> special
){
    // press button A to start talking to Ansha
    pbf_press_button(context, BUTTON_A, 100ms, 200ms);
    context.wait_for_all_requests();

    bool talks = false;
    bool chosen = false;
    bool tried_up = false;
    size_t top = 0;
    const WallClock start = current_time();
    while (current_time() - start <= Seconds(120)){
        FlatWhiteDialogWatcher white_dialog(COLOR_WHITE, &console.overlay());
        SelectionArrowWatcher ordinary_donut(
            COLOR_GREEN, &console.overlay(),
            SelectionArrowType::RIGHT,
            {0.591, 0.579, 0.231, 0.105}
        );
        SelectionArrowWatcher special_donut(
            COLOR_GREEN, &console.overlay(),
            SelectionArrowType::RIGHT,
            {0.591, 0.517, 0.231, 0.105}
        );
        SelectionArrowWatcher second_special_donut(
            COLOR_GREEN, &console.overlay(),
            SelectionArrowType::RIGHT,
            {0.591, 0.450, 0.231, 0.105}
        );
        DonutBerriesSelectionWatcher berry_selection(0);

        //  Up from the ordinary donut with nothing above it: the arrow is on a row
        //  that is not watched.
        const bool probes = tried_up && top == 0;
        const int ret = wait_until(
            console, context,
            probes ? Seconds(5) : Seconds(30),
            {
                white_dialog,
                ordinary_donut,
                berry_selection,
                special_donut,
                second_special_donut,
            }
        );
        size_t row = 0;
        switch (ret){
        case 0:
            console.log_debug("Detected white dialog. Go to next dialog");
            pbf_press_button(context, BUTTON_A, 100ms, 200ms);
            context.wait_for_all_requests();
            talks = true;
            continue;
        case 1:
            break;
        case 2:
            console.log_info("Berry selection menu shown.");
            console.overlay().add_log("Found Berry Selection Menu");
            return std::nullopt;
        case 3:
            row = 1;
            break;
        case 4:
            row = 2;
            break;
        default:
            if (probes){
                return DonutProblem{DonutEnd::RECIPE_NOT_OFFERED, "The special donut is not in Ansha's menu."};
            }
            return DonutProblem{
                talks ? DonutEnd::MENU_NOT_UNDERSTOOD : DonutEnd::ANSHA_NOT_FOUND,
                "Unable to detect white dialog, selection arrow or berry menu after talking to Ansha."
            };
        }

        talks = true;
        top = std::max(top, row);
        console.log_debug(std::format("Detected selection arrow, {} above the ordinary donut.", row));
        switch (chosen ? AnshaMenuMove::PRESS_A : ansha_menu_move(special, row, top, tried_up)){
        case AnshaMenuMove::PRESS_A:
            pbf_press_button(context, BUTTON_A, 100ms, 200ms);
            //  A question after it can have its arrow at the same place.
            chosen = special.has_value();
            break;
        case AnshaMenuMove::GO_UP:
            tried_up = true;
            pbf_press_dpad(context, DPAD_UP, 100ms, 200ms);
            break;
        case AnshaMenuMove::GO_DOWN:
            pbf_press_dpad(context, DPAD_DOWN, 100ms, 200ms);
            break;
        case AnshaMenuMove::NOT_OFFERED:
            return DonutProblem{DonutEnd::RECIPE_NOT_OFFERED, "The special donut is not in Ansha's menu."};
        }
        context.wait_for_all_requests();
    }

    return DonutProblem{
        DonutEnd::MENU_NOT_UNDERSTOOD,
        "2 minutes passed yet unable to reach berry menu after taking to Ansha."
    };
}

// After pressing + to send the berries to Ansha:
// - A white button dialog window, pressing A to clear
// - An animation of Ansha making donut with Hoopa. End with her showing the donut. pressing A during
//   the animation clears the animation. Press A to end the fully played animation
// - Ansha claps while the donut presentation animation plays. Flavor power shows after a couple of seconds
std::optional<DonutProblem> wait_for_new_donut(ConsoleHandle& console, ProControllerContext& context){
    // Safe initial mashing to clear dialogs
    pbf_mash_button(context, BUTTON_A, Seconds(3));
    context.wait_for_all_requests();

    console.overlay().add_log("Waiting for Flavor Power Screen...");

    FlavorPowerScreenWatcher flavor_power_screen_watcher;
    const int ret = run_until<ProControllerContext>(
        console, context,
        [](ProControllerContext& scope){
            for (int i = 0; i < 20; i++){
                pbf_press_button(scope, BUTTON_A, 100ms, 400ms);
            }
        },
        {{flavor_power_screen_watcher}}
    );
    if (ret != 0){
        return DonutProblem{DonutEnd::MENU_NOT_UNDERSTOOD, "Unable to find the donut flavor power screen."};
    }
    console.log_info("Found donut flavor power screen");
    console.overlay().add_log("Detected Flavor Power Screen");

    // Wait for the UI animation for revealing flavor powers to play out
    pbf_wait(context, Seconds(3));
    context.wait_for_all_requests();
    return std::nullopt;
}

std::optional<DonutProblem> leave_to_overworld(ConsoleHandle& console, ProControllerContext& context){
    console.log_info("Exiting menu to overworld.");

    OverworldPartySelectionWatcher overworld(COLOR_WHITE, &console.overlay());
    const int ret = run_until<ProControllerContext>(
        console, context,
        [](ProControllerContext& scope){
            pbf_mash_button(scope, BUTTON_B, Seconds(10));
            pbf_wait(scope, Seconds(30)); // 30 sec to wait out potential day night change
        },
        {overworld}
    );
    if (ret != 0){
        return DonutProblem{DonutEnd::MENU_NOT_UNDERSTOOD, "Unable to find overworld after exiting menu."};
    }
    return std::nullopt;
}


//
//  All of it
//

namespace{

std::string list_berries(const DonutBerryList& berries){
    std::string ret;
    for (const auto& [slug, count] : berries){
        ret += std::format("{}{} x {}", ret.empty() ? "" : ", ", count, slug);
    }
    return ret;
}

class AnshaVisit{
public:
    AnshaVisit(const DonutHooks& hooks, const DonutOrder& order)
        : m_hooks(hooks)
        , m_order(order)
        , m_wish(order.wish)
    {}

    DonutRun run(){
        while (m_run.donuts.size() < m_order.amount){
            if (const std::optional<DonutProblem> problem = make_donut()){
                m_run.end = problem->end;
                m_run.message = problem->message;
                break;
            }
        }
        return std::move(m_run);
    }

private:
    static constexpr size_t MAX_TRIES = 3;

    std::optional<DonutProblem> make_donut(){
        m_taken = 0;
        std::optional<DonutProblem> problem;
        for (m_try = 1; m_try <= MAX_TRIES; m_try++){
            try{
                problem = try_donut();
            }catch (OperationFailedException& e){
                problem = DonutProblem{m_stage, e.message()};
            }
            if (!problem){
                return std::nullopt;
            }
            m_hooks.log(std::format("Donut, try {}: {}", m_try, problem->message));
            leave();
            if (m_final){
                break;
            }
            m_clear_filters |= problem->end == DonutEnd::HOTEL_NOT_REACHED;
            //  Once from the same place; if that did not help, all the way again.
            m_in_front = m_in_front && m_try == 1;
        }
        return problem;
    }

    std::optional<DonutProblem> try_donut(){
        m_final = false;
        m_stage = DonutEnd::HOTEL_NOT_REACHED;
        if (!m_in_front || !m_hooks.sees_button_A()){
            m_in_front = false;
            if (std::optional<DonutProblem> problem = m_hooks.walk_to_ansha(m_clear_filters)){
                return problem;
            }
            if (!m_hooks.sees_button_A()){
                m_hooks.log("Donut: no button A in front of Ansha.");
            }
        }

        m_stage = DonutEnd::ANSHA_NOT_FOUND;
        if (std::optional<DonutProblem> problem = m_hooks.open_berry_menu(m_wish.special)){
            m_final = problem->end == DonutEnd::RECIPE_NOT_OFFERED;
            return problem;
        }
        m_in_front = true;

        m_stage = DonutEnd::MENU_NOT_UNDERSTOOD;
        DonutBerryList berries = m_order.berries;
        if (berries.empty()){
            std::optional<DonutBerryList> choice = choose_berries();
            if (!choice){
                return DonutProblem{DonutEnd::NOT_ENOUGH_BERRIES, no_berries_message()};
            }
            berries = std::move(*choice);
        }
        m_hooks.log("Donut of " + list_berries(berries));
        if (std::optional<std::string> message = m_hooks.add_berries(berries)){
            //  Gone from the bag, or not read this time.
            m_run.bag.reset();
            m_final = m_try > 1;
            return DonutProblem{DonutEnd::NOT_ENOUGH_BERRIES, std::move(*message)};
        }
        if (std::optional<DonutProblem> problem = check_order(berries_in(berries))){
            return problem;
        }
        if (std::optional<DonutProblem> problem = m_hooks.send_order()){
            return problem;
        }
        finish_donut(std::move(berries));
        return std::nullopt;
    }

    std::optional<DonutBerryList> choose_berries(){
        const bool known = m_run.bag.has_value();
        if (!known){
            m_run.bag = m_hooks.read_bag();
        }
        std::optional<DonutBerryList> ret = choose_donut_berries(*m_run.bag, m_wish);
        if (!ret && known){
            m_run.bag = m_hooks.read_bag();
            ret = choose_donut_berries(*m_run.bag, m_wish);
        }
        if (!ret){
            //  An empty bag can also be a screen that came late.
            m_final = !m_run.bag->empty();
        }
        return ret;
    }

    //  Before the order is sent: whether all berries are in it.
    std::optional<DonutProblem> check_order(size_t wanted){
        const uint8_t taken = m_hooks.order_size();
        if (taken == wanted){
            return std::nullopt;
        }
        std::string message = std::format("{} of the {} berries are in the order.", taken, wanted);
        if (m_try == MAX_TRIES){
            //  The card of the donut tells what it became.
            m_hooks.log("Donut: " + message + " Making it all the same.");
            return std::nullopt;
        }
        //  The same number twice is what the butter of the story allows.
        if (taken == m_taken && taken >= MIN_DONUT_BERRIES && taken < wanted){
            m_wish.max_berries = taken;
        }
        m_taken = taken;
        return DonutProblem{DonutEnd::MENU_NOT_UNDERSTOOD, std::move(message)};
    }

    void finish_donut(DonutBerryList berries){
        MadeDonut donut{.berries = std::move(berries), .values = {}, .level_boost = {}, .calories = {}};
        donut.values = donut_values(donut.berries);
        donut.stars = donut.values.stars;
        m_hooks.read_donut(donut);
        if (m_run.bag){
            for (const auto& [slug, count] : donut.berries){
                uint16_t& left = (*m_run.bag)[slug];
                left = static_cast<uint16_t>(left - std::min<uint16_t>(left, count));
                if (left == 0){
                    m_run.bag->erase(slug);
                }
            }
        }
        m_hooks.log(std::format(
            "New donut: {} stars, level +{}, {} calories. Expected: {} stars, level +{}, {} calories.",
            donut.stars,
            donut.level_boost ? std::to_string(*donut.level_boost) : "?",
            donut.calories ? std::to_string(*donut.calories) : "?",
            donut.values.stars, donut.values.level_boost, donut.values.calories
        ));
        m_run.donuts.push_back(std::move(donut));
        leave();
    }

    void leave(){
        std::optional<DonutProblem> problem;
        try{
            problem = m_hooks.leave();
        }catch (OperationFailedException& e){
            problem = DonutProblem{m_stage, e.message()};
        }
        if (problem){
            m_hooks.log("Donut: " + problem->message);
        }
        m_run.in_overworld = !problem;
        m_in_front = m_in_front && m_run.in_overworld;
    }

    std::string no_berries_message() const{
        if (m_run.bag->empty()){
            return "No berries were read in Ansha's list: there are none, or the game is in another language.";
        }
        const std::string berries = std::format("The bag has no {} to {} berries for ", MIN_DONUT_BERRIES, m_wish.max_berries);
        if (m_wish.special){
            return berries + std::format("the {}.", special_donut_info(*m_wish.special).name);
        }
        return berries + std::format(
            "a donut of {} stars, level +{} and {} calories.",
            m_wish.stars, m_wish.level_boost, m_wish.calories
        );
    }

private:
    const DonutHooks& m_hooks;
    const DonutOrder& m_order;
    DonutWish m_wish;
    DonutRun m_run;

    size_t m_try = 1;
    //  What an exception of the step that runs now means.
    DonutEnd m_stage = DonutEnd::HOTEL_NOT_REACHED;
    //  Another try can't help.
    bool m_final = false;
    bool m_clear_filters = false;
    //  She was there at the last try.
    bool m_in_front = false;
    //  How many berries were in the order that was not complete.
    uint8_t m_taken = 0;
};

//  B alone does not get out of a question whether to quit: A after it does.
std::optional<DonutProblem> leave_ansha(ConsoleHandle& console, ProControllerContext& context){
    if (!leave_to_overworld(console, context)){
        return std::nullopt;
    }
    OverworldPartySelectionWatcher overworld(COLOR_WHITE, &console.overlay());
    run_until<ProControllerContext>(
        console, context,
        [](ProControllerContext& scope){
            for (size_t c = 0; c < 5; c++){
                pbf_press_button(scope, BUTTON_B, 100ms, 1000ms);
                pbf_press_button(scope, BUTTON_A, 100ms, 1000ms);
            }
        },
        {overworld}
    );
    return leave_to_overworld(console, context);
}

DonutBerryBag read_donut_berry_bag(ConsoleHandle& console, ProControllerContext& context, Language language){
    console.overlay().add_log("Reading the Berries");
    context.wait_for_all_requests();
    const BerrySession session(console, context, language);
    const DonutBerryBag ret = read_berry_pages(
        [&](const DonutBerryBag& known){
            const VideoSnapshot screen = console.video().snapshot();
            const PageIngredients lines = session.read_screen(screen);
            const std::vector<std::string> names = settle_berry_rows({std::begin(lines.item), std::end(lines.item)});
            DonutBerryBag page;
            for (size_t row = 0; row < names.size(); row++){
                if (names[row].empty()){
                    continue;
                }
                const auto iter = known.find(names[row]);
                page[names[row]] = iter != known.end()
                    ? iter->second
                    : read_berry_count(console.logger(), screen, row).value_or(1);
            }
            return page;
        },
        [&]{
            pbf_press_dpad(context, DPAD_RIGHT, 80ms, 240ms);
            context.wait_for_all_requests();
            context.wait_for(100ms);
        },
        [&]{
            context.wait_for(500ms);
        }
    );
    std::string berries;
    for (const auto& [slug, count] : ret){
        berries += std::format("{}{} x {}", berries.empty() ? "" : ", ", count, slug);
    }
    console.log_info(std::format("The bag has {} kinds of berries: {}", ret.size(), berries));
    return ret;
}

class TimeLimit : public VisualInferenceCallback{
public:
    TimeLimit(WallDuration limit)
        : VisualInferenceCallback("TimeLimit")
        , m_end(current_time() + limit)
    {}
    virtual void make_overlays(VideoOverlaySet&) const override{}
    virtual bool process_frame(const ImageViewRGB32&, WallClock) override{
        return current_time() >= m_end;
    }
private:
    const WallClock m_end;
};

//  Returns a message when one is not in the list.
std::optional<std::string> add_donut_order(
    ConsoleHandle& console, ProControllerContext& context,
    Language language,
    const DonutBerryList& berries
){
    //  BerrySession never gives up on a berry that is not there when the list is
    //  shorter than a page.
    TimeLimit time_limit(Seconds(180));
    try{
        const int ret = run_until<ProControllerContext>(
            console, context,
            [&](ProControllerContext& scope){
                BerrySession(console, scope, language).add_berries(console, scope, berries);
            },
            {time_limit}
        );
        if (ret == 0){
            return "Not all berries were found in Ansha's list within 3 minutes.";
        }
    }catch (BerryNotFoundException& e){
        return e.message();
    }
    context.wait_for(300ms);
    return std::nullopt;
}

}  // namespace

DonutRun make_donuts(const DonutHooks& hooks, const DonutOrder& order){
    if (!order.berries.empty()){
        for (const auto& [slug, count] : order.berries){
            if (find_donut_berry(slug) == nullptr){
                throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "Not a berry: " + slug);
            }
        }
        const size_t berries = berries_in(order.berries);
        if (berries < MIN_DONUT_BERRIES || berries > MAX_DONUT_BERRIES){
            throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, std::format("A donut of {} berries.", berries));
        }
    }
    return AnshaVisit(hooks, order).run();
}

DonutRun make_donuts(
    ConsoleHandle& console, ProControllerContext& context,
    Language language,
    const DonutOrder& order
){
    if (language == Language::None){
        DonutRun run;
        run.end = DonutEnd::MENU_NOT_UNDERSTOOD;
        run.message = "No game language is set to read the berries in.";
        return run;
    }
    const DonutHooks hooks{
        .walk_to_ansha = [&](bool clear_filters){
            return walk_to_ansha(console, context, language, clear_filters);
        },
        .sees_button_A = [&]{
            ButtonWatcher button_A(COLOR_RED, ButtonType::ButtonA, {0.3, 0.2, 0.4, 0.7}, &console.overlay());
            return wait_until(console, context, Seconds(3), {button_A}) == 0;
        },
        .open_berry_menu = [&](std::optional<SpecialDonut> special){
            return open_berry_menu(console, context, special);
        },
        .read_bag = [&]{
            return read_donut_berry_bag(console, context, language);
        },
        .add_berries = [&](const DonutBerryList& berries){
            return add_donut_order(console, context, language, berries);
        },
        .order_size = [&]{
            return read_order_size(console.video().snapshot());
        },
        .send_order = [&]{
            pbf_press_button(context, BUTTON_PLUS, 160ms, 1840ms);
            context.wait_for_all_requests();
            return wait_for_new_donut(console, context);
        },
        .read_donut = [&](MadeDonut& donut){
            const VideoSnapshot screen = console.video().snapshot();
            donut.stars = read_new_donut_stars(screen);
            donut.level_boost = read_new_donut_level_boost(console.logger(), screen);
            donut.calories = read_new_donut_calories(console.logger(), screen);
            console.overlay().add_log(std::format("New Donut: {} stars", donut.stars));
        },
        .leave = [&]{
            return leave_ansha(console, context);
        },
        .log = [&](const std::string& message){
            console.log_info(message);
        },
    };
    return make_donuts(hooks, order);
}




}
}
}

/*  AIPlaysAll Arknights: which tags to recruit with
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include "AIPlaysAll_PhoneGame.h"
#include "AIPlaysAll_ArknightsRecruit.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Arknights{


namespace{

enum Tag : uint32_t{
    GUARD           = 1u << 0,
    SNIPER          = 1u << 1,
    DEFENDER        = 1u << 2,
    MEDIC           = 1u << 3,
    SUPPORTER       = 1u << 4,
    CASTER          = 1u << 5,
    SPECIALIST      = 1u << 6,
    VANGUARD        = 1u << 7,
    MELEE           = 1u << 8,
    RANGED          = 1u << 9,
    TOP_OPERATOR    = 1u << 10,
    SENIOR_OPERATOR = 1u << 11,
    CROWD_CONTROL   = 1u << 12,
    NUKER           = 1u << 13,
    HEALING         = 1u << 14,
    SUPPORT         = 1u << 15,
    STARTER         = 1u << 16,
    DP_RECOVERY     = 1u << 17,
    DPS             = 1u << 18,
    SURVIVAL        = 1u << 19,
    AOE             = 1u << 20,
    DEFENSE         = 1u << 21,
    SLOW            = 1u << 22,
    DEBUFF          = 1u << 23,
    FAST_REDEPLOY   = 1u << 24,
    SHIFT           = 1u << 25,
    SUMMON          = 1u << 26,
    ROBOT           = 1u << 27,
    ELEMENTAL       = 1u << 28,
};

struct TagName{
    uint32_t tag;
    const char* name;
};
const TagName TAG_NAMES[] = {
    {GUARD, "Guard"}, {SNIPER, "Sniper"}, {DEFENDER, "Defender"}, {MEDIC, "Medic"}, {SUPPORTER, "Supporter"},
    {CASTER, "Caster"}, {SPECIALIST, "Specialist"}, {VANGUARD, "Vanguard"}, {MELEE, "Melee"}, {RANGED, "Ranged"},
    {TOP_OPERATOR, "Top Operator"}, {SENIOR_OPERATOR, "Senior Operator"}, {CROWD_CONTROL, "Crowd-Control"},
    {NUKER, "Nuker"}, {HEALING, "Healing"}, {SUPPORT, "Support"}, {STARTER, "Starter"}, {DP_RECOVERY, "DP-Recovery"},
    {DPS, "DPS"}, {SURVIVAL, "Survival"}, {AOE, "AoE"}, {DEFENSE, "Defense"}, {SLOW, "Slow"}, {DEBUFF, "Debuff"},
    {FAST_REDEPLOY, "Fast-Redeploy"}, {SHIFT, "Shift"}, {SUMMON, "Summon"}, {ROBOT, "Robot"}, {ELEMENTAL, "Elemental"},
};

struct Operator{
    const char* name;
    int stars;
    uint32_t tags;
};

//  Who can come from a recruitment (the game's own Recruit Rules, English version, December 2026).
const Operator OPERATORS[] = {
    {"Lancet-2",            1, MEDIC | RANGED | ROBOT | HEALING},
    {"Castle-3",            1, GUARD | MELEE | ROBOT | SUPPORT},
    {"THRM-EX",             1, SPECIALIST | MELEE | ROBOT | NUKER},
    {"Justice Knight",      1, SNIPER | RANGED | ROBOT | SUPPORT},
    {"Friston-3",           1, DEFENDER | MELEE | ROBOT | DEFENSE},
    {"PhonoR-0",            1, SUPPORTER | RANGED | ROBOT | ELEMENTAL},
    {"CONFESS-47",          1, VANGUARD | MELEE | ROBOT | CROWD_CONTROL},
    {"GALLUS\xc2\xb2",      1, CASTER | RANGED | ROBOT | DEBUFF},
    {"Yato",                2, VANGUARD | MELEE | STARTER},
    {"Noir Corne",          2, DEFENDER | MELEE | STARTER},
    {"Rangers",             2, SNIPER | RANGED | STARTER},
    {"Durin",               2, CASTER | RANGED | STARTER},
    {"12F",                 2, CASTER | RANGED | STARTER},
    {"Adnachiel",           3, SNIPER | RANGED | DPS},
    {"Fang",                3, VANGUARD | MELEE | DP_RECOVERY},
    {"Vanilla",             3, VANGUARD | MELEE | DP_RECOVERY},
    {"Plume",               3, VANGUARD | MELEE | DPS | DP_RECOVERY},
    {"Melantha",            3, GUARD | MELEE | DPS | SURVIVAL},
    {"Beagle",              3, DEFENDER | MELEE | DEFENSE},
    {"Kroos",               3, SNIPER | RANGED | DPS},
    {"Lava",                3, CASTER | RANGED | AOE},
    {"Hibiscus",            3, MEDIC | RANGED | HEALING},
    {"Ansel",               3, MEDIC | RANGED | HEALING},
    {"Steward",             3, CASTER | RANGED | DPS},
    {"Orchid",              3, SUPPORTER | RANGED | SLOW},
    {"Catapult",            3, SNIPER | RANGED | AOE},
    {"Midnight",            3, GUARD | MELEE | DPS},
    {"Popukar",             3, GUARD | MELEE | AOE | SURVIVAL},
    {"Spot",                3, DEFENDER | MELEE | DEFENSE | HEALING},
    {"Estelle",             4, GUARD | MELEE | AOE | SURVIVAL},
    {"Purestream",          4, MEDIC | RANGED | HEALING | SUPPORT},
    {"Haze",                4, CASTER | RANGED | DPS | DEBUFF},
    {"Gitano",              4, CASTER | RANGED | AOE},
    {"Jessica",             4, SNIPER | RANGED | DPS | SURVIVAL},
    {"Meteor",              4, SNIPER | RANGED | DPS | DEBUFF},
    {"Shirayuki",           4, SNIPER | RANGED | AOE | SLOW},
    {"Scavenger",           4, VANGUARD | MELEE | DP_RECOVERY | DPS},
    {"Vigna",               4, VANGUARD | MELEE | DPS | DP_RECOVERY},
    {"Dobermann",           4, GUARD | MELEE | DPS | SUPPORT},
    {"Matoimaru",           4, GUARD | MELEE | SURVIVAL | DPS},
    {"Frostleaf",           4, GUARD | MELEE | SLOW | DPS},
    {"Mousse",              4, GUARD | MELEE | DPS},
    {"Gravel",              4, SPECIALIST | MELEE | FAST_REDEPLOY | DEFENSE},
    {"Rope",                4, SPECIALIST | MELEE | SHIFT},
    {"Myrrh",               4, MEDIC | RANGED | HEALING},
    {"Perfumer",            4, MEDIC | RANGED | HEALING},
    {"Matterhorn",          4, DEFENDER | MELEE | DEFENSE},
    {"Cuora",               4, DEFENDER | MELEE | DEFENSE},
    {"Gummy",               4, DEFENDER | MELEE | DEFENSE | HEALING},
    {"Earthspirit",         4, SUPPORTER | RANGED | SLOW},
    {"Shaw",                4, SPECIALIST | MELEE | SHIFT},
    {"Beehunter",           4, GUARD | MELEE | DPS},
    {"Greyy",               4, CASTER | RANGED | AOE | SLOW},
    {"Sussurro",            4, MEDIC | RANGED | HEALING},
    {"Myrtle",              4, VANGUARD | MELEE | DP_RECOVERY | HEALING},
    {"Vermeil",             4, SNIPER | RANGED | DPS},
    {"May",                 4, SNIPER | RANGED | DPS | SLOW},
    {"Ambriel",             4, SNIPER | RANGED | DPS | SLOW},
    {"Utage",               4, GUARD | MELEE | DPS | SURVIVAL},
    {"Cutter",              4, GUARD | MELEE | NUKER | DPS},
    {"Podenco",             4, SUPPORTER | RANGED | SLOW | HEALING},
    {"Click",               4, CASTER | RANGED | DPS | CROWD_CONTROL},
    {"Jaye",                4, SPECIALIST | MELEE | FAST_REDEPLOY | DPS},
    {"Aciddrop",            4, SNIPER | RANGED | DPS},
    {"Arene",               4, GUARD | MELEE | DPS},
    {"Bubble",              4, DEFENDER | MELEE | DEFENSE},
    {"Jackie",              4, GUARD | MELEE | DPS},
    {"Pinecone",            4, SNIPER | RANGED | AOE | DPS},
    {"Beanstalk",           4, VANGUARD | RANGED | DP_RECOVERY | SUMMON},
    {"Indigo",              4, CASTER | RANGED | DPS | CROWD_CONTROL},
    {"Indra",               5, GUARD | MELEE | DPS | SURVIVAL},
    {"Vulcan",              5, DEFENDER | MELEE | SURVIVAL | DEFENSE | DPS},
    {"Ptilopsis",           5, MEDIC | RANGED | HEALING | SUPPORT},
    {"Zima",                5, VANGUARD | MELEE | DP_RECOVERY | SUPPORT},
    {"Texas",               5, VANGUARD | MELEE | DP_RECOVERY | CROWD_CONTROL},
    {"Specter",             5, GUARD | MELEE | AOE | SURVIVAL},
    {"Blue Poison",         5, SNIPER | RANGED | DPS},
    {"Platinum",            5, SNIPER | RANGED | DPS},
    {"Meteorite",           5, SNIPER | RANGED | AOE | DEBUFF},
    {"Mayer",               5, SUPPORTER | RANGED | SUMMON | CROWD_CONTROL},
    {"Silence",             5, MEDIC | RANGED | HEALING},
    {"Warfarin",            5, MEDIC | RANGED | HEALING | SUPPORT},
    {"Nearl",               5, DEFENDER | MELEE | DEFENSE | HEALING},
    {"Projekt Red",         5, SPECIALIST | MELEE | FAST_REDEPLOY | CROWD_CONTROL},
    {"Liskarm",             5, DEFENDER | MELEE | DEFENSE | DPS},
    {"Croissant",           5, DEFENDER | MELEE | DEFENSE | SHIFT},
    {"Provence",            5, SNIPER | RANGED | DPS},
    {"Firewatch",           5, SNIPER | RANGED | DPS | NUKER},
    {"Cliffheart",          5, SPECIALIST | MELEE | SHIFT | DPS},
    {"Pramanix",            5, SUPPORTER | RANGED | DEBUFF},
    {"Istina",              5, SUPPORTER | RANGED | SLOW | DPS},
    {"Manticore",           5, SPECIALIST | MELEE | DPS | SURVIVAL},
    {"FEater",              5, SPECIALIST | MELEE | SHIFT | SLOW},
    {"Nightmare",           5, CASTER | RANGED | DPS | HEALING | SLOW},
    {"Swire",               5, GUARD | MELEE | DPS | SUPPORT},
    {"Glaucus",             5, SUPPORTER | RANGED | SLOW | CROWD_CONTROL},
    {"Astesia",             5, GUARD | MELEE | DPS | DEFENSE},
    {"Executor",            5, SNIPER | RANGED | AOE},
    {"Waai Fu",             5, SPECIALIST | MELEE | FAST_REDEPLOY | DEBUFF},
    {"GreyThroat",          5, SNIPER | RANGED | DPS},
    {"Reed",                5, VANGUARD | MELEE | DP_RECOVERY | DPS},
    {"Broca",               5, GUARD | MELEE | AOE | SURVIVAL},
    {"Hung",                5, DEFENDER | MELEE | DEFENSE | HEALING},
    {"Leizi",               5, CASTER | RANGED | DPS},
    {"Sesa",                5, SNIPER | RANGED | AOE | DEBUFF},
    {"Shamare",             5, SUPPORTER | RANGED | DEBUFF},
    {"Elysium",             5, VANGUARD | MELEE | DP_RECOVERY | SUPPORT},
    {"Asbestos",            5, DEFENDER | MELEE | DEFENSE | DPS},
    {"Tsukinogi",           5, SUPPORTER | RANGED | SUPPORT | SURVIVAL},
    {"Leonhardt",           5, CASTER | RANGED | AOE | NUKER},
    {"Ayerscarpe",          5, GUARD | MELEE | DPS | AOE},
    {"Andreana",            5, SNIPER | RANGED | DPS | SLOW},
    {"Chiave",              5, VANGUARD | MELEE | DP_RECOVERY | DPS},
    {"Beeswax",             5, CASTER | RANGED | AOE | DEFENSE},
    {"Flint",               5, GUARD | MELEE | DPS},
    {"April",               5, SNIPER | RANGED | DPS},
    {"Aosta",               5, SNIPER | RANGED | AOE},
    {"Whisperain",          5, MEDIC | RANGED | HEALING},
    {"Kafka",               5, SPECIALIST | MELEE | FAST_REDEPLOY | CROWD_CONTROL},
    {"Iris",                5, CASTER | RANGED | DPS},
    {"Mr. Nothing",         5, SPECIALIST | MELEE | FAST_REDEPLOY | DPS},
    {"Toddifons",           5, SNIPER | RANGED | DPS},
    {"Akafuyu",             5, GUARD | MELEE | SURVIVAL | DPS},
    {"Kirara",              5, SPECIALIST | MELEE | DPS | SURVIVAL},
    {"Exusiai",             6, SNIPER | RANGED | DPS},
    {"Siege",               6, VANGUARD | MELEE | DP_RECOVERY | DPS},
    {"Ifrit",               6, CASTER | RANGED | AOE | DEBUFF},
    {"Shining",             6, MEDIC | RANGED | HEALING | SUPPORT},
    {"Nightingale",         6, MEDIC | RANGED | HEALING | SUPPORT},
    {"Hoshiguma",           6, DEFENDER | MELEE | DEFENSE | DPS},
    {"Saria",               6, DEFENDER | MELEE | DEFENSE | HEALING | SUPPORT},
    {"SilverAsh",           6, GUARD | MELEE | DPS | SUPPORT},
    {"Skadi",               6, GUARD | MELEE | DPS | SURVIVAL},
    {"Ch'en",               6, GUARD | MELEE | NUKER | DPS},
    {"Schwarz",             6, SNIPER | RANGED | DPS},
    {"Hellagur",            6, GUARD | MELEE | DPS | SURVIVAL},
    {"Magallan",            6, SUPPORTER | RANGED | SUPPORT | SLOW | DPS},
    {"Mostima",             6, CASTER | RANGED | AOE | SUPPORT | CROWD_CONTROL},
    {"Blaze",               6, GUARD | MELEE | DPS | SURVIVAL},
    {"Aak",                 6, SPECIALIST | RANGED | SUPPORT | DPS},
    {"Ceobe",               6, CASTER | RANGED | DPS | CROWD_CONTROL},
    {"Bagpipe",             6, VANGUARD | MELEE | DP_RECOVERY | DPS},
    {"Phantom",             6, SPECIALIST | MELEE | FAST_REDEPLOY | CROWD_CONTROL | DPS},
    {"Weedy",               6, SPECIALIST | MELEE | SHIFT | DPS | CROWD_CONTROL},
    {"Rosa",                6, SNIPER | RANGED | DPS | CROWD_CONTROL},
    {"Suzuran",             6, SUPPORTER | RANGED | SLOW | SUPPORT | DPS},
    {"Thorns",              6, GUARD | MELEE | DPS | DEFENSE},
    {"Eunectes",            6, DEFENDER | MELEE | DPS | SURVIVAL | DEFENSE},
    {"Surtr",               6, GUARD | MELEE | DPS},
    {"Blemishine",          6, DEFENDER | MELEE | DEFENSE | HEALING | DPS},
    {"Mudrock",             6, DEFENDER | MELEE | SURVIVAL | DEFENSE | DPS},
    {"Mountain",            6, GUARD | MELEE | DPS | SURVIVAL},
    {"Archetto",            6, SNIPER | RANGED | DPS},
    {"Saga",                6, VANGUARD | MELEE | DP_RECOVERY | DPS},
    {"Passenger",           6, CASTER | RANGED | DPS},
    {"Kal'tsit",            6, MEDIC | RANGED | SUMMON | HEALING},
    {"Carnelian",           6, CASTER | RANGED | AOE | DEFENSE},
    {"Pallas",              6, GUARD | MELEE | DPS | SUPPORT},
};

uint32_t tag_bit(const std::string& name){
    for (const TagName& tag : TAG_NAMES){
        if (name == tag.name){
            return tag.tag;
        }
    }
    return 0;
}

//  Five and six stars have the tag of their rank too.
uint32_t all_tags(const Operator& one){
    return one.tags | (one.stars == 6 ? (uint32_t)TOP_OPERATOR : one.stars == 5 ? (uint32_t)SENIOR_OPERATOR : 0u);
}

}


const std::vector<std::string>& recruit_tags(){
    static const std::vector<std::string> names = []{
        std::vector<std::string> ret;
        for (const TagName& tag : TAG_NAMES){
            ret.emplace_back(tag.name);
        }
        return ret;
    }();
    return names;
}

std::optional<std::string> recruit_tag_of(const QString& text){
    //  Read without a mistake first: "Support" is not "Supporter".
    const QString plain = PhoneGame::plain(text);
    for (const TagName& tag : TAG_NAMES){
        if (plain == PhoneGame::plain(QString::fromLatin1(tag.name))){
            return std::string(tag.name);
        }
    }
    const PhoneGame::Screen line(QImage(2, 2, QImage::Format_RGB32), {PhoneGame::TextLine{text, 1, QRect(0, 0, 2, 2)}});
    std::optional<std::string> best;
    int fewest = 100;
    for (const TagName& tag : TAG_NAMES){
        const std::optional<PhoneGame::Found> found = line.find(QString::fromLatin1(tag.name));
        if (found && found->mistakes < fewest){
            fewest = found->mistakes;
            best = tag.name;
        }
    }
    return best;
}

RecruitChoice best_recruit_choice(const std::vector<std::string>& tags){
    std::vector<std::pair<std::string, uint32_t>> offered;
    for (const std::string& name : tags){
        if (const uint32_t bit = tag_bit(name)){
            offered.emplace_back(name, bit);
        }
    }

    RecruitChoice best;
    double best_share = 0;
    const uint32_t choices = 1u << std::min<size_t>(offered.size(), 8);
    for (uint32_t choice = 1; choice < choices; choice++){
        uint32_t wanted = 0;
        std::vector<std::string> names;
        for (size_t i = 0; i < offered.size(); i++){
            if (choice & (1u << i)){
                wanted |= offered[i].second;
                names.push_back(offered[i].first);
            }
        }
        if (names.size() > 3){
            continue;
        }
        std::vector<const Operator*> who;
        for (const Operator& one : OPERATORS){
            //  Nine hours: three stars at least, and six only with their tag.
            if (one.stars < 3 || (one.stars == 6 && !(wanted & TOP_OPERATOR))){
                continue;
            }
            if ((all_tags(one) & wanted) == wanted){
                who.push_back(&one);
            }
        }
        if (who.empty()){
            continue;
        }
        const auto fewest_stars = [](const Operator* a, const Operator* b){ return a->stars < b->stars; };
        const int stars = (*std::min_element(who.begin(), who.end(), fewest_stars))->stars;
        const auto above = std::count_if(who.begin(), who.end(), [&](const Operator* one){ return one->stars > stars; });
        const double share = (double)above / (double)who.size();
        const bool better = stars != best.stars ? stars > best.stars
            : share != best_share ? share > best_share
            : best.tags.empty() || names.size() < best.tags.size();
        //  (Three stars are what every choice gives: a tag is then only a chance of more.)
        if (!better || (stars == 3 && above == 0)){
            continue;
        }
        std::stable_sort(who.begin(), who.end(), [](const Operator* a, const Operator* b){ return a->stars > b->stars; });
        best.tags = std::move(names);
        best.stars = stars;
        best.operators.clear();
        for (const Operator* one : who){
            best.operators.emplace_back(one->name);
        }
        best_share = share;
    }
    return best;
}

std::string recruit_choice_text(const RecruitChoice& choice){
    if (choice.tags.empty()){
        return "no tag (3 stars at least)";
    }
    std::string text;
    for (const std::string& tag : choice.tags){
        text += (text.empty() ? "" : ", ") + tag;
    }
    text += ": at least " + std::to_string(choice.stars) + " stars (";
    for (size_t i = 0; i < choice.operators.size() && i < 6; i++){
        text += (i == 0 ? "" : ", ") + choice.operators[i];
    }
    return text + (choice.operators.size() > 6 ? ", ...)" : ")");
}

size_t recruit_operator_count(){
    return std::size(OPERATORS);
}


}
}
}

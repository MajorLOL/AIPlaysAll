/*  AIPlaysAll Arknights: the list of the player's operators
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <iterator>
#include <map>
#include <set>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include "AIPlaysAll_ArknightsPlay.h"
#include "AIPlaysAll_ArknightsOperators.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Arknights{

using namespace PhoneGame;


namespace{

const char* const GUARD = "Guard";
const char* const SNIPER = "Sniper";
const char* const DEFENDER = "Defender";
const char* const MEDIC = "Medic";
const char* const SUPPORTER = "Supporter";
const char* const CASTER = "Caster";
const char* const SPECIALIST = "Specialist";
const char* const VANGUARD = "Vanguard";

}

const std::vector<OperatorFact>& operator_facts(){
    static const std::vector<OperatorFact> facts{
        {"Aak",                         6, SPECIALIST},
        {"Angelina",                    6, SUPPORTER},
        {"Aphrissa",                    6, CASTER},
        {"Archetto",                    6, SNIPER},
        {"Ascalon",                     6, SPECIALIST},
        {"Ash",                         6, SNIPER},
        {"Astgenne the Lightchaser",    6, SUPPORTER},
        {"Bagpipe",                     6, VANGUARD},
        {"Bellone",                     6, GUARD},
        {"Blaze",                       6, GUARD},
        {"Blaze the Igniting Spark",    6, CASTER},
        {"Blemishine",                  6, DEFENDER},
        {"Carnelian",                   6, CASTER},
        {"Ceobe",                       6, CASTER},
        {"Ch'en",                       6, GUARD},
        {"Ch'en the Dawnstreak",        6, GUARD},
        {"Ch'en the Holungday",         6, SNIPER},
        {"Chongyue",                    6, GUARD},
        {"Civilight Eterna",            6, SUPPORTER},
        {"Closure",                     6, VANGUARD},
        {"Crownslayer",                 6, SPECIALIST},
        {"Degenbrecher",                6, GUARD},
        {"Dorothy",                     6, SPECIALIST},
        {"Dusk",                        6, CASTER},
        {"Ebenholz",                    6, CASTER},
        {"Ela",                         6, SPECIALIST},
        {"Entelechia",                  6, GUARD},
        {"Eunectes",                    6, DEFENDER},
        {"Executor the Ex Foedere",     6, GUARD},
        {"Exusiai",                     6, SNIPER},
        {"Exusiai the New Covenant",    6, SPECIALIST},
        {"Eyjafjalla",                  6, CASTER},
        {"Eyjafjalla the Hvít Aska",    6, MEDIC},
        {"Fartooth",                    6, SNIPER},
        {"Fiammetta",                   6, SNIPER},
        {"Flametail",                   6, VANGUARD},
        {"Gavial the Invincible",       6, GUARD},
        {"Gladiia",                     6, SPECIALIST},
        {"Gnosis",                      6, SUPPORTER},
        {"Goldenglow",                  6, CASTER},
        {"Haruka",                      6, SUPPORTER},
        {"Hellagur",                    6, GUARD},
        {"Ho'olheyak",                  6, CASTER},
        {"Hoederer",                    6, GUARD},
        {"Horn",                        6, DEFENDER},
        {"Hoshiguma",                   6, DEFENDER},
        {"Hoshiguma the Breacher",      6, DEFENDER},
        {"Ifrit",                       6, CASTER},
        {"Ines",                        6, VANGUARD},
        {"Irene",                       6, GUARD},
        {"Jessica the Liberated",       6, DEFENDER},
        {"Kal'tsit",                    6, MEDIC},
        {"Kal'tsit Esperanta",          6, MEDIC},
        {"Kirin R Yato",                6, SPECIALIST},
        {"Lappland the Decadenza",      6, CASTER},
        {"Lee",                         6, SPECIALIST},
        {"Leizi the Thunderbringer",    6, GUARD},
        {"Lemuen",                      6, SNIPER},
        {"Lessing",                     6, GUARD},
        {"Lin",                         6, CASTER},
        {"Ling",                        6, SUPPORTER},
        {"Logos",                       6, CASTER},
        {"Lumen",                       6, MEDIC},
        {"Magallan",                    6, SUPPORTER},
        {"Mantra",                      6, CASTER},
        {"Marcille",                    6, CASTER},
        {"Mechanist",                   6, DEFENDER},
        {"Mizuki",                      6, SPECIALIST},
        {"Mon3tr",                      6, MEDIC},
        {"Mostima",                     6, CASTER},
        {"Mountain",                    6, GUARD},
        {"Mudrock",                     6, DEFENDER},
        {"Muelsyse",                    6, VANGUARD},
        {"Młynar",                      6, GUARD},
        {"Narantuya",                   6, SNIPER},
        {"Nasti",                       6, SUPPORTER},
        {"Nearl the Radiant Knight",    6, GUARD},
        {"Necrass",                     6, CASTER},
        {"Nian",                        6, DEFENDER},
        {"Nightingale",                 6, MEDIC},
        {"Nymph",                       6, CASTER},
        {"Pallas",                      6, GUARD},
        {"Passenger",                   6, CASTER},
        {"Penance",                     6, DEFENDER},
        {"Pepe",                        6, GUARD},
        {"Phantom",                     6, SPECIALIST},
        {"Pozëmka",                     6, SNIPER},
        {"Pramanix the Prerita",        6, CASTER},
        {"Qiubai",                      6, GUARD},
        {"Raidian",                     6, SUPPORTER},
        {"Ray",                         6, SNIPER},
        {"Reed the Flame Shadow",       6, MEDIC},
        {"Rosa",                        6, SNIPER},
        {"Rosmontis",                   6, SNIPER},
        {"Saga",                        6, VANGUARD},
        {"Saileach",                    6, VANGUARD},
        {"Sakiko Togawa",               6, GUARD},
        {"Sankta Miksaparato",          6, DEFENDER},
        {"Saria",                       6, DEFENDER},
        {"Schwarz",                     6, SNIPER},
        {"Shining",                     6, MEDIC},
        {"Shu",                         6, DEFENDER},
        {"Siege",                       6, VANGUARD},
        {"Silence the Paradigmatic",    6, SUPPORTER},
        {"SilverAsh",                   6, GUARD},
        {"SilverAsh the Reignfrost",    6, VANGUARD},
        {"Skadi",                       6, GUARD},
        {"Skadi the Corrupting Heart",  6, SUPPORTER},
        {"Specter the Unchained",       6, SPECIALIST},
        {"Stainless",                   6, SUPPORTER},
        {"Surtr",                       6, GUARD},
        {"Suzuran",                     6, SUPPORTER},
        {"Swire the Elegant Wit",       6, SPECIALIST},
        {"Texas the Omertosa",          6, SPECIALIST},
        {"Thorns",                      6, GUARD},
        {"Thorns the Lodestar",         6, SPECIALIST},
        {"Titi",                        6, MEDIC},
        {"Tragodia",                    6, SUPPORTER},
        {"Typhon",                      6, SNIPER},
        {"Ulpianus",                    6, GUARD},
        {"Vigil",                       6, VANGUARD},
        {"Vina Victoria",               6, GUARD},
        {"Violet Mizutsune Orchid",     6, SNIPER},
        {"Virtuosa",                    6, SUPPORTER},
        {"Viviana",                     6, GUARD},
        {"Viy",                         6, CASTER},
        {"Vulpisfoglia",                6, VANGUARD},
        {"W",                           6, SNIPER},
        {"Wang",                        6, SPECIALIST},
        {"Weedy",                       6, SPECIALIST},
        {"Wiš'adel",                    6, SNIPER},
        {"Yu",                          6, DEFENDER},
        {"Zima the Raging Tide",        6, GUARD},
        {"Zuo Le",                      6, GUARD},
        {"Absinthe",                    5, CASTER},
        {"Akafuyu",                     5, GUARD},
        {"Alanna",                      5, SUPPORTER},
        {"Almond",                      5, SPECIALIST},
        {"Amiya",                       5, CASTER},
        {"Andreana",                    5, SNIPER},
        {"Aosta",                       5, SNIPER},
        {"April",                       5, SNIPER},
        {"Aroma",                       5, CASTER},
        {"Asbestos",                    5, DEFENDER},
        {"Ashlock",                     5, DEFENDER},
        {"Astesia",                     5, GUARD},
        {"Astgenne",                    5, CASTER},
        {"Aurora",                      5, DEFENDER},
        {"Ayerscarpe",                  5, GUARD},
        {"Bassline",                    5, DEFENDER},
        {"Beeswax",                     5, CASTER},
        {"Bena",                        5, SPECIALIST},
        {"Bibeak",                      5, GUARD},
        {"Bison",                       5, DEFENDER},
        {"Blacknight",                  5, VANGUARD},
        {"Blitz",                       5, DEFENDER},
        {"Blue Poison",                 5, SNIPER},
        {"Bobbing",                     5, SUPPORTER},
        {"Botani",                      5, SUPPORTER},
        {"Breeze",                      5, MEDIC},
        {"Brigid",                      5, SNIPER},
        {"Broca",                       5, GUARD},
        {"Bryophyta",                   5, GUARD},
        {"Cairn",                       5, DEFENDER},
        {"Cantabile",                   5, VANGUARD},
        {"Catherine",                   5, SUPPORTER},
        {"Cement",                      5, DEFENDER},
        {"Ceylon",                      5, MEDIC},
        {"Chiave",                      5, VANGUARD},
        {"Chilchuck",                   5, VANGUARD},
        {"Cliffheart",                  5, SPECIALIST},
        {"Coldshot",                    5, SNIPER},
        {"Corroserum",                  5, CASTER},
        {"Crackborne",                  5, DEFENDER},
        {"Croissant",                   5, DEFENDER},
        {"Czerny",                      5, DEFENDER},
        {"Dagda",                       5, GUARD},
        {"Delphine",                    5, CASTER},
        {"Diamante",                    5, CASTER},
        {"Doc",                         5, GUARD},
        {"Elysium",                     5, VANGUARD},
        {"Enforcer",                    5, SPECIALIST},
        {"Erato",                       5, SNIPER},
        {"Executor",                    5, SNIPER},
        {"Fang the Fire-Sharpened",     5, VANGUARD},
        {"FEater",                      5, SPECIALIST},
        {"Figurino",                    5, SPECIALIST},
        {"Firewatch",                   5, SNIPER},
        {"Firewhistle",                 5, DEFENDER},
        {"Flamebringer",                5, GUARD},
        {"Flint",                       5, GUARD},
        {"Folinic",                     5, MEDIC},
        {"Franka",                      5, GUARD},
        {"Frost",                       5, SPECIALIST},
        {"Fuze",                        5, GUARD},
        {"Glaucus",                     5, SUPPORTER},
        {"Gracebearer",                 5, GUARD},
        {"Grain Buds",                  5, SUPPORTER},
        {"Grani",                       5, VANGUARD},
        {"GreyThroat",                  5, SNIPER},
        {"Greyy the Lightningbearer",   5, SNIPER},
        {"Hadiya",                      5, GUARD},
        {"Harmonie",                    5, CASTER},
        {"Harold",                      5, MEDIC},
        {"Heavyrain",                   5, DEFENDER},
        {"Heidi",                       5, SUPPORTER},
        {"Hibiscus the Purifier",       5, MEDIC},
        {"Highmore",                    5, GUARD},
        {"Honeyberry",                  5, MEDIC},
        {"Hung",                        5, DEFENDER},
        {"Iana",                        5, SPECIALIST},
        {"Indra",                       5, GUARD},
        {"Insider",                     5, SNIPER},
        {"Iris",                        5, CASTER},
        {"Istina",                      5, SUPPORTER},
        {"Jieyun",                      5, SNIPER},
        {"Ju",                          5, SNIPER},
        {"Kafka",                       5, SPECIALIST},
        {"Kazemaru",                    5, SPECIALIST},
        {"Kestrel",                     5, VANGUARD},
        {"Kichisei",                    5, SNIPER},
        {"Kirara",                      5, SPECIALIST},
        {"Kjera",                       5, CASTER},
        {"Kroos the Keen Glint",        5, SNIPER},
        {"La Pluma",                    5, GUARD},
        {"Laios",                       5, GUARD},
        {"Lappland",                    5, GUARD},
        {"Lava the Purgatory",          5, CASTER},
        {"Leizi",                       5, CASTER},
        {"Leonhardt",                   5, CASTER},
        {"Leto",                        5, GUARD},
        {"Liskarm",                     5, DEFENDER},
        {"Lucilla",                     5, SUPPORTER},
        {"Lunacub",                     5, SNIPER},
        {"Manticore",                   5, SPECIALIST},
        {"Matsukiri",                   5, VANGUARD},
        {"Mayer",                       5, SUPPORTER},
        {"Melanite",                    5, SNIPER},
        {"Meteorite",                   5, SNIPER},
        {"Minimalist",                  5, CASTER},
        {"Mint",                        5, CASTER},
        {"Miss.Christine",              5, CASTER},
        {"Mitm",                        5, VANGUARD},
        {"Morgan",                      5, GUARD},
        {"Mr. Nothing",                 5, SPECIALIST},
        {"Mulberry",                    5, MEDIC},
        {"Mutsumi Wakaba",              5, SPECIALIST},
        {"Nearl",                       5, DEFENDER},
        {"Nightmare",                   5, CASTER},
        {"Nine-Colored Deer",           5, SUPPORTER},
        {"Nowell",                      5, MEDIC},
        {"Nyamu Yūtenji",               5, GUARD},
        {"Odda",                        5, GUARD},
        {"Paprika",                     5, MEDIC},
        {"Papyrus",                     5, MEDIC},
        {"Pedro",                       5, SUPPORTER},
        {"Perfumer the Distilled",      5, SUPPORTER},
        {"Philae",                      5, DEFENDER},
        {"Platinum",                    5, SNIPER},
        {"Poncirus",                    5, VANGUARD},
        {"Pramanix",                    5, SUPPORTER},
        {"Projekt Red",                 5, SPECIALIST},
        {"Provence",                    5, SNIPER},
        {"Proviso",                     5, SUPPORTER},
        {"Ptilopsis",                   5, MEDIC},
        {"Puzzle",                      5, VANGUARD},
        {"Qanipalaat",                  5, CASTER},
        {"Quercus",                     5, SUPPORTER},
        {"Rathalos S Noir Corne",       5, GUARD},
        {"Record Keeper",               5, MEDIC},
        {"Reed",                        5, VANGUARD},
        {"Ripresa",                     5, CASTER},
        {"Robin",                       5, SPECIALIST},
        {"Rockrock",                    5, CASTER},
        {"Rose Salt",                   5, MEDIC},
        {"Sand Reckoner",               5, SUPPORTER},
        {"Santalla",                    5, CASTER},
        {"Savage",                      5, GUARD},
        {"Scene",                       5, SUPPORTER},
        {"Senshi",                      5, DEFENDER},
        {"Sesa",                        5, SNIPER},
        {"Shalem",                      5, DEFENDER},
        {"Shamare",                     5, SUPPORTER},
        {"Sideroca",                    5, GUARD},
        {"Silence",                     5, MEDIC},
        {"Skybox",                      5, SNIPER},
        {"Skyfire",                     5, CASTER},
        {"Snow Hunter",                 5, SNIPER},
        {"Snowsant",                    5, SPECIALIST},
        {"Sora",                        5, SUPPORTER},
        {"Specter",                     5, GUARD},
        {"Spuria",                      5, SPECIALIST},
        {"Surfer",                      5, VANGUARD},
        {"Swire",                       5, GUARD},
        {"Tachanka",                    5, GUARD},
        {"Taraxacum",                   5, MEDIC},
        {"Tecno",                       5, CASTER},
        {"Tequila",                     5, GUARD},
        {"Texas",                       5, VANGUARD},
        {"Tin Man",                     5, SPECIALIST},
        {"Tippi",                       5, SPECIALIST},
        {"Toddifons",                   5, SNIPER},
        {"Tomimi",                      5, CASTER},
        {"Tsukinogi",                   5, SUPPORTER},
        {"Tuye",                        5, MEDIC},
        {"Uika Misumi",                 5, SUPPORTER},
        {"Ukusik",                      5, MEDIC},
        {"Umiri Yahata",                5, SPECIALIST},
        {"Underflow",                   5, DEFENDER},
        {"Valarqvin",                   5, SUPPORTER},
        {"Varkáris",                    5, GUARD},
        {"Vendela",                     5, MEDIC},
        {"Vetochki",                    5, DEFENDER},
        {"Vulcan",                      5, DEFENDER},
        {"Waai Fu",                     5, SPECIALIST},
        {"Wanqing",                     5, VANGUARD},
        {"Warfarin",                    5, MEDIC},
        {"Warmy",                       5, CASTER},
        {"Whislash",                    5, GUARD},
        {"Whisperain",                  5, MEDIC},
        {"Wild Mane",                   5, VANGUARD},
        {"Wind Chimes",                 5, GUARD},
        {"Windflit",                    5, SUPPORTER},
        {"Wulfenite",                   5, SPECIALIST},
        {"Xingzhu",                     5, SUPPORTER},
        {"Zima",                        5, VANGUARD},
        {"Zinogre S Catapult",          5, GUARD},
        {"Aciddrop",                    4, SNIPER},
        {"Akkord",                      4, CASTER},
        {"Ambriel",                     4, SNIPER},
        {"Arene",                       4, GUARD},
        {"Beanstalk",                   4, VANGUARD},
        {"Beehunter",                   4, GUARD},
        {"Bubble",                      4, DEFENDER},
        {"Caper",                       4, SNIPER},
        {"Chestnut",                    4, MEDIC},
        {"Click",                       4, CASTER},
        {"Contrail",                    4, SPECIALIST},
        {"Conviction",                  4, GUARD},
        {"Courier",                     4, VANGUARD},
        {"Cuora",                       4, DEFENDER},
        {"Cutter",                      4, GUARD},
        {"Deepcolor",                   4, SUPPORTER},
        {"Dobermann",                   4, GUARD},
        {"Dur-nar",                     4, DEFENDER},
        {"Earthspirit",                 4, SUPPORTER},
        {"Estelle",                     4, GUARD},
        {"Ethan",                       4, SPECIALIST},
        {"Frostleaf",                   4, GUARD},
        {"Gavial",                      4, MEDIC},
        {"Gitano",                      4, CASTER},
        {"Gravel",                      4, SPECIALIST},
        {"Greyy",                       4, CASTER},
        {"Gummy",                       4, DEFENDER},
        {"Haze",                        4, CASTER},
        {"Humus",                       4, GUARD},
        {"Indigo",                      4, CASTER},
        {"Jackie",                      4, GUARD},
        {"Jaye",                        4, SPECIALIST},
        {"Jessica",                     4, SNIPER},
        {"Luo Xiaohei",                 4, GUARD},
        {"Lutonada",                    4, DEFENDER},
        {"Matoimaru",                   4, GUARD},
        {"Matterhorn",                  4, DEFENDER},
        {"May",                         4, SNIPER},
        {"Meteor",                      4, SNIPER},
        {"Mousse",                      4, GUARD},
        {"Myrrh",                       4, MEDIC},
        {"Myrtle",                      4, VANGUARD},
        {"Perfumer",                    4, MEDIC},
        {"Pinecone",                    4, SNIPER},
        {"Podenco",                     4, SUPPORTER},
        {"Pudding",                     4, CASTER},
        {"Purestream",                  4, MEDIC},
        {"Quartz",                      4, GUARD},
        {"Roberta",                     4, SUPPORTER},
        {"Rope",                        4, SPECIALIST},
        {"Scavenger",                   4, VANGUARD},
        {"Shaw",                        4, SPECIALIST},
        {"Shirayuki",                   4, SNIPER},
        {"Snegurochka",                 4, VANGUARD},
        {"Sussurro",                    4, MEDIC},
        {"Totter",                      4, SNIPER},
        {"Utage",                       4, GUARD},
        {"Verdant",                     4, SPECIALIST},
        {"Vermeil",                     4, SNIPER},
        {"Vigna",                       4, VANGUARD},
        {"Windscoot",                   4, GUARD},
        {"Adnachiel",                   3, SNIPER},
        {"Ansel",                       3, MEDIC},
        {"Beagle",                      3, DEFENDER},
        {"Cardigan",                    3, DEFENDER},
        {"Catapult",                    3, SNIPER},
        {"Fang",                        3, VANGUARD},
        {"Hibiscus",                    3, MEDIC},
        {"Kroos",                       3, SNIPER},
        {"Lava",                        3, CASTER},
        {"Melantha",                    3, GUARD},
        {"Midnight",                    3, GUARD},
        {"Orchid",                      3, SUPPORTER},
        {"Plume",                       3, VANGUARD},
        {"Popukar",                     3, GUARD},
        {"Spot",                        3, DEFENDER},
        {"Steward",                     3, CASTER},
        {"Vanilla",                     3, VANGUARD},
        {"12F",                         2, CASTER},
        {"Durin",                       2, CASTER},
        {"Noir Corne",                  2, DEFENDER},
        {"Rangers",                     2, SNIPER},
        {"Yato",                        2, VANGUARD},
        {"'Justice Knight'",            1, SNIPER},
        {"Castle-3",                    1, GUARD},
        {"CONFESS-47",                  1, VANGUARD},
        {"Friston-3",                   1, DEFENDER},
        {"GALLUS²",                     1, CASTER},
        {"Lancet-2",                    1, MEDIC},
        {"PhonoR-0",                    1, SUPPORTER},
        {"Rhodes Island Recon",         1, VANGUARD},
        {"Terra Research Commission",   1, SNIPER},
        {"THRM-EX",                     1, SPECIALIST},
        {"U-Official",                  1, SUPPORTER},
    };
    return facts;
}


//  ---- What a level says

namespace{

//  The highest level of each Elite phase, by the number of stars.
const std::vector<int>& highest_levels(int stars){
    static const std::vector<int> LEVELS[] = {{30}, {30}, {40, 55}, {45, 60, 70}, {50, 70, 80}, {50, 80, 90}};
    return LEVELS[std::clamp(stars, 1, 6) - 1];
}

}

int highest_level(int stars){
    return highest_levels(stars).back();
}

std::optional<int> proven_elite(int stars, int level){
    const std::vector<int>& highest = highest_levels(stars);
    if (level < 1 || level > highest.back()){
        return std::nullopt;
    }
    //  Whoever is above the highest level of the phase before the last one is in the last one.
    if (highest.size() == 1 || level > highest[highest.size() - 2]){
        return (int)highest.size() - 1;
    }
    return std::nullopt;
}


//  ---- One page

namespace{


//  Under the bar at the top.
const Area CARDS{0, 0.08, 1, 1};

const std::vector<QString>& operator_names(){
    static const std::vector<QString> names = []{
        std::vector<QString> ret;
        for (const OperatorFact& one : operator_facts()){
            ret.emplace_back(QString::fromUtf8(one.name));
        }
        return ret;
    }();
    return names;
}

struct LevelOnPage{
    int level = 0;
    QRect box;
};
//  "90" and "LV90": a line with nothing else.
std::vector<LevelOnPage> levels_on(const Screen& screen){
    static const QRegularExpression level("^\\s*(?:[Ll][VvUu]\\.?\\s*)?([0-9OoIl]{1,2})\\s*$");
    std::vector<LevelOnPage> ret;
    for (const TextLine& line : screen.lines_in(CARDS)){
        const QRegularExpressionMatch m = level.match(line.text);
        if (!m.hasMatch()){
            continue;
        }
        QString number = m.captured(1);
        if (std::none_of(number.begin(), number.end(), [](QChar c){ return c.isDigit(); })){
            continue;
        }
        number.replace(QRegularExpression("[Oo]"), "0").replace(QRegularExpression("[Il]"), "1");
        const int value = number.toInt();
        if (value >= 1 && value <= 90){
            ret.push_back(LevelOnPage{value, line.box});
        }
    }
    return ret;
}

//  The things that stand on one height, from top to bottom.
template <typename Thing, typename Y>
std::vector<std::vector<Thing>> in_rows(std::vector<Thing> things, const Y& y, int apart){
    std::stable_sort(things.begin(), things.end(), [&](const Thing& a, const Thing& b){ return y(a) < y(b); });
    std::vector<std::vector<Thing>> ret;
    int last = 0;
    for (Thing& one : things){
        if (ret.empty() || y(one) - last > apart){
            ret.emplace_back();
        }
        last = y(one);
        ret.back().push_back(std::move(one));
    }
    return ret;
}


}   //  namespace


OperatorPage operators_on_page(const Screen& screen){
    OperatorPage page;
    const int height = screen.height();
    const auto name_y = [](const NameOnScreen& one){ return one.box.bottom(); };
    std::vector<std::vector<NameOnScreen>> rows = in_rows(names_on_screen(screen, operator_names(), CARDS), name_y, height / 25);
    size_t most = 0;
    for (const std::vector<NameOnScreen>& row : rows){
        most = std::max(most, row.size());
    }
    //  (A letter that was seen in a picture can be a name: there is an operator W.)
    std::erase_if(rows, [&](const std::vector<NameOnScreen>& row){ return row.size() * 4 < most; });
    if (rows.empty()){
        return page;
    }

    //  The levels that go with each row of names: above it, or on its height. Other numbers on a card (the rank of the skills)
    //  stand on a height of their own, and not on every card.
    const std::vector<LevelOnPage> levels = levels_on(screen);
    const auto level_y = [](const LevelOnPage& one){ return one.box.center().y(); };
    std::vector<std::vector<LevelOnPage>> levels_of;
    int from = 0;
    for (const std::vector<NameOnScreen>& row : rows){
        int bottom = 0;
        for (const NameOnScreen& one : row){
            bottom = std::max(bottom, one.box.bottom());
        }
        std::vector<LevelOnPage> here;
        std::copy_if(levels.begin(), levels.end(), std::back_inserter(here), [&](const LevelOnPage& one){
            return level_y(one) > from && level_y(one) <= bottom;
        });
        std::vector<LevelOnPage> best;
        for (std::vector<LevelOnPage>& one : in_rows(std::move(here), level_y, height / 60)){
            if (one.size() > best.size() || (one.size() == best.size() && one.front().box.height() > best.front().box.height())){
                best = std::move(one);
            }
        }
        std::stable_sort(best.begin(), best.end(), [](const LevelOnPage& a, const LevelOnPage& b){ return a.box.center().x() < b.box.center().x(); });
        levels_of.push_back(std::move(best));
        from = bottom;
    }

    //  How far the cards are apart: the levels stand at the same place of every card.
    std::vector<int> steps;
    for (const std::vector<LevelOnPage>& row : levels_of){
        for (size_t i = 1; i < row.size(); i++){
            const int step = row[i].box.center().x() - row[i - 1].box.center().x();
            if (step > height / 10){
                steps.push_back(step);
            }
        }
    }
    double pitch = 0;
    if (!steps.empty()){
        std::sort(steps.begin(), steps.end());
        const auto end = std::find_if(steps.begin(), steps.end(), [&](int step){ return step * 10 > steps.front() * 12; });
        pitch = steps[(size_t)((end - steps.begin()) / 2)];
    }

    int leftmost = screen.width();
    for (const std::vector<LevelOnPage>& row : levels_of){
        leftmost = row.empty() ? leftmost : std::min(leftmost, row.front().box.center().x());
    }

    size_t rows_with_levels = 0;
    size_t rows_that_start_with_a_name = 0;
    for (size_t r = 0; r < rows.size(); r++){
        const std::vector<NameOnScreen>& names = rows[r];
        const std::vector<LevelOnPage>& row = levels_of[r];
        if (pitch <= 0 || row.empty()){
            for (const NameOnScreen& one : names){
                OperatorCard card;
                card.who = one.sure ? &operator_facts()[one.index] : nullptr;
                card.row = (int)r;
                card.whole = false;
                if (card.who != nullptr){
                    page.cards.push_back(card);
                }
            }
            continue;
        }
        rows_with_levels++;
        //  The columns of all rows are the same ones.
        const double first = row.front().box.center().x() - std::round((row.front().box.center().x() - leftmost) / pitch) * pitch;
        std::map<int, OperatorCard> cards;
        const auto card_of = [&](int column) -> OperatorCard&{
            const auto [it, added] = cards.try_emplace(column);
            if (added){
                //  The level stands in the left part of the card.
                const double left = first + column * pitch - 0.2 * pitch;
                it->second.row = (int)r;
                it->second.column = column;
                it->second.whole = left >= 0 && left + pitch <= screen.width();
                const int top = names.front().box.top() - height / 25;
                it->second.place = QRect((int)left, top, (int)pitch, height / 10).intersected(screen.picture().rect());
            }
            return it->second;
        };
        for (const LevelOnPage& one : row){
            const double column = (one.box.center().x() - first) / pitch;
            if (std::abs(column - std::round(column)) <= 0.2){
                card_of((int)std::lround(column)).level = one.level;
            }
        }
        std::set<int> twice;
        for (const NameOnScreen& one : names){
            const int column = (int)std::floor((one.box.center().x() - first) / pitch + 0.2);
            OperatorCard& card = card_of(column);
            if (!one.sure){
                continue;
            }
            if (card.who != nullptr){
                //  Two names in one card: the levels do not say whose they are.
                twice.insert(column);
                OperatorCard second = card;
                second.who = &operator_facts()[one.index];
                second.level = std::nullopt;
                page.cards.push_back(second);
            }
            card.who = &operator_facts()[one.index];
        }
        for (const int column : twice){
            cards[column].level = std::nullopt;
        }
        rows_that_start_with_a_name += cards.begin()->first < 0 ? 1 : 0;
        //  There is no hole in a row: what was not read there is a card too.
        const int last = cards.rbegin()->first;
        for (int column = cards.begin()->first; column < last; column++){
            card_of(column);
        }
        for (const auto& one : cards){
            page.cards.push_back(one.second);
        }
    }
    page.level_after_name = rows_with_levels > 0 && rows_that_start_with_a_name == rows_with_levels;
    //  In the order of the page: a column at a time.
    std::stable_sort(page.cards.begin(), page.cards.end(), [](const OperatorCard& a, const OperatorCard& b){
        return a.column != b.column ? a.column < b.column : a.row < b.row;
    });
    return page;
}


//  ---- All of them

namespace{

//  Where a card is: so many steps to the right (or, below 0, to the left) of each one in its row whose name was read. That stays
//  the same while the list moves.
using Places = std::set<std::pair<const OperatorFact*, int>>;
Places places_of(const OperatorPage& page, const OperatorCard& card){
    Places ret;
    for (const OperatorCard& one : page.cards){
        if (one.who != nullptr && one.row == card.row && one.column != card.column){
            ret.emplace(one.who, card.column - one.column);
        }
    }
    return ret;
}
bool have_one_in_common(const Places& a, const Places& b){
    return std::any_of(a.begin(), a.end(), [&](const auto& place){ return b.contains(place); });
}

QStringList names_of(const OperatorPage& page){
    QStringList ret;
    for (const OperatorCard& card : page.cards){
        if (card.who != nullptr){
            ret << QString::fromUtf8(card.who->name);
        }
    }
    ret.sort();
    return ret;
}

}

OperatorList ArknightsPlayer::read_operators(){
    open("Operator", 45, [](const Screen& screen){
        return place_of(screen) != Place::HOME && names_of(operators_on_page(screen)).size() >= 2;
    }, "The Operator page");
    m_host.wait(1500);
    const auto swipe = [&](double x1, double x2){
        const Screen screen = m_host.look();
        const QPoint start = screen.at(x1, 0.55);
        const QPoint end = screen.at(x2, 0.55);
        //  (Slowly, so that the list does not fly on.)
        m_host.swipe(start.x(), start.y(), end.x(), end.y(), 900);
        m_host.wait(1300);
    };

    //  The start of the list first.
    QStringList before;
    for (int i = 0; i < 60; i++){
        const QStringList now = names_of(operators_on_page(look()));
        if (i > 0 && now == before){
            break;
        }
        before = now;
        swipe(0.30, 0.80);
    }

    struct Seen{
        const OperatorFact* who = nullptr;
        std::map<int, int> levels;      //  how often each one was read
    };
    std::vector<Seen> seen;
    std::map<const OperatorFact*, size_t> index;
    std::vector<Places> unread;     //  cards without a name
    Places read_after_all;
    bool row_unread = false;        //  a card with nobody in its row whose name was read
    int levels_read = 0;
    int levels_impossible = 0;
    bool levels_fit = true;

    const auto add = [&](OperatorPage& page, const Screen& screen, bool start){
        int added = 0;
        if (start && page.level_after_name){
            levels_fit = false;
        }
        for (OperatorCard& card : page.cards){
            if (card.who == nullptr && card.whole && !card.place.isEmpty()){
                //  That part once more by itself.
                std::vector<TextLine> lines = m_host.read(screen.picture().copy(card.place));
                for (TextLine& line : lines){
                    line.box.translate(card.place.topLeft());
                }
                const std::vector<NameOnScreen> names = names_on_screen(Screen(screen.picture(), std::move(lines)), operator_names());
                if (names.size() == 1 && names.front().sure){
                    card.who = &operator_facts()[names.front().index];
                }
            }
        }
        for (const OperatorCard& card : page.cards){
            const Places places = places_of(page, card);
            if (card.who == nullptr){
                if (!card.whole){
                    continue;       //  (it was, or will be, in the picture as a whole)
                }
                if (places.empty()){
                    row_unread = true;
                    continue;
                }
                Places one = places;
                for (auto it = unread.begin(); it != unread.end();){
                    if (have_one_in_common(*it, one)){
                        one.insert(it->begin(), it->end());
                        it = unread.erase(it);
                    }else{
                        ++it;
                    }
                }
                unread.push_back(std::move(one));
                continue;
            }
            read_after_all.insert(places.begin(), places.end());
            const auto [it, is_new] = index.try_emplace(card.who, seen.size());
            if (is_new){
                seen.push_back(Seen{card.who, {}});
                added++;
                happened(Event::OPERATOR);
            }
            if (card.level){
                levels_read++;
                if (*card.level > highest_level(card.who->stars)){
                    levels_impossible++;
                }else{
                    seen[it->second].levels[*card.level]++;
                }
            }
        }
        return added;
    };

    before.clear();
    int still = 0;
    int nothing_new = 0;
    int back = 0;
    for (int i = 0; i < 400 && still < 2 && nothing_new < 8; i++){
        Screen screen = look();
        OperatorPage page = operators_on_page(screen);
        const QStringList now = names_of(page);
        //  Nobody of the page before: the list went on too far, and someone may be in between.
        const bool jumped = i > 0 && !now.isEmpty() && std::none_of(now.begin(), now.end(), [&](const QString& name){ return before.contains(name); });
        if (jumped && back < 3){
            back++;
            swipe(0.40, 0.60);
            continue;
        }
        if (jumped){
            say("The list went on too fast: someone may be missing.", COLOR_ORANGE);
        }
        back = 0;
        int added = add(page, screen, i == 0);
        const bool gaps = std::any_of(page.cards.begin(), page.cards.end(), [](const OperatorCard& card){
            return card.whole && (card.who == nullptr || !card.level);
        });
        if (gaps && now != before){
            //  Something was not read: another picture may do better.
            m_host.wait(500);
            screen = look();
            page = operators_on_page(screen);
            added += add(page, screen, i == 0);
        }
        nothing_new = added > 0 ? 0 : nothing_new + 1;
        still = now == before ? still + 1 : 0;
        if (added > 0){
            say(QString("%1 operators so far.").arg(seen.size()));
        }
        before = now;
        swipe(0.75, 0.40);
    }

    OperatorList list;
    if (levels_impossible >= 3 && levels_impossible * 10 > levels_read){
        levels_fit = false;
    }
    if (!levels_fit){
        say("The levels do not fit the operators: they are left empty.", COLOR_ORANGE);
        m_host.keep_picture(m_host.picture(), "the levels of the operators");
    }
    for (const Seen& one : seen){
        OperatorEntry entry;
        entry.who = one.who;
        int most = 0;
        for (const auto& [level, times] : one.levels){
            if (levels_fit && times >= most){
                //  (Two levels that were read as often: neither.)
                entry.level = times > most ? std::optional<int>(level) : std::nullopt;
                most = times;
            }
        }
        if (entry.level){
            entry.elite = proven_elite(one.who->stars, *entry.level);
        }else if (one.who->stars <= 2){
            entry.elite = 0;
        }
        list.operators.push_back(entry);
    }
    for (const Places& one : unread){
        if (have_one_in_common(one, read_after_all)){
            continue;
        }
        list.not_read++;
        const auto nearest = std::min_element(one.begin(), one.end(), [](const auto& a, const auto& b){ return std::abs(a.second) < std::abs(b.second); });
        list.near_those << QString::fromUtf8(nearest->first->name);
    }
    if (row_unread){
        say("A whole row of cards could not be read: someone may be missing.", COLOR_ORANGE);
    }
    if (levels_read == 0){
        say("No level could be read. A card without a name that can be read is not noticed then.", COLOR_ORANGE);
    }
    return list;
}


//  ---- The files

QByteArray operators_csv(const OperatorList& list){
    //  (No name has a comma or a quotation mark in it: the test looks at that.)
    QByteArray ret = "Name,Stars,Class,Elite,Level\r\n";
    const auto number = [](const std::optional<int>& value){ return value ? QByteArray::number(*value) : QByteArray(); };
    for (const OperatorEntry& one : list.operators){
        ret += QByteArray(one.who->name) + ',' + QByteArray::number(one.who->stars) + ',' + one.who->job
            + ',' + number(one.elite) + ',' + number(one.level) + "\r\n";
    }
    return ret;
}

QByteArray operators_json(const OperatorList& list, const QDateTime& time){
    QJsonArray operators;
    for (const OperatorEntry& one : list.operators){
        operators.append(QJsonObject{
            {"name", QString::fromUtf8(one.who->name)},
            {"stars", one.who->stars},
            {"class", one.who->job},
            {"elite", one.elite ? QJsonValue(*one.elite) : QJsonValue()},
            {"level", one.level ? QJsonValue(*one.level) : QJsonValue()},
        });
    }
    return QJsonDocument(QJsonObject{
        {"game", "Arknights"},
        {"made", time.toString(Qt::ISODate)},
        {"cards_not_read", list.not_read},
        {"operators", operators},
    }).toJson();
}

QString save_operators(const OperatorList& list, const QString& folder, const QDateTime& time){
    if (!QDir().mkpath(folder)){
        return QString();
    }
    const QString name = QDir(folder).filePath("Operators-" + time.toString("yyyyMMdd-HHmmss"));
    const auto write = [](const QString& path, const QByteArray& text){
        QFile file(path);
        return file.open(QIODevice::WriteOnly) && file.write(text) == text.size();
    };
    return write(name + ".csv", operators_csv(list)) && write(name + ".json", operators_json(list, time)) ? name : QString();
}


}
}
}

/*  Pokemon Trade Guide
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <map>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Pokemon/Resources/Pokemon_PokemonSlugs.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryDexCollection.h"
#include "Pokemon_TradeGuide.h"

namespace PokemonAutomation{
namespace Pokemon{
namespace TradeGuide{


//  Feebas also evolves by its beauty in Brilliant Diamond and Shining Pearl, so
//  there it is not in the list. The Galarian Slowpoke evolves by a wreath, the
//  one of Kanto in a trade.
const std::vector<Game>& games(){
    static const std::vector<Game> GAMES{
    {
        "PokemonFRLG",
        {{
            {"firered", "FireRed", {
                "ekans", "arbok", "oddish", "gloom", "vileplume", "psyduck", "golduck", "growlithe", "arcanine",
                "shellder", "cloyster", "scyther", "electabuzz", "bellossom", "wooper", "quagsire", "murkrow",
                "qwilfish", "scizor", "delibird", "skarmory", "elekid",
            }, {}},
            {"leafgreen", "LeafGreen", {
                "sandshrew", "sandslash", "vulpix", "ninetales", "bellsprout", "weepinbell", "victreebel",
                "slowpoke", "slowbro", "staryu", "starmie", "magmar", "pinsir", "marill", "azumarill", "slowking",
                "misdreavus", "sneasel", "remoraid", "octillery", "mantine", "magby", "azurill",
            }, {}},
        }},
        {
            {{"bulbasaur", "ivysaur", "venusaur"}, {"charmander", "charmeleon", "charizard"}, {"squirtle", "wartortle", "blastoise"}},
            {{"omanyte", "omastar"}, {"kabuto", "kabutops"}},
            {{"hitmonlee"}, {"hitmonchan"}},
            {{"raikou"}, {"entei"}, {"suicune"}},
        },
        {
            {"kadabra", "alakazam", "", ""},
            {"machoke", "machamp", "", ""},
            {"graveler", "golem", "", ""},
            {"haunter", "gengar", "", ""},
            {"poliwhirl", "politoed", "King's Rock", ""},
            {"slowpoke", "slowking", "King's Rock", ""},
            {"onix", "steelix", "Metal Coat", ""},
            {"scyther", "scizor", "Metal Coat", ""},
            {"seadra", "kingdra", "Dragon Scale", ""},
            {"porygon", "porygon2", "Upgrade", ""},
            {"clamperl", "huntail", "Deep Sea Tooth", ""},
            {"clamperl", "gorebyss", "Deep Sea Scale", ""},
        },
        true
    },
    {
        "PokemonLGPE",
        {{
            {"lets-go-pikachu", "Let's Go, Pikachu!", {
                "sandshrew", "sandslash", "oddish", "gloom", "vileplume", "mankey", "primeape", "growlithe",
                "arcanine", "grimer", "muk", "scyther",
            }, {}},
            {"lets-go-eevee", "Let's Go, Eevee!", {
                "ekans", "arbok", "vulpix", "ninetales", "meowth", "persian", "bellsprout", "weepinbell",
                "victreebel", "koffing", "weezing", "pinsir",
            }, {}},
        }},
        {},
        {
            {"kadabra", "alakazam", "", ""},
            {"machoke", "machamp", "", ""},
            {"graveler", "golem", "", ""},
            {"haunter", "gengar", "", ""},
        },
        false
    },
    {
        "PokemonSwSh",
        {{
            {"sword", "Sword", {
                "farfetch-d", "pinsir", "omanyte", "omastar", "ho-oh", "seedot", "nuzleaf", "shiftry", "mawile",
                "solrock", "bagon", "shelgon", "salamence", "latios", "groudon", "dialga", "darumaka",
                "darmanitan", "scraggy", "scrafty", "gothita", "gothorita", "gothitelle", "rufflet", "braviary",
                "deino", "zweilous", "hydreigon", "tornadus", "reshiram", "swirlix", "slurpuff", "clauncher",
                "clawitzer", "xerneas", "passimian", "turtonator", "jangmo-o", "hakamo-o", "kommo-o", "solgaleo",
                "flapple", "sirfetch-d", "stonjourner", "zacian",
            }, {"Basculin (Red-Striped)", "Indeedee (male)"}},
            {"shield", "Shield", {
                "ponyta", "rapidash", "kabuto", "kabutops", "heracross", "corsola", "larvitar", "pupitar",
                "tyranitar", "lugia", "lotad", "lombre", "ludicolo", "sableye", "lunatone", "latias", "kyogre",
                "gible", "gabite", "garchomp", "croagunk", "toxicroak", "palkia", "solosis", "duosion",
                "reuniclus", "vullaby", "mandibuzz", "thundurus", "zekrom", "spritzee", "aromatisse", "skrelp",
                "dragalge", "goomy", "sliggoo", "goodra", "yveltal", "oranguru", "drampa", "lunala", "appletun",
                "cursola", "eiscue", "zamazenta",
            }, {"Basculin (Blue-Striped)", "Indeedee (female)"}},
        }},
        {
            {{"grookey", "thwackey", "rillaboom"}, {"scorbunny", "raboot", "cinderace"}, {"sobble", "drizzile", "inteleon"}},
            {{"regieleki"}, {"regidrago"}},
            {{"glastrier"}, {"spectrier"}},
        },
        {
            {"kadabra", "alakazam", "", ""},
            {"machoke", "machamp", "", ""},
            {"haunter", "gengar", "", ""},
            {"poliwhirl", "politoed", "King's Rock", ""},
            {"slowpoke", "slowking", "King's Rock", ""},
            {"onix", "steelix", "Metal Coat", ""},
            {"scyther", "scizor", "Metal Coat", ""},
            {"seadra", "kingdra", "Dragon Scale", ""},
            {"porygon", "porygon2", "Upgrade", ""},
            {"feebas", "milotic", "Prism Scale", ""},
            {"rhydon", "rhyperior", "Protector", ""},
            {"electabuzz", "electivire", "Electirizer", ""},
            {"magmar", "magmortar", "Magmarizer", ""},
            {"porygon2", "porygon-z", "Dubious Disc", ""},
            {"dusclops", "dusknoir", "Reaper Cloth", ""},
            {"boldore", "gigalith", "", ""},
            {"gurdurr", "conkeldurr", "", ""},
            {"karrablast", "escavalier", "", "shelmet"},
            {"shelmet", "accelgor", "", "karrablast"},
            {"spritzee", "aromatisse", "Sachet", ""},
            {"swirlix", "slurpuff", "Whipped Dream", ""},
            {"phantump", "trevenant", "", ""},
            {"pumpkaboo", "gourgeist", "", ""},
        },
        false
    },
    {
        "PokemonBDSP",
        {{
            {"brilliant-diamond", "Brilliant Diamond", {
                "caterpie", "metapod", "butterfree", "ekans", "arbok", "growlithe", "arcanine", "seel", "dewgong",
                "scyther", "electabuzz", "murkrow", "gligar", "scizor", "elekid", "raikou", "entei", "suicune",
                "larvitar", "pupitar", "tyranitar", "ho-oh", "seedot", "nuzleaf", "shiftry", "mawile", "zangoose",
                "solrock", "kecleon", "cranidos", "rampardos", "honchkrow", "stunky", "skuntank", "electivire",
                "gliscor", "dialga",
            }, {}},
            {"shining-pearl", "Shining Pearl", {
                "weedle", "kakuna", "beedrill", "sandshrew", "sandslash", "vulpix", "ninetales", "slowpoke",
                "slowbro", "magmar", "pinsir", "articuno", "zapdos", "moltres", "slowking", "misdreavus",
                "teddiursa", "ursaring", "stantler", "magby", "lugia", "lotad", "lombre", "ludicolo", "sableye",
                "seviper", "lunatone", "bagon", "shelgon", "salamence", "shieldon", "bastiodon", "mismagius",
                "glameow", "purugly", "magmortar", "palkia",
            }, {}},
        }},
        {
            {{"turtwig", "grotle", "torterra"}, {"chimchar", "monferno", "infernape"}, {"piplup", "prinplup", "empoleon"}},
        },
        {
            {"kadabra", "alakazam", "", ""},
            {"machoke", "machamp", "", ""},
            {"graveler", "golem", "", ""},
            {"haunter", "gengar", "", ""},
            {"poliwhirl", "politoed", "King's Rock", ""},
            {"slowpoke", "slowking", "King's Rock", ""},
            {"onix", "steelix", "Metal Coat", ""},
            {"scyther", "scizor", "Metal Coat", ""},
            {"seadra", "kingdra", "Dragon Scale", ""},
            {"porygon", "porygon2", "Upgrade", ""},
            {"clamperl", "huntail", "Deep Sea Tooth", ""},
            {"clamperl", "gorebyss", "Deep Sea Scale", ""},
            {"rhydon", "rhyperior", "Protector", ""},
            {"electabuzz", "electivire", "Electirizer", ""},
            {"magmar", "magmortar", "Magmarizer", ""},
            {"porygon2", "porygon-z", "Dubious Disc", ""},
            {"dusclops", "dusknoir", "Reaper Cloth", ""},
        },
        false
    },
    {
        "PokemonSV",
        {{
            {"scarlet", "Scarlet", {
                "gligar", "larvitar", "pupitar", "tyranitar", "cranidos", "rampardos", "drifloon", "drifblim",
                "stunky", "skuntank", "gliscor", "deino", "zweilous", "hydreigon", "skrelp", "dragalge",
                "oranguru", "cramorant", "stonjourner", "armarouge", "great-tusk", "scream-tail", "brute-bonnet",
                "flutter-mane", "slither-wing", "sandy-shocks", "roaring-moon", "koraidon", "walking-wake",
                "gouging-fire", "raging-bolt",
            }, {"Tauros (Paldean, Blaze Breed)", "Alolan Vulpix", "Alolan Ninetales"}},
            {"violet", "Violet", {
                "aipom", "misdreavus", "gulpin", "swalot", "bagon", "shelgon", "salamence", "shieldon",
                "bastiodon", "ambipom", "mismagius", "clauncher", "clawitzer", "passimian", "eiscue", "morpeko",
                "dreepy", "drakloak", "dragapult", "ceruledge", "iron-treads", "iron-bundle", "iron-hands",
                "iron-jugulis", "iron-moth", "iron-thorns", "iron-valiant", "miraidon", "iron-leaves",
                "iron-boulder", "iron-crown",
            }, {"Tauros (Paldean, Aqua Breed)", "Alolan Sandshrew", "Alolan Sandslash"}},
        }},
        {
            {{"sprigatito", "floragato", "meowscarada"}, {"fuecoco", "crocalor", "skeledirge"}, {"quaxly", "quaxwell", "quaquaval"}},
        },
        {
            {"graveler", "golem", "", ""},
            {"haunter", "gengar", "", ""},
            {"poliwhirl", "politoed", "King's Rock", ""},
            {"slowpoke", "slowking", "King's Rock", ""},
            {"scyther", "scizor", "Metal Coat", ""},
            {"seadra", "kingdra", "Dragon Scale", ""},
            {"porygon", "porygon2", "Upgrade", ""},
            {"feebas", "milotic", "Prism Scale", ""},
            {"rhydon", "rhyperior", "Protector", ""},
            {"electabuzz", "electivire", "Electirizer", ""},
            {"magmar", "magmortar", "Magmarizer", ""},
            {"porygon2", "porygon-z", "Dubious Disc", ""},
            {"dusclops", "dusknoir", "Reaper Cloth", ""},
            {"gurdurr", "conkeldurr", "", ""},
            {"phantump", "trevenant", "", ""},
        },
        true
    },
    {
        "PokemonLZA",
        {{
            {"legends-za", "Legends: Z-A", {}, {}},
            {},
        }},
        {},
        {
            {"kadabra", "alakazam", "", ""},
            {"machoke", "machamp", "", ""},
            {"haunter", "gengar", "", ""},
            {"slowpoke", "slowking", "King's Rock", ""},
            {"onix", "steelix", "Metal Coat", ""},
            {"scyther", "scizor", "Metal Coat", ""},
            {"porygon", "porygon2", "Upgrade", ""},
            {"feebas", "milotic", "Prism Scale", ""},
            {"porygon2", "porygon-z", "Dubious Disc", ""},
            {"spritzee", "aromatisse", "Sachet", ""},
            {"swirlix", "slurpuff", "Whipped Dream", ""},
            {"phantump", "trevenant", "", ""},
            {"pumpkaboo", "gourgeist", "", ""},
        },
        true
    },

    };
    return GAMES;
}

const Game* find_game(const std::string& id){
    for (const Game& game : games()){
        if (game.id == id){
            return &game;
        }
    }
    return nullptr;
}
int version_index(const Game& game, const std::string& version){
    for (int c = 0; c < 2; c++){
        if (!version.empty() && game.versions[(size_t)c].id == version){
            return c;
        }
    }
    return -1;
}


namespace{

bool contains(const std::vector<std::string>& list, const std::string& slug){
    return std::find(list.begin(), list.end(), slug) != list.end();
}

bool is_choice(const Game& game, const std::string& slug){
    for (const Choice& choice : game.choices){
        for (const std::vector<std::string>& line : choice){
            if (contains(line, slug)){
                return true;
            }
        }
    }
    return false;
}

}

Why why_trade(const Game& game, const std::string& version, const std::string& slug){
    const int index = version_index(game, version);
    for (int c = 0; c < 2; c++){
        if (c != index && contains(game.versions[(size_t)c].only, slug)){
            return Why::OTHER_VERSION;
        }
    }
    if (is_choice(game, slug)){
        return Why::CHOICE;
    }
    return evolution_to(game, slug) == nullptr ? Why::NO_TRADE : Why::EVOLUTION;
}

std::vector<Evolution> evolutions_of(const Game& game, const std::string& slug){
    std::vector<Evolution> ret;
    for (const Evolution& evolution : game.evolutions){
        if (evolution.from == slug){
            ret.push_back(evolution);
        }
    }
    return ret;
}
const Evolution* evolution_to(const Game& game, const std::string& slug){
    for (const Evolution& evolution : game.evolutions){
        if (evolution.to == slug){
            return &evolution;
        }
    }
    return nullptr;
}



namespace{

//  What one side misses, and how it can get it. False: it needs no trade.
bool make_wish(Wish& wish, const Game& game, const std::array<Save, 2>& saves, int side, const std::string& slug){
    const Save& own = saves[(size_t)side];
    const Save& other = saves[(size_t)(1 - side)];
    if (own.have.count(slug) != 0 || own.hold.count(slug) != 0){
        return false;
    }
    wish.slug = slug;
    wish.side = side;
    wish.why = why_trade(game, own.version, slug);
    if (wish.why == Why::NO_TRADE){
        return false;
    }

    //  The other one lends it.
    if (other.hold.count(slug) != 0){
        wish.give = slug;
        wish.from = 1 - side;
        return true;
    }
    //  Or it evolves on the way: its own one, which comes back as the new one.
    const Evolution* evolution = evolution_to(game, slug);
    if (evolution != nullptr){
        wish.item = evolution->item;
        wish.partner = evolution->partner;
        if (own.hold.count(evolution->from) != 0){
            wish.give = evolution->from;
            wish.from = side;
            return true;
        }
        //  One of the other side evolves when it arrives here.
        if (other.hold.count(evolution->from) != 0){
            wish.give = evolution->from;
            wish.from = 1 - side;
            return true;
        }
    }

    //  Nobody has it: where it can be had. What only the own version has can
    //  be caught here too; the rest comes from the other save.
    wish.first = evolution == nullptr ? slug : evolution->from;
    const int own_version = version_index(game, own.version);
    const bool here = evolution != nullptr &&
        why_trade(game, own.version, evolution->from) != Why::OTHER_VERSION &&
        (own_version >= 0 || !game.two_versions());
    wish.first_side = here ? side : 1 - side;
    return true;
}

}

std::vector<Wish> wishes(const Game& game, const std::array<Save, 2>& saves){
    std::set<std::string> slugs;
    for (const Version& version : game.versions){
        slugs.insert(version.only.begin(), version.only.end());
    }
    for (const Choice& choice : game.choices){
        for (const std::vector<std::string>& line : choice){
            slugs.insert(line.begin(), line.end());
        }
    }
    for (const Evolution& evolution : game.evolutions){
        slugs.insert(evolution.to);
    }

    //  Two saves of the same version cannot get each other's: then what only
    //  the other version has is left out.
    const int version0 = version_index(game, saves[0].version);
    const int version1 = version_index(game, saves[1].version);
    const bool same = version0 >= 0 && version0 == version1;

    std::vector<Wish> ret;
    for (const std::string& slug : slugs){
        for (int side = 0; side < 2; side++){
            Wish wish;
            if (!make_wish(wish, game, saves, side, slug)){
                continue;
            }
            if (same && !wish.ready() && wish.why == Why::OTHER_VERSION){
                continue;
            }
            ret.push_back(std::move(wish));
        }
    }
    const std::map<std::string, size_t>& dex = SLUGS_TO_NATIONAL_DEX();
    auto number = [&](const std::string& slug){
        auto iter = dex.find(slug);
        return iter == dex.end() ? (size_t)0 : iter->second;
    };
    std::stable_sort(ret.begin(), ret.end(), [&](const Wish& a, const Wish& b){
        if (a.ready() != b.ready()){
            return a.ready();
        }
        return number(a.slug) < number(b.slug);
    });
    return ret;
}



//  ---------------------------------------------------------------------
//  Tests
//  ---------------------------------------------------------------------

namespace{

class Test_Lists : public UnitTest{
public:
    Test_Lists()
        : UnitTest("Pokemon::TradeGuide - the lists")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::set<std::string>& all = ALL_POKEMON_SLUGS();
        for (const Game& game : games()){
            std::set<std::string> seen;
            std::string wrong;
            auto check = [&](const std::string& slug, bool once){
                if (all.find(slug) == all.end()){
                    wrong += " " + slug + " (not a species)";
                }else if (once && !seen.insert(slug).second){
                    wrong += " " + slug + " (twice)";
                }
            };
            for (const Version& version : game.versions){
                for (const std::string& slug : version.only){
                    check(slug, true);
                }
            }
            for (const Choice& choice : game.choices){
                for (const std::vector<std::string>& line : choice){
                    for (const std::string& slug : line){
                        check(slug, true);
                    }
                }
            }
            std::set<std::string> targets;
            for (const Evolution& evolution : game.evolutions){
                check(evolution.from, false);
                check(evolution.to, false);
                if (!evolution.partner.empty()){
                    check(evolution.partner, false);
                }
                if (!targets.insert(evolution.to).second){
                    wrong += " " + evolution.to + " (two ways)";
                }
                //  A version that lacks the one lacks the other.
                for (const Version& version : game.versions){
                    if (contains(version.only, evolution.from) && !contains(version.only, evolution.to)){
                        wrong += " " + evolution.to + " (only where " + evolution.from + " is)";
                    }
                }
            }
            if (!wrong.empty()){
                return "Wrong in the lists of " + game.id + ":" + wrong;
            }
        }
        return true;
    }
};

//  The collection is made from the game's own data: what a save of FireRed and
//  of LeafGreen can register without a trade, with each starter.
class Test_FireRed : public UnitTest{
public:
    Test_FireRed()
        : UnitTest("Pokemon::TradeGuide - FireRed and LeafGreen")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const Game* game = find_game("PokemonFRLG");
        if (game == nullptr){
            return "FireRed and LeafGreen are not there.";
        }
        size_t count = 0;
        const NintendoSwitch::PokemonFRLG::AutoStoryDex::CollectionEntry* entries =
            NintendoSwitch::PokemonFRLG::AutoStoryDex::collection(count);
        std::map<std::string, int> without_trade;
        for (size_t c = 0; c < count; c++){
            without_trade[entries[c].slug] = entries[c].available;
        }
        std::string wrong;
        for (const auto& [slug, available] : without_trade){
            const int in_version[2] = {available & 7, (available >> 3) & 7};
            for (size_t c = 0; c < 2; c++){
                const bool only = in_version[c] != 0 && in_version[1 - c] == 0;
                if (only != contains(game->versions[c].only, slug)){
                    wrong += " " + slug;
                }
            }
            const bool by_starter = (in_version[0] != 0 && in_version[0] != 7) || (in_version[1] != 0 && in_version[1] != 7);
            if (by_starter && !is_choice(*game, slug)){
                wrong += " " + slug + " (a choice)";
            }
            if (evolution_to(*game, slug) != nullptr){
                wrong += " " + slug + " (without a trade)";
            }
        }
        //  What is on a version's list and not in the collection evolves in a trade.
        for (const Version& version : game->versions){
            for (const std::string& slug : version.only){
                if (without_trade.count(slug) == 0 && evolution_to(*game, slug) == nullptr){
                    wrong += " " + slug + " (not in the game)";
                }
            }
        }
        if (!wrong.empty()){
            return "Not as in the game's data:" + wrong;
        }
        return true;
    }
};

class Test_Wishes : public UnitTest{
public:
    Test_Wishes()
        : UnitTest("Pokemon::TradeGuide - what two saves can do for each other")
    {}

    static const Wish* find(const std::vector<Wish>& list, const std::string& slug, int side){
        for (const Wish& wish : list){
            if (wish.slug == slug && wish.side == side){
                return &wish;
            }
        }
        return nullptr;
    }

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const Game& game = *find_game("PokemonFRLG");
        if (why_trade(game, "firered", "vulpix") != Why::OTHER_VERSION ||
            why_trade(game, "leafgreen", "vulpix") != Why::NO_TRADE ||
            why_trade(game, "", "vulpix") != Why::OTHER_VERSION ||
            why_trade(game, "firered", "gengar") != Why::EVOLUTION ||
            why_trade(game, "firered", "scizor") != Why::EVOLUTION ||
            why_trade(game, "leafgreen", "scizor") != Why::OTHER_VERSION ||
            why_trade(game, "firered", "squirtle") != Why::CHOICE ||
            why_trade(game, "firered", "pidgey") != Why::NO_TRADE
        ){
            return "why_trade() is wrong.";
        }
        if (evolutions_of(game, "clamperl").size() != 2 || !evolutions_of(game, "pidgey").empty()){
            return "evolutions_of() is wrong.";
        }

        const std::vector<Wish> list = wishes(game, {
            Save{"firered", {"charmander", "haunter", "ekans", "alakazam"}, {"haunter", "ekans"}},
            Save{"leafgreen", {"squirtle", "vulpix", "sandshrew"}, {"squirtle", "vulpix"}},
        });
        const Wish* vulpix = find(list, "vulpix", 0);
        if (vulpix == nullptr || vulpix->give != "vulpix" || vulpix->from != 1){
            return "LeafGreen can lend its Vulpix.";
        }
        if (find(list, "vulpix", 1) != nullptr || find(list, "alakazam", 0) != nullptr){
            return "What is in the Pokedex already is no wish.";
        }
        const Wish* sandshrew = find(list, "sandshrew", 0);
        if (sandshrew == nullptr || sandshrew->ready() || sandshrew->first != "sandshrew" || sandshrew->first_side != 1){
            return "LeafGreen has to catch a Sandshrew again.";
        }
        const Wish* gengar = find(list, "gengar", 0);
        if (gengar == nullptr || gengar->give != "haunter" || gengar->from != 0){
            return "FireRed's Haunter evolves.";
        }
        gengar = find(list, "gengar", 1);
        if (gengar == nullptr || gengar->give != "haunter" || gengar->from != 0){
            return "LeafGreen gets its Gengar from FireRed's Haunter.";
        }
        const Wish* scizor = find(list, "scizor", 1);
        if (scizor == nullptr || scizor->ready() || scizor->first != "scyther" || scizor->first_side != 0 || scizor->item != "Metal Coat"){
            return "LeafGreen's Scizor starts with FireRed's Scyther.";
        }
        const Wish* machamp = find(list, "machamp", 1);
        if (machamp == nullptr || machamp->ready() || machamp->first != "machoke" || machamp->first_side != 1){
            return "LeafGreen can catch its own Machoke.";
        }
        bool ready = true;
        for (const Wish& wish : list){
            if (wish.ready() && !ready){
                return "What can be traded now comes first.";
            }
            ready = wish.ready();
        }

        //  Two times FireRed: no Vulpix to be had.
        const std::vector<Wish> same = wishes(game, {Save{"firered", {}, {}}, Save{"firered", {}, {"kadabra"}}});
        if (find(same, "vulpix", 0) != nullptr || find(same, "alakazam", 0) == nullptr){
            return "Two saves of the same version were planned wrong.";
        }
        return true;
    }
};

}

void add_tests(UnitTestDatabase& database){
    database.add<Test_Lists>();
    database.add<Test_FireRed>();
    database.add<Test_Wishes>();
}


}
}
}

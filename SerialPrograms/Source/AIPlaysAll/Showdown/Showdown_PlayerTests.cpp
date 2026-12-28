/*  AIPlaysAll Pokemon Showdown: tests of the player
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The data, the damage against what Pokemon Showdown calculates, battles in the head
 *  from beginning to end, and what the player makes of the lines of a battle.
 *
 */

#include <algorithm>
#include <sstream>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Showdown_Battle.h"
#include "Showdown_Dex.h"
#include "Showdown_Player.h"
#include "Showdown_Search.h"
#include "Showdown_Tests.h"
#include "Showdown_Tracker.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Showdown{


namespace{


class Test_Data : public UnitTest{
public:
    Test_Data() : UnitTest("AIPlaysAll::Showdown_Data"){}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures;
        for (int table = 1; table <= Dex::CHAMPIONS; table++){
            const std::shared_ptr<const Dex> dex = Dex::get(table);
            const std::string name = "table " + std::to_string(table) + ": ";
            failures.check(dex->random_species().size() > 100, name + "the species of random teams");
            for (const uint16_t species : dex->random_species()){
                const std::vector<KnownSet>& sets = dex->sets(species, true);
                const Species& data = dex->species(species);
                failures.check(!sets.empty(), name + "sets of " + data.id);
                failures.check(data.exists && data.hp > 0 && data.types[0] != Type::NONE, name + "the data of " + data.id);
                failures.check(!sets.empty() && !sets[0].moves.empty() && sets[0].level > 0, name + "a set of " + data.id);
            }
        }
        const Dex& first = *Dex::get(1);
        const Dex& last = *Dex::get(9);
        failures.check(first.find_species("Pikachu") != 0 && first.find_species("Great Tusk") == 0, "who is in generation 1");
        failures.check(last.species(last.find_species("Great Tusk")).name == "Great Tusk", "a name with a space");
        failures.check(last.find_move("U-turn") == M::uturn && last.find_item("Life Orb") == I::lifeorb, "names of moves and items");
        failures.check(first.move(first.find_move("Bite")).type == Type::NORMAL && last.move(last.find_move("Bite")).type == Type::DARK, "the type of Bite");
        failures.check(first.effectiveness(Type::GHOST, Type::PSYCHIC) == 0 && last.effectiveness(Type::GHOST, Type::PSYCHIC) == 4, "Ghost against Psychic");
        failures.check(last.effectiveness(Type::DRAGON, Type::FAIRY) == 0, "Dragon against Fairy");

        //  Garchomp, level 78, 84 in everything: as in a random battle.
        const uint8_t evs[6] = {84, 84, 84, 84, 84, 84};
        const uint8_t ivs[6] = {31, 31, 31, 31, 31, 31};
        uint16_t stats[6];
        last.stats(last.find_species("Garchomp"), 78, evs, ivs, Nature(), stats);
        std::string text;
        for (const uint16_t stat : stats) text += std::to_string(stat) + " ";
        failures.same(text, "297 248 193 170 178 204 ", "the stats of Garchomp");
        return failures.result();
    }
};


//  What Showdown's own simulator gave (commit 3d04c82), the least and the most.
struct DamageMon{
    const char* species;
    uint8_t level;
    const char* ability;
    const char* item;
    const char* tera;
    const char* status;
    uint16_t hp, max_hp;
    uint16_t stats[5];
    int8_t boosts[5];
};
struct DamageCase{
    int table;
    const char* move;
    bool crit;
    const char* weather;
    const char* terrain;
    DamageMon attacker, defender;
    int least, most;
};
const DamageCase DAMAGE_CASES[] = {
    {1, "bodyslam", true, "", "",
        {"kabutops", 75, "", "", "", "", 244, 244, {247, 232, 179, 179, 194}, {0, 0, 0, 0, 0}},
        {"slowbro", 69, "", "", "", "", 27, 274, {109, 220, 179, 179, 110}, {0, 0, 0, 0, 0}},
        102, 120},
    {1, "hyperbeam", true, "", "",
        {"persian", 73, "", "", "", "", 245, 245, {175, 160, 167, 167, 240}, {0, 0, 0, 0, 0}},
        {"wigglytuff", 76, "", "", "", "", 166, 369, {182, 144, 151, 151, 144}, {0, 0, 0, 0, 0}},
        280, 330},
    {1, "blizzard", true, "", "",
        {"porygon", 76, "", "", "", "", 76, 255, {97, 182, 189, 189, 136}, {0, 0, 0, 0, 0}},
        {"dewgong", 74, "", "", "", "psn", 85, 286, {177, 192, 214, 214, 177}, {0, 0, 0, 0, 0}},
        28, 33},
    {2, "earthquake", false, "raindance", "",
        {"marowak", 65, "", "thickclub", "", "par", 213, 213, {169, 208, 130, 169, 123}, {1, 0, 0, 0, 0}},
        {"dunsparce", 77, "", "leftovers", "", "tox", 312, 312, {184, 184, 176, 176, 145}, {0, 0, 0, 0, 0}},
        197, 232},
    {2, "return", false, "sunnyday", "",
        {"dodrio", 69, "", "pinkbow", "", "", 225, 225, {220, 165, 151, 151, 207}, {0, 0, 0, 0, 0}},
        {"gligar", 73, "", "", "", "", 234, 234, {178, 223, 123, 167, 196}, {0, -1, 0, 0, 0}},
        125, 147},
    {2, "icebeam", true, "sandstorm", "",
        {"blastoise", 69, "", "leftovers", "", "", 75, 252, {183, 207, 186, 214, 176}, {0, 0, 0, 0, 0}},
        {"dragonite", 67, "", "leftovers", "", "tox", 250, 250, {242, 191, 201, 201, 174}, {0, 0, 0, 0, 0}},
        347, 408},
    {3, "earthquake", false, "hail", "",
        {"blaziken", 81, "blaze", "choiceband", "", "par", 183, 262, {241, 160, 225, 160, 176}, {0, 0, 0, 0, 0}},
        {"quagsire", 84, "waterabsorb", "leftovers", "", "", 89, 297, {191, 191, 157, 157, 107}, {0, 0, 0, 0, 0}},
        110, 130},
    {3, "hydropump", true, "sandstorm", "",
        {"feraligatr", 83, "torrent", "salacberry", "", "", 277, 277, {222, 214, 179, 185, 177}, {0, 0, 0, 0, 4}},
        {"clefable", 85, "cutecharm", "leftovers", "", "", 300, 300, {168, 173, 193, 202, 151}, {0, 0, 0, 0, 0}},
        193, 228},
    {3, "shadowball", false, "", "",
        {"raticate", 85, "guts", "choiceband", "", "", 232, 232, {186, 151, 133, 167, 214}, {0, 0, 0, 0, -3}},
        {"medicham", 81, "purepower", "leftovers", "", "", 230, 230, {144, 168, 144, 168, 176}, {0, 0, 0, 2, 0}},
        164, 194},
    {4, "closecombat", false, "raindance", "",
        {"hariyama", 85, "guts", "toxicorb", "", "", 115, 384, {253, 151, 117, 151, 134}, {0, 0, 0, 0, 0}},
        {"regirock", 84, "clearbody", "leftovers", "", "", 272, 272, {216, 384, 132, 216, 132}, {3, 0, 0, -2, 0}},
        146, 174},
    {4, "stoneedge", false, "sunnyday", "",
        {"swampert", 80, "torrent", "choicescarf", "", "", 130, 291, {222, 190, 182, 190, 142}, {0, 0, 0, 4, 0}},
        {"stantler", 87, "intimidate", "lifeorb", "", "", 269, 269, {215, 158, 198, 163, 198}, {0, 0, 0, 0, -2}},
        82, 97},
    {4, "flamethrower", false, "sunnyday", "",
        {"manectric", 82, "static", "choicespecs", "", "", 112, 249, {129, 145, 219, 146, 219}, {1, 0, -1, 0, 0}},
        {"arceusghost", 69, "multitype", "spookyplate", "", "", 84, 280, {170, 206, 206, 206, 206}, {0, 2, 0, -1, 0}},
        132, 156},
    {5, "earthquake", false, "sunnyday", "",
        {"stantler", 91, "intimidate", "choiceband", "", "par", 28, 281, {225, 165, 207, 170, 207}, {0, 0, 0, 0, 0}},
        {"mawile", 96, "intimidate", "leftovers", "", "slp", 251, 251, {218, 218, 160, 160, 150}, {0, 0, -3, 0, 0}},
        202, 238},
    {5, "dracometeor", false, "hail", "",
        {"flygon", 81, "levitate", "leftovers", "", "tox", 78, 262, {209, 176, 176, 176, 209}, {0, 0, 0, 4, 0}},
        {"lugia", 70, "multiscale", "leftovers", "", "", 79, 264, {131, 223, 167, 257, 195}, {-1, 0, 0, -1, 0}},
        126, 148},
    {6, "moonblast", false, "hail", "psychicterrain",
        {"diancie", 81, "clearbody", "leftovers", "", "", 149, 214, {209, 290, 209, 290, 128}, {-3, 0, 0, 0, 0}},
        {"deoxysdefense", 83, "pressure", "leftovers", "", "brn", 219, 219, {121, 313, 164, 313, 197}, {-2, 0, 0, 0, 0}},
        57, 67},
    {6, "knockoff", false, "raindance", "psychicterrain",
        {"blaziken", 76, "speedboost", "lifeorb", "", "", 247, 247, {226, 150, 211, 150, 166}, {0, 0, 0, -2, 0}},
        {"camerupt", 85, "solidrock", "cameruptite", "", "", 25, 258, {175, 168, 227, 176, 117}, {0, 0, 0, 0, -4}},
        62, 74},
    {6, "return", false, "sandstorm", "mistyterrain",
        {"sawsbuckwinter", 86, "sapsipper", "lifeorb", "", "psn", 27, 277, {221, 170, 152, 170, 213}, {4, 0, 0, -1, 4}},
        {"vigoroth", 88, "vitalspirit", "eviolite", "", "", 284, 284, {191, 191, 147, 147, 209}, {0, 0, 4, 0, 3}},
        285, 335},
    {7, "knockoff", true, "sunnyday", "",
        {"azumarill", 82, "hugepower", "choiceband", "", "", 29, 298, {129, 178, 146, 178, 129}, {0, 0, 0, 3, 0}},
        {"hitmontop", 90, "intimidate", "leftovers", "", "slp", 236, 236, {222, 222, 114, 249, 177}, {0, 0, 0, 0, 3}},
        73, 87},
    {7, "hiddenpowerrock", true, "", "electricterrain",
        {"wormadam", 100, "overcoat", "lifeorb", "", "", 84, 282, {123, 227, 215, 267, 129}, {0, 4, -2, 0, 0}},
        {"leafeon", 88, "chlorophyll", "lifeorb", "", "", 116, 258, {244, 279, 156, 165, 217}, {0, 0, 0, 0, 0}},
        110, 130},
    {7, "return", false, "hail", "mistyterrain",
        {"ambipom", 85, "technician", "silkscarf", "", "", 266, 266, {219, 161, 151, 161, 244}, {4, 0, 0, 0, 0}},
        {"torterra", 88, "overgrow", "leftovers", "", "brn", 31, 310, {242, 235, 182, 200, 149}, {-2, 0, -2, 1, 0}},
        313, 370},
    {8, "bodypress", false, "sandstorm", "electricterrain",
        {"registeel", 84, "clearbody", "chestoberry", "", "", 81, 272, {174, 300, 174, 300, 132}, {0, 0, 0, 0, 0}},
        {"tapubulu", 81, "grassysurge", "choiceband", "", "", 246, 246, {257, 233, 184, 201, 168}, {0, 0, 0, 0, 0}},
        31, 37},
    {8, "surf", false, "sunnyday", "grassyterrain",
        {"pikachu", 91, "lightningrod", "lightball", "", "tox", 212, 212, {152, 125, 143, 143, 216}, {0, 0, 0, 0, 0}},
        {"tornadus", 80, "defiant", "", "", "", 258, 258, {230, 158, 246, 174, 224}, {0, 0, 0, 0, 0}},
        48, 57},
    {8, "knockoff", true, "hail", "",
        {"obstagoon", 79, "guts", "flameorb", "", "", 27, 277, {188, 205, 140, 174, 196}, {0, 0, 4, 0, -4}},
        {"gardevoir", 81, "guts", "choicespecs", "", "", 170, 243, {110, 152, 249, 233, 176}, {0, 0, 0, 0, 0}},
        153, 181},
    {9, "earthquake", false, "raindance", "electricterrain",
        {"stantler", 90, "intimidate", "eviolite", "", "brn", 194, 278, {222, 163, 204, 168, 204}, {0, 0, 0, 0, 0}},
        {"qwilfishhisui", 83, "intimidate", "eviolite", "", "", 244, 244, {205, 189, 139, 139, 189}, {0, 0, 0, 0, 0}},
        51, 61},
    {9, "moonblast", true, "snowscape", "psychicterrain",
        {"clefable", 83, "magicguard", "lifeorb", "Steel", "", 293, 293, {164, 169, 205, 197, 147}, {0, 0, 0, -2, 0}},
        {"kyurem", 77, "pressure", "choicespecs", "Ground", "", 319, 319, {205, 183, 245, 183, 191}, {0, 0, 0, 0, 0}},
        187, 222},
    {9, "ivycudgel", false, "", "electricterrain",
        {"ogerponcornerstone", 76, "sturdy", "cornerstonemask", "", "slp", 172, 247, {226, 172, 135, 190, 211}, {0, -1, -2, 4, 0}},
        {"sudowoodo", 94, "rockhead", "leftovers", "", "tox", 284, 284, {241, 270, 110, 176, 110}, {0, 0, 0, 0, 0}},
        84, 99},
    {10, "closecombat", false, "snowscape", "psychicterrain",
        {"tauros", 52, "sheerforce", "lifeorb", "", "", 167, 167, {136, 130, 73, 104, 146}, {1, 0, 0, 4, 0}},
        {"furfrou", 56, "furcoat", "chestoberry", "", "tox", 125, 179, {123, 101, 106, 134, 148}, {0, 0, 0, 0, 0}},
        120, 143},
    {10, "moonblast", false, "snowscape", "psychicterrain",
        {"primarina", 51, "torrent", "choicescarf", "", "brn", 169, 169, {107, 107, 160, 149, 92}, {-2, 0, 0, 0, 0}},
        {"gogoat", 56, "sapsipper", "leftovers", "", "", 162, 232, {146, 103, 142, 124, 110}, {-3, 0, 0, 0, 0}},
        69, 82},
};

class Test_Damage : public UnitTest{
public:
    Test_Damage() : UnitTest("AIPlaysAll::Showdown_Damage"){}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures;
        for (const DamageCase& one : DAMAGE_CASES){
            const std::shared_ptr<const Dex> dex = Dex::get(one.table);
            Random random;
            Battle battle(*dex, random);
            State state;
            Build builds[2];
            for (int side = 0; side < 2; side++){
                const DamageMon& known = side == 0 ? one.attacker : one.defender;
                Build& build = builds[side];
                build.species = dex->find_species(known.species);
                build.level = known.level;
                build.ability = dex->find_ability(known.ability);
                build.item = dex->find_item(known.item);
                build.tera = Dex::find_type(known.tera);
                build.max_hp = known.max_hp;
                std::copy(known.stats, known.stats + 5, build.stats);
                const Species& species = dex->species(build.species);
                std::copy(species.types, species.types + 2, build.types);

                Mon& mon = state.sides[side].team[0];
                mon.build = &build;
                mon.hp = known.hp;
                mon.item = build.item;
                mon.ability_used = true;
                mon.terastallized = build.tera != Type::NONE;
                battle.put_in(state, side, 0);
                mon.status = status_of(known.status);
                Active& active = state.sides[side].active;
                std::copy(known.boosts, known.boosts + 5, active.boosts);
                active.weakened = one.table == 1 && mon.status == Status::BRN ? 1 : 0;
                active.fresh = false;
            }
            state.weather = weather_of(one.weather);
            state.terrain = terrain_of(one.terrain);
            const Damage damage = battle.damage(state, 0, dex->find_move(one.move), one.crit);
            failures.check(
                damage.least() == one.least && damage.most() == one.most,
                "table " + std::to_string(one.table) + ", " + one.move + " of " + one.attacker.species + " against " + one.defender.species + ": " +
                std::to_string(damage.least()) + " to " + std::to_string(damage.most()) + ", and not " + std::to_string(one.least) + " to " + std::to_string(one.most)
            );
        }
        return failures.result();
    }

private:
    static Status status_of(const std::string& id){
        return id == "brn" ? Status::BRN : id == "par" ? Status::PAR : id == "psn" ? Status::PSN : id == "tox" ? Status::TOX : id == "slp" ? Status::SLP : Status::NONE;
    }
    static Weather weather_of(const std::string& id){
        return
            id == "sunnyday" ? Weather::SUN : id == "raindance" ? Weather::RAIN : id == "sandstorm" ? Weather::SAND :
            id == "hail" ? Weather::HAIL : id == "snowscape" ? Weather::SNOW : Weather::NONE;
    }
    static Terrain terrain_of(const std::string& id){
        return
            id == "electricterrain" ? Terrain::ELECTRIC : id == "grassyterrain" ? Terrain::GRASSY :
            id == "mistyterrain" ? Terrain::MISTY : id == "psychicterrain" ? Terrain::PSYCHIC : Terrain::NONE;
    }
};


//  Whole battles between random teams, with whatever can be chosen.
class Test_Battles : public UnitTest{
public:
    Test_Battles() : UnitTest("AIPlaysAll::Showdown_Battles"){}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures;
        for (int table = 1; table <= Dex::CHAMPIONS; table++){
            const std::shared_ptr<const Dex> dex = Dex::get(table);
            Random random((uint64_t)table);
            int won[3] = {0, 0, 0};
            for (int count = 0; count < 40; count++){
                Builds builds(*dex);
                Battle battle(*dex, random);
                State state = random_teams(*dex, builds, random);
                battle.put_in(state, 0, 0);
                battle.put_in(state, 1, 0);
                battle.start(state);
                int plays = 0;
                for (; state.phase != Phase::END && plays < 3000; plays++){
                    uint8_t choices[2];
                    for (int side = 0; side < 2; side++){
                        uint8_t list[MAX_CHOICES];
                        const size_t many = battle.choices(state, side, list);
                        if (many == 0){
                            failures.check(false, "table " + std::to_string(table) + ": nothing to choose");
                            return failures.result();
                        }
                        choices[side] = list[random.below((int)many)];
                    }
                    battle.play(state, choices[0], choices[1]);
                    for (const Side& side : state.sides){
                        for (const Mon& mon : side.team){
                            if (mon.build != nullptr && mon.hp > mon.build->max_hp * 2){
                                failures.check(false, "table " + std::to_string(table) + ": more HP than there is");
                                return failures.result();
                            }
                        }
                    }
                }
                failures.check(state.phase == Phase::END, "table " + std::to_string(table) + ": the battle does not end");
                won[state.winner > 2 ? 2 : state.winner]++;
            }
            failures.check(won[0] >= 5 && won[1] >= 5, "table " + std::to_string(table) + ": both sides win now and then");
        }
        return failures.result();
    }

private:
    static State random_teams(const Dex& dex, Builds& builds, Random& random){
        State state;
        const std::vector<uint16_t>& pool = dex.random_species();
        for (Side& side : state.sides){
            for (Mon& mon : side.team){
                const uint16_t species = pool[(size_t)random.below((int)pool.size())];
                const std::vector<KnownSet>& sets = dex.sets(species, true);
                const Build* build = builds.make(species, sets[(size_t)random.below((int)sets.size())], 'M');
                mon.build = build;
                mon.hp = build->max_hp;
                mon.item = build->item;
                std::copy(build->pp, build->pp + 4, mon.pp);
            }
        }
        return state;
    }
};


//  Two turns, as the server tells them to the first of the two.
const char* const TEAM_OF_ROBOT =
    R"({"ident":"p1: Garchomp","details":"Garchomp, L75, M","condition":"%CONDITION%","active":true,"stats":{"atk":239,"def":186,"spa":164,"spd":171,"spe":197},)"
    R"("moves":["earthquake","stealthrock","outrage","swordsdance"],"baseAbility":"roughskin","item":"leftovers","pokeball":"pokeball","ability":"roughskin","teraType":"Steel","terastallized":""},)"
    R"({"ident":"p1: Vaporeon","details":"Vaporeon, L86, F","condition":"364/364","active":false,"stats":{"atk":116,"def":153,"spa":239,"spd":213,"spe":161},)"
    R"("moves":["scald","wish","protect","icebeam"],"baseAbility":"waterabsorb","item":"heavydutyboots","pokeball":"pokeball","ability":"waterabsorb","teraType":"Ghost","terastallized":""})";
const char* const MOVES_OF_ROBOT =
    R"({"move":"Earthquake","id":"earthquake","pp":16,"maxpp":16,"target":"allAdjacent","disabled":false},)"
    R"({"move":"Stealth Rock","id":"stealthrock","pp":31,"maxpp":32,"target":"foeSide","disabled":false},)"
    R"({"move":"Outrage","id":"outrage","pp":16,"maxpp":16,"target":"randomNormal","disabled":false},)"
    R"({"move":"Swords Dance","id":"swordsdance","pp":32,"maxpp":32,"target":"self","disabled":false})";

std::string request(const std::string& condition, int id){
    std::string team = TEAM_OF_ROBOT;
    const std::string mark = "%CONDITION%";
    team.replace(team.find(mark), mark.size(), condition);
    return
        std::string(R"(|request|{"active":[{"moves":[)") + MOVES_OF_ROBOT + R"(],"canTerastallize":"Steel"}],"side":{"name":"Robot","id":"p1","pokemon":[)" +
        team + "]},\"rqid\":" + std::to_string(id) + "}";
}
const char* const BEGINNING =
    "|player|p1|Robot|1|\n"
    "|player|p2|Ann|2|\n"
    "|teamsize|p1|2\n"
    "|teamsize|p2|3\n"
    "|gametype|singles\n"
    "|gen|9\n"
    "|tier|[Gen 9] Random Battle\n"
    "|start\n"
    "|switch|p1a: Garchomp|Garchomp, L75, M|286/286\n"
    "|switch|p2a: Gengar|Gengar, L83, F|100/100\n"
    "|turn|1\n";
const char* const FIRST_TURN =
    "|\n"
    "|move|p2a: Gengar|Will-O-Wisp|p1a: Garchomp\n"
    "|-status|p1a: Garchomp|brn\n"
    "|move|p1a: Garchomp|Stealth Rock|p2a: Gengar\n"
    "|-sidestart|p2: Ann|move: Stealth Rock\n"
    "|\n"
    "|-damage|p1a: Garchomp|269/286 brn|[from] brn\n"
    "|upkeep\n"
    "|turn|2\n";
const char* const SECOND_TURN =
    "|\n"
    "|switch|p2a: Blissey|Blissey, L84, F|100/100\n"
    "|-damage|p2a: Blissey|88/100|[from] Stealth Rock\n"
    "|move|p1a: Garchomp|Earthquake|p2a: Blissey\n"
    "|-damage|p2a: Blissey|60/100\n"
    "|\n"
    "|-heal|p1a: Garchomp|269/286 brn|[from] item: Leftovers\n"
    "|-heal|p2a: Blissey|66/100|[from] item: Leftovers\n"
    "|-damage|p1a: Garchomp|252/286 brn|[from] brn\n"
    "|upkeep\n"
    "|turn|3\n";

//  How often it was asked for a choice.
template <typename Reader>
int read_lines(Reader& reader, const std::string& text){
    int asked = 0;
    std::istringstream lines(text);
    for (std::string line; std::getline(lines, line);){
        asked += reader.line(line) ? 1 : 0;
    }
    return asked;
}


class Test_Tracker : public UnitTest{
public:
    Test_Tracker() : UnitTest("AIPlaysAll::Showdown_Tracker"){}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures;
        const std::shared_ptr<const Dex> dex = Dex::get(9);
        Tracker tracker(dex, true);
        failures.check(read_lines(tracker, BEGINNING) == 0, "nothing is asked before the request");
        failures.check(read_lines(tracker, request("286/286", 3)) == 1, "the request of turn 1");
        failures.check(tracker.asked() == Tracker::Asked::MOVE && tracker.request_id() == 3 && tracker.me() == 0, "what is asked");
        std::string options;
        for (const Choosable& one : tracker.options()) options += one.choice + ", ";
        failures.same(
            options,
            "move 1, move 1 terastallize, move 2, move 2 terastallize, move 3, move 3 terastallize, move 4, move 4 terastallize, switch 2, ",
            "the options"
        );
        read_lines(tracker, FIRST_TURN);
        read_lines(tracker, request("269/286 brn", 5));
        read_lines(tracker, SECOND_TURN);
        failures.check(read_lines(tracker, request("252/286 brn", 7)) == 1 && tracker.request_id() == 7, "the request of turn 3");
        failures.check(tracker.turn() == 3 && tracker.player(1) == "Ann", "the turn and the opponent");

        const std::string text = tracker.describe();
        for (const char* part : {"Gengar", "Will-O-Wisp", "Blissey, level 84, in the battle now, 66% HP", "holds Leftovers", "Stealth Rock", "burned", "1 that were not seen yet"}){
            failures.check(text.find(part) != std::string::npos, std::string("\"") + part + "\" is not in:\n" + text);
        }

        Random random;
        const std::unique_ptr<Worlds> worlds = tracker.worlds(8, random);
        failures.check(worlds->states.size() == 8, "8 worlds");
        for (const State& state : worlds->states){
            const Side& own = state.sides[0];
            const Side& foe = state.sides[1];
            failures.check(own.mon().hp == 252 && own.mon().status == Status::BRN && own.mon().build->stats[ATK] == 239, "its own Garchomp");
            failures.check(own.team[2].build == nullptr, "its own team has two");
            failures.check(foe.conditions[(size_t)SideCondition::STEALTH_ROCK] == 1 && own.conditions[(size_t)SideCondition::STEALTH_ROCK] == 0, "Stealth Rock");
            int others = 0;
            for (const Mon& mon : foe.team){
                if (mon.build == nullptr){
                    continue;
                }
                const std::string& id = dex->species(mon.build->species).id;
                if (&mon == &foe.mon()){
                    const int part = (int)mon.hp * 100 / mon.build->max_hp;
                    failures.check(id == "blissey" && mon.item == I::leftovers && part >= 64 && part <= 66, "Blissey, as it was seen");
                }else if (id == "gengar"){
                    const M* moves = mon.build->moves;
                    failures.check(std::find(moves, moves + 4, M::willowisp) != moves + 4, "Gengar, with the move that was seen");
                    failures.check(mon.hp == mon.build->max_hp, "Gengar was not hurt");
                }else{
                    others++;
                }
            }
            failures.check(others == 1, "one that was not seen yet");
        }
        read_lines(tracker, "|win|Ann\n");
        failures.check(tracker.ended && !tracker.tie && tracker.winner == "Ann", "who won");
        return failures.result();
    }
};


class Test_Player : public UnitTest{
public:
    Test_Player() : UnitTest("AIPlaysAll::Showdown_Player"){}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures;
        for (const char* format : {"gen1randombattle", "gen9randombattle", "gen9championsrandombattle", "gen9battlefactory", "[Gen 9] Random Battle"}){
            failures.check(BattlePlayer::why_not(format).empty() && !BattlePlayer::needs_team(format), std::string("can play, without a team: ") + format);
        }
        for (const char* format : {"gen9ou", "gen4uu", "gen1ubers", "gen9championsou"}){
            failures.check(BattlePlayer::why_not(format).empty() && BattlePlayer::needs_team(format), std::string("can play, with a team: ") + format);
        }
        for (const char* format : {
            "", "ou", "gen9randomdoublesbattle", "gen9vgc2026regi", "gen91v1", "gen9bssregi", "gen9nationaldex", "gen9almostanyability", "gen7letsgoou", "gen0ou",
        }){
            failures.check(!BattlePlayer::why_not(format).empty(), std::string("cannot play: ") + format);
        }

        PlayerSettings settings;
        settings.seconds = 0.1;
        settings.threads = 2;
        {
            BattlePlayer player("battle-gen9randombattle-7", settings);
            read_lines(player, BEGINNING);
            failures.check(player.decide().best().choice == "default", "nothing is asked: the server chooses");
            failures.check(read_lines(player, request("286/286", 3)) == 1, "the request of turn 1");
            Decision decision = player.decide();
            failures.check(decision.options.size() == 9 && decision.looked_at > 100, "looks at every option");
            double share = 0;
            for (const Option& option : decision.options){
                share += option.share;
                failures.check(option.win_chance >= 0 && option.win_chance <= 1 && !option.text.empty(), "the option " + option.choice);
            }
            failures.check(share > 0.99 && share < 1.01, "the parts are one together");
            const std::string best = decision.best().choice;
            player.refuse(best);
            decision = player.decide();
            failures.check(decision.options.size() == 8 && std::none_of(decision.options.begin(), decision.options.end(), [&](const Option& one){
                return one.choice == best;
            }), "what was refused is not an option any more");
            failures.same(player.foe_name(), "Ann", "the opponent");
            read_lines(player, "|win|Robot\n");
            failures.check(player.result().ended && player.result().won && player.result().turns == 1, "it won");
        }
        {
            //  The last one of the opponent, slower and nearly down: an attack wins, and anything else may lose.
            BattlePlayer player("battle-gen9randombattle-8", settings);
            std::string lines = BEGINNING;
            const std::string three = "|teamsize|p2|3";
            lines.replace(lines.find(three), three.size(), "|teamsize|p2|1");
            const std::string gengar = "Gengar, L83, F|100/100";
            lines.replace(lines.find(gengar), gengar.size(), "Magnezone, L83|4/100");
            read_lines(player, lines);
            read_lines(player, request("60/286", 3));
            const Decision decision = player.decide();
            const std::string choice = decision.best().choice.substr(0, 6);
            failures.check(
                (choice == "move 1" || choice == "move 3") && decision.best().win_chance > 0.9,
                "Earthquake or Outrage wins, and it chose " + decision.best().text
            );
        }
        return failures.result();
    }
};


}   //  namespace


void add_player_tests(UnitTestDatabase& database){
    database.add<Test_Data>();
    database.add<Test_Damage>();
    database.add<Test_Battles>();
    database.add<Test_Tracker>();
    database.add<Test_Player>();
}



}
}
}

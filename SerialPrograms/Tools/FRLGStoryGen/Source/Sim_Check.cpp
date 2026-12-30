/*  FRLG Story Generator: the rules of the battle simulations
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  sim-check: small battles whose result is known. The damage numbers were
 *  worked out by hand from pret/pokefirered (CalculateBaseDamage(),
 *  Cmd_typecalc()) for Pokemon without IVs, EVs and nature, with 12% off by
 *  the random roll (est_damage()'s).
 *
 */

#include <algorithm>
#include <cstdio>
#include "Sim.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Sim{


namespace{

class Check{
public:
    explicit Check(const Data& d) : data(d), rng(1) {}

    void equal(const char* what, double got, double want){
        checks++;
        if (got > want - 0.001 && got < want + 0.001) return;
        failed++;
        std::printf("WRONG: %s: %g, not %g\n", what, got, want);
    }
    void equal(const char* what, const std::string& got, const std::string& want){
        checks++;
        if (got == want) return;
        failed++;
        std::printf("WRONG: %s: \"%s\", not \"%s\"\n", what, got.c_str(), want.c_str());
    }

    Mon mon(const char* species, int level, const std::vector<std::string>& moves, const char* ability = ""){
        Mon out(data, species, level, moves, {});
        out.ability = ability;
        return out;
    }
    //  "att" uses the move until it hits (a miss changes nothing here).
    void hit(Mon& att, Mon& dfn, const char* move){
        for (int i = 0; i < 100 && dfn.hp == dfn.max_hp; i++){
            use_move(data, att, dfn, move, rng, true);
        }
    }

    void read_from_the_game();
    void badges();
    void struggle();
    void pp();
    void abilities();
    void stages();
    void foes_ability_found_out();
    void charging_move();
    void between_the_rooms();

    const Data& data;
    PyRandom rng;
    int checks = 0;
    int failed = 0;
};

void Check::read_from_the_game(){
    equal("BULBASAUR's ability", data.species("SPECIES_BULBASAUR").abilities.first, "OVERGROW");
    equal("LAPRAS's second ability", data.species("SPECIES_LAPRAS").abilities.second, "SHELL_ARMOR");
    equal("GENGAR's second ability", data.species("SPECIES_GENGAR").abilities.second, "");
    equal("CUT touches", data.move("MOVE_CUT").contact, true);
    equal("SURF touches", data.move("MOVE_SURF").contact, false);
    //  A trainer's Pokemon has the first of its two abilities.
    const std::vector<PartyMon>& lorelei = data.party(data.trainer("TRAINER_ELITE_FOUR_LORELEI").party);
    equal("Lorelei's LAPRAS", trainer_mon(data, lorelei.back()).ability, "WATER_ABSORB");
}

void Check::badges(){
    Mon charizard = mon("SPECIES_CHARIZARD", 74, {"MOVE_WING_ATTACK"});
    Mon venusaur = mon("SPECIES_VENUSAUR", 63, {"MOVE_STRENGTH"});
    Mon blastoise = mon("SPECIES_BLASTOISE", 60, {"MOVE_SURF"});
    equal("ATTACK, no badge", est_damage(data, charizard, venusaur, "MOVE_WING_ATTACK"), 121);
    equal("DEFENSE, no badge", est_damage(data, venusaur, charizard, "MOVE_STRENGTH"), 35);
    equal("SPEED, no badge", charizard.stat(SPE), 153);
    charizard.badges = 1;
    equal("ATTACK, BOULDER BADGE", est_damage(data, charizard, venusaur, "MOVE_WING_ATTACK"), 132);
    charizard.badges = 2;
    equal("SPEED, 2 badges", charizard.stat(SPE), 153);
    charizard.badges = 3;
    equal("SPEED, THUNDER BADGE", charizard.stat(SPE), 168);
    charizard.badges = 4;
    equal("DEFENSE, 4 badges", est_damage(data, venusaur, charizard, "MOVE_STRENGTH"), 35);
    charizard.badges = 5;
    equal("DEFENSE, SOUL BADGE", est_damage(data, venusaur, charizard, "MOVE_STRENGTH"), 32);
    charizard.badges = 6;
    equal("SP. DEF, 6 badges", est_damage(data, blastoise, charizard, "MOVE_SURF"), 110);
    charizard.badges = 7;
    equal("SP. DEF, VOLCANO BADGE", est_damage(data, blastoise, charizard, "MOVE_SURF"), 100);
}

void Check::struggle(){
    //  A NORMAL Pokemon against a GHOST: no type, no bonus.
    Mon raticate = mon("SPECIES_RATICATE", 50, {"MOVE_TACKLE", "MOVE_GROWL"});
    Mon gengar = mon("SPECIES_GENGAR", 50, {"MOVE_LICK"});
    equal("STRUGGLE", est_damage(data, raticate, gengar, "MOVE_STRUGGLE"), 27);
    raticate.ability = "ROCK_HEAD";     //  No help against its recoil.
    hit(raticate, gengar, "MOVE_STRUGGLE");
    const int dealt = gengar.max_hp - gengar.hp;
    equal("STRUGGLE hits a GHOST", dealt > 0, true);
    equal("STRUGGLE's recoil", raticate.max_hp - raticate.hp, dealt / 4);
    //  The recoil of the HP that were left, not of the damage.
    raticate.hp = raticate.max_hp;
    gengar.hp = 4;
    for (int i = 0; i < 100 && gengar.hp > 0; i++){
        use_move(data, raticate, gengar, "MOVE_STRUGGLE", rng, true);
    }
    equal("STRUGGLE's recoil on the last 4 HP", raticate.max_hp - raticate.hp, 1);
    //  Only without any PP.
    Mon onix = mon("SPECIES_ONIX", 50, {"MOVE_TACKLE"});
    raticate.pp = {{"MOVE_TACKLE", 1}, {"MOVE_GROWL", 1}};
    equal("the last PP", lead_choice(data, raticate, onix), "MOVE_TACKLE");
    raticate.pp = {{"MOVE_TACKLE", 0}, {"MOVE_GROWL", 1}};
    equal("no attack has PP", lead_choice(data, raticate, onix), "MOVE_GROWL");
    equal("... a trainer's Pokemon", trainer_choice(data, raticate, onix, rng), "MOVE_GROWL");
    raticate.pp = {{"MOVE_TACKLE", 0}, {"MOVE_GROWL", 0}};
    equal("no PP", lead_choice(data, raticate, onix), "MOVE_STRUGGLE");
    equal("... a trainer's Pokemon", trainer_choice(data, raticate, onix, rng), "MOVE_STRUGGLE");
}

void Check::pp(){
    Mon charizard = mon("SPECIES_CHARIZARD", 74, {"MOVE_FLY", "MOVE_WING_ATTACK"});
    Mon venusaur = mon("SPECIES_VENUSAUR", 63, {"MOVE_STRENGTH"});
    use_move(data, charizard, venusaur, "MOVE_WING_ATTACK", rng, true);
    equal("WING ATTACK costs 1 PP", charizard.pp_get("MOVE_WING_ATTACK", -1), 34);
    use_move(data, charizard, venusaur, "MOVE_FLY", rng, true);
    use_move(data, charizard, venusaur, "MOVE_FLY", rng, true);
    equal("FLY, both turns, costs 1 PP", charizard.pp_get("MOVE_FLY", -1), 14);
}

void Check::abilities(){
    //  No damage at all, and WATER ABSORB heals a quarter.
    Mon dugtrio = mon("SPECIES_DUGTRIO", 50, {"MOVE_EARTHQUAKE"});
    Mon gengar = mon("SPECIES_GENGAR", 50, {"MOVE_LICK"}, "LEVITATE");
    for (int i = 0; i < 5; i++) use_move(data, dugtrio, gengar, "MOVE_EARTHQUAKE", rng, true);
    equal("LEVITATE", gengar.hp, gengar.max_hp);
    Mon blastoise = mon("SPECIES_BLASTOISE", 60, {"MOVE_SURF"}, "TORRENT");
    Mon lapras = mon("SPECIES_LAPRAS", 60, {"MOVE_SURF"}, "WATER_ABSORB");
    lapras.hp = 100;
    use_move(data, blastoise, lapras, "MOVE_SURF", rng, true);
    equal("WATER ABSORB", lapras.hp, 100 + 226 / 4);
    Mon charizard = mon("SPECIES_CHARIZARD", 60, {"MOVE_FLAMETHROWER"}, "BLAZE");
    Mon flareon = mon("SPECIES_FLAREON", 58, {"MOVE_FLAMETHROWER"}, "FLASH_FIRE");
    Mon machamp = mon("SPECIES_MACHAMP", 56, {"MOVE_CROSS_CHOP"}, "GUTS");
    equal("before FLASH FIRE", est_damage(data, flareon, machamp, "MOVE_FLAMETHROWER"), 73);
    use_move(data, charizard, flareon, "MOVE_FLAMETHROWER", rng, true);
    equal("FLASH FIRE", flareon.hp, flareon.max_hp);
    equal("after FLASH FIRE", est_damage(data, flareon, machamp, "MOVE_FLAMETHROWER"), 109);

    //  More or less damage.
    Mon dewgong = mon("SPECIES_DEWGONG", 60, {"MOVE_SURF"});
    equal("FLAMETHROWER", est_damage(data, charizard, dewgong, "MOVE_FLAMETHROWER"), 75);
    equal("CROSS CHOP", est_damage(data, machamp, dewgong, "MOVE_CROSS_CHOP"), 152.8);
    dewgong.ability = "THICK_FAT";
    equal("... on THICK FAT", est_damage(data, charizard, dewgong, "MOVE_FLAMETHROWER"), 36);
    machamp.status = "brn";
    equal("... with GUTS and a burn", est_damage(data, machamp, dewgong, "MOVE_CROSS_CHOP"), 228);
    Mon arcanine = mon("SPECIES_ARCANINE", 60, {"MOVE_BITE"});
    blastoise.hp = 164 / 3 + 1;
    equal("SURF", est_damage(data, blastoise, arcanine, "MOVE_SURF"), 142);
    blastoise.hp = 164 / 3;
    equal("... with TORRENT", est_damage(data, blastoise, arcanine, "MOVE_SURF"), 211);

    //  Never a critical hit: SLASH on 200 CLOYSTERs.
    Mon persian = mon("SPECIES_PERSIAN", 50, {"MOVE_SLASH"});
    int most = 0;
    for (int i = 0; i < 200; i++){
        Mon cloyster = mon("SPECIES_CLOYSTER", 50, {"MOVE_SURF"}, "SHELL_ARMOR");
        use_move(data, persian, cloyster, "MOVE_SLASH", rng, true);
        most = std::max(most, cloyster.max_hp - cloyster.hp);
    }
    equal("SHELL ARMOR", most <= est_damage(data, persian, mon("SPECIES_CLOYSTER", 50, {}), "MOVE_SLASH") / 0.88 + 1, true);

    //  Status.
    Mon hitmonlee = mon("SPECIES_HITMONLEE", 50, {"MOVE_MEGA_KICK"}, "LIMBER");
    Mon alakazam = mon("SPECIES_ALAKAZAM", 50, {"MOVE_PSYCHIC"}, "SYNCHRONIZE");
    for (int i = 0; i < 20; i++){
        use_move(data, charizard, hitmonlee, "MOVE_THUNDER_WAVE", rng, true);
        if (alakazam.status.empty()) use_move(data, charizard, alakazam, "MOVE_TOXIC", rng, true);
    }
    equal("LIMBER", hitmonlee.status, "");
    equal("TOXIC", alakazam.status, "tox");
    equal("SYNCHRONIZE", charizard.status, "psn");
    Mon raichu = mon("SPECIES_RAICHU", 50, {"MOVE_SPARK"}, "STATIC");
    int paralyzed = 0;
    for (int i = 0; i < 3000; i++){
        raichu.hp = raichu.max_hp;
        Mon slasher = persian;
        use_move(data, slasher, raichu, "MOVE_SLASH", rng, true);
        if (slasher.status == "par") paralyzed++;
    }
    equal("STATIC, one time in three", paralyzed > 900 && paralyzed < 1100, true);
    //  An ELECTRIC Pokemon is not safe from paralysis here.
    raichu.hp = raichu.max_hp;
    use_move(data, charizard, raichu, "MOVE_THUNDER_WAVE", rng, true);
    equal("THUNDER WAVE on RAICHU", raichu.status, "par");
    //  SHIELD DUST: no status and no flinch, but the stat stages do go down.
    Mon venomoth = mon("SPECIES_VENOMOTH", 50, {"MOVE_PSYBEAM"}, "SHIELD_DUST");
    int hurt = 0;
    for (int i = 0; i < 200; i++){
        venomoth.hp = venomoth.max_hp;
        use_move(data, persian, venomoth, "MOVE_BITE", rng, true);
        venomoth.hp = venomoth.max_hp;
        use_move(data, charizard, venomoth, "MOVE_BODY_SLAM", rng, true);
        if (venomoth.flinch || !venomoth.status.empty()) hurt++;
    }
    equal("SHIELD DUST", hurt, 0);
    for (int i = 0; i < 20 && venomoth.stage[S_SPE] == 0; i++){
        venomoth.hp = venomoth.max_hp;
        use_move(data, blastoise, venomoth, "MOVE_ICY_WIND", rng, true);
    }
    equal("... and ICY WIND's SPEED", venomoth.stage[S_SPE], -1);
    //  A miss comes before WATER ABSORB: HYDRO PUMP, 80%.
    int healed = 0;
    for (int i = 0; i < 1000; i++){
        lapras.hp = 1;
        use_move(data, blastoise, lapras, "MOVE_HYDRO_PUMP", rng, true);
        if (lapras.hp > 1) healed++;
    }
    equal("WATER ABSORB, not when the move misses", healed > 750 && healed < 850, true);
    //  Nothing hits a Pokemon high up, also not a move that never misses.
    Mon pidgeot = mon("SPECIES_PIDGEOT", 50, {"MOVE_FLY"});
    use_move(data, pidgeot, persian, "MOVE_FLY", rng, true);
    use_move(data, persian, pidgeot, "MOVE_SWIFT", rng, false);
    equal("SWIFT at a Pokemon in the air", pidgeot.hp, pidgeot.max_hp);
}

void Check::stages(){
    Mon charizard = mon("SPECIES_CHARIZARD", 74, {"MOVE_WING_ATTACK"});
    Mon arbok = mon("SPECIES_ARBOK", 56, {"MOVE_BITE"}, "INTIMIDATE");
    Mon gengar = mon("SPECIES_GENGAR", 58, {"MOVE_LICK"}, "LEVITATE");
    comes_in(arbok, charizard);
    equal("INTIMIDATE", charizard.stage[S_ATK], -1);
    charizard.confused = 3;
    charizard.trapped = 3;
    charizard.new_foe();
    comes_in(gengar, charizard);
    equal("the next foe: the stage stays", charizard.stage[S_ATK], -1);
    equal("... and the confusion", charizard.confused, 3);
    equal("... FIRE SPIN ends", charizard.trapped, 0);
    charizard.reset_volatile();
    equal("switched: the stage is gone", charizard.stage[S_ATK], 0);
}

//  Moves that an ability makes useless are found out, as the program does.
void Check::foes_ability_found_out(){
    Mon vaporeon = mon("SPECIES_VAPOREON", 58, {"MOVE_SURF", "MOVE_BITE"}, "WATER_ABSORB");
    Mon lapras = mon("SPECIES_LAPRAS", 60, {"MOVE_SURF"}, "WATER_ABSORB");
    //  (Not very effective, but better than BITE by the program's value.)
    const char* expected[] = {"MOVE_SURF", "MOVE_BITE", "MOVE_SURF", "MOVE_BITE", "MOVE_BITE"};
    for (const char* want : expected){
        const std::string move = lead_choice(data, vaporeon, lapras);
        equal("the move against WATER ABSORB", move, want);
        lapras.hp = lapras.max_hp;
        use_move(data, vaporeon, lapras, move, rng, true);
    }
    vaporeon.pp = {{"MOVE_SURF", 3}, {"MOVE_BITE", 0}};
    equal("nothing else left", lead_choice(data, vaporeon, lapras), "MOVE_SURF");
    //  A trainer's Pokemon knows it from the start (AI_CheckBadMove).
    lapras = mon("SPECIES_LAPRAS", 60, {"MOVE_SURF", "MOVE_BITE"});
    int surfs = 0;
    for (int i = 0; i < 50; i++){
        if (trainer_choice(data, lapras, vaporeon, rng) == "MOVE_SURF") surfs++;
    }
    equal("a trainer's SURF on WATER ABSORB", surfs, 0);
}

//  A move that charges first only where it is clearly the strongest, as the
//  program does.
void Check::charging_move(){
    Mon venusaur = mon("SPECIES_VENUSAUR", 70, {"MOVE_SOLAR_BEAM", "MOVE_RAZOR_LEAF", "MOVE_CUT"});
    Mon slowbro = mon("SPECIES_SLOWBRO", 52, {"MOVE_SURF"});
    equal("RAZOR LEAF before SOLARBEAM", lead_choice(data, venusaur, slowbro), "MOVE_RAZOR_LEAF");
    venusaur.pp = {{"MOVE_SOLAR_BEAM", 10}, {"MOVE_RAZOR_LEAF", 0}, {"MOVE_CUT", 30}};
    equal("SOLARBEAM before CUT", lead_choice(data, venusaur, slowbro), "MOVE_SOLAR_BEAM");
    //  LEVITATE: not EARTHQUAKE, though POISON is weak to it.
    venusaur = mon("SPECIES_VENUSAUR", 70, {"MOVE_EARTHQUAKE", "MOVE_RAZOR_LEAF", "MOVE_CUT"});
    equal("not EARTHQUAKE at LEVITATE",
          lead_choice(data, venusaur, mon("SPECIES_GENGAR", 58, {"MOVE_LICK"}, "LEVITATE")), "MOVE_RAZOR_LEAF");
}

void Check::between_the_rooms(){
    std::vector<Mon> team = {
        mon("SPECIES_CHARIZARD", 74, {"MOVE_FLAMETHROWER", "MOVE_WING_ATTACK"}),
        mon("SPECIES_ELECTRODE", 58, {"MOVE_SPARK"}),
        mon("SPECIES_LAPRAS", 58, {"MOVE_SURF"}),
    };
    std::map<std::string, int> bag = {{"ITEM_REVIVE", 1}, {"ITEM_FULL_RESTORE", 2}, {"ITEM_ELIXIR", 1}, {"ITEM_MAX_ELIXIR", 1}};
    team[0].hp = team[0].max_hp * 7 / 10;       //  not below 60%
    team[0].status = "par";
    team[1].hp = 0;                             //  REVIVE, then below 60%
    team[2].hp = team[2].max_hp / 2;
    team[0].pp = {{"MOVE_FLAMETHROWER", 2}, {"MOVE_WING_ATTACK", 5}};
    team[2].pp = {{"MOVE_SURF", 0}};
    Team::heal_between(data, team, bag, false);
    equal("70% of its HP: nothing", team[0].hp, team[0].max_hp * 7 / 10);
    equal("... its status stays", team[0].status, "par");
    equal("down", team[1].hp, team[1].max_hp);
    equal("half its HP", team[2].hp, team[2].max_hp);
    equal("REVIVEs left", bag["ITEM_REVIVE"], 0);
    equal("FULL RESTOREs left", bag["ITEM_FULL_RESTORE"], 0);
    //  10 PP each; more than half of the attack: the MAX ELIXIR is kept.
    equal("ELIXIR, FLAMETHROWER", team[0].pp_get("MOVE_FLAMETHROWER", -1), 12);
    equal("ELIXIR, WING ATTACK", team[0].pp_get("MOVE_WING_ATTACK", -1), 15);
    equal("MAX ELIXIRs left", bag["ITEM_MAX_ELIXIR"], 1);
    equal("the others' PP", team[2].pp_get("MOVE_SURF", -1), 0);
    Team::heal_between(data, team, bag, true);
    equal("before the Champion", team[0].pp_get("MOVE_WING_ATTACK", -1), 35);
    equal("MAX ELIXIRs left then", bag["ITEM_MAX_ELIXIR"], 0);
}

}


int sim_check_main(const std::vector<std::string>& argv){
    Args args(argv, {"--decomp"}, {});
    if (!args.ok() || args.get("--decomp").empty()){
        std::fprintf(stderr, "Usage: frlg_storygen sim-check --decomp <pokefirered>\n");
        return 2;
    }
    Data data(args.get("--decomp"));
    Check check(data);
    check.read_from_the_game();
    check.badges();
    check.struggle();
    check.pp();
    check.abilities();
    check.stages();
    check.foes_ability_found_out();
    check.charging_move();
    check.between_the_rooms();
    std::printf("%d of %d checks of the battle rules passed\n", check.checks - check.failed, check.checks);
    return check.failed ? 1 : 0;
}


}
}
}

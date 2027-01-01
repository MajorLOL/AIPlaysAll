/*  Game Boy Story Generator: the story of Pokemon Red and Blue
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The starter does the fights. With it come a Pidgey (FLY), a Lapras (SURF,
 *  STRENGTH) and, for Squirtle, an Oddish or a Bellsprout (CUT).
 *
 */

#include "Spec_Gen1.h"

namespace GBStoryGen{
namespace{


using namespace Gen1;

const std::vector<std::string> GRASS = {"BULBASAUR"};
const std::vector<std::string> FIRE = {"CHARMANDER"};
const std::vector<std::string> WATER = {"SQUIRTLE"};

//  To which level the starter is trained there.
Steps levels(int grass, int fire, int water, const std::string& map, int x, int y){
    return {
        train(grass, map, x, y).only(GRASS),
        train(fire, map, x, y).only(FIRE),
        train(water, map, x, y).only(WATER),
    };
}
//  In the Pokemon Mansion, from wherever the player is.
Steps mansion(int grass, int fire, int water){
    return join({
        {fly("CINNABAR_ISLAND").label("FLY to Cinnabar Island")},
        levels(grass, fire, water, "POKEMON_MANSION_1F", 5, 25),
    });
}


Segment starter(){
    const auto ball = [](const std::string& name, const std::string& words){
        return talk("OAKS_LAB", "OAKSLAB_" + name + "_POKE_BALL").answers("YES|NO").only({name})
            .label("Choose " + words).done(event("EVENT_GOT_STARTER"));
    };
    return segment("C0_01_STARTER", "Professor Oak and the first Pokemon")
        .done(event("EVENT_BATTLED_RIVAL_IN_OAKS_LAB"))
        .train("ROUTE_1", 11, 6)
        .tell("Professor Oak stops everybody who leaves the town without a Pokemon. The rival takes the one that is strong against the player's; losing his first battle costs nothing.")
        .add(walk("PALLET_TOWN", 10, 1).label("To the edge of the town: Professor Oak comes")
            .done(event("EVENT_OAK_APPEARED_IN_PALLET")))
        .add(ball("BULBASAUR", "Bulbasaur"))
        .add(ball("CHARMANDER", "Charmander"))
        .add(ball("SQUIRTLE", "Squirtle"))
        .add(walk("OAKS_LAB", 5, 8).label("The rival wants to battle").done(event("EVENT_BATTLED_RIVAL_IN_OAKS_LAB")))
    ;
}

//  The best move that a machine teaches: not for Bulbasaur.
Steps earthquake(){
    const std::vector<std::string> who = {"CHARMANDER", "SQUIRTLE"};
    return {
        pick_up("SILPH_CO_10F", "SILPHCO10F_TM_EARTHQUAKE", "TOGGLE_SILPH_CO_10F_ITEM_1", "TM26 (Earthquake) on the tenth floor").only(who),
        better("TM_EARTHQUAKE", "LEAD").only(who),
    };
}

Segment bird(){
    return segment("C1_01_PIDGEY", "Poke Balls, and a Pidgey that will FLY")
        .done(species("PIDGEY"))
        .train("ROUTE_1", 11, 6)
        .tell("Pidgey does not fight. Later in the story it carries the player from town to town.")
        .add(heal())
        .add(buy("VIRIDIAN_MART", "VIRIDIANMART_CLERK", "POKE_BALL", 6))
        .add(catch_wild("ROUTE_2", 4, 51, "PIDGEY"))
    ;
}
Segment forest(){
    return segment("C1_02_FOREST", "Viridian Forest")
        .done(town("PEWTER_CITY"))
        .train("VIRIDIAN_FOREST", 18, 41)
        .tell("The three Bug Catchers of the forest are the first good experience.")
        .add(heal())
        .add(also_fight("VIRIDIAN_FOREST", "VIRIDIANFOREST_YOUNGSTER2", "EVENT_BEAT_VIRIDIAN_FOREST_TRAINER_0", "The first Bug Catcher"))
        .add(also_fight("VIRIDIAN_FOREST", "VIRIDIANFOREST_YOUNGSTER3", "EVENT_BEAT_VIRIDIAN_FOREST_TRAINER_1", "The second Bug Catcher"))
        .add(also_fight("VIRIDIAN_FOREST", "VIRIDIANFOREST_YOUNGSTER4", "EVENT_BEAT_VIRIDIAN_FOREST_TRAINER_2", "The third Bug Catcher"))
        .add(walk_to_map("PEWTER_CITY").label("On to Pewter City").done(town("PEWTER_CITY")))
    ;
}
Segment brock(){
    return segment("C1_03_BROCK", "Defeat Brock (Boulder Badge)")
        .done({badge("BOULDER"), event("EVENT_GOT_TM34")})
        .train("VIRIDIAN_FOREST", 1, 6)
        .tell(
            "Bulbasaur waits for Vine Whip (level 13), and Squirtle has Bubble: both win quickly. Charmander has nothing that is strong against "
            "Rock: it waits until it is a Charmeleon (level 16). Brock's Pokemon have only weak attacks."
        )
        .add(heal())
        .add(buy("PEWTER_MART", "PEWTERMART_CLERK", "POTION", 4))
        .add(levels(13, 16, 11, "VIRIDIAN_FOREST", 1, 6))
        .add(heal())
        .add(also_fight("PEWTER_GYM", "PEWTERGYM_COOLTRAINER_M", "EVENT_BEAT_PEWTER_GYM_TRAINER_0", "The trainer in the gym"))
        .add(heal())
        .add(talk("PEWTER_GYM", "PEWTERGYM_BROCK").label("Brock (Geodude, Onix)").done({badge("BOULDER"), event("EVENT_GOT_TM34")}))
    ;
}

Segment cerulean_rival(){
    return segment("C3_01_RIVAL", "The rival in Cerulean City")
        .done(event("EVENT_BEAT_CERULEAN_RIVAL"))
        .train("ROUTE_4", 73, 14)
        .tell("The rival has four Pokemon now, up to level 18. He stands where the way to the north begins.")
        .add(heal())
        .add(sell("CERULEAN_MART", "CERULEANMART_CLERK", "TM_BIDE"))
        .add(buy("CERULEAN_MART", "CERULEANMART_CLERK", "POTION", 6, 5))
        .add(levels(21, 21, 20, "ROUTE_4", 73, 14))
        .add(heal())
        .add(walk("CERULEAN_CITY", 20, 6).label("The rival in the north of Cerulean City").done(event("EVENT_BEAT_CERULEAN_RIVAL")))
    ;
}
Segment bridge(){
    return segment("C3_02_BRIDGE", "The bridge of Route 24")
        .done(event("EVENT_GOT_NUGGET"))
        .train("ROUTE_4", 73, 14)
        .tell(
            "Five trainers stand on the bridge, and a sixth man who gives a Nugget and turns out to be of Team Rocket. The Nugget is worth 5000."
        )
        .add(heal())
        .add(walk("ROUTE_24", 10, 15).label("Over the bridge, past its five trainers and the Rocket").done(event("EVENT_GOT_NUGGET")))
    ;
}


}


Story red_blue_story(){
    Plan plan;
    plan.cut = "BULBASAUR|CHARMANDER|ODDISH|BELLSPROUT";
    plan.fly = "PIDGEY";
    plan.surf = "SQUIRTLE|LAPRAS";
    plan.strength = "LAPRAS";

    Story ret;
    ret.name = "RED_BLUE";
    ret.game = "Pokemon Red and Blue";
    ret.starters = {"BULBASAUR", "CHARMANDER", "SQUIRTLE"};
    ret.editions = {"Red", "Blue"};
    ret.badges = {"Boulder", "Cascade", "Thunder", "Rainbow", "Soul", "Volcano", "Marsh", "Earth"};
    ret.chapters = chapters();
    ret.about = {
        "The starter fights nearly every battle and gets all the experience. Trainers give much more of it than wild Pokemon, so the story also goes "
        "to many who could be left alone: below deck of the S.S. Anne, on Route 11, in Silph Co., on the coast road to Fuchsia City. The others are there "
        "for the moves that open the way: Pidgey (caught on Route 2) for FLY, Lapras (a gift in Silph Co.) for SURF and STRENGTH. "
        "Bulbasaur and Charmander learn CUT themselves; Squirtle's helper is an Oddish (Red) or a Bellsprout (Blue) of Route 24.",
        "TM08 (Body Slam) of the S.S. Anne is for all three, and TM26 (Earthquake) of Silph Co. for Charmander and Squirtle. Squirtle also gets "
        "Bubblebeam from Misty, Ice Beam on the roof of the Celadon Mart, and Surf; Charmander gets Dig, and Fire Blast from Blaine. Bulbasaur "
        "has Razor Leaf, which always hits where it hurts, and needs a few more levels from Koga on: Poison, Fire and Psychic Pokemon are strong against it.",
        "Two things are in another order than usual: Misty comes after the S.S. Anne, when the levels of Bill's road and the ship "
        "make her easy also for Charmander, and Silph Co. comes before Fuchsia City, for Earthquake and Lapras.",
    };

    const std::vector<std::string> dig = {"CHARMANDER", "SQUIRTLE"};
    ret.segments = {
        starter(),
        parcel(),
        pokedex(),

        bird(),
        forest(),
        brock(),

        fossil(
            {
                heal(),
                buy("PEWTER_MART", "PEWTERMART_CLERK", "POTION", 6, 3),
            },
            {
                pick_up("MT_MOON_B2F", "MTMOONB2F_TM_MEGA_PUNCH", "TOGGLE_MT_MOON_B2F_ITEM_2", "TM01 (Mega Punch) on the lowest floor").only(dig).optional(),
                better("TM_MEGA_PUNCH", "LEAD").only(dig),
            }
        ),
        to_cerulean(plan),

        cerulean_rival(),
        bridge(),
        bill({
            buy("CERULEAN_MART", "CERULEANMART_CLERK", "POKE_BALL", 8).only(WATER),
            catch_wild("ROUTE_24", 5, 18, "ODDISH|BELLSPROUT").only(WATER).label("Catch Oddish or Bellsprout on Route 24: it will CUT"),
            heal().only(WATER),
        }),
        to_vermilion({better("TM_DIG", "LEAD").only(dig)}),
        body_slam(),
        crew(),
        ss_anne(plan),

        route_11(),
        misty(levels(28, 31, 29, "DIGLETTS_CAVE", 36, 31)),
        surge(join({
            {better("TM_BUBBLEBEAM", "LEAD").only(WATER)},
            levels(30, 32, 32, "DIGLETTS_CAVE", 36, 31),
        })),

        to_lavender({}),
        to_celadon(),

        drinks({
            talk_at("CELADON_MART_ROOF", 10, 1).answers("FRESH WATER").only(WATER).label("A bottle of Fresh Water for the girl on the roof")
                .done(either(item("FRESH_WATER"), event("EVENT_GOT_TM13"))),
            talk("CELADON_MART_ROOF", "CELADONMARTROOF_LITTLE_GIRL").answers("YES|FRESH WATER").only(WATER)
                .label("Give her the drink: TM13 (Ice Beam)").done(event("EVENT_GOT_TM13")),
            better("TM_ICE_BEAM", "LEAD").only(WATER),
        }),
        hm_fly(plan),
        game_corner(),
        lift_key(plan),
        silph_scope(plan),
        erika(levels(36, 34, 35, "ROUTE_7", 8, 2)),

        tower_rival(),
        marowak(),
        poke_flute(plan),

        card_key(levels(38, 40, 38, "ROUTE_8", 37, 10)),
        silph_guards(),
        silph_rival(join({earthquake(), levels(44, 42, 42, "ROUTE_8", 37, 10)})),
        segment("C8_04_LAPRAS", "A Lapras as a present")
            .done(species("LAPRAS"))
            .train("ROUTE_8", 37, 10)
            .tell("The man in the corner behind the rival gives a Lapras (level 15) away: it carries the player over the sea and pushes the boulders.")
            .add(heal())
            .add(talk("SILPH_CO_7F", "SILPHCO7F_SILPH_WORKER_M1").label("The man behind the rival: Lapras").done(species("LAPRAS"))),
        silph_giovanni(plan),

        snorlax(),
        route_13(),
        to_fuchsia(),
        safari_zone(plan),
        koga(join({
            {buy("FUCHSIA_MART", "FUCHSIAMART_CLERK", "SUPER_POTION", 10, 30)},
            levels(50, 47, 46, "ROUTE_15", 18, 9),
        })),

        to_cinnabar(),
        secret_key(),
        blaine(levels(55, 50, 49, "POKEMON_MANSION_1F", 5, 25)),

        sabrina(join({
            {better("TM_FIRE_BLAST", "LEAD").only(FIRE)},
            levels(57, 53, 52, "POKEMON_MANSION_1F", 5, 25),
        })),
        viridian_giovanni(mansion(58, 54, 53)),

        last_rival(mansion(60, 58, 57)),
        route_23(mansion(62, 60, 59)),
        victory_road(),
        elite_four(levels(67, 65, 63, "VICTORY_ROAD_3F", 27, 10)),
    };
    return ret;
}


}

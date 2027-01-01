/*  Game Boy Story Generator: the story of Pokemon Yellow
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Pikachu can do nothing to Brock, and stays small and frail after him. A male
 *  Nidoran of Route 22 does the fights: Double Kick beats Brock, and as Nidoking
 *  it learns nearly every machine of the game, SURF among them.
 *
 */

#include "Spec_Gen1.h"

namespace GBStoryGen{
namespace{


using namespace Gen1;


Segment starter(){
    return segment("C0_01_STARTER", "Professor Oak and Pikachu")
        .done(event("EVENT_BATTLED_RIVAL_IN_OAKS_LAB"))
        .train("ROUTE_1", 11, 6)
        .tell("Professor Oak stops everybody who leaves the town without a Pokemon. The rival snatches the ball on the table, and Pikachu is what is left; losing the first battle costs nothing.")
        .add(walk("PALLET_TOWN", 10, 0).label("To the edge of the town: Professor Oak comes")
            .done(event("EVENT_OAK_APPEARED_IN_PALLET")))
        .add(talk("OAKS_LAB", "OAKSLAB_EEVEE_POKE_BALL").answers("NO").label("Go to the ball on the table: Pikachu")
            .done(event("EVENT_GOT_STARTER")))
        .add(walk("OAKS_LAB", 5, 8).label("The rival wants to battle").done(event("EVENT_BATTLED_RIVAL_IN_OAKS_LAB")))
    ;
}

Segment nidoran(){
    return segment("C1_01_NIDORAN", "A Nidoran that will fight, and a Pidgey that will FLY")
        .done({species("NIDORAN_M"), species("PIDGEY")})
        .train("ROUTE_1", 11, 6)
        .tell("Only the male Nidoran becomes a Nidoking. Pidgey does not fight; later in the story it carries the player from town to town.")
        .add(heal())
        .add(buy("VIRIDIAN_MART", "VIRIDIANMART_CLERK", "POKE_BALL", 8))
        .add(catch_wild("ROUTE_22", 33, 11, "NIDORAN_M").label("Catch a male Nidoran on Route 22"))
        .add(heal())
        .add(catch_wild("ROUTE_1", 11, 6, "PIDGEY"))
    ;
}
Segment horn_attack(){
    return segment("C1_02_FOREST", "Viridian Forest")
        .done(town("PEWTER_CITY"))
        .train("VIRIDIAN_FOREST", 18, 41)
        .tell("From here on Nidoran does the fights. With Horn Attack (level 8) the Bug Catchers of the forest are good experience.")
        .add(heal())
        .add(lead("NIDORAN_M").label("Nidoran goes to the front of the team"))
        .add(train(8, "ROUTE_22", 33, 11))
        .add(heal())
        .add(also_fight("VIRIDIAN_FOREST", "VIRIDIANFOREST_COOLTRAINER_F", "EVENT_BEAT_VIRIDIAN_FOREST_TRAINER_3", "The Lass in the west of the forest"))
        .add(also_fight("VIRIDIAN_FOREST", "VIRIDIANFOREST_YOUNGSTER2", "EVENT_BEAT_VIRIDIAN_FOREST_TRAINER_0", "The first Bug Catcher"))
        .add(also_fight("VIRIDIAN_FOREST", "VIRIDIANFOREST_YOUNGSTER3", "EVENT_BEAT_VIRIDIAN_FOREST_TRAINER_1", "The second Bug Catcher"))
        .add(also_fight("VIRIDIAN_FOREST", "VIRIDIANFOREST_YOUNGSTER5", "EVENT_BEAT_VIRIDIAN_FOREST_TRAINER_4", "The Bug Catcher in the middle of the forest"))
        .add(also_fight("VIRIDIAN_FOREST", "VIRIDIANFOREST_YOUNGSTER4", "EVENT_BEAT_VIRIDIAN_FOREST_TRAINER_2", "The last Bug Catcher"))
        .add(walk_to_map("PEWTER_CITY").label("On to Pewter City").done(town("PEWTER_CITY")))
    ;
}
Segment brock(){
    return segment("C1_03_BROCK", "Defeat Brock (Boulder Badge)")
        .done({badge("BOULDER"), event("EVENT_GOT_TM34")})
        .train("VIRIDIAN_FOREST", 1, 6)
        .tell("Nidoran learns Double Kick at level 12: it is strong against Rock and hits twice. Pikachu's electricity does nothing to Geodude and Onix.")
        .add(heal())
        .add(buy("PEWTER_MART", "PEWTERMART_CLERK", "POTION", 4))
        .add(train(13, "VIRIDIAN_FOREST", 1, 6))
        .add(heal())
        .add(also_fight("PEWTER_GYM", "PEWTERGYM_COOLTRAINER_M", "EVENT_BEAT_PEWTER_GYM_TRAINER_0", "The trainer in the gym"))
        .add(heal())
        .add(talk("PEWTER_GYM", "PEWTERGYM_BROCK").label("Brock (Geodude, Onix)").done({badge("BOULDER"), event("EVENT_GOT_TM34")}))
    ;
}

Segment moon_stone(){
    return segment("C2_01_NIDOKING", "Route 3, and a Moon Stone for Nidorino")
        .done({gone("TOGGLE_MT_MOON_1F_ITEM_2"), !item("MOON_STONE")})
        .train("ROUTE_3", 64, 11)
        .tell(
            "Nidoran becomes a Nidorino at level 16. The Moon Stone in the north-west of the first floor of Mt. Moon makes a Nidoking of it: "
            "the strongest Pokemon that this part of the game has, and the fighter of the team until the end."
        )
        .add(heal())
        .add(buy("PEWTER_MART", "PEWTERMART_CLERK", "POTION", 6, 3))
        .add(walk_to_map("MT_MOON_POKECENTER").label("Over Route 3 to the Pokemon Center on Route 4"))
        .add(train(16, "ROUTE_3", 64, 11))
        .add(heal())
        .add(pick_up("MT_MOON_1F", "MTMOON1F_MOON_STONE", "TOGGLE_MT_MOON_1F_ITEM_2", "The Moon Stone on the first floor of Mt. Moon"))
        .add(use("MOON_STONE", "NIDORAN_M").label("Nidorino becomes a Nidoking").done(!item("MOON_STONE")))
    ;
}

Segment mt_moon(){
    Segment ret = renumbered(fossil({}, {
        pick_up("MT_MOON_B2F", "MTMOONB2F_TM_MEGA_PUNCH", "TOGGLE_MT_MOON_B2F_ITEM_2", "TM01 (Mega Punch) on the lowest floor").optional(),
        better("TM_MEGA_PUNCH", "LEAD"),
    }), "C2_02_FOSSIL");
    ret.title = "Through Mt. Moon to the fossils";
    ret.tell("The cave has a lowest floor with two parts: TM01 lies in the one, the fossils and the way out are in the other. Nobody gets out before the Super Nerd is beaten and one of his two fossils is taken.");
    return ret;
}

Segment cerulean_rival(){
    return segment("C3_01_RIVAL", "The rival in Cerulean City")
        .done(event("EVENT_BEAT_CERULEAN_RIVAL"))
        .train("ROUTE_4", 73, 14)
        .tell("The rival has four Pokemon now, up to level 18. He stands where the way to the north begins.")
        .add(heal())
        .add(sell("CERULEAN_MART", "CERULEANMART_CLERK", "TM_BIDE"))
        .add(buy("CERULEAN_MART", "CERULEANMART_CLERK", "POTION", 6, 5))
        .add(train(20, "ROUTE_4", 73, 14))
        .add(heal())
        .add(walk("CERULEAN_CITY", 20, 6).label("The rival in the north of Cerulean City").done(event("EVENT_BEAT_CERULEAN_RIVAL")))
    ;
}
Segment bridge(){
    return segment("C3_02_BRIDGE", "The bridge of Route 24, and a Charmander")
        .done({event("EVENT_GOT_NUGGET"), event("EVENT_GOT_CHARMANDER_ON_ROUTE_24")})
        .train("ROUTE_4", 73, 14)
        .tell(
            "Five trainers stand on the bridge, and a sixth man who gives a Nugget and turns out to be of Team Rocket. The Nugget is worth 5000. "
            "The young man in the west of the road gives his Charmander away: it will CUT trees and push boulders."
        )
        .add(heal())
        .add(walk("ROUTE_24", 10, 15).label("Over the bridge, past its five trainers and the Rocket").done(event("EVENT_GOT_NUGGET")))
        .add(talk("ROUTE_24", "ROUTE24_COOLTRAINER_M4").answers("YES|NO").label("The young man who gives his Charmander away")
            .done(event("EVENT_GOT_CHARMANDER_ON_ROUTE_24")))
    ;
}


}


Story yellow_story(){
    Plan plan;
    plan.yellow = true;
    plan.cut = "CHARMANDER";
    plan.fly = "PIDGEY";
    plan.surf = "NIDORAN_M";
    plan.strength = "CHARMANDER";

    Story ret;
    ret.name = "YELLOW";
    ret.game = "Pokemon Yellow";
    ret.starters = {"PIKACHU"};
    ret.editions = {"Yellow"};
    ret.badges = {"Boulder", "Cascade", "Thunder", "Rainbow", "Soul", "Volcano", "Marsh", "Earth"};
    ret.chapters = chapters();
    ret.about = {
        "Pikachu fights until Viridian City. It can do nothing to Brock's Pokemon, so a male Nidoran of Route 22 takes over before the Viridian Forest "
        "and does the fights until the end: Double Kick for Brock, a Nidorino at level 16, and with the Moon Stone of Mt. Moon a Nidoking before Cerulean City. "
        "Pikachu stays in the team and walks behind the player.",
        "Nidoking learns Body Slam, Bubblebeam, Thunderbolt, Ice Beam, Earthquake and SURF: something strong against everybody. Its weak side are Psychic Pokemon, "
        "so it is a good deal stronger than Sabrina's before it goes to her.",
        "Trainers give much more experience than wild Pokemon, so the story also goes to many who could be left alone: below deck of the S.S. Anne, "
        "on Route 11, in Silph Co., on the coast road to Fuchsia City. The others of the team are there for the way: Pidgey for FLY, and the Charmander that somebody on Route 24 gives away for CUT and STRENGTH.",
        "Two things are in another order than usual: Misty comes after the S.S. Anne, and Silph Co. comes before Fuchsia City, for Earthquake.",
    };

    ret.segments = {
        starter(),
        parcel(),
        pokedex(),

        nidoran(),
        horn_attack(),
        brock(),

        moon_stone(),
        mt_moon(),
        renumbered(to_cerulean(plan), "C2_03_CERULEAN"),

        cerulean_rival(),
        bridge(),
        bill({}),
        to_vermilion({}),
        body_slam(),
        crew(),
        ss_anne(plan),

        route_11(),
        misty({train(31, "DIGLETTS_CAVE", 36, 31)}),
        surge({better("TM_BUBBLEBEAM", "LEAD")}),

        to_lavender({better("TM_THUNDERBOLT", "LEAD")}),
        to_celadon(),

        drinks({
            talk_at("CELADON_MART_ROOF", 10, 1).answers("FRESH WATER").label("A bottle of Fresh Water for the girl on the roof")
                .done(either(item("FRESH_WATER"), event("EVENT_GOT_TM13"))),
            talk("CELADON_MART_ROOF", "CELADONMARTROOF_LITTLE_GIRL").answers("YES|FRESH WATER")
                .label("Give her the drink: TM13 (Ice Beam)").done(event("EVENT_GOT_TM13")),
            better("TM_ICE_BEAM", "LEAD"),
        }),
        hm_fly(plan),
        game_corner(),
        lift_key(plan),
        silph_scope(plan),
        erika({train(34, "ROUTE_7", 8, 2)}),

        tower_rival(),
        marowak(),
        poke_flute(plan),

        card_key({train(38, "ROUTE_8", 37, 10)}),
        silph_guards(),
        silph_rival({
            pick_up("SILPH_CO_10F", "SILPHCO10F_TM_EARTHQUAKE", "TOGGLE_SILPH_CO_10F_ITEM_1", "TM26 (Earthquake) on the tenth floor"),
            better("TM_EARTHQUAKE", "LEAD"),
            train(43, "ROUTE_8", 37, 10),
        }),
        renumbered(silph_giovanni(plan), "C8_04_PRESIDENT"),

        snorlax(),
        route_13(),
        to_fuchsia(),
        safari_zone(plan),
        koga({buy("FUCHSIA_MART", "FUCHSIAMART_CLERK", "HYPER_POTION", 6, 30), train(50, "ROUTE_15", 18, 9)}),

        to_cinnabar(),
        secret_key(),
        blaine({train(52, "POKEMON_MANSION_1F", 5, 25)}),

        sabrina({train(56, "POKEMON_MANSION_1F", 5, 25)}),
        viridian_giovanni({fly("CINNABAR_ISLAND").label("FLY to Cinnabar Island"), train(57, "POKEMON_MANSION_1F", 5, 25)}),

        last_rival({fly("CINNABAR_ISLAND").label("FLY to Cinnabar Island"), train(58, "POKEMON_MANSION_1F", 5, 25)}),
        route_23({fly("CINNABAR_ISLAND").label("FLY to Cinnabar Island"), train(60, "POKEMON_MANSION_1F", 5, 25)}),
        victory_road(),
        elite_four({train(65, "VICTORY_ROAD_3F", 27, 10)}),
    };
    return ret;
}


}

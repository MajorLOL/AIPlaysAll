/*  Game Boy Story Generator: Gold, Silver and Crystal, New Bark Town to the Plain Badge
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "Spec_Gen2.h"

namespace GBStoryGen{
namespace Gen2{


const char* const CUTTERS = "BELLSPROUT|PARAS|ODDISH|SENTRET";
const char* const FLIERS = "PIDGEY|HOOTHOOT|SPEAROW";
const char* const SURFERS = "SLOWPOKE|WOOPER|PSYDUCK|POLIWAG|GYARADOS";
const char* const PUSHERS = "SLOWPOKE|GYARADOS|GEODUDE|MACHOP";
const char* const SWIMMERS = "GYARADOS|MARILL|POLIWAG";



void add_new_bark(Story& story, bool crystal){
    story.chapters.push_back("New Bark Town");

    //  In Crystal the professor asks for a yes before the balls are free.
    story.segments.push_back(segment("C0_01_STARTER", "Choose the first Pokemon")
        .done(event("EVENT_GOT_A_POKEMON_FROM_ELM"))
        .train("ROUTE_29", 44, 13)
        .add(walk_to_map("ELMS_LAB").label(crystal ? "Listen to Professor Elm and say yes" : "Listen to Professor Elm"))
        .add(talk("ELMS_LAB", "ELMSLAB_POKE_BALL1").label("Take Cyndaquil").answers("YES").only({"CYNDAQUIL"})
            .done(event("EVENT_GOT_CYNDAQUIL_FROM_ELM")))
        .add(talk("ELMS_LAB", "ELMSLAB_POKE_BALL2").label("Take Totodile").answers("YES").only({"TOTODILE"})
            .done(event("EVENT_GOT_TOTODILE_FROM_ELM")))
        .add(talk("ELMS_LAB", "ELMSLAB_POKE_BALL3").label("Take Chikorita").answers("YES").only({"CHIKORITA"})
            .done(event("EVENT_GOT_CHIKORITA_FROM_ELM")))
        .tell("The game begins in your room upstairs; Mom hands over the Pokegear on the way out. The first Pokemon does nearly all the fights of this story."));

    story.segments.push_back(segment("C0_02_MR_POKEMON", "Fetch the egg from Mr. Pokemon")
        .done(event("EVENT_GOT_MYSTERY_EGG_FROM_MR_POKEMON"))
        .train("ROUTE_29", 44, 13)
        .add(walk_to_map("MR_POKEMONS_HOUSE").label("Visit Mr. Pokemon's house on Route 30").answers("NO")
            .done(event("EVENT_GOT_MYSTERY_EGG_FROM_MR_POKEMON")))
        .tell("Professor Oak waits there too and gives the Pokedex; the team is healed."));

    story.segments.push_back(segment("C0_03_RIVAL", "Bring the egg to Professor Elm")
        .done(event("EVENT_GAVE_MYSTERY_EGG_TO_ELM"))
        .train("ROUTE_30", 14, 35)
        .add(train(7, "ROUTE_30", 14, 35))
        .add(heal())
        .add(talk("ELMS_LAB", "ELMSLAB_ELM").label("Give the egg to Professor Elm").done(event("EVENT_GAVE_MYSTERY_EGG_TO_ELM")))
        .tell("The rival attacks at the east end of Cherrygrove City; the story goes on also when this battle is lost. In the lab a policeman asks for his name."));
}



void add_violet(Story& story, bool){
    story.chapters.push_back("Violet City");

    //  A story can go on from any save: what is not needed later counts as done
    //  when the next badge or town was reached without it.
    story.segments.push_back(segment("C1_01_ROUTE_31", "Catch two helpers on the way to Violet City")
        .done(either(
            Done{town("SPAWN_VIOLET"), species("BELLSPROUT"), species("PIDGEY")},
            Done{town("SPAWN_VIOLET"), species("BELLSPROUT"), species("HOOTHOOT")},
            badge("ZEPHYR")
        ))
        .train("ROUTE_30", 14, 35)
        .add(buy("CHERRYGROVE_MART", "CHERRYGROVEMART_CLERK", "POKE_BALL", 10, 5))
        .add(buy("CHERRYGROVE_MART", "CHERRYGROVEMART_CLERK", "POTION", 3))
        .add(catch_wild("ROUTE_30", 14, 35, "PIDGEY|HOOTHOOT").done(either(species("PIDGEY"), species("HOOTHOOT"), knows("FLY"))))
        .add(catch_wild("ROUTE_31", 11, 13, "BELLSPROUT").done(either(species("BELLSPROUT"), knows("CUT"))))
        .add(walk_to_map("VIOLET_CITY").done(town("SPAWN_VIOLET")))
        .tell("Professor Elm's aide gives five Poke Balls at the door of the lab. Pidgey (Hoothoot at night) will learn Fly, Bellsprout Cut; neither has to fight."));

    story.segments.push_back(segment("C1_02_SPROUT_TOWER", "Climb the Sprout Tower")
        .done(either(event("EVENT_GOT_HM05_FLASH"), badge("ZEPHYR")))
        .train("ROUTE_31", 11, 13)
        .add(heal())
        .add(train(9, "ROUTE_31", 11, 13).only({"CHIKORITA", "CYNDAQUIL"}))
        .add(train(10, "ROUTE_31", 11, 13).only({"TOTODILE"}))
        .add(heal())
        .add(talk("SPROUT_TOWER_3F", "SPROUTTOWER3F_SAGE3").label("The elder (HM05 Flash)").done(event("EVENT_GOT_HM05_FLASH")))
        .tell("The sages have weak Bellsprout: good training for the first gym. No cave of this story is so dark that Flash is needed."));

    story.segments.push_back(segment("C1_03_FALKNER", "Defeat Falkner (Zephyr Badge)")
        .done({badge("ZEPHYR"), event("EVENT_GOT_TM31_MUD_SLAP")})
        .train("ROUTE_31", 11, 13)
        .add(buy("VIOLET_MART", "VIOLETMART_CLERK", "POTION", 5))
        .add(train(12, "ROUTE_31", 11, 13).only({"CYNDAQUIL", "TOTODILE"}))
        .add(train(14, "ROUTE_31", 11, 13).only({"CHIKORITA"}))
        .add(heal())
        .add(talk("VIOLET_GYM", "VIOLETGYM_FALKNER").label("Falkner").done({badge("ZEPHYR"), event("EVENT_GOT_TM31_MUD_SLAP")}))
        .tell("Pidgey at level 7 and Pidgeotto at level 9. Chikorita is weak against them and trains longer."));
}



void add_azalea(Story& story, bool){
    story.chapters.push_back("Azalea Town");

    //  Nobody passes on Route 32 without the egg.
    story.segments.push_back(segment("C2_01_ROUTE_32", "Take the egg and go down Route 32")
        .done(either(Done{event("EVENT_GOT_TOGEPI_EGG_FROM_ELMS_AIDE"), event("EVENT_GOT_OLD_ROD")}, town("SPAWN_AZALEA")))
        .train("ROUTE_32", 5, 30)
        .add(talk("VIOLET_POKECENTER_1F", "VIOLETPOKECENTER1F_ELMS_AIDE").label("Take the egg from Professor Elm's aide").answers("YES")
            .done(event("EVENT_GOT_TOGEPI_EGG_FROM_ELMS_AIDE")))
        .add(teach("TM_MUD_SLAP", "LEAD").optional())
        .add(heal())
        .add(talk("ROUTE_32", "ROUTE32_COOLTRAINER_M").label("Ask for the Miracle Seed").only({"CHIKORITA"}).optional()
            .done(event("EVENT_GOT_MIRACLE_SEED_IN_ROUTE_32")))
        .add(walk_to_map("ROUTE_32_POKECENTER_1F").label("Down Route 32 to the Pokemon Center").answers("NO").once())
        .add(talk("ROUTE_32_POKECENTER_1F", "ROUTE32POKECENTER1F_FISHING_GURU").label("Take the Old Rod").answers("YES")
            .done(event("EVENT_GOT_OLD_ROD")))
        .tell("The man on Route 32 only lets you pass once you carry the egg, so one place in the team has to be free. Say no to the seller of the SlowpokeTail."));

    story.segments.push_back(segment("C2_02_UNION_CAVE", "Through the Union Cave to Azalea Town")
        .done(town("SPAWN_AZALEA"))
        .train("UNION_CAVE_1F", 10, 28)
        .add(heal())
        .add(walk_to_map("AZALEA_TOWN").answers("NO").done(town("SPAWN_AZALEA"))));

    story.segments.push_back(segment("C2_03_SLOWPOKE_WELL", "Drive Team Rocket out of the Slowpoke Well")
        .done(event("EVENT_CLEARED_SLOWPOKE_WELL"))
        .train("ROUTE_33", 9, 17)
        .add(heal())
        .add(buy("AZALEA_MART", "AZALEAMART_CLERK", "POTION", 6))
        .add(talk("KURTS_HOUSE", "KURTSHOUSE_KURT1").label("Tell Kurt about the Slowpoke").done(event("EVENT_AZALEA_TOWN_SLOWPOKETAIL_ROCKET")))
        .add(talk("SLOWPOKE_WELL_B1F", "SLOWPOKEWELLB1F_ROCKET2").label("The last one of Team Rocket").done(event("EVENT_CLEARED_SLOWPOKE_WELL"))));

    story.segments.push_back(segment("C2_04_SLOWPOKE", "Catch a Slowpoke")
        .done(either(species("SLOWPOKE"), knows("SURF")))
        .train("ROUTE_33", 9, 17)
        .add(heal())
        .add(buy("AZALEA_MART", "AZALEAMART_CLERK", "POKE_BALL", 8, 10))
        .add(catch_wild("SLOWPOKE_WELL_B1F", 17, 14, "SLOWPOKE").done(either(species("SLOWPOKE"), knows("SURF"))))
        .tell("It will learn Surf and Strength. In the well about one of seven wild Pokemon is a Slowpoke, the others are Zubat."));

    story.segments.push_back(segment("C2_05_BUGSY", "Defeat Bugsy (Hive Badge)")
        .done({badge("HIVE"), event("EVENT_GOT_TM49_FURY_CUTTER")})
        .train("ROUTE_33", 9, 17)
        .add(train(16, "ROUTE_33", 9, 17).only({"CYNDAQUIL"}))
        .add(train(17, "UNION_CAVE_1F", 10, 28).only({"TOTODILE"}))
        .add(train(20, "UNION_CAVE_1F", 10, 28).only({"CHIKORITA"}))
        .add(heal())
        .add(buy("AZALEA_MART", "AZALEAMART_CLERK", "SUPER_POTION", 3))
        .add(talk("AZALEA_GYM", "AZALEAGYM_BUGSY").label("Bugsy").done({badge("HIVE"), event("EVENT_GOT_TM49_FURY_CUTTER")}))
        .tell("Scyther at level 16 is the hard one. The wild Pokemon around are at level 5 to 8, so the training takes a while, above all with Chikorita."));
}



namespace{

//  The bird goes to another place each time, depending on the side from which it is
//  talked to: down from (15, 24), down from (15, 28), then left from (11, 35). In
//  Gold and Silver each of its places has a bird of its own.
std::vector<Step> herd_farfetchd(bool crystal){
    const auto bird = [&](int place){
        return talk("ILEX_FOREST", crystal ? "ILEXFOREST_FARFETCHD" : "ILEXFOREST_FARFETCHD" + std::to_string(place)).label("Drive the Farfetch'd");
    };
    return {
        bird(1).once(),
        walk("ILEX_FOREST", 15, 24).label("North of the Farfetch'd").once(),
        bird(2).once(),
        walk("ILEX_FOREST", 15, 28).label("North of the Farfetch'd").once(),
        bird(8).once(),
        walk("ILEX_FOREST", 11, 35).label("Right of the Farfetch'd").once(),
        bird(9).done(event("EVENT_HERDED_FARFETCHD")),
    };
}

}

void add_goldenrod(Story& story, bool crystal){
    story.chapters.push_back("Goldenrod City");

    story.segments.push_back(segment("C3_01_ILEX_FOREST", "Beat the rival and bring back the Farfetch'd (HM01 Cut)")
        .done(event("EVENT_GOT_HM01_CUT"))
        .train("ROUTE_33", 9, 17)
        .add(heal())
        .add(walk("AZALEA_TOWN", 5, 10).label("The rival at the west end of Azalea Town").once())
        .add(herd_farfetchd(crystal))
        .add(talk("ILEX_FOREST", "ILEXFOREST_BLACK_BELT").label("Get HM01 from the charcoal maker").done(event("EVENT_GOT_HM01_CUT")))
        .tell("The bird flees from the side on which you stand. The steps lead it back to its owner in three moves."));

    story.segments.push_back(segment("C3_02_ROUTE_34", "Cut the tree and go on to Goldenrod City")
        .done(either(Done{knows("CUT"), town("SPAWN_GOLDENROD")}, badge("PLAIN")))
        .train("ROUTE_34", 13, 28)
        .add(teach("HM_CUT", CUTTERS))
        .add(talk("ILEX_FOREST", "ILEXFOREST_ROCKER").label("Get TM02 (Headbutt)").done(event("EVENT_GOT_TM02_HEADBUTT")))
        .add(teach("TM_HEADBUTT", "LEAD").optional())
        .add(walk_to_map("GOLDENROD_CITY").done(town("SPAWN_GOLDENROD")))
        .tell("Cut works outside of battles with Bugsy's badge."));

    //  The card has no flag of its own that lasts; it is asked for again before the Snorlax.
    story.segments.push_back(segment("C3_03_GOLDENROD", "The Radio Card and the Bicycle")
        .done(either(event("EVENT_GOT_BICYCLE"), badge("PLAIN")))
        .train("ROUTE_34", 13, 28)
        .add(heal())
        .add(talk("RADIO_TOWER_1F", "RADIOTOWER1F_CARD_WOMAN").label("The radio quiz (Radio Card)").answers("YES|YES|YES|NO|YES|NO").once())
        .add(talk("GOLDENROD_BIKE_SHOP", "GOLDENRODBIKESHOP_CLERK").label("Borrow the Bicycle").answers("YES").done(event("EVENT_GOT_BICYCLE")))
        .tell("The quiz in the Radio Tower: yes, yes, no, yes, no. The radio wakes a Snorlax in Kanto much later."));

    //  She cries first; one step back to the front of the gym, and she gives the badge.
    story.segments.push_back(segment("C3_04_WHITNEY", "Defeat Whitney (Plain Badge)")
        .done({badge("PLAIN"), event("EVENT_GOT_TM45_ATTRACT")})
        .train("ROUTE_34", 13, 28)
        .add(train(22, "ROUTE_34", 13, 28).only({"CYNDAQUIL", "TOTODILE"}))
        .add(train(24, "ROUTE_34", 13, 28).only({"CHIKORITA"}))
        .add(buy("GOLDENROD_DEPT_STORE_2F", "GOLDENRODDEPTSTORE2F_CLERK1", "SUPER_POTION", 6))
        .add(heal())
        .add(talk("GOLDENROD_GYM", "GOLDENRODGYM_WHITNEY").label("Whitney").done(event("EVENT_BEAT_WHITNEY")))
        .add(walk("GOLDENROD_GYM", 8, 5).label("Leave her alone for a moment").once())
        .add(talk("GOLDENROD_GYM", "GOLDENRODGYM_WHITNEY").label("Ask for the badge").done({badge("PLAIN"), event("EVENT_GOT_TM45_ATTRACT")}))
        .tell("Her Miltank (level 20) is the hardest Pokemon of the first gyms. The training on Route 34 takes about half an hour."));

    Segment bottle = segment("C3_05_SQUIRTBOTTLE", "Get the SquirtBottle")
        .done(either(event("EVENT_GOT_SQUIRTBOTTLE"), event("EVENT_FOUGHT_SUDOWOODO")))
        .train("ROUTE_35", 16, 11)
        .add(buy("GOLDENROD_DEPT_STORE_5F", "GOLDENRODDEPTSTORE5F_CLERK", "TM_ICE_PUNCH", 1).only({"TOTODILE"}).optional()
            .done(either(item("TM_ICE_PUNCH"), knows("ICE_PUNCH"))))
        .add(teach("TM_ICE_PUNCH", "LEAD").only({"TOTODILE"}).optional())
        .add(heal());
    if (crystal){
        bottle
            .add(talk("ROUTE_36", "ROUTE36_FLORIA").label("Floria at the strange tree on Route 36").done(event("EVENT_MET_FLORIA")))
            .add(talk("GOLDENROD_FLOWER_SHOP", "GOLDENRODFLOWERSHOP_FLORIA").label("Floria in the flower shop")
                .done(event("EVENT_TALKED_TO_FLORIA_AT_FLOWER_SHOP")))
            .tell("Floria stands at the strange tree on Route 36 first. Only when you have talked to her there and in the flower shop, her sister lends the bottle.");
    }
    bottle.add(talk("GOLDENROD_FLOWER_SHOP", "GOLDENRODFLOWERSHOP_TEACHER").label("The flower shop's SquirtBottle").done(event("EVENT_GOT_SQUIRTBOTTLE")));
    story.segments.push_back(bottle);
}


}
}

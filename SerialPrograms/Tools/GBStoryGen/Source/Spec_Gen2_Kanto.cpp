/*  Game Boy Story Generator: Gold, Silver and Crystal, the Pokemon League and Kanto
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "Spec_Gen2.h"

namespace GBStoryGen{
namespace Gen2{


void add_league(Story& story, bool){
    story.chapters.push_back("The Pokemon League");

    //  New Bark Town has no Pokemon Center: the one of Cherrygrove City is entered so
    //  that a lost battle leads back there.
    story.segments.push_back(segment("C9_01_ROUTE_27", "Over the sea to Route 26 (Master Ball)")
        .done(either(Done{event("EVENT_GOT_MASTER_BALL_FROM_ELM"), event("EVENT_BEAT_COOLTRAINERM_JAKE")}, town("SPAWN_INDIGO")))
        .train("ROUTE_27", 51, 7)
        .add(buy("BLACKTHORN_MART", "BLACKTHORNMART_CLERK", "HYPER_POTION", 10))
        .add(fly("CHERRYGROVE_CITY"))
        .add(walk_to_map("CHERRYGROVE_POKECENTER_1F").once())
        .add(heal())
        .add(talk("ELMS_LAB", "ELMSLAB_ELM").label("Get the Master Ball from Professor Elm").done(event("EVENT_GOT_MASTER_BALL_FROM_ELM")))
        .add(talk("ROUTE_26_HEAL_HOUSE", "ROUTE26HEALHOUSE_TEACHER").label("Rest in the house on Route 26").once())
        .add(talk("ROUTE_26", "TrainerCooltrainermJake").label("The last trainer before Victory Road").done(event("EVENT_BEAT_COOLTRAINERM_JAKE")))
        .tell("East of New Bark Town with Surf, and up the falls in the Tohjo Falls. The woman in the house on Route 26 heals the team."));

    story.segments.push_back(segment("C9_02_VICTORY_ROAD", "Through Victory Road")
        .done(either(Done{town("SPAWN_INDIGO"), event("EVENT_VICTORY_ROAD_TM_EARTHQUAKE")}, hall()))
        .train("VICTORY_ROAD", 8, 61)
        .add(talk("ROUTE_26_HEAL_HOUSE", "ROUTE26HEALHOUSE_TEACHER").label("Rest in the house on Route 26").once())
        .add(talk("VICTORY_ROAD", "VICTORYROAD_POKE_BALL1").label("Pick up TM26 (Earthquake)").done(event("EVENT_VICTORY_ROAD_TM_EARTHQUAKE")))
        .add(teach("TM_EARTHQUAKE", "LEAD").optional())
        .add(talk("VICTORY_ROAD", "VICTORYROAD_POKE_BALL3").label("Pick up a Full Restore").optional().done(gone("EVENT_VICTORY_ROAD_FULL_RESTORE")))
        .add(walk_to_map("ROUTE_23").label("Past the rival to the Indigo Plateau").done(town("SPAWN_INDIGO")))
        .tell("The gate counts eight badges. The rival waits shortly before the way out."));

    story.segments.push_back(segment("C9_03_TRAINING", "Train for the Elite Four")
        .done(either(level(48), hall()))
        .train("VICTORY_ROAD", 12, 13)
        .add(heal())
        .add(train(48, "VICTORY_ROAD", 12, 13))
        .tell("The wild Pokemon of Victory Road are at level 32 to 40. This takes up to half an hour."));

    //  The four count as not beaten again when the Pokemon Center is entered.
    story.segments.push_back(segment("C9_04_LEAGUE", "Defeat the Elite Four and Lance")
        .done(event("EVENT_BEAT_ELITE_FOUR"))
        .train("VICTORY_ROAD", 12, 13)
        .add(train(50, "VICTORY_ROAD", 12, 13).only({"TOTODILE"}))
        .add(train(52, "VICTORY_ROAD", 12, 13).only({"CYNDAQUIL"}))
        .add(train(54, "VICTORY_ROAD", 12, 13).only({"CHIKORITA"}))
        .add(buy("INDIGO_PLATEAU_POKECENTER_1F", "INDIGOPLATEAUPOKECENTER1F_CLERK", "FULL_RESTORE", 8))
        .add(buy("INDIGO_PLATEAU_POKECENTER_1F", "INDIGOPLATEAUPOKECENTER1F_CLERK", "REVIVE", 4))
        .add(buy("INDIGO_PLATEAU_POKECENTER_1F", "INDIGOPLATEAUPOKECENTER1F_CLERK", "FULL_RESTORE", 15))
        .add(buy("INDIGO_PLATEAU_POKECENTER_1F", "INDIGOPLATEAUPOKECENTER1F_CLERK", "HYPER_POTION", 10))
        .add(heal())
        .add(talk("WILLS_ROOM", "WILLSROOM_WILL").label("Will").no_center().still().done(event("EVENT_BEAT_ELITE_4_WILL")))
        .add(talk("KOGAS_ROOM", "KOGASROOM_KOGA").label("Koga").no_center().still().done(event("EVENT_BEAT_ELITE_4_KOGA")))
        .add(talk("BRUNOS_ROOM", "BRUNOSROOM_BRUNO").label("Bruno").no_center().still().done(event("EVENT_BEAT_ELITE_4_BRUNO")))
        .add(talk("KARENS_ROOM", "KARENSROOM_KAREN").label("Karen").no_center().still().done(event("EVENT_BEAT_ELITE_4_KAREN")))
        .add(walk("LANCES_ROOM", 5, 5).label("Lance").no_center().still().done(event("EVENT_BEAT_CHAMPION_LANCE")))
        .add(walk_to_map("HALL_OF_FAME").no_center().done(event("EVENT_BEAT_ELITE_FOUR")))
        .tell("Five battles in a row without a Pokemon Center, up to Lance's Dragonite at level 50. All the money goes into Full Restores and Revives. After the credits the game goes on in New Bark Town."));
}



void add_fast_ship(Story& story, bool){
    story.chapters.push_back("The S.S. Aqua");

    story.segments.push_back(segment("C10_01_TICKET", "Get the S.S. Ticket")
        .done(event("EVENT_GOT_SS_TICKET_FROM_ELM"))
        .train("ROUTE_27", 51, 7)
        .add(fly("NEW_BARK_TOWN"))
        .add(talk("ELMS_LAB", "ELMSLAB_ELM").label("Get the ticket from Professor Elm").done(event("EVENT_GOT_SS_TICKET_FROM_ELM"))));

    //  On board there is no way back to the port.
    const Done on_board = either(
        on_map("FAST_SHIP_1F"), on_map("FAST_SHIP_B1F"), on_map("FAST_SHIP_CABINS_NNW_NNE_NE"), on_map("FAST_SHIP_CABINS_SW_SSW_NW"),
        on_map("FAST_SHIP_CABINS_SE_SSE_CAPTAINS_CABIN")
    );
    story.segments.push_back(segment("C10_02_FAST_SHIP", "Board the ship and find the lazy sailor")
        .done(event("EVENT_FAST_SHIP_LAZY_SAILOR"))
        .train("ROUTE_39", 5, 24)
        .add(fly("OLIVINE_CITY").done(either(on_map("OLIVINE_CITY"), on_board)))
        .add(heal())
        .add(walk("OLIVINE_PORT", 7, 15).label("Go on board").answers("YES").done(on_board))
        .add(walk("FAST_SHIP_B1F", 30, 7).label("The sailor in the way below deck").once())
        .add(talk("FAST_SHIP_B1F", "FASTSHIPB1F_SAILOR1").label("Hear about his lazy friend").no_center()
            .done(event("EVENT_FAST_SHIP_INFORMED_ABOUT_LAZY_SAILOR")))
        .add(talk("FAST_SHIP_CABINS_NNW_NNE_NE", "FASTSHIPCABINS_NNW_NNE_NE_SAILOR").label("The lazy sailor in his cabin").no_center()
            .done(event("EVENT_FAST_SHIP_LAZY_SAILOR")))
        .tell("The first trip goes on any day. An old man on board has lost his granddaughter, and a sailor bars the way to her until his lazy friend is back at work. The bed in your cabin heals the team."));

    story.segments.push_back(segment("C10_03_CAPTAIN", "Find the girl and land in Vermilion City")
        .done(town("SPAWN_VERMILION"))
        .train("ROUTE_11", 26, 5)
        .add(talk("FAST_SHIP_CABINS_SE_SSE_CAPTAINS_CABIN", "FASTSHIPCABINS_SE_SSE_CAPTAINSCABIN_TWIN2").label("The girl in the captain's cabin").no_center()
            .done(event("EVENT_FAST_SHIP_FOUND_GIRL")))
        .add(talk("FAST_SHIP_1F", "FASTSHIP1F_SAILOR1").label("Go off board").no_center().once())
        .add(walk_to_map("VERMILION_CITY").done(town("SPAWN_VERMILION"))));
}



void add_saffron(Story& story, bool){
    story.chapters.push_back("Vermilion City and Saffron City");

    story.segments.push_back(segment("C11_01_SURGE", "Defeat Lt. Surge (Thunder Badge)")
        .done(badge("THUNDER"))
        .train("ROUTE_11", 26, 5)
        .add(buy("VERMILION_MART", "VERMILIONMART_CLERK", "HYPER_POTION", 12))
        .add(heal())
        .add(talk("VERMILION_GYM", "VERMILIONGYM_SURGE").label("Lt. Surge").done(badge("THUNDER")))
        .tell("Electric Pokemon up to level 46; Earthquake is the answer. The trash cans do not matter this time."));

    story.segments.push_back(segment("C11_02_SABRINA", "Defeat Sabrina (Marsh Badge)")
        .done(badge("MARSH"))
        .train("ROUTE_8", 25, 11)
        .add(walk_to_map("SAFFRON_CITY").done(town("SPAWN_SAFFRON")))
        .add(buy("SAFFRON_MART", "SAFFRONMART_CLERK", "HYPER_POTION", 12))
        .add(heal())
        .add(talk("SAFFRON_GYM", "SAFFRONGYM_SABRINA").label("Sabrina").done(badge("MARSH")))
        .tell("Warp panels join the rooms of the gym. Alakazam is at level 48."));
}



void add_cerulean(Story& story, bool){
    story.chapters.push_back("The Power Plant and Cerulean City");

    story.segments.push_back(segment("C12_01_POWER_PLANT", "Ask at the Power Plant")
        .done(event("EVENT_MET_MANAGER_AT_POWER_PLANT"))
        .train("ROUTE_9", 9, 5)
        .add(walk_to_map("CERULEAN_CITY").done(town("SPAWN_CERULEAN")))
        .add(heal())
        .add(talk("POWER_PLANT", "POWERPLANT_MANAGER").label("The manager misses a machine part").done(event("EVENT_MET_MANAGER_AT_POWER_PLANT")))
        .tell("Over Route 9 and down the river with Surf. Without the part no train runs and no radio plays in Kanto."));

    //  The one of Team Rocket is hidden from the beginning until the gym's scene.
    story.segments.push_back(segment("C12_02_MACHINE_PART", "Bring back the stolen machine part")
        .done(event("EVENT_RETURNED_MACHINE_PART"))
        .train("ROUTE_9", 9, 5)
        .add(walk_to_map("CERULEAN_GYM").label("Team Rocket in the gym").done(event("EVENT_MET_ROCKET_GRUNT_AT_CERULEAN_GYM")))
        .add(talk("ROUTE_24", "ROUTE24_ROCKET").label("The thief on Route 24").done(gone("EVENT_ROUTE_24_ROCKET")))
        .add(talk_at("CERULEAN_GYM", 3, 8).label("The machine part in the gym's water").done(either(item("MACHINE_PART"), event("EVENT_RETURNED_MACHINE_PART"))))
        .add(talk("POWER_PLANT", "POWERPLANT_MANAGER").label("Give the part back").done(event("EVENT_RETURNED_MACHINE_PART")))
        .tell("The thief runs from the gym to the bridge of Route 24 and tells where he hid it."));

    story.segments.push_back(segment("C12_03_MISTY", "Defeat Misty (Cascade Badge)")
        .done(badge("CASCADE"))
        .train("ROUTE_9", 9, 5)
        .add(fly("CERULEAN_CITY"))
        .add(heal())
        .add(walk("ROUTE_25", 42, 6).label("Misty at the cape on Route 25").done(!event("EVENT_TRAINERS_IN_CERULEAN_GYM")))
        .add(talk("CERULEAN_GYM", "CERULEANGYM_MISTY").label("Misty").done(badge("CASCADE")))
        .tell("She is out for a walk and goes back to her gym when you find her. Starmie is at level 47."));
}



void add_fuchsia(Story& story, bool){
    story.chapters.push_back("Celadon City and Fuchsia City");

    story.segments.push_back(segment("C13_01_ERIKA", "Defeat Erika (Rainbow Badge)")
        .done({badge("RAINBOW"), event("EVENT_GOT_TM19_GIGA_DRAIN")})
        .train("ROUTE_8", 25, 11)
        .add(fly("SAFFRON_CITY"))
        .add(walk_to_map("CELADON_CITY").done(town("SPAWN_CELADON")))
        .add(buy("CELADON_DEPT_STORE_2F", "CELADONDEPTSTORE2F_CLERK1", "MAX_POTION", 8, 100))
        .add(heal())
        .add(talk("CELADON_GYM", "CELADONGYM_ERIKA").label("Erika").done({badge("RAINBOW"), event("EVENT_GOT_TM19_GIGA_DRAIN")}))
        .tell("Grass Pokemon up to level 46."));

    story.segments.push_back(segment("C13_02_ROUTE_12", "Over Lavender Town down the coast to Fuchsia City")
        .done({town("SPAWN_LAVENDER"), town("SPAWN_FUCHSIA")})
        .train("ROUTE_14", 7, 3)
        .add(fly("SAFFRON_CITY"))
        .add(walk_to_map("LAVENDER_TOWN").done(town("SPAWN_LAVENDER")))
        .add(heal())
        .add(walk_to_map("FUCHSIA_CITY").done(town("SPAWN_FUCHSIA")))
        .tell("Routes 12 to 15, with many trainers on the way."));

    story.segments.push_back(segment("C13_03_JANINE", "Defeat Janine (Soul Badge)")
        .done({badge("SOUL"), event("EVENT_GOT_TM06_TOXIC")})
        .train("ROUTE_15", 35, 9)
        .add(heal())
        .add(talk("FUCHSIA_GYM", "FUCHSIAGYM_JANINE").label("Janine").done({badge("SOUL"), event("EVENT_GOT_TM06_TOXIC")}))
        .tell("The trainers of the gym are dressed up as Janine; the real one stands behind the invisible walls."));
}



void add_pewter(Story& story, bool){
    story.chapters.push_back("The Snorlax and Pewter City");

    //  Neither the card nor the radio leave a flag: both go again until the Snorlax
    //  is beaten. The radio stops when the map changes.
    story.segments.push_back(segment("C14_01_SNORLAX", "Wake the Snorlax with the radio")
        .done(event("EVENT_FOUGHT_SNORLAX"))
        .train("ROUTE_11", 26, 5)
        .add(fly("LAVENDER_TOWN"))
        .add(talk("LAV_RADIO_TOWER_1F", "LAVRADIOTOWER1F_GENTLEMAN").label("Get the EXPN Card in Lavender's Radio Tower").once())
        .add(fly("VERMILION_CITY"))
        .add(heal())
        .add(puzzle(Puzzle::POKE_FLUTE_RADIO, "VERMILION_CITY", 34, 10).label("Tune the radio to the Poke Flute").once())
        .add(talk("VERMILION_CITY", "VERMILIONCITY_BIG_SNORLAX").label("Snorlax").fights().done(event("EVENT_FOUGHT_SNORLAX")))
        .tell("The Snorlax sleeps in front of Diglett's Cave. The director in Lavender Town gives the card once the Power Plant runs again; the Pokegear has to play the Poke Flute's station (20.0) in front of the Snorlax, which is at level 50."));

    story.segments.push_back(segment("C14_02_BROCK", "Defeat Brock (Boulder Badge)")
        .done(badge("BOULDER"))
        .train("DIGLETTS_CAVE", 5, 12)
        .add(walk_to_map("PEWTER_CITY").done(town("SPAWN_PEWTER")))
        .add(heal())
        .add(talk("PEWTER_GYM", "PEWTERGYM_BROCK").label("Brock").done(badge("BOULDER")))
        .tell("Through Diglett's Cave to Route 2, where a tree has to be cut."));
}



void add_viridian(Story& story, bool){
    story.chapters.push_back("Cinnabar Island and Viridian City");

    story.segments.push_back(segment("C15_01_CINNABAR", "Find Blue on Cinnabar Island")
        .done({town("SPAWN_CINNABAR"), !event("EVENT_VIRIDIAN_GYM_BLUE")})
        .train("ROUTE_21", 11, 5)
        .add(walk_to_map("VIRIDIAN_CITY").done(town("SPAWN_VIRIDIAN")))
        .add(heal())
        .add(walk_to_map("PALLET_TOWN").done(town("SPAWN_PALLET")))
        .add(walk_to_map("CINNABAR_ISLAND").done(town("SPAWN_CINNABAR")))
        .add(talk("CINNABAR_ISLAND", "CINNABARISLAND_BLUE").label("Blue goes back to his gym").done(!event("EVENT_VIRIDIAN_GYM_BLUE")))
        .tell("Down Route 21 with Surf. The volcano has buried the town; only a Pokemon Center is left."));

    story.segments.push_back(segment("C15_02_BLAINE", "Defeat Blaine (Volcano Badge)")
        .done(badge("VOLCANO"))
        .train("ROUTE_21", 11, 5)
        .add(heal())
        .add(talk("SEAFOAM_GYM", "SEAFOAMGYM_BLAINE").label("Blaine").done(badge("VOLCANO")))
        .tell("His gym is in a cave of the Seafoam Islands, east of Cinnabar Island. Rapidash is at level 50."));

    story.segments.push_back(segment("C15_03_BLUE", "Defeat Blue (Earth Badge)")
        .done(badge("EARTH"))
        .train("ROUTE_21", 11, 5)
        .add(train(57, "ROUTE_21", 11, 5))
        .add(fly("VIRIDIAN_CITY"))
        .add(buy("VIRIDIAN_MART", "VIRIDIANMART_CLERK", "HYPER_POTION", 12))
        .add(buy("VIRIDIAN_MART", "VIRIDIANMART_CLERK", "REVIVE", 4))
        .add(heal())
        .add(talk("VIRIDIAN_GYM", "VIRIDIANGYM_BLUE").label("Blue").done(badge("EARTH")))
        .tell("The strongest leader: six Pokemon at level 54 to 58."));
}



void add_mt_silver(Story& story, bool){
    story.chapters.push_back("Mt. Silver");

    story.segments.push_back(segment("C16_01_OAK", "Show Professor Oak all sixteen badges")
        .done(event("EVENT_OPENED_MT_SILVER"))
        .train("ROUTE_21", 11, 5)
        .add(fly("PALLET_TOWN"))
        .add(talk("OAKS_LAB", "OAKSLAB_OAK").label("Professor Oak opens the way to Mt. Silver").done(event("EVENT_OPENED_MT_SILVER"))));

    story.segments.push_back(segment("C16_02_ROUTE_28", "Buy Full Restores and go to Mt. Silver")
        .done(town("SPAWN_MT_SILVER"))
        .train("ROUTE_28", 21, 11)
        .add(fly("ROUTE_23").label("Fly to the Indigo Plateau"))
        .add(buy("INDIGO_PLATEAU_POKECENTER_1F", "INDIGOPLATEAUPOKECENTER1F_CLERK", "FULL_RESTORE", 12))
        .add(buy("INDIGO_PLATEAU_POKECENTER_1F", "INDIGOPLATEAUPOKECENTER1F_CLERK", "REVIVE", 6))
        .add(buy("INDIGO_PLATEAU_POKECENTER_1F", "INDIGOPLATEAUPOKECENTER1F_CLERK", "FULL_RESTORE", 30))
        .add(heal())
        .add(walk_to_map("SILVER_CAVE_OUTSIDE").done(town("SPAWN_MT_SILVER")))
        .tell("Back through Victory Road to the gate, and west over Route 28. A Pokemon Center stands at the foot of the mountain."));

    const auto training = [&](const std::string& id, int to, const std::string& title){
        story.segments.push_back(segment(id, title)
            .done(either(level(to), gone("EVENT_RED_IN_MT_SILVER")))
            .train("SILVER_CAVE_ROOM_1", 10, 27)
            .add(heal())
            .add(train(to, "SILVER_CAVE_ROOM_1", 10, 27))
            .tell("The wild Pokemon in Mt. Silver are at level 42 to 48. This is slow: about half an hour or more for four levels."));
    };
    training("C16_03_TRAINING", 62, "Train in Mt. Silver to level 62");
    training("C16_04_TRAINING", 66, "Train in Mt. Silver to level 66");
    training("C16_05_TRAINING", 70, "Train in Mt. Silver to level 70");

    //  Red is hidden until the Hall of Fame and goes when he is beaten.
    story.segments.push_back(segment("C16_06_RED", "Defeat Red")
        .done(gone("EVENT_RED_IN_MT_SILVER"))
        .train("SILVER_CAVE_ROOM_1", 10, 27)
        .add(train(72, "SILVER_CAVE_ROOM_1", 10, 27))
        .add(heal())
        .add(talk("SILVER_CAVE_ROOM_3", "SILVERCAVEROOM3_RED").label("Red").no_center().done(gone("EVENT_RED_IN_MT_SILVER")))
        .tell("The last battle: six Pokemon at level 73 to 81. After it the credits run once more."));
}



void add_head(Story& story){
    story.badges = {
        "Zephyr", "Hive", "Plain", "Fog", "Storm", "Mineral", "Glacier", "Rising",
        "Thunder", "Marsh", "Cascade", "Rainbow", "Soul", "Boulder", "Volcano", "Earth",
    };
    story.about = {
        "The first Pokemon fights nearly every battle and gets nearly all the experience. The others are only there for the HMs: Pidgey or Hoothoot "
        "(Fly), Bellsprout (Cut), Slowpoke (Surf and Strength) and the red Gyarados (Whirlpool and Waterfall). The sixth place is for the egg of "
        "Professor Elm's aide, without which nobody passes on Route 32.",
        "Totodile is the easiest choice, since it learns Surf and Ice Punch itself. Cyndaquil has the fastest start. Chikorita is weak against the "
        "first gyms and trains a few levels more everywhere.",
        "The wild Pokemon of Johto stay weak for a long time. The longest training parts are before Whitney, before Clair, in Victory Road and in Mt. Silver.",
        "The story goes on after the Hall of Fame: the ship to Kanto, the eight badges there and Red on Mt. Silver. It can be stopped after every part.",
    };
}

void add_all(Story& story, bool crystal){
    add_new_bark(story, crystal);
    add_violet(story, crystal);
    add_azalea(story, crystal);
    add_goldenrod(story, crystal);
    add_ecruteak(story, crystal);
    add_olivine(story, crystal);
    add_mahogany(story, crystal);
    add_radio_tower(story, crystal);
    add_blackthorn(story, crystal);
    add_league(story, crystal);
    add_fast_ship(story, crystal);
    add_saffron(story, crystal);
    add_cerulean(story, crystal);
    add_fuchsia(story, crystal);
    add_pewter(story, crystal);
    add_viridian(story, crystal);
    add_mt_silver(story, crystal);
}


}
}

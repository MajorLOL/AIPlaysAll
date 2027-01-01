/*  Game Boy Story Generator: Gold, Silver and Crystal, Ecruteak City to the Rising Badge
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "Spec_Gen2.h"

namespace GBStoryGen{
namespace Gen2{


void add_ecruteak(Story& story, bool crystal){
    story.chapters.push_back("Ecruteak City");

    story.segments.push_back(segment("C4_01_SUDOWOODO", "Clear the way at the strange tree")
        .done({event("EVENT_FOUGHT_SUDOWOODO"), town("SPAWN_ECRUTEAK")})
        .train("ROUTE_35", 16, 11)
        .add(heal())
        .add(talk("ROUTE_36", "ROUTE36_WEIRD_TREE").label("Water the strange tree (Sudowoodo)").answers("YES").fights()
            .done(event("EVENT_FOUGHT_SUDOWOODO")))
        .add(walk_to_map("ECRUTEAK_CITY").done(town("SPAWN_ECRUTEAK")))
        .tell("The tree is a Sudowoodo at level 20. Behind it Route 37 leads north to Ecruteak City."));

    story.segments.push_back(segment("C4_02_KIMONO_GIRLS", "Beat the kimono girls (HM03 Surf)")
        .done(event("EVENT_GOT_HM03_SURF"))
        .train("ROUTE_38", 9, 7)
        .add(buy("ECRUTEAK_MART", "ECRUTEAKMART_CLERK", "SUPER_POTION", 6))
        .add(heal())
        .add(talk("DANCE_THEATER", "DANCETHEATER_KIMONO_GIRL1").label("Naoko").done(event("EVENT_BEAT_KIMONO_GIRL_NAOKO")))
        .add(talk("DANCE_THEATER", "DANCETHEATER_KIMONO_GIRL2").label("Sayo").done(event("EVENT_BEAT_KIMONO_GIRL_SAYO")))
        .add(talk("DANCE_THEATER", "DANCETHEATER_KIMONO_GIRL3").label("Zuki").done(event("EVENT_BEAT_KIMONO_GIRL_ZUKI")))
        .add(talk("DANCE_THEATER", "DANCETHEATER_KIMONO_GIRL4").label("Kuni").done(event("EVENT_BEAT_KIMONO_GIRL_KUNI")))
        .add(talk("DANCE_THEATER", "DANCETHEATER_KIMONO_GIRL5").label("Miki").done(event("EVENT_BEAT_KIMONO_GIRL_MIKI")))
        .add(talk("DANCE_THEATER", "DANCETHEATER_GENTLEMAN").label("Get HM03 from the gentleman").done(event("EVENT_GOT_HM03_SURF")))
        .tell("Five battles against the five evolutions of Eevee, each at level 17."));

    Segment tower = segment("C4_03_BURNED_TOWER", "The rival and the three beasts in the Burned Tower");
    tower
        .done(crystal
            ? either(Done{event("EVENT_RELEASED_THE_BEASTS"), gone("EVENT_EUSINE_IN_BURNED_TOWER")}, badge("FOG"))
            : either(event("EVENT_RIVAL_BURNED_TOWER"), badge("FOG"))
        )
        .train("ROUTE_38", 9, 7)
        //  Totodile's line fights with it, the others leave it to the Slowpoke.
        .add(teach("HM_SURF", std::string("LEAD|") + SURFERS).only({"TOTODILE"}))
        .add(teach("HM_SURF", SURFERS).only({"CHIKORITA", "CYNDAQUIL"}))
        .add(heal());
    if (crystal){
        tower
            .add(walk("BURNED_TOWER_1F", 11, 9).label("The rival").done(event("EVENT_RIVAL_BURNED_TOWER")))
            .add(walk("BURNED_TOWER_B1F", 10, 6).label("Wake the three beasts").done(event("EVENT_RELEASED_THE_BEASTS")))
            .add(talk("BURNED_TOWER_B1F", "BURNEDTOWERB1F_EUSINE").label("Eusine, who stands in the way out")
                .done({event("EVENT_RELEASED_THE_BEASTS"), gone("EVENT_EUSINE_IN_BURNED_TOWER")}))
            .tell("Eusine tells about Suicune, the rival attacks, and the floor gives way. The gym opens only after the beasts are awake.");
    }else{
        tower
            .add(walk_to_map("BURNED_TOWER_1F").label("The rival").done(event("EVENT_RIVAL_BURNED_TOWER")))
            .tell("The rival attacks at the door. The three beasts in the cellar lie behind rocks that only Rock Smash breaks, and nothing of the story waits for them: they sleep on.");
    }
    story.segments.push_back(tower);

    story.segments.push_back(segment("C4_04_MORTY", "Defeat Morty (Fog Badge)")
        .done({badge("FOG"), event("EVENT_GOT_TM30_SHADOW_BALL")})
        .train("ROUTE_38", 9, 7)
        .add(train(26, "ROUTE_38", 9, 7).only({"CYNDAQUIL", "TOTODILE"}))
        .add(train(29, "ROUTE_38", 9, 7).only({"CHIKORITA"}))
        .add(buy("ECRUTEAK_MART", "ECRUTEAKMART_CLERK", "SUPER_POTION", 8))
        .add(heal())
        .add(talk("ECRUTEAK_GYM", "ECRUTEAKGYM_MORTY").label("Morty").done({badge("FOG"), event("EVENT_GOT_TM30_SHADOW_BALL")}))
        .tell("Ghosts up to Gengar at level 25: Normal moves do nothing to them. A wrong step in the dark of the gym leads back to the entrance. With this badge Surf works outside of battles."));
}



void add_olivine(Story& story, bool crystal){
    story.chapters.push_back("Olivine City and Cianwood City");

    story.segments.push_back(segment("C5_01_OLIVINE", "Go to Olivine City (HM04 Strength)")
        .done({town("SPAWN_OLIVINE"), event("EVENT_GOT_HM04_STRENGTH")})
        .train("ROUTE_38", 9, 7)
        .add(heal())
        .add(walk_to_map("OLIVINE_CITY").done(town("SPAWN_OLIVINE")))
        .add(talk("OLIVINE_CAFE", "OlivineCafeStrengthSailorScript").label("Get HM04 from the sailor in the cafe").done(event("EVENT_GOT_HM04_STRENGTH")))
        .tell("Over Route 38 and Route 39. The rival is in Olivine City too, but does not fight."));

    story.segments.push_back(segment("C5_02_LIGHTHOUSE", "Climb the lighthouse to Jasmine")
        .done(either(event("EVENT_JASMINE_EXPLAINED_AMPHYS_SICKNESS"), event("EVENT_JASMINE_RETURNED_TO_GYM")))
        .train("ROUTE_39", 5, 24)
        .add(teach("HM_STRENGTH", PUSHERS))
        .add(buy("OLIVINE_MART", "OLIVINEMART_CLERK", "SUPER_POTION", 8))
        .add(heal())
        .add(talk("OLIVINE_LIGHTHOUSE_6F", "OLIVINELIGHTHOUSE6F_JASMINE").label("Jasmine and the sick Ampharos")
            .done(event("EVENT_JASMINE_EXPLAINED_AMPHYS_SICKNESS")))
        .tell("Jasmine does not fight in her gym before her Ampharos is well again. Some floors are reached only through a hole of the floor above."));

    story.segments.push_back(segment("C5_03_CIANWOOD", "Surf to Cianwood City for the medicine")
        .done({town("SPAWN_CIANWOOD"), event("EVENT_GOT_SECRETPOTION_FROM_PHARMACY")})
        .train("ROUTE_39", 5, 24)
        .add(train(28, "ROUTE_39", 5, 24).only({"CYNDAQUIL", "TOTODILE"}))
        .add(train(30, "ROUTE_39", 5, 24).only({"CHIKORITA"}))
        .add(heal())
        .add(walk_to_map("CIANWOOD_CITY").done(town("SPAWN_CIANWOOD")))
        .add(talk("CIANWOOD_PHARMACY", "CIANWOODPHARMACY_PHARMACIST").label("The pharmacist's SecretPotion")
            .done(event("EVENT_GOT_SECRETPOTION_FROM_PHARMACY")))
        .tell("Route 40 and Route 41 are full of swimmers who fight."));

    //  The gym's trainers stand before the boulders.
    story.segments.push_back(segment("C5_04_CHUCK", "Defeat Chuck (Storm Badge, HM02 Fly)")
        .done({badge("STORM"), event("EVENT_GOT_HM02_FLY")})
        .train("ROUTE_39", 5, 24)
        .add(buy("CIANWOOD_PHARMACY", "CIANWOODPHARMACY_PHARMACIST", "HYPER_POTION", 5))
        .add(heal())
        .add(push("CIANWOOD_GYM", "CIANWOODGYM_BOULDER2", 3, 6).label("Push the left boulder up").once())
        .add(push("CIANWOOD_GYM", "CIANWOODGYM_BOULDER4", 5, 6).label("Push the right boulder up").no_center().once())
        .add(push("CIANWOOD_GYM", "CIANWOODGYM_BOULDER3", 3, 7).label("Push the middle boulder aside").no_center().once())
        .add(talk("CIANWOOD_GYM", "CIANWOODGYM_CHUCK").label("Chuck").no_center().done({badge("STORM"), event("EVENT_GOT_TM01_DYNAMICPUNCH")}))
        .add(talk("CIANWOOD_CITY", "CianwoodCityChucksWife").label("Get HM02 from Chuck's wife").done(event("EVENT_GOT_HM02_FLY")))
        .tell(std::string("Three boulders close the way to Chuck, whose Poliwrath is at level 30.") +
            (crystal ? " Suicune shows itself in the north of the city, and Eusine fights whoever walks up to it." : "")));

    story.segments.push_back(segment("C5_05_MEDICINE", "Bring the medicine to Jasmine")
        .done(event("EVENT_JASMINE_RETURNED_TO_GYM"))
        .train("ROUTE_39", 5, 24)
        .add(teach("HM_FLY", FLIERS))
        .add(teach("TM_DYNAMICPUNCH", "LEAD").only({"CYNDAQUIL", "TOTODILE"}).optional())
        .add(fly("OLIVINE_CITY"))
        .add(heal())
        .add(talk("OLIVINE_LIGHTHOUSE_6F", "OLIVINELIGHTHOUSE6F_JASMINE").label("Give Jasmine the SecretPotion").answers("YES")
            .done(event("EVENT_JASMINE_RETURNED_TO_GYM"))));

    story.segments.push_back(segment("C5_06_JASMINE", "Defeat Jasmine (Mineral Badge)")
        .done({badge("MINERAL"), event("EVENT_GOT_TM23_IRON_TAIL")})
        .train("ROUTE_39", 5, 24)
        .add(train(32, "ROUTE_39", 5, 24).only({"CYNDAQUIL", "TOTODILE"}))
        .add(train(34, "ROUTE_39", 5, 24).only({"CHIKORITA"}))
        .add(buy("OLIVINE_MART", "OLIVINEMART_CLERK", "HYPER_POTION", 5))
        .add(heal())
        .add(talk("OLIVINE_GYM", "OLIVINEGYM_JASMINE").label("Jasmine").done({badge("MINERAL"), event("EVENT_GOT_TM23_IRON_TAIL")}))
        .tell("Two Magnemite and a Steelix at level 35: Fire and Water are strong, Chikorita has a hard time."));
}



void add_mahogany(Story& story, bool){
    story.chapters.push_back("Mahogany Town and Team Rocket");

    story.segments.push_back(segment("C6_01_ROUTE_42", "Go to Mahogany Town")
        .done(town("SPAWN_MAHOGANY"))
        .train("ROUTE_38", 9, 7)
        .add(teach("TM_IRON_TAIL", "LEAD").optional())
        .add(fly("ECRUTEAK_CITY"))
        .add(heal())
        .add(buy("ECRUTEAK_MART", "ECRUTEAKMART_CLERK", "GREAT_BALL", 12))
        .add(walk_to_map("MAHOGANY_TOWN").answers("NO").done(town("SPAWN_MAHOGANY")))
        .tell("Route 42 crosses water three times. The Great Balls are for the red Gyarados."));

    //  Beside the guarded gate of Route 43 a strip of grass goes by it.
    story.segments.push_back(segment("C6_02_RED_GYARADOS", "Catch the red Gyarados in the Lake of Rage")
        .done(either(Done{species("GYARADOS"), event("EVENT_DECIDED_TO_HELP_LANCE")}, event("EVENT_CLEARED_ROCKET_HIDEOUT")))
        .train("ROUTE_43", 12, 19)
        .add(heal())
        .add(walk("ROUTE_43", 8, 30).label("Past the gate through the grass").once())
        .add(talk("LAKE_OF_RAGE", "LAKEOFRAGE_GYARADOS").label("The red Gyarados").catches()
            .done({gone("EVENT_LAKE_OF_RAGE_RED_GYARADOS"), species("GYARADOS")}))
        .add(talk("LAKE_OF_RAGE", "LAKEOFRAGE_LANCE").label("Promise Lance to help").answers("YES").done(event("EVENT_DECIDED_TO_HELP_LANCE")))
        .tell("It is at level 30 and learns the last two HMs, Whirlpool and Waterfall; it needs a free place in the team. Team Rocket's toll at the gate of Route 43 can be avoided through the grass on its left."));

    //  Both passwords open the boss's room; the third one is known by his Murkrow.
    story.segments.push_back(segment("C6_03_PASSWORDS", "The passwords of Team Rocket's base")
        .done(event("EVENT_LEARNED_HAIL_GIOVANNI"))
        .train("ROUTE_43", 12, 19)
        .add(fly("MAHOGANY_TOWN"))
        .add(heal())
        .add(walk_to_map("MAHOGANY_MART_1F").label("Lance finds the stairs in the shop").done(event("EVENT_UNCOVERED_STAIRCASE_IN_MAHOGANY_MART")))
        .add(walk("TEAM_ROCKET_BASE_B2F", 5, 14).label("Lance heals the team").done(event("EVENT_LANCE_HEALED_YOU_IN_TEAM_ROCKET_BASE")))
        .add(talk("TEAM_ROCKET_BASE_B3F", "SlowpokeTailGrunt").label("The first password").done(event("EVENT_LEARNED_SLOWPOKETAIL")))
        .add(talk("TEAM_ROCKET_BASE_B3F", "RaticateTailGrunt").label("The second password").done(event("EVENT_LEARNED_RATICATE_TAIL")))
        .add(talk_at("TEAM_ROCKET_BASE_B3F", 10, 9).label("Open the boss's door").done(event("EVENT_OPENED_DOOR_TO_GIOVANNIS_OFFICE")))
        .add(walk("TEAM_ROCKET_BASE_B3F", 10, 10).label("Up to the open door").once())
        .add(walk("TEAM_ROCKET_BASE_B3F", 10, 8).label("The false boss").done(event("EVENT_BEAT_ROCKET_EXECUTIVEM_4")))
        .add(talk("TEAM_ROCKET_BASE_B3F", "TEAMROCKETBASEB3F_MOLTRES").label("The Murkrow's password").done(event("EVENT_LEARNED_HAIL_GIOVANNI")))
        .tell("The statues are cameras: each one that sees you calls two of Team Rocket, which is good training."));

    story.segments.push_back(segment("C6_04_TRANSMITTER", "Stop the transmitter (HM06 Whirlpool)")
        .done(event("EVENT_GOT_HM06_WHIRLPOOL"))
        .train("ROUTE_43", 12, 19)
        .add(heal())
        .add(talk_at("TEAM_ROCKET_BASE_B2F", 14, 12).label("Open the door to the transmitter")
            .done(event("EVENT_OPENED_DOOR_TO_ROCKET_HIDEOUT_TRANSMITTER")))
        .add(walk("TEAM_ROCKET_BASE_B2F", 14, 13).label("Up to the open door").once())
        .add(walk("TEAM_ROCKET_BASE_B2F", 14, 11).label("The executive").done(event("EVENT_BEAT_ROCKET_EXECUTIVEF_2")))
        .add(talk("TEAM_ROCKET_BASE_B2F", "TEAMROCKETBASEB2F_ELECTRODE1").label("The first Electrode").fights()
            .done(gone("EVENT_TEAM_ROCKET_BASE_B2F_ELECTRODE_1")))
        .add(talk("TEAM_ROCKET_BASE_B2F", "TEAMROCKETBASEB2F_ELECTRODE2").label("The second Electrode").fights()
            .done(gone("EVENT_TEAM_ROCKET_BASE_B2F_ELECTRODE_2")))
        .add(talk("TEAM_ROCKET_BASE_B2F", "TEAMROCKETBASEB2F_ELECTRODE3").label("The third Electrode").fights()
            .done(either(event("EVENT_GOT_HM06_WHIRLPOOL"), gone("EVENT_TEAM_ROCKET_BASE_B2F_ELECTRODE_3"))))
        .tell("Three Electrode at level 23 drive the machine; they like to blow themselves up. Lance gives the HM when all three are beaten."));

    story.segments.push_back(segment("C6_05_PRYCE", "Defeat Pryce (Glacier Badge)")
        .done({badge("GLACIER"), event("EVENT_GOT_TM16_ICY_WIND")})
        .train("ROUTE_43", 12, 19)
        .add(teach("HM_WHIRLPOOL", SWIMMERS))
        .add(train(33, "ROUTE_43", 12, 19).only({"CYNDAQUIL", "TOTODILE"}))
        .add(train(35, "ROUTE_43", 12, 19).only({"CHIKORITA"}))
        .add(heal())
        .add(talk("MAHOGANY_GYM", "MAHOGANYGYM_PRYCE").label("Pryce").done({badge("GLACIER"), event("EVENT_GOT_TM16_ICY_WIND")}))
        .tell("The floor of the gym is ice: you slide until something stops you. Afterwards Professor Elm calls about the Radio Tower."));
}



void add_radio_tower(Story& story, bool crystal){
    story.chapters.push_back("The Radio Tower");

    story.segments.push_back(segment("C7_01_FALSE_DIRECTOR", "The false director in the Radio Tower")
        .done(event("EVENT_BEAT_ROCKET_EXECUTIVEM_3"))
        .train("ROUTE_38", 9, 7)
        .add(fly("GOLDENROD_CITY"))
        .add(buy("GOLDENROD_DEPT_STORE_2F", "GOLDENRODDEPTSTORE2F_CLERK2", "REVIVE", 3, 50))
        .add(buy("GOLDENROD_DEPT_STORE_2F", "GOLDENRODDEPTSTORE2F_CLERK1", "SUPER_POTION", 12))
        .add(heal())
        .add(walk("RADIO_TOWER_5F", 0, 3).label("The false director (Basement Key)").done(event("EVENT_BEAT_ROCKET_EXECUTIVEM_3")))
        .tell("Team Rocket holds the tower since you have seven badges."));

    //  The switches go back whenever the hall before them or the warehouse behind
    //  them is entered, so the last steps do without the Pokemon Center. A second
    //  yes would turn a switch off again: hence the conditions.
    story.segments.push_back(segment("C7_02_SWITCHES", "The doors under Goldenrod City (Card Key)")
        .done(event("EVENT_RECEIVED_CARD_KEY"))
        .train("ROUTE_38", 9, 7)
        .add(talk_at("GOLDENROD_UNDERGROUND", 18, 6).label("Open the locked door with the Basement Key").done(event("EVENT_USED_BASEMENT_KEY")))
        .add(walk("GOLDENROD_UNDERGROUND_SWITCH_ROOM_ENTRANCES", 19, 4).label("The rival").once())
        .add(heal())
        .add(puzzle(Puzzle::GOLDENROD_SWITCHES, "GOLDENROD_UNDERGROUND_SWITCH_ROOM_ENTRANCES", 2, 1, 1).label("Turn on switch 3").no_center()
            .done(either(event("EVENT_SWITCH_3"), event("EVENT_RECEIVED_CARD_KEY"))))
        .add(puzzle(Puzzle::GOLDENROD_SWITCHES, "GOLDENROD_UNDERGROUND_SWITCH_ROOM_ENTRANCES", 10, 1, 1).label("Turn on switch 2").no_center()
            .done(either(event("EVENT_SWITCH_2"), event("EVENT_RECEIVED_CARD_KEY"))))
        .add(puzzle(Puzzle::GOLDENROD_SWITCHES, "GOLDENROD_UNDERGROUND_SWITCH_ROOM_ENTRANCES", 16, 1, 1).label("Turn on switch 1").no_center()
            .done(either(event("EVENT_SWITCH_1"), event("EVENT_RECEIVED_CARD_KEY"))))
        .add(talk("GOLDENROD_UNDERGROUND_WAREHOUSE", "GOLDENRODUNDERGROUNDWAREHOUSE_GENTLEMAN").label("The real director (Card Key)").no_center()
            .done(event("EVENT_RECEIVED_CARD_KEY")))
        .tell("Switch 3, then 2, then 1 opens the way through the shutters. The rival waits in front of them."));

    //  The emergency switch beside the warehouse opens the same doors for the way
    //  back; whoever is outside already has no use for it.
    const char* const switch_room = "GOLDENROD_UNDERGROUND_SWITCH_ROOM_ENTRANCES";
    const char* const warehouse = "GOLDENROD_UNDERGROUND_WAREHOUSE";
    story.segments.push_back(segment("C7_03_RADIO_TOWER", "Free the Radio Tower")
        .done(event("EVENT_CLEARED_RADIO_TOWER"))
        .train("ROUTE_38", 9, 7)
        .add(puzzle(Puzzle::GOLDENROD_SWITCHES, switch_room, 20, 11, 1).label("The emergency switch for the way back").no_center()
            .done(either(event("EVENT_EMERGENCY_SWITCH"), Done{!on_map(switch_room), !on_map(warehouse)})))
        .add(heal())
        .add(buy("GOLDENROD_DEPT_STORE_2F", "GOLDENRODDEPTSTORE2F_CLERK1", "SUPER_POTION", 12))
        .add(talk_at("RADIO_TOWER_3F", 14, 2).label("Open the shutter with the Card Key")
            .done(event("EVENT_USED_THE_CARD_KEY_IN_THE_RADIO_TOWER")))
        .add(walk("RADIO_TOWER_3F", 14, 3).label("Up to the open shutter").once())
        .add(walk("RADIO_TOWER_5F", 16, 5).label("The last executives").done(event("EVENT_CLEARED_RADIO_TOWER")))
        .tell(crystal ?
            "The director thanks you with the Clear Bell. It leads to Suicune, which this story leaves alone." :
            "The director thanks you with a wing: the Rainbow Wing in Gold, the Silver Wing in Silver. It leads to Ho-Oh or Lugia, which this story leaves alone."
        ));
}



void add_blackthorn(Story& story, bool crystal){
    story.chapters.push_back("Blackthorn City");

    story.segments.push_back(segment("C8_01_ROUTE_44", "Route 44 and the Ice Path (HM07 Waterfall)")
        .done(event("EVENT_GOT_HM07_WATERFALL"))
        .train("ROUTE_43", 12, 19)
        .add(buy("GOLDENROD_DEPT_STORE_5F", "GOLDENRODDEPTSTORE5F_CLERK", "TM_THUNDERPUNCH", 1, 40).only({"CYNDAQUIL"}).optional()
            .done(either(item("TM_THUNDERPUNCH"), knows("THUNDERPUNCH"))))
        .add(teach("TM_THUNDERPUNCH", "LEAD").only({"CYNDAQUIL"}).optional())
        .add(fly("MAHOGANY_TOWN"))
        .add(heal())
        .add(talk("ICE_PATH_1F", "ICEPATH1F_POKE_BALL1").label("Pick up HM07").done(event("EVENT_GOT_HM07_WATERFALL")))
        .tell("East of Mahogany Town the way is free now. The HM lies on the ice behind the entrance of the Ice Path."));

    //  All four have to fall: they make the stops on the ice one floor below. This is
    //  the order in which none of them closes the way of the next one.
    story.segments.push_back(segment("C8_02_ICE_PATH", "Push the four boulders of the Ice Path")
        .done(town("SPAWN_BLACKTHORN"))
        .train("ROUTE_43", 12, 19)
        .add(teach("HM_WATERFALL", SWIMMERS))
        .add(push("ICE_PATH_B1F", "ICEPATHB1F_BOULDER3", 5, 12).label("The first boulder down").done(gone("EVENT_BOULDER_IN_ICE_PATH_3")))
        .add(push("ICE_PATH_B1F", "ICEPATHB1F_BOULDER1", 11, 2).label("The second boulder down").done(gone("EVENT_BOULDER_IN_ICE_PATH_1")))
        .add(push("ICE_PATH_B1F", "ICEPATHB1F_BOULDER2", 4, 7).label("The third boulder down").done(gone("EVENT_BOULDER_IN_ICE_PATH_2")))
        .add(push("ICE_PATH_B1F", "ICEPATHB1F_BOULDER4", 12, 13).label("The fourth boulder down").done(gone("EVENT_BOULDER_IN_ICE_PATH_4")))
        .add(walk_to_map("BLACKTHORN_CITY").done(town("SPAWN_BLACKTHORN")))
        .tell("Each boulder falls through a hole of its own and stops you on the ice below, so that the stairs come within reach."));

    story.segments.push_back(segment("C8_03_CLAIR", "Defeat Clair")
        .done(event("EVENT_BEAT_CLAIR"))
        .train("ICE_PATH_1F", 35, 23)
        .add(train(40, "ICE_PATH_1F", 35, 23).only({"TOTODILE"}))
        .add(train(42, "ICE_PATH_1F", 35, 23).only({"CYNDAQUIL"}))
        .add(train(43, "ICE_PATH_1F", 35, 23).only({"CHIKORITA"}))
        .add(buy("BLACKTHORN_MART", "BLACKTHORNMART_CLERK", "HYPER_POTION", 8))
        .add(buy("BLACKTHORN_MART", "BLACKTHORNMART_CLERK", "REVIVE", 3))
        .add(heal())
        .add(push("BLACKTHORN_GYM_2F", "BLACKTHORNGYM2F_BOULDER6", 8, 17).label("Push the boulder in the south aside").once())
        .add(push("BLACKTHORN_GYM_2F", "BLACKTHORNGYM2F_BOULDER3", 8, 7).label("Drop a boulder into the lava").no_center()
            .done(gone("EVENT_BOULDER_IN_BLACKTHORN_GYM_3")))
        .add(push("BLACKTHORN_GYM_2F", "BLACKTHORNGYM2F_BOULDER5", 9, 1).label("Push the boulder in the north aside").no_center().once())
        .add(push("BLACKTHORN_GYM_2F", "BLACKTHORNGYM2F_BOULDER1", 8, 3).label("Drop another boulder into the lava").no_center()
            .done(gone("EVENT_BOULDER_IN_BLACKTHORN_GYM_1")))
        .add(talk("BLACKTHORN_GYM_1F", "BLACKTHORNGYM1F_CLAIR").label("Clair").done(event("EVENT_BEAT_CLAIR")))
        .tell("Boulders that fall from the upper floor bridge the lava. Three Dragonair at level 37 and a Kingdra at level 40: training against the wild Pokemon of the Ice Path (level 21 to 24) takes half an hour or more. She keeps the badge back."));

    Segment den = segment("C8_04_DRAGONS_DEN", "The Dragon's Den (Rising Badge)");
    den
        .done(badge("RISING"))
        .train("ICE_PATH_1F", 35, 23)
        .add(heal());
    if (crystal){
        den
            .add(walk_to_map("DRAGON_SHRINE").label("Answer the elder's five questions").answers("Pal|Strategy|Tough person|Love|Both").done(badge("RISING")))
            .tell("Behind the whirlpool stands the Dragon Shrine. The elder's questions: pal, strategy, tough person, love, both. Then Clair hands over the badge.");
    }else{
        den
            .add(talk("DRAGONS_DEN_B1F", "DRAGONSDENB1F_POKE_BALL1").label("Take the Dragon Fang").done(badge("RISING")))
            .tell("When you take the Dragon Fang that lies in the den, Clair comes and hands over the badge.");
    }
    story.segments.push_back(den);
}


}
}

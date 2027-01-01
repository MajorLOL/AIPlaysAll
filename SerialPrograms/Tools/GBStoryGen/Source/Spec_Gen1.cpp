/*  Game Boy Story Generator: what the stories of Red, Blue and Yellow share
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "Spec_Gen1.h"

namespace GBStoryGen{
namespace Gen1{


Steps join(std::initializer_list<Steps> parts){
    Steps ret;
    for (const Steps& part : parts){
        ret.insert(ret.end(), part.begin(), part.end());
    }
    return ret;
}
Step also_fight(const std::string& map, const std::string& person, const std::string& event_name, const std::string& label){
    return talk(map, person).label(label).done(event(event_name)).optional();
}
Step pick_up(const std::string& map, const std::string& person, const std::string& flag, const std::string& label){
    return talk(map, person).label(label).done(gone(flag));
}
Step better(const std::string& machine, const std::string& who){
    //  Who has four better moves keeps them.
    return teach(machine, who).optional().once();
}

Segment renumbered(Segment segment, const std::string& id){
    segment.id = id;
    return segment;
}

std::vector<std::string> chapters(){
    return {
        "Pallet Town",
        "The Boulder Badge",
        "Mt. Moon",
        "Bill and the S.S. Anne",
        "The Cascade Badge and the Thunder Badge",
        "The Rock Tunnel",
        "Celadon City",
        "The ghosts of Lavender Town",
        "Silph Co.",
        "Fuchsia City",
        "Cinnabar Island",
        "The last two badges",
        "The Pokemon League",
    };
}


//
//  Pallet Town
//

Segment parcel(){
    return segment("C0_02_PARCEL", "A parcel for Professor Oak")
        .done(event("EVENT_GOT_OAKS_PARCEL"))
        .train("ROUTE_1", 11, 6)
        .tell("The way north is closed until Professor Oak has the parcel that waits for him in Viridian City.")
        .add(walk_to_map("VIRIDIAN_MART").label("Take the parcel at the Viridian Mart")
            .done(event("EVENT_GOT_OAKS_PARCEL")))
    ;
}
Segment pokedex(){
    return segment("C0_03_POKEDEX", "The Pokedex")
        .done(event("EVENT_GOT_POKEDEX"))
        .train("ROUTE_1", 11, 6)
        .add(heal())
        .add(talk("OAKS_LAB", "OAKSLAB_OAK1").label("Bring the parcel to Professor Oak: the Pokedex")
            .done(event("EVENT_GOT_POKEDEX")))
    ;
}


//
//  Mt. Moon
//

Segment fossil(const Steps& prepare, const Steps& inside){
    Segment ret = segment("C2_01_FOSSIL", "Through Route 3 and Mt. Moon to the fossils")
        .done(either(event("EVENT_GOT_HELIX_FOSSIL"), event("EVENT_GOT_DOME_FOSSIL")))
        .train("ROUTE_3", 25, 10)
        .tell(
            "The trainers of Route 3 are in the way, and give the first real experience. The last Pokemon Center is on Route 4, in front "
            "of the cave. Nobody gets out of Mt. Moon before the Super Nerd at the end is beaten and one of his two fossils is taken."
        )
        .add(prepare)
        .add(walk_to_map("MT_MOON_POKECENTER").label("Over Route 3 to the Pokemon Center on Route 4"))
        .add(heal())
        .add(inside)
    ;
    ret.add(talk("MT_MOON_B2F", "MTMOONB2F_SUPER_NERD").label("The Super Nerd with the fossils")
        .done(event("EVENT_BEAT_MT_MOON_EXIT_SUPER_NERD")));
    ret.add(talk("MT_MOON_B2F", "MTMOONB2F_HELIX_FOSSIL").answers("YES").label("Take the Helix Fossil")
        .done(either(event("EVENT_GOT_HELIX_FOSSIL"), event("EVENT_GOT_DOME_FOSSIL"))));
    return ret;
}
Segment to_cerulean(const Plan& plan){
    Segment ret = segment("C2_02_CERULEAN", "Out of Mt. Moon to Cerulean City")
        .done(town("CERULEAN_CITY"))
        .train("ROUTE_3", 25, 10)
    ;
    if (plan.yellow){
        ret.add(walk("MT_MOON_B2F", 3, 5).label("Jessie and James at the way out").done(event("EVENT_BEAT_MT_MOON_3_JESSIE_JAMES")));
    }
    ret.add(walk_to_map("CERULEAN_CITY").label("Over Route 4 to Cerulean City").done(town("CERULEAN_CITY")));
    return ret;
}


//
//  Bill and the S.S. Anne
//

Segment bill(const Steps& prepare){
    return segment("C3_03_BILL", "Bill and the S.S. Ticket")
        .done(event("EVENT_GOT_SS_TICKET"))
        .train("ROUTE_25", 7, 5)
        .tell("Route 25 has many trainers: good experience. Bill has turned himself into a Pokemon by accident, and thanks for the help with his ticket.")
        .add(heal())
        .add(prepare)
        .add(also_fight("ROUTE_25", "ROUTE25_HIKER3", "EVENT_BEAT_ROUTE_25_TRAINER_8", "A Hiker on Route 25"))
        .add(also_fight("ROUTE_25", "ROUTE25_COOLTRAINER_F1", "EVENT_BEAT_ROUTE_25_TRAINER_3", "A Lass on Route 25"))
        .add(also_fight("ROUTE_25", "ROUTE25_HIKER2", "EVENT_BEAT_ROUTE_25_TRAINER_7", "A Hiker on Route 25"))
        .add(also_fight("ROUTE_25", "ROUTE25_COOLTRAINER_F2", "EVENT_BEAT_ROUTE_25_TRAINER_5", "A Lass in front of Bill's house"))
        .add(talk("BILLS_HOUSE", "BILLSHOUSE_BILL_POKEMON").answers("YES").label("Promise Bill to help him")
            .done(event("EVENT_BILL_SAID_USE_CELL_SEPARATOR")))
        .add(talk_at("BILLS_HOUSE", 1, 4).label("Start the machine at his PC")
            .done(event("EVENT_USED_CELL_SEPARATOR_ON_BILL")))
        .add(talk("BILLS_HOUSE", "BILLSHOUSE_BILL1").label("Bill gives the S.S. Ticket")
            .done(event("EVENT_GOT_SS_TICKET")))
    ;
}
Segment to_vermilion(const Steps& dig){
    return segment("C3_04_VERMILION", "The thief of Cerulean City, and south to Vermilion City")
        .done({town("VERMILION_CITY"), event("EVENT_BEAT_CERULEAN_ROCKET_THIEF")})
        .train("ROUTE_5", 9, 4)
        .tell(
            "The guard has left the robbed house: the way south goes through it and out of its back door, past the thief. "
            "Saffron City is closed for now; the Underground Path leads around it."
        )
        .add(heal())
        .add(talk("CERULEAN_CITY", "CERULEANCITY_ROCKET").label("Team Rocket's thief: he gives TM28 (Dig) back")
            .done(event("EVENT_BEAT_CERULEAN_ROCKET_THIEF")))
        .add(dig)
        .add(walk_to_map("VERMILION_CITY").label("Through the Underground Path to Vermilion City").done(town("VERMILION_CITY")))
    ;
}
Segment body_slam(){
    return segment("C3_05_BODY_SLAM", "Rich passengers, and TM08 (Body Slam) on the S.S. Anne")
        .done({gone("TOGGLE_SS_ANNE_1F_ROOMS_ITEM"), event("EVENT_BEAT_SS_ANNE_9_TRAINER_2")})
        .train("ROUTE_6", 12, 30)
        .tell("The gentlemen on board pay well, and TM08 (Body Slam) in a cabin of the first deck is a move for the whole journey.")
        .add(heal())
        .add(sell("VERMILION_MART", "VERMILIONMART_CLERK", "NUGGET").label("Sell the Nugget"))
        .add(buy("VERMILION_MART", "VERMILIONMART_CLERK", "SUPER_POTION", 5, 10))
        .add(also_fight("SS_ANNE_1F_ROOMS", "SSANNE1FROOMS_GENTLEMAN1", "EVENT_BEAT_SS_ANNE_8_TRAINER_0", "A Gentleman in a cabin"))
        .add(also_fight("SS_ANNE_1F_ROOMS", "SSANNE1FROOMS_GENTLEMAN2", "EVENT_BEAT_SS_ANNE_8_TRAINER_1", "A Gentleman in a cabin"))
        .add(pick_up("SS_ANNE_1F_ROOMS", "SSANNE1FROOMS_TM_BODY_SLAM", "TOGGLE_SS_ANNE_1F_ROOMS_ITEM", "TM08 (Body Slam) in a cabin"))
        .add(better("TM_BODY_SLAM", "LEAD"))
        .add(also_fight("SS_ANNE_2F_ROOMS", "SSANNE2FROOMS_GENTLEMAN1", "EVENT_BEAT_SS_ANNE_9_TRAINER_0", "A Gentleman on the second deck"))
        .add(also_fight("SS_ANNE_2F_ROOMS", "SSANNE2FROOMS_FISHER", "EVENT_BEAT_SS_ANNE_9_TRAINER_1", "A Fisherman on the second deck"))
        .add(talk("SS_ANNE_2F_ROOMS", "SSANNE2FROOMS_GENTLEMAN2").label("A Gentleman on the second deck").done(event("EVENT_BEAT_SS_ANNE_9_TRAINER_2")))
    ;
}
Segment crew(){
    return segment("C3_06_CREW", "The sailors below deck")
        .done(event("EVENT_BEAT_SS_ANNE_10_TRAINER_3"))
        .train("ROUTE_6", 12, 30)
        .tell("Nobody has to be fought down there. But their Water Pokemon give much more experience than the wild ones of the roads around.")
        .add(heal())
        .add(also_fight("SS_ANNE_B1F_ROOMS", "SSANNEB1FROOMS_SAILOR3", "EVENT_BEAT_SS_ANNE_10_TRAINER_2", "A Sailor below deck"))
        .add(also_fight("SS_ANNE_B1F_ROOMS", "SSANNEB1FROOMS_SAILOR5", "EVENT_BEAT_SS_ANNE_10_TRAINER_4", "A Sailor below deck"))
        .add(also_fight("SS_ANNE_B1F_ROOMS", "SSANNEB1FROOMS_FISHER", "EVENT_BEAT_SS_ANNE_10_TRAINER_5", "A Fisherman below deck"))
        .add(also_fight("SS_ANNE_B1F_ROOMS", "SSANNEB1FROOMS_SAILOR2", "EVENT_BEAT_SS_ANNE_10_TRAINER_1", "A Sailor below deck"))
        .add(talk("SS_ANNE_B1F_ROOMS", "SSANNEB1FROOMS_SAILOR4").label("A Sailor below deck").done(event("EVENT_BEAT_SS_ANNE_10_TRAINER_3")))
    ;
}
Segment ss_anne(const Plan& plan){
    return segment("C3_07_SS_ANNE", "The rival and HM01 (Cut) on the S.S. Anne")
        .done({event("EVENT_GOT_HM01"), knows("CUT")})
        .train("ROUTE_6", 12, 30)
        .tell("The rival waits in front of the captain's cabin. The ship leaves for ever when the player goes ashore with HM01.")
        .add(heal())
        .add(talk("SS_ANNE_CAPTAINS_ROOM", "SSANNECAPTAINSROOM_CAPTAIN").label("Past the rival to the captain: HM01 (Cut)")
            .done(event("EVENT_GOT_HM01")))
        .add(teach("HM_CUT", plan.cut))
    ;
}


//
//  Two badges
//

Segment route_11(){
    return segment("C4_01_ROUTE_11", "The trainers of Route 11")
        .done(event("EVENT_BEAT_ROUTE_11_TRAINER_8"))
        .train("DIGLETTS_CAVE", 36, 31)
        .tell("East of Vermilion City nine trainers stand in the grass: the shortest way to the levels that two gyms ask for.")
        .add(heal())
        .add(also_fight("ROUTE_11", "ROUTE11_YOUNGSTER1", "EVENT_BEAT_ROUTE_11_TRAINER_2", "A Youngster on Route 11"))
        .add(also_fight("ROUTE_11", "ROUTE11_GAMBLER1", "EVENT_BEAT_ROUTE_11_TRAINER_0", "A Gambler on Route 11"))
        .add(also_fight("ROUTE_11", "ROUTE11_YOUNGSTER4", "EVENT_BEAT_ROUTE_11_TRAINER_9", "A Youngster on Route 11"))
        .add(also_fight("ROUTE_11", "ROUTE11_YOUNGSTER2", "EVENT_BEAT_ROUTE_11_TRAINER_4", "A Youngster on Route 11"))
        .add(also_fight("ROUTE_11", "ROUTE11_GAMBLER2", "EVENT_BEAT_ROUTE_11_TRAINER_1", "A Gambler on Route 11"))
        .add(also_fight("ROUTE_11", "ROUTE11_GAMBLER4", "EVENT_BEAT_ROUTE_11_TRAINER_6", "A Gambler on Route 11"))
        .add(also_fight("ROUTE_11", "ROUTE11_YOUNGSTER3", "EVENT_BEAT_ROUTE_11_TRAINER_7", "A Youngster on Route 11"))
        .add(also_fight("ROUTE_11", "ROUTE11_GAMBLER3", "EVENT_BEAT_ROUTE_11_TRAINER_5", "A Gambler on Route 11"))
        .add(talk("ROUTE_11", "ROUTE11_SUPER_NERD2").label("An Engineer on Route 11").done(event("EVENT_BEAT_ROUTE_11_TRAINER_8")))
    ;
}
Segment misty(const Steps& prepare){
    return segment("C4_02_MISTY", "Defeat Misty (Cascade Badge)")
        .done({badge("CASCADE"), event("EVENT_GOT_TM11")})
        .train("ROUTE_24", 5, 18)
        .tell("Back north to Cerulean City. With her badge CUT works outside of battles. Starmie (level 21) is fast and hits hard: a high level is the best answer.")
        .add(prepare)
        .add(heal())
        .add(buy("CERULEAN_MART", "CERULEANMART_CLERK", "POTION", 5, 20))
        .add(talk("CERULEAN_GYM", "CERULEANGYM_MISTY").label("Misty (Staryu, Starmie)").done({badge("CASCADE"), event("EVENT_GOT_TM11")}))
    ;
}
Segment surge(const Steps& prepare){
    return segment("C4_03_SURGE", "Defeat Lt. Surge (Thunder Badge)")
        .done({badge("THUNDER"), event("EVENT_GOT_TM24")})
        .train("DIGLETTS_CAVE", 36, 31)
        .tell("The tree in front of the gym is cut. Two of the trash cans hide the switches of the door; which ones is read from the game.")
        .add(heal())
        .add(prepare)
        .add(heal())
        .add(buy("VERMILION_MART", "VERMILIONMART_CLERK", "SUPER_POTION", 5, 10))
        .add(puzzle(Puzzle::VERMILION_CANS, "VERMILION_GYM").label("The two switches in the trash cans")
            .done(event("EVENT_2ND_LOCK_OPENED")))
        .add(talk("VERMILION_GYM", "VERMILIONGYM_LT_SURGE").label("Lt. Surge").done({badge("THUNDER"), event("EVENT_GOT_TM24")}))
    ;
}


//
//  The Rock Tunnel
//

Segment to_lavender(const Steps& prepare){
    return segment("C5_01_ROCK_TUNNEL", "Route 9 and the Rock Tunnel to Lavender Town")
        .done(town("LAVENDER_TOWN"))
        .train("ROUTE_10", 13, 9)
        .tell("The tunnel is dark on the screen, but the way is known without FLASH. The Pokemon Center on Route 10 is the last one before it.")
        .add(prepare)
        .add(heal())
        .add(walk_to_map("ROCK_TUNNEL_POKECENTER").label("Over Route 9 to the Pokemon Center in front of the Rock Tunnel"))
        .add(heal())
        .add(walk_to_map("LAVENDER_TOWN").label("Through the Rock Tunnel to Lavender Town").done(town("LAVENDER_TOWN")))
    ;
}
Segment to_celadon(){
    return segment("C5_02_CELADON", "Route 8 to Celadon City")
        .done(town("CELADON_CITY"))
        .train("ROUTE_8", 37, 10)
        .add(heal())
        .add(also_fight("ROUTE_8", "ROUTE8_COOLTRAINER_F4", "EVENT_BEAT_ROUTE_8_TRAINER_8", "A Lass on Route 8"))
        .add(also_fight("ROUTE_8", "ROUTE8_SUPER_NERD2", "EVENT_BEAT_ROUTE_8_TRAINER_2", "A Super Nerd on Route 8"))
        .add(also_fight("ROUTE_8", "ROUTE8_COOLTRAINER_F2", "EVENT_BEAT_ROUTE_8_TRAINER_5", "A Lass on Route 8"))
        .add(also_fight("ROUTE_8", "ROUTE8_COOLTRAINER_F3", "EVENT_BEAT_ROUTE_8_TRAINER_6", "A Lass on Route 8"))
        .add(also_fight("ROUTE_8", "ROUTE8_GAMBLER1", "EVENT_BEAT_ROUTE_8_TRAINER_1", "A Gambler on Route 8"))
        .add(also_fight("ROUTE_8", "ROUTE8_SUPER_NERD1", "EVENT_BEAT_ROUTE_8_TRAINER_0", "A Super Nerd on Route 8"))
        .add(walk_to_map("CELADON_CITY").label("Over Route 8 and through the Underground Path to Celadon City").done(town("CELADON_CITY")))
    ;
}


//
//  Celadon City
//

Segment drinks(const Steps& ice_beam){
    return segment("C6_01_DRINKS", "Drinks for the guards of Saffron City")
        .done(town("SAFFRON_CITY"))
        .train("ROUTE_7", 8, 2)
        .tell(
            "The machines on the roof of the Celadon Mart sell Fresh Water: the best medicine for its price. "
            "One bottle opens all gates of Saffron City, and a look inside is enough to FLY there later."
        )
        .add(heal())
        .add(ice_beam)
        .add(talk_at("CELADON_MART_ROOF", 10, 1).answers("FRESH WATER").label("Fresh Water from the machine on the roof (8 bottles)")
            .done(item("FRESH_WATER", 8)))
        .add(walk_to_map("SAFFRON_CITY").label("Give a guard a drink, and into Saffron City").done(town("SAFFRON_CITY")))
    ;
}
Segment hm_fly(const Plan& plan){
    return segment("C6_02_FLY", "HM02 (Fly)")
        .done({event("EVENT_GOT_HM02"), knows("FLY")})
        .train("ROUTE_7", 8, 2)
        .tell("Behind a small tree on Route 16, west of Celadon City, stands a house where a girl gives HM02 away.")
        .add(heal())
        .add(talk("ROUTE_16_FLY_HOUSE", "ROUTE16FLYHOUSE_BRUNETTE_GIRL").label("The girl in the house on Route 16: HM02 (Fly)")
            .done(event("EVENT_GOT_HM02")))
        .add(teach("HM_FLY", plan.fly))
    ;
}
Segment game_corner(){
    return segment("C6_03_GAME_CORNER", "The secret of the Game Corner")
        .done(event("EVENT_FOUND_ROCKET_HIDEOUT"))
        .train("ROUTE_7", 8, 2)
        .tell("A Rocket guards a poster in the Game Corner; the switch behind it opens the stairs to the hideout.")
        .add(heal())
        .add(talk("GAME_CORNER", "GAMECORNER_ROCKET").label("The Rocket in front of the poster")
            .done(gone("TOGGLE_GAME_CORNER_ROCKET")))
        .add(talk_at("GAME_CORNER", 9, 4).label("The switch behind the poster").done(event("EVENT_FOUND_ROCKET_HIDEOUT")))
    ;
}
Segment lift_key(const Plan& plan){
    const std::string rocket = plan.yellow ? "ROCKETHIDEOUTB4F_ROCKET" : "ROCKETHIDEOUTB4F_ROCKET3";
    return segment("C6_04_LIFT_KEY", "The Lift Key in the Rocket Hideout")
        .done(item("LIFT_KEY"))
        .train("ROUTE_7", 8, 2)
        .tell(
            "Arrow tiles on the way down carry the player along. "
            "The Rocket at the end of the stairs drops the Lift Key when he is talked to again after his battle."
        )
        .add(heal())
        .add(talk("ROCKET_HIDEOUT_B4F", rocket).label("The Rocket with the key, four floors down")
            .done(event("EVENT_BEAT_ROCKET_HIDEOUT_4_TRAINER_2")))
        .add(talk("ROCKET_HIDEOUT_B4F", rocket).label("Talk to him again: he drops the Lift Key")
            .done(event("EVENT_ROCKET_DROPPED_LIFT_KEY")))
        .add(talk("ROCKET_HIDEOUT_B4F", "ROCKETHIDEOUTB4F_LIFT_KEY").label("Pick the Lift Key up").done(item("LIFT_KEY")))
    ;
}
Segment silph_scope(const Plan& plan){
    const std::string lift = "ROCKET_HIDEOUT_ELEVATOR";
    const std::string floor = "ROCKET_HIDEOUT_B4F";
    //  The boss's room is a part of B4F that only the lift leads to. Down there
    //  already: no second ride.
    const auto down = [&]{
        return elevator(lift, "B4F").label("Down to B4F with the lift").done(on_map(floor));
    };
    Segment ret = segment("C6_05_SILPH_SCOPE", "Giovanni in the Rocket Hideout: the Silph Scope")
        .done(item("SILPH_SCOPE"))
        .train("ROUTE_7", 8, 2)
        .tell("With the key the lift stops at the door of the boss. After Giovanni's defeat the Silph Scope lies on the floor: it shows what the ghosts of Lavender Town are.")
        .add(heal())
        .add(elevator(lift, "B4F").label("With the lift to the boss"))
    ;
    if (plan.yellow){
        ret.add(walk(floor, 25, 14).label("Jessie and James").done(event("EVENT_BEAT_ROCKET_HIDEOUT_4_JESSIE_JAMES")));
    }else{
        ret.add(talk(floor, "ROCKETHIDEOUTB4F_ROCKET1").label("The first guard at the door")
            .done(event("EVENT_BEAT_ROCKET_HIDEOUT_4_TRAINER_0")));
        ret.add(down());
        ret.add(talk(floor, "ROCKETHIDEOUTB4F_ROCKET2").label("The second guard: the door opens")
            .done(event("EVENT_BEAT_ROCKET_HIDEOUT_4_TRAINER_1")));
    }
    ret.add(down());
    ret.add(talk(floor, "ROCKETHIDEOUTB4F_GIOVANNI").label("Giovanni").done(event("EVENT_BEAT_ROCKET_HIDEOUT_GIOVANNI")));
    ret.add(down());
    ret.add(talk(floor, "ROCKETHIDEOUTB4F_SILPH_SCOPE").label("Pick the Silph Scope up").done(item("SILPH_SCOPE")));
    return ret;
}
Segment erika(const Steps& prepare){
    return segment("C6_06_ERIKA", "Defeat Erika (Rainbow Badge)")
        .done({badge("RAINBOW"), event("EVENT_GOT_TM21")})
        .train("ROUTE_7", 8, 2)
        .tell("Two small trees, one in the south of the city and one in the gym, are cut on the way.")
        .add(elevator("ROCKET_HIDEOUT_ELEVATOR", "B2F").label("Out of the hideout with the lift").done(!on_map("ROCKET_HIDEOUT_B4F")))
        .add(heal())
        .add(prepare)
        .add(heal())
        .add(talk("CELADON_GYM", "CELADONGYM_ERIKA").label("Erika").done({badge("RAINBOW"), event("EVENT_GOT_TM21")}))
    ;
}


//
//  The Pokemon Tower
//

Segment tower_rival(){
    return segment("C7_01_TOWER", "The rival in the Pokemon Tower")
        .done(event("EVENT_BEAT_POKEMON_TOWER_RIVAL"))
        .train("ROUTE_8", 37, 10)
        .add(fly("LAVENDER_TOWN").label("FLY to Lavender Town"))
        .add(heal())
        .add(buy("LAVENDER_MART", "LAVENDERMART_CLERK", "SUPER_POTION", 6, 20))
        //  The bag holds 20 kinds of things: a leader keeps his TM when it is full.
        .add(sell("LAVENDER_MART", "LAVENDERMART_CLERK", "TM_MEGA_DRAIN"))
        .add(sell("LAVENDER_MART", "LAVENDERMART_CLERK", "TM_DIG"))
        .add(sell("LAVENDER_MART", "LAVENDERMART_CLERK", "TM_BUBBLEBEAM"))
        .add(sell("LAVENDER_MART", "LAVENDERMART_CLERK", "TM_THUNDERBOLT"))
        .add(walk("POKEMON_TOWER_2F", 15, 5).label("The rival on the second floor").done(event("EVENT_BEAT_POKEMON_TOWER_RIVAL")))
    ;
}
Segment marowak(){
    return segment("C7_02_MAROWAK", "The ghost on the stairs")
        .done(event("EVENT_BEAT_GHOST_MAROWAK"))
        .train("ROUTE_8", 37, 10)
        .tell(
            "Normal moves do nothing to Gastly and Haunter: the other moves have to do it. A Rare Candy lies in the only passage to the stairs "
            "of the sixth floor. The Silph Scope shows that the ghost there is a Marowak: it is beaten, it cannot be caught."
        )
        .add(heal())
        .add(pick_up("POKEMON_TOWER_6F", "POKEMONTOWER6F_RARE_CANDY", "TOGGLE_POKEMON_TOWER_6F_ITEM_1", "The Rare Candy in the passage of the sixth floor"))
        .add(use("RARE_CANDY", "LEAD").optional().label("A level for the first of the team").done(!item("RARE_CANDY")))
        .add(walk("POKEMON_TOWER_6F", 10, 16).fights().label("The ghost of Marowak").done(event("EVENT_BEAT_GHOST_MAROWAK")))
    ;
}
Segment poke_flute(const Plan& plan){
    Segment ret = segment("C7_03_POKE_FLUTE", "Free Mr. Fuji: the Poke Flute")
        .done(event("EVENT_GOT_POKE_FLUTE"))
        .train("ROUTE_8", 37, 10)
        .tell("Mr. Fuji takes the player home from the top floor. His flute wakes the two Snorlax that close the roads to Fuchsia City.")
    ;
    if (plan.yellow){
        ret.add(walk("POKEMON_TOWER_7F", 10, 12).label("Jessie and James on the top floor").done(event("EVENT_BEAT_POKEMONTOWER_7_JESSIE_JAMES")));
    }else{
        ret.add(talk("POKEMON_TOWER_7F", "POKEMONTOWER7F_ROCKET1").label("The first Rocket on the top floor")
            .done(event("EVENT_BEAT_POKEMONTOWER_7_TRAINER_0")));
        ret.add(talk("POKEMON_TOWER_7F", "POKEMONTOWER7F_ROCKET2").label("The second Rocket")
            .done(event("EVENT_BEAT_POKEMONTOWER_7_TRAINER_1")));
        ret.add(talk("POKEMON_TOWER_7F", "POKEMONTOWER7F_ROCKET3").label("The third Rocket")
            .done(event("EVENT_BEAT_POKEMONTOWER_7_TRAINER_2")));
    }
    ret.add(talk("POKEMON_TOWER_7F", "POKEMONTOWER7F_MR_FUJI").label("Free Mr. Fuji").done(event("EVENT_RESCUED_MR_FUJI")));
    ret.add(talk("MR_FUJIS_HOUSE", "MRFUJISHOUSE_MR_FUJI").label("Mr. Fuji gives the Poke Flute").done(event("EVENT_GOT_POKE_FLUTE")));
    return ret;
}


//
//  Silph Co.
//

Segment card_key(const Steps& prepare){
    return segment("C8_01_CARD_KEY", "The Card Key of Silph Co.")
        .done(item("CARD_KEY"))
        .train("ROUTE_8", 37, 10)
        .tell("The Rocket at the entrance has fallen asleep since Mr. Fuji is free. The Card Key on the fifth floor opens all doors of the building.")
        .add(heal())
        .add(prepare)
        .add(fly("SAFFRON_CITY").label("FLY to Saffron City"))
        .add(heal())
        .add(buy("SAFFRON_MART", "SAFFRONMART_CLERK", "HYPER_POTION", 4, 30))
        .add(talk("SILPH_CO_5F", "SILPHCO5F_CARD_KEY").label("The Card Key on the fifth floor").done(item("CARD_KEY")))
    ;
}
Segment silph_guards(){
    return segment("C8_02_ROCKETS", "The guards of Silph Co.")
        .done(event("EVENT_BEAT_SILPH_CO_9F_TRAINER_1"))
        .train("ROUTE_8", 37, 10)
        .tell("Team Rocket and its scientists are on all floors. The rival is much stronger than on his last visit: their experience is needed.")
        .add(heal())
        .add(also_fight("SILPH_CO_2F", "SILPHCO2F_SCIENTIST2", "EVENT_BEAT_SILPH_CO_2F_TRAINER_1", "A Scientist on the second floor"))
        .add(also_fight("SILPH_CO_2F", "SILPHCO2F_ROCKET2", "EVENT_BEAT_SILPH_CO_2F_TRAINER_3", "A Rocket on the second floor"))
        .add(also_fight("SILPH_CO_2F", "SILPHCO2F_SCIENTIST1", "EVENT_BEAT_SILPH_CO_2F_TRAINER_0", "A Scientist on the second floor"))
        .add(also_fight("SILPH_CO_3F", "SILPHCO3F_SCIENTIST", "EVENT_BEAT_SILPH_CO_3F_TRAINER_1", "A Scientist on the third floor"))
        .add(also_fight("SILPH_CO_3F", "SILPHCO3F_ROCKET", "EVENT_BEAT_SILPH_CO_3F_TRAINER_0", "A Rocket on the third floor"))
        .add(also_fight("SILPH_CO_5F", "SILPHCO5F_SCIENTIST", "EVENT_BEAT_SILPH_CO_5F_TRAINER_1", "A Scientist on the fifth floor"))
        .add(also_fight("SILPH_CO_5F", "SILPHCO5F_ROCKER", "EVENT_BEAT_SILPH_CO_5F_TRAINER_2", "A Juggler on the fifth floor"))
        .add(also_fight("SILPH_CO_6F", "SILPHCO6F_ROCKET2", "EVENT_BEAT_SILPH_CO_6F_TRAINER_2", "A Rocket on the sixth floor"))
        .add(also_fight("SILPH_CO_6F", "SILPHCO6F_SCIENTIST", "EVENT_BEAT_SILPH_CO_6F_TRAINER_1", "A Scientist on the sixth floor"))
        .add(also_fight("SILPH_CO_8F", "SILPHCO8F_ROCKET2", "EVENT_BEAT_SILPH_CO_8F_TRAINER_2", "A Rocket on the eighth floor"))
        .add(also_fight("SILPH_CO_8F", "SILPHCO8F_ROCKET1", "EVENT_BEAT_SILPH_CO_8F_TRAINER_0", "A Rocket on the eighth floor"))
        .add(also_fight("SILPH_CO_9F", "SILPHCO9F_ROCKET2", "EVENT_BEAT_SILPH_CO_9F_TRAINER_2", "A Rocket on the ninth floor"))
        .add(talk("SILPH_CO_9F", "SILPHCO9F_SCIENTIST").label("A Scientist on the ninth floor").done(event("EVENT_BEAT_SILPH_CO_9F_TRAINER_1")))
    ;
}
Segment silph_rival(const Steps& machines){
    return segment("C8_03_SILPH_RIVAL", "The rival on the seventh floor")
        .done(event("EVENT_BEAT_SILPH_CO_RIVAL"))
        .train("ROUTE_8", 37, 10)
        .tell("TM26 (Earthquake) on the tenth floor is the best move that a machine teaches. The rival stands at the end of the teleporter of the third floor.")
        .add(machines)
        .add(heal())
        .add(walk("SILPH_CO_7F", 3, 3).label("The rival on the seventh floor").done(event("EVENT_BEAT_SILPH_CO_RIVAL")))
    ;
}
Segment silph_giovanni(const Plan& plan){
    Segment ret = segment("C8_05_PRESIDENT", "Giovanni on the top floor of Silph Co.")
        .done(event("EVENT_BEAT_SILPH_CO_GIOVANNI"))
        .train("ROUTE_8", 37, 10)
        .tell("The teleporter behind the rival leads to the eleventh floor. After Giovanni's defeat Team Rocket leaves the city, and Sabrina's gym is open.")
        .add(heal())
    ;
    if (plan.yellow){
        ret.add(walk("SILPH_CO_11F", 3, 3).label("Jessie and James at the teleporter").done(event("EVENT_BEAT_SILPH_CO_11F_JESSIE_JAMES")));
    }
    ret.add(walk("SILPH_CO_11F", 6, 13).label("Giovanni").done(event("EVENT_BEAT_SILPH_CO_GIOVANNI")));
    return ret;
}


//
//  Fuchsia City
//

Segment snorlax(){
    return segment("C9_01_SNORLAX", "The Snorlax of Route 12")
        .done(event("EVENT_BEAT_ROUTE12_SNORLAX"))
        .train("ROUTE_8", 37, 10)
        .tell("The flute wakes the Snorlax (level 30) on the bridges south of Lavender Town.")
        .add(fly("LAVENDER_TOWN").label("FLY to Lavender Town"))
        .add(heal())
        .add(use_at("POKE_FLUTE", "ROUTE_12", "ROUTE12_SNORLAX").label("Wake the Snorlax with the Poke Flute, and beat it")
            .done(event("EVENT_BEAT_ROUTE12_SNORLAX")))
    ;
}
Segment route_13(){
    return segment("C9_02_ROUTE_13", "Down the coast to Route 13")
        .done(event("EVENT_BEAT_ROUTE_13_TRAINER_9"))
        .train("ROUTE_8", 37, 10)
        .tell("Between the fences of Route 13 stand ten trainers.")
        .add(heal())
        .add(also_fight("ROUTE_13", "ROUTE13_COOLTRAINER_F1", "EVENT_BEAT_ROUTE_13_TRAINER_1", "A Jr. Trainer on Route 13"))
        .add(also_fight("ROUTE_13", "ROUTE13_COOLTRAINER_F4", "EVENT_BEAT_ROUTE_13_TRAINER_4", "A Jr. Trainer on Route 13"))
        .add(also_fight("ROUTE_13", "ROUTE13_COOLTRAINER_F3", "EVENT_BEAT_ROUTE_13_TRAINER_3", "A Jr. Trainer on Route 13"))
        .add(also_fight("ROUTE_13", "ROUTE13_COOLTRAINER_M2", "EVENT_BEAT_ROUTE_13_TRAINER_5", "A Bird Keeper on Route 13"))
        .add(also_fight("ROUTE_13", "ROUTE13_BIKER", "EVENT_BEAT_ROUTE_13_TRAINER_8", "A Biker on Route 13"))
        .add(talk("ROUTE_13", "ROUTE13_COOLTRAINER_M3").label("A Bird Keeper on Route 13").done(event("EVENT_BEAT_ROUTE_13_TRAINER_9")))
    ;
}
Segment to_fuchsia(){
    return segment("C9_03_FUCHSIA", "Route 14 and 15 to Fuchsia City")
        //  Not the town alone: the nearest Pokemon Center may be the one there.
        .done({town("FUCHSIA_CITY"), event("EVENT_BEAT_ROUTE_15_TRAINER_9")})
        .train("ROUTE_8", 37, 10)
        .tell("Bikers and Bird Keepers: with them the team is ready for the gym of Fuchsia City.")
        .add(also_fight("ROUTE_14", "ROUTE14_COOLTRAINER_M1", "EVENT_BEAT_ROUTE_14_TRAINER_0", "A Bird Keeper on Route 14"))
        .add(also_fight("ROUTE_14", "ROUTE14_COOLTRAINER_M2", "EVENT_BEAT_ROUTE_14_TRAINER_1", "A Bird Keeper on Route 14"))
        .add(also_fight("ROUTE_14", "ROUTE14_COOLTRAINER_M3", "EVENT_BEAT_ROUTE_14_TRAINER_2", "A Bird Keeper on Route 14"))
        .add(also_fight("ROUTE_14", "ROUTE14_COOLTRAINER_M4", "EVENT_BEAT_ROUTE_14_TRAINER_3", "A Bird Keeper on Route 14"))
        .add(also_fight("ROUTE_14", "ROUTE14_BIKER2", "EVENT_BEAT_ROUTE_14_TRAINER_7", "A Biker on Route 14"))
        .add(also_fight("ROUTE_14", "ROUTE14_BIKER3", "EVENT_BEAT_ROUTE_14_TRAINER_8", "A Biker on Route 14"))
        .add(also_fight("ROUTE_14", "ROUTE14_BIKER1", "EVENT_BEAT_ROUTE_14_TRAINER_6", "A Biker on Route 14"))
        .add(also_fight("ROUTE_15", "ROUTE15_BIKER1", "EVENT_BEAT_ROUTE_15_TRAINER_6", "A Biker on Route 15"))
        .add(also_fight("ROUTE_15", "ROUTE15_BIKER2", "EVENT_BEAT_ROUTE_15_TRAINER_7", "A Biker on Route 15"))
        .add(also_fight("ROUTE_15", "ROUTE15_COOLTRAINER_F1", "EVENT_BEAT_ROUTE_15_TRAINER_0", "A Jr. Trainer on Route 15"))
        .add(also_fight("ROUTE_15", "ROUTE15_COOLTRAINER_M2", "EVENT_BEAT_ROUTE_15_TRAINER_3", "A Bird Keeper on Route 15"))
        .add(also_fight("ROUTE_15", "ROUTE15_COOLTRAINER_M1", "EVENT_BEAT_ROUTE_15_TRAINER_2", "A Bird Keeper on Route 15"))
        .add(talk("ROUTE_15", "ROUTE15_COOLTRAINER_F4").label("A Jr. Trainer on Route 15").done(event("EVENT_BEAT_ROUTE_15_TRAINER_9")))
        .add(walk_to_map("FUCHSIA_CITY").label("Into Fuchsia City").done(town("FUCHSIA_CITY")))
    ;
}
Segment safari_zone(const Plan& plan){
    return segment("C9_04_SAFARI_ZONE", "HM03 (Surf) and HM04 (Strength) in the Safari Zone")
        .done({event("EVENT_GOT_HM03"), event("EVENT_GOT_HM04"), knows("SURF"), knows("STRENGTH")})
        .train("ROUTE_15", 18, 9)
        .tell(
            "500 steps for 500: the straight way through the east, the north and the west of the zone takes about 350 of them. The Warden's teeth "
            "lie on it, and the secret house at its end gives HM03. The Warden gives HM04 for his teeth."
        )
        .add(heal())
        .add(talk("SAFARI_ZONE_WEST", "SAFARIZONEWEST_GOLD_TEETH").label("The Gold Teeth in the west of the Safari Zone")
            .done(either(item("GOLD_TEETH"), event("EVENT_GAVE_GOLD_TEETH"))))
        .add(talk("SAFARI_ZONE_SECRET_HOUSE", "SAFARIZONESECRETHOUSE_FISHING_GURU").label("The secret house: HM03 (Surf)")
            .done(event("EVENT_GOT_HM03")))
        .add(teach("HM_SURF", plan.surf))
        .add(talk("WARDENS_HOUSE", "WARDENSHOUSE_WARDEN").label("Bring the Warden his teeth: HM04 (Strength)")
            .done(event("EVENT_GOT_HM04")))
        .add(teach("HM_STRENGTH", plan.strength))
    ;
}
Segment koga(const Steps& prepare){
    return segment("C9_05_KOGA", "Defeat Koga (Soul Badge)")
        .done({badge("SOUL"), event("EVENT_GOT_TM06")})
        .train("ROUTE_15", 18, 9)
        .tell("Invisible walls stand between the player and Koga. His badge is the one that SURF needs outside of battles.")
        .add(heal())
        .add(prepare)
        .add(heal())
        .add(also_fight("FUCHSIA_GYM", "FUCHSIAGYM_ROCKER1", "EVENT_BEAT_FUCHSIA_GYM_TRAINER_0", "A Juggler in the gym"))
        .add(also_fight("FUCHSIA_GYM", "FUCHSIAGYM_ROCKER5", "EVENT_BEAT_FUCHSIA_GYM_TRAINER_4", "A Tamer in the gym"))
        .add(also_fight("FUCHSIA_GYM", "FUCHSIAGYM_ROCKER2", "EVENT_BEAT_FUCHSIA_GYM_TRAINER_1", "A Juggler in the gym"))
        .add(also_fight("FUCHSIA_GYM", "FUCHSIAGYM_ROCKER6", "EVENT_BEAT_FUCHSIA_GYM_TRAINER_5", "A Juggler in the gym"))
        .add(also_fight("FUCHSIA_GYM", "FUCHSIAGYM_ROCKER4", "EVENT_BEAT_FUCHSIA_GYM_TRAINER_3", "A Tamer in the gym"))
        .add(also_fight("FUCHSIA_GYM", "FUCHSIAGYM_ROCKER3", "EVENT_BEAT_FUCHSIA_GYM_TRAINER_2", "A Juggler in the gym"))
        .add(heal())
        .add(talk("FUCHSIA_GYM", "FUCHSIAGYM_KOGA").label("Koga").done({badge("SOUL"), event("EVENT_GOT_TM06")}))
    ;
}


//
//  Cinnabar Island
//

Segment to_cinnabar(){
    return segment("C10_01_CINNABAR", "Over the sea to Cinnabar Island")
        .done(town("CINNABAR_ISLAND"))
        .train("ROUTE_1", 11, 6)
        .tell("From Pallet Town straight south over the water of Route 21. The Seafoam Islands and their boulders are not needed.")
        .add(fly("PALLET_TOWN").label("FLY to Pallet Town"))
        .add(walk_to_map("CINNABAR_ISLAND").label("SURF over Route 21 to Cinnabar Island").done(town("CINNABAR_ISLAND")))
    ;
}
Segment secret_key(){
    //  The switches turn the doors of all floors, and the island resets them: no
    //  way back to the Pokemon Center in the middle of it.
    return segment("C10_02_SECRET_KEY", "The Secret Key in the Pokemon Mansion")
        .done(item("SECRET_KEY"))
        .train("POKEMON_MANSION_1F", 5, 25)
        .tell(
            "Switches in statues open some doors and shut others. On the third floor one of them opens the way to a hole: down there, "
            "in the part of the first floor that has no other door, are the stairs to the basement with two more switches and the key of the gym."
        )
        .add(heal())
        .add(buy("CINNABAR_MART", "CINNABARMART_CLERK", "HYPER_POTION", 6, 30))
        .add(talk_at("POKEMON_MANSION_3F", 10, 5).answers("YES").label("The switch on the third floor").done(event("EVENT_MANSION_SWITCH_ON")))
        .add(walk("POKEMON_MANSION_3F", 16, 14).no_center().label("Through the hole to the first floor").done(on_map("POKEMON_MANSION_1F")))
        .add(talk_at("POKEMON_MANSION_B1F", 18, 25).answers("YES").no_center().label("The first switch in the basement").done(!event("EVENT_MANSION_SWITCH_ON")))
        .add(talk_at("POKEMON_MANSION_B1F", 20, 3).answers("YES").no_center().label("The second switch in the basement").done(event("EVENT_MANSION_SWITCH_ON")))
        .add(talk("POKEMON_MANSION_B1F", "POKEMONMANSIONB1F_SECRET_KEY").no_center().label("The Secret Key").done(item("SECRET_KEY")))
    ;
}
Segment blaine(const Steps& prepare){
    const auto quiz = [](int x, int y, int yes, int gate){
        return puzzle(Puzzle::CINNABAR_QUIZ, "CINNABAR_GYM", x, y, yes)
            .label("Quiz machine " + std::to_string(gate) + ": " + (yes != 0 ? "yes" : "no"))
            .done(event("EVENT_CINNABAR_GYM_GATE" + std::to_string(gate) + "_UNLOCKED"));
    };
    return segment("C10_03_BLAINE", "Defeat Blaine (Volcano Badge)")
        .done({badge("VOLCANO"), event("EVENT_GOT_TM38")})
        .train("POKEMON_MANSION_1F", 5, 25)
        .tell(
            "The two switches in the basement once more, and the back door of the mansion is open. The Secret Key opens the gym. "
            "A quiz machine stands at each of its six doors; with the right answers nobody has to be fought."
        )
        .add(talk_at("POKEMON_MANSION_B1F", 20, 3).answers("YES").no_center().label("The second switch again")
            .done(either(!on_map("POKEMON_MANSION_B1F"), !event("EVENT_MANSION_SWITCH_ON"))))
        .add(talk_at("POKEMON_MANSION_B1F", 18, 25).answers("YES").no_center().label("The first switch again: the way out is open")
            .done(either(!on_map("POKEMON_MANSION_B1F"), event("EVENT_MANSION_SWITCH_ON"))))
        .add(heal())
        .add(sell("CINNABAR_MART", "CINNABARMART_CLERK", "TM_TOXIC"))
        .add(prepare)
        .add(heal())
        .add(quiz(15, 7, 1, 1))
        .add(quiz(10, 1, 0, 2))
        .add(quiz(9, 7, 0, 3))
        .add(quiz(9, 13, 0, 4))
        .add(quiz(1, 13, 1, 5))
        .add(quiz(1, 7, 0, 6))
        .add(talk("CINNABAR_GYM", "CINNABARGYM_BLAINE").label("Blaine").done({badge("VOLCANO"), event("EVENT_GOT_TM38")}))
    ;
}


//
//  The last two badges
//

Segment sabrina(const Steps& prepare){
    return segment("C11_01_SABRINA", "Defeat Sabrina (Marsh Badge)")
        .done({badge("MARSH"), event("EVENT_GOT_TM46")})
        .train("POKEMON_MANSION_1F", 5, 25)
        .tell("Teleporters lead from room to room of her gym. Alakazam is fast and frail: it is beaten in one or two hits, or it wins.")
        .add(prepare)
        .add(fly("SAFFRON_CITY").label("FLY to Saffron City"))
        .add(heal())
        .add(buy("SAFFRON_MART", "SAFFRONMART_CLERK", "HYPER_POTION", 6, 30))
        .add(also_fight("SAFFRON_GYM", "SAFFRONGYM_YOUNGSTER1", "EVENT_BEAT_SAFFRON_GYM_TRAINER_1", "A Psychic in the gym"))
        .add(also_fight("SAFFRON_GYM", "SAFFRONGYM_YOUNGSTER3", "EVENT_BEAT_SAFFRON_GYM_TRAINER_5", "A Psychic in the gym"))
        .add(also_fight("SAFFRON_GYM", "SAFFRONGYM_CHANNELER3", "EVENT_BEAT_SAFFRON_GYM_TRAINER_4", "A Channeler in the gym"))
        .add(also_fight("SAFFRON_GYM", "SAFFRONGYM_YOUNGSTER2", "EVENT_BEAT_SAFFRON_GYM_TRAINER_3", "A Psychic in the gym"))
        .add(heal())
        .add(talk("SAFFRON_GYM", "SAFFRONGYM_SABRINA").label("Sabrina").done({badge("MARSH"), event("EVENT_GOT_TM46")}))
    ;
}
Segment viridian_giovanni(const Steps& prepare){
    return segment("C11_02_GIOVANNI", "Defeat Giovanni (Earth Badge)")
        .done({badge("EARTH"), event("EVENT_GOT_TM27")})
        .train("POKEMON_MANSION_1F", 5, 25)
        .tell("With seven badges the gym of Viridian City is open. Arrow tiles carry the player through it to the leader nobody expected.")
        .add(prepare)
        .add(fly("VIRIDIAN_CITY").label("FLY to Viridian City"))
        .add(heal())
        .add(sell("VIRIDIAN_MART", "VIRIDIANMART_CLERK", "TM_TOXIC"))
        .add(sell("VIRIDIAN_MART", "VIRIDIANMART_CLERK", "TM_BIDE"))
        .add(sell("VIRIDIAN_MART", "VIRIDIANMART_CLERK", "TM_FIRE_BLAST"))
        .add(sell("VIRIDIAN_MART", "VIRIDIANMART_CLERK", "TM_PSYWAVE"))
        .add(also_fight("VIRIDIAN_GYM", "VIRIDIANGYM_ROCKER2", "EVENT_BEAT_VIRIDIAN_GYM_TRAINER_6", "A Tamer in the gym"))
        .add(also_fight("VIRIDIAN_GYM", "VIRIDIANGYM_COOLTRAINER_M1", "EVENT_BEAT_VIRIDIAN_GYM_TRAINER_0", "A Cooltrainer in the gym"))
        .add(also_fight("VIRIDIAN_GYM", "VIRIDIANGYM_HIKER3", "EVENT_BEAT_VIRIDIAN_GYM_TRAINER_5", "A Black Belt in the gym"))
        .add(also_fight("VIRIDIAN_GYM", "VIRIDIANGYM_COOLTRAINER_M3", "EVENT_BEAT_VIRIDIAN_GYM_TRAINER_7", "A Cooltrainer in the gym"))
        .add(heal())
        .add(talk("VIRIDIAN_GYM", "VIRIDIANGYM_GIOVANNI").label("Giovanni, for the last time").done({badge("EARTH"), event("EVENT_GOT_TM27")}))
    ;
}


//
//  The League
//

Segment last_rival(const Steps& prepare){
    return segment("C12_01_RIVAL", "The rival on Route 22")
        .done(event("EVENT_BEAT_ROUTE22_RIVAL_2ND_BATTLE"))
        .train("POKEMON_MANSION_1F", 5, 25)
        .tell("The Pokemon Mansion has the best wild Pokemon to train with, and a Pokemon Center near its door. The rival waits where he was at the beginning of the journey.")
        .add(prepare)
        .add(fly("VIRIDIAN_CITY").label("FLY to Viridian City"))
        .add(heal())
        .add(walk("ROUTE_22", 29, 5).label("The rival in front of the League's gate").done(event("EVENT_BEAT_ROUTE22_RIVAL_2ND_BATTLE")))
    ;
}
Segment route_23(const Steps& prepare){
    return segment("C12_02_ROUTE_23", "The guards of Route 23")
        .done(event("EVENT_PASSED_EARTHBADGE_CHECK"))
        .train("POKEMON_MANSION_1F", 5, 25)
        .tell("Seven guards look at the badges, one after the other, and a part of the road is water.")
        .add(prepare)
        .add(buy("CINNABAR_MART", "CINNABARMART_CLERK", "HYPER_POTION", 12, 150))
        .add(fly("VIRIDIAN_CITY").label("FLY to Viridian City"))
        .add(heal())
        .add(walk("ROUTE_23", 4, 33).label("Over Route 23 to the door of Victory Road").done(event("EVENT_PASSED_EARTHBADGE_CHECK")))
    ;
}
Segment victory_road(){
    //  Its switches go back when the player leaves it: all in one go.
    const std::string first = "VICTORY_ROAD_1F";
    const std::string second = "VICTORY_ROAD_2F";
    const std::string third = "VICTORY_ROAD_3F";
    return segment("C12_03_VICTORY_ROAD", "Victory Road")
        .done(town("INDIGO_PLATEAU"))
        .train("POKEMON_MANSION_1F", 5, 25)
        .tell(
            "Boulders have to be pushed on four switches; one of them falls through a hole of the third floor to where it is needed. "
            "The switches go back when the player leaves the cave."
        )
        .add(push(first, "VICTORYROAD1F_BOULDER1", 17, 13).no_center().label("First floor: a boulder on the switch")
            .done(event("EVENT_VICTORY_ROAD_1_BOULDER_ON_SWITCH")))
        .add(also_fight("VICTORY_ROAD_1F", "VICTORYROAD1F_COOLTRAINER_M", "EVENT_BEAT_VICTORY_ROAD_1_TRAINER_1", "A Cooltrainer on the first floor").no_center())
        .add(push(second, "VICTORYROAD2F_BOULDER1", 1, 16).no_center().label("Second floor: a boulder on the first switch")
            .done(event("EVENT_VICTORY_ROAD_2_BOULDER_ON_SWITCH1")))
        .add(also_fight("VICTORY_ROAD_2F", "VICTORYROAD2F_SUPER_NERD2", "EVENT_BEAT_VICTORY_ROAD_2_TRAINER_3", "A Pokemaniac on the second floor").no_center())
        .add(push(third, "VICTORYROAD3F_BOULDER1", 3, 5).no_center().label("Third floor: a boulder on the switch")
            .done(event("EVENT_VICTORY_ROAD_3_BOULDER_ON_SWITCH1")))
        .add(also_fight("VICTORY_ROAD_3F", "VICTORYROAD3F_COOLTRAINER_F2", "EVENT_BEAT_VICTORY_ROAD_3_TRAINER_3", "A Cooltrainer on the third floor").no_center())
        .add(also_fight("VICTORY_ROAD_3F", "VICTORYROAD3F_COOLTRAINER_M1", "EVENT_BEAT_VICTORY_ROAD_3_TRAINER_0", "A Cooltrainer on the third floor").no_center())
        .add(also_fight("VICTORY_ROAD_3F", "VICTORYROAD3F_COOLTRAINER_M2", "EVENT_BEAT_VICTORY_ROAD_3_TRAINER_2", "A Cooltrainer on the third floor").no_center())
        .add(push(third, "VICTORYROAD3F_BOULDER4", 23, 15).no_center().label("Third floor: a boulder through the hole")
            .done(event("EVENT_VICTORY_ROAD_3_BOULDER_ON_SWITCH2")))
        .add(walk(third, 23, 15).no_center().label("Jump after it").done(on_map(second)))
        .add(push(second, "VICTORYROAD2F_BOULDER3", 9, 16).no_center().label("Second floor: the same boulder on the second switch")
            .done(event("EVENT_VICTORY_ROAD_2_BOULDER_ON_SWITCH2")))
        .add(walk_to_map("INDIGO_PLATEAU").no_center().label("Out of Victory Road to the Indigo Plateau").done(town("INDIGO_PLATEAU")))
    ;
}
Segment elite_four(const Steps& prepare){
    return segment("C12_04_ELITE_FOUR", "The Elite Four and the Champion")
        .done(hall())
        .train("VICTORY_ROAD_3F", 27, 10)
        .tell(
            "Five battles without a Pokemon Center in between; the program heals with items. Who loses one of them begins with Lorelei again, after some more training "
            "at the end of Victory Road."
        )
        //  First of all: who loses a battle wakes up here, and not in front of Victory Road.
        .add(heal())
        .add(prepare)
        .add(heal())
        .add(sell("INDIGO_PLATEAU_LOBBY", "INDIGOPLATEAULOBBY_CLERK", "TM_PSYWAVE"))
        .add(sell("INDIGO_PLATEAU_LOBBY", "INDIGOPLATEAULOBBY_CLERK", "TM_FISSURE"))
        .add(sell("INDIGO_PLATEAU_LOBBY", "INDIGOPLATEAULOBBY_CLERK", "TM_FIRE_BLAST"))
        .add(sell("INDIGO_PLATEAU_LOBBY", "INDIGOPLATEAULOBBY_CLERK", "NUGGET"))
        .add(buy("INDIGO_PLATEAU_LOBBY", "INDIGOPLATEAULOBBY_CLERK", "FULL_RESTORE", 15))
        .add(talk("LORELEIS_ROOM", "LORELEISROOM_LORELEI").no_center().still().label("Lorelei (Ice)").done(event("EVENT_BEAT_LORELEIS_ROOM_TRAINER_0")))
        .add(talk("BRUNOS_ROOM", "BRUNOSROOM_BRUNO").no_center().still().label("Bruno (Fighting)").done(event("EVENT_BEAT_BRUNOS_ROOM_TRAINER_0")))
        .add(talk("AGATHAS_ROOM", "AGATHASROOM_AGATHA").no_center().still().label("Agatha (Ghost)").done(event("EVENT_BEAT_AGATHAS_ROOM_TRAINER_0")))
        .add(talk("LANCES_ROOM", "LANCESROOM_LANCE").no_center().still().label("Lance (Dragon)").done(event("EVENT_BEAT_LANCE")))
        .add(walk_to_map("CHAMPIONS_ROOM").no_center().label("The rival is the Champion: beat him, and into the Hall of Fame").done(hall()))
    ;
}


}
}

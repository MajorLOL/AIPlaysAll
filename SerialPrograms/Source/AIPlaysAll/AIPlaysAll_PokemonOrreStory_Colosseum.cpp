/*  AIPlaysAll Pokemon Colosseum: the story, step by step
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  From "New Game" to the credits of Pokemon Colosseum (USA), in the form that
 *  AIPlaysAll_PokemonOrreStory.h describes. What each step rests on:
 *
 *    - Rooms, trainers, teams, levels, items and shops: the tables of the game
 *      itself, as the decompilation shows them (pkmn-colosseum and OrrePort,
 *      MIT) and as orre-engine-docs explains them (CC0).
 *    - The order of the story and the ways: the walkthroughs of Bulbapedia,
 *      Serebii and RankedBoost, compared with each other. Where they differ, or
 *      where only one of them says it, the step is "unsure".
 *
 *  The plan. ESPEON and UMBREON fight in front from the first battle to the
 *  last: in double battles they share all the experience, and a Shadow Pokemon
 *  gets none before it is purified. Counted with the game's own numbers, the
 *  battles that have to be won bring those two to level 33 for Miror B., 38 for
 *  Dakim, 39 for Venus, 45 for Ein and 53 for Evice, whose team is level 60.
 *  That is too little from Venus on, so the story climbs Mt. Battle three times
 *  (to level 42, 47 and 55): its trainers give experience, and it heals after
 *  each of them.
 *
 *  Snags ("snag") are only the ones that help on the way: MAKUHITA (any ball
 *  catches it), a starter of Johto, MISDREAVUS and the three beasts. None of
 *  them has to succeed: a Shadow Pokemon that got away comes back, the beasts and
 *  the starter in Realgam Tower, most others after the credits. The hints name the
 *  other ones on the way.
 *
 *  Saving works at a PC only. Losing a battle costs half of the money and leads
 *  back to the last save.
 *
 *  Experimental: not played through on a console yet.
 *
 */

#include <utility>
#include "AIPlaysAll_PokemonOrreStory.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace OrreStorySpec;


namespace{

//  ---------------------------------------------------------------- chapter 0
//  The player's money at the start is 10,000. No PC before Phenac City.
OrreStoryChapter chapter_0(){
    return {0, "Outskirt Stand to Phenac City", {
        {"C0_01_RUI", "New game, Willie, and the girl in the sack", {
            new_game("New game",
                "Press START at the title, let the game make its save file and choose New Game in the Story Mode part. "
                "Answer YES to the question if a new story may begin: the hand starts on NO. Take one of the ready-made names.",
                {.answers = {{"story", "YES"}, {"CREATE", "YES"}}}
            ),
            step_on("S1_out", "Two men and a truck",
                "Walk up to the old train engine that is a diner. On the way two men with a big sack drive off by themselves."
            ),
            go("S1_out", "S1_shop_1F", "Go up the wooden ramp and through the door of the train engine."),
            watch("S1_shop_1F", "The news on TV", "The news on the television starts by itself. Read to the end."),
            go("S1_shop_1F", "S1_out", "Walk back out through the door you came in by."),
            //  Zigzagoon 24, Zigzagoon 24.
            battle("S1_out", "WILLIE", "Willie",
                "He runs up as you come down the ramp and wants to battle. UMBREON's BITE and ESPEON's CONFUSION are enough.",
                {.comes = true}
            ),
            travel("S1_out", "PHENAC CITY", "Walk to the edge of the area, towards the camera, and choose the city on the map."),
            //  Whismur 24, Whismur 25.
            battle("M1_out", "FOLLY", "Folly",
                "The two men with the sack are at the entrance of the city. One of them starts a battle by himself.",
                {.comes = true}
            ),
            use("M1_out", "", "The sack",
                "Walk to the big sack on the ground, press A and answer YES to untie it. A girl comes out.",
                {.words = {"RUI", "sack"}}
            ),
            watch("M1_out", "Rui joins you",
                "She tells her story and the game asks for her name: take the first name of the list. From now on she walks with you."
            ),
            go("M1_out", "M1_pc_1F", "Look for the building with the big Poké Ball sign and go in."),
            heal("M1_pc_1F", "The nurse is behind the counter, up and to the left of the door. She heals for free."),
            save("M1_pc_1F", "The red PC stands to the right of the nurse's counter."),
        }},
    }};
}


//  ---------------------------------------------------------------- chapter 1
//  The mayor, the stadium, Poke Balls and the first two Shadow Pokemon.
OrreStoryChapter chapter_1(){
    return {1, "Phenac City and the first Shadow Pokémon", {
        {"C1_01_MAYOR", "The mayor, the stadium and Team Snagem", {
            go("M1_pc_1F", "M1_out", "Leave through the door at the front."),
            step_on("M1_out", "The tall stranger",
                "Walk around the fountain, up the stairs, and turn left to the mayor's house. "
                "A tall man with long silver hair comes out of the door and leaves."
            ),
            go("M1_out", "M1_houseA_1F", "Go into the mayor's house, where the stranger came from."),
            talk("M1_houseA_1F", "ES CADE", "The mayor",
                "He stands in front of his desk, on the right of the room. Talk to him and read to the end."
            ),
            go("M1_houseA_1F", "M1_out", "Leave through the door at the front."),
            go("M1_out", "M1_stadium_1F", "Climb the broad stairs in the north of the city to the big dome with the water."),
            talk("M1_stadium_1F", "RECEPTIONIST", "The stadium is closed",
                "Follow the path around the water to the desk at the back. She says that you cannot take part now."
            ),
            go("M1_stadium_1F", "M1_out", "Walk back along the path to the entrance."),
            //  Corphish 25, Koffing 27.
            battle("M1_out", "WAKIN", "Wakin of Team Snagem",
                "Three members of Team Snagem wait outside the stadium. One of them starts a battle by himself.",
                {.comes = true}
            ),
            go("M1_out", "M1_pc_1F", "Go down to the building with the big Poké Ball sign."),
            heal("M1_pc_1F", "Talk to the nurse behind the counter."),
            save("M1_pc_1F", "Use the red PC to the right of the counter."),
        }},
        {"C1_02_POKE_BALLS", "Poké Balls from the Outskirt Stand", {
            go("M1_pc_1F", "M1_out", "Leave through the door at the front."),
            go("M1_out", "M1_shop_1F", "Go to the shop of the city, as Rui asks."),
            buy("M1_shop_1F", "CLERK", "Super Potions",
                "The counter is on the right. Buy Super Potions here; the shop has no Poké Balls.",
                {{"SUPER POTION", 3}}
            ),
            go("M1_shop_1F", "M1_shop_2F", "Take the stairs in the middle of the shop.", {.unsure = true}),
            //  Two guides send the player up here to hear it; none says that the
            //  Outskirt Stand gives nothing before.
            talk("M1_shop_2F", "WOMAN", "Nobody sells Poké Balls here",
                "Talk to the people on this floor. One of them says that the Outskirt Stand may have Poké Balls.",
                {.words = {"BALL", "STAND"}, .unsure = true}
            ),
            go("M1_shop_2F", "M1_shop_1F", "Go back down the stairs in the middle.", {.unsure = true}),
            go("M1_shop_1F", "M1_out", "Leave the shop through the door at the front."),
            travel("M1_out", "OUTSKIRT STAND", "Leave the city by the entrance you came in through and choose the stand on the map."),
            go("S1_out", "S1_shop_1F", "Go up the ramp into the train engine again."),
            watch("S1_shop_1F", "Five Poké Balls",
                "Rui asks for Poké Balls. The owner finds an old box and gives you five.",
                {.words = {"BALL"}}
            ),
            buy("S1_shop_1F", "CLERK", "Great Balls",
                "Talk to the owner behind the long counter. He sells Poké Balls and Great Balls from now on.",
                {{"GREAT BALL", 5}}
            ),
            go("S1_shop_1F", "S1_out", "Leave through the door you came in by."),
            travel("S1_out", "PHENAC CITY", "Leave the area and choose the city on the map."),
            go("M1_out", "M1_pc_1F", "Someone may tell you that something is wrong at the mayor's house. Go to the Pokémon Center first."),
            heal("M1_pc_1F", "Talk to the nurse behind the counter."),
            save("M1_pc_1F", "Use the red PC to the right of the counter."),
        }},
        {"C1_03_MAKUHITA", "Miror B.'s men at the mayor's house, and MAKUHITA", {
            go("M1_pc_1F", "M1_out", "Leave through the door at the front."),
            go("M1_out", "M1_houseA_1F", "Go around the fountain, up the stairs and left to the mayor's house."),
            watch("M1_houseA_1F", "Miror B. leaves",
                "A dancing man with a huge red and white afro is here. He walks out with three men and leaves two others behind."
            ),
            //  Whismur 26, Lotad 25.
            battle("M1_houseA_1F", "FOLLY", "Folly again", "He starts by himself.", {.comes = true}),
            //  Duskull 25, Spinarak 25, Shadow Makuhita 30. In this battle any ball
            //  catches at the first throw.
            battle("M1_houseA_1F", "TRUDLY", "Trudly and Shadow MAKUHITA",
                "He follows right after Folly, without time to heal. When Rui points at MAKUHITA, throw a Poké Ball at it: "
                "here every ball holds.",
                {.comes = true, .snag = {"MAKUHITA"}}
            ),
            go("M1_houseA_1F", "M1_out", "Leave through the door at the front."),
            go("M1_out", "M1_pc_1F", "Go back to the building with the big Poké Ball sign."),
            heal("M1_pc_1F", "Talk to the nurse behind the counter."),
            save("M1_pc_1F", "Use the red PC to the right of the counter."),
        }},
        {"C1_04_MYSTERY_TROOP", "The men at the gates, and a starter of Johto", {
            go("M1_pc_1F", "M1_out", "Leave through the door at the front."),
            use("M1_out", "item", "Three Super Potions",
                "The box stands on the high ledge in the west of the city, near the mayor's house and the west gate.",
                {.optional = true}
            ),
            //  Grimer 26, Spoink 24 and a Shadow Pokemon 30: BAYLEEF of VERDE,
            //  QUILAVA of ROSSO or CROCONAW of BLUNO. Only the first one met
            //  battles; the other two starters come back after the credits.
            battle("M1_out", "VERDE", "The man in green and Shadow BAYLEEF",
                "Three men block the three gates: green, red and blue. Go to the green one at the west gate, near the mayor's house. "
                "The other two run away afterwards, so this is the only starter you meet now.",
                {.snag = {"BAYLEEF"}}
            ),
            go("M1_out", "M1_pc_1F", "Go back to the building with the big Poké Ball sign."),
            heal("M1_pc_1F", "Talk to the nurse behind the counter."),
            save("M1_pc_1F", "Use the red PC to the right of the counter."),
        }},
        //  About 2,700 in prize money and one level.
        {"C1_05_PRE_GYM", "Practice battles and the Strategy Memo (can be left out)", {
            go("M1_pc_1F", "M1_out", "Leave through the door at the front.", {.optional = true}),
            go("M1_out", "M1_gym_1F", "Go up the stairs to the big building in the middle of the upper level.", {.optional = true}),
            talk("M1_gym_1F", "TEACHER", "The Strategy Memo",
                "Go down the few steps to the classroom with the blue carpet. The teacher at the whiteboard adds a list of Pokémon to your P*DA.",
                {.optional = true}
            ),
            battle("M1_gym_1F", "BOTAN", "Four pupils",
                "Stand at the left side of the stage in the middle of the hall to begin. Four pupils battle one after the other; this is the first.",
                {.optional = true, .unsure = true}
            ),
            battle("M1_gym_1F", "LIQUI", "The second pupil", "Go on in the same place.", {.optional = true, .unsure = true}),
            battle("M1_gym_1F", "DUGO", "The third pupil", "Go on in the same place.", {.optional = true, .unsure = true}),
            battle("M1_gym_1F", "GWIN", "The fourth pupil",
                "Go on in the same place. The leader JUSTY himself only battles someone with six Pokémon: leave him.",
                {.optional = true, .unsure = true}
            ),
            go("M1_gym_1F", "M1_out", "Leave through the door at the front.", {.optional = true}),
            go("M1_out", "M1_pc_1F", "Go back to the building with the big Poké Ball sign.", {.optional = true}),
            heal("M1_pc_1F", "Talk to the nurse behind the counter.", {.optional = true}),
            save("M1_pc_1F", "Use the red PC to the right of the counter.", {.optional = true}),
        }},
    }};
}


//  ---------------------------------------------------------------- chapter 2
//  The free healing machine and a PC are in the entrance hall of the colosseum,
//  in the north of the town. Six trainers in the town have a Shadow Pokemon 30.
OrreStoryChapter chapter_2(){
    return {2, "Pyrite Town and its colosseum", {
        {"C2_01_PYRITE_TOWN", "To Pyrite Town", {
            go("M1_pc_1F", "M1_out", "Leave through the door at the front."),
            travel("M1_out", "PYRITE TOWN", "Leave the city by a gate and choose the mining town on the map."),
            watch("M2_out", "The officer and the thug",
                "At the entrance a policeman lets a young man go, who laughs at him afterwards. Read to the end."
            ),
            go("M2_out", "M2_enter_1F", "Walk through the whole town to the big building in the north: the colosseum."),
            heal("M2_enter_1F", "The healing machine is on the left side of the hall. It is free, the hotel in the town is not."),
            save("M2_enter_1F", "The PC is on the left side too, next to the healing machine."),
        }},
        {"C2_02_DUEL_SQUARE", "Battles in the town: MISDREAVUS, and experience", {
            go("M2_enter_1F", "M2_out", "Leave through the doors at the front.", {.optional = true}),
            //  Shadow Misdreavus 30, Skitty 28, Zigzagoon 28.
            battle("M2_out", "VANT", "Rider Vant and Shadow MISDREAVUS",
                "On the square in the middle of the town. Snag MISDREAVUS with a Great Ball when its HP is low.",
                {.snag = {"MISDREAVUS"}, .optional = true}
            ),
            //  Shadow Slugma 30, Azurill 27, Igglybuff 28, Swablu 27.
            battle("M2_out", "LON", "Roller Boy Lon", "On the same square. Shadow SLUGMA can be snagged here too.", {.optional = true}),
            //  Shadow Skiploom 30, Oddish 26, Dustox 26.
            battle("M2_out", "LEBA", "Rider Leba", "On the same square. Shadow SKIPLOOM can be snagged here too.", {.optional = true}),
            go("M2_out", "M2_enter_1F", "Go north to the colosseum.", {.optional = true}),
            heal("M2_enter_1F", "Use the healing machine on the left.", {.optional = true}),
            save("M2_enter_1F", "Use the PC next to the healing machine.", {.optional = true}),
        }},
        {"C2_03_MORE_BATTLES", "Three more battles in the town, and potions", {
            go("M2_enter_1F", "M2_out", "Leave through the doors at the front."),
            //  Shadow Quagsire 30, Psyduck 29.
            battle("M2_out", "DIVEL", "Bandana Guy Divel",
                "On the square in the middle of the town. Shadow QUAGSIRE can be snagged here too.", {.optional = true}),
            //  Shadow Flaaffy 30, Shroomish 26.
            battle("M2_out", "DIOGO", "St. Performer Diogo", "On the same square. Shadow FLAAFFY can be snagged here too.", {.optional = true}),
            //  Shadow Noctowl 30, Ledyba 27, Wingull 27.
            battle("M2_out", "NOVER", "Rider Nover", "On the same square. Shadow NOCTOWL can be snagged here too.", {.optional = true}),
            go("M2_out", "M2_shop_1F", "Go into the shop of the town."),
            buy("M2_shop_1F", "CLERK", "Potions and Revives",
                "The counter is at the back on the right, behind the shelves.",
                {{"SUPER POTION", 5}, {"REVIVE", 1}}
            ),
            go("M2_shop_1F", "M2_out", "Leave through the door at the front."),
            go("M2_out", "M2_enter_1F", "Go north to the colosseum."),
            heal("M2_enter_1F", "Use the healing machine on the left."),
            save("M2_enter_1F", "Use the PC next to the healing machine."),
        }},
        {"C2_04_CAIL", "Duking, the secret room, and Cail at the entrance of the town", {
            go("M2_enter_1F", "M2_out", "Leave through the doors at the front."),
            go("M2_out", "M2_guild_1F_1", "Look for Duking's house near the square in the middle of the town and go in."),
            talk("M2_guild_1F_1", "DUKING", "Duking", "The big man at the desk on the right. He has no time for you now."),
            use("M2_guild_1F_1", "", "The button on the bookcase",
                "Go to the bookcase on the left, behind the small boy, and press A at its side. It slides away.",
                {.words = {"button", "book"}}
            ),
            go("M2_guild_1F_1", "M2_guild_1F_2", "Walk through the opening behind the bookcase."),
            talk("M2_guild_1F_2", "MARCIA", "The children in the secret room", "Talk to the girl among the children. She sends you away."),
            go("M2_guild_1F_2", "M2_guild_1F_1", "Go back through the opening."),
            watch("M2_guild_1F_1", "Silva and Duking quarrel", "A young man, Silva, shouts at Duking about Miror B. and walks out."),
            go("M2_guild_1F_1", "M2_out", "Leave through the door at the front."),
            go("M2_out", "M2_enter_1F", "Go north to the colosseum."),
            talk("M2_enter_1F", "RECEPTIONIST", "The colosseum is busy",
                "Talk to the woman behind the counter at the back. A challenge is going on, so you have to wait."
            ),
            talk("M2_enter_1F", "TRAINER", "Who won a Pokémon here?",
                "Talk to the trainer who hangs around in the hall. He says that the winners get a strong Pokémon, and names Cail.",
                {.words = {"CAIL"}}
            ),
            heal("M2_enter_1F", "Use the healing machine on the left."),
            go("M2_enter_1F", "M2_out", "Leave through the doors at the front."),
            //  Shadow Furret 33, Ralts 29, Seedot 29, Machop 29.
            battle("M2_out", "CAIL", "Cail",
                "He stands at the entrance of the town, by the wooden bridge in the south. Talk to him: now he wants to battle. "
                "Shadow FURRET can be snagged here too."
            ),
            watch("M2_out", "Miror B. reports", "You see Miror B. speak to a man on a screen. Read to the end."),
            //  No healing here: no battle follows before the power is back.
            go("M2_out", "M2_police_1F", "Look for the police station of the town and go in.", {.unsure = true}),
            save("M2_police_1F", "The red PC stands on the counter near the entrance."),
        }},
        //  While the town has no power the hall of the colosseum is another room
        //  of the game, M2_enter_1F_2: do not go there before the end.
        {"C2_05_GEAR", "The missing gear of the windmill", {
            go("M2_police_1F", "M2_out", "Leave through the door at the front."),
            step_on("M2_out", "The man in the lab coat",
                "Walk towards the windmill in the upper part of the town. A man in a lab coat falls down in front of its door and calls for help.",
                {.unsure = true}
            ),
            go("M2_out", "M2_windmill_1F", "Go into the building of the windmill."),
            talk("M2_windmill_1F", "", "The windmill stands still",
                "Talk to the old mechanic by the big gears. Silva took a gear, and the colosseum has no power.",
                {.words = {"GEAR", "SILVA"}}
            ),
            go("M2_windmill_1F", "M2_out", "Leave through the door at the front."),
            go("M2_out", "M2_guild_1F_1", "Go into Duking's house again."),
            go("M2_guild_1F_1", "M2_guild_1F_2", "Press the button at the side of the bookcase if it is closed, and go through the opening.", {.unsure = true}),
            talk("M2_guild_1F_2", "MARCIA", "Plusle is gone",
                "The children tell you that Duking's Plusle was stolen. That is why he does nothing.",
                {.words = {"PLUSLE"}, .unsure = true}
            ),
            go("M2_guild_1F_2", "M2_guild_1F_1", "Go back through the opening.", {.unsure = true}),
            go("M2_guild_1F_1", "M2_out", "Leave through the door at the front."),
            //  The name on the map as Bulbapedia writes it.
            travel("M2_out", "CONSTRUCTION LOT", "Leave the town over the wooden bridge in the south and choose the building site on the map.", {.unsure = true}),
            use("D4_out", "item", "The gear",
                "The gear lies on the far right side of the building site, near the back. Pick it up.",
                {.words = {"GEAR"}}
            ),
            travel("D4_out", "PYRITE TOWN", "Leave the building site and choose the mining town on the map."),
            go("M2_out", "M2_windmill_1F", "Go into the building of the windmill."),
            talk("M2_windmill_1F", "DUKING", "Duking at the windmill", "He is angry with Silva, but calms down when he sees the gear.", {.unsure = true}),
            use("M2_windmill_1F", "", "The empty place in the machine",
                "Walk to the big gears and press A at the empty place. The gear goes in and the power comes back.",
                {.words = {"GEAR"}}
            ),
            watch("M2_windmill_1F", "Duking asks for help", "He asks you to win the challenge of the colosseum."),
            go("M2_windmill_1F", "M2_out", "Leave through the door at the front."),
            go("M2_out", "M2_enter_1F", "Go north to the colosseum."),
            heal("M2_enter_1F", "Use the healing machine on the left."),
            save("M2_enter_1F", "Use the PC next to the healing machine."),
        }},
        //  The party is healed between the rounds. A loss ends the challenge.
        {"C2_06_COLOSSEUM", "Four battles in the Pyrite Colosseum", {
            talk("M2_enter_1F", "RECEPTIONIST", "Enter the challenge",
                "Talk to the woman behind the counter at the back and answer YES to every question.",
                {.answers = {{"challenge", "YES"}}}
            ),
            ends_in("M2_enter_1F", "M2_earth_colo", "Up to the arena", "You are taken to the arena by itself."),
            //  Barboach 30, Sandshrew 31.
            battle("M2_earth_colo", "HOKS", "Round 1: Hunter Hoks", "It starts by itself. Your team is healed after every round.", {.comes = true}),
            //  Natu 30, Meditite 30.
            battle("M2_earth_colo", "TISLER", "Round 2: Chaser Tisler", "It starts by itself.", {.comes = true}),
            //  Electrike 30, Cacnea 31, Vulpix 32.
            battle("M2_earth_colo", "VILCH", "Round 3: Bandana Guy Vilch", "It starts by itself.", {.comes = true}),
            //  Bagon 32, Goldeen 32, Magnemite 31, Delibird 34.
            battle("M2_earth_colo", "MIREZ", "Round 4: Bodybuilder Mirez", "It starts by itself. This is the last one.", {.comes = true}),
            ends_in("M2_earth_colo", "M2_enter_1F", "The prize", "You are back at the counter by itself and get the prize money and a TM.", {.words = {"TM"}}),
            heal("M2_enter_1F", "Use the healing machine on the left."),
            save("M2_enter_1F", "Use the PC next to the healing machine."),
        }},
    }};
}


//  ---------------------------------------------------------------- chapter 3
//  The building has four floors and is a one-way climb: the glass lift near the
//  top only goes down. Healing machine and PC on the ground floor.
OrreStoryChapter chapter_3(){
    return {3, "The Pyrite Building", {
        {"C3_01_NORE", "A present from Miror B., and Shadow YANMA", {
            go("M2_enter_1F", "M2_out", "Leave through the doors at the front."),
            step_on("M2_out", "The man on the bridge",
                "Walk over the hanging bridge outside the colosseum. A Cipher Peon waits there and tells you to follow him into the Pyrite Building."
            ),
            //  The guides do not agree if he takes you in or walks ahead.
            go("M2_out", "M2_building_1F", "Follow him through the door at the other end of the bridge.", {.unsure = true}),
            //  Shadow Yanma 33, Pineco 32, Nincada 31, Surskit 32.
            battle("M2_building_1F", "NORE", "Cipher Peon Nore",
                "Someone recognizes you, and the battle starts by itself. Shadow YANMA can be snagged here too.",
                {.comes = true}
            ),
            watch("M2_building_1F", "Duking's Plusle", "Duking comes in and asks you to find his Plusle. Read to the end."),
            //  Taillow 33, Hoothoot 34.
            battle("M2_building_1F", "PIKE", "Roller Boy Pike", "He skates near the healing machine.", {.optional = true}),
            heal("M2_building_1F", "The healing machine is on this floor, and free."),
            save("M2_building_1F", "The PC is next to the healing machine."),
        }},
        {"C3_02_SILVA", "Up through the building to Silva", {
            go("M2_building_1F", "M2_building_2F", "Take the stairs next to the round lift. The big lift with the cage is locked."),
            //  Barboach 32, Larvitar 31, Carvanha 32.
            battle("M2_building_2F", "GEATS", "Bandana Guy Geats", "He waits at the top of the stairs and does not let you pass.", {.comes = true}),
            //  Remoraid 33, Magnemite 32.
            battle("M2_building_2F", "GEARE", "Hunter Geare", "A few steps along the corridor."),
            //  Wingull 32, Wooper 33.
            battle("M2_building_2F", "LOBA", "Bandana Guy Loba and five Great Balls",
                "Go through the upper doors. After the battle open the box to his left.", {.optional = true}),
            use("M2_building_2F", "item", "Five Great Balls", "The box stands behind Loba, on the left.", {.optional = true}),
            //  Electrike 31, Voltorb 31.
            battle("M2_building_2F", "AKMEN", "Bodybuilder Akmen", "Follow the corridors on to the next stairs. He stands before them."),
            go("M2_building_2F", "M2_building_3F", "Take the stairs up."),
            //  Doduo 32, Ledyba 32, Swablu 31.
            battle("M2_building_3F", "RALEEN", "Rider Raleen", "On the way along the corridor; the red arrow on the wall points on."),
            //  Spheal 31, Snorunt 32.
            battle("M2_building_3F", "TURA", "Hunter Tura", "A little further along the corridor."),
            //  Horsea 31, Oddish 32, Sandshrew 32.
            battle("M2_building_3F", "TOTI", "Hunter Toti", "Go through the door further on. A REVIVE is in the room behind her."),
            //  Cacnea 32, Tentacool 33.
            battle("M2_building_3F", "ELIDI", "Bodybuilder Elidi", "Blocks the way to the roof."),
            go("M2_building_3F", "M2_out", "Go up the last stairs to the roof."),
            go("M2_out", "M2_building_4F", "Leave the trainer at the cave alone for now. Go left on the roof and in through the door there."),
            //  Shadow Remoraid 20, Spinarak 33, Luvdisc 32.
            battle("M2_building_4F", "REATH", "Peon Reath",
                "Two of Miror B.'s people hold Silva. The first battle starts by itself. Shadow REMORAID can be snagged here too.",
                {.comes = true}
            ),
            //  Shadow Mantine 33, Aipom 32, Furret 31, Yanma 33.
            battle("M2_building_4F", "FERMA", "Peon Ferma",
                "The second one follows at once, without time to heal. Shadow MANTINE can be snagged here too.",
                {.comes = true}
            ),
            talk("M2_building_4F", "SILVA", "Silva",
                "Talk to him and answer YES to his questions. Then Miror B. shows up on the big screen.",
                {.answers = {{"DUKING", "YES"}}}
            ),
            go("M2_building_4F", "M2_building_1F", "Go down the stairs and take the round glass lift. It goes straight down to the hall.", {.unsure = true}),
            heal("M2_building_1F", "Walk back to the healing machine of this floor."),
            save("M2_building_1F", "The PC is next to the healing machine."),
        }},
    }};
}


//  ---------------------------------------------------------------- chapter 4
//  The cave goes down from the roof: 3F, 2F, 1F (the waterway with the healing
//  machine), up again to the other half of 2F, and down to Miror B.
OrreStoryChapter chapter_4(){
    return {4, "Pyrite Cave and Miror B.", {
        {"C4_01_CAVE", "Into the cave, to its healing machine", {
            go("M2_building_1F", "M2_building_2F", "Take the stairs next to the round lift."),
            go("M2_building_2F", "M2_building_3F", "Follow the corridors to the next stairs. The trainers here are beaten."),
            go("M2_building_3F", "M2_out", "Go up the last stairs to the roof."),
            //  Shadow Qwilfish 33, Goldeen 33, Linoone 33.
            battle("M2_out", "DOKEN", "Hunter Doken at the cave",
                "He guards the entrance of the cave on the roof and now sees who you are. Shadow QWILFISH can be snagged here too.",
                {.comes = true}
            ),
            go("M2_out", "M2_cave_3F_1", "Walk into the cave behind him."),
            go("M2_cave_3F_1", "M2_cave_2F_1", "Take the stairs down in the railed pit. The trainer next to them can be passed."),
            //  Shadow Meditite 33, Bagon 33, Numel 32.
            battle("M2_cave_2F_1", "TWAN", "Rider Twan",
                "Go right to the big cavern, then up. This trainer blocks the passage. Shadow MEDITITE can be snagged here too."
            ),
            go("M2_cave_2F_1", "M2_cave_1F_1", "Behind him take the left branch and the stairs down to the water."),
            //  Shadow Dunsparce 33, Mareep 34, Cacnea 34.
            battle("M2_cave_1F_1", "SOSH", "Rider Sosh",
                "On the bridge over the water. Shadow DUNSPARCE can be snagged here too."
            ),
            heal("M2_cave_1F_1", "Go left behind the bridge. The healing machine is on the platform under the stairs."),
            save("M2_cave_1F_1", "The PC is next to the healing machine."),
        }},
        {"C4_02_ZALO", "Hunter Zalo at the last stairs", {
            go("M2_cave_1F_1", "M2_cave_2F_2", "Take the stairs up from the platform with the healing machine."),
            //  Shadow Swablu 33, Lotad 31, Beldum 32, Lombre 32.
            battle("M2_cave_2F_2", "ZALO", "Hunter Zalo",
                "Go up through the long tunnel; the first trainer can be passed. Zalo guards the stairs down. "
                "Shadow SWABLU can be snagged here too."
            ),
            go("M2_cave_2F_2", "M2_cave_1F_1", "Walk back through the tunnel and down the stairs to the water."),
            heal("M2_cave_1F_1", "Use the healing machine on the platform under the stairs."),
            save("M2_cave_1F_1", "The PC is next to the healing machine."),
        }},
        {"C4_03_MIROR_B", "Miror B. and Plusle", {
            go("M2_cave_1F_1", "M2_cave_2F_2", "Take the stairs up from the platform."),
            go("M2_cave_2F_2", "M2_cave_1F_2", "Go up through the long tunnel, past Zalo, and down the stairs he guarded."),
            //  Shadow Sudowoodo 35, Ludicolo 28, 29, 30 and 31. Level 32 is
            //  comfortable: they hit softly.
            battle("M2_cave_1F_2", "MIROR B.", "Miror B.",
                "Follow the passage up to the dance floor and walk to him; he stops the music and starts. "
                "Knock out the four LUDICOLO first, then throw Great Balls at SUDOWOODO.",
                {.comes = true, .snag = {"SUDOWOODO"}}
            ),
            use("M2_cave_1F_2", "item", "TM49 in the box", "A box stands on the dance floor after the battle.", {.optional = true}),
            talk("M2_cave_1F_2", "", "Plusle",
                "Go through the door behind the dance floor into the dark back room and talk to the small Pokémon there.",
                {.words = {"PLUSLE"}}
            ),
            ends_in("M2_cave_1F_2", "M2_guild_1F_1", "Duking gives you Plusle",
                "Everyone is back at Duking's house by itself. He gives you PLUSLE and asks for the number of your P*DA: answer YES.",
                {.words = {"PLUSLE"}}
            ),
            go("M2_guild_1F_1", "M2_out", "Leave through the door at the front."),
            go("M2_out", "M2_enter_1F", "Go north to the colosseum."),
            heal("M2_enter_1F", "Use the healing machine on the left."),
            save("M2_enter_1F", "Use the PC next to the healing machine."),
        }},
    }};
}


//  ---------------------------------------------------------------- chapter 5
OrreStoryChapter chapter_5(){
    return {5, "Agate Village", {
        {"C5_01_TO_AGATE", "Fateen's hint, and to Agate Village", {
            go("M2_enter_1F", "M2_out", "Leave through the doors at the front."),
            step_on("M2_out", "Fateen, the fortune teller",
                "Walk to the bridge in the south to leave the town. An old woman stops you and speaks of a place in the north."
            ),
            travel("M2_out", "AGATE VILLAGE", "Leave the town and choose the village on the map."),
            go("M3_out", "M3_pc_1F", "Go into the house with the big Poké Ball sign over its door."),
            heal("M3_pc_1F", "The nurse stands behind the counter at the back."),
            save("M3_pc_1F", "The PC is to the right of the counter."),
        }},
        {"C5_02_RELIC_FOREST", "Rui's grandparents and the Relic Forest", {
            go("M3_pc_1F", "M3_out", "Leave through the round doorway at the front."),
            go("M3_out", "M3_houseC_1F", "Climb the terraces to the third level. The house of Rui's grandparents is under the huge tree at the top."),
            talk("M3_houseC_1F", "EAGUN", "Rui's grandparents",
                "They sit at the round table. While you talk a man runs in: strangers went into the cave. The old man runs after them."
            ),
            go("M3_houseC_1F", "M3_out", "Leave through the door at the front."),
            use("M3_out", "item", "EXP. SHARE", "Walk around the back of the house and down the slope to a box.", {.optional = true}),
            go("M3_out", "M3_cave_1F_1", "From the Pokémon Center go left, up, and down over the bridge to the cave. The man at its entrance is gone."),
            //  Spheal 33, Carvanha 34.
            battle("M3_cave_1F_1", "DOVEN", "Cipher Peon Doven", "At the green pool. The battle starts as soon as you are seen.", {.comes = true}),
            //  Shroomish 34, Cacnea 34.
            battle("M3_cave_1F_1", "SILTON", "Cipher Peon Silton", "Further along the path."),
            //  Baltoy 35, Ralts 35, Kirlia 35.
            battle("M3_cave_1F_1", "KASS", "Cipher Peon Kass", "Drops down in front of the bright way out and starts the battle.", {.comes = true}),
            go("M3_cave_1F_1", "M3_shrine_1F", "Walk out of the cave where the light comes in."),
            step_on("M3_shrine_1F", "Pikachu loses", "Follow the stone path up. The old man battles a Cipher Peon and loses."),
            //  Shadow Hitmontop 38, Clamperl 36, Geodude 36, Wynaut 37.
            battle("M3_shrine_1F", "SKRUB", "Cipher Peon Skrub",
                "He turns to you by himself. Shadow HITMONTOP can be snagged here too.",
                {.comes = true}
            ),
            ends_in("M3_shrine_1F", "M3_houseC_1F", "Back at the house", "You are back in the house by itself. The old man sends you to his friend Senilor."),
            go("M3_houseC_1F", "M3_out", "Leave through the door at the front."),
            go("M3_out", "M3_pc_1F", "Go down to the house with the big Poké Ball sign."),
            heal("M3_pc_1F", "Talk to the nurse behind the counter."),
            save("M3_pc_1F", "Use the PC to the right of the counter."),
        }},
        {"C5_03_SMALL_TABLET", "Senilor, the Small Tablet and an e-mail", {
            go("M3_pc_1F", "M3_out", "Leave through the round doorway at the front."),
            //  Which of the houses A, B and D is his no source says; in B an old
            //  man sits in front of the TV, as in the scene with him.
            go("M3_out", "M3_houseB_1F", "Senilor lives in the small house just south of the shop of the village.", {.unsure = true}),
            talk("M3_houseB_1F", "SENILOR", "Senilor",
                "The old man on the sofa in front of the television. He tells of the power of the stone in the forest.",
                {.unsure = true}
            ),
            go("M3_houseB_1F", "M3_out", "Leave through the door at the front.", {.unsure = true}),
            go("M3_out", "M3_houseC_1F", "Climb back to the house under the huge tree."),
            talk("M3_houseC_1F", "BELUH", "The Small Tablet",
                "Talk to Rui's grandmother. She found the SMALL TABLET and gives it to you.",
                {.words = {"TABLET"}}
            ),
            go("M3_houseC_1F", "M3_out", "Leave through the door at the front."),
            watch("M3_out", "An e-mail from Duking", "Your P*DA rings: Mt. Battle is under attack. Read the mail.", {.words = {"BATTLE", "mail"}}),
            go("M3_out", "M3_shop_1F", "Go into the shop of the village."),
            buy("M3_shop_1F", "CLERK", "Hyper Potions and Revives", "Talk to the clerk behind the counter.", {{"HYPER POTION", 5}, {"REVIVE", 2}}),
            go("M3_shop_1F", "M3_out", "Leave through the door at the front."),
            go("M3_out", "M3_pc_1F", "Go to the house with the big Poké Ball sign."),
            heal("M3_pc_1F", "Talk to the nurse behind the counter."),
            save("M3_pc_1F", "Use the PC to the right of the counter."),
        }},
    }};
}


//  ---------------------------------------------------------------- chapter 6
//  The valley is a row of ten platforms in one room. A trainer who is beaten
//  stays beaten, so it is safe to walk back, heal and save half-way.
OrreStoryChapter chapter_6(){
    return {6, "Mt. Battle and Dakim", {
        {"C6_01_FIRST_FIVE", "Mt. Battle, the first five platforms", {
            go("M3_pc_1F", "M3_out", "Leave through the round doorway at the front."),
            travel("M3_out", "MT. BATTLE", "Leave the village and choose the mountain on the map."),
            watch("D2_out", "The man with the headband", "A trainer runs up and tells you that the way up is taken over."),
            go("D2_out", "D2_pc_1F", "Walk up the steps into the big grey building."),
            heal("D2_pc_1F", "The nurse stands behind the counter at the back."),
            save("D2_pc_1F", "The PC is next to the nurse."),
            talk("D2_pc_1F", "RECEPTIONIST", "The way into the valley", "Talk to the woman at the gate in the middle of the back wall. She lets you through."),
            go("D2_pc_1F", "D2_valley_1", "Walk through the gate in the middle of the back wall."),
            //  Trapinch 35, Numel 34, Sandshrew 35.
            battle("D2_valley_1", "TURO", "Platform 1: Turo", "Follow the walkway to the first round platform and talk to the trainer."),
            //  Swinub 35, Baltoy 36, Larvitar 37.
            battle("D2_valley_1", "DROVIC", "Platform 2: Drovic", "Go on to the next platform."),
            //  Three Pokemon of level 36 and 37.
            battle("D2_valley_1", "KIMIT", "Platform 3: Kimit", "Go on to the next platform."),
            //  Pineco 35, Baltoy 35, Houndour 37, Graveler 37.
            battle("D2_valley_1", "RIDEN", "Platform 4: Riden", "Go on to the next platform."),
            //  Trapinch 38, Trapinch 38, Barboach 36, Lileep 36.
            battle("D2_valley_1", "TELIA", "Platform 5: Telia", "Go on to the next platform."),
            go("D2_valley_1", "D2_pc_1F", "Walk all the way back to the gate. The beaten trainers do not battle again."),
            heal("D2_pc_1F", "Talk to the nurse behind the counter."),
            save("D2_pc_1F", "Use the PC next to the nurse."),
        }},
        {"C6_02_NEXT_FOUR", "Platforms 6 to 9", {
            go("D2_pc_1F", "D2_valley_1", "Walk through the gate in the middle of the back wall."),
            //  Cacnea 37, Spinda 37, Kadabra 37.
            battle("D2_valley_1", "NORTZ", "Platform 6: Nortz", "Walk past the five beaten trainers to the platform with the 6."),
            //  Three Pokemon of level 36 and 37.
            battle("D2_valley_1", "WEEG", "Platform 7: Weeg", "Go on to the next platform."),
            //  Houndour 37, Kirlia 36, Koffing 37, Duskull 36.
            battle("D2_valley_1", "KISON", "Platform 8: Kison", "Go on to the next platform."),
            //  Geodude 36, Geodude 36, Sandslash 38.
            battle("D2_valley_1", "BERIN", "Platform 9: Berin", "Go on to the next platform."),
            go("D2_valley_1", "D2_pc_1F", "Walk all the way back to the gate."),
            heal("D2_pc_1F", "Talk to the nurse behind the counter."),
            save("D2_pc_1F", "Use the PC next to the nurse."),
        }},
        {"C6_03_DAKIM", "Dakim, and the Time Flute", {
            go("D2_pc_1F", "D2_valley_1", "Walk through the gate in the middle of the back wall."),
            //  Shadow Entei 40, Metang 37, Marshtomp 36, Golem 38, Camerupt 38. His
            //  team uses EARTHQUAKE, which hits everyone. Level 38 is comfortable.
            battle("D2_valley_1", "DAKIM", "Platform 10: Dakim",
                "Walk past all nine platforms to the last one; he starts when you come near. Knock out the others first, "
                "then throw your Great Balls at ENTEI. If it gets away he has it again in Realgam Tower.",
                {.comes = true, .snag = {"ENTEI"}}
            ),
            use("D2_valley_1", "item", "The F-DISK",
                "He leaves something on the floor of the last platform. Pick it up: a machine in The Under needs it.",
                {.words = {"DISK"}}
            ),
            go("D2_valley_1", "D2_pc_1F", "Walk all the way back to the gate."),
            //  The game's own item list has him give it in this room; the guides
            //  only say "after the battle".
            talk("D2_pc_1F", "VANDER", "The Time Flute",
                "Talk to Vander, who is in this hall now. He gives you a TIME FLUTE.",
                {.words = {"FLUTE"}, .unsure = true}
            ),
            heal("D2_pc_1F", "Talk to the nurse behind the counter."),
            save("D2_pc_1F", "Use the PC next to the nurse."),
        }},
        //  Without this Entei stays a Shadow Pokemon, which gets no experience.
        {"C6_04_PURIFY_ENTEI", "The Time Flute on ENTEI (can be left out)", {
            go("D2_pc_1F", "D2_out", "Leave through the door at the front.", {.optional = true}),
            travel("D2_out", "AGATE VILLAGE", "Only with ENTEI in your team. Choose the village on the map.", {.optional = true}),
            go("M3_out", "M3_houseC_1F", "Climb to the house under the huge tree.", {.optional = true}),
            talk("M3_houseC_1F", "EAGUN", "Rui's grandfather", "Talk to him. He asks for the number of your P*DA: answer YES.", {.optional = true}),
            go("M3_houseC_1F", "M3_out", "Leave through the door at the front.", {.optional = true}),
            go("M3_out", "M3_cave_1F_1", "Go left from the Pokémon Center, up, and down over the bridge to the cave.", {.optional = true}),
            go("M3_cave_1F_1", "M3_shrine_1F", "Follow the path to the bright way out at the other end.", {.optional = true}),
            by_hand("M3_shrine_1F", "The Time Flute at the stone",
                "Walk up to the old stone, press A, choose the TIME FLUTE and then ENTEI. That opens its heart at once.",
                {.optional = true, .unsure = true}
            ),
            go("M3_shrine_1F", "M3_cave_1F_1", "Walk back down to the cave.", {.optional = true}),
            go("M3_cave_1F_1", "M3_out", "Follow the path back to the village.", {.optional = true}),
            travel("M3_out", "MT. BATTLE", "Leave the village and choose the mountain on the map.", {.optional = true}),
            go("D2_out", "D2_pc_1F", "Walk up the steps into the big grey building.", {.optional = true}),
            heal("D2_pc_1F", "Talk to the nurse behind the counter.", {.optional = true}),
            save("D2_pc_1F", "Use the PC next to the nurse.", {.optional = true}),
        }},
        //  Now the climb of 100 trainers is open: ten areas of ten, level 15 to 60.
        {"C6_05_TRAIN_42", "Training on Mt. Battle to level 42", {
            train("D2_pc_1F", 42,
                "Talk to the woman at the gate and take the challenge of 100 trainers. Your team is healed after every battle; "
                "you can stop in the room between two areas."
            ),
            heal("D2_pc_1F", "Talk to the nurse behind the counter."),
            save("D2_pc_1F", "Use the PC next to the nurse."),
        }},
    }};
}


//  ---------------------------------------------------------------- chapter 7
//  The Under has no healing machine that can be reached before the F-DISK is
//  used: heal in the Pyrite Building.
OrreStoryChapter chapter_7(){
    return {7, "The Under", {
        {"C7_01_ELEVATOR_KEY", "A locked gate, the jail and the Elevator Key", {
            go("D2_pc_1F", "D2_out", "Leave through the door at the front."),
            //  Its name on the map before the visit; one source.
            travel("D2_out", "MYSTERY LAB", "Choose the new place on the map, a laboratory in the desert.", {.unsure = true}),
            step_on("D1_out", "The locked gate",
                "Walk up to the main gate. It is locked. Your P*DA rings: Duking wants to see you.",
                {.words = {"DUKING", "mail"}}
            ),
            travel("D1_out", "PYRITE TOWN", "Leave the area and choose the mining town on the map."),
            go("M2_out", "M2_guild_1F_1", "Go into Duking's house again."),
            talk("M2_guild_1F_1", "DUKING", "Duking", "He says that Silva is looking for a way into The Under, and that a prisoner may know more."),
            go("M2_guild_1F_1", "M2_out", "Leave through the door at the front."),
            go("M2_out", "M2_police_1F", "Look for the police station of the town and go in."),
            use("M2_police_1F", "item", "The JAIL KEY",
                "It lies on the small table in the corridor between the cells. If it is not there, look on the chief's desk.",
                {.words = {"JAIL", "KEY"}}
            ),
            use("M2_police_1F", "", "The door of the cell", "Go to the cell at the bottom right and press A at its door to open it.", {.words = {"KEY"}}),
            talk("M2_police_1F", "REATH", "The sleeping prisoner",
                "Talk to the man who sleeps in this cell: Reath from the Pyrite Building. You get the ELEVATOR KEY from him.",
                {.words = {"ELEVATOR", "KEY"}}
            ),
            save("M2_police_1F", "The red PC stands on the counter near the entrance."),
        }},
        {"C7_02_KAI", "Kai and the big lift", {
            go("M2_police_1F", "M2_out", "Leave through the door at the front."),
            go("M2_out", "M2_building_1F", "Walk north, over the hanging bridge outside the colosseum, into the Pyrite Building."),
            heal("M2_building_1F", "Use the healing machine of this floor."),
            save("M2_building_1F", "Use the PC next to the healing machine."),
            //  Phanpy 38, Vibrava 38.
            battle("M2_building_1F", "KAI", "Chaser Kai", "He stands in front of the big lift with the cage. Talk to him."),
            heal("M2_building_1F", "Go back to the healing machine once more: there is none for a while."),
            use("M2_building_1F", "", "The lift with the cage",
                "Press A at the lift. The ELEVATOR KEY opens it and it takes you down.",
                {.words = {"KEY"}}
            ),
            go("M2_building_1F", "M4_out", "Step into the lift if you do not stand in it yet."),
            watch("M4_out", "Venus on every screen", "A woman with a veil speaks on the television screens. Read to the end."),
            go("M4_out", "M4_hotel_1F", "The hotel is on the ledge to the left. Go in through its door."),
            save("M4_hotel_1F", "The PC with the blue screen stands next to the stairs."),
        }},
        {"C7_03_SILVA", "Perr, Nett, and Silva in the cage", {
            go("M4_hotel_1F", "M4_out", "Leave through the door at the front."),
            go("M4_out", "M4_junk_1F", "Cross the bridge from the hotel to the shop under the big glowing glass dome."),
            go("M4_junk_1F", "M4_junk_B1", "Take the stairs down in the shop."),
            talk("M4_junk_B1", "PERR", "The POWERUP PART",
                "Talk to the boy in the basement. He gives you a machine part for his friend Nett.",
                {.words = {"PART"}}
            ),
            go("M4_junk_B1", "M4_junk_1F", "Take the stairs up."),
            go("M4_junk_1F", "M4_out", "Leave through the round doorway at the front."),
            watch("M4_out", "Nascour, Venus and Ein", "The leaders of Cipher speak with each other. Read to the end."),
            go("M4_out", "M4_labo_1F", "Nett's lab is on the ledge at the far left, with the big turning antenna on its roof. Take the stairs on the left up to it."),
            go("M4_labo_1F", "M4_labo_B1", "Take the stairs down."),
            talk("M4_labo_B1", "NETT", "Give Nett the part",
                "Talk to the boy at the computers. His machine works again and shows a message for Ein.",
                {.words = {"PART"}}
            ),
            talk("M4_labo_B1", "MEGG", "Megg", "The child beside him asks for the number of your P*DA: answer YES.", {.unsure = true}),
            go("M4_labo_B1", "M4_labo_1F", "Take the stairs up."),
            go("M4_labo_1F", "M4_out", "Go through the narrow gap to the door at the front."),
            step_on("M4_out", "Silva is caught", "Walk back towards the shops. You see Silva being locked in a cage; the cage stands in the back street at the bottom right."),
            //  Shadow Ledian 40, Spinarak 39, Volbeat 38.
            battle("M4_out", "KLOAK", "Cipher Peon Kloak",
                "Go to the cage on the lower street. The two guards see you. Shadow LEDIAN can be snagged here too.",
                {.comes = true}
            ),
            //  Ariados 38, Gloom 39, Illumise 40.
            battle("M4_out", "DAGUR", "Cipher Peon Dagur", "The second guard follows right after the first.", {.comes = true}),
            talk("M4_out", "SILVA", "The R-DISK",
                "Stand at the left side of the cage, where the wall is low, and talk to Silva. He gives you the R-DISK.",
                {.words = {"DISK"}}
            ),
            use("M4_out", "", "The controls of the UFO",
                "The post with the hologram stands on the lower street, at the top left. Press A and choose the F-DISK. "
                "The round platform comes and carries you to the north.",
                {.answers = {{"DISK", "F-DISK"}}, .unsure = true}
            ),
            go("M4_out", "M4_enter_1F", "Walk on along the raised walkway to the building of the colosseum.", {.unsure = true}),
            heal("M4_enter_1F", "The healing machine is on the left side of the hall."),
            save("M4_enter_1F", "The PC is next to the healing machine."),
        }},
        //  This lift also puts The Under on the world map.
        {"C7_04_BALLS", "Better balls from the Outskirt Stand (can be left out)", {
            go("M4_enter_1F", "M4_out_2", "Take the lift at the left side of the building, up to the desert.", {.optional = true, .unsure = true}),
            travel("M4_out_2", "OUTSKIRT STAND", "Walk out of the lift and choose the stand on the map.", {.optional = true}),
            go("S1_out", "S1_shop_1F", "Go up the ramp into the train engine.", {.optional = true}),
            buy("S1_shop_1F", "CLERK", "Ultra Balls and Net Balls",
                "The owner sells more kinds of balls now. NET BALLS are the best ones for SUICUNE.",
                {{"NET BALL", 5}, {"ULTRA BALL", 5}},
                {.optional = true, .unsure = true}
            ),
            go("S1_shop_1F", "S1_out", "Leave through the door you came in by.", {.optional = true}),
            travel("S1_out", "THE UNDER", "Leave the area and choose The Under on the map.", {.optional = true}),
            go("M4_out_2", "M4_enter_1F", "Take the lift down.", {.optional = true, .unsure = true}),
            heal("M4_enter_1F", "Use the healing machine on the left.", {.optional = true}),
            save("M4_enter_1F", "Use the PC next to the healing machine.", {.optional = true}),
        }},
    }};
}


//  ---------------------------------------------------------------- chapter 8
OrreStoryChapter chapter_8(){
    return {8, "Venus and the subway", {
        {"C8_01_VENUS", "Venus in her TV studio", {
            go("M4_enter_1F", "M4_out", "Walk back along the raised walkway to the platform."),
            use("M4_out", "", "The UFO to the TV studio",
                "Ride back to the lower street with the F-DISK. Then press A at the controls again and choose the R-DISK: "
                "the platform carries you to the building on the right.",
                {.answers = {{"DISK", "R-DISK"}}, .unsure = true}
            ),
            go("M4_out", "M4_houseA_1F", "Walk from the platform through the door of the TV studio."),
            //  Shadow Suicune 40, Delcatty 45, Vileplume 44, Banette 45, Steelix 45.
            //  Level 42 or 43 is comfortable.
            battle("M4_houseA_1F", "VENUS", "Venus",
                "Walk through the narrow passage to the news desk and up to her. Her DELCATTY and others make your team fall in love "
                "or sleep. Knock out the others first, then throw balls at SUICUNE; if it gets away she has it again in Realgam Tower.",
                {.snag = {"SUICUNE"}, .ball = "NET BALL"}
            ),
            use("M4_houseA_1F", "item", "Three Rare Candies", "A box stands in the studio. Give the candies to ESPEON and UMBREON.", {.optional = true}),
            go("M4_houseA_1F", "M4_subway_B1", "Follow her through the door at the back and down the stairs."),
            watch("M4_subway_B1", "Venus takes the lift", "She goes down in the lift and locks it."),
            //  The gate between this hall and the one of the colosseum opens from
            //  this side; the guides only say that the way is open afterwards.
            go("M4_subway_B1", "M4_enter_1F",
                "Press A at the gate in this hall to unlock it and go up the stairs: they lead to the hall with the healing machine. "
                "If you cannot find it, go back through the studio and ride the platform.",
                {.unsure = true}
            ),
            heal("M4_enter_1F", "Use the healing machine on the left."),
            save("M4_enter_1F", "Use the PC next to the healing machine."),
        }},
        //  Every one of the four has a Shadow Pokemon of level 43.
        {"C8_02_STAIRWELL", "Four Cipher Peons in the stairwell", {
            go("M4_enter_1F", "M4_subway_B1", "Take the stairs down on the right side of the hall, through the gate.", {.unsure = true}),
            go("M4_subway_B1", "M4_subway_B2_1", "Go through the door on the right side of the station hall."),
            //  Shadow Gligar 43, Teddiursa 37, Jigglypuff 36, Shroomish 35.
            battle("M4_subway_B2_1", "FRENA", "Cipher Peon Frena", "Go down the steel stairs. This is the first of the four. Shadow GLIGAR can be snagged here too."),
            //  Shadow Stantler 43, Gloom 38, Kirlia 37, Roselia 38.
            battle("M4_subway_B2_1", "LIAKS", "Cipher Peon Liaks", "Further down. Shadow STANTLER can be snagged here too."),
            //  Shadow Piloswine 43, Dunsparce 39, Octillery 38, Masquerain 39.
            battle("M4_subway_B2_1", "LONIA", "Cipher Peon Lonia", "Further down. Shadow PILOSWINE can be snagged here too."),
            use("M4_subway_B2_1", "item", "Four Ultra Balls", "The box stands at the bottom of the stairs.", {.optional = true}),
            //  Shadow Sneasel 43, Seviper 40, Corsola 41, Loudred 41.
            battle("M4_subway_B2_1", "NELIS", "Cipher Peon Nelis", "The last one, before the door at the bottom. Shadow SNEASEL can be snagged here too."),
            go("M4_subway_B2_1", "M4_subway_B3", "Go through the door at the bottom."),
            watch("M4_subway_B3", "Venus runs away", "She runs back up the stairs and loses a key."),
            go("M4_subway_B3", "M4_subway_B2_1", "Go back through the door you came in by."),
            use("M4_subway_B2_1", "item", "The SUBWAY KEY", "Something sparkles on the floor right by the door. Pick it up.", {.words = {"SUBWAY", "KEY"}}),
            go("M4_subway_B2_1", "M4_subway_B1", "Climb the stairs to the top. The four trainers are beaten."),
            go("M4_subway_B1", "M4_enter_1F", "Go through the gate and up the stairs.", {.unsure = true}),
            heal("M4_enter_1F", "Use the healing machine on the left."),
            save("M4_enter_1F", "Use the PC next to the healing machine."),
        }},
        {"C8_03_MAINGATE_KEY", "The train and the Maingate Key", {
            go("M4_enter_1F", "M4_subway_B1", "Take the stairs down on the right side of the hall.", {.unsure = true}),
            go("M4_subway_B1", "M4_subway_B2_1", "Go through the door on the right side of the station hall."),
            go("M4_subway_B2_1", "M4_subway_B3", "Go down all the stairs and through the door."),
            go("M4_subway_B3", "M4_train_1F", "Walk along the platform and into the train."),
            use("M4_train_1F", "", "The controls of the train", "Press A at the driver's panel. The SUBWAY KEY starts the train.", {.words = {"KEY"}}),
            go("M4_train_1F", "D1_garage_B2_2", "The train has stopped at the other station. Leave it by its door."),
            watch("D1_garage_B2_2", "Two Cipher Peons flee", "Two men see you. They run away and blow up the way behind them."),
            use("D1_garage_B2_2", "item", "The U-DISK", "The box stands in the wide room behind the platform.", {.optional = true}),
            go("D1_garage_B2_2", "D1_garage_B2_1", "Go through the doorway they left by."),
            use("D1_garage_B2_1", "item", "The MAINGATE KEY",
                "It sparkles on the floor before the deep hole. You cannot cross the hole.",
                {.words = {"GATE", "KEY"}}
            ),
            go("D1_garage_B2_1", "D1_garage_B2_2", "Go back through the doorway to the station."),
            go("D1_garage_B2_2", "M4_train_1F", "Get into the train."),
            use("M4_train_1F", "", "The train back", "Press A at the driver's panel."),
            go("M4_train_1F", "M4_subway_B3", "Leave the train by its door."),
            go("M4_subway_B3", "M4_subway_B2_1", "Go through the door at the end of the platform."),
            go("M4_subway_B2_1", "M4_subway_B1", "Climb the stairs to the top."),
            go("M4_subway_B1", "M4_enter_1F", "Go through the gate and up the stairs.", {.unsure = true}),
            heal("M4_enter_1F", "Use the healing machine on the left."),
            save("M4_enter_1F", "Use the PC next to the healing machine."),
        }},
        {"C8_04_TRAIN_47", "Training on Mt. Battle to level 47", {
            go("M4_enter_1F", "M4_out_2", "Take the lift at the left side of the building, up to the desert.", {.unsure = true}),
            travel("M4_out_2", "MT. BATTLE", "Walk out of the lift and choose the mountain on the map."),
            go("D2_out", "D2_pc_1F", "Walk up the steps into the big grey building."),
            heal("D2_pc_1F", "Talk to the nurse behind the counter."),
            save("D2_pc_1F", "Use the PC next to the nurse."),
            train("D2_pc_1F", 47, "Talk to the woman at the gate and go on with the challenge of 100 trainers."),
            heal("D2_pc_1F", "Talk to the nurse behind the counter."),
            save("D2_pc_1F", "Use the PC next to the nurse."),
        }},
    }};
}


//  ---------------------------------------------------------------- chapter 9
//  The lab has a PC in its garage but no healing machine: the nearest one is in
//  The Under. Its floors are crossed by glass lifts that each join two floors.
OrreStoryChapter chapter_9(){
    return {9, "The Shadow Pokémon Lab and Ein", {
        {"C9_01_CARD_KEY", "Into the lab, and the Card Key in the garage", {
            go("D2_pc_1F", "D2_out", "Leave through the door at the front."),
            //  Its name on the map after the visit; one source.
            travel("D2_out", "SHADOW PKMN LAB", "Choose the laboratory in the desert on the map.", {.unsure = true}),
            use("D1_out", "", "The main gate",
                "Walk to the key slot at the main gate and press A. The MAINGATE KEY opens it.",
                {.words = {"KEY", "gate"}}
            ),
            use("D1_out", "item", "Two Full Heals", "The box stands inside the fence, at the bottom left.", {.optional = true}),
            go("D1_out", "D1_labo_1F", "Go into the building on the right."),
            use("D1_labo_1F", "", "The switch of the shutter",
                "Go to the computers behind the glass wall on the right and press A at the one that controls the shutter. "
                "It opens the door of the other building.",
                {.words = {"shutter"}}
            ),
            go("D1_labo_1F", "D1_out", "Leave through the door at the front."),
            go("D1_out", "D1_garage_1F", "Go into the building on the left, the garage."),
            save("D1_garage_1F", "The PC with the blue screen stands near the entrance. There is no healing machine here."),
            go("D1_garage_1F", "D1_garage_B1", "Take the stairs down."),
            //  Voltorb 38, Voltorb 38: they blow themselves up.
            battle("D1_garage_B1", "MYRON", "Cipher Peon Myron", "Follow the narrow corridors to the pair of glass doors. This peon is near them."),
            use("D1_garage_B1", "item", "The CARD KEY", "It is left on the floor after the battle. Pick it up.", {.words = {"CARD", "KEY"}}),
            go("D1_garage_B1", "D1_garage_1F", "Take the stairs up."),
            save("D1_garage_1F", "Use the PC near the entrance."),
        }},
        {"C9_02_DOWN_ST_KEY", "Cole, Odlow and Coren, and the Down St. Key", {
            go("D1_garage_1F", "D1_out", "Leave through the door at the front."),
            go("D1_out", "D1_labo_1F", "Go into the building on the right."),
            use("D1_labo_1F", "", "The big double door", "Press A at the card slot beside the door in the middle of the hall. The CARD KEY opens it.", {.words = {"KEY"}}),
            go("D1_labo_1F", "D1_labo_B1", "Walk through the door and take the lift down."),
            //  Shadow Aipom 43, Furret 37, Remoraid 39, Castform 41.
            battle("D1_labo_B1", "COLE", "Cipher Peon Cole",
                "The battle starts by itself at the big glass tube lift. Shadow AIPOM can be snagged here too.",
                {.comes = true}
            ),
            go("D1_labo_B1", "D1_labo_B3", "Take the glass lift at the far left end of this floor. It goes down two floors."),
            //  Magnemite 38, Electrode 39, Magneton 39.
            battle("D1_labo_B3", "ODLOW", "Researcher Odlow", "Between the lift and the stairs in the left part of this floor."),
            go("D1_labo_B3", "D1_labo_B2", "Take the stairs up."),
            //  Magnemite 39, Electrode 40, Magneton 40.
            battle("D1_labo_B2", "COREN", "Researcher Coren", "In the small white laboratory at the top of the stairs."),
            //  Bulbapedia has another scientist, Lethco, carry the key. In the game's
            //  own item list it lies here, and RankedBoost says the same.
            use("D1_labo_B2", "item", "The DOWN ST. KEY", "It lies on the table in this small laboratory.", {.words = {"DOWN", "KEY"}}),
            go("D1_labo_B2", "D1_labo_B3", "Take the stairs back down."),
            go("D1_labo_B3", "D1_labo_B1", "Take the glass lift up."),
            go("D1_labo_B1", "D1_labo_1F", "Walk back to the lift you came down with, and go up."),
            go("D1_labo_1F", "D1_out", "Leave through the door at the front."),
            travel("D1_out", "THE UNDER", "Leave by the main gate and choose The Under on the map: its colosseum has the nearest healing machine."),
            go("M4_out_2", "M4_enter_1F", "Take the lift down and walk into the hall of the colosseum.", {.unsure = true}),
            heal("M4_enter_1F", "Use the healing machine on the left."),
            save("M4_enter_1F", "Use the PC next to the healing machine."),
        }},
        //  The three DNA samples lie in one of four sets of places, which the game
        //  chooses for each new game (x, z of the floor):
        //      B3 (-143, 224), B3 (19, -115), B3 (155, 70)
        //      B1 (-90, 54), B3 (-114, -25), B3 (130, -70)
        //      B1 (-130, 54), B3 (-114, -25), B3 (-100, 153)
        //      B1 (-90, 54), B1 (-66, -46), B3 (-100, 153)
        //  They only tell the code of the next segment: the lock takes the code
        //  without them, and there are 84 codes.
        {"C9_03_DNA", "The lower lab and the DNA samples", {
            go("M4_enter_1F", "M4_out_2", "Take the lift at the left side of the building, up to the desert.", {.unsure = true}),
            travel("M4_out_2", "SHADOW PKMN LAB", "Choose the laboratory in the desert on the map.", {.unsure = true}),
            go("D1_out", "D1_labo_1F", "Go into the building on the right."),
            go("D1_labo_1F", "D1_labo_B1", "Walk through the big door and take the lift down."),
            use("D1_labo_B1", "", "The locked double door",
                "The door is in the lower part of this floor, next to the meeting room with the whiteboard. Press A: the DOWN ST. KEY opens it.",
                {.words = {"KEY"}}
            ),
            //  Shadow Murkrow 43, Carvanha 38, Nuzleaf 38, Houndour 38.
            battle("D1_labo_B1", "LARE", "Cipher Peon Lare",
                "Drops down behind the door and starts the battle. Shadow MURKROW can be snagged here too.",
                {.comes = true}
            ),
            //  Shadow Forretress 43, Zubat 40, Swablu 40, Pupitar 40.
            battle("D1_labo_B1", "VANA", "Cipher Peon Vana", "Near the glass lift at the bottom left. Shadow FORRETRESS can be snagged here too."),
            go("D1_labo_B1", "D1_labo_B3", "Take the glass lift at the bottom left down."),
            //  Shadow Ariados 43, Rhyhorn 40, Grovyle 40.
            battle("D1_labo_B3", "LESAR", "Cipher Peon Lesar",
                "This peon comes at you to the left of the lift. Shadow ARIADOS can be snagged here too.",
                {.comes = true}
            ),
            //  Shadow Granbull 43, Linoone 38, Vigoroth 39.
            battle("D1_labo_B3", "TANIE", "Cipher Peon Tanie",
                "This peon comes at you near the two lifts that stand side by side. Shadow GRANBULL can be snagged here too.",
                {.comes = true}
            ),
            by_hand("D1_labo_B3", "Three DNA samples",
                "Three small samples lie on the floor of B1 and B3, in other places in each game. Pick up the ones you see: "
                "look in the rooms with the tall machines and in the corners. You can also go on without them and try codes.",
                {.words = {"DNA"}, .optional = true, .unsure = true}
            ),
            go("D1_labo_B3", "D1_labo_B1", "Of the two lifts side by side take the right one, up to the room with the DNA machine.", {.optional = true}),
            use("D1_labo_B1", "", "The DNA machine",
                "Press A at the big machine and put in the samples. It names the three Pokémon of the code: write them down.",
                {.words = {"DNA"}, .optional = true}
            ),
            go("D1_labo_B1", "D1_labo_B3", "Take the same lift down.", {.optional = true}),
            go("D1_labo_B3", "D1_labo_B1", "Walk back to the first lift, where Lesar came at you, and go up."),
            go("D1_labo_B1", "D1_labo_1F", "Walk back through the double door to the lift you came down with, and go up."),
            go("D1_labo_1F", "D1_out", "Leave through the door at the front."),
            travel("D1_out", "THE UNDER", "Leave by the main gate and choose The Under on the map."),
            go("M4_out_2", "M4_enter_1F", "Take the lift down and walk into the hall of the colosseum.", {.unsure = true}),
            heal("M4_enter_1F", "Use the healing machine on the left."),
            save("M4_enter_1F", "Use the PC next to the healing machine."),
        }},
        {"C9_04_EIN", "The code, and Ein", {
            go("M4_enter_1F", "M4_out_2", "Take the lift at the left side of the building, up to the desert.", {.unsure = true}),
            travel("M4_out_2", "SHADOW PKMN LAB", "Choose the laboratory in the desert on the map.", {.unsure = true}),
            go("D1_out", "D1_labo_1F", "Go into the building on the right."),
            go("D1_labo_1F", "D1_labo_B1", "Walk through the big door and take the lift down."),
            go("D1_labo_B1", "D1_labo_B3", "Go through the double door in the lower part and take the glass lift at the bottom left."),
            go("D1_labo_B3", "D1_labo_B2", "Walk to the two lifts side by side and take the left one, up."),
            //  Electrode 42, Magneton 40, Ampharos 41.
            battle("D1_labo_B2", "KOTAN", "Researcher Kotan", "An alarm sounds and the battle starts by itself.", {.comes = true}),
            //  Shadow Vibrava 43, Swellow 43, Kecleon 43, Kadabra 42.
            battle("D1_labo_B2", "REMIL", "Cipher Peon Remil",
                "This peon comes at you in the big hall with eight sides. Shadow VIBRAVA can be snagged here too.",
                {.comes = true}
            ),
            //  The buttons, from the top left: SUDOWOODO, MISDREAVUS, ENTEI;
            //  MIGHTYENA, QUILAVA, RAIKOU; BAYLEEF, SUICUNE, CROCONAW.
            by_hand("D1_labo_B2", "The lock with nine Pokémon",
                "Press A at the lock beside the door at the top of the hall and choose the three Pokémon the DNA machine named; the order does not matter. "
                "Without the samples try the sets of three one after the other: a wrong set costs nothing.",
                {.unsure = true}
            ),
            //  Clamperl 43, Graveler 44, Wobbuffet 42, Medicham 41 (or Shadow
            //  Hitmontop 38, if it got away in the Relic Forest).
            battle("D1_labo_B2", "SKRUB", "Cipher Peon Skrub again", "Behind the door. The battle starts by itself.", {.comes = true}),
            go("D1_labo_B2", "D1_labo_B3", "Take the stairs down."),
            //  Shadow Raikou 40, Lanturn 47, Altaria 46, Huntail 47, Golbat 48. Level
            //  47 is comfortable.
            battle("D1_labo_B3", "EIN", "Ein",
                "Heal your team with potions first. Walk up to the man with the glasses. Knock out the others, then throw balls at RAIKOU; "
                "if it gets away he has it again in Realgam Tower.",
                {.snag = {"RAIKOU"}}
            ),
            use("D1_labo_B3", "item", "The DATA ROM", "It lies next to the computer in Ein's room. Pick it up.", {.words = {"ROM"}}),
            use("D1_labo_B3", "item", "TM26, EARTHQUAKE", "A box stands in the upper right part of Ein's room.", {.optional = true}),
            go("D1_labo_B3", "D1_labo_B1", "Take the lift at the top right of Ein's room. If you do not find it, walk back the way you came.", {.unsure = true}),
            go("D1_labo_B1", "D1_labo_1F", "Walk to the lift you first came down with, and go up."),
            go("D1_labo_1F", "D1_out", "Leave through the door at the front."),
            travel("D1_out", "THE UNDER", "Leave by the main gate and choose The Under on the map."),
            go("M4_out_2", "M4_enter_1F", "Take the lift down and walk into the hall of the colosseum.", {.unsure = true}),
            heal("M4_enter_1F", "Use the healing machine on the left."),
            save("M4_enter_1F", "Use the PC next to the healing machine."),
        }},
        {"C9_05_DATA_ROM", "Nett reads the Data ROM", {
            go("M4_enter_1F", "M4_out", "Walk along the raised walkway to the platform and ride to the lower street."),
            go("M4_out", "M4_labo_1F", "Go to Nett's lab at the far left, under the big turning antenna."),
            go("M4_labo_1F", "M4_labo_B1", "Take the stairs down."),
            talk("M4_labo_B1", "NETT", "Give Nett the DATA ROM",
                "Talk to the boy at the computers. He reads the ROM and finds the last hiding place: Realgam Tower.",
                {.words = {"ROM", "TOWER"}}
            ),
            go("M4_labo_B1", "M4_labo_1F", "Take the stairs up."),
            go("M4_labo_1F", "M4_out", "Go through the narrow gap to the door at the front."),
            go("M4_out", "M4_shop_1F", "The shop is on the lower street, near the hologram post."),
            buy("M4_shop_1F", "CLERK", "Potions for the end", "The counter is at the back. Stock up: the last battles are many.", {{"HYPER POTION", 8}, {"REVIVE", 4}}),
            go("M4_shop_1F", "M4_out", "Leave through the door at the front."),
            go("M4_out", "M4_enter_1F", "Use the F-DISK at the hologram post and ride to the walkway in the north.", {.answers = {{"DISK", "F-DISK"}}}),
            heal("M4_enter_1F", "Use the healing machine on the left."),
            save("M4_enter_1F", "Use the PC next to the healing machine."),
        }},
    }};
}


//  --------------------------------------------------------------- chapter 10
//  Eleven round domes, joined by moving platforms. Which door leads where was put
//  together from two guides that each describe it in part:
//
//                    11 Ein
//       8 Venus       |
//       |      9 ---- 10          9: the gold door to the lobby
//       7 -----'
//       |                4 Dakim
//       6 ---- 5         |
//              |         |
//       2 ---- 1 ------- 3        1: the entrance, 2: Miror B.
OrreStoryChapter chapter_10(){
    return {10, "Realgam Tower: the four admins", {
        {"C10_01_TRAIN_55", "Training on Mt. Battle to level 55", {
            go("M4_enter_1F", "M4_out_2", "Take the lift at the left side of the building, up to the desert.", {.unsure = true}),
            travel("M4_out_2", "MT. BATTLE", "Walk out of the lift and choose the mountain on the map."),
            go("D2_out", "D2_pc_1F", "Walk up the steps into the big grey building."),
            heal("D2_pc_1F", "Talk to the nurse behind the counter."),
            save("D2_pc_1F", "Use the PC next to the nurse."),
            train("D2_pc_1F", 55, "Talk to the woman at the gate and go on with the challenge of 100 trainers."),
            heal("D2_pc_1F", "Talk to the nurse behind the counter."),
            save("D2_pc_1F", "Use the PC next to the nurse."),
        }},
        {"C10_02_MIROR_B", "Dome 2: Miror B. and the red badge", {
            go("D2_pc_1F", "D2_out", "Leave through the door at the front."),
            travel("D2_out", "REALGAM TOWER", "Choose the tower on the map."),
            go("D4_out", "D4_dome_1", "The building site is finished. Walk through the white dome with the 1 at the far end."),
            go("D4_dome_1", "D4_dome_5", "Step on the arrow at the door at the top. The platform carries you to the next dome."),
            //  Grimer 39, Dustox 39, Seviper 40.
            battle("D4_dome_5", "BOPEN", "The old man Bopen",
                "He walks up and asks a question. YES means a battle, NO sends him away.",
                {.comes = true, .optional = true}
            ),
            heal("D4_dome_5", "The healing machine stands on the counter at the back."),
            save("D4_dome_5", "The PC is on the counter next to it."),
            go("D4_dome_5", "D4_dome_1", "Take the door at the bottom."),
            go("D4_dome_1", "D4_dome_2", "Take the door on the left.", {.unsure = true}),
            //  Ludicolo 44, Ludicolo 45, Golduck 45, Loudred 46, and Armaldo 43 or
            //  Sudowoodo. Level 50 is comfortable for the four admins.
            battle("D4_dome_2", "MIROR B.", "Miror B. again", "Walk up to him. If SUDOWOODO got away in the cave, he has it here.", {.snag = {"SUDOWOODO"}}),
            watch("D4_dome_2", "The red badge", "He leaves the RED ID BADGE. Read to the end.", {.words = {"BADGE"}}),
            go("D4_dome_2", "D4_dome_1", "Take the door you came in by.", {.unsure = true}),
            go("D4_dome_1", "D4_dome_5", "Take the door at the top."),
            heal("D4_dome_5", "Use the healing machine at the back."),
            save("D4_dome_5", "Use the PC at the back."),
        }},
        {"C10_03_DAKIM", "Dome 4: Dakim and the green badge", {
            go("D4_dome_5", "D4_dome_1", "Take the door at the bottom."),
            go("D4_dome_1", "D4_dome_3", "Take the door on the right.", {.unsure = true}),
            go("D4_dome_3", "D4_dome_4", "Take the door at the top.", {.unsure = true}),
            //  Flygon 46, Forretress 45, Whiscash 46, Claydol 46, and Houndoom 47 or Entei.
            battle("D4_dome_4", "DAKIM", "Dakim again", "Walk up to him. If ENTEI got away on Mt. Battle, he has it here.", {.snag = {"ENTEI"}}),
            watch("D4_dome_4", "The green badge", "He leaves the GRN ID BADGE. Read to the end.", {.words = {"BADGE"}}),
            go("D4_dome_4", "D4_dome_3", "Take the door you came in by.", {.unsure = true}),
            go("D4_dome_3", "D4_dome_1", "Take the door on the left.", {.unsure = true}),
            go("D4_dome_1", "D4_dome_5", "Take the door at the top."),
            heal("D4_dome_5", "Use the healing machine at the back."),
            save("D4_dome_5", "Use the PC at the back."),
        }},
        {"C10_04_VENUS", "Dome 8: Venus and the blue badge", {
            go("D4_dome_5", "D4_dome_6", "Take the door on the left.", {.unsure = true}),
            go("D4_dome_6", "D4_dome_7", "Take the door at the top.", {.unsure = true}),
            //  Shadow Sunflora 45, Gloom 41, Jumpluff 42.
            battle("D4_dome_7", "BAILA", "Cipher Peon Baila", "This peon guards the door at the far end. Shadow SUNFLORA can be snagged here too."),
            go("D4_dome_7", "D4_dome_8", "Take the door that was guarded, at the top.", {.unsure = true}),
            //  Bellossom 47, Raichu 48, Wigglytuff 48, Misdreavus 47, and Milotic 48 or Suicune.
            battle("D4_dome_8", "VENUS", "Venus again", "Walk up to her. If SUICUNE got away in the studio, she has it here.", {.snag = {"SUICUNE"}, .ball = "NET BALL"}),
            watch("D4_dome_8", "The blue badge", "She leaves the BLU ID BADGE. Read to the end.", {.words = {"BADGE"}}),
            go("D4_dome_8", "D4_dome_7", "Take the door you came in by.", {.unsure = true}),
            go("D4_dome_7", "D4_dome_6", "Take the door at the bottom.", {.unsure = true}),
            go("D4_dome_6", "D4_dome_5", "Take the door on the right.", {.unsure = true}),
            heal("D4_dome_5", "Use the healing machine at the back."),
            save("D4_dome_5", "Use the PC at the back."),
        }},
        {"C10_05_EIN", "Dome 11: Ein and the yellow badge", {
            go("D4_dome_5", "D4_dome_6", "Take the door on the left.", {.unsure = true}),
            go("D4_dome_6", "D4_dome_7", "Take the door at the top.", {.unsure = true}),
            //  Shadow Delibird 45, Piloswine 42, Glalie 42.
            battle("D4_dome_7", "ARTON", "Cipher Peon Arton", "This peon blocks the door on the right. Shadow DELIBIRD can be snagged here too."),
            go("D4_dome_7", "D4_dome_9", "Take the door that was blocked, on the right.", {.unsure = true}),
            go("D4_dome_9", "D4_dome_10", "This dome has the big gold door with four slots. Take the door on the right.", {.unsure = true}),
            go("D4_dome_10", "D4_dome_11", "Take the door at the top.", {.unsure = true}),
            //  Starmie 49, Rhydon 50, Pelipper 49, Crobat 48, and Manectric 50 or Raikou.
            battle("D4_dome_11", "EIN", "Ein again", "Walk up to him. If RAIKOU got away in the lab, he has it here.", {.snag = {"RAIKOU"}}),
            watch("D4_dome_11", "The yellow badge", "He leaves the YLW ID BADGE. Read to the end.", {.words = {"BADGE"}}),
            go("D4_dome_11", "D4_dome_10", "Take the door you came in by.", {.unsure = true}),
            go("D4_dome_10", "D4_dome_9", "Take the door on the left.", {.unsure = true}),
            go("D4_dome_9", "D4_dome_7", "Take the door on the left.", {.unsure = true}),
            go("D4_dome_7", "D4_dome_6", "Take the door at the bottom.", {.unsure = true}),
            go("D4_dome_6", "D4_dome_5", "Take the door on the right.", {.unsure = true}),
            heal("D4_dome_5", "Use the healing machine at the back."),
            save("D4_dome_5", "Use the PC at the back."),
        }},
        //  Eagun writes a mail when the fourth badge is won.
        {"C10_06_MASTER_BALL", "The Master Ball from Rui's grandfather (can be left out)", {
            go("D4_dome_5", "D4_dome_1", "Take the door at the bottom.", {.optional = true}),
            go("D4_dome_1", "D4_out", "Take the door you came into the tower by.", {.optional = true}),
            travel("D4_out", "AGATE VILLAGE", "Leave the area and choose the village on the map.", {.optional = true}),
            go("M3_out", "M3_houseC_1F", "Climb to the house under the huge tree.", {.optional = true}),
            talk("M3_houseC_1F", "EAGUN", "The Master Ball",
                "Talk to Rui's grandfather. He gives you the ball that never fails; keep it for the last Shadow Pokémon.",
                {.words = {"BALL"}, .optional = true}
            ),
            go("M3_houseC_1F", "M3_out", "Leave through the door at the front.", {.optional = true}),
            travel("M3_out", "REALGAM TOWER", "Leave the village and choose the tower on the map.", {.optional = true}),
            go("D4_out", "D4_dome_1", "Walk into the white dome with the 1.", {.optional = true}),
            go("D4_dome_1", "D4_dome_5", "Take the door at the top.", {.optional = true}),
            heal("D4_dome_5", "Use the healing machine at the back.", {.optional = true}),
            save("D4_dome_5", "Use the PC at the back.", {.optional = true}),
        }},
        {"C10_07_LOBBY", "The gold door, the lobby and the second floor", {
            go("D4_dome_5", "D4_dome_6", "Take the door on the left.", {.unsure = true}),
            go("D4_dome_6", "D4_dome_7", "Take the door at the top.", {.unsure = true}),
            go("D4_dome_7", "D4_dome_9", "Take the door on the right.", {.unsure = true}),
            use("D4_dome_9", "", "The red and the green slot",
                "Press A at the two coloured slots to the left of the gold door. The badge of the same colour goes in.",
                {.words = {"BADGE"}}
            ),
            use("D4_dome_9", "", "The blue and the yellow slot",
                "Press A at the two slots to the right of the gold door. With the fourth badge the door opens.",
                {.words = {"BADGE"}}
            ),
            //  Shadow Heracross 45, Masquerain 42, Ariados 41.
            battle("D4_dome_9", "DIOGE", "Cipher Peon Dioge",
                "This peon comes out of the door and starts the battle. Shadow HERACROSS can be snagged here too.",
                {.comes = true}
            ),
            go("D4_dome_9", "D4_tower_1F_1", "Walk through the gold door and up the short stairs to the lobby."),
            watch("D4_tower_1F_1", "An e-mail from Nett", "Your P*DA rings. Read the mail."),
            //  Nuzleaf 39, Graveler 42, Hariyama 41, Lombre 42.
            battle("D4_tower_1F_1", "KLEST", "The greeter Klest", "Greets you at the stairs and may start a battle.", {.optional = true, .unsure = true}),
            talk("D4_tower_1F_1", "SILVA", "Silva in disguise",
                "Go behind the long wooden desk to the glowing glass lift. The guard there is Silva; talk to him and he lets you pass."
            ),
            go("D4_tower_1F_1", "D4_tower_2F", "Walk up the round white steps into the glass lift."),
            watch("D4_tower_2F", "Nascour", "The man with the silver hair waits upstairs. He speaks and goes on ahead."),
            go("D4_tower_2F", "D4_tower_2F_2", "Go through the door on the left side of the hall. There are the last healing machine and PC.", {.unsure = true}),
            //  Shelgon 40, Vigoroth 41.
            battle("D4_tower_2F_2", "RUGEN", "Rugen", "This trainer stands in the way of the healing machine. Talk to start."),
            heal("D4_tower_2F_2", "The healing machine stands on the counter at the back left."),
            save("D4_tower_2F_2", "The PC stands on the counter at the back right."),
        }},
    }};
}


//  --------------------------------------------------------------- chapter 11
//  Six battles in the arena without a PC between them. The sources agree that the
//  team is healed after the fourth of them and after Nascour.
OrreStoryChapter chapter_11(){
    return {11, "The Tower Colosseum", {
        {"C11_01_GONZAP", "Gonzap of Team Snagem", {
            go("D4_tower_2F_2", "D4_tower_2F", "Leave through the door."),
            step_on("D4_tower_2F", "The lift on the right is gone", "Climb the long red stairs to the upper floor and walk to the lift on the right.", {.unsure = true}),
            //  Shadow Skarmory 47, Crawdaunt 52, Pinsir 52, Hariyama 53, Shiftry 53.
            //  Level 55 is comfortable.
            battle("D4_tower_2F", "GONZAP", "Gonzap",
                "Walk to the lift on the left. The leader of Team Snagem comes and wants his Snag Machine back. "
                "Shadow SKARMORY can be snagged here too.",
                {.comes = true}
            ),
            go("D4_tower_2F", "D4_tower_2F_2", "Do not take the lift yet. Go back down the red stairs to the room with the healing machine."),
            heal("D4_tower_2F_2", "Use the healing machine at the back left."),
            save("D4_tower_2F_2", "Use the PC at the back right. This is the last save before the end."),
        }},
        {"C11_02_NASCOUR_EVICE", "Nascour, Evice and the credits", {
            go("D4_tower_2F_2", "D4_tower_2F", "Leave through the door."),
            go("D4_tower_2F", "D4_casino_colo", "Climb the red stairs and step into the lift on the left. There is no way back until you win or lose."),
            //  Shadow Miltank 48, Zangoose 45, Porygon2 45.
            battle("D4_casino_colo", "JOMAS", "Battle 1: Jomas",
                "It starts by itself. Do not waste your potions: your team is healed only after the fourth battle. "
                "Shadow MILTANK can be snagged here too.",
                {.comes = true}
            ),
            //  Shadow Absol 48, Mightyena 46, Sharpedo 47.
            battle("D4_casino_colo", "DELAN", "Battle 2: Delan", "It starts by itself. Shadow ABSOL can be snagged here too.", {.comes = true}),
            //  Shadow Houndoom 48, Torkoal 47, Magcargo 46.
            battle("D4_casino_colo", "NELLA", "Battle 3: Nella", "It starts by itself. Shadow HOUNDOOM can be snagged here too.", {.comes = true}),
            //  Shadow Tropius 49, Vileplume 48, Cradily 48, Cacturne 49.
            battle("D4_casino_colo", "STON", "Battle 4: Ston", "It starts by itself. Shadow TROPIUS can be snagged here too.", {.comes = true}),
            //  Shadow Metagross 50, Gardevoir 55, Xatu 54, Dusclops 55, Walrein 56,
            //  Blaziken 54. Level 57 is comfortable.
            battle("D4_casino_colo", "NASCOUR", "Battle 5: Nascour",
                "Your team is healed before he starts. UMBREON is strong against most of his team. Shadow METAGROSS can be snagged here too.",
                {.comes = true}
            ),
            //  Shadow Tyranitar 55, Salamence 60, Machamp 61, Scizor 60, Slaking 60,
            //  Slowking 61. Level 59 or 60 is comfortable.
            battle("D4_casino_colo", "EVICE", "Battle 6: Evice",
                "The real leader of Cipher shows himself, and your team is healed again. Knock out SLOWKING early: it helps SLAKING, which else rests every second turn. "
                "Shadow TYRANITAR can be snagged here too; if not, he can be challenged again after the credits.",
                {.comes = true}
            ),
            ends_in("D4_casino_colo", "S1_shop_1F", "The ending and the credits",
                "Read to the end and let the credits run; they take some minutes. Do not switch off."
            ),
            //  The game asks this itself; the next Continue starts at the stand.
            save("S1_shop_1F", "After the credits the game asks if it may save: answer YES. No PC is needed this time.",
                {.answers = {{"save", "YES"}}, .unsure = true}
            ),
        }},
    }};
}


}   //  namespace



OrreStory make_colosseum_story(){
    OrreStory story;
    story.chapters = {
        chapter_0(), chapter_1(), chapter_2(), chapter_3(),
        chapter_4(), chapter_5(), chapter_6(), chapter_7(),
        chapter_8(), chapter_9(), chapter_10(), chapter_11(),
    };
    return story;
}


}
}

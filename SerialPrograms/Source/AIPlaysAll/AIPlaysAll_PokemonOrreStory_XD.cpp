/*  AIPlaysAll Pokemon Colosseum and Pokemon XD: the story of Pokemon XD
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  From "NEW GAME" to the credits, for the English (USA) version of Pokemon XD:
 *  Gale of Darkness. What the kinds of steps mean is in
 *  AIPlaysAll_PokemonOrreStory.h.
 *
 *  Where it comes from:
 *
 *    - The order, the battles and their levels: the walkthroughs of Bulbapedia,
 *      RankedBoost and Serebii, and a guide on GameFAQs. Where they differ, or
 *      only one of them says it, the step is "unsure".
 *    - Where to walk in a room: the floor plans of an item tracker (MIT) and the
 *      names of the rooms and of what is in them, from tools that read the disc.
 *    - The crates of the S.S. Libra and of the Cipher Key Lair, the cranes and
 *      the moving platforms of Citadark Isle: worked out in the game by others;
 *      only the pushes themselves were taken over.
 *
 *  Things that are good to know:
 *
 *    - The healing machine is the yellow one, the PC is the red one.
 *    - "The game takes you there": that is an ends_in(), nobody walks.
 *    - Nearly every Shadow Pokemon that was not snagged comes back later with
 *      MIROR B. (his radar tells where), so the story only snags what helps it:
 *      TEDDIURSA (it has to), HOUNDOUR, SPHEAL, VOLTORB, RALTS, ZANGOOSE,
 *      SNORLAX, SALAMENCE and LUGIA. The others are beaten.
 *    - EEVEE becomes JOLTEON: the THUNDERSTONE works at once, while the two
 *      shards also need a high friendship, and the TM of THUNDERBOLT lies on the
 *      way.
 *    - The levels of train() are a choice, no fact: around the highest level of
 *      the next boss.
 *
 *  Experimental: not played on a console yet.
 *
 */

#include "AIPlaysAll_PokemonOrreStory.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

using namespace OrreStorySpec;


//  ---------------------------------------------------------------- chapter 0
//  The film, the simulation, P*DA, JOVI, the Snag Machine and TEDDIURSA.
OrreStoryChapter chapter_0(){
    return {0, "The Pok\xC3\xA9mon HQ Lab and the Snag Machine", {
        {"C0_01_NEW_GAME", "New game, the simulation battle and the name", {
            new_game(
                "New game",
                "Choose NEW GAME and watch the film. In the simulation battle SALAMENCE fights a METAGROSS: "
                "choose FIGHT and EARTHQUAKE, two times. Then type the name and confirm it; from there you have EEVEE at level 10."
            ),
            talk(
                "M5_labo_2F", "LILY", "Lily asks for Jovi",
                "Walk out of the simulator room and into the office on the left side of the floor. Talk to your mother LILY.",
                {.words = {"JOVI"}}
            ),
            talk(
                "M5_labo_2F", "KRANE", "Professor Krane",
                "He is in the same office, at his desk. He says that the P*DA is in your room."
            ),
            save("M5_labo_2F", "Save anywhere on this floor, with SAVE in the menu."),
        }},
        {"C0_02_PDA", "The P*DA, and Adon knows where Jovi is", {
            go(
                "M5_labo_2F", "M5_apart_2F",
                "Leave the office and take the passage on the left side of the floor to the part of the building where people live."
            ),
            go("M5_apart_2F", "M5_apart_1F", "Take the glass lift in the middle, one floor down."),
            use(
                "M5_apart_1F", "P*DA", "The P*DA",
                "Your room is left of the lift, next to Jovi's room. The P*DA lies on the table: press A. "
                "An e-mail from Professor Krane comes at once; read it to the end.",
                {.unsure = true}
            ),
            use("M5_apart_1F", "item", "3 Potions", "The box is in the same room.", {.words = {"POTION"}, .optional = true}),
            go("M5_apart_1F", "M5_apart_2F", "Back to the glass lift, one floor up."),
            talk(
                "M5_apart_2F", "ADON", "Adon under the desk",
                "From the lift go into the big room on the left. The boy hides under the long desk at the bottom left. "
                "He says that JOVI went to Dr. Kaminko's house, and that puts it on the map.",
                {.words = {"KAMINKO"}}
            ),
            save("M5_apart_2F", "Save here."),
        }},
        {"C0_03_KAMINKO", "Jovi at Dr. Kaminko's house", {
            go("M5_apart_2F", "M5_apart_1F", "Take the glass lift down."),
            go("M5_apart_1F", "M5_labo_1F", "Follow the hall to the right, through the door to the lab."),
            go("M5_labo_1F", "M5_out", "Walk past the reception desk and out of the front door at the bottom."),
            travel("M5_out", "KAMINKO", "Follow the path down and off the grounds, and choose Dr. Kaminko's house on the map."),
            battle(
                "S3_out", "CHOBIN", "Chobin takes you for a burglar",
                "Walk up, around the fountain, to the front door. CHOBIN stops you: one SUNKERN at level 5.",
                {.comes = true}
            ),
            go("S3_out", "S3_labo_1F", "Go in by the front door at the top."),
            talk(
                "S3_labo_1F", "JOVI", "Jovi",
                "Go through the opening on the left into the study. JOVI is there with Dr. Kaminko. She comes with you.",
                {.words = {"JOVI"}}
            ),
            go("S3_labo_1F", "S3_out", "Back to the middle room and out of the front door at the bottom."),
            travel("S3_out", "HQ LAB", "Walk down past the fountain and off the grounds, and choose the Pok\xC3\xA9mon HQ Lab."),
            save("M5_out", "Save in front of the lab."),
        }},
        {"C0_04_SNAG_MACHINE", "The Snag Machine, and Naps's Shadow Teddiursa", {
            go("M5_out", "M5_labo_1F", "Up the path and in by the front door."),
            watch("M5_labo_1F", "Jovi runs off", "Read until you can walk again."),
            talk(
                "M5_labo_1F", "KRANE", "Professor Krane and the Snag Machine",
                "He is in the room on the left, at the round case with the Snag Machine. Talk to him.",
                {.words = {"SNAG"}}
            ),
            use(
                "M5_labo_1F", "SNAG MACHINE", "Take the Snag Machine",
                "Press A at the round case if he did not hand it to you already. A helper then gives you 5 Pok\xC3\xA9 Balls "
                "and the Shadow Monitor.",
                {.unsure = true}
            ),
            go("M5_labo_1F", "M5_out", "Out of the front door at the bottom."),
            battle(
                "M5_out", "NAPS", "Naps and the Shadow Teddiursa",
                "Follow the path to the left, around the building: men in black are taking PROF. KRANE away. NAPS stops you. "
                "The battle only lets you throw a ball: a Pok\xC3\xA9 Ball at TEDDIURSA, level 11, always works.",
                {.comes = true, .snag = {"TEDDIURSA"}}
            ),
            watch(
                "M5_out", "Krane is gone",
                "Read until you can walk. JOVI comes along to fetch the Machine Part in Gateon Port. "
                "If the game brought you into the lab, go back out by the front door on the ground floor.",
                {.words = {"GATEON"}, .unsure = true}
            ),
            save("M5_out", "Save in front of the lab."),
        }},
    }};
}


//  ---------------------------------------------------------------- chapter 1
//  Gateon Port: what EEVEE becomes, and the Machine Part for the Purify Chamber.
OrreStoryChapter chapter_1(){
    return {1, "Gateon Port and the Machine Part", {
        {"C1_01_PARTS_SHOP", "Zook, the Parts Shop and Eevee's stone", {
            travel("M5_out", "GATEON", "Follow the path down and off the grounds, and choose Gateon Port."),
            step_on(
                "M6_out", "Zook and Mr. Verich",
                "JOVI bumps into ZOOK. Mr. Verich's bodyguard ARDOS beats him, you only watch. "
                "If nothing begins, walk up to the harbour."
            ),
            go(
                "M6_out", "M6_junk_1F",
                "Go left along the quay. The Parts Shop is the building with the big metal parts on its roof, at the left end."
            ),
            talk(
                "M6_junk_1F", "PERR", "Where is the shopkeeper?",
                "Ask the people in the shop. The shopkeeper's grandson is repairing the bridges at the harbour.",
                {.optional = true, .unsure = true}
            ),
            talk(
                "M6_junk_1F", "SAILOR", "A stone for Eevee",
                "The man in the corner at the top right talks about EEVEE. Listen to him and choose the THUNDERSTONE. "
                "You get only one of the five, and it cannot be changed.",
                {.words = {"THUNDERSTONE"}, .answers = {{"EEVEE", "YES"}, {"SUN SHARD", "THUNDERSTONE"}}, .unsure = true}
            ),
            by_hand(
                "M6_junk_1F", "Eevee becomes Jolteon",
                "Open the menu, ITEMS, THUNDERSTONE, USE, and choose EEVEE. It learns THUNDERSHOCK at level 16."
            ),
            go("M6_junk_1F", "M6_out", "Out of the door at the bottom."),
            talk(
                "M6_out", "PERR", "Perr repairs the bridges",
                "Walk to the edge of the water in front of the shop. PERR comes from the bridges; read on until he goes back to the shop.",
                {.unsure = true}
            ),
            go("M6_out", "M6_junk_1F", "Back into the Parts Shop on the left."),
            talk(
                "M6_junk_1F", "PERR", "The Machine Part",
                "Talk to PERR at the counter.",
                {.words = {"MACHINE PART"}}
            ),
            go("M6_junk_1F", "M6_out", "Out of the door at the bottom."),
            save("M6_out", "Save on the quay."),
        }},
        {"C1_02_HARBOUR", "Trainers at the harbour, and Pok\xC3\xA9 Balls", {
            battle(
                "M6_out", "BOST", "Sailor Bost",
                "He stands at the far left end of the harbour, at the top, by a ship. Say NO when he asks if you have heard of him. "
                "MARILL and WHISMUR, level 6. He gives a TM.",
                {.answers = {{"HEARD", "NO"}}, .optional = true}
            ),
            battle(
                "M6_out", "BERK", "Navigator Berk",
                "He stands on the right side, in front of the red Krabby Club. WINGULL and LOTAD, level 6.",
                {.optional = true}
            ),
            go("M6_out", "M6_pc_1F", "The Pok\xC3\xA9mon Center is on the right side of the harbour, with the red roof."),
            heal("M6_pc_1F", "Walk up to the counter and talk to the nurse."),
            go("M6_pc_1F", "M6_out", "Out of the door at the bottom."),
            go("M6_out", "M6_shop_1F", "The Pok\xC3\xA9 Mart is next to the Pok\xC3\xA9mon Center."),
            buy(
                "M6_shop_1F", "CLERK", "Pok\xC3\xA9 Balls and Potions",
                "The counter is at the back. As much as the money allows; Pok\xC3\xA9 Balls first.",
                {{"POK\xC3\xA9 BALL", 5}, {"POTION", 5}}
            ),
            go("M6_shop_1F", "M6_out", "Out of the door at the bottom."),
            save("M6_out", "Save on the quay."),
        }},
        {"C1_03_MACHINE_PART", "The Machine Part to Lily", {
            travel("M6_out", "HQ LAB", "Walk down the slope at the bottom of the harbour, and choose the Pok\xC3\xA9mon HQ Lab."),
            go("M5_out", "M5_labo_1F", "Up the path and in by the front door."),
            go("M5_labo_1F", "M5_labo_2F", "Walk up through the middle to the glass lift at the back."),
            talk(
                "M5_labo_2F", "LILY", "Give the Machine Part",
                "From the lift go left, through the doors, to the office. LILY takes the Machine Part and sends you to Agate Village. "
                "JOVI stays here.",
                {.words = {"AGATE"}}
            ),
            go("M5_labo_2F", "M5_labo_1F", "Take the glass lift down."),
            heal("M5_labo_1F", "The yellow healing machine is in the room on the right, at the back wall."),
            go("M5_labo_1F", "M5_out", "Out of the front door at the bottom."),
            save("M5_out", "Save in front of the lab."),
        }},
    }};
}


//  ---------------------------------------------------------------- chapter 2
//  EAGUN and the Relic Stone, then VANDER on Mt. Battle.
OrreStoryChapter chapter_2(){
    return {2, "Agate Village and Mt. Battle", {
        {"C2_01_AGATE_VILLAGE", "Agate Village and Eagun's house", {
            travel("M5_out", "AGATE", "Leave the grounds and choose Agate Village."),
            battle(
                "M3_out", "CLERR", "Fun Old Man Clerr",
                "One of the villagers on the grass near the way in. ODDISH and MACHOP, level 7.",
                {.optional = true}
            ),
            battle(
                "M3_out", "HEBON", "Rider Hebon",
                "He stands on the way up. WURMPLE, SILCOON and CASCOON, level 6 and 7.",
                {.optional = true}
            ),
            battle(
                "M3_out", "BELISH", "Matron Belish",
                "She stands on the way up. POOCHYENA and NINCADA, level 7.",
                {.optional = true}
            ),
            go("M3_out", "M3_pc_1F", "The Pok\xC3\xA9mon Center is the round house by the stream, on the right side of the village."),
            heal("M3_pc_1F", "The nurse is behind the counter at the back."),
            go("M3_pc_1F", "M3_out", "Out of the door at the bottom."),
            go(
                "M3_out", "M3_houseC_1F",
                "Take the ramp up to the highest terrace. EAGUN's house is the one at the foot of the giant tree."
            ),
            talk(
                "M3_houseC_1F", "BELUH", "Beluh and Eagun",
                "Talk to BELUH and to EAGUN. He goes ahead to the Relic Stone.",
                {.words = {"RELIC"}}
            ),
            go("M3_houseC_1F", "M3_out", "Out of the door at the bottom."),
            save("M3_out", "Save on the terrace."),
        }},
        {"C2_02_RELIC_STONE", "Four trainers in the cave, and Eagun", {
            go(
                "M3_out", "M3_cave_1F_1",
                "The cave opens in the rock beside the giant tree, at the top of the village.",
                {.unsure = true}
            ),
            battle(
                "M3_cave_1F_1", "GORPS", "Cooltrainer Gorps",
                "Follow the path up. He calls you as you pass. ZIGZAGOON and NUMEL, level 8.",
                {.comes = true}
            ),
            battle(
                "M3_cave_1F_1", "JOLS", "Supertrainer Jols",
                "Further up the path. SNUBBULL, CORPHISH and LOTAD, level 8.",
                {.comes = true}
            ),
            battle(
                "M3_cave_1F_1", "LADI", "Matron Ladi",
                "Over the little bridge and on. CACNEA and SLUGMA, level 8.",
                {.comes = true}
            ),
            battle(
                "M3_cave_1F_1", "CRON", "Fun Old Man Cron",
                "Near the way out at the top right. HORSEA, ABRA and SHROOMISH, level 9.",
                {.comes = true}
            ),
            save("M3_cave_1F_1", "Save before the light at the top. Use a Potion if the first Pok\xC3\xA9mon is hurt."),
            go("M3_cave_1F_1", "M3_shrine_1F", "Walk into the light at the top right."),
            battle(
                "M3_shrine_1F", "EAGUN", "Eagun's Pikachu",
                "Follow the stone path up to the shrine. EAGUN has one PIKACHU, level 12: TEDDIURSA and other moves than electric ones.",
                {.comes = true}
            ),
            use(
                "M3_shrine_1F", "RELIC STONE", "Purify Teddiursa",
                "Press A at the stone. It works once the heart of TEDDIURSA is nearly empty; otherwise leave it for later.",
                {.optional = true}
            ),
            go("M3_shrine_1F", "M3_cave_1F_1", "Back down the stone path."),
            go("M3_cave_1F_1", "M3_out", "Follow the path down to the light at the bottom."),
            go("M3_out", "M3_houseC_1F", "Into EAGUN's house at the foot of the giant tree."),
            talk(
                "M3_houseC_1F", "EAGUN", "Vander works on Mt. Battle",
                "Talk to EAGUN. He tells about VANDER, and Mt. Battle comes on the map.",
                {.words = {"VANDER", "BATTLE"}}
            ),
            go("M3_houseC_1F", "M3_out", "Out of the door at the bottom."),
            save("M3_out", "Save on the terrace."),
        }},
        {"C2_03_POKE_BALLS", "Heal and buy Pok\xC3\xA9 Balls", {
            go("M3_out", "M3_pc_1F", "Down the ramps to the round house by the stream, on the right side."),
            heal("M3_pc_1F", "The nurse is behind the counter at the back."),
            go("M3_pc_1F", "M3_out", "Out of the door at the bottom."),
            go(
                "M3_out", "M3_shop_1F",
                "The Pok\xC3\xA9 Mart is one of the houses on the left side, below EAGUN's house.",
                {.unsure = true}
            ),
            buy(
                "M3_shop_1F", "CLERK", "Balls for the Cipher Lab",
                "At least 10 Pok\xC3\xA9 Balls: six Shadow Pok\xC3\xA9mon wait in front of the Cipher Lab.",
                {{"POK\xC3\xA9 BALL", 10}, {"SUPER POTION", 3}}
            ),
            go("M3_shop_1F", "M3_out", "Out of the door."),
            save("M3_out", "Save outside."),
        }},
        {"C2_04_VANDER", "Three trainers of Mt. Battle, and Vander", {
            travel("M3_out", "MT. BATTLE", "Walk down to the wooden bridge at the bottom of the village, and choose Mt. Battle."),
            watch("D2_out", "The man in red", "ELDES, Mr. Verich's other bodyguard, says something and leaves."),
            go("D2_out", "D2_pc_1F", "Up the stairs and in by the big doors at the top."),
            heal("D2_pc_1F", "The nurse is at the counter.", {.optional = true}),
            save("D2_pc_1F", "Save before going in: on the mountain a loss sends you back."),
            go(
                "D2_pc_1F", "D2_valley_1",
                "Talk to the lady at the counter at the back and say YES. She lets you through to area 1.",
                {.answers = {{"CHALLENGE", "YES"}}}
            ),
            battle(
                "D2_valley_1", "MIRU", "Beauty Miru",
                "Walk up to the first platform and talk to her. WURMPLE and WINGULL, level 9. The game heals the party after every battle here.",
                {.comes = true}
            ),
            battle("D2_valley_1", "CRIDEL", "Casual Dude Cridel", "The next platform. CORPHISH and SWABLU, level 9 and 10.", {.comes = true}),
            battle("D2_valley_1", "BARDO", "Cooltrainer Bardo", "The third platform. DODUO and SPOINK, level 10.", {.comes = true}),
            talk(
                "D2_valley_1", "VANDER", "Vander",
                "He is on the third platform. He saw men of Cipher at the old Cipher Lab, and that puts it on the map.",
                {.words = {"CIPHER"}}
            ),
            go(
                "D2_valley_1", "D2_pc_1F",
                "Walk back down the way you came and say YES when the game asks if you want to stop.",
                {.answers = {{"QUIT", "YES"}, {"STOP", "YES"}}, .unsure = true}
            ),
            train(
                "D2_pc_1F", 16,
                "Talk to the lady at the counter again and fight in area 1. Every battle is worth it: the party is healed after each one.",
                {.optional = true}
            ),
            go("D2_pc_1F", "D2_out", "Out of the big doors at the bottom."),
            save("D2_out", "Save outside."),
        }},
    }};
}


//  ---------------------------------------------------------------- chapter 3
//  The six brothers, down and up through the lab, PROF. KRANE and LOVRINA.
//
//  The rooms: D1_labo_B1 is what guides call B1F, D1_labo_B2 is the hall in
//  between with KRANE's cell, and D1_labo_B3 is their B2F.
OrreStoryChapter chapter_3(){
    return {3, "The Cipher Lab", {
        {"C3_01_SIX_BROTHERS", "The Hexagon Brothers in front of the lab", {
            travel(
                "D2_out", "CIPHER LAB",
                "Walk down off the grounds and choose the place that VANDER told about. It can be called Mystery Facility at first.",
                {.unsure = true}
            ),
            battle(
                "D1_out", "RESIX", "Resix in red",
                "Walk up to the six men in front of the building. They line up; talk to the red one. "
                "SLUGMA, and a Shadow HOUNDOUR, level 17: weaken it and throw Pok\xC3\xA9 Balls. One brother beaten is enough to go in.",
                {.snag = {"HOUNDOUR"}}
            ),
            save("D1_out", "Save outside."),
            go("D1_out", "D1_labo_1F", "Take the door on the right."),
            heal("D1_labo_1F", "The yellow healing machine is against the wall on the left side of the entrance."),
            go("D1_labo_1F", "D1_out", "Out at the bottom."),
            battle(
                "D1_out", "BLUSIX", "Blusix in blue",
                "HORSEA, GOLDEEN and a Shadow SPHEAL, level 17. SPHEAL becomes a strong WALREIN.",
                {.snag = {"SPHEAL"}, .optional = true}
            ),
            train(
                "D1_out", 19,
                "Fight the other brothers too: BROWSIX, YELLOSIX, PURPSIX and GREESIX, level 8 to 17. "
                "Go in by the right-hand door to heal; when you come out again, they all want to battle again.",
                {.optional = true}
            ),
            save("D1_out", "Save outside."),
        }},
        {"C3_02_DOWN", "Down to Professor Krane's voice", {
            go("D1_out", "D1_labo_1F", "The door on the right."),
            heal("D1_labo_1F", "The yellow healing machine on the left side of the entrance."),
            battle(
                "D1_labo_1F", "CORLA", "Cipher Peon Corla",
                "Go through the sliding door at the top. She stops you before the lift. DUSKULL and SKITTY, level 14.",
                {.comes = true}
            ),
            go("D1_labo_1F", "D1_labo_B1", "Step into the big lift at the back."),
            battle(
                "D1_labo_B1", "JAVION", "Cipher Peon Javion",
                "Go down a little and take the corridor on the right, through the blue door. DODUO and TAILLOW, level 13 and 14.",
                {.comes = true}
            ),
            go("D1_labo_B1", "D1_labo_B3", "Take the lift at the end of the right-hand corridor."),
            battle(
                "D1_labo_B3", "MESAK", "Cipher R&D Mesak",
                "He stops you as you leave the lift. ANORITH and LILEEP, level 13.",
                {.comes = true}
            ),
            battle(
                "D1_labo_B3", "NEXIR", "Cipher Peon Nexir",
                "Go left past the two pillars with the red light. SWINUB, SHUPPET and a Shadow SPINARAK, level 14: leave it, beat it.",
                {.comes = true}
            ),
            use("D1_labo_B3", "item", "Revive", "The box is near the stairs at the left.", {.words = {"REVIVE"}, .optional = true}),
            go("D1_labo_B3", "D1_labo_B2", "Up the stairs at the left end of the room."),
            step_on(
                "D1_labo_B2", "Lovrina and Professor Krane",
                "Walk down through the door. LOVRINA and NAPS talk to PROF. KRANE; read to the end."
            ),
            battle(
                "D1_labo_B2", "SOLOX", "Cipher Peon Solox",
                "Go on down the wide corridor. RALTS, VOLTORB, BAGON and a Shadow NUMEL, level 14 to 16: leave it, beat it.",
                {.comes = true}
            ),
            go("D1_labo_B2", "D1_labo_B3", "At the bottom go right to the lift at the end."),
            save("D1_labo_B3", "Save in front of the two lifts."),
        }},
        {"C3_03_ID_CARD", "Past the scientists to the ID Card", {
            go("D1_labo_B3", "D1_labo_B1", "Of the two lifts next to each other, take the one you did not come with.", {.optional = true}),
            use(
                "D1_labo_B1", "item", "Digor and an Ether",
                "Open the box in this small room. Cipher Peon DIGOR comes: ABRA, MACHOP, FEEBAS and MAKUHITA, level 16 and 17.",
                {.optional = true}
            ),
            heal("D1_labo_B1", "The yellow healing machine is in this small room.", {.optional = true}),
            go("D1_labo_B1", "D1_labo_B3", "Back down with the same lift.", {.optional = true}),
            battle(
                "D1_labo_B3", "CRINK", "Cipher Peon Crink",
                "Go left from the lifts. SNORUNT and BARBOACH, level 14.",
                {.comes = true}
            ),
            go(
                "D1_labo_B3", "D1_labo_B1",
                "Follow the corridor down and then left, to the lift at the bottom. The room left of it has two scientists "
                "(ELROK and COFFY, level 14 to 17) and a Great Ball: only if you want to."
            ),
            battle(
                "D1_labo_B1", "CABOL", "Cipher Peon Cabol",
                "He stops you in the corridor after the lift. MAGNEMITE, PSYDUCK, REMORAID and a Shadow CARVANHA, level 15: leave it, beat it.",
                {.comes = true}
            ),
            battle(
                "D1_labo_B1", "NOPIA", "Cipher Peon Nopia",
                "Follow the corridor right and up. JIGGLYPUFF, CHIMECHO and DUNSPARCE, level 15 to 17.",
                {.comes = true, .unsure = true}
            ),
            battle(
                "D1_labo_B1", "KLOTS", "Cipher R&D Klots",
                "Go up through the door at the end of the corridor. Two scientists are talking. SNUBBULL, KECLEON and a Shadow SHROOMISH, level 15 and 16.",
                {.comes = true}
            ),
            use(
                "D1_labo_B1", "ID CARD", "The ID Card",
                "It lies on the floor where KLOTS stood.",
                {.words = {"ID CARD"}}
            ),
            save("D1_labo_B1", "Save in this room."),
        }},
        {"C3_04_KRANE", "Naps, and Professor Krane is free", {
            go(
                "D1_labo_B1", "D1_labo_B3",
                "Leave the room by the blue door at the top left and go up, then left and down to the room at the far left. "
                "The lift there opens with the ID Card. TEKOT in this room only battles when you talk to him."
            ),
            go("D1_labo_B3", "D1_labo_B2", "Go to the right side of the room and up the stairs."),
            battle(
                "D1_labo_B2", "NAPS", "Naps",
                "He guards PROF. KRANE. BELDUM, MURKROW, SLAKOTH and RHYHORN, level 18.",
                {.comes = true}
            ),
            talk("D1_labo_B2", "KRANE", "Professor Krane", "Talk to him if he does not come by himself. He walks with you.", {.words = {"KRANE"}}),
            use("D1_labo_B2", "item", "Leaf Stone", "The box is on the right in the cell.", {.optional = true}),
            by_hand(
                "D1_labo_B2", "Potions before Lovrina",
                "There is no healing machine before LOVRINA. Open the bag and heal the first two Pok\xC3\xA9mon.",
                {.optional = true}
            ),
            save("D1_labo_B2", "Save in the cell."),
        }},
        {"C3_05_LOVRINA", "Cipher Admin Lovrina and the Data ROM", {
            go("D1_labo_B2", "D1_labo_B3", "Back down the stairs."),
            go("D1_labo_B3", "D1_labo_B1", "Take the lift up."),
            battle(
                "D1_labo_B1", "LOVRINA", "Cipher Admin Lovrina",
                "Go up and right, back to the first lift. LOVRINA stops you and asks you to join: say NO. "
                "LUVDISC, BEAUTIFLY, ROSELIA and a Shadow DELCATTY, level 18 to 20.",
                {.answers = {{"JOIN", "NO"}}, .comes = true}
            ),
            use(
                "D1_labo_B1", "DATA ROM", "The Data ROM",
                "She drops it. It lies on the floor where she stood; without it the lift stays shut.",
                {.words = {"DATA ROM"}}
            ),
            go("D1_labo_B1", "D1_labo_1F", "Into the lift at the top."),
            heal("D1_labo_1F", "Through the sliding door; the yellow healing machine is on the left."),
            go("D1_labo_1F", "D1_out", "Out at the bottom."),
            save("D1_out", "Save outside."),
        }},
    }};
}


//  ---------------------------------------------------------------- chapter 4
//  The Purify Chamber, NETT, and MIROR B. at the third Poke Spot.
OrreStoryChapter chapter_4(){
    return {4, "Pyrite Town and the Pok\xC3\xA9 Spots", {
        {"C4_01_PURIFY_CHAMBER", "The Purify Chamber, and nobody can read the Data ROM", {
            travel("D1_out", "HQ LAB", "Leave by the road at the bottom and choose the Pok\xC3\xA9mon HQ Lab."),
            go("M5_out", "M5_labo_1F", "Up the path and in by the front door."),
            watch("M5_labo_1F", "Krane is back", "Read until you can walk."),
            use(
                "M5_labo_1F", "PURIFY CHAMBER", "The Purify Chamber",
                "It is the round plate in the floor of the room on the right. Stand in its middle and press A, and read the explanation. "
                "The PC in the same room puts Pok\xC3\xA9mon into it.",
                {.unsure = true}
            ),
            by_hand(
                "M5_labo_1F", "Purify in the chamber",
                "On the red PC choose the Purify Chamber and put a Shadow Pok\xC3\xA9mon in the middle of SET 1 with one to four other Pok\xC3\xA9mon around it. "
                "It opens its heart while you walk. The story does not ask for it.",
                {.optional = true}
            ),
            talk(
                "M5_labo_1F", "LILY", "Lily and Jovi",
                "Talk to LILY and to PROF. KRANE until they send you to the scientist with the Data ROM.",
                {.optional = true, .unsure = true}
            ),
            heal("M5_labo_1F", "The yellow healing machine at the back wall of the same room."),
            go("M5_labo_1F", "M5_out", "Out of the front door at the bottom."),
            talk(
                "M5_out", "SCIENTIST", "The scientist outside",
                "Go left, down the stairs and then right to the man in the white coat. He cannot open the Data ROM. "
                "PROF. KRANE thinks of NETT in Pyrite Town, and that puts it on the map.",
                {.words = {"NETT", "PYRITE"}, .unsure = true}
            ),
            save("M5_out", "Save outside."),
        }},
        {"C4_02_NETT", "Pyrite Town: the Data ROM to Nett", {
            travel("M5_out", "PYRITE", "Leave the grounds and choose Pyrite Town."),
            watch("M2_out", "Pyrite Town", "Two scenes, with a cameraman and with a policeman. Read until you can walk."),
            go("M2_out", "M2_shop_1F", "The shop is on the left side of the road, near the way in."),
            buy(
                "M2_shop_1F", "CLERK", "Great Balls and Super Potions",
                "As much as the money allows.",
                {{"GREAT BALL", 8}, {"SUPER POTION", 8}}
            ),
            go("M2_shop_1F", "M2_out", "Out of the door."),
            go(
                "M2_out", "M2_building_1F",
                "Walk up through the town and over the bridge on the right. ONBS is the tall building at the top right, beside the colosseum."
            ),
            go("M2_building_1F", "M2_building_2F", "Go up past the desk, then right along the back wall to the lift."),
            talk(
                "M2_building_2F", "SECC", "Secc",
                "His office is right below the lift, on the right side. He sends you to NETT on the roof.",
                {.optional = true}
            ),
            go("M2_building_2F", "M2_building_3F", "Go left along the back wall to the other lift."),
            heal("M2_building_3F", "The yellow healing machine stands at the back wall, right of the lift."),
            go(
                "M2_building_3F", "M2_out",
                "Go right along the back wall and up the stairs to the roof.",
                {.unsure = true}
            ),
            go("M2_out", "M2_building_4F", "Walk over the roof to the door of the small office.", {.unsure = true}),
            talk(
                "M2_building_4F", "NETT", "Give Nett the Data ROM",
                "He sits behind the big desk on the right. He needs time, and sends you to DUKING at the Rock Pok\xC3\xA9 Spot.",
                {.words = {"DUKING", "SPOT"}}
            ),
            save("M2_building_4F", "Save in the office."),
        }},
        {"C4_03_POKE_SPOTS", "Duking at the Pok\xC3\xA9 Spots", {
            go("M2_building_4F", "M2_out", "Out of the door at the bottom, onto the roof.", {.unsure = true}),
            go("M2_out", "M2_building_3F", "Back to the stairs and down.", {.unsure = true}),
            heal("M2_building_3F", "The yellow healing machine at the back wall."),
            go("M2_building_3F", "M2_building_2F", "The lift at the left end of the back wall."),
            go("M2_building_2F", "M2_building_1F", "Right along the back wall to the other lift."),
            go("M2_building_1F", "M2_out", "Left along the back wall, past the desk and out at the bottom left."),
            travel("M2_out", "ROCK", "Walk down through the town to the way out at the bottom, and choose the Rock Pok\xC3\xA9 Spot."),
            talk(
                "esaba_A", "DUKING", "Duking at the Rock Pok\xC3\xA9 Spot",
                "He is being filmed. Read to the end, or talk to him. He gives you Pok\xC3\xA9 Snacks and goes on to the next spot.",
                {.unsure = true}
            ),
            travel("esaba_A", "OASIS", "Leave and choose the Oasis Pok\xC3\xA9 Spot."),
            talk(
                "esaba_B", "DUKING", "Duking at the Oasis Pok\xC3\xA9 Spot",
                "Talk to him again. He offers trades for Pok\xC3\xA9mon from the three spots; the story does not need them.",
                {.unsure = true}
            ),
            save("esaba_B", "Save here: MIROR B. waits at the next one."),
        }},
        {"C4_04_MIROR_B", "Miror B. in the Cave Pok\xC3\xA9 Spot", {
            travel("esaba_B", "CAVE", "Leave and choose the Cave Pok\xC3\xA9 Spot."),
            battle(
                "esaba_C", "MIROR B", "Miror B.",
                "FOLLY and TRUDLY stand there, and MIROR B. comes. A few LOMBRE at level 17 and a Shadow VOLTORB, level 19: "
                "snag it with a Great Ball if you can, one guide says that it does not come back when you miss it here.",
                {.comes = true, .snag = {"VOLTORB"}}
            ),
            watch(
                "esaba_C", "The Miror Radar",
                "They run away and lose the radar, and you pick it up. From now on it tells you where MIROR B. is with the Shadow Pok\xC3\xA9mon you missed.",
                {.words = {"RADAR"}}
            ),
            step_on(
                "esaba_C", "An e-mail from Nett",
                "It comes when you walk to the way out. He asks you to come back to Pyrite Town.",
                {.words = {"NETT", "PYRITE"}, .unsure = true}
            ),
            save("esaba_C", "Save before leaving."),
        }},
    }};
}


//  ---------------------------------------------------------------- chapter 5
//  Cipher takes the TV station: up through ONBS to EXOL.
OrreStoryChapter chapter_5(){
    return {5, "Cipher attacks ONBS", {
        {"C5_01_READY", "Heal, and train in the Pyrite Colosseum", {
            travel("esaba_C", "PYRITE", "Leave and choose Pyrite Town."),
            go("M2_out", "M2_enter_1F", "Walk up through the town to the big dome at the top: the Pyrite Colosseum."),
            heal("M2_enter_1F", "The yellow healing machine in the entrance hall costs nothing."),
            train(
                "M2_enter_1F", 26,
                "Talk to the lady at the counter and enter the colosseum: four double battles in a row against level 20, for money and a TM. "
                "Again and again, until the first Pok\xC3\xA9mon has this level.",
                {.optional = true}
            ),
            heal("M2_enter_1F", "The same machine."),
            save("M2_enter_1F", "Save in the hall."),
        }},
        {"C5_02_ONBS_FLOORS", "Up through the TV station", {
            go("M2_enter_1F", "M2_out", "Out at the bottom."),
            go("M2_out", "M2_building_1F", "Over the bridge on the right to the tall building."),
            watch("M2_building_1F", "Cipher is here", "The guard lies on the floor. Read if something is said.", {.optional = true}),
            go(
                "M2_building_1F", "M2_building_2F",
                "Up past the desk, then right along the back wall to the lift. RETT and MOCOR (level 17 and 18) stand there: "
                "they battle when you come close or talk to them."
            ),
            battle(
                "M2_building_2F", "TORKIN", "Cipher Peon Torkin",
                "He stops you as you leave the lift. KECLEON, SURSKIT and a Shadow MAKUHITA, level 18 to 21: leave it, beat it.",
                {.comes = true}
            ),
            battle(
                "M2_building_2F", "MESIN", "Cipher Peon Mesin",
                "Go left along the back wall; Mesin stands in front of the other lift. SPINARAK, BEAUTIFLY, DUSTOX and a Shadow VULPIX, level 18 to 20.",
                {.comes = true}
            ),
            go("M2_building_2F", "M2_building_3F", "Into the lift behind Mesin."),
            heal("M2_building_3F", "The yellow healing machine at the back wall, right of the lift."),
            battle(
                "M2_building_3F", "LOBAR", "Cipher Peon Lobar",
                "He blocks the stairs at the right end of the back wall. SNEASEL, YANMA, MISDREAVUS and a Shadow DUSKULL, level 19 and 20."
            ),
            heal("M2_building_3F", "The same machine once more."),
            save("M2_building_3F", "Save in front of the stairs."),
        }},
        {"C5_03_EXOL", "Feldas on the roof, and Commander Exol", {
            go("M2_building_3F", "M2_out", "Up the stairs to the roof.", {.unsure = true}),
            battle(
                "M2_out", "FELDAS", "Cipher Peon Feldas",
                "In front of the door of NETT's office. KADABRA, FLAAFFY, VIGOROTH and a Shadow RALTS, level 20: snag it, it becomes GARDEVOIR.",
                {.comes = true, .snag = {"RALTS"}, .unsure = true}
            ),
            go("M2_out", "M2_building_3F", "Back down the stairs to heal.", {.unsure = true}),
            heal("M2_building_3F", "The yellow healing machine at the back wall."),
            save("M2_building_3F", "Save again: EXOL is the hardest so far."),
            go("M2_building_3F", "M2_out", "Up the stairs to the roof.", {.unsure = true}),
            go("M2_out", "M2_building_4F", "Into the office on the roof.", {.unsure = true}),
            battle(
                "M2_building_4F", "EXOL", "Cipher Commander Exol",
                "He begins by himself. LOUDRED, GIRAFARIG, RAICHU at level 23 and a Shadow MAWILE, level 22.",
                {.comes = true}
            ),
            talk(
                "M2_building_4F", "NETT", "Warn the mayor of Phenac City",
                "EXOL takes the Data ROM back and runs. Talk to NETT if he does not talk by himself; Phenac City comes on the map.",
                {.words = {"PHENAC", "MAYOR"}}
            ),
            go("M2_building_4F", "M2_out", "Out of the door at the bottom, onto the roof.", {.unsure = true}),
            go("M2_out", "M2_building_3F", "Down the stairs.", {.unsure = true}),
            heal("M2_building_3F", "The yellow healing machine at the back wall."),
            go("M2_building_3F", "M2_building_2F", "The lift at the left end."),
            go("M2_building_2F", "M2_building_1F", "Right along the back wall to the other lift."),
            go("M2_building_1F", "M2_out", "Left along the back wall, past the desk and out at the bottom left."),
            save("M2_out", "Save in front of the building."),
        }},
    }};
}


//  ---------------------------------------------------------------- chapter 6
//  Phenac City full of disguised men of Cipher, and SNATTLE in the stadium.
OrreStoryChapter chapter_6(){
    return {6, "Phenac City", {
        {"C6_01_CLOSED_GATE", "The closed gate, and Realgam Tower", {
            travel("M2_out", "PHENAC", "Walk down through the town to the way out at the bottom, and choose Phenac City."),
            watch(
                "M1_out", "The woman at the gate",
                "She does not let you in, and gives you the case with battle discs. She mentions Realgam Tower.",
                {.words = {"REALGAM"}}
            ),
            travel("M1_out", "REALGAM", "Turn around, leave, and choose Realgam Tower."),
            go(
                "D4_out", "D4_tower_1F_1",
                "Walk up over the long bridge and in by the big doors. A scene begins inside; read to the end. This opens Phenac City.",
                {.unsure = true}
            ),
            heal(
                "D4_tower_1F_1",
                "The Pok\xC3\xA9mon Center of the tower is behind the door on the right side of the hall.",
                {.optional = true, .unsure = true}
            ),
            go("D4_tower_1F_1", "D4_out", "Out of the big doors at the bottom.", {.unsure = true}),
            save("D4_out", "Save outside the tower."),
        }},
        {"C6_02_MAYOR", "The Music Disc and the mayor's house", {
            travel("D4_out", "PHENAC", "Back over the bridge, and choose Phenac City. The gate is free now."),
            go(
                "M1_out", "M1_houseB_1F",
                "Walk up past the fountain. The big round building is the Pre Gym; the house you want is right of it, at the top right."
            ),
            use(
                "M1_houseB_1F", "MUSIC DISC", "The Music Disc",
                "It lies on the table. Talk to the old man too if you do not get it.",
                {.words = {"MUSIC DISC"}, .unsure = true}
            ),
            heal("M1_houseB_1F", "Press A at one of the beds: a rest heals the party for nothing."),
            go("M1_houseB_1F", "M1_out", "Out of the door at the bottom."),
            use(
                "M1_out", "item", "3 Ultra Balls",
                "The box is behind the house at the lower right.",
                {.words = {"ULTRA BALL"}, .optional = true}
            ),
            save("M1_out", "Save outside: two battles in a row wait in the next house."),
            go("M1_out", "M1_houseA_1F", "The mayor's house is left of the Pre Gym."),
            talk(
                "M1_houseA_1F", "SECRETARY", "Give the Music Disc",
                "Talk to the woman by the stairs. She wants the Music Disc and then lets you go up.",
                {.words = {"MUSIC DISC"}, .answers = {{"MUSIC DISC", "YES"}}}
            ),
            go("M1_houseA_1F", "M1_houseA_2F", "Up the stairs."),
            use("M1_houseA_2F", "note", "The note on the bed", "Press A at the paper on the bed."),
            battle(
                "M1_houseA_2F", "EXINN", "Cipher Peon Exinn",
                "The secretary was a trap. SEVIPER, GOLBAT, MIGHTYENA and a Shadow SNORUNT, level 20 to 22.",
                {.comes = true}
            ),
            go("M1_houseA_2F", "M1_houseA_1F", "Down the stairs."),
            battle(
                "M1_houseA_1F", "GONRAG", "Cipher Peon Gonrag",
                "He waits at the foot of the stairs. MURKROW, ARIADOS and a Shadow PINECO, level 20 to 22.",
                {.comes = true}
            ),
            go("M1_houseA_1F", "M1_out", "Out of the door at the bottom."),
            save("M1_out", "Save outside."),
        }},
        {"C6_03_PRE_GYM", "Three men of Cipher in the Pre Gym", {
            go("M1_out", "M1_houseB_1F", "The house at the top right, right of the Pre Gym."),
            heal("M1_houseB_1F", "The beds."),
            go("M1_houseB_1F", "M1_out", "Out of the door at the bottom."),
            battle(
                "M1_out", "JUSTY", "Six false Justys",
                "Six men that look like JUSTY walk around: they are the Hexagon Brothers, level 18 to 21. Good for some more levels.",
                {.optional = true}
            ),
            go("M1_out", "M1_gym_1F", "The big round building in the middle of the town."),
            battle(
                "M1_gym_1F", "ELOIN", "Cipher Peon Eloin",
                "Three people stand inside; talk to them one after the other. KIRLIA, LINOONE and a Shadow NATU, level 20 to 22.",
                {.unsure = true}
            ),
            battle(
                "M1_gym_1F", "FASIN", "Cipher Peon Fasin",
                "REMORAID, GOLBAT and a Shadow ROSELIA, level 22.",
                {.unsure = true}
            ),
            battle(
                "M1_gym_1F", "FOSTIN", "Cipher Peon Fostin",
                "KADABRA, SNEASEL, MISDREAVUS and a Shadow MEOWTH, level 22. After all three you hear about the stadium.",
                {.unsure = true}
            ),
            go("M1_gym_1F", "M1_out", "Out of the door at the bottom."),
            go("M1_out", "M1_houseB_1F", "The house at the top right."),
            heal("M1_houseB_1F", "The beds."),
            go("M1_houseB_1F", "M1_out", "Out of the door at the bottom."),
            save("M1_out", "Save outside: Greck, two peons and SNATTLE follow."),
        }},
        {"C6_04_STADIUM", "The stadium and Cipher Admin Snattle", {
            train(
                "M1_out", 27,
                "Battle the people in the town who talk strangely, or go to the Pyrite Colosseum. SNATTLE has Pok\xC3\xA9mon up to level 28.",
                {.optional = true}
            ),
            battle(
                "M1_out", "GRECK", "Cipher Commander Greck",
                "Walk around the Pre Gym and up the wide stairs to the stadium. TORKOAL, NUZLEAF and a Shadow SWINUB, level 22 and 23.",
                {.comes = true}
            ),
            go("M1_out", "M1_stadium_1F", "In by the doors at the top of the stairs."),
            go("M1_stadium_1F", "M1_water_colo_field", "One of the two doors at the back leads out to the battle floor; either will do."),
            battle(
                "M1_water_colo_field", "EZIN", "Cipher Peon Ezin",
                "On the ring around the floor. PELIPPER, ELECTRIKE and a Shadow SPEAROW, level 22 and 23.",
                {.comes = true}
            ),
            battle(
                "M1_water_colo_field", "FALTLY", "Cipher Peon Faltly",
                "On the other side of the ring. CHIMECHO, STANTLER and a Shadow GRIMER, level 23.",
                {.comes = true, .unsure = true}
            ),
            by_hand(
                "M1_water_colo_field", "Potions before Snattle",
                "Heal the first two Pok\xC3\xA9mon from the bag, or walk back to the beds. Then save.",
                {.optional = true}
            ),
            save("M1_water_colo_field", "Save on the ring."),
            battle(
                "M1_water_colo_field", "EGROG", "Cipher Commander Egrog",
                "Walk to the middle of the floor. HOOTHOOT, GRAVELER, GULPIN and a Shadow SEEL, level 23 to 26.",
                {.comes = true}
            ),
            battle(
                "M1_water_colo_field", "SNATTLE", "Cipher Admin Snattle",
                "He stands behind Egrog; talk to him if he does not begin. LANTURN, QUAGSIRE, CASTFORM, METANG and a Shadow LUNATONE, level 25 to 28. "
                "Electric moves do nothing to QUAGSIRE.",
                {.comes = true}
            ),
            use(
                "M1_water_colo_field", "ELEVATOR KEY", "The Elevator Key",
                "SNATTLE drops it; it lies on the floor in the middle.",
                {.words = {"ELEVATOR KEY"}}
            ),
            save("M1_water_colo_field", "Save here."),
        }},
        {"C6_05_FREE", "The people of Phenac are free", {
            go("M1_water_colo_field", "M1_stadium_1F", "Out at the bottom of the ring."),
            go("M1_stadium_1F", "M1_out", "Out of the doors at the bottom."),
            go("M1_out", "M1_gym_1F", "Down the stairs and into the round Pre Gym."),
            go("M1_gym_1F", "M1_gym_B1", "Stand in the middle of the battle floor and press A: the Elevator Key starts the lift."),
            talk(
                "M1_gym_B1", "JUSTY", "Justy and the others",
                "Everyone is here. Talk to JUSTY if he does not talk by himself.",
                {.words = {"CIPHER"}, .unsure = true}
            ),
            go(
                "M1_gym_B1", "M1_gym_1F",
                "Back with the lift, or the game brings you up by itself.",
                {.unsure = true}
            ),
            go("M1_gym_1F", "M1_out", "Out of the door at the bottom."),
            go("M1_out", "M1_houseA_1F", "The mayor's house, left of the Pre Gym.", {.optional = true}),
            talk(
                "M1_houseA_1F", "MAYOR", "The mayor's thanks",
                "Talk to the mayor for the EXP. SHARE.",
                {.words = {"EXP"}, .optional = true}
            ),
            go("M1_houseA_1F", "M1_out", "Out of the door at the bottom.", {.optional = true}),
            go("M1_out", "M1_pc_1F", "The Pok\xC3\xA9mon Center is open now. It has the red sign, on the lower part of the town.", {.unsure = true}),
            heal("M1_pc_1F", "The nurse at the counter."),
            go("M1_pc_1F", "M1_out", "Out of the door at the bottom."),
            save("M1_out", "Save outside."),
        }},
    }};
}


//  ---------------------------------------------------------------- chapter 7
//  BONSLY, a better scooter from Dr. Kaminko's house, and the ship in the sand.
OrreStoryChapter chapter_7(){
    return {7, "The scooter and the S.S. Libra", {
        {"C7_01_BONSLY", "Nett and the lost Bonsly", {
            by_hand(
                "M1_out", "The scooter sinks in the sand",
                "If the map shows the S.S. Libra, choose it once: the scooter sinks in the sand and you turn back. "
                "Then an e-mail from NETT asks you to come to Pyrite Town. If the e-mail came already, skip this.",
                {.unsure = true}
            ),
            travel("M1_out", "PYRITE", "Choose Pyrite Town."),
            go("M2_out", "M2_building_1F", "Up through the town, over the bridge on the right, to the tall ONBS building."),
            go("M2_building_1F", "M2_building_2F", "Up past the desk, then right along the back wall to the lift."),
            go("M2_building_2F", "M2_building_3F", "Left along the back wall to the other lift."),
            heal("M2_building_3F", "The yellow healing machine at the back wall."),
            go("M2_building_3F", "M2_out", "Right along the back wall and up the stairs to the roof.", {.unsure = true}),
            go("M2_out", "M2_building_4F", "Into the office on the roof.", {.unsure = true}),
            talk(
                "M2_building_4F", "NETT", "The lost Bonsly",
                "An old man and his granddaughter lost their BONSLY. NETT says that Gateon Port can make the scooter better.",
                {.words = {"BONSLY", "GATEON"}}
            ),
            go("M2_building_4F", "M2_out", "Out of the door at the bottom, onto the roof.", {.unsure = true}),
            go("M2_out", "M2_building_3F", "Down the stairs.", {.unsure = true}),
            go("M2_building_3F", "M2_building_2F", "The lift at the left end."),
            go("M2_building_2F", "M2_building_1F", "Right along the back wall to the other lift."),
            go("M2_building_1F", "M2_out", "Left along the back wall, past the desk and out at the bottom left."),
            save("M2_out", "Save in front of the building."),
        }},
        {"C7_02_CHOBIN", "Makan is at Dr. Kaminko's house", {
            travel("M2_out", "GATEON", "Down through the town and out, and choose Gateon Port."),
            go("M6_out", "M6_junk_1F", "The Parts Shop at the left end of the quay."),
            talk(
                "M6_junk_1F", "PERR", "Makan is away",
                "The shopkeeper MAKAN is working for Dr. Kaminko.",
                {.words = {"KAMINKO"}}
            ),
            go("M6_junk_1F", "M6_out", "Out of the door at the bottom."),
            travel("M6_out", "KAMINKO", "Down the slope, and choose Dr. Kaminko's house."),
            save("S3_out", "Save at the way in: CHOBIN battles twice."),
            battle(
                "S3_out", "CHOBIN", "Chobin once more",
                "Walk up to the front door. SUNKERN and GYARADOS.",
                {.comes = true}
            ),
            battle(
                "S3_out", "CHOBIN", "Chobin and Robo Groudon",
                "He comes back in a machine. SUNFLORA, GYARADOS, HOPPIP and TROPIUS, about level 26.",
                {.comes = true}
            ),
            go("S3_out", "S3_labo_1F", "In by the front door."),
            talk(
                "S3_labo_1F", "KAMINKO", "Dr. Kaminko",
                "He is in the study on the left. He says that you may go down to MAKAN.",
                {.words = {"MAKAN"}}
            ),
            go(
                "S3_labo_1F", "S3_labo_1F_EH",
                "The door that was locked before is open now. Try the one in the study first, then the one on the right side of the middle room.",
                {.unsure = true}
            ),
            go("S3_labo_1F_EH", "S3_labo_B1low", "Walk around the big machine to the lift behind it, and go down.", {.unsure = true}),
            talk(
                "S3_labo_B1low", "MAKAN", "Makan at the Robo Kyogre",
                "He works at the big blue machine. He goes back to Gateon Port with you.",
                {.words = {"SCOOTER"}}
            ),
            ends_in("S3_labo_B1low", "M6_out", "Back to Gateon Port", "The game takes you to Gateon Port by itself.", {.unsure = true}),
            talk(
                "M6_out", "MAKAN", "The scooter can hover",
                "Read on. If MAKAN is not there, talk to him in the Parts Shop on the left. Now the scooter can go over soft sand.",
                {.words = {"SCOOTER"}, .unsure = true}
            ),
            go("M6_out", "M6_pc_1F", "The Pok\xC3\xA9mon Center on the right side, with the red roof."),
            heal("M6_pc_1F", "The nurse at the counter."),
            go("M6_pc_1F", "M6_out", "Out of the door at the bottom."),
            save("M6_out", "Save on the quay."),
        }},
        {"C7_03_DECK", "Into the ship and up to the deck", {
            travel("M6_out", "LIBRA", "Down the slope, and choose the S.S. Libra in the desert."),
            go("D3_out", "D3_ship_B2_1", "Walk along the ship to the right, to the hole in its side."),
            puzzle(
                "D3_ship_B2_1", "The crate of the first hold",
                "Stand below the crate in the lower lane and push it up one time, so that it fills the gap in the walkway.",
                "up 1"
            ),
            go(
                "D3_ship_B2_1", "D3_ship_B1_1",
                "Climb the stairs at the bottom left, walk right over the crate to the far right, and up along the right side. "
                "Down the stairs at the top, left, and up the big stairs."
            ),
            go("D3_ship_B1_1", "D3_ship_deck", "Follow the passage to the next stairs and go up into the daylight."),
            battle(
                "D3_ship_deck", "SMARTON", "Cipher Commander Smarton",
                "GORIGAN leaves and tells him to stop you. HUNTAIL, CACNEA, TEDDIURSA and KOFFING, level 27.",
                {.comes = true}
            ),
            go("D3_ship_deck", "D3_ship_cabine", "Through the door at the top of the deck."),
            go("D3_ship_cabine", "D3_ship_bridge", "Up the stairs on the right."),
            talk(
                "D3_ship_bridge", "TRAVELER", "The man on the bridge",
                "Talk to the man. He heard noises below in the ship.",
                {.unsure = true}
            ),
            heal("D3_ship_bridge", "Press A at the bed and rest."),
            save("D3_ship_bridge", "Save here: the crates are back in their places each time you come into a hold."),
        }},
        {"C7_04_HOLDS", "Three holds with crates, and Bonsly", {
            go("D3_ship_bridge", "D3_ship_cabine", "Down the stairs."),
            go("D3_ship_cabine", "D3_ship_B1_2", "Down the stairs at the top left."),
            go(
                "D3_ship_B1_2", "D3_ship_B2_2",
                "Follow the ledge left and then down to the stairs at the bottom, and go down."
            ),
            puzzle(
                "D3_ship_B2_2", "The crate of the second hold",
                "Walk into the lane in the middle and push the crate up one time.",
                "up 1"
            ),
            go(
                "D3_ship_B2_2", "D3_ship_B2_3",
                "Climb the stairs on the left, walk right along the middle row over the crate, up the right side, and left along the back. "
                "The door is in the middle of the back wall."
            ),
            puzzle(
                "D3_ship_B2_3", "The left crate of the third hold: up",
                "From the door go right and down the stairs into the lower floor. Stand below the left crate and push it up one time.",
                "up 1",
                {.unsure = true}
            ),
            puzzle(
                "D3_ship_B2_3", "The left crate of the third hold: right",
                "Go back up the stairs on the right, left over the right-hand crate onto the platform in the middle, and drop down behind it. "
                "Walk around the platform until you stand left of the same crate, and push it right one time.",
                "right 1",
                {.unsure = true}
            ),
            go(
                "D3_ship_B2_3", "D3_ship_B1_3",
                "Leave the lower floor on the left, go back over the right-hand crate to the platform, then up over the crate you pushed, and up the stairs.",
                {.unsure = true}
            ),
            step_on(
                "D3_ship_B1_3", "Bonsly",
                "Do not run: tilt the stick a little and walk slowly to BONSLY. An e-mail comes and it runs away. That is how it should go.",
                {.words = {"BONSLY"}}
            ),
            use(
                "D3_ship_B1_3", "item", "Leftovers and a Luxury Ball",
                "Two boxes in the same room. Give the LEFTOVERS to the first Pok\xC3\xA9mon.",
                {.words = {"LEFTOVERS"}, .optional = true}
            ),
            save("D3_ship_B1_3", "Save here."),
        }},
        {"C7_05_STOLEN", "The way out, and the Snag Machine is stolen", {
            go(
                "D3_ship_B1_3", "D3_ship_B2_3",
                "Down the stairs you came from. If a crate stands at its old place again, you can drop from the walkway on this side.",
                {.unsure = true}
            ),
            go("D3_ship_B2_3", "D3_ship_B2_2", "Back to the door at the bottom.", {.unsure = true}),
            go("D3_ship_B2_2", "D3_ship_B1_2", "Back along the right side and over the middle row to the stairs at the bottom.", {.unsure = true}),
            go("D3_ship_B1_2", "D3_ship_cabine", "Follow the ledge up and right, and take the stairs up."),
            go("D3_ship_cabine", "D3_ship_deck", "Out of the door at the bottom."),
            go("D3_ship_deck", "D3_ship_B1_1", "Down the stairs in the deck."),
            go("D3_ship_B1_1", "D3_ship_B2_1", "Down the next stairs."),
            go(
                "D3_ship_B2_1", "D3_out",
                "Down the big stairs, right, and out through the hole. If the crate is in the way, go around by the walkway.",
                {.unsure = true}
            ),
            step_on(
                "D3_out", "Wakin's Gloom",
                "Walk toward the scooter. A man of Team Snagem has his GLOOM put you to sleep, and takes the Snag Machine.",
                {.words = {"SNAG"}}
            ),
            ends_in("D3_out", "D3_ship_bridge", "Asleep", "The game takes you to the bed on the bridge by itself."),
            talk(
                "D3_ship_bridge", "TRAVELER", "The man who found you",
                "Read to the end and talk to him. He tells about a strange place to the north, and that puts it on the map.",
                {.unsure = true}
            ),
            heal("D3_ship_bridge", "The bed."),
            go("D3_ship_bridge", "D3_ship_cabine", "Down the stairs."),
            go("D3_ship_cabine", "D3_ship_deck", "Out of the door at the bottom."),
            go("D3_ship_deck", "D3_ship_B1_1", "Down the stairs in the deck."),
            go("D3_ship_B1_1", "D3_ship_B2_1", "Down the next stairs."),
            go("D3_ship_B2_1", "D3_out", "Down the big stairs, right, and out through the hole."),
            save("D3_out", "Save at the scooter."),
        }},
    }};
}


//  ---------------------------------------------------------------- chapter 8
//  No balls can snag now. HORDEL, MIROR B. and the hideout of Team Snagem.
OrreStoryChapter chapter_8(){
    return {8, "Outskirt Stand and Team Snagem", {
        {"C8_01_PRE_GYM", "Justy's Pre Gym for more levels", {
            travel("D3_out", "PHENAC", "Leave the ship and choose Phenac City."),
            go("M1_out", "M1_pc_1F", "The Pok\xC3\xA9mon Center.", {.unsure = true}),
            heal("M1_pc_1F", "The nurse at the counter."),
            go("M1_pc_1F", "M1_out", "Out of the door at the bottom."),
            save("M1_out", "Save outside."),
            go("M1_out", "M1_gym_1F", "The round building in the middle of the town.", {.optional = true}),
            battle(
                "M1_gym_1F", "JUSTY", "Justy and his students",
                "First QUELOR, TESLOR, NOPEL and KALUS, level 21 to 24, then JUSTY: SANDSLASH, CACNEA, GLIGAR and NOSEPASS, level 29. He gives a TM.",
                {.optional = true}
            ),
            go("M1_gym_1F", "M1_out", "Out of the door at the bottom.", {.optional = true}),
            train(
                "M1_out", 31,
                "Go to Mt. Battle and fight areas 1 to 3, or to the Pyrite Colosseum. GONZAP has Pok\xC3\xA9mon up to level 32.",
                {.optional = true}
            ),
            save("M1_out", "Save outside."),
        }},
        {"C8_02_STRANGE_PLACE", "Zook guards the strange place in the north", {
            travel(
                "M1_out", "KEY LAIR",
                "Choose the new place in the north of the map. It may have no name yet.",
                {.unsure = true}
            ),
            battle(
                "D5_out", "ZOOK", "Zook",
                "Walk up to the big building. ZOOK stops you: DODUO, CARVANHA, SEVIPER and RELICANTH at level 26, and a Shadow ZANGOOSE, level 28. "
                "You cannot snag it now, just beat it.",
                {.comes = true}
            ),
            watch(
                "D5_out", "Too many guards",
                "Guards close the way in, and an e-mail from SECC asks you to come to ONBS.",
                {.words = {"SECC", "ONBS"}}
            ),
            save("D5_out", "Save outside."),
        }},
        {"C8_03_SECC", "Secc knows a man who fled from Cipher", {
            travel("D5_out", "PYRITE", "Leave and choose Pyrite Town."),
            go("M2_out", "M2_building_1F", "Up through the town, over the bridge on the right, to the tall ONBS building."),
            go("M2_building_1F", "M2_building_2F", "Up past the desk, then right along the back wall to the lift."),
            talk(
                "M2_building_2F", "SECC", "Secc",
                "His office is right below the lift, on the right side. He tells about HORDEL at the Outskirt Stand.",
                {.words = {"HORDEL", "OUTSKIRT"}}
            ),
            go("M2_building_2F", "M2_building_1F", "The lift you came with, at the right."),
            go("M2_building_1F", "M2_out", "Left along the back wall, past the desk and out at the bottom left."),
            go("M2_out", "M2_enter_1F", "The big dome left of the bridge: the entrance hall of the colosseum."),
            heal("M2_enter_1F", "The yellow healing machine."),
            go("M2_enter_1F", "M2_out", "Out at the bottom."),
            by_hand(
                "M2_out", "A free place in the party",
                "Keep one of the six places free: a Shadow TOGEPI comes at the next stop. If the party is full, put one Pok\xC3\xA9mon away at the red PC in the colosseum's hall."
            ),
            save("M2_out", "Save outside."),
        }},
        {"C8_04_HORDEL", "Miror B. and Hordel at the Outskirt Stand", {
            travel("M2_out", "OUTSKIRT", "Down through the town and out, and choose the Outskirt Stand."),
            battle(
                "S1_out", "MIROR B", "Miror B. again",
                "Walk toward the old locomotive. Three LOMBRE, LUDICOLO and NOSEPASS, about level 26.",
                {.comes = true}
            ),
            go("S1_out", "S1_shop_1F", "Up the steps into the locomotive."),
            talk(
                "S1_shop_1F", "HORDEL", "Hordel and Togepi",
                "He sits at the left end of the counter. Say YES and take his Shadow TOGEPI. An e-mail from SECC comes, "
                "and HORDEL marks the Snagem Hideout on the map.",
                {.words = {"TOGEPI", "SNAGEM"}, .answers = {{"TOGEPI", "YES"}}}
            ),
            buy(
                "S1_shop_1F", "BARTENDER", "Hyper Potions and Revives",
                "Talk to the man behind the counter. For the hideout: Hyper Potions first.",
                {{"HYPER POTION", 6}, {"REVIVE", 3}, {"FULL HEAL", 2}},
                {.unsure = true}
            ),
            go("S1_shop_1F", "S1_out", "Out of the door."),
            battle(
                "S1_out", "WILLIE", "Rider Willie",
                "The man at the motorcycle. Two ZIGZAGOON and two LINOONE, level 24 and 26.",
                {.optional = true, .unsure = true}
            ),
            save("S1_out", "Save outside."),
        }},
        {"C8_05_HIDEOUT", "Into the Snagem Hideout", {
            travel("S1_out", "SNAGEM", "Leave and choose the Snagem Hideout."),
            go("S2_out_2", "S2_building_1F_2", "Walk up over the stairs to the big door at the top."),
            battle(
                "S2_building_1F_2", "AGREV", "Team Snagem's Agrev",
                "He stops you in the entrance. MURKROW, ODDISH, GOLBAT and ABSOL, level 26 and 27.",
                {.comes = true}
            ),
            heal("S2_building_1F_2", "The yellow healing machine is on the right side of the entrance hall."),
            go("S2_building_1F_2", "S2_building_2F_2", "Up the stairs at the top left."),
            battle(
                "S2_building_2F_2", "JEDO", "Team Snagem's Jedo",
                "On the landing after the stairs. KOFFING, ODDISH, DUSTOX and QWILFISH, level 25 and 26. He gives 2 Hyper Potions.",
                {.comes = true}
            ),
            go(
                "S2_building_2F_2", "S2_building_1F_2",
                "Through the door on the right, on to the stairs at the right end, and down."
            ),
            use(
                "S2_building_1F_2", "item", "TM29 Psychic",
                "A box in the hall at the bottom of these stairs. Good for GARDEVOIR.",
                {.words = {"TM29"}, .optional = true}
            ),
            battle(
                "S2_building_1F_2", "BIDEN", "Team Snagem's Biden",
                "Walk down to the bottom end of the hall. ODDISH, CROBAT, TORKOAL and BELLOSSOM, level 26 and 27.",
                {.comes = true, .unsure = true}
            ),
            save("S2_building_1F_2", "Save in front of the stairs. Heal from the bag: two battles in a row follow."),
        }},
        {"C8_06_GONZAP", "Wakin and Gonzap", {
            go("S2_building_1F_2", "S2_building_2F_2", "Up the stairs at the bottom end of the hall."),
            battle(
                "S2_building_2F_2", "WAKIN", "Team Snagem's Wakin",
                "He stands in GONZAP's office. Two GLOOM, MANTINE, FORRETRESS and GRUMPIG, level 28 to 32.",
                {.comes = true}
            ),
            battle(
                "S2_building_2F_2", "GONZAP", "Gonzap, the boss of Team Snagem",
                "ELECTRODE, NUZLEAF, VILEPLUME, WHISCASH and SKARMORY, level 30 to 32. Electric moves for SKARMORY, fire for the two plants.",
                {.comes = true}
            ),
            watch(
                "S2_building_2F_2", "The Snag Machine is back",
                "GONZAP gives back the Snag Machine. Talk to him if he does not do it by himself.",
                {.words = {"SNAG MACHINE"}}
            ),
            go("S2_building_2F_2", "S2_building_1F_2", "Back down the same stairs."),
            go("S2_building_1F_2", "S2_building_2F_2", "Up along the hall and up the stairs at the top."),
            go("S2_building_2F_2", "S2_building_1F_2", "Left through the door to the landing, and down the stairs."),
            heal("S2_building_1F_2", "The yellow healing machine in the entrance hall."),
            go("S2_building_1F_2", "S2_out_2", "Out of the big door at the bottom."),
            save("S2_out_2", "Save outside."),
        }},
    }};
}


//  ---------------------------------------------------------------- chapter 9
//  The factory where Cipher makes Shadow Pokemon: up to the roof and GORIGAN.
OrreStoryChapter chapter_9(){
    return {9, "The Cipher Key Lair", {
        {"C9_01_ZANGOOSE", "Balls, and Zook's Shadow Zangoose", {
            travel("S2_out_2", "OUTSKIRT", "Down the stairs and out, and choose the Outskirt Stand."),
            go("S1_out", "S1_shop_1F", "Up the steps into the locomotive."),
            buy(
                "S1_shop_1F", "BARTENDER", "Ultra Balls and Hyper Potions",
                "As much as the money allows. The Key Lair has a healing machine on the second floor.",
                {{"ULTRA BALL", 5}, {"HYPER POTION", 5}},
                {.unsure = true}
            ),
            go("S1_shop_1F", "S1_out", "Out of the door."),
            travel("S1_out", "KEY LAIR", "Choose the Cipher Key Lair in the north. It may still have no name.", {.unsure = true}),
            save("D5_out", "Save before you walk up."),
            battle(
                "D5_out", "ZOOK", "Zook and the Shadow Zangoose",
                "He stops you again with the same party. Now snag ZANGOOSE, level 28: it is strong for the rest of the game.",
                {.comes = true, .snag = {"ZANGOOSE"}}
            ),
            watch("D5_out", "Team Snagem helps", "They put the guards to sleep. Read until you can walk."),
            save("D5_out", "Save outside."),
        }},
        {"C9_02_FIRST_FLOORS", "The first floor and the healing machine", {
            go("D5_out", "D5_factory_1F", "Up the wide stairs and in."),
            battle(
                "D5_factory_1F", "GREZLE", "Cipher Peon Grezle",
                "Take the way to the right. MINUN, BEAUTIFLY, LEDIAN and ILLUMISE, level 28 to 31.",
                {.comes = true, .unsure = true}
            ),
            battle(
                "D5_factory_1F", "HUMAH", "Cipher Peon Humah",
                "Go on up along the right side. SEVIPER, MURKROW and the Shadow PARAS and GROWLITHE, level 28 and 29: leave them, beat them.",
                {.comes = true, .unsure = true}
            ),
            go("D5_factory_1F", "D5_factory_2F", "Up the stairs at the top right."),
            heal("D5_factory_2F", "The yellow healing machine stands near the top of the stairs."),
            save("D5_factory_2F", "Save here."),
        }},
        {"C9_03_THUNDERBOLT", "TM24 Thunderbolt in the basement", {
            go("D5_factory_2F", "D5_factory_1F", "Back down the stairs.", {.optional = true}),
            battle(
                "D5_factory_1F", "IBSOL", "Cipher Peon Ibsol",
                "Go back to the entrance and take the way to the left. PLUSLE, DUSTOX, XATU and VOLBEAT, level 30 and 31.",
                {.comes = true, .optional = true, .unsure = true}
            ),
            go("D5_factory_1F", "D5_factory_B1", "Down the stairs at the top left.", {.optional = true}),
            battle(
                "D5_factory_B1", "KOLLO", "Cipher Peon Kollo",
                "CLAMPERL, OCTILLERY, LANTURN and RELICANTH, level 31 and 32.",
                {.comes = true, .optional = true, .unsure = true}
            ),
            use(
                "D5_factory_B1", "item", "TM24 Thunderbolt",
                "The box is between the crates in the lower part of the basement.",
                {.words = {"TM24"}, .optional = true}
            ),
            by_hand(
                "D5_factory_B1", "Teach Thunderbolt to Jolteon",
                "Open the bag, choose TM24 and then JOLTEON, and let it forget its weakest move.",
                {.optional = true}
            ),
            go("D5_factory_B1", "D5_factory_1F", "Back up the stairs.", {.optional = true}),
            go("D5_factory_1F", "D5_factory_2F", "Past the entrance to the right side and up the stairs at the top right.", {.optional = true}),
            heal("D5_factory_2F", "The yellow healing machine."),
            save("D5_factory_2F", "Save here."),
        }},
        {"C9_04_CRATES", "The crates, and the moon and the sun door", {
            puzzle(
                "D5_factory_2F", "The crate in the corner",
                "From the healing machine go down the corridor on the right. A crate blocks the corner at the bottom: push it down one time.",
                "down 1"
            ),
            battle(
                "D5_factory_2F", "GOROG", "Cipher Commander Gorog",
                "Go left along the corridor at the bottom. RHYHORN, SWALOT, GOLBAT, SHARPEDO and a Shadow SHELLDER, level 29 and 30.",
                {.comes = true}
            ),
            go("D5_factory_2F", "D5_factory_3F", "Up the stairs in the room in the middle."),
            puzzle(
                "D5_factory_3F", "The left crate onto the moon",
                "Go to the crate in the corridor on the left and push it up four times, onto the plate with the moon. The moon door opens.",
                "up 4"
            ),
            puzzle(
                "D5_factory_3F", "The right crate onto the sun",
                "Go through the moon door at the top of the left corridor and right along the top. "
                "Stand above the crate at the top right and push it down six times, onto the plate with the sun. The sun door opens.",
                "down 6"
            ),
            battle(
                "D5_factory_3F", "LOK", "Cipher Peon Lok",
                "Go through the sun door to the stairs at the bottom. FURRET, TOGETIC and the Shadow BEEDRILL and PIDGEOTTO, level 30 and 31.",
                {.comes = true}
            ),
            go("D5_factory_3F", "D5_factory_4F", "Up the stairs at the bottom."),
            save("D5_factory_4F", "Save at the top of the stairs. Heal from the bag."),
        }},
        {"C9_05_SYSTEM_LEVER", "The System Lever on the fourth floor", {
            battle(
                "D5_factory_4F", "KLETO", "Cipher R&D Kleto",
                "Go into the hall on the left. ABSOL, SMEARGLE, AMPHAROS, TENTACRUEL and DONPHAN, level 30 and 31.",
                {.comes = true, .unsure = true}
            ),
            battle(
                "D5_factory_4F", "FLIPIS", "Cipher Peon Flipis",
                "Further up on the left side. CHIMECHO, KECLEON, NOCTOWL and MIGHTYENA, level 29 to 31.",
                {.comes = true}
            ),
            battle(
                "D5_factory_4F", "TARG", "Cipher Peon Targ",
                "Go right along the top. NINETALES, JUMPLUFF, AZUMARILL and the Shadow TANGELA and BUTTERFREE, level 30 to 32.",
                {.comes = true, .unsure = true}
            ),
            battle(
                "D5_factory_4F", "SNIDLE", "Cipher R&D Snidle",
                "Go down into the room on the right. He comes when you reach the table. SHEDINJA, WOBBUFFET and more, with a Shadow MAGNETON, about level 31.",
                {.comes = true}
            ),
            use(
                "D5_factory_4F", "SYSTEM LEVER", "The System Lever",
                "It lies on the lower table in the room on the right.",
                {.words = {"SYSTEM LEVER"}}
            ),
            by_hand(
                "D5_factory_4F", "Heal before the roof",
                "Use Hyper Potions, or walk back to the healing machine on the second floor. The two doors stay open.",
                {.optional = true, .unsure = true}
            ),
            save("D5_factory_4F", "Save here."),
        }},
        {"C9_06_ROOF", "The control panel on the roof", {
            go("D5_factory_4F", "D5_factory_top", "Up the stairs at the top right."),
            use(
                "D5_factory_top", "item", "TM26 Earthquake",
                "The box is at the top right of the roof.",
                {.words = {"TM26"}, .optional = true}
            ),
            battle(
                "D5_factory_top", "ANGIC", "Cipher Peon Angic",
                "Stands in front of the stairs to the platform in the middle. Two of the party are the Shadow VENOMOTH and WEEPINBELL: leave them, beat them."
            ),
            battle(
                "D5_factory_top", "ACROD", "Cipher R&D Acrod",
                "He is at the control panel on the platform. Beat him to reach the panel."
            ),
            use(
                "D5_factory_top", "CONTROL PANEL", "Turn the voltage up",
                "Press A at the panel, use the System Lever, and choose to raise the voltage. The big machine breaks down.",
                {.words = {"VOLTAGE"}, .answers = {{"LEVER", "YES"}, {"VOLTAGE", "RAISE"}}, .unsure = true}
            ),
            battle(
                "D5_factory_top", "SMARTON", "Cipher Commander Smarton",
                "He stops you when you walk down from the platform. One of the party is a Shadow ARBOK.",
                {.comes = true}
            ),
            by_hand("D5_factory_top", "Heal before Gorigan", "Hyper Potions for the first two Pok\xC3\xA9mon.", {.optional = true}),
            save("D5_factory_top", "Save on the roof."),
        }},
        {"C9_07_GORIGAN", "Gorigan, and who Mr. Verich really is", {
            go("D5_factory_top", "D5_factory_hat", "The door at the bottom left of the roof opens now."),
            battle(
                "D5_factory_hat", "GORIGAN", "Cipher Admin Gorigan",
                "LAIRON, SEALEO, SLOWKING, URSARING and the Shadow PRIMEAPE and HYPNO, up to level 34.",
                {.comes = true}
            ),
            use(
                "D5_factory_hat", "OUTPUT LIST", "The Output List",
                "It lies on the desk. Then Mr. Verich talks from the big screen: he is GREEVIL, the head of Cipher.",
                {.words = {"LIST"}, .unsure = true}
            ),
            go("D5_factory_hat", "D5_factory_top", "Out of the door."),
            go("D5_factory_top", "D5_factory_4F", "Down the stairs at the top right."),
            go("D5_factory_4F", "D5_factory_3F", "Left along the top, down the left side, and down the stairs at the bottom."),
            go("D5_factory_3F", "D5_factory_2F", "Back the way you came, down the stairs in the middle room.", {.unsure = true}),
            go(
                "D5_factory_2F", "D5_factory_1F",
                "Right along the bottom corridor. If the crate is back in the corner, push it right one time. Heal at the machine and go down.",
                {.unsure = true}
            ),
            go("D5_factory_1F", "D5_out", "Down along the right side to the entrance and out."),
            save("D5_out", "Save outside."),
        }},
    }};
}


//  --------------------------------------------------------------- chapter 10
//  Robo Kyogre, the Master Ball, and levels for the island.
OrreStoryChapter chapter_10(){
    return {10, "Ready for Citadark Isle", {
        {"C10_01_MASTER_BALL", "Robo Kyogre and the Master Ball", {
            travel("D5_out", "GATEON", "Leave and choose Gateon Port."),
            go("M6_out", "M6_junk_1F", "The Parts Shop at the left end of the quay."),
            talk(
                "M6_junk_1F", "MAKAN", "Makan and Robo Kyogre",
                "He made Robo Kyogre ready for the sea. It waits at the harbour.",
                {.words = {"KYOGRE"}, .unsure = true}
            ),
            go("M6_junk_1F", "M6_out", "Out of the door at the bottom."),
            travel("M6_out", "HQ LAB", "Down the slope, and choose the Pok\xC3\xA9mon HQ Lab."),
            go("M5_out", "M5_labo_1F", "Up the path and in by the front door."),
            talk(
                "M5_labo_1F", "KRANE", "Professor Krane's present",
                "He is in the room on the left. Talk to him: stairs to the basement open there.",
                {.words = {"MASTER"}, .unsure = true}
            ),
            go("M5_labo_1F", "M5_labo_B1", "Down the new stairs in the room on the left.", {.unsure = true}),
            use(
                "M5_labo_B1", "MASTER BALL", "The Master Ball",
                "Open the red box. Keep the Master Ball for LUGIA at the end.",
                {.words = {"MASTER BALL"}}
            ),
            go("M5_labo_B1", "M5_labo_1F", "Back up the stairs.", {.unsure = true}),
            heal("M5_labo_1F", "The yellow healing machine in the room on the right."),
            go("M5_labo_1F", "M5_out", "Out of the front door at the bottom."),
            save("M5_out", "Save outside."),
        }},
        {"C10_02_TRAIN", "Purify, and train on Mt. Battle", {
            by_hand(
                "M5_out", "Purify what is ready",
                "Look at the Shadow Pok\xC3\xA9mon in the party. One with a nearly empty heart becomes normal in the Purify Chamber of the lab "
                "or at the Relic Stone; only then it learns its own moves again and evolves. The story does not ask for it.",
                {.optional = true}
            ),
            travel("M5_out", "MT. BATTLE", "Choose Mt. Battle."),
            go("D2_out", "D2_pc_1F", "Up the stairs and in by the big doors."),
            train(
                "D2_pc_1F", 42,
                "Talk to the lady at the counter and fight one area after the other; after every battle the party is healed. "
                "The island has trainers from level 33 up to 50, and no shop."
            ),
            heal("D2_pc_1F", "The nurse at the counter."),
            go("D2_pc_1F", "D2_out", "Out of the big doors at the bottom."),
            save("D2_out", "Save outside."),
        }},
        {"C10_03_SHOPPING", "Hyper Potions, Revives and Ultra Balls", {
            travel("D2_out", "OUTSKIRT", "Choose the Outskirt Stand."),
            go("S1_out", "S1_shop_1F", "Up the steps into the locomotive."),
            buy(
                "S1_shop_1F", "BARTENDER", "For the whole island",
                "The last shop. Hyper Potions first, then Revives, then balls for SNORLAX and SALAMENCE.",
                {{"HYPER POTION", 15}, {"REVIVE", 8}, {"FULL HEAL", 5}, {"ULTRA BALL", 15}},
                {.unsure = true}
            ),
            go("S1_shop_1F", "S1_out", "Out of the door."),
            travel("S1_out", "GATEON", "Choose Gateon Port."),
            go("M6_out", "M6_pc_1F", "The Pok\xC3\xA9mon Center on the right side."),
            heal("M6_pc_1F", "The nurse at the counter."),
            by_hand(
                "M6_pc_1F", "The party for the island",
                "At the red PC leave one of the six places free: a snagged SALAMENCE and LUGIA then join the party and can fight GREEVIL.",
                {.optional = true}
            ),
            go("M6_pc_1F", "M6_out", "Out of the door at the bottom."),
            save("M6_out", "Save on the quay."),
        }},
    }};
}


//  --------------------------------------------------------------- chapter 11
//  Citadark Isle, the lower half: LOVRINA, the lava blocks, up to the third floor.
OrreStoryChapter chapter_11(){
    return {11, "Citadark Isle: the lower floors", {
        {"C11_01_LANDING", "The beach and the way in", {
            go(
                "M6_out", "D6_out_foot",
                "Walk to Robo Kyogre at the water, press A and say YES. The game takes you to the island by itself.",
                {.answers = {{"KYOGRE", "YES"}, {"ISLE", "YES"}, {"ISLAND", "YES"}}, .unsure = true}
            ),
            battle(
                "D6_out_foot", "ABSON", "Cipher Peon Abson",
                "He stops you on the way up. CRAWDAUNT, PELIPPER, MANTINE and the Shadow GOLDUCK and SABLEYE, level 33.",
                {.comes = true}
            ),
            go("D6_out_foot", "D6_fort_1F", "Up the stairs, over the small bridge and in by the door."),
            heal("D6_fort_1F", "The yellow healing machine is near the entrance, next to the red PC."),
            save("D6_fort_1F", "Save here."),
        }},
        {"C11_02_LOVRINA", "Lovrina once more", {
            battle(
                "D6_fort_1F", "FURGY", "Cipher Peon Furgy",
                "Take the way to the right. XATU, WHISCASH and the Shadow DODRIO and RATICATE, level 33 and 34.",
                {.comes = true, .unsure = true}
            ),
            battle(
                "D6_fort_1F", "GOLOS", "Cipher Peon Golos",
                "Follow the way on. ARON, CORSOLA and PUPITAR, level 34 to 37.",
                {.comes = true, .unsure = true}
            ),
            battle(
                "D6_fort_1F", "JESTAL", "Cipher Peon Jestal",
                "Before the lift. SNEASEL, GIRAFARIG, GOLBAT and SEAKING, level 33 and 34.",
                {.comes = true, .unsure = true}
            ),
            heal("D6_fort_1F", "Walk back to the yellow machine at the entrance.", {.optional = true}),
            save("D6_fort_1F", "Save before the lift."),
            battle(
                "D6_fort_1F", "LOVRINA", "Cipher Admin Lovrina",
                "She stops you at the lift. GARDEVOIR, GOREBYSS, ROSELIA and the Shadow FARFETCH'D and ALTARIA, level 36 and 37.",
                {.comes = true}
            ),
            go("D6_fort_1F", "D6_fort_B1", "Into the lift."),
            save("D6_fort_B1", "Save in front of the lift."),
        }},
        {"C11_03_BASEMENT", "Over the lava in the basement", {
            battle(
                "D6_fort_B1", "BASTIL", "Cipher Peon Bastil",
                "Go right. CROBAT, SEVIPER, CHIMECHO and MASQUERAIN, level 34 and 35.",
                {.comes = true, .unsure = true}
            ),
            use(
                "D6_fort_B1", "item", "5 Ultra Balls",
                "The box is on the left after the bridge.",
                {.words = {"ULTRA BALL"}, .optional = true}
            ),
            battle(
                "D6_fort_B1", "LITNAR", "Cipher Peon Litnar",
                "Over the bridge, in front of the next lift. ELECTRODE, MISDREAVUS, CLAYDOL and the Shadow KANGASKHAN and BANETTE, level 34 to 37.",
                {.comes = true}
            ),
            go("D6_fort_B1", "D6_fort_2F_1", "Into the lift behind him."),
            save("D6_fort_2F_1", "Save in front of the lift: the blocks are back in their places if you load this."),
        }},
        {"C11_04_LAVA_BLOCKS", "The white blocks and the lava", {
            by_hand(
                "D6_fort_2F_1", "Cool the lava with the blocks",
                "White blocks stand above the lava; walk against one until it falls in, and that lava turns into a path. "
                "First the one at the end of the walkway at the far right, up the stairs: it opens the way to the next door. "
                "The one next to the lift only leads to a box with 2 Revives.",
                {.unsure = true}
            ),
            battle(
                "D6_fort_2F_1", "GRUPEL", "Cipher Commander Grupel",
                "He stops you in front of the door. HOUNDOOM, NINETALES, VILEPLUME and the Shadow MAGMAR and PINSIR, level 34 to 37.",
                {.comes = true}
            ),
            go("D6_fort_2F_1", "D6_fort_2F_2", "Through the door that he guarded."),
            heal("D6_fort_2F_2", "The yellow healing machine is here, near the falling lava."),
            save("D6_fort_2F_2", "Save here."),
            go("D6_fort_2F_2", "D6_fort_2F_3", "Go on through the next door."),
            battle(
                "D6_fort_2F_3", "KIMLY", "Cipher Peon Kimly",
                "In front of the lift. MIGHTYENA, SHARPEDO, STANTLER, SUNFLORA and ZANGOOSE, level 34 to 37.",
                {.comes = true, .unsure = true}
            ),
            go("D6_fort_2F_3", "D6_fort_2F_2", "Back through the door to heal.", {.optional = true}),
            heal("D6_fort_2F_2", "The yellow healing machine.", {.optional = true}),
            go("D6_fort_2F_2", "D6_fort_2F_3", "Through the door again.", {.optional = true}),
            save("D6_fort_2F_3", "Save in front of the lift."),
        }},
        {"C11_05_THIRD_FLOOR", "Bridges on the third floor", {
            go("D6_fort_2F_3", "D6_fort_3F_1", "Into the lift."),
            battle(
                "D6_fort_3F_1", "KOLEST", "Cipher Peon Kolest",
                "From the lift go left along the lower side and over the bridge, to the far left. "
                "CAMERUPT, WEEZING, MUK and the Shadow RAPIDASH and MAGCARGO, level 37 to 40.",
                {.comes = true, .unsure = true}
            ),
            battle(
                "D6_fort_3F_1", "KOLIN", "Cipher Peon Kolin",
                "Also on the left side. CACTURNE, NINETALES, TORKOAL, MANTINE and TROPIUS, level 35 to 37.",
                {.comes = true, .unsure = true}
            ),
            use(
                "D6_fort_3F_1", "item", "2 Full Restores",
                "The box is on the left side. Keep them for GREEVIL.",
                {.words = {"FULL RESTORE"}, .optional = true}
            ),
            save("D6_fort_3F_1", "Save before the door at the top left."),
            go("D6_fort_3F_1", "D6_fort_3F_2", "Through the door at the top left."),
            battle(
                "D6_fort_3F_2", "KARBON", "Cipher Peon Karbon",
                "Go up the ramp to the platform with the lift. MEDICHAM, GOLEM, XATU and a Shadow HITMONCHAN, about level 38.",
                {.comes = true}
            ),
            battle(
                "D6_fort_3F_2", "PETRO", "Cipher Peon Petro",
                "Right after him. GRUMPIG, SKARMORY, METANG, HARIYAMA and a Shadow HITMONLEE, level 38 and 39.",
                {.comes = true}
            ),
            save("D6_fort_3F_2", "Save in front of the lift."),
        }},
    }};
}


//  --------------------------------------------------------------- chapter 12
//  Citadark Isle, the upper half: platforms, cranes, SNATTLE and ARDOS.
OrreStoryChapter chapter_12(){
    return {12, "Citadark Isle: up to the dome", {
        {"C12_01_PLATFORMS", "The moving platforms on the fourth floor", {
            go("D6_fort_3F_2", "D6_fort_4F", "Into the lift."),
            by_hand(
                "D6_fort_4F", "Platform down to the bottom of the cave",
                "Wait left of the lift until the moving platform is level with the edge, step on it, stand still, and step off at the bottom.",
                {.unsure = true}
            ),
            battle(
                "D6_fort_4F", "JAYMI", "Cipher Peon Jaymi",
                "On the floor of the cave. YANMA, ROSELIA, SMEARGLE, VILEPLUME and ALTARIA, level 37 to 40.",
                {.comes = true, .unsure = true}
            ),
            go("D6_fort_4F", "D6_out_foot", "Out of the door at the bottom of the cave, onto a ledge of the mountain."),
            use("D6_out_foot", "item", "PP Max", "The box is on the ledge.", {.words = {"PP MAX"}, .optional = true}),
            go("D6_out_foot", "D6_fort_4F", "Follow the ledge to the right and in by the other door."),
            by_hand(
                "D6_fort_4F", "Two platforms to the next lift",
                "Take the platform that goes up. From its edge take the one that slides away from the camera to the ledge with the lift. "
                "Always wait until it stands still at your side.",
                {.unsure = true}
            ),
            save("D6_fort_4F", "Save in front of the lift."),
        }},
        {"C12_02_CRANES", "The cranes on the fifth floor", {
            go("D6_fort_4F", "D6_fort_5F", "Into the lift."),
            by_hand(
                "D6_fort_5F", "The yellow crane",
                "A crane carries you when you press A at its round sign while its hook hangs right in front of you. "
                "Start with the yellow one, at the top of the first platform.",
                {.unsure = true}
            ),
            by_hand("D6_fort_5F", "The pink crane", "On the next platform do the same at the pink sign.", {.unsure = true}),
            by_hand("D6_fort_5F", "The red crane", "Then the red sign: it brings you to the side with the lift.", {.unsure = true}),
            go("D6_fort_5F", "D6_fort_6F", "Into the lift on the left."),
            save("D6_fort_6F", "Save in front of the lift."),
        }},
        {"C12_03_LIGHT_PANELS", "The glowing floor of the sixth floor", {
            battle(
                "D6_fort_6F", "GEFTAL", "Cipher R&D Geftal",
                "Near the lift. LANTURN, MAGNETON and a Shadow LICKITUNG, level 38 to 41.",
                {.comes = true, .unsure = true}
            ),
            by_hand(
                "D6_fort_6F", "Around the glowing plates",
                "Do not step on the light blue plates that glow: you fall one floor and have to use the cranes again. "
                "Go up the left half, right along the top, and down the right half to the bottom right.",
                {.unsure = true}
            ),
            battle(
                "D6_fort_6F", "LEDEN", "Cipher R&D Leden",
                "In front of the lift at the bottom right. STANTLER, EXPLOUD and the Shadow SCYTHER and CHANSEY, level 39 to 41.",
                {.comes = true, .unsure = true}
            ),
            by_hand("D6_fort_6F", "Heal from the bag", "SNATTLE waits after the lift. Hyper Potions for the first two Pok\xC3\xA9mon.", {.optional = true}),
            save("D6_fort_6F", "Save in front of the lift."),
        }},
        {"C12_04_SNATTLE", "Snattle, and the short way to the beach", {
            go("D6_fort_6F", "D6_out_dome", "Into the lift. It ends on the top of the mountain."),
            battle(
                "D6_out_dome", "SNATTLE", "Cipher Admin Snattle",
                "Go left; he comes out of the other lift. METANG, QUAGSIRE, SCIZOR, CASTFORM and the Shadow SOLROCK and STARMIE, level 41 and 42.",
                {.comes = true}
            ),
            go(
                "D6_out_dome", "D6_out_foot",
                "SNATTLE's lift is a short way down to the beach. From now on you can heal and come back with it.",
                {.unsure = true}
            ),
            go("D6_out_foot", "D6_fort_1F", "In by the door at the end of the small bridge."),
            heal("D6_fort_1F", "The yellow healing machine near the entrance."),
            train(
                "D6_fort_1F", 45,
                "ARDOS, GORIGAN and ELDES have Pok\xC3\xA9mon from level 41 to 50. For more levels take Robo Kyogre back to Gateon Port and go to Mt. Battle.",
                {.optional = true}
            ),
            go("D6_fort_1F", "D6_out_foot", "Out of the door at the bottom."),
            go("D6_out_foot", "D6_out_dome", "Into the lift you came with.", {.unsure = true}),
            save("D6_out_dome", "Save at the lift."),
        }},
        {"C12_05_ARDOS", "Ardos on the bridge", {
            battle(
                "D6_out_dome", "ARDOS", "Ardos",
                "Walk up to the bridge in front of the dome. ALAKAZAM, KINGDRA, HERACROSS at level 44 and the Shadow SWELLOW, ELECTABUZZ and SNORLAX, "
                "level 43. SNORLAX is worth some Ultra Balls.",
                {.comes = true, .snag = {"SNORLAX"}}
            ),
            go("D6_out_dome", "D6_dome_1F", "Over the bridge and into the dome."),
            heal("D6_dome_1F", "The yellow healing machine is in the passage right behind the entrance."),
            save("D6_dome_1F", "Save here."),
        }},
    }};
}


//  --------------------------------------------------------------- chapter 13
//  The dome: GORIGAN, ELDES, LUGIA and GREEVIL.
OrreStoryChapter chapter_13(){
    return {13, "The dome of Citadark Isle", {
        {"C13_01_GORIGAN", "The glass wall, and Gorigan", {
            step_on(
                "D6_dome_1F", "Greevil behind the glass",
                "Walk on up. GREEVIL talks and closes the way with a wall of glass. You need another way in."
            ),
            go("D6_dome_1F", "D6_out_dome", "Back out of the dome."),
            battle(
                "D6_out_dome", "GORIGAN", "Cipher Admin Gorigan",
                "He comes out of the lift on the left. SLOWKING, URSARING, AGGRON, WALREIN and the Shadow POLIWRATH and MR. MIME, level 42 to 44.",
                {.comes = true}
            ),
            go("D6_out_dome", "D6_dome_1F", "Into the dome to heal."),
            heal("D6_dome_1F", "The yellow healing machine in the passage."),
            save("D6_dome_1F", "Save here."),
        }},
        {"C13_02_ELDES", "Under the dome, and Eldes", {
            go("D6_dome_1F", "D6_out_dome", "Out of the dome."),
            go("D6_out_dome", "D6_dome_B1", "Take the lift that GORIGAN came with, left of the dome."),
            battle(
                "D6_dome_B1", "KOLAX", "Cipher Peon Kolax",
                "Follow the passage. GLALIE, AMPHAROS, BRELOOM, DONPHAN and a Shadow DUGTRIO, level 40 to 44.",
                {.comes = true, .unsure = true}
            ),
            by_hand("D6_dome_B1", "Heal before Eldes", "Use the bag, or walk back to the machine in the dome's entrance.", {.optional = true}),
            save("D6_dome_B1", "Save in front of the lift at the end."),
            go("D6_dome_B1", "D6_dome_1F", "Into the lift at the end of the passage. You are behind the glass now."),
            battle(
                "D6_dome_1F", "ELDES", "Eldes",
                "NINJASK, FLYGON at level 45 and the Shadow MANECTRIC, SALAMENCE, MAROWAK and LAPRAS, level 44 to 50. "
                "Snag SALAMENCE, level 50: it is a great help against GREEVIL.",
                {.comes = true, .snag = {"SALAMENCE"}}
            ),
            watch("D6_dome_1F", "The glass opens", "ELDES gives up. Read until you can walk."),
            heal("D6_dome_1F", "The yellow healing machine in the passage at the entrance."),
            use(
                "D6_dome_1F", "item", "Max Revive",
                "The box is at the top right of the hall.",
                {.words = {"MAX REVIVE"}, .optional = true}
            ),
            save("D6_dome_1F", "Save here."),
        }},
        {"C13_03_READY", "The last look at the party", {
            train(
                "D6_dome_1F", 48,
                "GREEVIL has six Shadow Pok\xC3\xA9mon at level 46 and 50. For more levels go out, down the lift, and with Robo Kyogre to Mt. Battle.",
                {.optional = true}
            ),
            by_hand(
                "D6_dome_1F", "The party for Greevil",
                "Put JOLTEON and SALAMENCE first, and keep one place free for LUGIA. After the next lift there is no way back.",
                {.unsure = true}
            ),
            heal("D6_dome_1F", "The yellow healing machine."),
            save("D6_dome_1F", "Save, and keep this save until the end."),
        }},
        {"C13_04_GREEVIL", "Shadow Lugia and Grand Master Greevil", {
            go("D6_dome_1F", "D6_dome_2F", "The lift at the bottom left of the hall."),
            battle(
                "D6_dome_2F", "GREEVIL", "Shadow Lugia",
                "GREEVIL sends LUGIA, level 50, by itself. Throw the Master Ball in the first turn.",
                {.comes = true, .snag = {"LUGIA"}, .ball = "MASTER BALL"}
            ),
            by_hand(
                "D6_dome_2F", "Lugia into the party",
                "If the game lets you open the menu here, heal and put LUGIA or SALAMENCE first. If the next battle begins at once, skip this.",
                {.optional = true, .unsure = true}
            ),
            battle(
                "D6_dome_2F", "GREEVIL", "Grand Master Greevil",
                "RHYDON, EXEGGUTOR, TAUROS at level 46 and MOLTRES, ARTICUNO, ZAPDOS at level 50, all Shadow Pok\xC3\xA9mon. "
                "JOLTEON for ARTICUNO and MOLTRES, and something with rock or ice moves for ZAPDOS. After a loss load the last save.",
                {.comes = true}
            ),
            ends_in(
                "D6_dome_2F", "M5_labo_1F", "The end and the credits",
                "Read on and let the credits run. Do not turn the game off: it takes you to the Pok\xC3\xA9mon HQ Lab by itself afterwards.",
                {.unsure = true}
            ),
            save("M5_labo_1F", "Save. The story is done."),
        }},
    }};
}


}


OrreStory make_xd_story(){
    return {{
        chapter_0(),
        chapter_1(),
        chapter_2(),
        chapter_3(),
        chapter_4(),
        chapter_5(),
        chapter_6(),
        chapter_7(),
        chapter_8(),
        chapter_9(),
        chapter_10(),
        chapter_11(),
        chapter_12(),
        chapter_13(),
    }};
}


}
}

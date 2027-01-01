/*  AIPlaysAll AI Plays: the games
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The notes say only what is certain: the controls as the games' manuals
 *  and the routines of this program's other programs have them. Claude is
 *  told to go by the buttons the screen shows.
 *
 */

#include <map>
#include "Pokemon/Pokemon_Strings.h"
#include "ClaudePlays_Games.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


const char* const OTHER_GAMES_LIST = "Other Games";


namespace{

std::map<GameId, GameProfile> make_profiles(){
    const std::string& POKEMON = Pokemon::STRING_POKEMON;
    std::map<GameId, GameProfile> profiles;
    auto add = [&](GameProfile profile){
        profiles[profile.id] = std::move(profile);
    };

    add(GameProfile{
        GameId::OTHER_GAMES,
        "OtherGames:ClaudePlays",
        OTHER_GAMES_LIST,
        "",
        "whatever game is on the screen",
        "",
        PadKind::PRO_CONTROLLER,
        false,
    });
    add(GameProfile{
        GameId::POKEMON_HOME,
        "PokemonHome:ClaudePlays",
        POKEMON + " Home",
        "Pokemon HOME, the app that keeps Pokemon in boxes and moves them between games",
        POKEMON + " HOME",
        "It is an app, not a game: the stick or the d-pad moves the cursor, A picks, B goes back. What is "
        "moved or released there is final once the app has saved it: do only what the goal names.",
        PadKind::PRO_CONTROLLER,
        false,
    });
    add(GameProfile{
        GameId::LETS_GO,
        "PokemonLGPE:ClaudePlays",
        POKEMON + " LGPE",
        "Pokemon Let's Go, Pikachu! or Let's Go, Eevee!",
        POKEMON + " Let's Go, Pikachu! and Let's Go, Eevee!",
        "The stick walks and moves the cursor, A confirms and talks, B cancels, X opens the menu. Catching a "
        "wild Pokemon takes a throwing motion of the controller, which the program cannot make: an encounter "
        "can only be left again, with the button the screen shows for running away.",
        PadKind::RIGHT_JOYCON,
        false,
    });
    add(GameProfile{
        GameId::SWORD_SHIELD,
        "PokemonSwSh:ClaudePlays",
        POKEMON + " SwSh",
        "Pokemon Sword or Shield",
        POKEMON + " Sword and Shield",
        "The left stick walks, the right stick turns the camera in the Wild Area. A confirms and talks, B "
        "cancels, X opens the menu, Y opens Y-Comm, PLUS gets on and off the bike.",
        PadKind::PRO_CONTROLLER,
        true,
    });
    add(GameProfile{
        GameId::BRILLIANT_DIAMOND_SHINING_PEARL,
        "PokemonBDSP:ClaudePlays",
        POKEMON + " BDSP",
        "Pokemon Brilliant Diamond or Shining Pearl",
        POKEMON + " Brilliant Diamond and Shining Pearl",
        "The left stick or the d-pad walks, and B held runs. A confirms and talks, B cancels, X opens the "
        "menu.",
        PadKind::PRO_CONTROLLER,
        true,
    });
    add(GameProfile{
        GameId::LEGENDS_ARCEUS,
        "PokemonLA:ClaudePlays",
        POKEMON + " LA",
        "Pokemon Legends: Arceus",
        POKEMON + " Legends: Arceus",
        "The left stick walks (pressed in: run), the right stick turns the camera. A talks, picks up and "
        "confirms, B crouches and goes back in menus, Y rolls out of the way. X switches between items and "
        "Pokemon to throw, L and R pick which one, ZR aims while held and throws when let go, ZL locks on. "
        "PLUS calls the ride Pokemon, MINUS opens the map, UP on the d-pad opens the satchel and the menu.",
        PadKind::PRO_CONTROLLER,
        true,
    });
    add(GameProfile{
        GameId::SCARLET_VIOLET,
        "PokemonSV:ClaudePlays",
        POKEMON + " SV",
        "Pokemon Scarlet or Violet",
        POKEMON + " Scarlet and Violet",
        "The left stick walks, the right stick turns the camera, L puts the camera behind the player. A "
        "talks, picks up and confirms, B cancels (on foot it crouches, on the ride Pokemon it jumps), X opens "
        "the main menu, Y the map, PLUS gets on and off the ride Pokemon, MINUS opens the Pokedex. ZR throws "
        "the first Pokemon's ball (at a wild Pokemon: a battle), R sends it out to fight on its own, ZL "
        "locks on.",
        PadKind::PRO_CONTROLLER,
        true,
    });
    add(GameProfile{
        GameId::LEGENDS_ZA,
        "PokemonLZA:ClaudePlays",
        POKEMON + " LZA",
        "Pokemon Legends: Z-A",
        POKEMON + " Legends: Z-A",
        "The left stick walks, the right stick turns the camera, B held runs. X opens the main menu, PLUS "
        "the map. Battles happen in real time, where the player stands.",
        PadKind::PRO_CONTROLLER,
        true,
    });
    add(GameProfile{
        GameId::POKOPIA,
        "PokemonPokopia:ClaudePlays",
        POKEMON + " Pokopia",
        "Pokemon Pokopia",
        POKEMON + " Pokopia",
        "A life simulation with Pokemon, not a game of battles.",
        PadKind::PRO_CONTROLLER,
        false,
    });
    add(GameProfile{
        GameId::RUBY_SAPPHIRE_EMERALD,
        "PokemonRSE:ClaudePlays",
        POKEMON + " RSE",
        "Pokemon Ruby, Sapphire or Emerald",
        POKEMON + " Ruby, Sapphire, and Emerald",
        "A Game Boy Advance game: the d-pad walks, A confirms and talks, B cancels, START is PLUS and SELECT "
        "is MINUS on this controller. The overworld is a grid of tiles. Leave ZL and ZR alone: they are not "
        "the game's.",
        PadKind::PRO_CONTROLLER,
        false,
    });
    //  The Game Boy's, in the mGBA built into the program.
    auto game_boy = [&](GameId id, const char* identifier, const char* category, const char* name, const char* title, const char* notes){
        GameProfile profile{
            id, identifier, POKEMON + category, name, POKEMON + title,
            std::string(notes) + " The d-pad walks and moves the cursor, A confirms and talks, B cancels. The "
            "overworld is a grid of tiles, and the player cannot run. The game saves from its menu.",
            PadKind::GAME_BOY, false,
        };
        profile.console = "mgba";
        profile.built_in_mgba = true;
        add(std::move(profile));
    };
    game_boy(
        GameId::RED_BLUE_YELLOW, "PokemonRBY:ClaudePlays", " RBY",
        "Pokemon Red, Blue or Yellow", " Red, Blue, and Yellow",
        "A Game Boy game. START opens the menu, SELECT swaps two moves or items of a list. CUT, SURF, "
        "STRENGTH, FLASH and FLY are used from the menu: START, POKEMON, the member that knows the move, the "
        "move, for CUT and SURF with the player facing the tree or the water. A in front of a tree or water "
        "does nothing, and the game never says so."
    );
    game_boy(
        GameId::GOLD_SILVER_CRYSTAL, "PokemonGSC:ClaudePlays", " GSC",
        "Pokemon Gold, Silver or Crystal", " Gold, Silver, and Crystal",
        "A Game Boy Color game with a clock: day and night differ. START opens the menu, SELECT uses the item "
        "that is registered to it."
    );
    {
        //  Any other game in it. Which one is not known here (a well-known one
        //  can be picked, ClaudePlays_KnownGames.h), so it has no name for the
        //  AI, as the lists of the other consoles.
        GameProfile game_boy_games{
            GameId::GAME_BOY,
            "GameBoy:ClaudePlays",
            "Game Boy",
            "",
            "Game Boy games",
            "The console is a Game Boy, a Game Boy Color or a Game Boy Advance. In most games A confirms or jumps "
            "and B goes back or runs, START opens the game's menu or pauses, SELECT does little. Many games save "
            "only at certain places or from their menu, and some not at all.",
            PadKind::GAME_BOY_ADVANCE,
            false,
        };
        game_boy_games.console = "mgba";
        game_boy_games.built_in_mgba = true;
        add(std::move(game_boy_games));
    }
    add(GameProfile{
        GameId::ZELDA_TOTK,
        "ZeldaTotK:ClaudePlays",
        "Zelda: TotK",
        "The Legend of Zelda: Tears of the Kingdom",
        "The Legend of Zelda: Tears of the Kingdom",
        "The left stick walks, the right stick turns the camera. A talks, picks up and confirms, B cancels, "
        "puts the weapon away and, held, sprints. X jumps, Y strikes, ZL raises the shield and locks on, ZR "
        "draws the bow, R throws, L uses the chosen ability. PLUS opens the inventory, MINUS the map.",
        PadKind::PRO_CONTROLLER,
        false,
    });
    add(GameProfile{
        GameId::ZELDA_BOTW,
        "ZeldaBotW:ClaudePlays",
        "Zelda: BotW",
        "The Legend of Zelda: Breath of the Wild",
        "The Legend of Zelda: Breath of the Wild",
        "The left stick walks, the right stick turns the camera. A talks, picks up and confirms, B cancels, "
        "puts the weapon away and, held, sprints. X jumps, Y strikes, ZL raises the shield and locks on, ZR "
        "draws the bow, R throws, L uses the chosen rune of the Sheikah Slate. PLUS opens the inventory, MINUS "
        "the map.",
        PadKind::PRO_CONTROLLER,
        false,
    });
    add(GameProfile{
        GameId::MONSTER_HUNTER_RISE,
        "MonsterHunterRise:ClaudePlays",
        "MH Rise",
        "Monster Hunter Rise (with or without Sunbreak)",
        "Monster Hunter Rise",
        "An action game: hunts of large monsters, with a village in between. The left stick walks, the right "
        "stick turns the camera, and R held runs. A talks, gathers and confirms, B cancels and, with the "
        "weapon out, dodges. X draws the weapon and attacks, Y puts it away and uses the chosen item.",
        PadKind::PRO_CONTROLLER,
        false,
    });
    add(GameProfile{
        GameId::MONSTER_HUNTER_XX,
        "MonsterHunterXX:ClaudePlays",
        "MHXX / GU",
        "Monster Hunter XX (Monster Hunter Generations Ultimate outside Japan)",
        "Monster Hunter XX / GU",
        "An action game: hunts of large monsters, with villages in between. The left stick walks, the right "
        "stick turns the camera, and R held runs. A talks, gathers and confirms, B cancels and, with the "
        "weapon out, dodges. X draws the weapon and attacks, Y puts it away and uses the chosen item.",
        PadKind::PRO_CONTROLLER,
        false,
    });
    //  (These three from guides, December 2026: not seen on a Switch here.)
    add(GameProfile{
        GameId::MONSTER_HUNTER_STORIES_2,
        "MonsterHunterStories2:ClaudePlays",
        "MH Stories 2",
        "Monster Hunter Stories 2: Wings of Ruin",
        "Monster Hunter Stories 2",
        "A role-playing game about a Rider and the monsters that fight at their side, the Monsties. Battles go in "
        "turns: the game waits for your choice, so take the time to look. A confirms, B cancels. Every attack "
        "is of one of three types: Power (red) beats Technical (green), Technical beats Speed (blue), Speed beats "
        "Power. When you and an enemy attack each other it is a Head-to-Head, and the better type wins it. A monster "
        "mostly keeps to a type, and changes it when it is enraged: remember what it used. Before your attack you "
        "may change the Monstie once (Y) and the weapon once (X): for a part of a monster, a blade, a blunt weapon "
        "and a ranged one do not work equally well. The Monstie picks its attacks by itself. When both of you win, "
        "the attack of the enemy is cancelled. Won Head-to-Heads fill the Kinship Gauge; with a full one you can "
        "ride the Monstie and then use its strongest attack. A Power Clash asks for A many times, an Air "
        "Showdown for L and R in turn, a Breath Blast for circles with the right stick. PLUS makes a battle go "
        "faster, and ZL and ZR together end one with a much weaker enemy at once, when the screen offers it.",
        PadKind::PRO_CONTROLLER,
        false,
    });
    add(GameProfile{
        GameId::NEW_POKEMON_SNAP,
        "NewPokemonSnap:ClaudePlays",
        "New " + POKEMON + " Snap",
        "New Pokemon Snap",
        "New " + POKEMON + " Snap",
        "A game of taking photos of Pokemon from a vehicle that drives by itself. With the first set of buttons: "
        "the left stick moves the pointer, the right stick the camera, and the d-pad turns to a side quickly. A "
        "takes a photo, ZL or L held zooms in, B throws a fluffruit, X scans, Y throws an Illumina Orb, R plays the "
        "melody, ZR goes faster (once the game has given them), PLUS pauses. The camera holds 72 photos, and the "
        "course ends when it is full. In the menus A picks and B goes back. After a course you choose one photo of "
        "each Pokemon for Professor Mirror (MINUS lets the game choose), who gives points for them. The ride goes "
        "on while you think: turn to a Pokemon and take a photo in the same step.",
        PadKind::PRO_CONTROLLER,
        false,
    });
    add(GameProfile{
        GameId::PAPER_MARIO_TTYD,
        "PaperMarioTTYD:ClaudePlays",
        "Paper Mario: TTYD",
        "Paper Mario: The Thousand-Year Door (on the Switch)",
        "Paper Mario: TTYD",
        "A role-playing game with battles in turns. Outside a battle: the left stick walks, A jumps, talks and "
        "examines, B swings the hammer, X uses the ability of the partner, Y or ZR a paper ability, L picks the "
        "partner, ZL asks the partner for a hint, PLUS or MINUS opens the menu, and the d-pad its pages. In a battle: "
        "the left stick or the d-pad moves the cursor, A picks, B goes back, Y lets the partner go first. An "
        "attack does more with its action command, which the game explains at the first use: for a jump, A just "
        "before Mario lands; for the hammer, the left stick held to the left and let go when the star lights up. A at the "
        "moment an enemy hits is a guard. You cannot react in time to what you see: press such a button in the "
        "same step as the attack, after a wait. A win gives Star Points, and a hundred of them a level. The game "
        "saves at the save blocks only.",
        PadKind::PRO_CONTROLLER,
        false,
    });
    add(GameProfile{
        GameId::OCTOPATH_TRAVELER_0,
        "OctopathTraveler0:ClaudePlays",
        "Octopath Traveler 0",
        "Octopath Traveler 0",
        "Octopath Traveler 0",
        "A turn-based role-playing game. The left stick walks, B dashes. A talks, examines and confirms, B "
        "cancels, X opens the menu, Y uses the character's Path Action (on the people of a town), L and R "
        "switch between the tabs of a menu, ZL opens the map of the area.",
        PadKind::PRO_CONTROLLER,
        false,
    });
    add(GameProfile{
        GameId::MARIO_KART_8_DELUXE,
        "MarioKart8Deluxe:ClaudePlays",
        "Mario Kart 8 DX",
        "Mario Kart 8 Deluxe",
        "Mario Kart 8 Deluxe",
        "The left stick steers. A accelerates, B brakes and, held, reverses. L or ZL uses the item, R or ZR "
        "hops and, held while steering, drifts. X looks behind, PLUS pauses. The game has assists for "
        "steering and acceleration: whether they are on shows in its options. A race goes on while the AI "
        "thinks, so one decision is a long time on the track: prefer holding a button for a moment over "
        "many short presses.",
        PadKind::PRO_CONTROLLER,
        false,
    });
    add(GameProfile{
        GameId::SPLATOON_3,
        "Splatoon3:ClaudePlays",
        "Splatoon 3",
        "Splatoon 3",
        "Splatoon 3",
        "The left stick moves, the right stick turns the camera and aims. B jumps. ZR fires the main weapon, "
        "R uses the sub weapon, ZL turns into a squid and back (swimming in the player's own ink refills "
        "it), pressing the right stick in uses the special weapon when it is charged. Y resets the camera, X "
        "opens the menu. The game can also aim by the motion of the controller, which the program cannot "
        "make: aim with the right stick.",
        PadKind::PRO_CONTROLLER,
        false,
    });
    add(GameProfile{
        GameId::SPLATOON_RAIDERS,
        "SplatoonRaiders:ClaudePlays",
        "Splatoon Raiders",
        "Splatoon Raiders",
        "Splatoon Raiders",
        "Raids into dens full of Salmonids, from a ship. The left stick moves, the right stick turns the camera "
        "and aims. B jumps, ZR fires the weapon, ZL held is the squid form (swimming in the player's own ink refills "
        "it, letting go stands up), L, R and on some tanks A use the gadgets, pressing the right stick in is the "
        "Showstopper when it is charged. In a raid X calls the Bot Buddy, Y resets the camera and PLUS pauses. On "
        "the ship X opens the menu, with the Treasure Map to start a raid. A raid is cleared by filling the bar of "
        "Power Eggs at the top and then touching the treasure chest that comes up. The game saves by itself.",
        PadKind::PRO_CONTROLLER,
        false,
    });
    add(GameProfile{
        GameId::MEGA_MAN_BATTLE_NETWORK_5,
        "MegaManBN5:ClaudePlays",
        "Mega Man BN5",
        "Mega Man Battle Network 5 (in the Legacy Collection)",
        "Mega Man Battle Network 5",
        "A Game Boy Advance game: the d-pad walks and moves the cursor, B held runs. A talks, examines and "
        "confirms, B cancels, L talks to MegaMan (or to Lan), R jacks in and out, PLUS opens the menu. In the "
        "Custom Screen of a battle A picks a chip, B takes it back, R explains it, L tries to run away and PLUS "
        "goes to OK. Chips go together when they have the same name or the same letter; * goes with any "
        "letter. In the battle the d-pad moves over the 3 by 3 panels, A uses the next chip, B shoots (held: a "
        "charged shot), L or R opens the Custom Screen when the gauge at the top is full, PLUS pauses.",
        PadKind::PRO_CONTROLLER,
        false,
    });
    add(GameProfile{
        GameId::MEGA_MAN_STAR_FORCE,
        "MegaManSF:ClaudePlays",
        "Mega Man SF",
        "Mega Man Star Force 1, 2 or 3 (in the Legacy Collection)",
        "Mega Man Star Force",
        "A Nintendo DS game with two screens side by side: the upper screen of the DS is the big one at the "
        "left, its lower screen is the small one at the upper right. The left stick or the d-pad walks, A talks "
        "and confirms, B cancels, X opens the menu, ZL switches which screen is the big one. In the Custom "
        "Screen of a battle A picks a card and PLUS goes to OK. In the battle the player moves left and right "
        "over three columns, A uses the next card, B shoots.",
        PadKind::PRO_CONTROLLER,
        false,
    });
    add(GameProfile{
        GameId::ANIMAL_CROSSING_NEW_HORIZONS,
        "AnimalCrossingNH:ClaudePlays",
        "Animal Crossing NH",
        "Animal Crossing: New Horizons",
        "Animal Crossing: New Horizons",
        "A life simulation that runs on the Switch's clock, and saves by itself now and then. The left stick "
        "walks, and B held runs. A talks, picks up, uses the tool in hand and enters houses, B cancels, X "
        "opens the pockets, Y picks up an item that lies on the ground, ZL opens the NookPhone.",
        PadKind::PRO_CONTROLLER,
        false,
    });
    //  The GameCube games in Orre. (The buttons are from the manual and from
    //  videos, December 2026.)
    const std::string ORRE_NOTES =
        "A role-playing game with double battles, two against two. The stick walks. A talks, checks what is in front "
        "of the player and confirms, B cancels. X opens the menu, and the game is saved from there. In a battle each "
        "of the player's two gets a command: FIGHT, then one of its four moves, then whom to use it on. The trainers "
        "have Shadow Pokemon, which can be caught with a ball.";
    add(GameProfile{
        GameId::POKEMON_XD,
        "PokemonXD:ClaudePlays",
        POKEMON + " XD",
        "Pokemon XD: Gale of Darkness",
        POKEMON + " XD: Gale of Darkness",
        ORRE_NOTES + " It is a GameCube game, played on a Switch 2 in the app Nintendo GameCube: START is PLUS on "
        "this controller, the stick is the left stick and the C stick the right one. MINUS opens the app's own menu "
        "(the Suspend Menu): Reset Game there loses what was not saved, and Create Suspend Point can replace an "
        "older one.",
        PadKind::PRO_CONTROLLER,
        false,
    });
    //  (From guides and players, December 2026: not seen on a Switch here.)
    add(GameProfile{
        GameId::DRAGON_QUEST_MONSTERS_4,
        "DragonQuestMonsters4:ClaudePlays",
        "DQ Monsters 4",
        "Dragon Quest Monsters: The Withered World",
        "Dragon Quest Monsters 4",
        "A role-playing game about raising monsters, which fight in turns. The left stick walks, and with L or R "
        "held it dashes; the right stick turns the camera. A confirms, B cancels and jumps, X opens the menu, "
        "MINUS the map. Wild monsters walk about in the open and a battle begins at a touch. In a battle ZR turns "
        "Auto-Battle on and off, and ZL changes the speed. Scout, in a battle, tries to win a wild monster over. "
        "Coming close to the Roots of Creation heals the team; when the whole team faints, half of the gold is "
        "lost. There is one save, and with Autosave on the game saves over it by itself. A Synthesis makes a new "
        "monster out of two, which are gone afterwards: do that, or say goodbye to a monster, only when the goal "
        "asks for it.",
        PadKind::PRO_CONTROLLER,
        false,
    });
    add(GameProfile{
        GameId::INAZUMA_ELEVEN_VICTORY_ROAD,
        "InazumaElevenVR:ClaudePlays",
        "Inazuma Eleven VR",
        "Inazuma Eleven: Victory Road",
        "Inazuma Eleven: Victory Road",
        "A football role-playing game. Outside a match: the left stick walks and ZR held runs, A talks, "
        "examines and confirms, B cancels, X jumps, Y opens the map of the area, MINUS the map and the quests. "
        "In a match: the left stick moves the player with the ball or the one nearest to it, B passes or "
        "changes the player, A dodges with the ball and slides without it, X opens the zone in front of the "
        "goal, L opens the tactics, R shows the special moves, PLUS pauses. The d-pad down gives the match to "
        "the game's own Commander Mode and takes it back (it is there against an opponent that was beaten "
        "before). A match goes on while you think: with Commander Mode on, only watch it and go through "
        "the screens after it.",
        PadKind::PRO_CONTROLLER,
        false,
    });
    //  (Suika Game and Balatro: the controls are those of the manuals and of
    //  players, December 2026. What else the AI is told comes from their
    //  experts, ClaudePlays_ScreenExperts.h.)
    add(GameProfile{
        GameId::SUIKA_GAME,
        "SuikaGame:ClaudePlays",
        "Suika Game",
        "Suika Game (the watermelon game)",
        "Suika Game",
        "A puzzle game without hurry: a cloud above a box drops one fruit at a time, and two of the same kind that "
        "touch become one of the next kind. LEFT and RIGHT on the d-pad or the left stick move the cloud, A lets the "
        "fruit go. It is over when the fruits pile up over the line at the top of the box. The screen shows the "
        "points at the left, and the next fruit and the order of the kinds at the right.",
        PadKind::PRO_CONTROLLER,
        false,
    });
    add(GameProfile{
        GameId::BALATRO,
        "Balatro:ClaudePlays",
        "Balatro",
        "Balatro",
        "Balatro",
        "A card game without hurry: poker hands score chips times mult, and jokers change how. LEFT and RIGHT on the "
        "d-pad move the cursor along the cards, UP and DOWN go between the hand, the buttons and the jokers. With the "
        "cursor on a card, A picks it (up to five) or puts it back. The screen shows at its lower edge or on its "
        "buttons which button plays the picked cards, throws them away, sorts the hand and shows the deck: go by "
        "that. The game saves by itself.",
        PadKind::PRO_CONTROLLER,
        false,
    });
    {
        //  Not one game: the console. The program does not know which game
        //  is in it, so it has no name for Claude.
        GameProfile ps3{
            GameId::PLAYSTATION_3,
            "PlayStation3:ClaudePlays",
            "PlayStation 3",
            "",
            "PlayStation 3 games",
            "The console is a PlayStation 3. On it, CROSS usually confirms and CIRCLE goes back (on a "
            "Japanese console, and in some Japanese games, the other way round). START opens a game's menu "
            "in many games, and the PS button (HOME here) the console's own menu. The board that plays the "
            "controller is a plain USB gamepad to the console, not its own controller: L2 and R2 are only "
            "pressed fully, there is no motion sensing and no rumble.",
            PadKind::PS3_CONTROLLER,
            false,
        };
        ps3.console = "ps3";
        add(std::move(ps3));
    }
    {
        GameProfile xbox{
            GameId::ORIGINAL_XBOX,
            "OriginalXbox:ClaudePlays",
            "Original Xbox",
            "",
            "Original Xbox games",
            "The console is the original Xbox. On it, A usually confirms and B goes back. START opens a "
            "game's menu in many games. Its controller has no button for the console's menu. The pad is "
            "played through an adapter (a board that is a Switch pad, passed on as an Xbox pad): WHITE, "
            "BLACK, LT and RT are only pressed fully, and there is no rumble.",
            PadKind::XBOX_CONTROLLER,
            false,
        };
        xbox.console = "xbox";
        add(std::move(xbox));
    }
    //  The PlayStation, the PlayStation 2, the GameCube, the Nintendo 64 and the
    //  Dreamcast: a wireless board through a BlueRetro adapter.
    const char* const BLUERETRO =
        " The pad is played through an adapter (BlueRetro, which takes a Bluetooth pad and passes it on as "
        "this console's own): there is no rumble.";
    auto retro = [&](GameId id, const char* console, const char* identifier, const char* category, const char* title, std::string notes, PadKind pad){
        GameProfile profile{id, identifier, category, "", title, std::move(notes), pad, false};
        profile.console = console;
        add(std::move(profile));
    };
    retro(
        GameId::PLAYSTATION_1, "ps1", "PlayStation:ClaudePlays", "PlayStation", "PlayStation games",
        std::string("The console is the first PlayStation. In most games CROSS confirms and CIRCLE goes back (in "
        "many Japanese games the other way round), and START opens the game's menu. Its pad has no button for "
        "the console's menu. Games save only to a memory card, from a save point or the game's menu.") + BLUERETRO,
        PadKind::PS1_CONTROLLER
    );
    retro(
        GameId::PLAYSTATION_2, "ps2", "PlayStation2:ClaudePlays", "PlayStation 2", "PlayStation 2 games",
        std::string("The console is a PlayStation 2. In most games CROSS confirms and CIRCLE goes back (in many "
        "Japanese games the other way round), and START opens the game's menu. Its pad has no button for the "
        "console's menu. The buttons are only pressed fully, never half (some games use the pressure).") + BLUERETRO,
        PadKind::PS2_CONTROLLER
    );
    retro(
        GameId::GAMECUBE, "gamecube", "GameCube:ClaudePlays", "GameCube", "GameCube games",
        std::string("The console is a Nintendo GameCube. In most games A confirms and B goes back, START opens the "
        "game's menu. The C stick is the second stick. L and R are only pressed fully. Its pad has no button "
        "for the console's menu.") + BLUERETRO,
        PadKind::GAMECUBE_CONTROLLER
    );
    {
        //  A GameCube game with programs of its own.
        GameProfile colosseum{
            GameId::POKEMON_COLOSSEUM,
            "PokemonColosseum:ClaudePlays",
            POKEMON + " Colosseum",
            "Pokemon Colosseum",
            POKEMON + " Colosseum",
            ORRE_NOTES + " The console is a Nintendo GameCube." + BLUERETRO,
            PadKind::GAMECUBE_CONTROLLER,
            false,
        };
        colosseum.console = "gamecube";
        add(std::move(colosseum));
    }
    retro(
        GameId::NINTENDO_64, "n64", "Nintendo64:ClaudePlays", "Nintendo 64", "Nintendo 64 games",
        std::string("The console is a Nintendo 64. In most games A confirms and B goes back, START opens the game's "
        "menu or pauses. C_UP, C_DOWN, C_LEFT and C_RIGHT are the yellow buttons, often the camera. Z is the "
        "trigger under the pad. The stick is the one in the middle of the pad. Its pad has no button for the "
        "console's menu.") + BLUERETRO,
        PadKind::N64_CONTROLLER
    );
    retro(
        GameId::DREAMCAST, "dreamcast", "Dreamcast:ClaudePlays", "Dreamcast", "Dreamcast games",
        std::string("The console is a Sega Dreamcast. In most games A confirms and B goes back, START opens the "
        "game's menu or pauses. L and R are triggers and only pressed fully. Its pad has no button for the "
        "console's menu.") + BLUERETRO,
        PadKind::DREAMCAST_CONTROLLER
    );
    //  The Xbox 360, Remote Play, the iPhone and the PlayStation Classic: a
    //  console of the setup each.
    auto other = [&](GameId id, const char* identifier, const char* category, const char* title, std::string notes, PadKind pad, const char* console){
        GameProfile profile{id, identifier, category, "", title, std::move(notes), pad, false};
        profile.console = console;
        add(std::move(profile));
    };
    other(
        GameId::XBOX_360, "Xbox360:ClaudePlays", "Xbox 360", "Xbox 360 games",
        "The console is an Xbox 360. On it, A usually confirms and B goes back, START opens a game's menu in "
        "many games, and the Guide button (HOME here) the console's own guide. The pad is played through an "
        "adapter (a board that is a Switch pad, passed on as an Xbox 360 pad): LT and RT are only pressed "
        "fully, and there is no rumble.",
        PadKind::XBOX360_CONTROLLER, "xbox360"
    );
    other(
        GameId::PS_REMOTE_PLAY, "PSRemotePlay:ClaudePlays", "PlayStation Remote Play", "PS4 and PS5 games",
        "The console is a PlayStation 4 or 5, played through Remote Play: the picture is its stream on the "
        "computer, and comes a moment late. CROSS usually confirms and CIRCLE goes back (on a Japanese console "
        "the other way round). OPTIONS opens a game's menu, the PS button (HOME here) the console's own. The "
        "pad is a USB gamepad of the computer that the Remote Play client passes on: there is no touchpad, "
        "no motion sensing and no rumble, and L2 and R2 are only pressed fully.",
        PadKind::PS4_CONTROLLER, "psremote"
    );
    other(
        GameId::XBOX_REMOTE_PLAY, "XboxRemotePlay:ClaudePlays", "Xbox Remote Play", "Xbox One and Series games",
        "The console is an Xbox One or an Xbox Series X|S, played through Remote Play: the picture is its "
        "stream on the computer, and comes a moment late. A usually confirms and B goes back. MENU opens a "
        "game's menu, VIEW its map or a second screen in many games. The Xbox button is not passed on. The "
        "pad is an Xbox 360 controller of the computer (a board through an adapter) that Remote Play passes "
        "on: LT and RT are only pressed fully, and there is no rumble.",
        PadKind::XBOXONE_CONTROLLER, "xboxremote"
    );
    other(
        GameId::IPHONE, "iPhone:ClaudePlays", "iPhone", "iPhone apps",
        "The device is an iPhone, worked with a keyboard through Full Keyboard Access (an accessibility "
        "setting): a frame shows which item has the focus. TAB goes to the next item and SHIFT_TAB back, the "
        "arrow keys move between items, SPACE taps the item that has the focus, ESCAPE often goes back or closes "
        "a sheet (where it does not, move the frame to the app's Back button and press SPACE), HOME goes to the "
        "home screen. Games that want touches on the screen itself cannot be played this way: this is "
        "for apps and their menus.",
        PadKind::IPHONE_KEYBOARD, "iphone"
    );
    other(
        GameId::PS_CLASSIC, "PSClassic:ClaudePlays", "PlayStation Classic", "PlayStation Classic games",
        "The console is a PlayStation Classic, which plays games of the first PlayStation. In most games CROSS "
        "confirms and CIRCLE goes back (in Japanese games often the other way round), START opens the game's "
        "menu or pauses. Its pad has no sticks and no button for the console's menu: that is the RESET button "
        "on the console itself, which only a person can press. The pad is played through an adapter (a board "
        "that is a Switch pad, passed on as the PlayStation Classic's own): there is no rumble.",
        PadKind::PSCLASSIC_CONTROLLER, "psclassic"
    );
    other(
        GameId::PS_DIRECT, "PSDirect:ClaudePlays", "PlayStation 4 and 5", "PS4 and PS5 games, direct",
        "The console is a PlayStation 4 or 5. CROSS usually confirms and CIRCLE goes back (on a Japanese console "
        "the other way round). OPTIONS opens a game's menu, the PS button (HOME here) the console's own. The pad "
        "is played through a bought adapter (a Brook Wingman, which takes a Switch pad and plays a PlayStation "
        "controller): a PlayStation 5 takes the Wingman XE in PS4 games only, there is no touchpad, no motion "
        "sensing and no rumble, and L2 and R2 are only pressed fully.",
        PadKind::PS4_CONTROLLER, "psdirect"
    );
    other(
        GameId::XBOX_DIRECT, "XboxDirect:ClaudePlays", "Xbox One and Series", "Xbox One and Series games, direct",
        "The console is an Xbox One or an Xbox Series X|S. A usually confirms and B goes back. MENU opens a "
        "game's menu, VIEW its map or a second screen in many games. The pad is played through a bought adapter "
        "(a Brook Wingman XB 3, which takes a Switch pad and plays an Xbox controller): LT and RT are only "
        "pressed fully, and there is no rumble.",
        PadKind::XBOXONE_CONTROLLER, "xboxdirect"
    );
    other(
        GameId::STEAM, "Steam:ClaudePlays", "Steam Deck and PC", "Steam Deck and PC games",
        "The game runs on a Steam Deck or a PC with Steam. A usually confirms and B goes back. MENU opens a "
        "game's menu, VIEW its map or a second screen in many games, HOME the Steam menu. The pad is the wired "
        "board, a plain USB gamepad that Steam passes on by the places of its buttons, as an Xbox pad's: LT and "
        "RT are only pressed fully, and there is no rumble and no gyro.",
        PadKind::XBOXONE_CONTROLLER, "steam"
    );
    //  A game of the PS4 and PS5 with a tile of its own, played direct: the
    //  quickest route (no stream in between).
    {
        GameProfile gt7{
            GameId::GRAN_TURISMO_7, "GranTurismo7:ClaudePlays", "Gran Turismo 7",
            "Gran Turismo 7", "Gran Turismo 7",
            "This is a racing game on a PlayStation 4 or 5: the left stick steers, R2 accelerates, L2 brakes. In "
            "the menus the d-pad moves, CROSS usually picks and CIRCLE goes back (on a Japanese PS4 the other way "
            "round). The race goes on while the AI thinks: prefer holding a button for a while over many short "
            "presses. To drive the same race again and again (for credits), record one lap with the program Macro "
            "and play it back. The pad is played through a bought adapter (a Brook Wingman, which takes a Switch "
            "pad and plays a PlayStation controller): a PlayStation 5 takes the Wingman XE in PS4 games only, and "
            "L2 and R2 are only pressed fully.",
            PadKind::PS4_CONTROLLER, false
        };
        gt7.console = "psdirect";
        add(std::move(gt7));
    }
    //  A game of the PC with a tile of its own: the wired board as its USB
    //  gamepad, as for "Steam Deck and PC".
    {
        GameProfile forza{
            GameId::FORZA_HORIZON, "ForzaHorizon:ClaudePlays", "Forza Horizon",
            "Forza Horizon", "Forza Horizon",
            "This is Forza Horizon (4, 5 or later), a racing game on a PC with Steam: the left stick steers, RT "
            "accelerates, LT brakes, A is the handbrake in a race and picks in the menus, B goes back, MENU opens "
            "the pause menu and VIEW the map. The race goes on while the AI thinks: prefer holding RT for a while "
            "over many short presses. For a track that is driven unattended, the program Drive on its own holds "
            "the throttle by itself. The pad is the wired board, a plain USB gamepad that Steam passes on as an "
            "Xbox pad: LT and RT are only pressed fully.",
            PadKind::XBOXONE_CONTROLLER, false
        };
        forza.console = "steam";
        add(std::move(forza));
    }
    //  Which game it is, is not known here (a well-known one can be picked,
    //  ClaudePlays_KnownGames.h).
    other(
        GameId::NINTENDO_DS, "NintendoDS:ClaudePlays", "Nintendo DS", "Nintendo DS games",
        "The console is a Nintendo DS with two screens, the lower one a touch screen. In most games A confirms or "
        "talks and B goes back, X or START opens the menu, and the d-pad moves. There are no sticks. Many games save "
        "only from their menu. Closing the console, the microphone and tilting are not possible here.",
        PadKind::NINTENDO_DS, "steam"
    );
    return profiles;
}

}   //  namespace


const GameProfile& game_profile(GameId id){
    //  On the first call: the names of the series are strings of another
    //  file, which have to be there first.
    static const std::map<GameId, GameProfile> profiles = make_profiles();
    return profiles.at(id);
}

bool has_only_claude_plays(GameId id){
    switch (id){
    case GameId::OCTOPATH_TRAVELER_0:
    case GameId::MARIO_KART_8_DELUXE:
    case GameId::MONSTER_HUNTER_STORIES_2:
    //  (Splatoon 3 has a program of its own, Draw a post: it has a tile of
    //  its own, GameOnlyList, with AI Plays, that program and Macro.
    //  Animal Crossing: New Horizons the same, with Wish on stars and Craft in
    //  bulk, Dragon Quest Monsters 4 with Reload Until Found, Pokemon XD and
    //  Pokemon Colosseum with Colosseum Rounds, Red, Blue and Yellow with their
    //  AutoStory, and Gold, Silver and Crystal with theirs and shiny hunts.)
    case GameId::GAME_BOY:
    //  (What these two have besides is a tool of the AI's.)
    case GameId::SUIKA_GAME:
    case GameId::BALATRO:
    case GameId::PLAYSTATION_3:
    case GameId::ORIGINAL_XBOX:
    case GameId::PLAYSTATION_1:
    case GameId::PLAYSTATION_2:
    case GameId::GAMECUBE:
    case GameId::NINTENDO_64:
    case GameId::DREAMCAST:
    case GameId::XBOX_360:
    case GameId::PS_REMOTE_PLAY:
    case GameId::XBOX_REMOTE_PLAY:
    case GameId::IPHONE:
    case GameId::PS_CLASSIC:
    case GameId::PS_DIRECT:
    case GameId::XBOX_DIRECT:
    case GameId::STEAM:
    case GameId::GRAN_TURISMO_7:
        return true;
    default:
        return false;
    }
}

bool is_other_games_choice(GameId id){
    //  They have a tile of their own: Monster Hunter Stories 2 next to the other
    //  games of its series, the other two for the tool that the AI has there.
    if (id == GameId::MONSTER_HUNTER_STORIES_2 || id == GameId::SUIKA_GAME || id == GameId::BALATRO){
        return false;
    }
    const GameProfile& profile = game_profile(id);
    return has_only_claude_plays(id) && profile.console == "switch" && !profile.built_in_mgba;
}

std::vector<std::string> consoles_of_list(const std::string& list_name){
    //  The app with the GameCube's games is for the Switch 2 only. The programs
    //  of Pokemon XD play it on a GameCube too.
    if (list_name == game_profile(GameId::POKEMON_XD).title){
        return {"switch2", "gamecube"};
    }
    //  Shiny Jirachi plays Ruby and Sapphire on a GameCube. (Which of their
    //  programs is for which console: consoles_of_program(), AIPlaysAll_Home.h.)
    if (list_name == game_profile(GameId::RUBY_SAPPHIRE_EMERALD).title){
        return {"switch", "switch2", "gamecube"};
    }
    //  A DS or 3DS with the boards built in, and an emulator on this computer (a
    //  virtual controller plays that, as for a game of the PC).
    if (list_name == game_profile(GameId::NINTENDO_DS).title){
        return {"3ds", "steam"};
    }
    for (GameId id : all_games()){
        const GameProfile& profile = game_profile(id);
        //  (A game of another console with programs of its own, Forza Horizon,
        //  has a list of its name too.)
        if (profile.console != "switch" && id != GameId::OTHER_GAMES && profile.title == list_name){
            return {profile.console};
        }
    }
    return {};
}

const std::vector<GameId>& all_games(){
    static const std::vector<GameId> games{
        GameId::POKEMON_HOME,
        GameId::LETS_GO,
        GameId::SWORD_SHIELD,
        GameId::BRILLIANT_DIAMOND_SHINING_PEARL,
        GameId::LEGENDS_ARCEUS,
        GameId::SCARLET_VIOLET,
        GameId::LEGENDS_ZA,
        GameId::POKOPIA,
        GameId::RUBY_SAPPHIRE_EMERALD,
        GameId::RED_BLUE_YELLOW,
        GameId::GOLD_SILVER_CRYSTAL,
        GameId::GAME_BOY,
        GameId::ZELDA_TOTK,
        GameId::ZELDA_BOTW,
        GameId::MONSTER_HUNTER_RISE,
        GameId::MONSTER_HUNTER_XX,
        GameId::MONSTER_HUNTER_STORIES_2,
        GameId::NEW_POKEMON_SNAP,
        GameId::PAPER_MARIO_TTYD,
        GameId::OCTOPATH_TRAVELER_0,
        GameId::MARIO_KART_8_DELUXE,
        GameId::INAZUMA_ELEVEN_VICTORY_ROAD,
        GameId::SPLATOON_3,
        GameId::SPLATOON_RAIDERS,
        GameId::MEGA_MAN_BATTLE_NETWORK_5,
        GameId::MEGA_MAN_STAR_FORCE,
        GameId::ANIMAL_CROSSING_NEW_HORIZONS,
        GameId::POKEMON_XD,
        GameId::DRAGON_QUEST_MONSTERS_4,
        GameId::SUIKA_GAME,
        GameId::BALATRO,
        GameId::OTHER_GAMES,
        GameId::PLAYSTATION_3,
        GameId::ORIGINAL_XBOX,
        GameId::PLAYSTATION_1,
        GameId::PLAYSTATION_2,
        GameId::GAMECUBE,
        GameId::POKEMON_COLOSSEUM,
        GameId::NINTENDO_64,
        GameId::DREAMCAST,
        GameId::XBOX_360,
        GameId::PS_REMOTE_PLAY,
        GameId::XBOX_REMOTE_PLAY,
        GameId::IPHONE,
        GameId::PS_CLASSIC,
        GameId::PS_DIRECT,
        GameId::XBOX_DIRECT,
        GameId::STEAM,
        GameId::GRAN_TURISMO_7,
        GameId::FORZA_HORIZON,
        GameId::NINTENDO_DS,
    };
    return games;
}



}
}
}

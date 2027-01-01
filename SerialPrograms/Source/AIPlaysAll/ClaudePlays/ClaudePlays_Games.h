/*  AIPlaysAll AI Plays: the games
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the program "AI Plays" of each game's list tells Claude about
 *  its game, and "Other Games" for whatever else is on the screen.
 *  (FireRed and LeafGreen have an AI Plays of their own, with the
 *  routines of the AutoStory: VideoGames/PokemonFRLG/Programs/ClaudePlays.)
 *
 *  Every game that is added to the program gets an AI Plays: a GameId and
 *  a profile here, and either a list of its own in VideoGames/ (like
 *  ZeldaTotK) or, while it has no programs, an entry in
 *  has_only_claude_plays(): it has no tile on the page with the games then,
 *  and is a choice of the option "Game" of AI Plays in Other Games. (Or it
 *  gets a GameOnlyList in PanelLists.cpp and a line in
 *  is_other_games_choice(), like Monster Hunter Stories 2: a tile with AI
 *  Plays and Macro.) The notes of a profile say only what is certain.
 *
 *  No Qt in this header.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_Games_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_Games_H

#include <string>
#include <vector>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


enum class GameId{
    OTHER_GAMES,
    POKEMON_HOME,
    LETS_GO,
    SWORD_SHIELD,
    BRILLIANT_DIAMOND_SHINING_PEARL,
    LEGENDS_ARCEUS,
    SCARLET_VIOLET,
    LEGENDS_ZA,
    POKOPIA,
    RUBY_SAPPHIRE_EMERALD,
    //  The Game Boy's Pokemon games, a tile each like every Pokemon game: the
    //  mGBA built into the program plays them (AIPlaysAll_MgbaBuiltIn.h), on
    //  the file that the user chooses (ClaudePlays_EasyStart.h).
    RED_BLUE_YELLOW,
    GOLD_SILVER_CRYSTAL,
    ZELDA_TOTK,
    OCTOPATH_TRAVELER_0,
    MARIO_KART_8_DELUXE,
    //  The two Mega Man collections of the Switch that have programs of
    //  their own: Battle Network 5 (AIPlaysAll_BattleNetwork5.h) and the
    //  three Star Force games (AIPlaysAll_StarForce.h).
    MEGA_MAN_BATTLE_NETWORK_5,
    MEGA_MAN_STAR_FORCE,
    SPLATOON_3,
    SPLATOON_RAIDERS,
    ANIMAL_CROSSING_NEW_HORIZONS,
    //  Inazuma Eleven: Victory Road, a tile of its own on the Switch
    //  (Repeat matches, Ryry Noodles and Hecaton Stairway,
    //  AIPlaysAll_InazumaEleven.h).
    INAZUMA_ELEVEN_VICTORY_ROAD,
    //  Whatever game a PlayStation 3 shows: the list of that console.
    PLAYSTATION_3,
    //  Whatever game an original Xbox shows: the list of that console.
    ORIGINAL_XBOX,
    //  The consoles of BlueRetro, each with a list of its own: a wireless board
    //  plays a Switch Pro Controller to a BlueRetro adapter (an ESP32 in
    //  the console's controller port), which passes it on as the console's
    //  own pad. Each is a console of the setup: "ps1", "ps2", "gamecube",
    //  "n64" and "dreamcast".
    PLAYSTATION_1,
    PLAYSTATION_2,
    GAMECUBE,
    NINTENDO_64,
    DREAMCAST,
    //  An Xbox 360: the wired board through a Pico with OGX-Mini-2026 (or,
    //  on a console with UsbdSecPatch, OGX-Mini) in its XInput mode.
    XBOX_360,
    //  A PlayStation 4 or 5, and an Xbox One or Series, through Remote Play
    //  on the computer: the wired board is a USB gamepad of the computer,
    //  which the Remote Play client passes on.
    PS_REMOTE_PLAY,
    XBOX_REMOTE_PLAY,
    //  An iPhone, worked with a keyboard (the wired board as HID: Keyboard)
    //  through Full Keyboard Access.
    IPHONE,
    //  A PlayStation Classic: the wired board through a Pico with OGX-Mini
    //  in its PlayStation Classic mode.
    PS_CLASSIC,
    //  A PlayStation 4 or 5, and an Xbox One or Series, straight from the
    //  wired board through a bought licensed adapter (a Brook Wingman XE or
    //  XB 3), which takes a Switch pad and answers the console's check.
    PS_DIRECT,
    XBOX_DIRECT,
    //  A Steam Deck or a PC with Steam: the wired board as a plain USB
    //  gamepad, which Steam takes by the places of its buttons.
    STEAM,
    //  Gran Turismo 7, a tile of its own on the PS4 and PS5 played direct
    //  (the quickest route, through a Brook Wingman XE).
    GRAN_TURISMO_7,
    //  The Legend of Zelda: Breath of the Wild, a tile of its own on the
    //  Switch (Snowball bowling, AIPlaysAll_ZeldaBotW.h).
    ZELDA_BOTW,
    //  The two GameCube games in Orre, each with programs of its own
    //  (AIPlaysAll_PokemonOrre.h). Pokemon XD is on the Switch 2 too, in the
    //  GameCube app of Nintendo Switch Online: AI Plays plays it there.
    POKEMON_XD,
    //  On a GameCube, with a BlueRetro adapter.
    POKEMON_COLOSSEUM,
    //  Dragon Quest Monsters: The Withered World (Dragon Quest Monsters 4), a
    //  tile of its own on the Switch (Reload Until Found, Monster Marathons
    //  and Auto-Battle Training, AIPlaysAll_DragonQuestMonsters.h).
    DRAGON_QUEST_MONSTERS_4,
    //  Forza Horizon, a tile of its own on the PC (the console "Steam Deck
    //  and PC"), with Drive on its own (AIPlaysAll_Forza.h).
    FORZA_HORIZON,
    //  Monster Hunter Rise (with Sunbreak) and Monster Hunter XX, outside
    //  Japan Generations Ultimate: a tile each on the Switch, with programs of
    //  their own (AIPlaysAll_MonsterHunter.h).
    MONSTER_HUNTER_RISE,
    MONSTER_HUNTER_XX,
    //  Monster Hunter Stories 2: a role-playing game with turns, so the AI has
    //  the time to think. A tile of its own on the Switch, next to the other
    //  two, with AI Plays and Macro only.
    MONSTER_HUNTER_STORIES_2,
    //  New Pokemon Snap (Photo rounds, AIPlaysAll_PokemonSnap.h) and Paper
    //  Mario: The Thousand-Year Door (Level Trainer, AIPlaysAll_PaperMario.h),
    //  a tile each on the Switch.
    NEW_POKEMON_SNAP,
    PAPER_MARIO_TTYD,
    //  Whatever other game of a Game Boy, a Game Boy Color or a Game Boy
    //  Advance, in the emulator of Red/Blue/Yellow and Gold/Silver/Crystal.
    GAME_BOY,
    //  Suika Game and Balatro, a tile each on the Switch: AI Plays has a tool
    //  of its own for each of them there (ClaudePlays_ScreenExperts.h).
    SUIKA_GAME,
    BALATRO,
    //  Whatever game of a Nintendo DS (Pokemon Platinum, Black 2, ...): in the
    //  user's own emulator, whose window is the video input, or on a real DS or
    //  3DS with the boards built in (ClaudePlays_DualScreen.h).
    NINTENDO_DS,
};

//  The controller the game's programs use.
enum class PadKind{
    PRO_CONTROLLER,
    RIGHT_JOYCON,
    //  A PlayStation 3 controller, by its own names: a wired board that the
    //  console sees as a plain USB gamepad (ClaudePlays_AnyGame.h,
    //  ps3_controller_layout()).
    PS3_CONTROLLER,
    //  An original Xbox controller, by its own names: the same board,
    //  through a Raspberry Pi Pico with OGX-Mini (xbox_controller_layout()).
    XBOX_CONTROLLER,
    //  The pads of the retro consoles, by their own names: a wireless board
    //  (a Switch Pro Controller) through a BlueRetro adapter, which maps
    //  the buttons by where they are on the pad.
    PS1_CONTROLLER,
    PS2_CONTROLLER,
    GAMECUBE_CONTROLLER,
    N64_CONTROLLER,
    DREAMCAST_CONTROLLER,
    //  An Xbox 360 controller (OGX-Mini in XInput mode).
    XBOX360_CONTROLLER,
    //  A DualShock 4 or DualSense, and an Xbox One or Series controller, as
    //  a Remote Play client on the computer takes the wired board.
    PS4_CONTROLLER,
    XBOXONE_CONTROLLER,
    //  A keyboard (the wired board as HID: Keyboard), for an iPhone with
    //  Full Keyboard Access.
    IPHONE_KEYBOARD,
    //  The pad of the PlayStation Classic (OGX-Mini in its PlayStation
    //  Classic mode): the first PlayStation's, without sticks.
    PSCLASSIC_CONTROLLER,
    //  The eight buttons of a Game Boy: the mGBA built into the program takes
    //  them from the Pro Controller (START is its PLUS, SELECT its MINUS).
    GAME_BOY,
    //  Those of a Game Boy Advance: L and R as well. Which of the two a game
    //  has goes by the cartridge that runs (pad_that_runs(),
    //  ClaudePlays_EasyStart.h).
    GAME_BOY_ADVANCE,
    //  Those of a Nintendo DS, by the names of the Pro Controller (START is its
    //  PLUS, SELECT its MINUS): the user assigns them in the emulator. The touch
    //  screen is a tool of its own (ClaudePlays_DualScreen.h).
    NINTENDO_DS,
};

struct GameProfile{
    GameId id;
    //  The program's identifier: "PokemonSV:ClaudePlays".
    std::string identifier;
    //  The category of the game's programs: "Pokemon SV" (with the accent).
    std::string category;
    //  For Claude: "Pokemon Scarlet or Violet". Empty for OTHER_GAMES.
    std::string name;
    //  For the user, in the program's description: "Pokemon Scarlet and
    //  Violet".
    std::string title;
    //  For Claude: the controls and what else helps, as far as they are
    //  certain. The buttons on the screen are what counts.
    std::string notes;
    PadKind pad = PadKind::PRO_CONTROLLER;
    //  The game's other programs have a routine that saves the game (the
    //  program wires it to the tool save_game).
    bool save_routine = false;
    //  The console the game is played on: the code of the setup's console
    //  ("switch" stands for both Switches, see AIPlaysAll_Home.h; "mgba" for
    //  the emulator built into the program).
    std::string console = "switch";
    //  The mGBA built into the program plays it, with a Pro Controller.
    bool built_in_mgba = false;
};

const GameProfile& game_profile(GameId id);
//  All of them, in the order of the list of games.
const std::vector<GameId>& all_games();

//  The games that have a list of their own with nothing in it but Claude
//  Plays (no program for the game itself yet): the list is made by
//  GameOnlyList (ClaudePlays_Program.h).
bool has_only_claude_plays(GameId id);

//  The games of the Switch among those: the choices of the option "Game" of
//  Other Games. (The list of another console is a tile of its own, and so are
//  the Pokemon games that the built-in mGBA plays and Monster Hunter Stories 2.)
bool is_other_games_choice(GameId id);

//  The consoles of a list of games by its name, when the list is one of a
//  game here that is not played on the Switch: {"ps3"}, {"xbox"}, {"gamecube"},
//  {"xbox360"}, {"psremote"}, {"xboxremote"}, {"iphone"}, {"psclassic"},
//  {"psdirect"}, {"xboxdirect"} or {"steam"}, and {"mgba"} for the games of the
//  built-in mGBA. Pokemon XD is on two: {"switch2", "gamecube"}, and so are the
//  DS games: {"3ds", "steam"} (an emulator on this computer). Empty: not one of
//  them.
std::vector<std::string> consoles_of_list(const std::string& list_name);

//  The name of the list of games "Other Games".
extern const char* const OTHER_GAMES_LIST;



}
}
}
#endif

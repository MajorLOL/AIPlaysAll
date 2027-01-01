/*  Pokemon RSE Autostory Battles
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The battles of the Emerald story, fought with one Pokemon: what the
 *  screen shows (the text box, the menu, the FIGHT menu, the health boxes, the
 *  window with the stats after a level, the list of moves), what the text says,
 *  and the player that goes on from there: which move to use, running from
 *  wild Pokemon, learning moves, the evolution, a lost battle. Which move is
 *  used and which are learned is decided by PokemonRSE_AutoStoryFight.h.
 *
 *  Every place and color is that of the game's own data, from the
 *  decompilation (pret/pokeemerald), in GBA pixels (240 x 160):
 *      src/battle_bg.c             the windows (gStandardBattleWindowTemplates)
 *      src/battle_message.c        their text and colors, the words
 *      src/battle_interface.c      the health boxes
 *      src/battle_script_commands.c    YES/NO, the window with the stats
 *      src/pokemon_summary_screen.c    the list of moves
 *  Ruby and Sapphire have the same battles and words, but draw some of it
 *  elsewhere and in another way (pret/pokeruby): StoryGame says which game it is.
 *
 *  Experimental: tested against a made-up battle with the game's screens, not
 *  yet on a real Switch.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_AutoStoryBattle_H
#define PokemonAutomation_PokemonRSE_AutoStoryBattle_H

#include <stdint.h>
#include <functional>
#include <string>
#include <vector>
#include "Common/Cpp/Color.h"
#include "AIPlaysAll/AIPlaysAll_FightRecap.h"

namespace PokemonAutomation{

template <typename Type> class ControllerContext;
class ImageViewRGB32;
class ImageRGB32;

namespace NintendoSwitch{

class ConsoleHandle;
class ProController;
using ProControllerContext = ControllerContext<ProController>;

namespace PokemonRSE{


//  Whose screens are read. What is not told a game reads Emerald's.
enum class StoryGame{
    EMERALD,
    RUBY_SAPPHIRE,      //  the two are the same
};


////////////////////////////////////////////////////////////////////////////////
//  The player

struct StoryBattleSettings{
    std::string label;          //  for the log
    std::string starter;        //  "TREECKO", "TORCHIC", "MUDKIP"
    int level = 5;              //  the lead's level now
    bool run_from_wild = true;  //  false while training
    //  WALLY's battle with RALTS: the game plays, only the texts are turned.
    //  What is read of the Pokemon says nothing about the lead.
    bool watch = false;
    //  With "starter" empty the lead is any Pokemon (the Level Trainer): it
    //  has the name that its health box shows, and forgets no move for a new
    //  one. Here its species as the last battle reported it, "": not known.
    std::string lead;
    StoryGame game = StoryGame::EMERALD;
};

//  What is known of the lead's moves. Kept between battles.
struct StoryBattleMemory{
    //  The names in the FIGHT menu, "" for a free slot. Only when moves_read.
    std::string moves[4];
    bool moves_read = false;
    //  Used since the last heal, put right by the color of the PP in the FIGHT menu.
    int pp_used[4] = {0, 0, 0, 0};
    //  How the four names looked when they were read (read again when that changed).
    std::vector<uint8_t> look;
    //  A level in the own health box that did not fit and that only the text
    //  recognition read: it counts when the next battle reads it too.
    int doubtful_level = 0;

    //  The party was healed: all PP are back.
    void healed();
    //  The lead learned a move somewhere else: read them again.
    void forget_moves();
    int pp_left(int slot) const;
};

//  The moves that do damage have a quarter of their PP or less left together.
bool low_on_damage_pp(const StoryBattleMemory& memory, int* left = nullptr, int* total = nullptr);

enum class StoryBattleEnd{
    WON,        //  the battle is over, and the lead neither ran nor fainted
    RAN,        //  ran away (or the wild Pokemon did)
    LOST,       //  the only Pokemon fainted: the screens after that are still to come
};

struct StoryBattleReport{
    StoryBattleEnd end = StoryBattleEnd::WON;
    int level = 0;                      //  the lead's level after the battle
    //  The lead is not of the family of the starter: the name that its health
    //  box has ("MUDKIP"). "": it is, or the name was not surely read.
    std::string other_lead;
    bool wild = false;
    std::vector<std::string> foes;      //  species, as the game writes them
    std::vector<std::string> fainted;   //  those of them that were seen to faint
    std::vector<std::string> moves;     //  the moves of the turns ("TACKLE")
    double hp_left = 1;                 //  the lead's HP bar, 0 to 1
    double hp_lost = -1;                //  how much of it the battle cost, -1: not known
    bool low_pp = false;                //  low_on_damage_pp()
    int levels_gained = 0;
    //  The level is that of the own health box, not only counted.
    bool level_read = false;
    //  Without a starter in the settings: the lead's species, "": not read (a
    //  nickname).
    std::string lead;
};

//  A battle that starts now or has started, until the overworld is back (or
//  the lead has fainted). "level_changed" is called for each "grew to LV. N!",
//  and when the health box shows another level, a lower one too.
//  Fails (OperationFailedException) if no battle comes or if it is stuck.
StoryBattleReport run_story_battle(
    ConsoleHandle& console, ProControllerContext& context,
    const StoryBattleSettings& settings, StoryBattleMemory& memory,
    const std::function<void(int level)>& level_changed
);

//  The battle, for the overview of it on the stream (AIPlaysAll_FightRecap.h).
//  "where": the label of the battle, "starter": StoryBattleSettings::starter.
AIPlaysAll::FightRecap::Fight fight_of(
    const StoryBattleReport& report, const std::string& where, const std::string& starter
);


enum class StoryLearnEnd{
    LEARNED,
    NOT_LEARNED,    //  refused, not possible, or known already
    NOTHING,        //  no words about a move came
};

//  A TM or HM was used on the lead, or someone teaches it a move: from "X wants
//  to learn the move Y" (or "X learned Y!") until the text about it is over.
//  "move": the name of the move if it is known ("ROCK SMASH"), else "" and it is
//  read. The move to forget is that of StoryFight::forget_slot().
StoryLearnEnd run_story_learn(
    ConsoleHandle& console, ProControllerContext& context,
    const std::string& starter, StoryBattleMemory& memory, const std::string& move
);


////////////////////////////////////////////////////////////////////////////////
//  What the screen shows. Open for the tests.

namespace StoryBattleScreen{

enum class Screen{
    OTHER,          //  none of these: the field, a fade, a change of screens
    BLACK,
    TEXT,           //  the battle's text box (also in the evolution)
    ACTION_MENU,    //  FIGHT, BAG, POKEMON, RUN
    FIGHT_MENU,
    YES_NO,         //  the text box with a YES/NO window
    STATS,          //  the window with the stats after a new level
    MOVE_LIST,      //  the summary: which move to forget
    WHITE_TEXT,     //  the white text box: the field, the party menu
    WHITE_YES_NO,
};
const char* screen_name(Screen screen);

struct Picture{
    Screen screen = Screen::OTHER;
    //  Where the cursor is: menus 0 1 / 2 3, YES/NO 0 1, the list 0 to 4.
    //  -1: not seen (the frame around a move in the list blinks).
    int cursor = -1;
    //  The text waits for a button.
    bool arrow = false;
};
Picture read_picture(const ImageViewRGB32& frame, StoryGame game = StoryGame::EMERALD);

//  The filled part of an HP bar, 0 to 1. -1: the health box is not there. (The
//  boxes and their bars are the same in all three games.)
double read_foe_hp(const ImageViewRGB32& frame);
double read_own_hp(const ImageViewRGB32& frame);
//  The level in a health box by the shape of its digits, without text
//  recognition. 0: not there or not clear.
int read_foe_level(const ImageViewRGB32& frame, StoryGame game = StoryGame::EMERALD);
int read_own_level(const ImageViewRGB32& frame, StoryGame game = StoryGame::EMERALD);

//  The color of the PP of the move at the cursor of the FIGHT menu, in the
//  game's own steps (GetCurrentPPToMaxPPState). Emerald only: Ruby and Sapphire
//  have one color for all.
enum class PpColor{ UNKNOWN, PLENTY, HALF, QUARTER, EMPTY };
PpColor read_pp_color(const ImageViewRGB32& frame);
//  The number of PP left that fits the color best, for "left" as counted.
int pp_from_color(PpColor color, int max_pp, int left);
//  Ruby and Sapphire: the PP of the move at the cursor by the shape of the
//  digits ("8/35"). False: not there or not clear.
bool read_pp_numbers(const ImageViewRGB32& frame, int& left, int& max_pp);

//  Ruby and Sapphire: the line of the start menu that has the red outline, from
//  0 (-1: none), and how many lines it has, five to eight (0: not there).
int read_start_menu_row(const ImageViewRGB32& frame);
int read_start_menu_lines(const ImageViewRGB32& frame);

//  Letters as black on white in the full resolution, and as one byte per GBA
//  pixel (to see if they changed).
enum class Letters{
    BATTLE_TEXT,    //  white, in the battle's text box
    WHITE_BOX_TEXT, //  dark, in the white text box
    FOE_NAME,
    FOE_LEVEL,
    OWN_NAME,
    OWN_LEVEL,
    MOVE_1, MOVE_2, MOVE_3, MOVE_4,         //  the FIGHT menu
    LIST_1, LIST_2, LIST_3, LIST_4, LIST_5, //  the list of moves, the new one last
};
ImageRGB32 letters_picture(const ImageViewRGB32& frame, Letters what, StoryGame game = StoryGame::EMERALD);
std::vector<uint8_t> letters_look(const ImageViewRGB32& frame, Letters what, StoryGame game = StoryGame::EMERALD);
//  Read them (OCR), lower case.
std::string read_letters(const ImageViewRGB32& frame, Letters what, StoryGame game = StoryGame::EMERALD);

}


////////////////////////////////////////////////////////////////////////////////
//  What the text says. Open for the tests.

namespace StoryBattleText{

enum class Kind{
    OTHER,
    WILD_APPEARED,      //  name
    TRAINER,            //  "... would like to battle!"
    SENT_OUT,           //  name
    USED,               //  name: the move, if it is one
    NO_EFFECT,          //  "It doesn't affect ..."
    FAILED,             //  "But it failed!", "But it had no effect!"
    MISSED,             //  "... attack missed!", "... avoided the attack!": the next one may hit
    HELD_BACK,          //  "... is fast asleep.", "... It can't move!", ...: no move this turn
    NO_PP,              //  "There's no PP left for this move!"
    NO_MOVES,           //  "... has no moves left!": STRUGGLE comes by itself
    REFUSED,            //  disabled, TAUNT, IMPRISON, CHOICE BAND
    REFUSED_ONCE,       //  TORMENT: not twice in a row
    CANNOT_ESCAPE,      //  "Can't escape!": the next try may do it
    TRAPPED,            //  no try will do it (ARENA TRAP, MEAN LOOK, a trainer, PROF. BIRCH)
    TRAINER_NO_RUN,     //  "There's no running from a TRAINER battle!"
    ESCAPED,            //  "Got away safely!", "... fled ..."
    FAINTED,
    OUT_OF_POKEMON,     //  "... is out of usable POKeMON!", "... whited out!"
    LEVEL_UP,           //  number: the level
    OFFERED,            //  "... is trying to learn X.": name
    DELETE_QUESTION,    //  "Delete a move to make room for X?": name
    STOP_QUESTION,      //  "Stop learning X?"
    WHICH_MOVE,         //  "Which move should be forgotten?"
    LEARNED,            //  name
    NOT_LEARNED,
    NOT_POSSIBLE,       //  "... are not compatible", "... already knows X."
    HM_KEPT,            //  "HM moves can't be forgotten now."
    EVOLVING,
    EVOLVED,            //  name: into what
    CHANGE_QUESTION,    //  "Will X change POKeMON?"
    TRAINER_BEATEN,     //  "Player defeated ...", "... got X for winning!"
};

//  About whom the text is.
enum class Who{ UNKNOWN, OWN, FOE };

struct Message{
    Kind kind = Kind::OTHER;
    Who who = Who::UNKNOWN;
    std::string name;       //  as the game writes it, "" if not recognized
    int number = 0;
};
//  "text": what was read, any case. "own": the names of the lead ("MUDKIP").
Message understand(const std::string& text, const std::vector<std::string>& own);

//  The move / the species that a read name stands for ("" if none is near
//  enough): "nud-slap" -> "MUD-SLAP". "likely" is tried first.
std::string closest_move(const std::string& read, const std::vector<std::string>& likely = {});
std::string closest_species(const std::string& read);
//  A starter of Emerald or what it evolves into, "" if that is not sure. The
//  small letters of the health box: "MUDKIP" reads as "hudkif".
std::string sure_starter(const std::string& read);
//  The level in "Lv12" / "LV. 12!", 0 if there is none.
int read_level(const std::string& read);

}


}
}
}
#endif

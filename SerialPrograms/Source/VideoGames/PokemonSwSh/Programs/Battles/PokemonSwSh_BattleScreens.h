/*  PokemonSwSh Battles: what is on the screen
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the Battle Tower and the Champion Cup see: the battle menu, the list of
 *  moves, the list of the Pokemon, texts, questions and fades.
 *
 *  Held to a real picture: the battle menu of a wild battle and of the Max Lair,
 *  the HP bars of a wild battle, text boxes, a question above a text box, and the
 *  list of the Pokemon as the X menu shows it. The list of moves uses the places
 *  that Auto Max Lair reads. Not seen on a real screen: the list of the Pokemon
 *  in a battle, an empty HP bar, and the words on how effective a move is.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_BattleScreens_H
#define PokemonAutomation_PokemonSwSh_BattleScreens_H

#include <stddef.h>
#include <stdint.h>
#include <array>
#include <optional>
#include <string>

namespace PokemonAutomation{
    class ImageViewRGB32;
    class Logger;
    class VideoOverlay;
namespace NintendoSwitch{
namespace PokemonSwSh{


constexpr size_t BATTLE_MOVES = 4;
constexpr size_t BATTLE_PARTY = 6;


enum class BattleScene{
    //  Nothing that is known here: an animation, or a screen that nobody saw yet.
    OTHER,
    FADE,
    TEXT,
    //  A text box with a list of answers above it.
    QUESTION,
    //  A list of answers without a text box.
    CHOICE,
    //  Fight, Pokemon, (Bag,) Run.
    MENU,
    MOVES,
    //  The list of the Pokemon.
    PARTY,
    //  The Y-Comm icon: the player can walk.
    LOBBY,
};

struct BattleView{
    BattleScene scene = BattleScene::OTHER;
    //  The row that the cursor is on, from the top (MENU, MOVES and PARTY), and
    //  how many rows there are (MENU only: four, or three without the Bag).
    size_t row = 0;
    size_t rows = 0;
    //  The white text box of people outside of a battle (TEXT and QUESTION). Some
    //  of them have the dark one, which battles have too.
    bool talk = false;
    //  0 to 1. Negative: not read.
    double own_hp = -1;
    double opponent_hp = -1;
    std::array<double, BATTLE_PARTY> party_hp{-1, -1, -1, -1, -1, -1};

    bool operator==(const BattleView&) const = default;
};

BattleView read_battle_view(VideoOverlay& overlay, const ImageViewRGB32& frame);

//  Whether a second HP bar shows beside the one of the opponent or the player: a
//  double battle. That it is beside them is a guess: no real picture of one was
//  there to look at.
bool shows_double_battle(const ImageViewRGB32& frame);


//  What the game says under the name of a move.
enum class MoveEffect{
    UNKNOWN,
    NO_EFFECT,
    NOT_VERY,
    EFFECTIVE,
    SUPER,
};

struct BattleMoveInfo{
    //  Negative: not read.
    int pp = -1;
    MoveEffect effect = MoveEffect::UNKNOWN;
};
using BattleMoves = std::array<BattleMoveInfo, BATTLE_MOVES>;

//  Reads the PP and the words on how effective each move is, from a frame with
//  the list of moves. Slow (OCR). Without "words" only the PP: the words are
//  only known in English.
BattleMoves read_battle_moves(Logger& logger, const ImageViewRGB32& frame, bool words = true);

//  The text of the text box. Slow (OCR).
std::string read_battle_text(const ImageViewRGB32& frame);


//  The words on a move, from what the OCR made of its row. Only the English
//  words are known.
MoveEffect parse_move_effect(const std::string& text);

//  The amount in "You got 9,600 for winning!", in any language: the largest
//  number of at least three digits, with or without marks between the thousands.
std::optional<uint32_t> parse_battle_money(const std::string& text);

//  What the game says to the loser, such as "You gave 4,200 to the winner...". Only
//  the English texts are known.
bool says_battle_lost(const std::string& text);

//  The points for a Pokemon that fainted, such as "gained 2,103 Exp. Points!". Their
//  number is no money. Only the English words are known.
bool says_experience(const std::string& text);

//  A price in BP, such as "That will be 25 BP": the desk where they are spent. The
//  unit is that of the game in English, Japanese, Chinese and Korean (BP), German
//  (GP), French (PCo), Spanish (PB) and Italian (PL).
bool has_price_in_bp(const std::string& text);



}
}
}
#endif

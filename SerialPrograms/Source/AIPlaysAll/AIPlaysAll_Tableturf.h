/*  AIPlaysAll Splatoon 3: Tableturf Battle
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A player for Tableturf Battle, the card game of Splatoon 3, in the list
 *  of Splatoon 3 (its own tile, ClaudePlays::GameOnlyList). The rules, as
 *  the game explains them:
 *
 *    - Twelve turns. Each turn both players pick a card of the four in hand
 *      and place it at once; the hand is filled up again from the deck.
 *    - A card is a shape of squares with one special square. It is placed
 *      on empty squares only, and touches (also diagonally) the player's own
 *      ink. It can be turned.
 *    - A special attack places a card on top of ink too (not on walls or
 *      special squares) and touches the player's own special square; it costs
 *      the card's special points.
 *    - A special square of the player's that has no empty square around it
 *      gives a special point. Passing discards a card and gives one too.
 *    - The most squares at the end wins.
 *
 *  The program:
 *
 *    1. Reads the board from the picture: a grid of squares whose first and
 *       last centres are options (they differ per stage), each square sorted
 *       by its colour (read_board()). The squares of the four cards in hand
 *       the same way, an 8 by 8 grid each (read_card()).
 *    2. Picks the move that inks the most squares and moves forward,
 *       counting special squares that will give a point (best_move()); with
 *       no move, it passes.
 *    3. Picks the card, then looks where the game shows it on the board
 *       (the squares that changed), moves it with the d-pad and turns it
 *       until it is where the move wants it, and places it with A.
 *
 *  The idea of AutoTableTurf (no code of it: it is GPL). Its fault, "unable
 *  to detect turn start" when the picture fell behind, is why a turn starts
 *  here only when the hand has been read the same twice in a row.
 *
 *  Experimental: not tried on a Switch. The colours and the places on the
 *  screen are guesses until a picture of the game confirms them: start with
 *  "Only read" to see in the log what the program reads.
 *
 *  The rules and the reading have no controller, and are tested
 *  (add_tests_Tableturf()).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Tableturf_H
#define PokemonAutomation_AIPlaysAll_Tableturf_H

#include <cstdint>
#include <string>
#include <vector>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/FloatingPointOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Panels/PanelTools.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"

namespace PokemonAutomation{

class ImageViewRGB32;

namespace AIPlaysAll{


//  A square of the board.
enum class TurfCell : uint8_t{
    OUTSIDE,        //  not part of the stage (a wall, or off the board)
    EMPTY,
    MINE,
    MINE_SPECIAL,
    THEIRS,
    THEIRS_SPECIAL,
};
char turf_cell_letter(TurfCell cell);

struct TurfBoard{
    int width = 0;
    int height = 0;
    std::vector<TurfCell> cells;

    TurfBoard() = default;
    TurfBoard(int w, int h, TurfCell fill = TurfCell::EMPTY)
        : width(w), height(h), cells((size_t)w * h, fill)
    {}
    bool inside(int x, int y) const{
        return x >= 0 && y >= 0 && x < width && y < height;
    }
    TurfCell at(int x, int y) const{
        return inside(x, y) ? cells[(size_t)y * width + x] : TurfCell::OUTSIDE;
    }
    void set(int x, int y, TurfCell cell){
        cells[(size_t)y * width + x] = cell;
    }
    size_t count(TurfCell cell) const;
    //  One line a row, a letter a square (turf_cell_letter()).
    std::string text() const;
};

struct TurfSquare{
    int x;
    int y;
    bool special;
};

//  A card: its squares, from its top left corner, one of them special.
struct TurfCard{
    std::vector<TurfSquare> squares;
    bool empty() const{ return squares.empty(); }
};

//  The card turned a quarter clockwise "turns" times (0 to 3), its top left
//  at 0, 0 again.
TurfCard turned(const TurfCard& card, int turns);

//  A move: a card of the hand, turned, its top left at x, y; or a pass.
struct TurfMove{
    bool pass = true;
    bool special_attack = false;
    int card = 0;
    int turns = 0;
    int x = 0;
    int y = 0;
    int score = 0;
};

//  Whether the card fits there (a normal placement, or a special attack).
bool turf_fits(const TurfBoard& board, const TurfCard& card, int x, int y, bool special_attack);

//  The board after the move (only the player's own ink: the opponent's
//  card is not known before).
TurfBoard turf_after(const TurfBoard& board, const TurfCard& card, int x, int y);

//  The best move for the hand: the most squares inked, then the furthest
//  up the board (the opponent starts at the top), then special squares that
//  will give a point. Special attacks only with "special_points" for them
//  ("costs": the special points of each card, 0 = never as a special).
TurfMove best_move(
    const TurfBoard& board, const std::vector<TurfCard>& hand,
    int special_points, const std::vector<int>& costs
);

//  The squares of the board that the card would cover.
std::vector<std::pair<int, int>> turf_covered(const TurfCard& card, int x, int y);


//  Where the board is in the picture: the centres of its top left and its
//  bottom right square, as fractions of the picture, and its size.
struct TurfGrid{
    double first_x;
    double first_y;
    double last_x;
    double last_y;
    int columns;
    int rows;
};

//  The colour of a square, sorted.
TurfCell turf_cell_of_colour(uint32_t argb);

//  The board in the picture.
TurfBoard read_turf_board(const ImageViewRGB32& image, const TurfGrid& grid);

//  A card in hand: its 8 by 8 grid in the picture (the centres of its first
//  and last square). Yellow is a square, orange the special one.
TurfCard read_turf_card(const ImageViewRGB32& image, const TurfGrid& grid);


void add_tests_Tableturf(UnitTestDatabase& database);

//  The program, for the list of Splatoon 3.
std::unique_ptr<PanelDescriptor> make_tableturf();



class Tableturf_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    Tableturf_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};


class Tableturf : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    Tableturf();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    TurfGrid board_grid() const;
    TurfGrid card_grid(int card) const;

    StaticTextOption HOW_TO;
    BooleanCheckBoxOption ONLY_READ;
    SimpleIntegerOption<uint16_t> GAMES;
    SimpleIntegerOption<uint8_t> COLUMNS;
    SimpleIntegerOption<uint8_t> ROWS;
    FloatingPointOption BOARD_FIRST_X;
    FloatingPointOption BOARD_FIRST_Y;
    FloatingPointOption BOARD_LAST_X;
    FloatingPointOption BOARD_LAST_Y;
    FloatingPointOption CARD_FIRST_X;
    FloatingPointOption CARD_FIRST_Y;
    FloatingPointOption CARD_SIZE;
    FloatingPointOption CARD_STEP_X;
    FloatingPointOption CARD_STEP_Y;
    SimpleIntegerOption<uint16_t> PRESS_MS;
    SimpleIntegerOption<uint16_t> TURN_WAIT_MS;
};



}
}
#endif

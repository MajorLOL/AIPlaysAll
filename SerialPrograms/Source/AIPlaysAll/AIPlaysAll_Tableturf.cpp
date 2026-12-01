/*  AIPlaysAll Splatoon 3: Tableturf Battle
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <set>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "AIPlaysAll_Tableturf.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;



char turf_cell_letter(TurfCell cell){
    switch (cell){
    case TurfCell::OUTSIDE:         return ' ';
    case TurfCell::EMPTY:           return '.';
    case TurfCell::MINE:            return 'y';
    case TurfCell::MINE_SPECIAL:    return 'Y';
    case TurfCell::THEIRS:          return 'b';
    case TurfCell::THEIRS_SPECIAL:  return 'B';
    }
    return '?';
}

size_t TurfBoard::count(TurfCell cell) const{
    return (size_t)std::count(cells.begin(), cells.end(), cell);
}

std::string TurfBoard::text() const{
    std::string out;
    for (int y = 0; y < height; y++){
        for (int x = 0; x < width; x++){
            out += turf_cell_letter(at(x, y));
        }
        out += '\n';
    }
    return out;
}


TurfCard turned(const TurfCard& card, int turns){
    TurfCard out = card;
    for (int t = 0; t < ((turns % 4) + 4) % 4; t++){
        //  A quarter clockwise, with y down: (x, y) -> (-y, x).
        for (TurfSquare& square : out.squares){
            const int x = square.x;
            square.x = -square.y;
            square.y = x;
        }
    }
    int min_x = 0;
    int min_y = 0;
    bool first = true;
    for (const TurfSquare& square : out.squares){
        if (first || square.x < min_x){
            min_x = square.x;
        }
        if (first || square.y < min_y){
            min_y = square.y;
        }
        first = false;
    }
    for (TurfSquare& square : out.squares){
        square.x -= min_x;
        square.y -= min_y;
    }
    return out;
}

std::vector<std::pair<int, int>> turf_covered(const TurfCard& card, int x, int y){
    std::vector<std::pair<int, int>> out;
    for (const TurfSquare& square : card.squares){
        out.emplace_back(x + square.x, y + square.y);
    }
    std::sort(out.begin(), out.end());
    return out;
}


namespace{

bool is_mine(TurfCell cell){
    return cell == TurfCell::MINE || cell == TurfCell::MINE_SPECIAL;
}
bool is_special(TurfCell cell){
    return cell == TurfCell::MINE_SPECIAL || cell == TurfCell::THEIRS_SPECIAL;
}

//  The player's special squares with no empty square around them.
int active_specials(const TurfBoard& board){
    int count = 0;
    for (int y = 0; y < board.height; y++){
        for (int x = 0; x < board.width; x++){
            if (board.at(x, y) != TurfCell::MINE_SPECIAL){
                continue;
            }
            bool closed = true;
            for (int dy = -1; dy <= 1 && closed; dy++){
                for (int dx = -1; dx <= 1; dx++){
                    if (board.at(x + dx, y + dy) == TurfCell::EMPTY){
                        closed = false;
                        break;
                    }
                }
            }
            count += closed ? 1 : 0;
        }
    }
    return count;
}

}


bool turf_fits(const TurfBoard& board, const TurfCard& card, int x, int y, bool special_attack){
    if (card.empty()){
        return false;
    }
    bool touches = false;
    for (const TurfSquare& square : card.squares){
        const int bx = x + square.x;
        const int by = y + square.y;
        const TurfCell cell = board.at(bx, by);
        if (cell == TurfCell::OUTSIDE){
            return false;
        }
        if (special_attack ? is_special(cell) : cell != TurfCell::EMPTY){
            return false;
        }
        for (int dy = -1; dy <= 1 && !touches; dy++){
            for (int dx = -1; dx <= 1; dx++){
                const TurfCell near = board.at(bx + dx, by + dy);
                if (special_attack ? near == TurfCell::MINE_SPECIAL : is_mine(near)){
                    touches = true;
                    break;
                }
            }
        }
    }
    return touches;
}

TurfBoard turf_after(const TurfBoard& board, const TurfCard& card, int x, int y){
    TurfBoard out = board;
    for (const TurfSquare& square : card.squares){
        out.set(x + square.x, y + square.y, square.special ? TurfCell::MINE_SPECIAL : TurfCell::MINE);
    }
    return out;
}


TurfMove best_move(
    const TurfBoard& board, const std::vector<TurfCard>& hand,
    int special_points, const std::vector<int>& costs
){
    TurfMove best;
    best.pass = true;
    best.score = -1;
    const int specials_before = active_specials(board);
    for (size_t c = 0; c < hand.size(); c++){
        for (int special = 0; special < 2; special++){
            const int cost = c < costs.size() ? costs[c] : 0;
            if (special == 1 && (cost <= 0 || special_points < cost)){
                continue;
            }
            for (int turns = 0; turns < 4; turns++){
                const TurfCard card = turned(hand[c], turns);
                for (int y = -8; y < board.height; y++){
                    for (int x = -8; x < board.width; x++){
                        if (!turf_fits(board, card, x, y, special == 1)){
                            continue;
                        }
                        const TurfBoard after = turf_after(board, card, x, y);
                        //  The squares that are newly the player's.
                        int gained = 0;
                        for (const TurfSquare& square : card.squares){
                            gained += is_mine(board.at(x + square.x, y + square.y)) ? 0 : 1;
                        }
                        int top = board.height;
                        for (const TurfSquare& square : card.squares){
                            top = std::min(top, y + square.y);
                        }
                        //  A special attack spends points: only when it gains more.
                        const int score =
                            gained * 100 +
                            (active_specials(after) - specials_before) * 150 +
                            (board.height - top) -
                            special * cost * 60;
                        if (score > best.score){
                            best.pass = false;
                            best.special_attack = special == 1;
                            best.card = (int)c;
                            best.turns = turns;
                            best.x = x;
                            best.y = y;
                            best.score = score;
                        }
                    }
                }
            }
        }
    }
    if (best.pass){
        //  Pass with the card that inks the least: the biggest is kept.
        size_t smallest = 0;
        for (size_t c = 1; c < hand.size(); c++){
            if (hand[c].squares.size() < hand[smallest].squares.size()){
                smallest = c;
            }
        }
        best.card = (int)smallest;
        best.score = 0;
    }
    return best;
}


TurfCell turf_cell_of_colour(uint32_t argb){
    const int r = (int)((argb >> 16) & 0xff);
    const int g = (int)((argb >> 8) & 0xff);
    const int b = (int)(argb & 0xff);
    const int high = std::max(r, std::max(g, b));
    const int low = std::min(r, std::min(g, b));
    //  Yellow: red and green high, blue low. Orange: red high, green half.
    if (r >= 170 && b <= 110 && high - low >= 100){
        if (g >= 170){
            return TurfCell::MINE;
        }
        if (g >= 60){
            return TurfCell::MINE_SPECIAL;
        }
    }
    //  Blue: blue high, red low; light blue (cyan): green high too.
    if (b >= 150 && r <= 120 && high - low >= 80){
        return g >= 190 ? TurfCell::THEIRS_SPECIAL : TurfCell::THEIRS;
    }
    //  An empty square: dark grey, the three alike.
    if (high <= 110 && high - low <= 30 && high >= 15){
        return TurfCell::EMPTY;
    }
    return TurfCell::OUTSIDE;
}


namespace{

//  The mean colour of a small square around a point (fractions).
uint32_t mean_colour(const ImageViewRGB32& image, double fx, double fy, double half){
    const size_t width = image.width();
    const size_t height = image.height();
    if (width == 0 || height == 0){
        return 0;
    }
    const long cx = (long)(fx * (double)width);
    const long cy = (long)(fy * (double)height);
    const long h = std::max(1L, (long)(half * (double)width));
    uint64_t sr = 0;
    uint64_t sg = 0;
    uint64_t sb = 0;
    uint64_t n = 0;
    for (long y = cy - h; y <= cy + h; y++){
        for (long x = cx - h; x <= cx + h; x++){
            if (x < 0 || y < 0 || (size_t)x >= width || (size_t)y >= height){
                continue;
            }
            const uint32_t p = image.pixel((size_t)x, (size_t)y);
            sr += (p >> 16) & 0xff;
            sg += (p >> 8) & 0xff;
            sb += p & 0xff;
            n++;
        }
    }
    if (n == 0){
        return 0;
    }
    return 0xff000000 | (uint32_t)((sr / n) << 16) | (uint32_t)((sg / n) << 8) | (uint32_t)(sb / n);
}

double grid_x(const TurfGrid& grid, int column){
    return grid.columns <= 1 ? grid.first_x : grid.first_x + (grid.last_x - grid.first_x) * column / (grid.columns - 1);
}
double grid_y(const TurfGrid& grid, int row){
    return grid.rows <= 1 ? grid.first_y : grid.first_y + (grid.last_y - grid.first_y) * row / (grid.rows - 1);
}
double grid_half(const TurfGrid& grid){
    //  A quarter of a square's width.
    const double step = grid.columns <= 1 ? 0.01 : (grid.last_x - grid.first_x) / (grid.columns - 1);
    return std::max(0.0005, step / 4);
}

}


TurfBoard read_turf_board(const ImageViewRGB32& image, const TurfGrid& grid){
    TurfBoard board(grid.columns, grid.rows, TurfCell::OUTSIDE);
    const double half = grid_half(grid);
    for (int y = 0; y < grid.rows; y++){
        for (int x = 0; x < grid.columns; x++){
            board.set(x, y, turf_cell_of_colour(mean_colour(image, grid_x(grid, x), grid_y(grid, y), half)));
        }
    }
    return board;
}

TurfCard read_turf_card(const ImageViewRGB32& image, const TurfGrid& grid){
    TurfCard card;
    const double half = grid_half(grid);
    for (int y = 0; y < grid.rows; y++){
        for (int x = 0; x < grid.columns; x++){
            const TurfCell cell = turf_cell_of_colour(mean_colour(image, grid_x(grid, x), grid_y(grid, y), half));
            if (cell == TurfCell::MINE || cell == TurfCell::MINE_SPECIAL){
                card.squares.push_back({x, y, cell == TurfCell::MINE_SPECIAL});
            }
        }
    }
    return turned(card, 0);
}



namespace{

TurfBoard board_from(const std::vector<std::string>& rows){
    TurfBoard board((int)rows[0].size(), (int)rows.size());
    for (int y = 0; y < board.height; y++){
        for (int x = 0; x < board.width; x++){
            TurfCell cell = TurfCell::OUTSIDE;
            switch (rows[y][x]){
            case '.': cell = TurfCell::EMPTY; break;
            case 'y': cell = TurfCell::MINE; break;
            case 'Y': cell = TurfCell::MINE_SPECIAL; break;
            case 'b': cell = TurfCell::THEIRS; break;
            case 'B': cell = TurfCell::THEIRS_SPECIAL; break;
            default: break;
            }
            board.set(x, y, cell);
        }
    }
    return board;
}

class Test_Tableturf : public UnitTest{
public:
    Test_Tableturf()
        : UnitTest("AIPlaysAll::Tableturf - the rules of a move, the best move and the reading of the board")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        //  A bar of three with its special square at the end.
        TurfCard bar;
        bar.squares = {{0, 0, false}, {1, 0, false}, {2, 0, true}};
        const TurfCard upright = turned(bar, 1);
        check(turf_covered(upright, 0, 0) == std::vector<std::pair<int, int>>{{0, 0}, {0, 1}, {0, 2}}, "a quarter turn stands the bar up");
        check(turf_covered(turned(bar, 4), 0, 0) == turf_covered(bar, 0, 0), "four turns are none");
        bool special_below = false;
        for (const TurfSquare& square : upright.squares){
            special_below |= square.special && square.y == 2;
        }
        check(special_below, "the special square turns with it");

        const TurfBoard board = board_from({
            "  BBb  ",
            ".......",
            ".......",
            ".......",
            ".......",
            "...Y...",
            " .yy.  ",
        });
        //  Must touch the player's ink, and only on empty squares.
        check(turf_fits(board, bar, 2, 4, false), "the bar just above the ink fits");
        check(!turf_fits(board, bar, 2, 1, false), "the bar far from the ink does not");
        check(!turf_fits(board, bar, 2, 5, false), "the bar on the ink does not");
        check(!turf_fits(board, bar, 5, 6, false), "the bar off the stage does not");
        check(turf_fits(board, bar, 1, 5, true) == false, "a special attack on the special square does not");
        check(turf_fits(board, bar, 4, 5, true), "a special attack next to the special square does");

        //  The best move goes up as far as it can.
        const TurfMove move = best_move(board, {bar}, 0, {});
        check(!move.pass && move.turns % 2 == 1 && move.y == 2, "the best move stands the bar up, as high as it goes: turns " +
            std::to_string(move.turns) + ", " + std::to_string(move.x) + ", " + std::to_string(move.y));

        //  No room: pass with the smallest card.
        const TurfBoard closed = board_from({
            "yyy",
            "yYy",
            "yyy",
        });
        TurfCard one;
        one.squares = {{0, 0, true}};
        const TurfMove none = best_move(closed, {bar, one}, 0, {});
        check(none.pass && none.card == 1, "no room: a pass with the smallest card");

        //  The colours.
        check(turf_cell_of_colour(0xffe8e01c) == TurfCell::MINE, "yellow is mine");
        check(turf_cell_of_colour(0xfff08a1c) == TurfCell::MINE_SPECIAL, "orange is my special square");
        check(turf_cell_of_colour(0xff3a4ce0) == TurfCell::THEIRS, "blue is theirs");
        check(turf_cell_of_colour(0xff40e0f0) == TurfCell::THEIRS_SPECIAL, "light blue is their special square");
        check(turf_cell_of_colour(0xff3c3c44) == TurfCell::EMPTY, "dark grey is empty");
        check(turf_cell_of_colour(0xff000000) == TurfCell::OUTSIDE, "black is outside");

        //  Reading a board from a picture: 3 by 2 squares of 20 pixels.
        ImageRGB32 image(60, 40);
        image.fill(0xff000000);
        const uint32_t colours[2][3] = {{0xffe8e01c, 0xff3c3c44, 0xff3a4ce0}, {0xff3c3c44, 0xfff08a1c, 0xff000000}};
        for (size_t y = 0; y < 40; y++){
            for (size_t x = 0; x < 60; x++){
                image.pixel(x, y) = colours[y / 20][x / 20];
            }
        }
        const TurfBoard read = read_turf_board(image, TurfGrid{10.0 / 60, 10.0 / 40, 50.0 / 60, 30.0 / 40, 3, 2});
        check(read.text() == "y.b\n.Y \n", "the board read from a picture:\n" + read.text());
        const TurfCard card = read_turf_card(image, TurfGrid{10.0 / 60, 10.0 / 40, 50.0 / 60, 30.0 / 40, 3, 2});
        check(card.squares.size() == 2 && card.squares[1].special, "a card read: the yellow and the orange square");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_Tableturf(UnitTestDatabase& database){
    database.add<Test_Tableturf>();
}



std::unique_ptr<PanelDescriptor> make_tableturf(){
    return std::make_unique<Tableturf_Descriptor>();
}

Tableturf_Descriptor::Tableturf_Descriptor()
    : SingleSwitchProgramDescriptor(
        "Splatoon3:Tableturf",
        "Splatoon 3", "Tableturf Battle",
        "",
        "Play Tableturf Battle: read the board and the hand, and place the card that inks the most.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct Tableturf_Descriptor::Stats : public StatsTracker{
    Stats()
        : games(m_stats["Games"])
        , turns(m_stats["Turns"])
        , passes(m_stats["Passes"])
    {
        m_display_order.emplace_back("Games");
        m_display_order.emplace_back("Turns");
        m_display_order.emplace_back("Passes");
    }

    std::atomic<uint64_t>& games;
    std::atomic<uint64_t>& turns;
    std::atomic<uint64_t>& passes;
};
std::unique_ptr<StatsTracker> Tableturf_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> Tableturf_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<Tableturf>();
}


Tableturf::Tableturf()
    : HOW_TO(
        "<b>Before you start:</b> start a Tableturf Battle against a player of the game (not online) and wait "
        "until the hand is shown. The program reads the board and the four cards from the picture, picks the "
        "move that inks the most, moves the card there with the d-pad, turns it with ZR and places it with A. "
        "With no move it passes. It plays the given number of games and presses A through what comes between "
        "them.<br><br>"
        "Experimental: not tried on a Switch. Where the board and the cards are differs per stage: run it once "
        "with \"Only read\" and compare the board in the log with the screen, then change the places below."
    )
    , ONLY_READ(
        "<b>Only read:</b><br>Read the board and the hand and write them and the move in the log, without "
        "pressing anything.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , GAMES(
        "<b>Games:</b><br>How many games to play.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 999
    )
    , COLUMNS(
        "<b>Board columns:</b><br>Main Street, the first stage, is 9 wide.",
        LockMode::LOCK_WHILE_RUNNING,
        9, 3, 30
    )
    , ROWS(
        "<b>Board rows:</b><br>Main Street is 26 high.",
        LockMode::LOCK_WHILE_RUNNING,
        26, 3, 40
    )
    , BOARD_FIRST_X("<b>Board, top left square, x:</b><br>Its centre, as a fraction of the picture's width.", LockMode::LOCK_WHILE_RUNNING, 0.418, 0, 1)
    , BOARD_FIRST_Y("<b>Board, top left square, y:</b>", LockMode::LOCK_WHILE_RUNNING, 0.048, 0, 1)
    , BOARD_LAST_X("<b>Board, bottom right square, x:</b>", LockMode::LOCK_WHILE_RUNNING, 0.582, 0, 1)
    , BOARD_LAST_Y("<b>Board, bottom right square, y:</b>", LockMode::LOCK_WHILE_RUNNING, 0.952, 0, 1)
    , CARD_FIRST_X("<b>First card, top left square, x:</b><br>The card at the top left of the hand, its 8 by 8 grid.", LockMode::LOCK_WHILE_RUNNING, 0.060, 0, 1)
    , CARD_FIRST_Y("<b>First card, top left square, y:</b>", LockMode::LOCK_WHILE_RUNNING, 0.200, 0, 1)
    , CARD_SIZE("<b>Card grid width:</b><br>From the centre of its first square to that of its last, as a fraction of the picture's width.", LockMode::LOCK_WHILE_RUNNING, 0.075, 0, 1)
    , CARD_STEP_X("<b>Next card to the right:</b><br>How far, as a fraction of the picture's width.", LockMode::LOCK_WHILE_RUNNING, 0.125, 0, 1)
    , CARD_STEP_Y("<b>Next card below:</b><br>How far, as a fraction of the picture's height.", LockMode::LOCK_WHILE_RUNNING, 0.330, 0, 1)
    , PRESS_MS(
        "<b>Press (ms):</b>",
        LockMode::LOCK_WHILE_RUNNING,
        60, 20, 500
    )
    , TURN_WAIT_MS(
        "<b>Wait after placing (ms):</b><br>While both cards are shown and inked.",
        LockMode::LOCK_WHILE_RUNNING,
        6000, 1000, 30000
    )
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(ONLY_READ);
    PA_ADD_OPTION(GAMES);
    PA_ADD_OPTION(COLUMNS);
    PA_ADD_OPTION(ROWS);
    PA_ADD_OPTION(BOARD_FIRST_X);
    PA_ADD_OPTION(BOARD_FIRST_Y);
    PA_ADD_OPTION(BOARD_LAST_X);
    PA_ADD_OPTION(BOARD_LAST_Y);
    PA_ADD_OPTION(CARD_FIRST_X);
    PA_ADD_OPTION(CARD_FIRST_Y);
    PA_ADD_OPTION(CARD_SIZE);
    PA_ADD_OPTION(CARD_STEP_X);
    PA_ADD_OPTION(CARD_STEP_Y);
    PA_ADD_OPTION(PRESS_MS);
    PA_ADD_OPTION(TURN_WAIT_MS);
}

TurfGrid Tableturf::board_grid() const{
    return TurfGrid{BOARD_FIRST_X, BOARD_FIRST_Y, BOARD_LAST_X, BOARD_LAST_Y, (uint8_t)COLUMNS, (uint8_t)ROWS};
}

TurfGrid Tableturf::card_grid(int card) const{
    const double x = (double)CARD_FIRST_X + (card % 2) * (double)CARD_STEP_X;
    const double y = (double)CARD_FIRST_Y + (card / 2) * (double)CARD_STEP_Y;
    //  The grid is square on a 16:9 picture.
    const double size = CARD_SIZE;
    return TurfGrid{x, y, x + size, y + size * 16 / 9, 8, 8};
}


namespace{

bool same_hand(const std::vector<TurfCard>& a, const std::vector<TurfCard>& b){
    if (a.size() != b.size()){
        return false;
    }
    for (size_t c = 0; c < a.size(); c++){
        if (turf_covered(a[c], 0, 0) != turf_covered(b[c], 0, 0)){
            return false;
        }
    }
    return true;
}

bool full_hand(const std::vector<TurfCard>& hand){
    for (const TurfCard& card : hand){
        if (card.empty()){
            return false;
        }
    }
    return !hand.empty();
}

}


void Tableturf::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    Tableturf_Descriptor::Stats& stats = env.current_stats<Tableturf_Descriptor::Stats>();
    const Milliseconds press((uint16_t)PRESS_MS);
    const TurfGrid grid = board_grid();

    auto read_hand = [&](const ImageViewRGB32& image){
        std::vector<TurfCard> hand;
        for (int c = 0; c < 4; c++){
            hand.push_back(read_turf_card(image, card_grid(c)));
        }
        return hand;
    };

    //  Waits until the hand is shown, the same twice in a row; empty if it
    //  did not come in "seconds".
    auto wait_for_hand = [&](int seconds, const std::vector<TurfCard>& not_this){
        std::vector<TurfCard> last;
        for (int tries = 0; tries < seconds * 2; tries++){
            VideoSnapshot snapshot = env.console.video().snapshot();
            if (snapshot){
                std::vector<TurfCard> hand = read_hand(*snapshot.frame);
                if (full_hand(hand) && same_hand(hand, last) && !same_hand(hand, not_this)){
                    return hand;
                }
                last = std::move(hand);
            }
            scope.wait_for(std::chrono::milliseconds(500));
        }
        return std::vector<TurfCard>();
    };

    ProControllerContext context(scope, env.console.controller<ProController>());
    auto tap = [&](DpadPosition position, int times){
        for (int c = 0; c < times; c++){
            pbf_press_dpad(context, position, press, press);
        }
    };
    //  To the first card of the hand: up and left against the edges.
    auto to_first_card = [&](){
        tap(DPAD_UP, 2);
        tap(DPAD_LEFT, 2);
    };

    std::vector<TurfCard> previous;
    for (uint16_t game = 0; game < (uint16_t)GAMES; game++){
        for (int turn = 0; turn < 12; turn++){
            context.wait_for_all_requests();
            std::vector<TurfCard> hand = wait_for_hand(turn == 0 ? 120 : 60, previous);
            if (hand.empty()){
                if (turn == 0){
                    throw UserSetupError(env.logger(),
                        "No hand of four cards was read: check the places of the cards in the options (run with Only read).");
                }
                env.log("No new hand: the game may be over.", COLOR_ORANGE);
                break;
            }
            previous = hand;
            VideoSnapshot snapshot = env.console.video().snapshot();
            const TurfBoard board = read_turf_board(*snapshot.frame, grid);
            const TurfMove move = best_move(board, hand, 0, {});
            env.log(
                "Turn " + std::to_string(turn + 1) + ", board:\n" + board.text() +
                (move.pass
                    ? "Pass, with card " + std::to_string(move.card + 1) + "."
                    : "Card " + std::to_string(move.card + 1) + ", turned " + std::to_string(move.turns) +
                      " times, at column " + std::to_string(move.x + 1) + ", row " + std::to_string(move.y + 1) + "."),
                COLOR_BLUE
            );
            stats.turns++;
            if (ONLY_READ){
                env.update_stats();
                continue;
            }

            to_first_card();
            if (move.pass){
                //  Pass is below the cards, then the card to give up.
                tap(DPAD_DOWN, 3);
                pbf_press_button(context, BUTTON_A, press, Milliseconds(800));
                to_first_card();
                tap(DPAD_RIGHT, move.card % 2);
                tap(DPAD_DOWN, move.card / 2);
                pbf_press_button(context, BUTTON_A, press, Milliseconds(800));
                pbf_press_button(context, BUTTON_A, press, Milliseconds(800));
                stats.passes++;
            }else{
                tap(DPAD_RIGHT, move.card % 2);
                tap(DPAD_DOWN, move.card / 2);
                pbf_press_button(context, BUTTON_A, press, Milliseconds(800));
                for (int t = 0; t < move.turns; t++){
                    pbf_press_button(context, BUTTON_ZR, press, Milliseconds(200));
                }
                //  Where the game shows the card: the squares that changed.
                const std::vector<std::pair<int, int>> wanted =
                    turf_covered(turned(hand[(size_t)move.card], move.turns), move.x, move.y);
                bool placed = false;
                for (int tries = 0; tries < 6 && !placed; tries++){
                    context.wait_for_all_requests();
                    scope.wait_for(std::chrono::milliseconds(300));
                    VideoSnapshot now = env.console.video().snapshot();
                    const TurfBoard shown = read_turf_board(*now.frame, grid);
                    std::vector<std::pair<int, int>> changed;
                    for (int y = 0; y < board.height; y++){
                        for (int x = 0; x < board.width; x++){
                            if (shown.at(x, y) != board.at(x, y)){
                                changed.emplace_back(x, y);
                            }
                        }
                    }
                    if (changed.empty()){
                        env.log("The card is not seen on the board.", COLOR_ORANGE);
                        continue;
                    }
                    int min_x = changed[0].first;
                    int min_y = changed[0].second;
                    for (const auto& square : changed){
                        min_x = std::min(min_x, square.first);
                        min_y = std::min(min_y, square.second);
                    }
                    int want_min_y = wanted[0].second;
                    for (const auto& square : wanted){
                        want_min_y = std::min(want_min_y, square.second);
                    }
                    int want_min_x = wanted[0].first;
                    for (const auto& square : wanted){
                        want_min_x = std::min(want_min_x, square.first);
                    }
                    const int mx = want_min_x - min_x;
                    const int my = want_min_y - min_y;
                    if (mx == 0 && my == 0){
                        placed = true;
                        break;
                    }
                    tap(mx > 0 ? DPAD_RIGHT : DPAD_LEFT, std::abs(mx));
                    tap(my > 0 ? DPAD_DOWN : DPAD_UP, std::abs(my));
                }
                if (!placed){
                    env.log("The card could not be brought to its place; it is placed where it is.", COLOR_ORANGE);
                }
                pbf_press_button(context, BUTTON_A, press, Milliseconds(500));
            }
            env.update_stats();
            pbf_wait(context, Milliseconds((uint16_t)TURN_WAIT_MS));
        }
        stats.games++;
        env.update_stats();
        if (!ONLY_READ && game + 1 < (uint16_t)GAMES){
            //  The results, and the next game against the same player.
            pbf_mash_button(context, BUTTON_A, Milliseconds(20000));
        }
        previous.clear();
    }
    context.wait_for_all_requests();
    env.log("Tableturf: done.", COLOR_BLUE);
}



}
}

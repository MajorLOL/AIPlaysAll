/*  Pokemon FRLG Autostory Readers Tests
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  What the pictures show was looked at by eye, and the tests say only what
 *  is true of them:
 *    - the foe's HP bar is full on every encounter picture,
 *    - the caught mark is in the foe's box of the encounters of a species that
 *      was caught (CHANSEY, DRAGONAIR, KAKUNA, PIKACHU, most UNOWN) and not in
 *      the others, and on the four move menu pictures,
 *    - the player's bar reads full on the move menu pictures; on the first
 *      frame of an encounter there is no player's box yet, and on the level-up
 *      pictures the window covers it: "no bar" (-1) both times,
 *    - pictures with something painted over them (the test repository has no
 *      picture of a bar that is half empty, or covered): a bar that is half
 *      full reads 0.5, a bar covered in part or "filled" after an empty part
 *      reads -1, a mark that is not clear reads -1. The paint is in the
 *      colors the readers say they look for, so this tests the counting and
 *      the thresholds, not the real colors: real captures of low HP bars
 *      would be better (see ROADMAP.md).
 *    - the readers do not read something else when the capture comes out
 *      lighter, darker or tinted (capture cards differ): they read the same
 *      or -1 ("not sure"), never a wrong value. That is what the battle
 *      loop can live with: it keeps a bar only when it was read (>= 0), and a
 *      mark that was not read stays "unknown" (the log says so), while a wrong
 *      value would be believed.
 *
 *  Not pinned, as the readers do not do it (known weaknesses, see
 *  ROADMAP.md): read_player_hp() reads 1.0 on the first frame of an
 *  encounter in front of a sand colored backdrop (ARTICUNO, MACHOP, HO-OH),
 *  where there is no player's box at all, and under a green or warm tint it
 *  does so on some other first frames too. The readers are only asked about
 *  a bar in screens where the box is on screen (the move menu, the battle
 *  menu).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <exception>
#include <string>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "Tests/ImageUnitTest.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Settings.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_BattleDialogs.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_DialogDetector.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_BagDetector.h"
#include "PokemonFRLG_AutoStoryBattle.h"
#include "PokemonFRLG_AutoStoryCollection.h"
#include "PokemonFRLG_AutoStoryQuestion.h"
#include "PokemonFRLG_AutoStoryRescue.h"
#include "PokemonFRLG_AutoStoryTools.h"
#include "PokemonFRLG_AutoStoryWalkTracker.h"
#include "PokemonFRLG_AutoStoryWords.h"
#include "PokemonFRLG_AutoStoryReaders_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

namespace{


//  Pictures of the first frame of a wild encounter: the foe's box, no player's
//  box. "mark": the ball mark is in the foe's box.
struct Picture{
    const char* path;
    int mark;
};
const Picture ENCOUNTERS[] = {
    {"PokemonFRLG/WildEncounterReader/eng_articuno.jpg",        0},
    {"PokemonFRLG/WildEncounterReader/eng_chansey.jpg",         1},
    {"PokemonFRLG/WildEncounterReader/eng_chansey_dark.png",    0},
    {"PokemonFRLG/WildEncounterReader/eng_dragonair.jpg",       1},
    {"PokemonFRLG/WildEncounterReader/eng_heracross.jpg",       0},
    {"PokemonFRLG/WildEncounterReader/eng_ho-oh.jpg",           0},
    {"PokemonFRLG/WildEncounterReader/eng_kakuna.jpg",          1},
    {"PokemonFRLG/WildEncounterReader/eng_machop.jpg",          0},
    {"PokemonFRLG/WildEncounterReader/eng_pikachu.jpg",         1},
    {"PokemonFRLG/WildEncounterReader/eng_unown_c.png",         1},
    {"PokemonFRLG/WildEncounterReader/eng_unown_ex.jpg",        1},
    {"PokemonFRLG/WildEncounterReader/eng_unown_h.png",         1},
    {"PokemonFRLG/WildEncounterReader/eng_unown_j.png",         1},
    {"PokemonFRLG/WildEncounterReader/eng_unown_n.png",         1},
    {"PokemonFRLG/WildEncounterReader/eng_unown_p.png",         1},
    {"PokemonFRLG/WildEncounterReader/eng_unown_qu.jpg",        0},
    {"PokemonFRLG/WildEncounterReader/eng_unown_s.png",         1},
    {"PokemonFRLG/WildEncounterReader/fra_snorlax.jpg",         0},
};
//  Of the encounters, the ones where read_player_hp() is right: no player's
//  box, so -1. (The sand colored ones read 1.0: see the top of this file.)
const char* const ENCOUNTERS_WITHOUT_PLAYER_BOX[] = {
    "PokemonFRLG/WildEncounterReader/eng_chansey.jpg",
    "PokemonFRLG/WildEncounterReader/eng_chansey_dark.png",
    "PokemonFRLG/WildEncounterReader/eng_dragonair.jpg",
    "PokemonFRLG/WildEncounterReader/eng_heracross.jpg",
    "PokemonFRLG/WildEncounterReader/eng_kakuna.jpg",
    "PokemonFRLG/WildEncounterReader/eng_pikachu.jpg",
    "PokemonFRLG/WildEncounterReader/eng_unown_c.png",
    "PokemonFRLG/WildEncounterReader/eng_unown_ex.jpg",
    "PokemonFRLG/WildEncounterReader/eng_unown_h.png",
    "PokemonFRLG/WildEncounterReader/eng_unown_j.png",
    "PokemonFRLG/WildEncounterReader/eng_unown_n.png",
    "PokemonFRLG/WildEncounterReader/eng_unown_p.png",
    "PokemonFRLG/WildEncounterReader/eng_unown_qu.jpg",
    "PokemonFRLG/WildEncounterReader/eng_unown_s.png",
    "PokemonFRLG/WildEncounterReader/fra_snorlax.jpg",
};

//  The move menu of a battle (the foe's box with the mark, the player's box
//  at full HP).
const char* const MOVE_MENUS[] = {
    "PokemonFRLG/BattleMoveSelectionArrow/MoveArrow-BottomLeft.png",
    "PokemonFRLG/BattleMoveSelectionArrow/MoveArrow-BottomRight.png",
    "PokemonFRLG/BattleMoveSelectionArrow/MoveArrow-TopLeft.png",
    "PokemonFRLG/BattleMoveSelectionArrow/MoveArrow-TopRight.png",
};

//  The level-up window covers the player's box and the foe's mark.
const char* const LEVEL_UPS[] = {
    "PokemonFRLG/BattleLevelUpReader/charizard_1.png",
    "PokemonFRLG/BattleLevelUpReader/deoxys_1_jpn.jpg",
    "PokemonFRLG/BattleLevelUpReader/horsea_1.png",
    "PokemonFRLG/BattleLevelUpReader/horsea_2.png",
    "PokemonFRLG/BattleLevelUpReader/horsea_3.png",
};


bool same(double a, double b){
    return std::abs(a - b) < 1e-6;
}


class Test_CaughtMark : public ImageUnitTest{
public:
    Test_CaughtMark(const std::string& image, int expected)
        : ImageUnitTest("PokemonFRLG::AutoStoryCaughtMark - " + image, {image})
        , m_expected(expected)
    {}
private:
    UnitTestResult run_on_images(
        Logger&, CancellableScope&,
        const std::vector<ImageRGB32>& images
    ) const override{
        const int mark = read_caught_mark(images[0]);
        if (mark == m_expected){
            return true;
        }
        return "Expected: " + std::to_string(m_expected) + ", received: " + std::to_string(mark);
    }
    int m_expected;
};

class Test_FoeHp : public ImageUnitTest{
public:
    Test_FoeHp(const std::string& image)
        : ImageUnitTest("PokemonFRLG::AutoStoryFoeHp - " + image, {image})
    {}
private:
    UnitTestResult run_on_images(
        Logger&, CancellableScope&,
        const std::vector<ImageRGB32>& images
    ) const override{
        const double hp = read_foe_hp(images[0]);
        if (same(hp, 1.0)){
            return true;
        }
        return "Expected a full bar, received: " + std::to_string(hp);
    }
};

class Test_PlayerHp : public ImageUnitTest{
public:
    Test_PlayerHp(const std::string& image, double expected)
        : ImageUnitTest("PokemonFRLG::AutoStoryPlayerHp - " + image, {image})
        , m_expected(expected)
    {}
private:
    UnitTestResult run_on_images(
        Logger&, CancellableScope&,
        const std::vector<ImageRGB32>& images
    ) const override{
        const double hp = read_player_hp(images[0]);
        if (same(hp, m_expected)){
            return true;
        }
        return "Expected: " + std::to_string(m_expected) + ", received: " + std::to_string(hp);
    }
    double m_expected;
};



//  Paint a rectangle of the game screen in a frame. The rectangle is in game
//  pixels (the screen of the GBA is 240 x 160), from "x0", "y0" up to "x1", "y1".
void paint(ImageRGB32& frame, double x0, double y0, double x1, double y1, uint32_t color){
    const ImageFloatBox game = GameSettings::instance().GAME_BOX;
    const size_t left = (size_t)((double)frame.width() * game.x + 0.5);
    const size_t top = (size_t)((double)frame.height() * game.y + 0.5);
    const double sx = (double)(size_t)((double)frame.width() * game.width + 0.5) / 240.0;
    const double sy = (double)(size_t)((double)frame.height() * game.height + 0.5) / 160.0;
    const size_t px0 = left + (size_t)(x0 * sx);
    const size_t px1 = std::min(frame.width(), left + (size_t)std::ceil(x1 * sx));
    const size_t py0 = top + (size_t)(y0 * sy);
    const size_t py1 = std::min(frame.height(), top + (size_t)std::ceil(y1 * sy));
    for (size_t y = py0; y < py1; y++){
        for (size_t x = px0; x < px1; x++){
            frame.pixel(x, y) = color;
        }
    }
}

//  Colors in the ranges the readers look for.
constexpr uint32_t EMPTY_BAR = 0xff506058;      //  dark grey-green: the empty part of an HP bar
constexpr uint32_t WHITE = 0xffffffff;          //  neither filled nor empty
constexpr uint32_t CREAM = 0xfff8f0d0;          //  the HP box
constexpr uint32_t DARK = 0xff303030;           //  not the HP box
constexpr uint32_t DARK_RED = 0xff643c3c;       //  neither filled nor empty
constexpr uint32_t GREY = 0xff9696a0;           //  not cream (all three channels far below)


//  An HP bar with columns painted over: the bar of the player's Pokemon or
//  the foe's, from column "from" up to "to" (0 to 48), all rows of the bar.
class Test_PaintedBar : public ImageUnitTest{
public:
    Test_PaintedBar(
        const std::string& what, const std::string& image,
        bool player, int from, int to, uint32_t color, double expected
    )
        : ImageUnitTest(
            "PokemonFRLG::AutoStoryPaintedBar - " + image + (player ? " player: " : " foe: ") + what, {image}
        )
        , m_player(player)
        , m_from(from)
        , m_to(to)
        , m_color(color)
        , m_expected(expected)
    {
        m_memory += MAX_TEST_IMAGE_RGB32_BYTES;     //  the copy
    }
private:
    UnitTestResult run_on_images(
        Logger&, CancellableScope&,
        const std::vector<ImageRGB32>& images
    ) const override{
        ImageRGB32 frame = images[0].copy();
        //  The player's bar: x = 174, rows 91 to 93. The foe's: x = 52, rows 34 to 36.
        const double left = m_player ? 174 : 52;
        const double top = m_player ? 90 : 33;
        paint(frame, left + m_from, top, left + m_to, top + 5, m_color);
        const double hp = m_player ? read_player_hp(frame) : read_foe_hp(frame);
        if (same(hp, m_expected)){
            return true;
        }
        return "Expected: " + std::to_string(m_expected) + ", received: " + std::to_string(hp);
    }
    bool m_player;
    int m_from;
    int m_to;
    uint32_t m_color;
    double m_expected;
};

//  The foe's box with a rectangle painted in it (game pixels). The mark area
//  is x = 20 to 26, rows 31 to 37; the box around it is cream.
class Test_PaintedMark : public ImageUnitTest{
public:
    Test_PaintedMark(
        const std::string& what, const std::string& image,
        int x, int y, int w, int h, uint32_t color, int expected
    )
        : ImageUnitTest("PokemonFRLG::AutoStoryPaintedMark - " + image + " " + what, {image})
        , m_x(x)
        , m_y(y)
        , m_w(w)
        , m_h(h)
        , m_color(color)
        , m_expected(expected)
    {
        m_memory += MAX_TEST_IMAGE_RGB32_BYTES;     //  the copy
    }
private:
    UnitTestResult run_on_images(
        Logger&, CancellableScope&,
        const std::vector<ImageRGB32>& images
    ) const override{
        ImageRGB32 frame = images[0].copy();
        paint(frame, m_x, m_y, m_x + m_w, m_y + m_h, m_color);
        const int mark = read_caught_mark(frame);
        if (mark == m_expected){
            return true;
        }
        return "Expected: " + std::to_string(m_expected) + ", received: " + std::to_string(mark);
    }
    int m_x;
    int m_y;
    int m_w;
    int m_h;
    uint32_t m_color;
    int m_expected;
};


//  A capture that comes out other than the game draws it: every color
//  channel c becomes  255 * (clamp(c * gain + offset) / 255) ^ gamma.
struct Distortion{
    const char* name;
    double gain[3];
    double offset[3];
    double gamma;
};
const Distortion DISTORTIONS[] = {
    {"limited range",   {219 / 255.0, 219 / 255.0, 219 / 255.0}, {16, 16, 16}, 1.0},
    {"expanded range",  {255 / 219.0, 255 / 219.0, 255 / 219.0}, {-16 * 255 / 219.0, -16 * 255 / 219.0, -16 * 255 / 219.0}, 1.0},
    {"15% darker",      {0.85, 0.85, 0.85}, {0, 0, 0}, 1.0},
    {"30% darker",      {0.70, 0.70, 0.70}, {0, 0, 0}, 1.0},
    {"10% brighter",    {1.10, 1.10, 1.10}, {0, 0, 0}, 1.0},
    {"gamma 0.8",       {1, 1, 1}, {0, 0, 0}, 0.8},
    {"gamma 1.25",      {1, 1, 1}, {0, 0, 0}, 1.25},
    {"warm",            {1.06, 1.00, 0.92}, {0, 0, 0}, 1.0},
    {"cool",            {0.92, 1.00, 1.06}, {0, 0, 0}, 1.0},
    {"green tint",      {0.92, 1.06, 0.92}, {0, 0, 0}, 1.0},
};

ImageRGB32 distort(const ImageViewRGB32& image, const Distortion& distortion){
    //  One table per channel: the same input gives the same output.
    uint32_t table[3][256];
    for (int k = 0; k < 3; k++){
        for (int c = 0; c < 256; c++){
            double t = (double)c * distortion.gain[k] + distortion.offset[k];
            t = std::min(255.0, std::max(0.0, t));
            t = 255.0 * std::pow(t / 255.0, distortion.gamma);
            table[k][c] = (uint32_t)std::min(255.0, std::max(0.0, t + 0.5));
        }
    }
    ImageRGB32 out(image.width(), image.height());
    for (size_t y = 0; y < image.height(); y++){
        for (size_t x = 0; x < image.width(); x++){
            const uint32_t p = image.pixel(x, y);
            out.pixel(x, y) = 0xff000000u
                | (table[0][(p >> 16) & 0xff] << 16)
                | (table[1][(p >> 8) & 0xff] << 8)
                | table[2][p & 0xff];
        }
    }
    return out;
}

//  The readers on a picture re-colored in every way of DISTORTIONS: each
//  answer is the right one or -1, nothing else. A negative expected value
//  is not asked about ("player": the bar is read only where it is on screen).
class Test_Distorted : public ImageUnitTest{
public:
    //  "mark": the right answer of read_caught_mark(), "foe" and "player" those of
    //  the HP readers; a reader with "expected" -2 is left out.
    Test_Distorted(const std::string& image, int mark, double foe, double player)
        : ImageUnitTest("PokemonFRLG::AutoStoryReadersDistorted - " + image, {image})
        , m_mark(mark)
        , m_foe(foe)
        , m_player(player)
    {
        m_memory += MAX_TEST_IMAGE_RGB32_BYTES;     //  the re-colored copy
    }
private:
    static bool ok(double read, double expected){
        return same(read, -1.0) || same(read, expected);
    }
    UnitTestResult run_on_images(
        Logger&, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        std::string failures;
        for (const Distortion& distortion : DISTORTIONS){
            scope.throw_if_cancelled();
            const ImageRGB32 image = distort(images[0], distortion);
            const int mark = read_caught_mark(image);
            const double foe = read_foe_hp(image);
            const double player = read_player_hp(image);
            std::string line;
            if (m_mark > -2 && !ok(mark, m_mark)){
                line += " mark " + std::to_string(mark) + " (expected " + std::to_string(m_mark) + " or -1);";
            }
            if (m_foe > -2 && !ok(foe, m_foe)){
                line += " foe HP " + std::to_string(foe) + " (expected " + std::to_string(m_foe) + " or -1);";
            }
            if (m_player > -2 && !ok(player, m_player)){
                line += " player HP " + std::to_string(player) + " (expected " + std::to_string(m_player) + " or -1);";
            }
            if (!line.empty()){
                failures += std::string("[") + distortion.name + "]" + line + " ";
            }
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }
    int m_mark;
    double m_foe;
    double m_player;
};


//  The status of the foe: the game's icon drawn in its box, 20 x 8 pixels from
//  (20, 30) in the colors of the game, with three white letters. Only the one of
//  a paralyzed Pokemon is taken for it, in every color of DISTORTIONS, and not
//  the box without an icon or with the ball mark.
class Test_Paralyzed : public ImageUnitTest{
public:
    explicit Test_Paralyzed(const std::string& image)
        : ImageUnitTest("PokemonFRLG::AutoStoryParalyzed - " + image, {image})
    {
        m_memory += 2 * MAX_TEST_IMAGE_RGB32_BYTES;     //  the copies
    }
private:
    UnitTestResult run_on_images(
        Logger&, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        struct Status{
            const char* name;
            uint32_t color;
            int expected;
        };
        const Status STATUSES[] = {
            {"no status", 0, 0},
            {"PAR", 0xffbdbd18, 1},
            {"PSN", 0xffc060c0, 0},
            {"SLP", 0xffa0a088, 0},
            {"FRZ", 0xff88b0d8, 0},
            {"BRN", 0xffe07050, 0},
        };
        std::string failures;
        for (const Status& status : STATUSES){
            ImageRGB32 frame = images[0].copy();
            if (status.color != 0){
                paint(frame, 20, 30, 28, 38, CREAM);    //  (the ball mark)
                paint(frame, 20, 30, 40, 38, status.color);
                //  Three letters: a stem of a pixel, three bars of two more.
                for (int letter = 0; letter < 3; letter++){
                    const int x = 23 + letter * 5;
                    paint(frame, x, 31, x + 1, 37, WHITE);
                    for (int bar = 0; bar < 3; bar++){
                        paint(frame, x + 1, 31 + bar * 2, x + 3, 32 + bar * 2, WHITE);
                    }
                }
            }
            auto check = [&](const ImageViewRGB32& image, const char* colors){
                const int read = read_foe_paralyzed(image);
                //  (The HP bar beside it is not read in some of the colors: -1.)
                if (read == status.expected || (status.expected == 0 && read < 0)){
                    return;
                }
                failures += std::string("[") + colors + "] " + status.name + ": " + std::to_string(read) + " ";
            };
            check(frame, "as it is");
            for (const Distortion& distortion : DISTORTIONS){
                scope.throw_if_cancelled();
                check(distort(frame, distortion), distortion.name);
            }
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


//  The four slots of the move menu: none is empty on the picture. Then the two
//  at the bottom painted over, one with the game's "-" and one with nothing:
//  only the first is a slot without a move. In every color of DISTORTIONS.
class Test_EmptyMoveSlot : public ImageUnitTest{
public:
    explicit Test_EmptyMoveSlot(const std::string& image)
        : ImageUnitTest("PokemonFRLG::AutoStoryEmptyMoveSlot - " + image, {image})
    {
        m_memory += 2 * MAX_TEST_IMAGE_RGB32_BYTES;     //  the copies
    }
private:
    UnitTestResult run_on_images(
        Logger&, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        ImageRGB32 painted = images[0].copy();
        paint(painted, 15, 139, 78, 151, WHITE);
        paint(painted, 87, 139, 150, 151, WHITE);
        paint(painted, 17, 145, 22, 146, DARK);
        std::string failures;
        auto look = [&](const ImageViewRGB32& frame, const char* what, const bool (&expected)[4]){
            for (size_t slot = 0; slot < 4; slot++){
                if (fight_menu_slot_empty(frame, slot) != expected[slot]){
                    failures += std::string("[") + what + "] slot " + std::to_string(slot + 1) +
                        (expected[slot] ? ": the \"-\" was not seen. " : ": taken for empty. ");
                }
            }
        };
        const bool NONE[4] = {false, false, false, false};
        const bool THIRD[4] = {false, false, true, false};
        look(images[0], "as it is", NONE);
        look(painted, "painted", THIRD);
        for (const Distortion& distortion : DISTORTIONS){
            scope.throw_if_cancelled();
            look(distort(images[0], distortion), distortion.name, NONE);
            look(distort(painted, distortion), distortion.name, THIRD);
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


//  The battle loop of AutoStory looks for the bag while it throws balls at a
//  Pokemon (a bag opened by an A meant for something else gets a B). On a
//  battle screen it must not see one: a B there would be a press for
//  nothing, and on the move list it would close the list. On the bag
//  itself it must.
class Test_BagInBattle : public ImageUnitTest{
public:
    Test_BagInBattle(const std::string& image, bool expected)
        : ImageUnitTest("PokemonFRLG::AutoStory bag while catching - " + image, {image})
        , m_expected(expected)
    {}
    virtual UnitTestResult run_on_images(
        Logger&, CancellableScope&,
        const std::vector<ImageRGB32>& images
    ) const override{
        BagDetector detector(COLOR_RED);
        const bool bag = detector.detect(images[0]);
        if (bag != m_expected){
            return std::string(m_expected ? "The bag was not seen." : "A bag was seen on a battle screen.");
        }
        return true;
    }
    bool m_expected;
};


//  The Stop button while the texts of a save close: the save is noted, and the
//  stop goes on. (Until 26 December 2026 it was not: Stop cancels a program
//  with ProgramCancelledException, and only OperationCancelledException was
//  looked for.)
class Test_SaveNotedAtStop : public UnitTest{
public:
    Test_SaveNotedAtStop()
        : UnitTest("PokemonFRLG::AutoStory a stop right after the game saved still notes the save")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  What came out, and how often the save was noted.
        const auto ends = [](std::exception_ptr reason, bool cancel, bool game_saved, bool note_fails){
            CancellableHolder<CancellableScope> program;
            bool saved = false;
            int noted = 0;
            std::string out = "nothing";
            try{
                story_save_or_note_at_stop(
                    saved,
                    [&]{
                        saved = game_saved;
                        if (cancel){
                            program.cancel(reason);     //  As ProgramSession does for the Stop button.
                            program.throw_if_cancelled();
                        }else if (reason){
                            std::rethrow_exception(reason);
                        }
                    },
                    [&]{
                        noted++;
                        if (note_fails){
                            throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, "The file.");
                        }
                    }
                );
            }catch (const Exception& e){
                out = e.name();
            }
            return out + ", noted " + std::to_string(noted);
        };
        const std::exception_ptr stop = std::make_exception_ptr(ProgramCancelledException());
        const std::exception_ptr failed = std::make_exception_ptr(
            OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, "The start menu.")
        );
        std::string failures;
        const auto check = [&](const char* what, const std::string& is, const std::string& expected){
            if (is != expected){
                failures += std::string(what) + ": " + is + " instead of " + expected + ". ";
            }
        };
        check("Stop after the game saved", ends(stop, true, true, false), "ProgramCancelledException, noted 1");
        check("Stop before it", ends(stop, true, false, false), "ProgramCancelledException, noted 0");
        check("Stop, and the note fails", ends(stop, true, true, true), "ProgramCancelledException, noted 1");
        check("A scope that ended", ends(nullptr, true, true, false), "OperationCancelledException, noted 1");
        check("An error after the save", ends(failed, false, true, false), "OperationFailedException, noted 0");
        check("No stop", ends(nullptr, false, true, false), "nothing, noted 0");
        if (!failures.empty()){
            return failures;
        }
        return true;
    }
};


//  Weakening a legendary Pokemon with SONICBOOM (20 HP) or DRAGON RAGE (40):
//  the share of its HP a hit takes, and when one more hit is still safe.
//  ZAPDOS (level 50, base HP 90): 150 HP at the least, SONICBOOM 13.3%. From
//  27% (where VINE WHIP stopped on 13 December 2026) one hit, at 14% none.
class Test_FixedDamageWeakening : public UnitTest{
public:
    Test_FixedDamageWeakening()
        : UnitTest("PokemonFRLG::AutoStory weakening with damage that never varies")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool fine, const char* what){
            if (!fine){
                failures += std::string(what) + "; ";
            }
        };
        const double zapdos = fixed_damage_share("zapdos", 20);
        check(std::abs(zapdos - 20.0 / 150) < 1e-9, "ZAPDOS: SONICBOOM is 20 of 150 HP");
        check(fixed_damage_hit_safe(0.27, zapdos), "ZAPDOS at 27%: one SONICBOOM is safe");
        check(!fixed_damage_hit_safe(0.14, zapdos), "ZAPDOS at 14%: no more SONICBOOM");
        check(!fixed_damage_hit_safe(-1, zapdos), "HP not read: no hit");
        //  DEOXYS (level 30, base HP 50): 70 HP at the least, a SONICBOOM is
        //  more than a quarter of it.
        const double deoxys = fixed_damage_share("deoxys", 20);
        check(std::abs(deoxys - 20.0 / 70) < 1e-9, "DEOXYS: SONICBOOM is 20 of 70 HP");
        check(!fixed_damage_hit_safe(0.30, deoxys), "DEOXYS at 30%: no SONICBOOM");
        //  MEWTWO (level 70, base HP 106): DRAGON RAGE 40 of 228 HP.
        check(std::abs(fixed_damage_share("mewtwo", 40) - 40.0 / 228) < 1e-9, "MEWTWO: DRAGON RAGE is 40 of 228 HP");
        //  Not at a level of the game's own: not done.
        check(fixed_damage_share("pikachu", 20) < 0, "PIKACHU: no level known");
        check(!fixed_damage_hit_safe(0.9, fixed_damage_share("pikachu", 20)), "unknown share: no hit");
        //  Damage that varies: the most a hit took so far, and a quarter more.
        check(story_weaken_more(0.27) && story_weaken_more(0.25), "25% on the bar can be more than a quarter: one step to go");
        check(!story_weaken_more(0.23) && !story_weaken_more(0.05), "under a quarter: the balls");
        check(!story_weaken_more(-1), "HP not read: the balls");
        check(story_weaken_worth("mewtwo", 0.21) && story_weaken_worth("mewtwo", -1), "MEWTWO: a hit of 21%, or not known yet");
        check(!story_weaken_worth("mewtwo", 0.05), "MEWTWO: RECOVER is faster than hits of 5%");
        check(story_weaken_worth("zapdos", 0.05), "ZAPDOS does not heal itself: small hits add up");
        check(story_weaken_hit_safe(1.0, -1, true), "the first hit at full HP");
        check(story_weaken_hit_safe(0.52, 0.21, true), "52%, a hit took 21% at most: once more");
        check(!story_weaken_hit_safe(0.31, 0.21, true), "31%, a hit took 21% at most: no more");
        check(!story_weaken_hit_safe(0.45, -1, false), "45%, and another one came in: no hit");
        check(story_weaken_hit_safe(0.94, -1, false), "94%, and another one came in: a hit");
        check(fixed_damage_line({"voltorb", "electrode"}), "the VOLTORB line can have SONICBOOM");
        check(fixed_damage_line({"magikarp", "gyarados"}), "GYARADOS can have DRAGON RAGE");
        check(!fixed_damage_line({"bulbasaur", "ivysaur", "venusaur"}), "the BULBASAUR line has neither");
        //  The move to weaken with, by what one hit of it does.
        auto numbers = [](const std::vector<std::string>& names, int (&moves)[4]){
            for (size_t slot = 0; slot < 4; slot++){
                moves[slot] = -1;
                for (size_t i = 0; slot < names.size() && i < AutoStoryDex::moves().size(); i++){
                    if (names[slot] == AutoStoryDex::moves()[i].name){
                        moves[slot] = (int)i;
                    }
                }
            }
        };
        {
            StoryBattleSettings charizard;
            charizard.lead_type1 = AutoStoryDex::Type::FIRE;
            charizard.lead_type2 = AutoStoryDex::Type::FLYING;
            int moves[4];
            numbers({"CUT", "FLAMETHROWER", "SLASH", "FLY"}, moves);
            check(story_weaken_move(moves, charizard, "mewtwo", 0, -1) == 0, "CHARIZARD: CUT is the weakest");
            const double cut = story_hit_score(moves[0], charizard, "mewtwo");
            const double fly = story_hit_score(moves[3], charizard, "mewtwo");
            check(fly > 2.0 * cut && fly < 2.2 * cut, "a hit of FLY is 70 x 1.5 against CUT's 50");
            //  CUT took 23% at most and is out of PP: at 42% nothing else, at
            //  100% SLASH (70), not FLY.
            check(
                story_weaken_move(moves, charizard, "mewtwo", 1, story_weaken_strongest(0.42, 0.23 / cut)) == STORY_WEAKEN_TOO_STRONG,
                "MEWTWO at 42% without CUT: the balls"
            );
            check(
                story_weaken_move(moves, charizard, "mewtwo", 1, story_weaken_strongest(1.00, 0.23 / cut)) == 2,
                "MEWTWO at 100% without CUT: SLASH"
            );
            check(
                story_weaken_move(moves, charizard, "articuno", 1 | 4, story_weaken_strongest(0.67, 0.33 / cut)) == STORY_WEAKEN_TOO_STRONG,
                "ARTICUNO at 67% after a CUT of 33%: no FLY"
            );
        }
        {
            StoryBattleSettings zapdos_flying;
            zapdos_flying.lead_type1 = AutoStoryDex::Type::ELECTRIC;
            zapdos_flying.lead_type2 = AutoStoryDex::Type::FLYING;
            int moves[4];
            numbers({"THUNDER WAVE", "AGILITY", "FLY", "DRILL PECK"}, moves);
            check(story_weaken_move(moves, zapdos_flying, "mewtwo", 0, -1) == 2, "ZAPDOS: a hit of FLY (70), not of DRILL PECK (80)");
            const double fly = story_hit_score(moves[2], zapdos_flying, "mewtwo");
            check(
                story_weaken_move(moves, zapdos_flying, "mewtwo", 4, story_weaken_strongest(1.00, 0.35 / fly)) == 3,
                "MEWTWO at 100% without FLY: DRILL PECK"
            );
        }
        {
            StoryBattleSettings articuno;
            articuno.lead_type1 = AutoStoryDex::Type::ICE;
            articuno.lead_type2 = AutoStoryDex::Type::FLYING;
            int moves[4];
            numbers({"MIST", "AGILITY", "MIND READER", "ICE BEAM"}, moves);
            check(story_weaken_move(moves, articuno, "mewtwo", 0, -1) == 3, "ARTICUNO: ICE BEAM");
            check(story_weaken_move(moves, articuno, "mewtwo", 8, -1) == STORY_WEAKEN_NONE, "ICE BEAM out of PP: the balls, not MIST");
            numbers({}, moves);
            check(story_weaken_move(moves, articuno, "mewtwo", 0, -1) == STORY_WEAKEN_NOT_READ, "no move read");
        }
        check(story_weaken_strongest(0.5, -1) < 0, "no hit judged yet: any move");
        check(story_weaken_strongest(0.05, 0.01) == 0, "at 5%: no move");
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


//  The move of a turn: the one that wins in the fewest turns, as estimated from
//  the species and level of the one that fights and the level of the wild
//  Pokemon where it trains. The moves and foes are those of a run of 27
//  December 2026 in Victory Road (wild Pokemon up to level 48), where VENUSAUR
//  of level 100 used SOLARBEAM on all but the ones that fly.
class Test_FewestTurns : public UnitTest{
public:
    Test_FewestTurns()
        : UnitTest("PokemonFRLG::AutoStory the move that wins in the fewest turns")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto fighter = [](const char* slug, int level, int foe_level){
            StoryBattleSettings settings;
            for (const AutoStoryDex::SpeciesInfo& info : AutoStoryDex::species()){
                if (std::string(slug) == info.slug){
                    settings.lead_species = &info;
                    settings.lead_type1 = info.type1;
                    settings.lead_type2 = info.type2;
                }
            }
            settings.lead_level = level;
            settings.foe_level = foe_level;
            return settings;
        };
        auto numbers = [](const std::vector<std::string>& names, int (&moves)[4]){
            for (size_t slot = 0; slot < 4; slot++){
                moves[slot] = -1;
                for (size_t i = 0; slot < names.size() && i < AutoStoryDex::moves().size(); i++){
                    if (names[slot] == AutoStoryDex::moves()[i].name){
                        moves[slot] = (int)i;
                    }
                }
            }
        };
        auto uses = [&](
            const StoryBattleSettings& settings, const std::vector<std::string>& names,
            const std::string& foe, const std::string& expected
        ){
            int moves[4];
            numbers(names, moves);
            const std::string& move = names[(size_t)story_best_move(moves, settings, foe)];
            if (move != expected){
                failures += (foe.empty() ? "a foe not read" : foe) + ": " + move + ", not " + expected + "; ";
            }
        };
        auto turns = [&](
            const StoryBattleSettings& settings, const std::vector<std::string>& names,
            const std::string& foe, int expected
        ){
            int moves[4];
            numbers(names, moves);
            const int found = story_turns_to_win(moves, settings, foe);
            if (found != expected){
                failures += foe + ": " + std::to_string(found) + " turns, not " + std::to_string(expected) + "; ";
            }
        };

        const std::vector<std::string> GRASS{"SOLARBEAM", "RAZOR LEAF", "CUT", "VINE WHIP"};
        const StoryBattleSettings venusaur = fighter("venusaur", 100, 48);
        for (const char* foe : {"machop", "machoke", "geodude", "onix", "primeape", "marowak"}){
            uses(venusaur, GRASS, foe, "RAZOR LEAF");
            turns(venusaur, GRASS, foe, 1);
        }
        for (const char* foe : {"zubat", "golbat", "arbok"}){
            uses(venusaur, GRASS, foe, "CUT");
        }
        turns(venusaur, GRASS, "zubat", 1);
        turns(venusaur, GRASS, "golbat", 2);
        //  Foes of its own level. SLOWBRO: one hit of SOLARBEAM is enough, two
        //  of RAZOR LEAF are not, so it is worth the turn it charges. GOLDUCK:
        //  they are, in as many turns and without charging.
        const StoryBattleSettings at_60 = fighter("venusaur", 60, 0);
        uses(at_60, GRASS, "slowbro", "SOLARBEAM");
        turns(at_60, GRASS, "slowbro", 2);
        uses(at_60, GRASS, "golduck", "RAZOR LEAF");
        //  Without an estimate: RAZOR LEAF is nearly as strong by the turn, a
        //  move that is much weaker does not take its place.
        StoryBattleSettings unknown = venusaur;
        unknown.lead_species = nullptr;
        unknown.lead_level = 0;
        for (const char* foe : {"", "machoke"}){
            uses(unknown, GRASS, foe, "RAZOR LEAF");
            uses(unknown, {"SOLARBEAM", "CUT", "SWEET SCENT", "VINE WHIP"}, foe, "SOLARBEAM");
        }
        turns(unknown, GRASS, "machoke", -1);
        //  Whoever came in for one that fainted: VOLTORB against the last
        //  trainer of Rock Tunnel (28 December 2026), and GYARADOS.
        StoryBattleSettings newcomer = unknown;
        newcomer.lead_type1 = AutoStoryDex::Type::MYSTERY;
        newcomer.lead_type2 = AutoStoryDex::Type::MYSTERY;
        const std::vector<std::string> VOLTORB{"CHARGE", "TACKLE", "SCREECH", "SONICBOOM"};
        for (const char* foe : {"", "pidgey", "oddish", "meowth"}){
            uses(newcomer, VOLTORB, foe, "SONICBOOM");
            uses(fighter("voltorb", 16, 20), VOLTORB, foe, "SONICBOOM");
            uses(newcomer, {"BITE", "DRAGON RAGE", "LEER", "TACKLE"}, foe, "DRAGON RAGE");
        }
        //  Not where it does nothing, nor before a move that does more.
        uses(newcomer, {"SPARK", "TACKLE", "SCREECH", "SONICBOOM"}, "pidgey", "SPARK");
        uses(newcomer, {"FLAMETHROWER", "DRAGON RAGE", "SMOKESCREEN", "SCRATCH"}, "", "FLAMETHROWER");
        uses(newcomer, {"SPARK", "SONICBOOM", "SCREECH", "TACKLE"}, "gastly", "SPARK");
        //  A foe that was not read, the one that fights known: by its level.
        uses(fighter("electrode", 100, 0), VOLTORB, "", "TACKLE");
        //  Of two that win in one hit the one that does not miss, and the
        //  stronger one where it saves a hit.
        const std::vector<std::string> WATER{"HYDRO PUMP", "SURF", "BITE", "SKULL BASH"};
        uses(fighter("blastoise", 100, 48), WATER, "machoke", "SURF");
        uses(fighter("blastoise", 60, 0), WATER, "tauros", "HYDRO PUMP");
        //  Moves that do nothing, and moves that were not read.
        turns(venusaur, {"SWEET SCENT", "SLEEP POWDER"}, "machoke", 99);
        turns(venusaur, {}, "machoke", -1);
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};



//  A move that the foe's DISABLE blocks is no move without PP, and LEECH SEED
//  where it is worth its turn. The IVYSAUR and the foes are those of a tester's
//  three lost battles against Super Nerd Miguel in Mt. Moon (27 December 2026).
class Test_RefusedMoves : public UnitTest{
public:
    Test_RefusedMoves()
        : UnitTest("PokemonFRLG::AutoStory a move that the foe disabled is used again")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool fine, const std::string& what){
            if (!fine){
                failures += what + "; ";
            }
        };

        StoryBattleSettings settings;
        for (const AutoStoryDex::SpeciesInfo& info : AutoStoryDex::species()){
            if (std::string("ivysaur") == info.slug){
                settings.lead_species = &info;
                settings.lead_type1 = info.type1;
                settings.lead_type2 = info.type2;
            }
        }
        settings.lead_level = 16;
        auto knows = [](StoryBattleMemory& memory, const std::vector<std::string>& names){
            for (size_t slot = 0; slot < names.size(); slot++){
                for (size_t i = 0; i < AutoStoryDex::moves().size(); i++){
                    if (names[slot] == AutoStoryDex::moves()[i].name){
                        memory.moves[slot] = (int)i;
                    }
                }
            }
        };
        auto pick = [&](StoryBattleMemory& memory, const std::string& foe, double foe_hp){
            return memory.moves[story_pick_move(logger, memory, settings, foe, foe_hp)];
        };
        auto name = [](int move){
            return move < 0 ? std::string("no move") : std::string(AutoStoryDex::moves()[(size_t)move].name);
        };

        //  GRIMER disables TACKLE: VINE WHIP for two turns, then TACKLE again.
        {
            StoryBattleMemory memory;
            knows(memory, {"TACKLE", "GROWL", "SLEEP POWDER", "VINE WHIP"});
            std::string used;
            for (int turn = 0; turn < 6; turn++){
                int slot = story_pick_move(logger, memory, settings, "grimer", 0.8);
                if (slot == 0 && turn >= 1 && turn < 3){
                    check(!memory.refused.refuse(slot, true, 3, 35), "DISABLE taken for no PP");
                    slot = story_pick_move(logger, memory, settings, "grimer", 0.8);
                }
                used += name(memory.moves[slot]) + " ";
                memory.refused.turn(slot);
            }
            check(
                used == "TACKLE VINE WHIP VINE WHIP TACKLE TACKLE TACKLE ",
                "the moves against GRIMER with TACKLE disabled: " + used
            );
        }
        //  VINE WHIP has no PP left: TACKLE is tried every turn, but never twice
        //  in the same one.
        {
            StoryBattleMemory memory;
            knows(memory, {"TACKLE", "GROWL", "SLEEP POWDER", "VINE WHIP"});
            memory.no_pp = 1 << 3;
            for (int turn = 0; turn < 4; turn++){
                check(name(pick(memory, "grimer", 0.8)) == "TACKLE", "the only attack is not tried again");
                memory.refused.refuse(0, true, 3, 35);
                const int other = story_pick_move(logger, memory, settings, "grimer", 0.8);
                check(other == 1 || other == 2, "TACKLE again in the turn it was refused in");
                memory.refused.turn(other);
            }
        }
        //  The next battle: free again.
        {
            StoryBattleMemory memory;
            knows(memory, {"TACKLE", "GROWL", "SLEEP POWDER", "VINE WHIP"});
            memory.refused.refuse(0, true, 3, 35);
            check(name(pick(memory, "grimer", 1)) == "VINE WHIP", "TACKLE in the turn it was refused in");
            memory.refused.battle_over();
            check(name(pick(memory, "grimer", 1)) == "TACKLE", "TACKLE still left out in the next battle");
        }
        //  Refused without a word: by the PP used, or the third time in a row.
        {
            StoryRefusedMoves refused;
            check(refused.refuse(2, false, 10, 10) && refused.left_out() == 0, "all 10 PP used is out of PP");
            check(!refused.refuse(0, false, 3, 35) && refused.left_out() == 1, "the first time");
            refused.turn(3);
            refused.turn(3);
            check(!refused.refuse(0, false, 3, 35), "the second time");
            refused.battle_over();
            check(refused.left_out() == 0 && refused.refuse(0, false, 3, 35), "the third time, in the next battle");
            check(!refused.refuse(0, false, 3, 35), "counted from the start again");
            refused.turn(0);
            check(!refused.refuse(0, false, 3, 35) && !refused.refuse(0, false, 3, 35), "it went through in between");
            check(!refused.refuse(0, true, 40, 35), "DISABLE read, whatever the PP");
            check(!refused.refuse(-1, false, 0, 0) && !refused.refuse(4, false, 0, 0), "no such slot");
        }
        //  Who has no PP left for any move is known until the party is healed,
        //  also while another one is out.
        {
            check(story_says("blastoise has no moves left!", "moves left"), "no moves left");
            check(!story_says("lapras has no energy left to battle!", "moves left"), "no energy left is not that");
            //  Poison on the way ("FLAREON fainted..."), and the texts of the
            //  game that come nearest to it.
            const Language language = story_language();
            std::string who;
            story_set_language(Language::English);
            check(story_says_fainted_walking("flareon fainted...", &who) && who == "flareon", "FLAREON fainted...");
            check(story_says_fainted_walking("F1AREON fa1nted", &who), "a letter of each read wrong");
            check(story_says_fainted_walking("mr. mime fainted..."), "MR. MIME fainted...");
            check(story_says_fainted_walking("kangaskhan fainted..."), "the longest names");
            check(!story_says_fainted_walking("fainted"), "no name");
            check(story_may_say_fainted_walking("flareon") && story_may_say_fainted_walking("kangaskhan fai"), "still being printed");
            check(!story_may_say_fainted_walking("repel's effect wo"), "the REPEL, still being printed");
            check(!story_may_say_fainted_walking("hey! you're trai"), "a trainer, still being printed");
            check(!story_says_fainted_walking("repel's effect wore off..."), "the REPEL");
            check(!story_says_fainted_walking("my pokemon was poisoned! it fainted while we were walking!"), "someone who talks of it");
            check(!story_says_fainted_walking("pokemon centers heal your tired, hurt, or fainted"), "heals the fainted");
            check(!story_says_fainted_walking("revive is costly, but it revives fainted"), "REVIVE");
            story_set_language(Language::Spanish);
            check(story_says_fainted_walking("flareon se debilito...", &who) && who == "flareon", "FLAREON se debilito...");
            check(story_may_say_fainted_walking("kangaskhan se deb"), "still being printed, in Spanish");
            check(!story_says_fainted_walking("has debilitado a mi pokemon!"), "someone who lost");
            story_set_language(language);
            check(story_same_name("flareon", "flareon") && story_same_name("fareon", "flareon"), "a letter of the name missing");
            check(story_same_name("nidoranf", "nidoran-f") && story_same_name("mrmime", "mr-mime"), "names with marks");
            check(!story_same_name("vaporeon", "flareon") && !story_same_name("pidgey", "pidgeotto"), "another species");
            //  Who of the team it was.
            const std::set<std::string> nobody;
            const std::set<std::string> eevee{"eevee", "flareon"};
            check(story_front_wore_out("blastoise", 0, "", "", nobody), "the starter is in front");
            check(!story_front_wore_out("oddish", 1, "blastoise", "", nobody), "a member further back");
            check(story_front_wore_out("oddish", 1, "oddish", "", nobody), "a member that was seen in front");
            check(story_front_wore_out("fluffy", -1, "", "", nobody), "a nickname");
            check(!story_front_wore_out("blastoise", 0, "", "flareon", eevee), "the starter, while another one trains in front");
            check(story_front_wore_out("flareon", 2, "", "eevee", eevee), "what the one that trains became");
            check(story_front_wore_out("fluffy", -1, "", "charizard", nobody), "a nickname in front, in the Level Trainer");
            check(!story_front_wore_out("pidgey", -1, "", "charizard", nobody), "another one of the party there");
            StoryBattleMemory memory;
            memory.no_moves_left = true;
            memory.no_list_in_row = 2;
            memory.team_no_moves.insert(0);
            memory.reset_active();
            check(!memory.no_moves_left && memory.no_list_in_row == 0, "the one that comes in has its moves");
            check(memory.team_no_moves.count(0) == 1, "the one before it still has none");
            memory.pp_restored();
            check(memory.team_no_moves.empty(), "healed: all PP back");
        }

        //  LEECH SEED: in a trainer battle, where it saves a turn.
        auto seeds = [&](const std::string& foe, double foe_hp, bool expected, const std::string& what){
            StoryBattleMemory memory;
            knows(memory, {"TACKLE", "GROWL", "LEECH SEED", "VINE WHIP"});
            check((name(pick(memory, foe, foe_hp)) == "LEECH SEED") == expected, "LEECH SEED: " + what);
        };
        seeds("grimer", 1, false, "not in a wild battle");
        settings.trainer_battle = true;
        seeds("grimer", 1, true, "on GRIMER");
        seeds("koffing", 1, true, "on KOFFING");
        seeds("grimer", 0.2, false, "not on a GRIMER that is nearly down");
        seeds("geodude", 1, false, "not on GEODUDE, that VINE WHIP brings down");
        seeds("oddish", 1, false, "not on a GRASS Pokemon");
        seeds("tentacruel", 1, false, "not on TENTACRUEL (LIQUID OOZE)");
        seeds("", 1, false, "not on a foe that was not read");
        seeds("grimer", -1, false, "not without the foe's HP");
        {
            StoryBattleMemory memory;
            knows(memory, {"TACKLE", "GROWL", "LEECH SEED", "VINE WHIP"});
            memory.seed_picks = 1;
            check(name(pick(memory, "grimer", 1)) == "LEECH SEED", "LEECH SEED: once more after a miss");
            memory.seed_picks = 2;
            check(name(pick(memory, "grimer", 1)) == "TACKLE", "LEECH SEED: not a third time");
            memory.reset_foe();
            check(name(pick(memory, "koffing", 1)) == "LEECH SEED", "LEECH SEED: on the next foe");
            memory.foe_seeded = true;
            check(name(pick(memory, "koffing", 0.8)) != "LEECH SEED", "LEECH SEED: not on a foe that has it");
            memory.foe_seeded = false;
            memory.no_pp = 1 << 2;
            check(name(pick(memory, "koffing", 1)) != "LEECH SEED", "LEECH SEED: without PP");
            settings.lead_species = nullptr;
            settings.lead_level = 0;
            memory.no_pp = 0;
            check(name(pick(memory, "koffing", 1)) != "LEECH SEED", "LEECH SEED: without an estimate");
        }
        check(leech_seed_saves_a_turn(1, 0.2) && !leech_seed_saves_a_turn(1, 0.3), "a turn sooner: 5 hits or 4, 4 or 4");
        check(!leech_seed_saves_a_turn(0, 0.2) && !leech_seed_saves_a_turn(1, 0), "nothing to compare");

        //  A hit without damage: a miss, unless an ability can take it. (How
        //  many species of the POKeDEX: a name written another way there would
        //  go unnoticed.)
        auto swallowers = [&](const std::string& type){
            int count = 0;
            for (const AutoStoryDex::SpeciesInfo& species : AutoStoryDex::species()){
                count += story_foe_may_swallow(species.slug, type) ? 1 : 0;
            }
            return count;
        };
        const int any = swallowers("grass");
        check(any == 8, "species that may change their type: " + std::to_string(any));
        const std::vector<std::pair<std::string, int>> abilities{
            {"fire", 9}, {"water", 9}, {"electric", 3}, {"ground", 17}, {"normal", 6},
        };
        for (const auto& [type, count] : abilities){
            const int found = swallowers(type) - any;
            check(found == count, "species that may swallow " + type + ": " + std::to_string(found));
        }
        check(!story_foe_may_swallow("dragonite", "electric"), "THUNDER on DRAGONITE missed");
        check(story_foe_may_swallow("jolteon", "electric"), "THUNDER on JOLTEON (VOLT ABSORB)");
        check(story_foe_may_swallow("gengar", "ground") && !story_foe_may_swallow("arbok", "ground"), "EARTHQUAKE at Agatha");
        check(story_foe_may_swallow("", "electric"), "a foe that was not read");

        //  LEVITATE is known: Venusaur's EARTHQUAKE is not for Agatha's
        //  GENGARs and HAUNTER, though POISON is weak to it.
        StoryBattleSettings venusaur;
        venusaur.lead_type1 = AutoStoryDex::Type::GRASS;
        venusaur.lead_type2 = AutoStoryDex::Type::POISON;
        const std::vector<std::string> known{"CUT", "RAZOR LEAF", "SWEET SCENT", "EARTHQUAKE"};
        int known_moves[4] = {-1, -1, -1, -1};
        for (size_t slot = 0; slot < known.size(); slot++){
            for (size_t i = 0; i < AutoStoryDex::moves().size(); i++){
                if (known[slot] == AutoStoryDex::moves()[i].name){
                    known_moves[slot] = (int)i;
                }
            }
        }
        for (const std::string foe : {"gengar", "haunter", "gastly", "weezing"}){
            const int slot = story_best_move(known_moves, venusaur, foe);
            check(slot >= 0 && slot < 3, "EARTHQUAKE on " + foe + ", which has LEVITATE");
        }
        check(story_best_move(known_moves, venusaur, "arbok") == 3, "EARTHQUAKE on ARBOK");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};



//  Where the player stands when the video missed a whole run (the computer
//  stood still for a moment): the map tells, on every long run of the story.
class Test_PlacesOnRuns : public UnitTest{
public:
    Test_PlacesOnRuns()
        : UnitTest("PokemonFRLG::AutoStory the player is found anywhere on a run")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        size_t runs = 0;
        std::string failures;
        for (const std::string& line : test_places_on_runs(runs)){
            failures += line + "; ";
        }
        if (runs < 1000){
            failures += "only " + std::to_string(runs) + " runs";
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};



//  The party slot where the starter waits while another one trains in front, for
//  the start of the program in the middle of a training. (The steps that train
//  a Pokemon of the boxes name no slot: it was looked for in "slot -1", and the
//  starter was put in front and back again. 27 December 2026.)
class Test_TrainingSlots : public UnitTest{
public:
    Test_TrainingSlots()
        : UnitTest("PokemonFRLG::AutoStory every training knows the party slot of the starter")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        size_t boxes = 0;
        size_t members = 0;
        std::string failures;
        for (const std::string& line : test_training_slots(boxes, members)){
            failures += line + "; ";
        }
        if (boxes < 60 || members < 20){
            failures += "only " + std::to_string(boxes) + " trainings of the boxes and " +
                std::to_string(members) + " of team members";
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};



//  "Fossil at Mt. Moon" on Automatic: the DOME FOSSIL with Squirtle too since 28
//  December 2026, and a game that took its fossil before goes on with that one.
class Test_AutomaticFossil : public UnitTest{
public:
    Test_AutomaticFossil()
        : UnitTest("PokemonFRLG::AutoStory the fossil of Mt. Moon by the starter, or the one the game took")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        size_t starts = 0;
        std::string failures;
        for (const std::string& line : test_automatic_fossil(starts)){
            failures += line + "; ";
        }
        if (starts < 1000){
            failures += "only " + std::to_string(starts) + " starts";
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};



//  A video that stood still while the player walked on: the longest time
//  between two pictures, and how old the last one is.
class Test_VideoGap : public UnitTest{
public:
    Test_VideoGap()
        : UnitTest("PokemonFRLG::AutoStory a video that stood still during a walk is noticed")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const WallClock now = current_time();
        //  A walk with pictures at these times, in ms from now: its longest
        //  gap, and how old its last picture is.
        struct Seen{
            int64_t gap;
            int64_t age;
        };
        const auto walk = [&](const std::vector<int>& times){
            WalkTracker tracker(DPAD_DOWN, 16, ImageFloatBox(0, 0, 1, 1));
            for (int time : times){
                ImageRGB32 picture(240, 160);
                picture.fill(0xff808080);
                tracker.process_frame(VideoSnapshot(std::move(picture), now + Milliseconds(time)));
            }
            return Seen{tracker.longest_gap().count(), tracker.last_picture_age().count()};
        };
        std::string failures;
        const auto check = [&](bool fine, const char* what){
            if (!fine){
                failures += std::string(what) + "; ";
            }
        };
        check(walk({}).gap == 0 && walk({}).age == 0, "no picture yet");
        check(walk({0, 50, 100, 150}).gap == 50, "a picture every 50 ms");
        check(walk({0, 50, 100, 1200, 1250}).gap == 1100, "1.1 seconds without one");
        check(walk({0, 50, 50, 50, 700}).gap == 650, "the same picture is no new one");
        //  The first look of a walk can get a picture that is much older: the
        //  walk was not under way then.
        check(walk({-5000, 40, 90}).gap <= 50, "an old picture at the start");
        check(walk({-2000, -1900}).age >= 1900, "how old the last picture is");
        if (!failures.empty()){
            return failures;
        }
        return true;
    }
};



//  B only with both HP boxes on the screen: on the background of an evolution it
//  stops the evolution. Painted with the colors of that scene (1 January 2027:
//  an ABRA stayed one up to level 19).
class Test_BothHpBoxes : public UnitTest{
public:
    Test_BothHpBoxes()
        : UnitTest("PokemonFRLG::AutoStory both HP boxes")
    {
        m_memory = 1920ull * 1080 * 4;
    }
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](const std::string& what, const ImageRGB32& frame, bool bars, bool expected){
            if ((read_foe_hp(frame) >= 0 && read_player_hp(frame) > 0) != bars){
                failures += what + ": the bars " + (bars ? "are not read; " : "are read; ");
            }
            if (both_hp_boxes(frame) != expected){
                failures += what + ": the boxes " + (expected ? "are not seen; " : "are seen; ");
            }
        };
        for (size_t height : {(size_t)720, (size_t)1080}){
            const std::string size = std::to_string(height) + "p ";
            check(size + "a battle", screen(height, CREAM, CREAM, 30), true, true);
            check(size + "a battle, no HP left", screen(height, CREAM, CREAM, 0), false, false);
            check(size + "an evolution", screen(height, EVOLUTION, EVOLUTION, 30), true, false);
            check(size + "only the foe's box", screen(height, CREAM, EVOLUTION, 30), true, false);
            check(size + "only the player's box", screen(height, EVOLUTION, CREAM, 30), true, false);
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }

private:
    static constexpr uint32_t EVOLUTION = 0xff293131;

    //  "foe" and "own": what is around the two bars.
    static ImageRGB32 screen(size_t height, uint32_t foe, uint32_t own, int filled){
        ImageRGB32 frame(height * 16 / 9, height);
        paint(frame, 0, 0, 240, 160, EVOLUTION);
        paint(frame, 14, 18, 102, 41, foe);
        paint(frame, 138, 77, 226, 105, own);
        paint(frame, 52, 33, 100, 37, EVOLUTION);
        paint(frame, 174, 90, 222, 95, EVOLUTION);
        paint(frame, 174, 90, 174 + filled, 95, 0xff7ab5de);
        return frame;
    }
};



//  The YES/NO box of the nurse's question, painted at the places of the game's
//  script: the floor of a Pokemon Center with the lines of its tiles, the
//  text box, and the box from x = "left" to "right" with the two words in it.
//  (The test repository has no picture of it.)
class Test_NurseQuestion : public UnitTest{
public:
    Test_NurseQuestion()
        : UnitTest("PokemonFRLG::AutoStory the nurse's YES/NO box")
    {
        m_memory = 1920ull * 1080 * 4;
    }
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](const char* what, const ImageRGB32& frame, bool nurse, bool others){
            NurseQuestionDetector nurse_box(COLOR_RED);
            SelectionDialogDetector other_box(COLOR_RED);
            if (nurse_box.detect(frame) != nurse){
                failures += std::string(what) + ": the nurse's box " + (nurse ? "not seen; " : "seen; ");
            }
            if (other_box.detect(frame) != others){
                failures += std::string(what) + ": the box of the other questions " + (others ? "not seen; " : "seen; ");
            }
        };
        for (size_t height : {(size_t)720, (size_t)1080}){
            check("no box yet", screen(height, 0, 0, false), false, false);
            check("the nurse's box", screen(height, 160, 192, true), true, false);
            check("a white floor at her box", screen(height, 160, 192, false), false, false);
            check("the box of the other questions", screen(height, 168, 216, true), false, true);
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }

private:
    static ImageRGB32 screen(size_t height, double left, double right, bool words){
        ImageRGB32 frame(height * 16 / 9, height);
        paint(frame, 0, 0, 240, 160, 0xfff0e8a0);
        for (int line = 7; line < 240; line += 8){
            paint(frame, line, 0, line + 1, 160, 0xffd0c888);
            paint(frame, 0, line, 240, std::min(line + 1, 160), 0xffd0c888);
        }
        paint(frame, 8, 114, 232, 158, DARK);
        paint(frame, 9, 115, 231, 157, WHITE);
        if (right > left){
            paint(frame, left - 6, 66, right + 6, 110, DARK);
            paint(frame, left - 3, 69, right + 3, 107, WHITE);
        }
        if (words){
            //  Of each letter two upright lines: three letters and two.
            for (int letter = 0; letter < 5; letter++){
                const double x = left + 8 + 6 * (letter % 3);
                const double y = letter < 3 ? 77 : 91;
                paint(frame, x + 0.2, y, x + 0.8, y + 9, DARK);
                paint(frame, x + 4.2, y, x + 4.8, y + 9, DARK);
            }
        }
        return frame;
    }
};



//  The two questions a program that throws balls can get, painted at the
//  places of the game's battle_message.c and battle_bg.c: "Use next
//  POKeMON?" (one line) and "Give a nickname to the / captured X?". YES only
//  to the first, and never to a box without text. (The test repository has
//  no picture of them.)
class Test_NextPokemonQuestion : public UnitTest{
public:
    Test_NextPokemonQuestion()
        : UnitTest("PokemonFRLG::AutoStory \"Use next POKeMON?\" or the nickname")
    {
        m_memory = 1920ull * 1080 * 4;
    }
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](const char* what, const ImageRGB32& frame, bool next){
            StoryQuestionDetector question(COLOR_RED);
            if (!question.detect(frame)){
                failures += std::string(what) + ": the question not seen; ";
            }
            if (asks_for_next_pokemon(frame) != next){
                failures += std::string(what) + (next ? ": NO; " : ": YES; ");
            }
        };
        for (size_t height : {(size_t)720, (size_t)1080}){
            check("Use next POKeMON?", screen(height, 17, 0), true);
            check("the nickname of a MEW", screen(height, 22, 13), false);
            check("the nickname of a CHARMANDER", screen(height, 22, 20), false);
            check("no text", screen(height, 0, 0), false);
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }

private:
    //  "first" and "second": the letters of the two lines, two upright lines
    //  each. The last letter is the "?", two rows higher than the others.
    static ImageRGB32 screen(size_t height, int first, int second){
        const uint32_t TEAL = 0xff28516a;
        ImageRGB32 frame(height * 16 / 9, height);
        paint(frame, 0, 0, 240, 160, 0xfff0e8a0);
        paint(frame, 0, 114, 240, 160, DARK);
        paint(frame, 4, 117, 236, 155, TEAL);
        const int letters[2] = {first, second};
        for (int line = 0; line < 2; line++){
            for (int letter = 0; letter < letters[line]; letter++){
                const bool question_mark = letter + 1 == letters[line] && (line == 1 || second == 0);
                const double x = 10 + 6 * letter;
                const double y = 124 + 16 * line;
                paint(frame, x + 0.2, y - (question_mark ? 2 : 0), x + 0.8, y + 9, WHITE);
                paint(frame, x + 4.2, y - (question_mark ? 2 : 0), x + 4.8, y + 9, WHITE);
            }
        }
        //  The YES/NO box, with the two words in it.
        paint(frame, 184, 64, 240, 112, DARK);
        paint(frame, 187, 67, 236, 109, WHITE);
        for (int letter = 0; letter < 5; letter++){
            const double x = 200 + 6 * (letter % 3);
            const double y = letter < 3 ? 77 : 91;
            paint(frame, x + 0.2, y, x + 0.8, y + 9, DARK);
            paint(frame, x + 4.2, y, x + 4.8, y + 9, DARK);
        }
        return frame;
    }
};



//  A battle's text box, painted in its teal at the places of the game's
//  battle_bg.c, with and without the red arrow of a page that waits for A; and
//  the floors that passed for it: the sea, white, gray and the black below a
//  small room, with something red on them. (Dotted Hole, 30 December 2026: on
//  its white border AI Plays read "A battle: its text box says """ and did not
//  walk.) Also in the colors of DISTORTIONS, but for the sea made 30% darker,
//  more than any known capture card does: it is as bright as the box of a
//  bright card then.
class Test_BattleTextBoxColor : public UnitTest{
public:
    Test_BattleTextBoxColor()
        : UnitTest("PokemonFRLG::AutoStory a battle's text box, not the sea or a white floor")
    {
        m_memory = 2 * 1920ull * 1080 * 4;
    }
    virtual UnitTestResult run(Logger&, CancellableScope& scope) const override{
        struct Ground{
            const char* name;
            uint32_t color;
            bool box;
        };
        const Ground GROUNDS[] = {
            {"the text box",            0xff28516a, true},
            {"the text box, captured",  0xff225879, true},
            {"the sea",                 0xff4a82de, false},
            {"deep water",              0xff4f88da, false},
            {"a white border",          0xfffcfcf9, false},
            {"gray",                    0xff464646, false},
            {"light gray",              0xffc8c8d0, false},
            {"black",                   0xff000000, false},
            {"nearly black",            0xff070707, false},
            {"black with some blue",    0xff02060a, false},
        };
        std::string failures;
        for (const Ground& ground : GROUNDS){
            for (bool red : {false, true}){
                scope.throw_if_cancelled();
                const ImageRGB32 frame = screen(ground.color, red);
                check(failures, ground.name, "as it is", frame, ground.box, red);
                for (const Distortion& distortion : DISTORTIONS){
                    if (!ground.box && std::string(distortion.name) == "30% darker"){
                        continue;
                    }
                    check(failures, ground.name, distortion.name, distort(frame, distortion), ground.box, red);
                }
            }
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }

private:
    static void check(
        std::string& failures, const char* ground, const char* colors,
        const ImageRGB32& frame, bool box, bool red
    ){
        BattleDialogDetector text_box(COLOR_RED);
        AdvanceBattleDialogDetector arrow(COLOR_RED);
        const std::string what = std::string(ground) + (red ? " with red" : "") + " [" + colors + "]";
        //  (The red of the arrow has limits of its own: in other colors it
        //  can be missed, never seen where it is not.)
        const bool as_it_is = std::string(colors) == "as it is";
        if (text_box.detect(frame) != box){
            failures += what + ": the box " + (box ? "not seen; " : "seen; ");
        }
        const bool seen = arrow.detect(frame);
        if (seen && !(box && red)){
            failures += what + ": the arrow seen; ";
        }else if (!seen && box && red && as_it_is){
            failures += what + ": the arrow not seen; ";
        }
    }
    static ImageRGB32 screen(uint32_t ground, bool red){
        ImageRGB32 frame(1280, 720);
        paint(frame, 0, 0, 240, 160, 0xfff0e8a0);
        paint(frame, 0, 112, 240, 160, ground);
        if (red){
            paint(frame, 120, 140, 127, 145, 0xffe70808);
        }
        return frame;
    }
};



//  Someone talking, in three languages and from different capture cards.
const char* const TALKS[] = {
    "PokemonFRLG/AdvanceWhiteDialogDetector/English-Bulba_True.png",
    "PokemonFRLG/AdvanceWhiteDialogDetector/Ger-KennyExile-Bulba_True.png",
    "PokemonFRLG/AdvanceWhiteDialogDetector/MacOS-not-ili-Char_True.png",
    "PokemonFRLG/AdvanceWhiteDialogDetector/Spanish-AlejaKaiser-Bulba_True.png",
};

//  The text box of a sign (SignTextDetector), painted in the colors of the
//  game's own picture of it, next to that of someone talking, a white floor
//  and a battle's text box. (A picture of a real one is in no test
//  repository.) In other colors it can be missed: then it is someone talking,
//  as it was before. Nothing else may pass for it in any color.
class Test_SignText : public UnitTest{
public:
    Test_SignText()
        : UnitTest("PokemonFRLG::AutoStory the text of a sign, not someone talking")
    {
        m_memory = 2 * 1920ull * 1080 * 4;
    }
    virtual UnitTestResult run(Logger&, CancellableScope& scope) const override{
        std::string failures;
        auto check = [&](const char* what, const ImageRGB32& frame, bool sign){
            SignTextDetector detector(COLOR_RED);
            if (detector.detect(frame) != sign){
                failures += std::string(what) + (sign ? ": not seen; " : ": seen; ");
            }
            for (const Distortion& distortion : DISTORTIONS){
                scope.throw_if_cancelled();
                if (!sign && detector.detect(distort(frame, distortion))){
                    failures += std::string(what) + " [" + distortion.name + "]: seen; ";
                }
            }
        };
        for (size_t height : {(size_t)720, (size_t)1080}){
            check("a sign", screen(height, Box::SIGN, true), true);
            check("a sign without its text yet", screen(height, Box::SIGN, false), true);
            check("someone talking", screen(height, Box::TALK, true), false);
            check("a white floor", screen(height, Box::WHITE_FLOOR, false), false);
            check("a battle's text box", screen(height, Box::BATTLE, true), false);
            check("no box", screen(height, Box::NONE, false), false);
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }

private:
    enum class Box{ NONE, SIGN, TALK, WHITE_FLOOR, BATTLE };
    static ImageRGB32 screen(size_t height, Box box, bool text){
        ImageRGB32 frame(height * 16 / 9, height);
        paint(frame, 0, 0, 240, 160, 0xff73cea5);
        switch (box){
        case Box::NONE:
            break;
        case Box::SIGN:
            paint(frame, 4, 114, 236, 158, 0xff6b737b);
            paint(frame, 7, 117, 233, 156, 0xffcecede);
            paint(frame, 15, 118, 225, 154, 0xffffffff);
            break;
        case Box::TALK:
            paint(frame, 5, 114, 235, 158, 0xff4a73a3);
            paint(frame, 6, 115, 234, 157, 0xffa5d6e6);
            paint(frame, 8, 117, 232, 155, 0xffffffff);
            paint(frame, 10, 125, 14, 146, 0xffe6f8ff);
            paint(frame, 226, 125, 230, 146, 0xffe6f8ff);
            break;
        case Box::WHITE_FLOOR:
            paint(frame, 0, 100, 240, 160, 0xffffffff);
            break;
        case Box::BATTLE:
            paint(frame, 0, 114, 240, 160, DARK);
            paint(frame, 4, 117, 236, 155, 0xff28516a);
            break;
        }
        if (text){
            const uint32_t color = box == Box::BATTLE ? 0xffffffff : 0xff606060;
            for (int letter = 0; letter < 16; letter++){
                paint(frame, 18 + 6 * letter, 125, 19 + 6 * letter, 133, color);
            }
        }
        return frame;
    }
};

//  The same on real pictures of someone talking: never a sign, in no color.
class Test_TalkIsNoSign : public ImageUnitTest{
public:
    Test_TalkIsNoSign(const std::string& image)
        : ImageUnitTest("PokemonFRLG::AutoStory someone talking is no sign - " + image, {image})
    {
        m_memory += MAX_TEST_IMAGE_RGB32_BYTES;     //  the re-colored copy
    }
private:
    UnitTestResult run_on_images(
        Logger&, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        SignTextDetector detector(COLOR_RED);
        std::string failures;
        if (detector.detect(images[0])){
            failures += "seen; ";
        }
        for (const Distortion& distortion : DISTORTIONS){
            scope.throw_if_cancelled();
            if (detector.detect(distort(images[0], distortion))){
                failures += std::string("seen [") + distortion.name + "]; ";
            }
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};



//  The "POKeDEX" number of the load menu, painted at the places of the game's
//  main_menu.c in the two colors of the text: blue for a boy's save, pink
//  for a girl's. (The test repository has no picture of the load menu.)
class Test_LoadMenuDexCount : public UnitTest{
public:
    Test_LoadMenuDexCount()
        : UnitTest("PokemonFRLG::AutoStory the POKeDEX number of the load menu")
    {
        m_memory = 1920ull * 1080 * 4;
    }
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const uint32_t BLUE = 0xff2184ff;
        const uint32_t PINK = 0xffff18ad;
        const uint32_t SHADOW = 0xffd5d5cd;
        const uint32_t GRAY = 0xff626262;       //  "CONTINUE", "NEW GAME"
        std::string failures;
        auto check = [&](const std::string& what, const ImageRGB32& frame, int expected){
            const int count = read_load_menu_dex_count(frame);
            if (count != expected){
                failures += what + ": expected " + std::to_string(expected) + ", received " + std::to_string(count) + "; ";
            }
        };
        for (size_t height : {(size_t)720, (size_t)1080}){
            const std::string at = " at " + std::to_string(height) + "p";
            check("blue 150" + at, screen(height, "150", BLUE, SHADOW), 150);
            check("pink 150" + at, screen(height, "150", PINK, SHADOW), 150);
            check("blue 5" + at, screen(height, "5", BLUE, SHADOW), 5);
            check("pink 5" + at, screen(height, "5", PINK, SHADOW), 5);
            //  Only shadow, or the gray of the menu's other text: not the number.
            check("no text" + at, screen(height, "150", SHADOW, SHADOW), -1);
            check("gray text" + at, screen(height, "150", GRAY, SHADOW), -1);
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }

private:
    //  The digits 0, 1 and 5 of the game's normal font: nine rows of 5 pixels.
    static const char* glyph(char digit){
        switch (digit){
        case '0': return ".###." "#...#" "#...#" "#...#" "#...#" "#...#" "#...#" "#...#" ".###.";
        case '1': return "..#.." ".##.." "..#.." "..#.." "..#.." "..#.." "..#.." "..#.." ".###.";
        default:  return "#####" "#...." "#...." "#...." "####." "....#" "....#" "#...#" ".###.";
        }
    }
    static ImageRGB32 screen(size_t height, const std::string& number, uint32_t ink, uint32_t shadow){
        ImageRGB32 frame(height * 16 / 9, height);
        paint(frame, 0, 0, 240, 160, 0xffa4c5f6);
        paint(frame, 24, 8, 216, 88, WHITE);
        //  Of the label, seven letters: one upright line and its shadow each.
        for (int letter = 0; letter < 7; letter++){
            const double x = 26 + 6 * letter;
            paint(frame, x + 1, 60, x + 2, 69, shadow);
            paint(frame, x, 60, x + 1, 69, ink);
        }
        for (size_t c = 0; c < number.size(); c++){
            const char* bits = glyph(number[c]);
            const double left = 86 + 6 * (double)c;
            for (int layer = 0; layer < 2; layer++){
                for (int row = 0; row < 9; row++){
                    for (int column = 0; column < 5; column++){
                        if (bits[row * 5 + column] != '#'){
                            continue;
                        }
                        const double x = left + column + (layer == 0 ? 1 : 0);
                        paint(frame, x, 60 + row, x + 1, 61 + row, layer == 0 ? shadow : ink);
                    }
                }
            }
        }
        return frame;
    }
};



//  How many species one save can have: not the two of the fossil that was not
//  taken. (The run that had them all, on 28 December 2026, said "173 of 175".)
class Test_CollectionCount : public UnitTest{
public:
    Test_CollectionCount()
        : UnitTest("PokemonFRLG::AutoStory the POKeDEX count is without the fossil that was not taken")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        StaticTextOption summary("");
        StoryCollectionTable table(summary);
        for (int game = 0; game < 2; game++){
            for (int starter = 0; starter < 3; starter++){
                for (StoryFossil fossil : {StoryFossil::DOME, StoryFossil::HELIX}){
                    table.set_game(game, starter, (int)fossil);
                    table.clear_counts();
                    const std::string name = table.game_name() + ", the " + story_fossil_name(fossil) + " FOSSIL: ";
                    const auto check = [&](const char* what, size_t with_one, size_t out_of, bool all_caught){
                        size_t registered = 0;
                        size_t total = 0;
                        size_t to_catch = 0;
                        table.counts_summary(registered, total, to_catch);
                        if (registered != with_one || total != out_of || (to_catch == 0) != all_caught){
                            failures += name + what + ": " + std::to_string(registered) + " of " + std::to_string(total) +
                                " species, " + std::to_string(to_catch) + " catches to make; ";
                        }
                    };
                    const size_t species = table.current_rows() - 2;
                    check("a new game", 0, species, false);
                    //  Everything that this save can have.
                    for (const auto& item : table.snapshot()){
                        if (!story_fossil_excluded(item.first, (int)fossil)){
                            table.at_least(item.first, std::max(1, table.needed(item.first)));
                        }
                    }
                    check("everything", species, species, true);
                    table.at_least(fossil == StoryFossil::DOME ? "omanyte" : "kabuto", 1);
                    check("one of the other fossil by a trade", species + 1, species + 1, true);
                }
            }
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


}


void add_tests_AutoStoryReaders(UnitTestDatabase& database){
    database.add<Test_SaveNotedAtStop>();
    database.add<Test_FixedDamageWeakening>();
    database.add<Test_FewestTurns>();
    database.add<Test_RefusedMoves>();
    database.add<Test_PlacesOnRuns>();
    database.add<Test_TrainingSlots>();
    database.add<Test_AutomaticFossil>();
    database.add<Test_VideoGap>();
    database.add<Test_BothHpBoxes>();
    database.add<Test_NurseQuestion>();
    database.add<Test_NextPokemonQuestion>();
    database.add<Test_BattleTextBoxColor>();
    database.add<Test_SignText>();
    for (const char* path : TALKS){
        database.add<Test_TalkIsNoSign>(path);
    }
    database.add<Test_LoadMenuDexCount>();
    database.add<Test_CollectionCount>();
    for (const Picture& picture : ENCOUNTERS){
        database.add<Test_CaughtMark>(picture.path, picture.mark);
        database.add<Test_FoeHp>(picture.path);
        //  The player's bar is not asked about on the first frame (see above).
        database.add<Test_Distorted>(picture.path, picture.mark, 1.0, -2.0);
    }
    for (const char* path : ENCOUNTERS_WITHOUT_PLAYER_BOX){
        database.add<Test_PlayerHp>(path, -1.0);
    }
    for (const char* path : MOVE_MENUS){
        database.add<Test_CaughtMark>(path, 1);
        database.add<Test_FoeHp>(path);
        database.add<Test_PlayerHp>(path, 1.0);
        database.add<Test_Distorted>(path, 1, 1.0, 1.0);
        database.add<Test_Paralyzed>(path);
        database.add<Test_EmptyMoveSlot>(path);
    }
    //  Bars of a Pokemon that took damage, on the full ones of the move menu:
    //  the filled part is "columns filled / 48".
    const std::string menu = MOVE_MENUS[2];
    for (int filled : {0, 12, 24, 36, 47}){
        const std::string what = std::to_string(filled) + " of 48 filled";
        database.add<Test_PaintedBar>(what, menu, true, filled, 48, EMPTY_BAR, filled / 48.0);
        database.add<Test_PaintedBar>(what, menu, false, filled, 48, EMPTY_BAR, filled / 48.0);
    }
    //  Not a bar: a part covered, or filled columns after empty ones.
    database.add<Test_PaintedBar>("10 columns covered", menu, true, 20, 30, WHITE, -1.0);
    database.add<Test_PaintedBar>("10 columns covered", menu, false, 20, 30, WHITE, -1.0);
    database.add<Test_PaintedBar>("10 columns dark red", menu, true, 38, 48, DARK_RED, -1.0);
    database.add<Test_PaintedBar>("10 columns dark red", menu, false, 38, 48, DARK_RED, -1.0);
    database.add<Test_PaintedBar>("empty before filled", menu, true, 0, 24, EMPTY_BAR, -1.0);
    database.add<Test_PaintedBar>("empty before filled", menu, false, 0, 24, EMPTY_BAR, -1.0);
    //  The mark: a speck is not a mark, something between is not clear, a
    //  ball sized spot is the mark; and the mark painted over is no mark.
    const std::string no_mark = ENCOUNTERS[0].path;     //  ARTICUNO
    const std::string mark = ENCOUNTERS[1].path;        //  CHANSEY
    database.add<Test_PaintedMark>("one speck", no_mark, 20, 31, 1, 1, DARK, 0);
    database.add<Test_PaintedMark>("2 x 4 spot", no_mark, 20, 31, 2, 4, DARK, -1);
    database.add<Test_PaintedMark>("4 x 5 spot", no_mark, 20, 31, 4, 5, DARK, 1);
    database.add<Test_PaintedMark>("mark painted over", mark, 20, 30, 8, 8, CREAM, 0);
    //  No box: the area is not cream (the rectangle is bigger than the mark,
    //  the box around it is painted too).
    database.add<Test_PaintedMark>("box not cream", no_mark, 14, 30, 22, 8, GREY, -1);
    //  The bag while catching: not on a battle screen, on the bag pictures
    //  of the BagDetector tests (the POKe BALLS pocket among them).
    for (const Picture& picture : ENCOUNTERS){
        database.add<Test_BagInBattle>(picture.path, false);
    }
    for (const char* path : MOVE_MENUS){
        database.add<Test_BagInBattle>(path, false);
    }
    for (const char* path : LEVEL_UPS){
        database.add<Test_BagInBattle>(path, false);
    }
    database.add<Test_BagInBattle>("PokemonFRLG/Bag/Items_Top_True.png", true);
    database.add<Test_BagInBattle>("PokemonFRLG/Bag/PokeBalls_Top_Girl_True.png", true);
    for (const char* path : LEVEL_UPS){
        database.add<Test_CaughtMark>(path, -1);
        database.add<Test_PlayerHp>(path, -1.0);
        //  The foe's bar: not asked about (the window is not what it reads).
        database.add<Test_Distorted>(path, -1, -2.0, -1.0);
    }
}


}
}
}

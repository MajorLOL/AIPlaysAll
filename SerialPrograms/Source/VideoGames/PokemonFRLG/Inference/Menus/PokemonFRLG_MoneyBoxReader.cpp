/*  Money Box Reader
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <format>
#include <string>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonTools/OCR/OCR_NumberReader.h"
#include "Tests/ImageUnitTest.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_DigitReader.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Settings.h"
#include "PokemonFRLG_MoneyBoxReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


namespace{

//  In the game's 240 x 160 screen. The amount is right-aligned: its last
//  digit ends at x 71, and each digit takes 5 pixels (digit cells x 67-71,
//  62-66, ...). The POKEDOLLAR sign stands 7 pixels left of the first digit
//  (measured on two Mart BUY list captures: "P 3080", sign at x 45, digits
//  from 52; "P 10586", sign at 40, digits from 47). The row: y 22 to 33.
//
//  That is the English and the Italian game. In the Spanish, French and
//  German ones the text is the other way round, "3080 P": the sign, 8 pixels
//  wide, has x 64-71 (its dark part 65-68), and the last digit ends at x 63.
constexpr double AMOUNT_RIGHT = 72;
constexpr double DIGIT_WIDTH = 5;
constexpr double SIGN_WIDTH = 8;
//  A column that tells the two apart. With the sign before the amount, 66 is
//  the gap between the last two digits, and every digit is dark at its fourth
//  column, 70. With the sign behind it, 66 is in the sign and 70 is empty.
constexpr int COLUMN_IN_SIGN = 66;
constexpr int COLUMN_IN_DIGIT = 70;
constexpr double ROW_TOP = 22;
constexpr double ROW_HEIGHT = 11;
//  Before the sign was looked for (an amount of five digits).
const ImageFloatBox MONEY_DIGITS(44.5 / 240, ROW_TOP / 160, 30.5 / 240, ROW_HEIGHT / 160);
//  The most the game holds (money.c MAX_MONEY).
constexpr int MAX_MONEY = 999999;

//  The darkest pixel of game column `x` of the money row, as the sum of its
//  three colours (the box is white, the shadow light grey, the sign and the
//  digits dark: about 255, 215 and 105 a colour).
uint32_t darkest_of_column(const ImageViewRGB32& game, int x){
    uint32_t darkest = 3 * 255;
    const size_t width = game.width();
    const size_t height = game.height();
    const size_t column = (size_t)((x + 0.5) * width / 240);
    if (column >= width){
        return darkest;
    }
    const size_t top = (size_t)(23.0 * height / 160);
    const size_t bottom = std::min(height - 1, (size_t)(32.0 * height / 160));
    for (size_t y = top; y <= bottom; y++){
        const uint32_t pixel = game.pixel(column, y);
        const uint32_t sum = ((pixel >> 16) & 0xff) + ((pixel >> 8) & 0xff) + (pixel & 0xff);
        darkest = std::min(darkest, sum);
    }
    return darkest;
}

//  Where the digits of the amount are.
struct AmountDigits{
    //  1 to 6, or 0 if nothing is where an amount would put it.
    int count = 0;
    //  The game column after the last digit.
    double right = AMOUNT_RIGHT;
    //  How much of the game is empty after it (for the crop).
    double empty = 3;
};

//  From where the sign is and the first dark column (of the sign, or of the
//  first digit when the sign is behind the amount).
AmountDigits find_digits(const ImageViewRGB32& game){
    AmountDigits ret;
    const bool sign_behind = darkest_of_column(game, COLUMN_IN_SIGN) < darkest_of_column(game, COLUMN_IN_DIGIT);
    if (sign_behind){
        ret.right = AMOUNT_RIGHT - SIGN_WIDTH;
        ret.empty = 0.4;    //  The sign's first column is empty, its second is not.
    }
    for (int x = 30; x < 64; x++){
        if (darkest_of_column(game, x) >= 480){
            continue;
        }
        //  The sign's first column is empty; a digit's is not, except a 1's.
        const double first_digit = sign_behind ? x : x - 1 + SIGN_WIDTH;
        const int count = (int)((ret.right - first_digit + 2) / DIGIT_WIDTH);
        ret.count = count >= 1 && count <= 6 ? count : 0;
        break;
    }
    return ret;
}

int digits_of(int number){
    return (int)std::to_string(number).size();
}

} // namespace


std::optional<size_t> read_money_box(Logger& logger, const ImageViewRGB32& screen){
    if (screen.width() == 0 || screen.height() == 0){
        return std::nullopt;
    }
    const ImageViewRGB32 game = extract_box_reference(screen, GameSettings::instance().GAME_BOX);
    const AmountDigits amount = find_digits(game);
    const int count = amount.count;
    if (count == 0){
        //  No sign found (another box than this one?): the old way, which
        //  reads five digits right.
        const int money = OCR::read_number(logger, extract_box_reference(game, MONEY_DIGITS));
        if (money < 0 || money > MAX_MONEY){
            return std::nullopt;
        }
        return (size_t)money;
    }
    //  Only the digits, without the sign, which the OCR may take for one.
    const double left = amount.right - DIGIT_WIDTH * count - 0.5;
    const ImageViewRGB32 digits = extract_box_reference(
        game, ImageFloatBox(left / 240, ROW_TOP / 160, (amount.right + amount.empty - left) / 240, ROW_HEIGHT / 160)
    );
    //  The number must have as many digits as the sign leaves room for.
    const int money = OCR::read_number(logger, digits);
    if (money >= 0 && money <= MAX_MONEY && digits_of(money) == count){
        return (size_t)money;
    }
    const int by_template = read_digits_waterfill_template(logger, digits, DigitTemplateType::DialogBox, 175.0, "money");
    if (by_template >= 0 && by_template <= MAX_MONEY && digits_of(by_template) == count){
        logger.log("Money: the OCR read " + std::to_string(money) + ", the digit templates " + std::to_string(by_template) + ".");
        return (size_t)by_template;
    }
    logger.log(
        "Money not read: " + std::to_string(count) + " digits, the OCR read " + std::to_string(money) +
        ", the digit templates " + std::to_string(by_template) + "."
    );
    return std::nullopt;
}



namespace{

//  `screen`, of an English game with `money` in the box, as the Spanish, French
//  and German games draw it: the digits first and the sign behind them.
ImageRGB32 with_sign_behind(const ImageRGB32& screen, size_t money){
    ImageRGB32 ret = screen.copy();
    const double digits = DIGIT_WIDTH * digits_of((int)money);
    const double left = AMOUNT_RIGHT - digits - SIGN_WIDTH;
    const ImagePixelBox game = floatbox_to_pixelbox(screen.width(), screen.height(), GameSettings::instance().GAME_BOX);
    const double scale = game.width() / 240.;
    const size_t min_x = game.min_x + (size_t)(left * scale + 0.5);
    const size_t sign_width = (size_t)(SIGN_WIDTH * scale + 0.5);
    const size_t digits_width = (size_t)(digits * scale + 0.5);
    const size_t min_y = game.min_y + (size_t)(ROW_TOP / 160 * game.height());
    const size_t max_y = game.min_y + (size_t)((ROW_TOP + ROW_HEIGHT) / 160 * game.height());
    for (size_t y = min_y; y < max_y; y++){
        for (size_t x = 0; x < digits_width; x++){
            ret.pixel(min_x + x, y) = screen.pixel(min_x + sign_width + x, y);
        }
        for (size_t x = 0; x < sign_width; x++){
            ret.pixel(min_x + digits_width + x, y) = screen.pixel(min_x + x, y);
        }
    }
    return ret;
}

class Test_MoneyBox : public ImageUnitTest{
public:
    Test_MoneyBox(std::string image, size_t expected, bool sign_behind)
        : ImageUnitTest(
            std::format("PokemonFRLG::MoneyBoxReader - {}{}", image, sign_behind ? ", the sign behind the amount" : ""),
            {image}
        )
        , m_expected(expected)
        , m_sign_behind(sign_behind)
    {}

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope&,
        const std::vector<ImageRGB32>& images
    ) const override{
        const std::optional<size_t> money = m_sign_behind
            ? read_money_box(logger, with_sign_behind(images[0], m_expected))
            : read_money_box(logger, images[0]);
        if (!money.has_value()){
            return std::format("Expected {}, read nothing.", m_expected);
        }
        if (*money != m_expected){
            return std::format("Expected {}, read {}.", m_expected, *money);
        }
        return true;
    }

private:
    size_t m_expected;
    bool m_sign_behind;
};

} // namespace


void add_tests_MoneyBoxReader(UnitTestDatabase& database){
    //  dayfine's captures (the ItemListReader's): the Viridian Mart, four
    //  digits (the sign was inside the old box), and the Fuchsia Mart, five.
    //  Each also with the sign behind the amount, which no capture shows yet:
    //  a tester's Spanish FireRed bought 1 SUPER POTION, not 3 (28 Dec 2026).
    for (const bool sign_behind : {false, true}){
        database.add<Test_MoneyBox>("PokemonFRLG/ItemListReader/MartBuyList_eng.png", 3080, sign_behind);
        database.add<Test_MoneyBox>("PokemonFRLG/ItemListReader/FuchsiaMartBuyList_eng.png", 10586, sign_behind);
    }
}


} // namespace PokemonFRLG
} // namespace NintendoSwitch
} // namespace PokemonAutomation

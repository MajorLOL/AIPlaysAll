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
constexpr double DIGITS_RIGHT = 72;
constexpr double DIGIT_WIDTH = 5;
constexpr double SIGN_TO_DIGITS = 7;
constexpr double ROW_TOP = 22;
constexpr double ROW_HEIGHT = 11;
//  Before the sign was looked for (an amount of five digits).
const ImageFloatBox MONEY_DIGITS(44.5 / 240, ROW_TOP / 160, 30.5 / 240, ROW_HEIGHT / 160);
//  The most the game holds (money.c MAX_MONEY).
constexpr int MAX_MONEY = 999999;

//  Whether game column `x` of the money row has a dark pixel (the sign's or
//  a digit's; the box is white, the shadow light grey: about 105 and 215 a colour).
bool dark_column(const ImageViewRGB32& game, int x){
    const size_t width = game.width();
    const size_t height = game.height();
    const size_t column = (size_t)((x + 0.5) * width / 240);
    if (column >= width){
        return false;
    }
    const size_t top = (size_t)(23.0 * height / 160);
    const size_t bottom = std::min(height - 1, (size_t)(32.0 * height / 160));
    for (size_t y = top; y <= bottom; y++){
        const uint32_t pixel = game.pixel(column, y);
        const uint32_t sum = ((pixel >> 16) & 0xff) + ((pixel >> 8) & 0xff) + (pixel & 0xff);
        if (sum < 480){
            return true;
        }
    }
    return false;
}

//  How many digits the amount has, from where the sign is: 1 to 6, or 0 if
//  the sign isn't where an amount would put it.
int digit_count(const ImageViewRGB32& game){
    for (int x = 30; x < 64; x++){
        if (!dark_column(game, x)){
            continue;
        }
        const int count = (int)((DIGITS_RIGHT - SIGN_TO_DIGITS - x + 2) / DIGIT_WIDTH);
        return count >= 1 && count <= 6 ? count : 0;
    }
    return 0;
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
    const int count = digit_count(game);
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
    const double left = DIGITS_RIGHT - DIGIT_WIDTH * count - 0.5;
    const ImageViewRGB32 digits = extract_box_reference(
        game, ImageFloatBox(left / 240, ROW_TOP / 160, (DIGITS_RIGHT + 3 - left) / 240, ROW_HEIGHT / 160)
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

class Test_MoneyBox : public ImageUnitTest{
public:
    Test_MoneyBox(std::string image, size_t expected)
        : ImageUnitTest(std::format("PokemonFRLG::MoneyBoxReader - {}", image), {image})
        , m_expected(expected)
    {}

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope&,
        const std::vector<ImageRGB32>& images
    ) const override{
        const std::optional<size_t> money = read_money_box(logger, images[0]);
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
};

} // namespace


void add_tests_MoneyBoxReader(UnitTestDatabase& database){
    //  dayfine's captures (the ItemListReader's): the Viridian Mart, four
    //  digits (the sign was inside the old box), and the Fuchsia Mart, five.
    database.add<Test_MoneyBox>("PokemonFRLG/ItemListReader/MartBuyList_eng.png", 3080);
    database.add<Test_MoneyBox>("PokemonFRLG/ItemListReader/FuchsiaMartBuyList_eng.png", 10586);
}


} // namespace PokemonFRLG
} // namespace NintendoSwitch
} // namespace PokemonAutomation

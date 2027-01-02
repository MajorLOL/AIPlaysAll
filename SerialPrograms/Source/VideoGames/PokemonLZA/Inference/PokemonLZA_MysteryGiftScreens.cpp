/*  PokemonLZA - Mystery Gift screens
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <array>
#include <format>
#include <string_view>
#include <vector>
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "PokemonLZA_GiftCodeKeyboard.h"
#include "PokemonLZA_MainMenuDetector.h"
#include "PokemonLZA_MysteryGiftScreens.h"
#include "PokemonLZA_PixelShares.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

namespace{

//  In pixels of a 1080p frame.
ImageFloatBox box_1080p(double x, double y, double width, double height){
    return ImageFloatBox(x / 1920, y / 1080, width / 1920, height / 1080);
}

//  The names of a selected row, and cards, are dark on white (253).
constexpr double MOSTLY = 0.70;
constexpr double HARDLY = 0.30;

bool is_white(const ImageViewRGB32& frame, const ImageFloatBox& box){
    return white_share(frame, box) > MOSTLY;
}
bool is_not_white(const ImageViewRGB32& frame, const ImageFloatBox& box){
    return white_share(frame, box) < HARDLY;
}

//  Behind the names of the main menu's rows.
ImageFloatBox main_menu_row_box(size_t row){
    return ImageFloatBox(0.06, 0.240 + 0.117 * (double)row, 0.26, 0.050);
}

std::optional<size_t> read_main_menu_row(const ImageViewRGB32& frame){
    if (!MainMenuDetector().detect(frame)){
        return std::nullopt;
    }
    std::optional<size_t> whitest;
    double most = 0.45;
    for (size_t row = 0; row < MAIN_MENU_ROWS; row++){
        const double share = share_of(frame, main_menu_row_box(row), [](Color pixel){
            return pixel.red() > 220 && pixel.green() > 220 && pixel.blue() > 220;
        });
        if (share > most){
            most = share;
            whitest = row;
        }
    }
    return whitest;
}

constexpr double GIFT_ROW_PITCH = 84;

//  Right of the name of a gift, left of its red dot.
ImageFloatBox gift_row_box(size_t row){
    return box_1080p(1010, 310 + GIFT_ROW_PITCH * (double)row, 310, 40);
}
ImageFloatBox gift_name_box(size_t row){
    return box_1080p(590, 304 + GIFT_ROW_PITCH * (double)row, 680, 56);
}

//  The one white row; none while another one is not dark (a fade).
std::optional<size_t> read_gift_row(const ImageViewRGB32& frame){
    std::optional<size_t> selected;
    for (size_t row = 0; row < GIFT_LIST_ROWS; row++){
        if (is_white(frame, gift_row_box(row))){
            if (selected){
                return std::nullopt;
            }
            selected = row;
        }else if (!is_not_white(frame, gift_row_box(row))){
            return std::nullopt;
        }
    }
    return selected;
}

//  Its rows are wider than those of the gift list, and the first is as high as
//  the list's second gift. What is not the selected row is dark: a white dialog
//  of the console is not it. Only the first row was seen selected; the others
//  are measured from their names.
std::optional<size_t> read_gift_menu_row(const ImageViewRGB32& frame){
    constexpr double PITCH = 142;
    std::optional<size_t> selected;
    for (size_t row = 0; row < GIFT_MENU_ROWS; row++){
        const ImageFloatBox right = box_1080p(1380, 380 + PITCH * (double)row, 120, 40);
        const ImageFloatBox middle = box_1080p(1010, 380 + PITCH * (double)row, 310, 40);
        //  The name, dark, can reach into the middle.
        if (is_white(frame, right) && white_share(frame, middle) > 0.50){
            if (selected){
                return std::nullopt;
            }
            selected = row;
        }else if (!is_not_white(frame, right) || !is_not_white(frame, middle)){
            return std::nullopt;
        }
    }
    const bool dark_around = is_not_white(frame, box_1080p(1010, 290, 310, 30)) && is_not_white(frame, gift_row_box(5));
    return dark_around ? selected : std::nullopt;
}

//  The title bar, and below it the dark card: a white fade is white there too.
bool is_gift_card(const ImageViewRGB32& frame){
    if (!is_white(frame, ImageFloatBox(0.30, 0.26, 0.40, 0.05)) || !is_white(frame, box_1080p(600, 282, 720, 8))){
        return false;
    }
    for (size_t row = 1; row < GIFT_LIST_ROWS; row++){
        if (!is_not_white(frame, gift_row_box(row))){
            return false;
        }
    }
    return true;
}

//  A white card on the blue background, with an arrow at its bottom right.
bool is_notice(const ImageViewRGB32& frame){
    const ImageFloatBox arrow = box_1080p(1420, 835, 46, 45);
    return white_share(frame, box_1080p(420, 165, 1080, 14)) >= 0.90
        && white_share(frame, box_1080p(420, 905, 820, 14)) >= 0.90
        && white_share(frame, box_1080p(300, 300, 40, 500)) <= 0.10
        && white_share(frame, box_1080p(1575, 300, 40, 500)) <= 0.10
        && white_share(frame, arrow) >= 0.60
        && share_of(frame, arrow, [](Color pixel){
            return pixel.red() <= 110 && pixel.green() <= 110 && pixel.blue() <= 110;
        }) >= 0.04;
}

GiftScreen::Text read_text_box(const ImageViewRGB32& frame){
    const double blue = share_of(frame, ImageFloatBox(0.26, 0.80, 0.48, 0.12), [](Color pixel){
        return pixel.red() < 45 && pixel.green() < 70 && pixel.blue() > 65 && pixel.blue() < 145;
    });
    if (blue <= 0.60){
        return GiftScreen::Text::NONE;
    }
    const ImageFloatBox yes = box_1080p(1560, 665, 140, 40);
    const ImageFloatBox no = box_1080p(1560, 745, 140, 40);
    if (is_white(frame, yes) && is_not_white(frame, no)){
        return GiftScreen::Text::YES;
    }
    if (is_white(frame, no) && is_not_white(frame, yes)){
        return GiftScreen::Text::NO;
    }
    return GiftScreen::Text::LINE;
}

} // namespace


std::string to_string(const GiftScreen& screen){
    static constexpr std::array<std::string_view, 8> KINDS{
        "unknown", "main menu", "Mystery Gift menu", "gift list", "gift received", "notice", "text", "keyboard for a code",
    };
    static constexpr std::array<std::string_view, 4> TEXTS{"", ", a line", ", a question on Yes", ", a question on No"};
    std::string ret(KINDS[(size_t)screen.kind]);
    if (screen.kind == GiftScreen::Kind::MAIN_MENU || screen.kind == GiftScreen::Kind::GIFT_MENU || screen.kind == GiftScreen::Kind::GIFT_LIST){
        ret += std::format(" row {}", screen.row + 1);
    }
    ret += TEXTS[(size_t)screen.text];
    return ret;
}

GiftScreen read_gift_screen(const ImageViewRGB32& frame){
    using Kind = GiftScreen::Kind;
    if (!frame){
        return {};
    }
    if (const std::optional<size_t> row = read_main_menu_row(frame)){
        return {.kind = Kind::MAIN_MENU, .row = *row};
    }
    if (code_keyboard_shows(frame)){
        return {.kind = Kind::CODE_KEYBOARD};
    }
    //  Before the gift card: its white is on the title bar too.
    if (is_notice(frame)){
        return {.kind = Kind::NOTICE};
    }
    const GiftScreen::Text text = read_text_box(frame);
    if (is_gift_card(frame)){
        return {.kind = Kind::GIFT_CARD, .text = text};
    }
    if (const std::optional<size_t> row = read_gift_menu_row(frame)){
        return {.kind = Kind::GIFT_MENU, .text = text, .row = *row};
    }
    if (const std::optional<size_t> row = read_gift_row(frame)){
        return {.kind = Kind::GIFT_LIST, .text = text, .row = *row};
    }
    if (text != GiftScreen::Text::NONE){
        return {.kind = Kind::TEXT_ONLY, .text = text};
    }
    return {};
}

namespace{

const Pokemon::PokemonNameReader& vivillon_reader(){
    static const Pokemon::PokemonNameReader READER({"vivillon"});
    return READER;
}

//  One or two characters may be misread. PokemonNameReader's own limit is for
//  the best of all the names: with one name, a single character of the three
//  in Chinese would do. Japanese has four, of which one misread is -2.44.
double max_log10p(Language language){
    return language == Language::Japanese ? -2.4 : -3.0;
}

} // namespace

std::optional<double> likeness_to_vivillon(Language language, const std::string& text){
    const OCR::StringMatchResult read = vivillon_reader().match_substring(language, text);
    if (read.results.empty() || read.results.begin()->first > max_log10p(language)){
        return std::nullopt;
    }
    return read.results.begin()->first;
}

std::optional<size_t> find_vivillon_gift(Logger& logger, Language language, const ImageViewRGB32& frame){
    //  Dark on the selected row, white on the others.
    static const std::vector<OCR::TextColorRange> FILTERS{
        {0xff000000, 0xff606060},
        {0xff000000, 0xff808080},
        {0xffa0a0a0, 0xffffffff},
        {0xffc0c0c0, 0xffffffff},
    };
    //  The best one: another gift can share a part of the name.
    std::optional<size_t> found;
    const double limit = max_log10p(language);
    double best = 0;
    for (size_t row = 0; row < GIFT_LIST_ROWS; row++){
        if (!gift_row_is_filled(frame, row)){
            continue;
        }
        const OCR::StringMatchResult read = vivillon_reader().read_substring(
            logger, language,
            extract_box_reference(frame, gift_name_box(row)),
            FILTERS, 0.01, 0.50, limit
        );
        if (!read.results.empty() && (!found || read.results.begin()->first < best)){
            best = read.results.begin()->first;
            found = row;
        }
    }
    return found;
}

bool gift_row_is_filled(const ImageViewRGB32& frame, size_t row){
    return white_share(frame, gift_name_box(row)) > 0.01;
}

size_t count_gift_rows(const ImageViewRGB32& frame){
    size_t filled = 0;
    for (size_t row = 0; row < GIFT_LIST_ROWS; row++){
        filled += gift_row_is_filled(frame, row) ? 1 : 0;
    }
    return filled;
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation

/*  Story Lead
 *
 *  AIPlaysAll's own.
 *
 */

#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <utility>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "CommonFramework/Tools/ErrorDumper.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Images/BinaryImage_FilterRgb32.h"
#include "CommonTools/Images/ImageManip.h"
#include "CommonTools/OCR/OCR_NumberReader.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "CommonTools/OCR/OCR_SmallDictionaryMatcher.h"
#include "Kernels/Waterfill/Kernels_Waterfill.h"
#include "Kernels/Waterfill/Kernels_Waterfill_Types.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "Tests/ImageUnitTest.h"
#include "Tests/TestUtils.h"
#include "VideoGames/PokemonSV/Inference/PokemonSV_BagDetector.h"
#include "VideoGames/PokemonSV/Inference/PokemonSV_MainMenuDetector.h"
#include "VideoGames/PokemonSV/Inference/Dialogs/PokemonSV_GradientArrowDetector.h"
#include "VideoGames/PokemonSV/Programs/Boxes/PokemonSV_CandyRoutines.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_MenuNavigation.h"
#include "PokemonSV_StoryLead.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{


namespace{

//  All places are measured in pictures of the real game: 6 of the main menu, 4 of the bag.
const size_t PARTY_SIZE = 6;
const size_t BAG_LINES = 10;

const double PARTY_ROW_DISTANCE = 0.116667;
const double BAG_LINE_DISTANCE = 0.074100;
const double LINE_MIDDLE = 0.2040;

//  The end of "Lv. 100" and of "x 142". Both numbers stand against their right side.
const double LEVEL_RIGHT = 0.28700;
const double AMOUNT_RIGHT = 0.51830;

const double LEVEL_HEIGHT = 0.0200;
const double AMOUNT_HEIGHT = 0.0230;

ImageFloatBox level_box(size_t slot){
    return ImageFloatBox(0.2270, 0.1540 + PARTY_ROW_DISTANCE * (double)slot, 0.0620, 0.0360);
}
ImageFloatBox party_name_box(size_t slot){
    return ImageFloatBox(0.0490, 0.1560 + PARTY_ROW_DISTANCE * (double)slot, 0.1300, 0.0430);
}
ImageFloatBox name_box(size_t line, double shift){
    return ImageFloatBox(0.1730, 0.1760 + shift + BAG_LINE_DISTANCE * (double)line, 0.2600, 0.0560);
}
ImageFloatBox amount_box(size_t line, double shift){
    return ImageFloatBox(0.4790, 0.1760 + shift + BAG_LINE_DISTANCE * (double)line, 0.0415, 0.0560);
}


uint8_t darkest_channel(uint32_t pixel){
    return (uint8_t)std::min({(pixel >> 16) & 0xff, (pixel >> 8) & 0xff, pixel & 0xff});
}
uint8_t brightest_channel(uint32_t pixel){
    return (uint8_t)std::max({(pixel >> 16) & 0xff, (pixel >> 8) & 0xff, pixel & 0xff});
}
uint8_t middle_of(std::vector<uint8_t> values){
    if (values.empty()){
        return 0;
    }
    std::nth_element(values.begin(), values.begin() + values.size() / 2, values.end());
    return values[values.size() / 2];
}


//  A number that ends at `right`: white on dark, or dark on the yellow of the cursor.
//  With `label` it is a level, and the dot of "Lv." or a letter must stand right before a single
//  digit, so that a lost first digit gives no number instead of a wrong one. Two digits are always
//  the whole level: 100 without its 1 is no number. They can do without, because the picture of the
//  Pokemon can cover the label, such as the white tail of Skeledirge. -1 if there is none.
int read_number_at(
    Logger& logger, const ImageViewRGB32& screen,
    const ImageFloatBox& box, double right, double digit_height, int max, bool label
){
    //  Digits of about 64 pixels in every resolution.
    const double scale = 64 / (digit_height * (double)screen.height());
    const ImageViewRGB32 crop = extract_box_reference(screen, box);
    if (crop.width() == 0 || crop.height() == 0){
        return -1;
    }
    const ImageRGB32 image = crop.scale_to(
        (size_t)((double)crop.width() * scale), (size_t)((double)crop.height() * scale)
    );
    const size_t width = image.width();
    const size_t height = image.height();

    std::vector<uint8_t> darkest, brightest;
    for (size_t y = 0; y < height; y++){
        for (size_t x = 0; x < width; x++){
            darkest.emplace_back(darkest_channel(image.pixel(x, y)));
            brightest.emplace_back(brightest_channel(image.pixel(x, y)));
        }
    }
    const uint8_t background_low = middle_of(darkest);
    const uint8_t background_high = middle_of(brightest);
    const bool yellow = background_high > 140 && background_low * 2 < background_high;

    //  How much each pixel looks like text. The colors of a Pokemon behind it are neither white
    //  nor dark.
    std::vector<uint8_t> text(width * height);
    for (size_t c = 0; c < text.size(); c++){
        text[c] = yellow ? (uint8_t)(255 - brightest[c]) : darkest[c];
    }
    const int background = yellow ? 255 - background_high : background_low;
    std::vector<uint8_t> sorted = text;
    const size_t top = sorted.size() / 200;      //  A 1 is thin.
    std::nth_element(sorted.begin(), sorted.begin() + top, sorted.end(), std::greater<uint8_t>());
    const int full = sorted[top];
    if (full - background < 60){
        return -1;
    }

    //  The picture of a Pokemon can end in the middle of a digit: what is left of a 9 reads as a 1.
    //  So there must be some empty background right before the first digit.
    uint32_t empty = 0;
    for (int shift = 16; shift >= 0; shift -= 8){
        std::vector<uint8_t> channel;
        for (size_t c = 0; c < width * height; c++){
            channel.emplace_back((uint8_t)(image.pixel(c % width, c / width) >> shift));
        }
        empty |= (uint32_t)middle_of(std::move(channel)) << shift;
    }
    auto is_empty_before = [&](size_t x, size_t from_y, size_t to_y){
        if (x < 7){
            return false;
        }
        size_t other = 0;
        for (size_t y = from_y; y < to_y; y++){
            for (size_t c = x - 7; c + 2 < x; c++){
                const uint32_t pixel = image.pixel(c, y);
                for (int shift = 16; shift >= 0; shift -= 8){
                    if (std::abs((int)((pixel >> shift) & 0xff) - (int)((empty >> shift) & 0xff)) > 40){
                        other++;
                        break;
                    }
                }
            }
        }
        return other * 5 < (to_y - from_y) * 5;     //  A fifth of these 5 columns.
    };

    const double end = (right - box.x) / box.width * (double)width;
    std::map<int, int> votes;
    std::map<int, int> without_label;
    for (const double share : {0.50, 0.65, 0.40, 0.75}){
        const uint8_t threshold = (uint8_t)(background + (full - background) * share);
        ImageRGB32 gray(width, height);
        for (size_t c = 0; c < text.size(); c++){
            gray.pixel(c % width, c / width) = 0xff000000 | (uint32_t)text[c] * 0x010101;
        }
        PackedBinaryMatrix matrix = compress_rgb32_to_binary_min(gray, threshold, threshold, threshold);
        std::vector<Kernels::Waterfill::WaterfillObject> objects = Kernels::Waterfill::find_objects_inplace(matrix, 40);
        std::sort(objects.begin(), objects.end(), [](const auto& a, const auto& b){
            return a.max_x > b.max_x;
        });

        //  From the right side to the dot or the space before the number.
        size_t left = 0;
        size_t low = height;
        size_t high = 0;
        std::vector<const Kernels::Waterfill::WaterfillObject*> digits;
        bool whole = true;
        bool has_label = false;
        for (const auto& object : objects){
            if ((double)object.max_x > end + 12){
                continue;
            }
            has_label = !digits.empty() && left <= object.max_x + 44 && object.height() < 84 && object.max_y < high + 16;
            if (digits.empty() ? (double)object.max_x + 28 < end : left > object.max_x + 28){
                break;
            }
            if (object.height() < 46 || object.height() > 84 || object.width() > object.height()){
                //  The dot of "Lv." ends the number, a piece of a digit does not.
                whole = object.height() < 20;
                break;
            }
            if (!digits.empty() && (object.min_y > low + 10 || object.min_y + 10 < low)){
                break;
            }
            left = object.min_x;
            low = std::min(low, object.min_y);
            high = std::max(high, object.max_y);
            digits.emplace_back(&object);
            has_label = false;
        }

        //  The last `count` digits, read in two ways.
        auto read_last = [&](size_t count) -> std::pair<int, int>{
            const size_t from_x = digits[count - 1]->min_x;
            if (from_x < 3){
                return {-1, -1};
            }
            size_t from_y = height;
            size_t to_y = 0;
            for (size_t c = 0; c < count; c++){
                from_y = std::min(from_y, digits[c]->min_y);
                to_y = std::max(to_y, digits[c]->max_y);
            }
            //  Black on white, with some room around it.
            ImageRGB32 number(digits[0]->max_x - from_x, to_y - from_y);
            for (size_t y = 0; y < number.height(); y++){
                for (size_t x = 0; x < number.width(); x++){
                    const int value = text[(from_y + y) * width + from_x + x];
                    const int ink = std::clamp((value - background) * 255 / (full - background), 0, 255);
                    number.pixel(x, y) = 0xff000000 | (uint32_t)(255 - ink) * 0x010101;
                }
            }
            const ImageRGB32 padded = pad_image(number, 24, 0xffffffff);
            const uint32_t darkest_ink = 0xff000000;
            const uint32_t lightest_ink = 0xff000000 | (uint32_t)(255 - 255 * share) * 0x010101;
            auto good_or_none = [&](int value){
                return value >= 1 && value <= max && std::to_string(value).size() == count ? value : -1;
            };
            const int together = good_or_none(OCR::read_number(logger, padded));
            const int one_by_one = good_or_none(OCR::read_number_waterfill(logger, padded, darkest_ink, lightest_ink));
            return {together, one_by_one};
        };

        if (!digits.empty() && digits.size() <= 3 && whole && (!label || has_label)){
            const auto [together, one_by_one] = read_last(digits.size());
            if (together > 0 && together == one_by_one){
                return together;
            }
            for (int value : {together, one_by_one}){
                if (value > 0){
                    votes[value]++;
                }
            }
        }else if (label && digits.size() >= 2){
            //  What stands before the digits can look like one too.
            for (size_t count = std::min<size_t>(digits.size(), 3); count >= 2; count--){
                if (!is_empty_before(digits[count - 1]->min_x, low, high)){
                    continue;
                }
                const auto [together, one_by_one] = read_last(count);
                if (together > 0 && together == one_by_one){
                    without_label[together]++;
                    break;
                }
            }
        }
    }

    //  The picture that covers the label can cover a piece of a digit too: only a number that at
    //  least two thresholds give, and no other one.
    if (votes.empty()){
        return without_label.size() == 1 && without_label.begin()->second >= 2 ? without_label.begin()->first : -1;
    }

    //  The two ways to read it never agreed: only what won clearly.
    int best = -1;
    int most = 0;
    int second = 0;
    for (const auto& [value, count] : votes){
        if (count > most){
            second = most;
            most = count;
            best = value;
        }else{
            second = std::max(second, count);
        }
    }
    return most >= 2 && most > second ? best : -1;
}

}


std::vector<int> read_party_levels(Logger& logger, const ImageViewRGB32& screen){
    std::vector<int> ret;
    for (size_t c = 0; c < PARTY_SIZE; c++){
        ret.emplace_back(read_number_at(logger, screen, level_box(c), LEVEL_RIGHT, LEVEL_HEIGHT, 100, true));
    }
    return ret;
}

std::vector<std::set<std::string>> read_party_names(Logger& logger, Language language, const ImageViewRGB32& screen){
    std::vector<std::set<std::string>> ret;
    for (size_t c = 0; c < PARTY_SIZE; c++){
        //  White, or dark on the yellow of the cursor.
        const OCR::StringMatchResult result = Pokemon::PokemonNameReader::instance().read_substring(
            logger, language,
            extract_box_reference(screen, party_name_box(c)),
            OCR::BLACK_OR_WHITE_TEXT_FILTERS()
        );
        std::set<std::string> slugs;
        for (const auto& item : result.results){
            slugs.insert(item.second.token);
        }
        ret.emplace_back(std::move(slugs));
    }
    return ret;
}


namespace{

//  In the main menu. The level comes up a moment after the menu.
std::optional<int> read_lead_level(VideoStream& stream, ProControllerContext& context){
    context.wait_for_all_requests();
    const WallClock deadline = current_time() + std::chrono::seconds(6);
    int last = -1;
    do{
        const VideoSnapshot screen = stream.video().snapshot();
        const int level = screen
            ? read_number_at(stream.logger(), screen, level_box(0), LEVEL_RIGHT, LEVEL_HEIGHT, 100, true)
            : -1;
        if (level > 0 && level == last){
            stream.log("The first Pokemon has level " + std::to_string(level) + ".");
            return level;
        }
        last = level;
        context.wait_for(std::chrono::milliseconds(250));
    }while (current_time() < deadline);
    stream.log("Unable to read the level of the first Pokemon on the main menu.", COLOR_RED);
    return std::nullopt;
}

void close_menu(const ProgramInfo& info, VideoStream& stream, ProControllerContext& context){
    pbf_press_button(context, BUTTON_B, 160ms, 840ms);
    press_Bs_to_back_to_overworld(info, stream, context);
}

}


std::optional<int> lead_level(const ProgramInfo& info, VideoStream& stream, ProControllerContext& context){
    enter_menu_from_overworld(info, stream, context, -1);
    const std::optional<int> level = read_lead_level(stream, context);
    close_menu(info, stream, context);
    return level;
}

namespace{

//  In the main menu. Nothing if three pictures in a row do not say the same.
std::optional<size_t> count_party(VideoStream& stream, ProControllerContext& context){
    context.wait_for_all_requests();
    std::optional<size_t> ret;
    size_t last = 0;
    size_t same = 0;
    const WallClock deadline = current_time() + std::chrono::seconds(10);
    while (!ret && current_time() < deadline){
        const VideoSnapshot screen = stream.video().snapshot();
        size_t size = 0;
        if (screen){
            const std::vector<int> levels = read_party_levels(stream.logger(), screen);
            size = levels[0] > 0 ? (size_t)std::count_if(levels.begin(), levels.end(), [](int level){ return level > 0; }) : 0;
        }
        same = size == last ? same + 1 : 1;
        last = size;
        if (size > 0 && same >= 3){
            ret = size;
        }else{
            context.wait_for(std::chrono::milliseconds(250));
        }
    }
    if (ret){
        stream.log("The party has " + std::to_string(*ret) + " Pokemon.");
    }else{
        stream.log("Unable to read how many Pokemon are in the party.", COLOR_RED);
    }
    return ret;
}

}

std::optional<size_t> party_size(const ProgramInfo& info, VideoStream& stream, ProControllerContext& context){
    enter_menu_from_overworld(info, stream, context, -1);
    const std::optional<size_t> ret = count_party(stream, context);
    close_menu(info, stream, context);
    return ret;
}

std::optional<StoryParty> read_party(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context, Language language
){
    enter_menu_from_overworld(info, stream, context, -1);
    std::optional<StoryParty> ret;
    const std::optional<size_t> size = count_party(stream, context);
    if (size){
        ret = StoryParty{*size, {}};
        const VideoSnapshot screen = stream.video().snapshot();
        if (screen && language != Language::None){
            const std::vector<std::set<std::string>> names = read_party_names(stream.logger(), language, screen);
            for (size_t c = 0; c < *size; c++){
                //  A nickname looks a bit like many of them.
                if (names[c].size() <= 3){
                    ret->names.insert(names[c].begin(), names[c].end());
                }
            }
        }
    }
    close_menu(info, stream, context);
    return ret;
}



BagList read_bag_list(const ImageViewRGB32& screen){
    BagList ret;

    ImageFloatBox cursor;
    if (GradientArrowDetector(COLOR_RED, GradientArrowType::RIGHT, {0.090, 0.160, 0.070, 0.760}).detect(cursor, screen)){
        const double line = (cursor.y + cursor.height / 2 - LINE_MIDDLE) / BAG_LINE_DISTANCE;
        const int rounded = (int)std::lround(line);
        if (rounded >= 0 && rounded < (int)BAG_LINES && std::abs(line - rounded) < 0.35){
            ret.cursor = rounded;
            ret.shift = (line - rounded) * BAG_LINE_DISTANCE;
        }
    }

    //  The pockets stand around the middle, between two white arrows. The open one is yellow.
    {
        const ImageFloatBox box(0.2500, 0.0920, 0.5000, 0.0380);
        const ImageViewRGB32 bar = extract_box_reference(screen, box);
        const double DISTANCE = 0.0344;
        double yellow_sum = 0;
        size_t yellow = 0;
        std::vector<size_t> white(bar.width(), 0);
        for (size_t x = 0; x < bar.width(); x++){
            for (size_t y = 0; y < bar.height(); y++){
                const uint32_t pixel = bar.pixel(x, y);
                const int r = (pixel >> 16) & 0xff;
                const int g = (pixel >> 8) & 0xff;
                const int b = pixel & 0xff;
                if (r > 170 && g > 130 && b * 2 < g){
                    yellow++;
                    yellow_sum += (double)x;
                }
                white[x] += std::min({r, g, b}) > 200;
            }
        }
        const size_t enough = bar.height() * bar.height() / 20;
        size_t first = 0;
        while (first < white.size() && white[first] < bar.height() / 4){
            first++;
        }
        if (yellow >= enough && first < white.size()){
            const double arrow = box.x + ((double)first / (double)bar.width()) * box.width + 0.0095;
            const double open = box.x + (yellow_sum / (double)yellow / (double)bar.width()) * box.width;
            ret.pockets = (int)std::lround((0.5 - arrow) / DISTANCE * 2) - 1;
            ret.pocket = (int)std::lround((open - arrow) / DISTANCE) - 1;
            if (ret.pockets < 1 || ret.pockets > 12 || ret.pocket < 0 || ret.pocket >= ret.pockets){
                ret.pocket = -1;
                ret.pockets = 0;
            }
        }
    }

    //  The scroll bar: a white piece on a gray line.
    {
        const ImageViewRGB32 bar = extract_box_reference(screen, ImageFloatBox(0.5495, 0.1650, 0.0045, 0.7450));
        std::vector<uint8_t> rows;
        for (size_t y = 0; y < bar.height(); y++){
            uint8_t best = 0;
            for (size_t x = 0; x < bar.width(); x++){
                best = std::max(best, darkest_channel(bar.pixel(x, y)));
            }
            rows.emplace_back(best);
        }
        const uint8_t line = middle_of(rows);
        const uint8_t piece = rows.empty() ? (uint8_t)0 : *std::max_element(rows.begin(), rows.end());
        if (line > 60 && piece > 200 && piece - line > 40){
            const auto start = std::find_if(rows.begin(), rows.end(), [&](uint8_t row){
                return row > (line + piece) / 2;
            });
            ret.scrolled = (double)(start - rows.begin()) / (double)rows.size();
        }
    }
    return ret;
}


namespace{

const std::vector<std::pair<std::string, int>>& exp_candies(){
    static const std::vector<std::pair<std::string, int>> candies{
        {"exp-candy-xl", 30000},
        {"exp-candy-l", 10000},
        {"exp-candy-m", 3000},
        {"exp-candy-s", 800},
        {"exp-candy-xs", 100},
    };
    return candies;
}

//  The names of about 200 items in every language, all candies among them.
class BagItemNameReader : public OCR::SmallDictionaryMatcher{
public:
    //  A name that is not in the lists is close to one of them more often than in the programs
    //  that these lists were made for.
    static constexpr double MAX_LOG10P = -2.50;
    //  "Exp. Candy" without its last letter can be any of them.
    static constexpr double MAX_LOG10P_SPREAD = 0.30;

    BagItemNameReader()
        : SmallDictionaryMatcher(all_names())
    {}
    static const BagItemNameReader& instance(){
        static const BagItemNameReader reader;
        return reader;
    }

private:
    static JsonObject all_names(){
        JsonObject ret;
        for (const char* path : {"PokemonSV/ItemPrinterPrizeOCR.json", "PokemonSV/AAT/TournamentPrizeNameOCR.json"}){
            const JsonValue json = load_json_file(RESOURCE_PATH() + path);
            for (const auto& [language, names] : json.to_object_throw(path)){
                JsonObject* known = ret.get_object(language);
                if (known == nullptr){
                    ret[language] = names.clone();
                    continue;
                }
                for (const auto& [item, spellings] : names.to_object_throw(path)){
                    (*known)[item] = spellings.clone();
                }
            }
        }
        return ret;
    }
};

}

std::vector<std::string> read_bag_items(
    Logger& logger, Language language, const ImageViewRGB32& screen, const BagList& list
){
    std::vector<std::string> ret(BAG_LINES);
    if (language == Language::None){
        return ret;
    }
    GlobalThreadPools::computation_normal().run_in_parallel(
        [&](size_t line){
            const ImageViewRGB32 image = extract_box_reference(screen, name_box(line, list.shift));
            const std::vector<OCR::TextColorRange>& filters = (int)line == list.cursor
                ? OCR::BLACK_TEXT_FILTERS() : OCR::WHITE_TEXT_FILTERS();
            OCR::StringMatchResult result = BagItemNameReader::instance().match_substring_from_image_multifiltered(
                nullptr, language, image, filters,
                BagItemNameReader::MAX_LOG10P, BagItemNameReader::MAX_LOG10P_SPREAD
            );
            result.clear_beyond_log10p(BagItemNameReader::MAX_LOG10P);
            result.clear_beyond_spread(BagItemNameReader::MAX_LOG10P_SPREAD);
            if (result.results.size() == 1){
                ret[line] = result.results.begin()->second.token;
            }
        },
        0, BAG_LINES, 1
    );
    std::string text;
    for (const std::string& item : ret){
        text += (text.empty() ? "" : ", ") + (item.empty() ? "?" : item);
    }
    logger.log("Bag: " + text);
    return ret;
}

int read_bag_amount(Logger& logger, const ImageViewRGB32& screen, const BagList& list, int line){
    if (line < 0 || line >= (int)BAG_LINES){
        return -1;
    }
    return read_number_at(logger, screen, amount_box((size_t)line, list.shift), AMOUNT_RIGHT, AMOUNT_HEIGHT, 999, false);
}


CandyChoice choose_candy(const std::map<std::string, int>& amounts, int level, int until_level, bool rare_candies){
    until_level = std::min(until_level, 100);
    if (level < 1 || level >= until_level){
        return CandyChoice();
    }
    auto experience = [](int64_t n){
        return n <= 1 ? 0 : 6 * n * n * n / 5 - 15 * n * n + 100 * n - 140;
    };
    const int64_t needed = experience(until_level) - experience(level);

    //  More at once only takes longer to choose. The rest comes in the next round.
    const int64_t MOST = 60;
    CandyChoice smallest;
    for (const auto& [candy, value] : exp_candies()){
        const auto iter = amounts.find(candy);
        if (iter == amounts.end() || iter->second <= 0){
            continue;
        }
        const int64_t amount = std::min({needed / value, (int64_t)iter->second, MOST});
        if (amount > 0){
            return CandyChoice{candy, (int)amount};
        }
        smallest = CandyChoice{candy, 1};
    }
    if (smallest.amount > 0){
        return smallest;
    }
    const auto iter = amounts.find("rare-candy");
    if (rare_candies && iter != amounts.end() && iter->second > 0){
        return CandyChoice{"rare-candy", std::min(iter->second, until_level - level)};
    }
    return CandyChoice();
}


namespace{

//  Finds the candy in the bag by its name. It only moves the cursor, it never presses A.
class CandyFinder{
public:
    CandyFinder(VideoStream& stream, ProControllerContext& context, Language language, bool rare_candies)
        : m_stream(stream)
        , m_context(context)
        , m_language(language)
        , m_rare_candies(rare_candies)
    {}

    //  In the bag, wherever its cursor is: how many candies there are. Empty if there are none.
    std::map<std::string, int> count(){
        //  "Other Items" is the fifth pocket. It moves to the left if one before it is not there.
        for (int pocket : m_pocket >= 0 ? std::vector<int>{m_pocket} : std::vector<int>{4, 3, 2}){
            if (!open_pocket(pocket)){
                return {};
            }
            VideoSnapshot screen;
            const std::optional<BagList> list = look(screen, true);
            if (list && list->cursor < 0){
                m_stream.log("This pocket of the bag is empty.");
                continue;
            }
            std::map<std::string, int> amounts = count_candies();
            if (!amounts.empty()){
                m_pocket = pocket;
                return amounts;
            }
        }
        return {};
    }

    //  Puts the cursor on this candy, in the pocket of count().
    bool go_to(const std::string& candy){
        return m_pocket >= 0 && open_pocket(m_pocket) && find(candy);
    }


private:
    struct Page{
        BagList list;
        std::vector<std::string> items;
        VideoSnapshot screen;
    };

    //  The list once it stands still. Nothing if the bag is not open or has no cursor.
    //  `can_be_empty`: a pocket without items has no cursor either, and that is fine.
    std::optional<BagList> look(VideoSnapshot& screen, bool can_be_empty = false){
        m_context.wait_for_all_requests();
        const WallClock deadline = current_time() + std::chrono::seconds(4);
        //  For a moment the cursor is gone in any pocket that opens.
        const WallClock is_empty = current_time() + std::chrono::milliseconds(1500);
        BagList last;
        do{
            screen = m_stream.video().snapshot();
            BagList now;
            if (screen && BagDetector().detect(screen)){
                now = read_bag_list(screen);
            }
            if (now.cursor >= 0 && now.pocket >= 0 && now.cursor == last.cursor && now.pocket == last.pocket &&
                std::abs(now.scrolled - last.scrolled) < 0.005 && std::abs(now.shift - last.shift) < 0.003
            ){
                return now;
            }
            if (can_be_empty && now.cursor < 0 && now.pocket >= 0 &&
                last.cursor < 0 && now.pocket == last.pocket && current_time() >= is_empty
            ){
                return now;
            }
            last = now;
            m_context.wait_for(std::chrono::milliseconds(100));
        }while (current_time() < deadline);
        m_stream.log("The list of the bag is not there.", COLOR_RED);
        return std::nullopt;
    }
    std::optional<Page> read_page(){
        Page page;
        const std::optional<BagList> list = look(page.screen);
        if (!list){
            return std::nullopt;
        }
        page.list = *list;
        page.items = read_bag_items(m_stream.logger(), m_language, page.screen, page.list);
        return page;
    }

    bool is_candy(const std::string& item) const{
        return item.starts_with("exp-candy-") || (item == "rare-candy" && m_rare_candies);
    }

    bool open_pocket(int pocket){
        for (size_t c = 0; c < 20; c++){
            VideoSnapshot screen;
            const std::optional<BagList> list = look(screen, true);
            if (!list || pocket >= list->pockets){
                return false;
            }
            if (list->pocket == pocket){
                return true;
            }
            pbf_press_dpad(m_context, list->pocket < pocket ? DPAD_RIGHT : DPAD_LEFT, 160ms, 340ms);
        }
        m_stream.log("Unable to open the pocket of the candies.", COLOR_RED);
        return false;
    }

    void press(DpadPosition direction, int times){
        for (int c = 0; c < times; c++){
            pbf_press_dpad(m_context, direction, 120ms, 120ms);
        }
    }

    //  Shows every line of the pocket to `visit`, until that returns true. False if the list was
    //  lost on the way. The bag can open in the middle of the list, and nobody has seen yet
    //  whether the cursor goes from the last line to the first. So both ways are fine.
    bool for_each_page(const std::function<bool(const Page&)>& visit){
        const int STEP = (int)BAG_LINES - 1;
        const double SAME = 0.003;
        const size_t MOST_PAGES = 80;

        std::optional<Page> page = read_page();
        if (!page){
            return false;
        }
        if (visit(*page) || page->list.scrolled < 0){
            return true;
        }
        const double start = page->list.scrolled;

        DpadPosition direction = DPAD_DOWN;
        bool around = false;
        for (size_t c = 0; c < MOST_PAGES; c++){
            const BagList last = page->list;
            press(direction, STEP);
            page = read_page();
            if (!page){
                return false;
            }
            const double moved = page->list.scrolled - last.scrolled;

            if (direction == DPAD_DOWN && !around && moved < -SAME){
                //  From the last line to the first ones. What is above the last line was not on
                //  the screen yet.
                press(DPAD_UP, page->list.cursor + 1);
                page = read_page();
                if (!page){
                    return false;
                }
                if (visit(*page) || start < SAME){
                    return true;
                }
                press(DPAD_DOWN, 1);
                around = true;
                page = read_page();
                if (!page){
                    return false;
                }
            }else if (std::abs(moved) <= SAME && page->list.cursor == last.cursor){
                //  The end of a list that does not go around.
                if (direction == DPAD_UP || start < SAME){
                    return true;
                }
                direction = DPAD_UP;
                continue;
            }

            if (visit(*page) || (around && page->list.scrolled >= start)){
                return true;
            }
        }
        m_stream.log("The list of the bag has no end.", COLOR_RED);
        return false;
    }

    std::map<std::string, int> count_candies(){
        std::map<std::string, int> amounts;
        const bool complete = for_each_page([&](const Page& page){
            for (size_t line = 0; line < BAG_LINES; line++){
                const std::string& item = page.items[line];
                if (!is_candy(item) || amounts.find(item) != amounts.end()){
                    continue;
                }
                const int amount = read_bag_amount(m_stream.logger(), page.screen, page.list, (int)line);
                m_stream.log("Bag: " + std::to_string(amount) + " of " + item + ".");
                amounts[item] = std::max(amount, 1);
            }
            return false;
        });
        return complete ? amounts : std::map<std::string, int>();
    }

    bool find(const std::string& candy){
        bool found = false;
        for_each_page([&](const Page& page){
            if (std::find(page.items.begin(), page.items.end(), candy) == page.items.end()){
                return false;
            }
            found = put_cursor_on(candy);
            return true;
        });
        if (!found){
            m_stream.log("Unable to put the cursor on " + candy + ".", COLOR_RED);
        }
        return found;
    }

    //  The list can move under the cursor, so look again after every try.
    bool put_cursor_on(const std::string& candy){
        for (size_t c = 0; c < 6; c++){
            const std::optional<Page> page = read_page();
            if (!page){
                return false;
            }
            const auto iter = std::find(page->items.begin(), page->items.end(), candy);
            if (iter == page->items.end()){
                return false;
            }
            const int line = (int)(iter - page->items.begin());
            if (line == page->list.cursor){
                return true;
            }
            const int moves = std::abs(line - page->list.cursor);
            for (int i = 0; i < moves; i++){
                pbf_press_dpad(m_context, line > page->list.cursor ? DPAD_DOWN : DPAD_UP, 120ms, 160ms);
            }
        }
        return false;
    }


private:
    VideoStream& m_stream;
    ProControllerContext& m_context;
    const Language m_language;
    const bool m_rare_candies;
    int m_pocket = -1;
};


//  The rounds of feed_candies_to_lead(). It starts and ends in the main menu, unless it throws.
void feed_from_menu(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    Language language, int until_level, bool rare_candies, size_t& given
){
    CandyFinder finder(stream, context, language, rare_candies);
    std::map<std::string, int> amounts;
    const size_t ROUNDS = 40;
    for (size_t round = 0; round < ROUNDS; round++){
        const std::optional<int> level = read_lead_level(stream, context);
        if (!level){
            return;
        }
        if (*level >= until_level){
            stream.log("The first Pokemon has the level it needs.", COLOR_BLUE);
            return;
        }

        if (round > 0 && choose_candy(amounts, *level, until_level, rare_candies).amount == 0){
            break;
        }
        enter_bag_from_menu(info, stream, context);
        if (round == 0){
            amounts = finder.count();
        }
        const CandyChoice choice = choose_candy(amounts, *level, until_level, rare_candies);
        if (choice.amount == 0){
            break;
        }
        if (!finder.go_to(choice.candy)){
            break;
        }

        stream.log(
            "Giving " + std::to_string(choice.amount) + " of " + choice.candy + " to the first Pokemon: level " +
            std::to_string(*level) + " of " + std::to_string(until_level) + "."
        );
        //  This checks the line of the candy again before every press, and waits until the
        //  messages and the evolution are over.
        CandyUser user(info, stream, context);
        user.remember_candy();
        if (!user.use(0, (uint16_t)choice.amount).used){
            break;
        }
        given += (size_t)choice.amount;
        amounts[choice.candy] -= choice.amount;
        user.leave_bag();
    }
    stream.log("No more candies for the first Pokemon.");
}

}


size_t feed_candies_to_lead(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    Language language, int until_level, bool rare_candies
){
    if (language == Language::None){
        stream.log("The candies are found by their names: the language of the game is needed.", COLOR_RED);
        return 0;
    }
    size_t given = 0;
    enter_menu_from_overworld(info, stream, context, -1);
    try{
        feed_from_menu(info, stream, context, language, until_level, rare_candies, given);
    }catch (OperationFailedException& e){
        stream.log("Giving candies stopped. " + e.message(), COLOR_RED);
        //  Giving a candy was not seen on a Switch yet: a picture shows what went wrong.
        dump_image(stream.logger(), info, stream.video(), "GivingCandiesStopped");
    }catch (UserSetupError& e){
        stream.log("Giving candies stopped. " + e.message(), COLOR_RED);
    }
    close_menu(info, stream, context);
    stream.log("Gave " + std::to_string(given) + " candies to the first Pokemon.");
    return given;
}



namespace{

//  There is no picture of the main menu among the test pictures. The box system has the same
//  "Lv. 12", so this moves the levels of its party to where the main menu has them. With
//  `cursor`, in the colors of the row with the cursor.
ImageRGB32 main_menu_from_boxes(const ImageRGB32& boxes, size_t rows, bool cursor){
    ImageRGB32 ret(1920, 1080);
    ret.fill(0xff7c8c50);
    const double SCALE = 0.91;      //  The digits of the main menu are a bit smaller.
    for (size_t row = 0; row < rows; row++){
        const uint32_t background = cursor ? 0xfff0d010 : 0xff1c2a40;
        for (size_t y = 160 + 126 * row; y < 280 + 126 * row; y++){
            for (size_t x = 80; x < 600; x++){
                ret.pixel(x, y) = background;
            }
        }
        const ImageFloatBox box(66 / 1920., (217 + 126 * (double)row) / 1080., 110 / 1920., 36 / 1080.);
        const ImageRGB32 text = extract_box_reference(boxes, box).scale_to(
            (size_t)(110 * SCALE), (size_t)(36 * SCALE)
        );
        uint8_t dark = 255;
        uint8_t bright = 0;
        for (size_t y = 0; y < text.height(); y++){
            for (size_t x = 0; x < text.width(); x++){
                dark = std::min(dark, darkest_channel(text.pixel(x, y)));
                bright = std::max(bright, darkest_channel(text.pixel(x, y)));
            }
        }
        size_t end = 0;
        for (size_t y = 0; y < text.height(); y++){
            for (size_t x = 0; x < text.width(); x++){
                if (darkest_channel(text.pixel(x, y)) > (dark + bright) / 2){
                    end = std::max(end, x);
                }
            }
        }
        const size_t right = (size_t)(LEVEL_RIGHT * 1920);
        const size_t top = 185 + 126 * row - text.height() / 2;
        for (size_t y = 0; y < text.height(); y++){
            for (size_t x = 0; x <= end; x++){
                const double ink = std::max(0, darkest_channel(text.pixel(x, y)) - dark - 25) / std::max(1., bright - dark - 25.);
                uint32_t& pixel = ret.pixel(right - end + x, top + y);
                uint32_t mixed = 0xff;
                for (int shift = 16; shift >= 0; shift -= 8){
                    const double from = (background >> shift) & 0xff;
                    const double to = cursor ? 30 : (text.pixel(x, y) >> shift) & 0xff;
                    mixed = (mixed << 8) | (uint32_t)(from + (to - from) * std::min(ink, 1.));
                }
                pixel = mixed;
            }
        }
    }
    return ret;
}

std::string to_text(const std::vector<int>& values){
    std::string ret;
    for (int value : values){
        ret += (ret.empty() ? "" : " ") + std::to_string(value);
    }
    return ret;
}


class Test_PartyLevels : public ImageUnitTest{
public:
    Test_PartyLevels(const std::string& image, std::vector<int> levels)
        : ImageUnitTest("PokemonSV::StoryLead - levels - " + image, {image})
        , m_levels(std::move(levels))
    {
        m_memory += MAX_TEST_IMAGE_RGB32_BYTES + PADDLE_OCR_SINGLE_LINE_MEMORY_ESTIMATE;
    }
    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope&, const std::vector<ImageRGB32>& images
    ) const override{
        std::vector<int> expected = m_levels;
        expected.resize(PARTY_SIZE, -1);
        for (bool cursor : {false, true}){
            const ImageRGB32 menu = main_menu_from_boxes(images[0], m_levels.size(), cursor);
            TEST_RESULT_COMPONENT_EQUAL_STR(
                to_text(read_party_levels(logger, menu)), to_text(expected),
                std::string(cursor ? "with" : "without") + " the cursor"
            );
        }
        return true;
    }
private:
    const std::vector<int> m_levels;
};

//  The white tail of Skeledirge covers "Lv." in the main menu.
class Test_CoveredLevels : public ImageUnitTest{
public:
    Test_CoveredLevels(const std::string& image, std::vector<int> levels)
        : ImageUnitTest("PokemonSV::StoryLead - levels with a covered label - " + image, {image})
        , m_levels(std::move(levels))
    {
        m_memory += MAX_TEST_IMAGE_RGB32_BYTES + PADDLE_OCR_SINGLE_LINE_MEMORY_ESTIMATE;
    }
    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope&, const std::vector<ImageRGB32>& images
    ) const override{
        std::vector<int> expected = m_levels;
        expected.resize(PARTY_SIZE, -1);
        for (bool cursor : {false, true}){
            const std::string which = cursor ? " with the cursor" : " without the cursor";
            ImageRGB32 menu = main_menu_from_boxes(images[0], m_levels.size(), cursor);
            cover(menu, 506);
            TEST_RESULT_COMPONENT_EQUAL_STR(to_text(read_party_levels(logger, menu)), to_text(expected), "the label" + which);
        }
        //  The first digit too: the last one alone is not the level, and what is left of the 9 of 96
        //  is not a 1.
        for (bool cursor : {false, true}){
            for (size_t until_x : {530, 534}){
                ImageRGB32 menu = main_menu_from_boxes(images[0], m_levels.size(), cursor);
                cover(menu, until_x);
                TEST_RESULT_COMPONENT_EQUAL_STR(
                    to_text(read_party_levels(logger, menu)), to_text(std::vector<int>(PARTY_SIZE, -1)),
                    "a digit until " + std::to_string(until_x) + (cursor ? " with the cursor" : " without the cursor")
                );
            }
        }
        return true;
    }
private:
    void cover(ImageRGB32& menu, size_t until_x) const{
        for (size_t row = 0; row < m_levels.size(); row++){
            for (size_t y = 160 + 126 * row; y < 215 + 126 * row; y++){
                for (size_t x = 478; x < until_x; x++){
                    menu.pixel(x, y) = 0xfff4f4f8;
                }
            }
        }
    }
    const std::vector<int> m_levels;
};

//  No party and no bag: nothing to read.
class Test_NoLevels : public ImageUnitTest{
public:
    Test_NoLevels(const std::string& image)
        : ImageUnitTest("PokemonSV::StoryLead - no levels - " + image, {image})
    {
        m_memory += PADDLE_OCR_SINGLE_LINE_MEMORY_ESTIMATE;
    }
    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope&, const std::vector<ImageRGB32>& images
    ) const override{
        TEST_RESULT_COMPONENT_EQUAL_STR(
            to_text(read_party_levels(logger, images[0])), to_text(std::vector<int>(PARTY_SIZE, -1)), "levels"
        );
        const BagList list = read_bag_list(images[0]);
        TEST_RESULT_COMPONENT_EQUAL_STR(list.pocket >= 0 && list.cursor >= 0, false, "bag");
        return true;
    }
};


//  The bars of the bag in the colors they had on a Switch, with a dark tower behind the right end of
//  the top one. The game shines through.
class Test_BagBars : public UnitTest{
public:
    Test_BagBars()
        : UnitTest("PokemonSV::StoryLead - the bag with a tower behind it")
    {
        m_memory += MAX_TEST_IMAGE_RGB32_BYTES;
    }
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const uint32_t TOWER = 0xff092445;
        TEST_RESULT_COMPONENT_EQUAL_STR(is_bag(0xff0d2b52, 0xff0d2b52), true, "plain");
        TEST_RESULT_COMPONENT_EQUAL_STR(is_bag(0xff0e2d51, TOWER), true, "tower");
        //  As light as it gets: something white behind it.
        TEST_RESULT_COMPONENT_EQUAL_STR(is_bag(0xff1c3a5f, TOWER), true, "tower and a white wall");
        //  The gray of the jobs of the Item Printer.
        TEST_RESULT_COMPONENT_EQUAL_STR(is_bag(0xff2e3c51, 0xff263448), false, "gray");
        TEST_RESULT_COMPONENT_EQUAL_STR(is_bag(0xff0d2b52, 0xff906030), false, "half a bar");
        return true;
    }

private:
    static bool is_bag(uint32_t bar, uint32_t behind){
        ImageRGB32 bag(1920, 1080);
        bag.fill(0xff101820);
        auto fill = [&](size_t x0, size_t x1, size_t y0, size_t y1, uint32_t color){
            for (size_t y = y0; y < y1; y++){
                for (size_t x = x0; x < x1; x++){
                    bag.pixel(x, y) = color;
                }
            }
        };
        fill(0, 1920, 90, 156, bar);
        fill(1386, 1450, 90, 156, behind);
        fill(0, 1920, 1010, 1080, 0xff9317ec);
        return BagDetector().detect(bag);
    }
};


class Test_ChooseCandy : public UnitTest{
public:
    Test_ChooseCandy()
        : UnitTest("PokemonSV::StoryLead - which candy")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::map<std::string, int> ALL{
            {"exp-candy-xs", 14}, {"exp-candy-s", 9}, {"exp-candy-m", 4}, {"exp-candy-l", 2}, {"rare-candy", 5},
        };
        struct Case{
            std::map<std::string, int> amounts;
            int level;
            int until_level;
            bool rare;
            std::string expected;
        };
        const std::vector<Case> CASES{
            //  197649 points.
            {ALL, 26, 60, false, "2 exp-candy-l"},
            {{{"exp-candy-xs", 14}, {"exp-candy-m", 4}}, 26, 60, false, "4 exp-candy-m"},
            {{{"exp-candy-xs", 500}}, 26, 60, false, "60 exp-candy-xs"},
            //  923 points, and 423.
            {ALL, 14, 16, false, "1 exp-candy-s"},
            {ALL, 14, 15, false, "4 exp-candy-xs"},
            {{{"exp-candy-m", 4}}, 14, 15, false, "1 exp-candy-m"},
            {ALL, 40, 40, false, "0 "},
            {ALL, 0, 40, false, "0 "},
            {{{"rare-candy", 5}}, 26, 60, false, "0 "},
            {{{"rare-candy", 5}}, 26, 60, true, "5 rare-candy"},
            {{{"rare-candy", 5}, {"exp-candy-s", 0}}, 26, 28, true, "2 rare-candy"},
            {{{"exp-candy-xl", 900}}, 1, 100, false, "35 exp-candy-xl"},
        };
        for (const Case& test : CASES){
            const CandyChoice choice = choose_candy(test.amounts, test.level, test.until_level, test.rare);
            const std::string actual = std::to_string(choice.amount) + " " + choice.candy;
            TEST_RESULT_COMPONENT_EQUAL_STR(
                actual, test.expected, "from " + std::to_string(test.level) + " to " + std::to_string(test.until_level)
            );
        }
        return true;
    }
};

}


void add_tests_StoryLead(UnitTestDatabase& database){
    database.add<Test_ChooseCandy>();
    database.add<Test_BagBars>();

    const std::string BOXES = "PokemonSV/BoxPokemonInfoDetector/";
    const std::string EGGS = "PokemonSV/BoxPartyEggDetector/";
    database.add<Test_PartyLevels>(BOXES + "Deerling_True_1.png", std::vector<int>{96, 12, 12});
    database.add<Test_PartyLevels>(BOXES + "Salamence_False_2.png", std::vector<int>{96, 12, 12});
    database.add<Test_PartyLevels>(BOXES + "Dragapult_False_2.png", std::vector<int>{96, 12, 12});
    //  "Lv.100" in the font of the Korean game, without a space.
    database.add<Test_PartyLevels>(BOXES + "Lachonk_Korean_True_2.png", std::vector<int>{100, 63, 14, 16});
    //  "N. 76"
    database.add<Test_PartyLevels>(EGGS + "Ditto_Sprigatito_Egg_1.png", std::vector<int>{76, 11});
    database.add<Test_PartyLevels>(EGGS + "Cursor_1_Eggs_5.png", std::vector<int>{97});
    database.add<Test_PartyLevels>(EGGS + "Dark_screen_5.png", std::vector<int>{100});
    database.add<Test_PartyLevels>(EGGS + "Talonflame_egg_5.png", std::vector<int>{48});
    database.add<Test_CoveredLevels>(BOXES + "Deerling_True_1.png", std::vector<int>{96, 12, 12});

    for (const char* image : {
        "OverworldDetector/ZeroGateDay_True.png",
        "OverworldDetector/ZeroGateNight_True.png",
        "BoxPokemonInfoDetector/Magnemite_False_3.png",
        "MapDetector/ZeroGate_True_True.png",
        "TerastallizingDetector/French_True.jpg",
        "DialogBoxDetector/French_True.png",
    }){
        database.add<Test_NoLevels>(std::string("PokemonSV/") + image);
    }
}


}
}
}

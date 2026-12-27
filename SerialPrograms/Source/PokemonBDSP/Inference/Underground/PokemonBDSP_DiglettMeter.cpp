/*  Diglett Meter
 *
 *  From: AIPlaysAll
 *
 */

#include <algorithm>
#include <map>
#include <set>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonTools/Images/ImageFilter.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "PokemonBDSP_DiglettMeter.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


ImageFloatBox diglett_meter_box(){
    //  A bit more than where the color of the counter was measured.
    return ImageFloatBox(0.000, 0.318, 0.095, 0.060);
}


std::optional<int> diglett_count_from_text(const std::string& text){
    const auto is_digit = [&](size_t index){
        return index < text.size() && text[index] >= '0' && text[index] <= '9';
    };
    std::set<int> found;
    for (size_t slash = text.find('/'); slash != std::string::npos; slash = text.find('/', slash + 1)){
        size_t after = slash + 1;
        while (after < text.size() && text[after] == ' '){
            after++;
        }
        if (text.compare(after, 2, std::to_string(DIGLETT_METER_FULL)) != 0 || is_digit(after + 2)){
            continue;
        }
        size_t stop = slash;
        while (stop > 0 && text[stop - 1] == ' '){
            stop--;
        }
        size_t start = stop;
        while (start > 0 && is_digit(start - 1)){
            start--;
        }
        //  Three digits: something else was read as a digit as well.
        if (start == stop || stop - start > 2){
            continue;
        }
        const int count = std::stoi(text.substr(start, stop - start));
        if (count <= DIGLETT_METER_FULL){
            found.insert(count);
        }
    }
    return found.size() == 1 ? std::optional<int>(*found.begin()) : std::nullopt;
}


std::optional<int> read_diglett_meter(Logger& logger, const ImageViewRGB32& screen){
    const ImageViewRGB32 box = extract_box_reference(screen, diglett_meter_box());
    if (box.width() < 20 || box.height() < 8){
        return std::nullopt;
    }
    //  Text of about 100 pixels high.
    const size_t scale = std::max<size_t>(1, 160 / box.height());
    const ImageRGB32 large = box.scale_to(box.width() * scale, box.height() * scale);

    std::map<int, int> votes;
    std::string log;
    const auto read = [&](const ImageViewRGB32& image, OCR::PageSegMode mode){
        std::string text = OCR::ocr_read(Language::English, image, mode);
        std::replace(text.begin(), text.end(), '\n', '|');
        log += (log.empty() ? "\"" : ", \"") + text + "\"";
        const std::optional<int> count = diglett_count_from_text(text);
        return count && ++votes[*count] >= 2;
    };

    const std::pair<uint32_t, uint32_t> TEXT_COLORS[] = {
        {combine_rgb(200, 200, 200), combine_rgb(255, 255, 255)},   //  White
        {combine_rgb(0, 0, 0), combine_rgb(110, 110, 110)},         //  Dark
        {combine_rgb(125, 215, 165), combine_rgb(215, 255, 245)},   //  The color of the counter
    };

    bool sure = read(large, OCR::PageSegMode::SINGLE_LINE) || read(large, OCR::PageSegMode::SINGLE_BLOCK);
    for (const auto& color : TEXT_COLORS){
        if (sure){
            break;
        }
        const ImageRGB32 text = to_blackwhite_rgb32_range(large, true, color.first, color.second);
        sure = read(text, OCR::PageSegMode::SINGLE_LINE) || read(text, OCR::PageSegMode::SINGLE_BLOCK);
    }

    //  The number with the most votes, if there is only one.
    int best = -1;
    int best_votes = 0;
    bool tie = false;
    for (const auto& item : votes){
        if (item.second > best_votes){
            best = item.first;
            best_votes = item.second;
            tie = false;
        }else if (item.second == best_votes){
            tie = true;
        }
    }
    const bool known = best_votes > 0 && !tie;
    logger.log("Diglett counter: " + (known ? std::to_string(best) : std::string("not read")) + ". Text: " + log);
    return known ? std::optional<int>(best) : std::nullopt;
}


}
}
}

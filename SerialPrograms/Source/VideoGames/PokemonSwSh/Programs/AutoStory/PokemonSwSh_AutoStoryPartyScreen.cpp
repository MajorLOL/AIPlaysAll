/*  PokemonSwSh AutoStory: the party screen
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonTools/Images/ImageFilter.h"
#include "CommonTools/OCR/OCR_NumberReader.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_MainMenuDetector.h"
#include "PokemonSwSh_AutoStoryImage.h"
#include "PokemonSwSh_AutoStoryPartyScreen.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace StoryImage;


namespace{

constexpr size_t PARTY_ROWS = 6;
constexpr int FIRST_ROW = 170;
constexpr int ROW_HEIGHT = 144;

//  From the top of a row. Between the HP and the level there is nothing.
constexpr Box PLAIN{400, 84, 96, 30};
//  "Lv. 99", with room for a third digit on either side.
constexpr Box LEVEL{490, 76, 180, 48};
//  The digits are 32 pixels high, and the "v" and the dot before them lower.
constexpr double DIGIT_HEIGHT = 24;
//  Between two digits at most. The dot is 15 away from the first one.
constexpr double DIGIT_GAP = 10;
constexpr Box NAME{210, 10, 290, 46};

Box in_row(size_t row, const Box& box){
    return Box{box.x, FIRST_ROW + (int)row * ROW_HEIGHT + box.y, box.w, box.h};
}

enum class RowColor{
    NO_ROW,
    WHITE,
    //  The one with the cursor.
    BLACK,
};
RowColor color_of_row(const ImageViewRGB32& frame, size_t row){
    const ImageStats plain = stats(frame, in_row(row, PLAIN));
    if (plain.stddev.sum() > 30){
        return RowColor::NO_ROW;
    }
    if (all_at_least(plain.average, 170)){
        return RowColor::WHITE;
    }
    return all_at_most(plain.average, 70) ? RowColor::BLACK : RowColor::NO_ROW;
}

std::string read_species(Logger& logger, const ImageViewRGB32& frame, size_t row, Language language){
    const OCR::StringMatchResult names = Pokemon::PokemonNameReader::instance().read_substring(
        logger, language, part(frame, in_row(row, NAME)), OCR::BLACK_OR_WHITE_TEXT_FILTERS()
    );
    return names.results.empty() ? std::string() : names.results.begin()->second.token;
}

}   //  namespace


size_t StoryParty::levels() const{
    return (size_t)std::count_if(members.begin(), members.end(), [](const StoryPartyMember& member){
        return member.level.has_value();
    });
}

std::optional<size_t> read_story_party_level(Logger& logger, const ImageViewRGB32& frame, size_t row){
    const RowColor color = frame && row < PARTY_ROWS ? color_of_row(frame, row) : RowColor::NO_ROW;
    if (color == RowColor::NO_ROW){
        return std::nullopt;
    }
    const bool black = color == RowColor::BLACK;
    const uint32_t least = black ? 0xffa0a0a0 : 0xff000000;
    const uint32_t most = black ? 0xffffffff : 0xff6e6e6e;

    //  The digits, from the last one back to the gap before the first.
    std::vector<Blob> blobs = find_blobs(frame, in_row(row, LEVEL), least, most, 40);
    std::sort(blobs.begin(), blobs.end(), [](const Blob& a, const Blob& b){ return a.x > b.x; });
    size_t digits = 0;
    double left = 0;
    double right = 0;
    double top = FRAME_HEIGHT;
    double bottom = 0;
    for (const Blob& blob : blobs){
        if (blob.h < DIGIT_HEIGHT || (digits > 0 && left - (blob.x + blob.w) > DIGIT_GAP)){
            break;
        }
        right = digits == 0 ? blob.x + blob.w : right;
        left = blob.x;
        top = std::min(top, blob.y);
        bottom = std::max(bottom, blob.y + blob.h);
        digits++;
    }
    if (digits < 1 || digits > 3){
        return std::nullopt;
    }

    constexpr int MARGIN = 9;
    const Box box{
        (int)left - MARGIN, (int)top - MARGIN,
        (int)(right - left) + 2 * MARGIN, (int)(bottom - top) + 2 * MARGIN
    };
    size_t pixels = 0;
    const ImageRGB32 text = to_blackwhite_rgb32_range(pixels, part(frame, box), true, least, most);
    const int level = OCR::read_number(logger, text);
    if (level < 1 || level > 100 || std::to_string(level).size() != digits){
        return std::nullopt;
    }
    return (size_t)level;
}
std::optional<size_t> read_story_lead_level(const ImageViewRGB32& frame){
    return read_story_party_level(global_logger_tagged(), frame, 0);
}

StoryParty read_story_party(Logger& logger, const ImageViewRGB32& frame, std::optional<Language> language){
    StoryParty ret;
    if (!frame || !PartyMenuDetector().detect(frame)){
        return ret;
    }
    for (size_t row = 0; row < PARTY_ROWS; row++){
        const RowColor color = color_of_row(frame, row);
        if (color == RowColor::NO_ROW){
            continue;
        }
        //  A row in between that is not seen is there all the same.
        ret.members.resize(row + 1);
        if (language){
            ret.members[row].level = read_story_party_level(logger, frame, row);
            ret.members[row].species = read_species(logger, frame, row, *language);
        }
        if (color == RowColor::BLACK){
            ret.cursor = row;
        }
    }
    ret.shows = !ret.members.empty();
    return ret;
}



}
}
}

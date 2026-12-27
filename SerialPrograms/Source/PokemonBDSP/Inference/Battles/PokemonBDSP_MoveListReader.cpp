/*  Move List Reader
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Ported in part from dayfine/GamePilot (MIT), battle_move_list.ml.
 *
 */

#include <algorithm>
#include <map>
#include <vector>
#include <QString>
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "CommonTools/OCR/OCR_StringMatchResult.h"
#include "CommonTools/OCR/OCR_TextMatcher.h"
#include "VideoGames/PokemonSV/Inference/PokemonSV_PokemonMovesReader.h"
#include "PokemonBDSP_BattleHudReader.h"
#include "PokemonBDSP_MoveListReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


//  A box in pixels of a 1920 x 1080 screen, on the first move. The next moves are 117 pixels lower each.
static ImageFloatBox move_box(double x, double y, double width, double height, size_t slot){
    return {x / 1920, (y + 117 * (double)slot) / 1080, width / 1920, height / 1080};
}

//  The white cell with the PP: a band above the number, and the number.
static ImageFloatBox pp_band_box(size_t slot){
    return move_box(1760, 618, 112, 20, slot);
}
static ImageFloatBox pp_number_box(size_t slot){
    return move_box(1772, 640, 108, 42, slot);
}
//  The blue square with the Y of "Move Info" above the list, left of the letter.
static ImageFloatBox info_badge_box(){
    return move_box(1652, 510, 11, 40, 0);
}
//  Everything left of the PP: the name, with the label below it. The left end of the button is not known,
//  so this can have some of the field in it.
static ImageFloatBox name_box(size_t slot){
    return move_box(1230, 608, 520, 96, slot);
}
//  The upper right corner of the cursor. The left one depends on where the button starts.
static ImageFloatBox cursor_box(size_t slot){
    return move_box(1883, 621, 25, 24, slot);
}


const char* to_string(MoveLabel label){
    switch (label){
    case MoveLabel::NONE:               return "no label";
    case MoveLabel::NO_EFFECT:          return "no effect";
    case MoveLabel::NOT_VERY_EFFECTIVE: return "not very effective";
    case MoveLabel::EFFECTIVE:          return "effective";
    case MoveLabel::SUPER_EFFECTIVE:    return "super effective";
    }
    return "?";
}


//  English is on the game's own website ("Effective", "Super effective") and in the other games since Sun/Moon.
//  The other languages are the words of those games, from memory: some have more than one that could be it.
struct LabelText{
    MoveLabel label;
    const char* text;
};
static const std::vector<LabelText>& label_texts(Language language){
    using L = MoveLabel;
    static const std::map<Language, std::vector<LabelText>> TEXTS{
        {Language::English, {
            {L::SUPER_EFFECTIVE, "Super effective"},
            {L::EFFECTIVE, "Effective"},
            {L::NOT_VERY_EFFECTIVE, "Not very effective"},
            {L::NO_EFFECT, "No effect"},
        }},
        {Language::Japanese, {
            {L::SUPER_EFFECTIVE, "\u52b9\u679c\u3070\u3064\u3050\u3093"},
            {L::SUPER_EFFECTIVE, "\u3053\u3046\u304b\u3070\u3064\u3050\u3093"},
            {L::EFFECTIVE, "\u52b9\u679c\u3042\u308a"},
            {L::EFFECTIVE, "\u3053\u3046\u304b\u3042\u308a"},
            {L::NOT_VERY_EFFECTIVE, "\u52b9\u679c\u3044\u307e\u3072\u3068\u3064"},
            {L::NOT_VERY_EFFECTIVE, "\u3053\u3046\u304b\u3044\u307e\u3072\u3068\u3064"},
            {L::NO_EFFECT, "\u52b9\u679c\u306a\u3057"},
            {L::NO_EFFECT, "\u3053\u3046\u304b\u306a\u3057"},
        }},
        {Language::Spanish, {
            {L::SUPER_EFFECTIVE, "Supereficaz"},
            {L::SUPER_EFFECTIVE, "Muy eficaz"},
            {L::EFFECTIVE, "Eficaz"},
            {L::NOT_VERY_EFFECTIVE, "Poco eficaz"},
            {L::NOT_VERY_EFFECTIVE, "No muy eficaz"},
            {L::NO_EFFECT, "Ineficaz"},
            {L::NO_EFFECT, "No afecta"},
            {L::NO_EFFECT, "Sin efecto"},
        }},
        {Language::French, {
            {L::SUPER_EFFECTIVE, "Super efficace"},
            {L::SUPER_EFFECTIVE, "Tr\u00e8s efficace"},
            {L::EFFECTIVE, "Efficace"},
            {L::NOT_VERY_EFFECTIVE, "Peu efficace"},
            {L::NOT_VERY_EFFECTIVE, "Pas tr\u00e8s efficace"},
            {L::NO_EFFECT, "Inefficace"},
            {L::NO_EFFECT, "Sans effet"},
            {L::NO_EFFECT, "Aucun effet"},
        }},
        {Language::German, {
            {L::SUPER_EFFECTIVE, "Sehr effektiv"},
            {L::EFFECTIVE, "Effektiv"},
            {L::NOT_VERY_EFFECTIVE, "Nicht sehr effektiv"},
            {L::NOT_VERY_EFFECTIVE, "Wenig effektiv"},
            {L::NO_EFFECT, "Wirkungslos"},
            {L::NO_EFFECT, "Keine Wirkung"},
        }},
        {Language::Italian, {
            {L::SUPER_EFFECTIVE, "Superefficace"},
            {L::EFFECTIVE, "Efficace"},
            {L::NOT_VERY_EFFECTIVE, "Poco efficace"},
            {L::NOT_VERY_EFFECTIVE, "Non molto efficace"},
            {L::NO_EFFECT, "Inefficace"},
            {L::NO_EFFECT, "Nessun effetto"},
        }},
        {Language::Korean, {
            {L::SUPER_EFFECTIVE, "\ud6a8\uacfc\uac00 \uad49\uc7a5\ud568"},
            {L::SUPER_EFFECTIVE, "\ud6a8\uacfc \uad49\uc7a5"},
            {L::EFFECTIVE, "\ud6a8\uacfc \uc788\uc74c"},
            {L::NOT_VERY_EFFECTIVE, "\ud6a8\uacfc\uac00 \ubcc4\ub85c"},
            {L::NOT_VERY_EFFECTIVE, "\ud6a8\uacfc \ubcc4\ub85c"},
            {L::NO_EFFECT, "\ud6a8\uacfc \uc5c6\uc74c"},
        }},
        {Language::ChineseSimplified, {
            {L::SUPER_EFFECTIVE, "\u6548\u679c\u7edd\u4f73"},
            {L::SUPER_EFFECTIVE, "\u6548\u679c\u62d4\u7fa4"},
            {L::EFFECTIVE, "\u6709\u6548\u679c"},
            {L::NOT_VERY_EFFECTIVE, "\u6548\u679c\u4e0d\u597d"},
            {L::NOT_VERY_EFFECTIVE, "\u6548\u679c\u4e0d\u7406\u60f3"},
            {L::NO_EFFECT, "\u6ca1\u6709\u6548\u679c"},
        }},
        {Language::ChineseTraditional, {
            {L::SUPER_EFFECTIVE, "\u6548\u679c\u7d55\u4f73"},
            {L::SUPER_EFFECTIVE, "\u6548\u679c\u62d4\u7fa4"},
            {L::EFFECTIVE, "\u6709\u6548\u679c"},
            {L::NOT_VERY_EFFECTIVE, "\u6548\u679c\u4e0d\u597d"},
            {L::NOT_VERY_EFFECTIVE, "\u6548\u679c\u4e0d\u7406\u60f3"},
            {L::NO_EFFECT, "\u6c92\u6709\u6548\u679c"},
        }},
    };
    static const std::vector<LabelText> NOTHING;
    const auto iter = TEXTS.find(language);
    return iter == TEXTS.end() ? NOTHING : iter->second;
}

//  Letters only, small, without accents.
static std::u32string plain_letters(const std::string& text){
    const std::u32string split = QString::fromStdString(text).normalized(QString::NormalizationForm_KD).toLower().toStdU32String();
    std::u32string ret;
    for (char32_t ch : split){
        if (QChar::isLetterOrNumber(ch)){
            ret += ch;
        }
    }
    return ret;
}

MoveLabel parse_move_label(Language language, const std::string& text){
    const std::u32string input = plain_letters(text);
    MoveLabel ret = MoveLabel::NONE;
    size_t longest = 0;
    for (const LabelText& item : label_texts(language)){
        const std::u32string target = plain_letters(item.text);
        //  The longest one counts: "Effective" is also in "Super effective". One wrong letter in six is fine.
        if (target.size() <= longest || input.empty()){
            continue;
        }
        if (OCR::levenshtein_distance_substring(target, input) <= target.size() / 6){
            ret = item.label;
            longest = target.size();
        }
    }
    return ret;
}


std::string MoveList::to_str() const{
    std::string ret;
    for (size_t c = 0; c < MOVE_SLOTS; c++){
        const MoveSlot& move = moves[c];
        if (!move.present){
            continue;
        }
        ret += ret.empty() ? "" : ", ";
        ret += std::to_string(c + 1) + ": ";
        ret += move.name.empty() ? "?" : move.name;
        ret += move.out_of_pp ? " (no PP)" : std::string(" (") + to_string(move.label) + ")";
    }
    return ret;
}


static bool has_pp_cell(const ImageViewRGB32& screen, size_t slot){
    const ImageStats stats = image_stats(extract_box_reference(screen, pp_band_box(slot)));
    return stats.average.sum() >= 600 && stats.stddev.sum() <= 30;
}

bool is_move_list(const ImageViewRGB32& screen){
    if (!has_pp_cell(screen, 0)){
        return false;
    }
    //  The Battle/Pokemon/Bag/Run menu has the X button in the same blue here, but no light cell below it.
    const ImageStats badge = image_stats(extract_box_reference(screen, info_badge_box()));
    const double sum = badge.average.sum();
    return sum >= 300
        && badge.stddev.sum() <= 45
        && euclidean_distance(badge.average / sum, {0.180, 0.333, 0.487}) <= 0.048;
}

//  The number turns red when nothing is left. With a few left it is yellow or orange.
static bool is_out_of_pp(const ImageViewRGB32& screen, size_t slot){
    const ImageViewRGB32 number = extract_box_reference(screen, pp_number_box(slot));
    size_t reds = 0;
    for (size_t y = 0; y < number.height(); y++){
        for (size_t x = 0; x < number.width(); x++){
            const Color pixel(number.pixel(x, y));
            const int red = pixel.red();
            const int green = pixel.green();
            const int blue = pixel.blue();
            reds += red - green > 80 && green - blue < 45 && blue - green < 45;
        }
    }
    return (double)reds >= 0.01 * (double)(number.width() * number.height());
}

std::optional<int> read_move_cursor(const ImageViewRGB32& screen){
    std::optional<int> ret;
    for (size_t slot = 0; slot < MOVE_SLOTS; slot++){
        if (cursor_orange(extract_box_reference(screen, cursor_box(slot))) < CURSOR_ORANGE_NEEDED){
            continue;
        }
        if (ret){
            return std::nullopt;
        }
        ret = (int)slot;
    }
    return ret;
}


static std::string read_move_name(Language language, const std::string& text){
    const PokemonSV::PokemonMovesOCR& names = PokemonSV::PokemonMovesOCR::instance();
    if (!names.languages()[language]){
        return "";
    }
    OCR::StringMatchResult result = names.match_substring(language, text);
    result.clear_beyond_log10p(-1.30);
    return result.results.empty() ? "" : result.results.begin()->second.token;
}

MoveList read_move_list(Logger& logger, Language language, const ImageViewRGB32& screen){
    MoveList ret;
    for (size_t slot = 0; slot < MOVE_SLOTS; slot++){
        MoveSlot& move = ret.moves[slot];
        move.present = has_pp_cell(screen, slot);
        if (!move.present){
            continue;
        }
        move.out_of_pp = is_out_of_pp(screen, slot);
        if (language == Language::None){
            continue;
        }
        //  Two lines, so the text has to be found first.
        const std::string text = OCR::ocr_read(
            language, extract_box_reference(screen, name_box(slot)), OCR::PageSegMode::SINGLE_BLOCK
        );
        move.label = parse_move_label(language, text);
        //  The name is the first line that is one: the label is below it.
        for (size_t begin = 0; move.name.empty() && begin < text.size();){
            const size_t end = std::min(text.find('\n', begin), text.size());
            move.name = read_move_name(language, text.substr(begin, end - begin));
            begin = end + 1;
        }
    }
    ret.cursor = read_move_cursor(screen);
    logger.log("Moves: " + ret.to_str());
    return ret;
}


void add_move_list_overlays(VideoOverlaySet& items, Color color){
    items.add(color, info_badge_box());
    for (size_t slot = 0; slot < MOVE_SLOTS; slot++){
        items.add(color, pp_band_box(slot));
        items.add(color, cursor_box(slot));
        items.add(color, name_box(slot));
    }
}



}
}
}

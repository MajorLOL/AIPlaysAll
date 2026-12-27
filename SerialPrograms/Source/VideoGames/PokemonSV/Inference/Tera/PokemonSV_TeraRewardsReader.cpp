/*  Tera Rewards Detector
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <map>
#include <set>
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTools/ImageDiff.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/Images/ImageFilter.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/OCR/OCR_RawTesseractOCR.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "CommonTools/OCR/OCR_SmallDictionaryMatcher.h"
#include "CommonTools/OCR/OCR_StringMatchResult.h"
#include "CommonTools/OCR/OCR_StringNormalization.h"
#include "CommonTools/OCR/OCR_TextMatcher.h"
#include "CommonTools/Options/StringSelectOption.h"
#include "PokemonSV_TeraRewardsReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{



SparklyItemDetector::SparklyItemDetector(Color color)
    : VisualInferenceCallback("SparklyItemDetector")
    , m_color(color)
    , m_start_time(WallClock::min())
{
    for (size_t c = 0; c < ITEMS; c++){
        m_boxes[c] = ImageFloatBox{0.070, 0.262 + c*0.0804286, 0.045, 0.080};
        m_sparkly[c] = false;
    }
}
size_t SparklyItemDetector::sparkly_items() const{
    size_t ret = 0;
    for (size_t c = 0; c < ITEMS; c++){
        if (m_sparkly[c]){
            ret++;
        }
    }
    return ret;
}
void SparklyItemDetector::make_overlays(VideoOverlaySet& items) const{
    for (size_t c = 0; c < ITEMS; c++){
        items.add(m_color, m_boxes[c]);
    }
}
bool SparklyItemDetector::process_frame(const ImageViewRGB32& frame, WallClock timestamp){
    ImageRGB32 current[ITEMS];
    for (size_t c = 0; c < ITEMS; c++){
        current[c] = filter_rgb32_range(
            extract_box_reference(frame, m_boxes[c]),
            0xff808000, 0xffffffff,
            Color(0xff000000), false
        );
    }

    //  First frame. Save it.
    if (m_start_time == WallClock::min()){
        for (size_t c = 0; c < ITEMS; c++){
            m_last[c] = std::move(current[c]);
        }
        m_start_time = timestamp;
        return false;
    }

    for (size_t c = 0; c < ITEMS; c++){
        if (m_last[c].width() != current[c].width()){
            continue;
        }
        if (m_last[c].height() != current[c].height()){
            continue;
        }
        double rmsd = ImageMatch::pixel_RMSD(m_last[c], current[c]);
//        cout << rmsd << endl;
        m_sparkly[c] |= rmsd > 25;
    }

    return timestamp - m_start_time > std::chrono::seconds(2);
}


size_t SparklyItemDetector::count_sparkly_items(VideoStream& stream, CancellableScope& scope){
    SparklyItemDetector detector;
    wait_until(
        stream, scope, std::chrono::seconds(2),
        {detector}
    );
//    cout << detector.sparkly_items() << endl;
    return detector.sparkly_items();
}




//  AIPlaysAll: Bulbapedia's and Serebii's lists of raids have these as rewards.
//  They also list mints, feathers, berries, Rare Candy and the materials for TMs,
//  but there is no list with the names of those in every language here.
const std::shared_ptr<const StringSelectDatabase>& TERA_REWARD_NAMES(){
    static const std::shared_ptr<const StringSelectDatabase> database = []{
        auto ret = std::make_shared<StringSelectDatabase>();
        const std::pair<const char*, const char*> ITEMS[] = {
            {"ability-patch", "Ability Patch"},
            {"ability-capsule", "Ability Capsule"},
            {"bottle-cap", "Bottle Cap"},
            {"sweet-herba-mystica", "Sweet Herba Mystica"},
            {"salty-herba-mystica", "Salty Herba Mystica"},
            {"sour-herba-mystica", "Sour Herba Mystica"},
            {"bitter-herba-mystica", "Bitter Herba Mystica"},
            {"spicy-herba-mystica", "Spicy Herba Mystica"},
            {"exp-candy-xl", "Exp. Candy XL"},
            {"exp-candy-l", "Exp. Candy L"},
            {"exp-candy-m", "Exp. Candy M"},
            {"exp-candy-s", "Exp. Candy S"},
            {"exp-candy-xs", "Exp. Candy XS"},
            {"pp-up", "PP Up"},
            {"normal-tera-shard", "Normal Tera Shard"},
            {"fire-tera-shard", "Fire Tera Shard"},
            {"water-tera-shard", "Water Tera Shard"},
            {"electric-tera-shard", "Electric Tera Shard"},
            {"grass-tera-shard", "Grass Tera Shard"},
            {"ice-tera-shard", "Ice Tera Shard"},
            {"fighting-tera-shard", "Fighting Tera Shard"},
            {"poison-tera-shard", "Poison Tera Shard"},
            {"ground-tera-shard", "Ground Tera Shard"},
            {"flying-tera-shard", "Flying Tera Shard"},
            {"psychic-tera-shard", "Psychic Tera Shard"},
            {"bug-tera-shard", "Bug Tera Shard"},
            {"rock-tera-shard", "Rock Tera Shard"},
            {"ghost-tera-shard", "Ghost Tera Shard"},
            {"dragon-tera-shard", "Dragon Tera Shard"},
            {"dark-tera-shard", "Dark Tera Shard"},
            {"steel-tera-shard", "Steel Tera Shard"},
            {"fairy-tera-shard", "Fairy Tera Shard"},
            {"comet-shard", "Comet Shard"},
            {"pearl-string", "Pearl String"},
            {"balm-mushroom", "Balm Mushroom"},
            {"star-piece", "Star Piece"},
            {"nugget", "Nugget"},
            {"big-pearl", "Big Pearl"},
            {"big-mushroom", "Big Mushroom"},
            {"pearl", "Pearl"},
            {"stardust", "Stardust"},
            {"tiny-mushroom", "Tiny Mushroom"},
        };
        for (const auto& item : ITEMS){
            ret->add_entry(StringSelectEntry(item.first, item.second));
        }
        return ret;
    }();
    return database;
}


namespace{

//  The two lists of the resources that have the names above. Their other items are
//  useful too: "Big Nugget" must not be taken for "Nugget".
JsonObject make_reward_dictionary(){
    std::map<std::string, JsonObject> languages;
    for (const char* file : {"PokemonSV/ItemPrinterPrizeOCR.json", "PokemonSV/Picnic/SandwichCondimentOCR.json"}){
        const std::string path = RESOURCE_PATH() + file;
        const JsonValue json = load_json_file(path);
        for (const auto& language : json.to_object_throw(path)){
            for (const auto& item : language.second.to_object_throw(path)){
                languages[language.first][item.first] = item.second.clone();
            }
        }
    }

    JsonObject ret;
    for (auto& language : languages){
        ret[language.first] = std::move(language.second);
    }
    return ret;
}

//  The length of the text without the number at the end: "Pearl x3" -> "Pearl".
size_t reward_name_length(const std::string& text){
    const std::string DIGITS = "0123456789";
    const std::string SPACES = " \r\n";
    const size_t last = text.find_last_not_of(SPACES);
    if (last == std::string::npos || DIGITS.find(text[last]) == std::string::npos){
        return text.size();
    }
    size_t end = text.find_last_not_of(DIGITS, last);
    end = end == std::string::npos ? 0 : text.find_last_not_of(SPACES, end) + 1;
    if (end >= 1 && (text[end - 1] == 'x' || text[end - 1] == 'X')){
        end -= 1;
    }else if (end >= 2 && text.compare(end - 2, 2, "\xc3\x97") == 0){    //  The multiplication sign.
        end -= 2;
    }
    return end;
}

class TeraRewardOCR : public OCR::SmallDictionaryMatcher{
    static constexpr double MAX_LOG10P = -1.40;
    static constexpr double MAX_LOG10P_SPREAD = 0.50;

    TeraRewardOCR()
        : SmallDictionaryMatcher(make_reward_dictionary())
    {}

public:
    static const TeraRewardOCR& instance(){
        static const TeraRewardOCR reader;
        return reader;
    }

    //  Many rewards are not in the list. So at least 3 out of 4 letters must be right.
    TeraReward match(Language language, const std::string& text) const{
        //  Some names in Chinese have only two letters. These need the text without the number.
        OCR::StringMatchResult result = match_substring(
            language, text.substr(0, reward_name_length(text)), MAX_LOG10P_SPREAD
        );
        TeraReward ret = to_reward(result);
        if (!ret.slug.empty()){
            ret.count = parse_reward_count(text);
        }
        return ret;
    }
    TeraReward read_filtered(Language language, const ImageViewRGB32& image) const{
        OCR::StringMatchResult result = match_substring_from_image_multifiltered(
            nullptr, language, image, OCR::BLACK_OR_WHITE_TEXT_FILTERS(),
            MAX_LOG10P, MAX_LOG10P_SPREAD
        );
        return to_reward(result);
    }

private:
    static TeraReward to_reward(OCR::StringMatchResult& result){
        TeraReward ret;
        result.clear_beyond_log10p(MAX_LOG10P);

        //  In Japanese, only two small dots make the difference between the Bottle Cap
        //  (gin) and the Gold Bottle Cap (kin), and the matcher ignores them.
        if (result.results.size() == 2){
            const OCR::StringMatchData& first = result.results.begin()->second;
            const OCR::StringMatchData& second = result.results.rbegin()->second;
            if (first.target == second.target && std::set<std::string>{first.token, second.token} == std::set<std::string>{"bottle-cap", "gold-bottle-cap"}){
                const bool silver = first.original_text.find("\xe3\x81\x8e") != std::string::npos;
                ret.slug = silver ? "bottle-cap" : "gold-bottle-cap";
                ret.count = parse_reward_count(first.original_text);
                return ret;
            }
        }

        if (result.results.size() != 1){
            return ret;
        }
        const OCR::StringMatchData& data = result.results.begin()->second;
        if (OCR::levenshtein_distance_substring(data.target, data.normalized_text) * 4 > data.target.size()){
            return ret;
        }
        ret.slug = data.token;
        ret.count = parse_reward_count(data.original_text);
        return ret;
    }
};

}



uint16_t parse_reward_count(const std::string& text){
    size_t end = text.find_last_not_of(" \r\n");
    end = end == std::string::npos ? 0 : end + 1;
    size_t start = end;
    while (start > 0 && text[start - 1] >= '0' && text[start - 1] <= '9'){
        start--;
    }
    if (start == end || end - start > 2){
        return 1;
    }
    int count = std::stoi(text.substr(start, end - start));
    return count == 0 ? (uint16_t)1 : (uint16_t)count;
}


TeraReward match_reward_text(Language language, const std::string& text){
    return TeraRewardOCR::instance().match(language, text);
}


TeraRewardNameReader::TeraRewardNameReader(Language language, Color color)
    : m_language(language)
    , m_color(color)
{
    //  The rows are those of the icons in SparklyItemDetector. Where the names end
    //  was not checked on a real picture. So these boxes are wider than the names
    //  need, and the text is searched inside of them.
    for (size_t c = 0; c < ROWS; c++){
        m_boxes[c] = ImageFloatBox{0.118, 0.262 + c*0.0804286, 0.450, 0.080};
    }
}
const LanguageSet& TeraRewardNameReader::languages(){
    return TeraRewardOCR::instance().languages();
}
void TeraRewardNameReader::make_overlays(VideoOverlaySet& items) const{
    for (size_t c = 0; c < ROWS; c++){
        items.add(m_color, m_boxes[c]);
    }
}
std::vector<TeraReward> TeraRewardNameReader::read(Logger& logger, const ImageViewRGB32& screen) const{
    const TeraRewardOCR& matcher = TeraRewardOCR::instance();

    std::vector<TeraReward> ret;
    size_t rows = 0;
    std::string log;
    for (size_t c = 0; c < ROWS; c++){
        ImageViewRGB32 image = extract_box_reference(screen, m_boxes[c]);
        std::string text = OCR::ocr_read(m_language, image, OCR::PageSegMode::SINGLE_BLOCK);
        for (char& ch : text){
            if (ch == '\n' || ch == '\r'){
                ch = ' ';
            }
        }

        TeraReward reward = matcher.match(m_language, text);
        if (OCR::normalize_utf32(text).size() >= 2){
            rows = c + 1;
            if (reward.slug.empty()){
                reward = matcher.read_filtered(m_language, image);
            }
        }
        log += "\n    " + std::to_string(c + 1) + ": \"" + text + "\"";
        if (!reward.slug.empty()){
            log += " -> " + reward.slug + " x" + std::to_string(reward.count);
        }
        ret.emplace_back(std::move(reward));
    }
    ret.resize(rows);
    logger.log("Raid rewards:" + (rows == 0 ? " no text found" : log), COLOR_BLUE);
    return ret;
}






}
}
}

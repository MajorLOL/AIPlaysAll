/*  BDSP AutoStory - Battler
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cctype>
#include <iterator>
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonTools/OCR/OCR_RawTesseractOCR.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "PokemonBDSP/Programs/AutoStory/Data/PokemonBDSP_AutoStoryTeamTables.h"
#include "PokemonBDSP/Programs/AutoStory/Utils/PokemonBDSP_AutoStoryLanguage.h"
#include "PokemonBDSP_AutoStoryBattler.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


namespace{

//  The numbers of policy.js.
constexpr double HEAL_BELOW = 0.35;
constexpr double HIT_MARGIN = 1.1;
constexpr double HOPELESS_HIT = 0.6;
constexpr double BOOST_ABOVE = 0.5;

struct Medicine{
    std::string_view slug;
    int heals;
};
//  The weakest first.
constexpr Medicine MEDICINES[] = {
    {"potion", 20}, {"super-potion", 60}, {"hyper-potion", 120}, {"max-potion", 9999}, {"full-restore", 9999},
};

//  On the plate: "Infernape", and "Lv. 100" at its right end.
const ImageFloatBox NAME_BOX{0.016, 0.838, 0.092, 0.042};
const ImageFloatBox LEVEL_BOX{0.180, 0.842, 0.062, 0.036};

}


bool StoryBattler::journey() const{
    return checkpoint >= "02.";
}
bool StoryBattler::legendary_leads() const{
    return checkpoint >= "08.05";
}
std::string_view StoryBattler::line() const{
    return legendary_leads() ? leader : starter_line(starter);
}
std::vector<std::string_view> StoryBattler::boosts() const{
    if (std::find(std::begin(AutoStoryTables::BOOSTED), std::end(AutoStoryTables::BOOSTED), checkpoint) == std::end(AutoStoryTables::BOOSTED)){
        return {};
    }
    if (!legendary_leads() && starter == StarterChoice::TURTWIG){
        return {"x-speed", "x-attack", "x-attack"};
    }
    return {"x-speed", "x-sp-atk", "x-sp-atk"};
}

void StoryBattler::saw_level(int read){
    constexpr int MOST_PER_BATTLE = 3;
    constexpr size_t READS = 3;
    if (read < 1 || read > 100){
        return;
    }
    if (level == 0 || (read >= level && read <= level + MOST_PER_BATTLE)){
        level = read;
        m_odd_reads = 0;
        return;
    }
    //  Rather the last one was misread, when this one comes again and again.
    m_odd_reads = m_odd_reads > 0 && read >= m_odd_level && read <= m_odd_level + MOST_PER_BATTLE ? m_odd_reads + 1 : 1;
    m_odd_level = read;
    if (m_odd_reads >= READS){
        level = read;
        m_odd_reads = 0;
    }
}
void StoryBattler::saw_moves(const std::array<std::string, 4>& names){
    if (std::none_of(names.begin(), names.end(), [](const std::string& name){ return name.empty(); })){
        moves.assign(names.begin(), names.end());
    }
}

StoryBattler& story_battler(){
    static StoryBattler battler;
    return battler;
}


bool BattleCare::wants_medicine(double part, size_t turn){
    const bool after_medicine = m_healed_turn && *m_healed_turn + 1 == turn;
    if (m_turn && *m_turn + 1 == turn && !after_medicine && m_part > part){
        m_hit = m_part - part;
    }
    m_turn = turn;
    m_part = part;
    if (after_medicine && part <= m_healed_from + 0.02){
        return false;
    }
    return part < HEAL_BELOW || (m_hit < HOPELESS_HIT && part < m_hit * HIT_MARGIN);
}
void BattleCare::healed(double part, size_t turn){
    m_healed_turn = turn;
    m_healed_from = part;
}
bool BattleCare::wants_boost(double part) const{
    return part >= BOOST_ABOVE && part > m_hit * HIT_MARGIN;
}

double care_below(bool boss_next){
    return boss_next ? 0.8 : 0.5;
}

std::vector<std::string_view> medicine_for(int missing){
    std::vector<std::string_view> ret;
    const auto add = [&](std::string_view slug){
        if (std::find(ret.begin(), ret.end(), slug) == ret.end()){
            ret.push_back(slug);
        }
    };
    for (const Medicine& medicine : MEDICINES){
        if (medicine.heals >= missing){
            add(medicine.slug);
        }
    }
    for (const Medicine& medicine : MEDICINES){
        if (medicine.heals * 4 >= missing * 3){
            add(medicine.slug);
        }
    }
    for (size_t i = std::size(MEDICINES); i > 0; i--){
        add(MEDICINES[i - 1].slug);
    }
    return ret;
}


OwnPlate read_own_plate(Logger& logger, const ImageViewRGB32& screen){
    OwnPlate ret;
    if (!screen){
        return ret;
    }
    const Language language = story_language();
    if (language != Language::None){
        const OCR::StringMatchResult names = Pokemon::PokemonNameReader::instance().read_substring(
            logger, language, extract_box_reference(screen, NAME_BOX), OCR::BLACK_TEXT_FILTERS()
        );
        if (names.results.size() == 1){
            ret.species = names.results.begin()->second.token;
        }
    }

    //  "Lv. 23": the digits at the end.
    const std::string text = OCR::tesseract_ocr_read(Language::English, extract_box_reference(screen, LEVEL_BOX));
    size_t end = text.size();
    while (end > 0 && std::isdigit(static_cast<unsigned char>(text[end - 1])) == 0){
        end--;
    }
    size_t begin = end;
    while (begin > 0 && std::isdigit(static_cast<unsigned char>(text[begin - 1])) != 0){
        begin--;
    }
    if (end > begin && end - begin <= 3){
        const int level = std::stoi(text.substr(begin, end - begin));
        ret.level = level >= 1 && level <= 100 ? level : 0;
    }
    return ret;
}

const OwnForm* form_in_battle(const StoryBattler& battler, const OwnPlate& plate){
    if (!plate.species.empty()){
        for (const OwnForm& form : AutoStoryTables::OWN){
            if (form.slug == plate.species){
                return &form;
            }
        }
        return nullptr;
    }
    const std::string_view line = battler.line();
    return line.empty() ? nullptr : own_form(line, std::max(battler.level, plate.level));
}



}
}
}

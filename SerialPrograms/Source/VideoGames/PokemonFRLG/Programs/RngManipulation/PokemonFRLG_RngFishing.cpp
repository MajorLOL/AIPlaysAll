/*  RNG Fishing
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <vector>
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/Images/ImageFilter.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Settings.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryBattle.h"
#include "PokemonFRLG_RngFishing.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

namespace{

// From the rod to the text: 60 frames, 4 to 10 dots of 20 frames, 20 more frames, and when nothing bites up to
// 22 frames to put the rod away. That is 2.7 to 5.1 seconds, plus up to a second for the letters.
const uint64_t CAST_DURATION = 5000;
const uint64_t WAIT_DURATION = 1000;        // while the text of a cast isn't known yet
const uint64_t MIN_CAST_DURATION = 3500;    // a bite after 4 dots can still be in time
const std::chrono::milliseconds TEXT_DELAY(3000);
const uint16_t MAX_READS = 20;              // per cast

const ImageFloatBox TEXT_BOX(0.040, 0.745, 0.910, 0.205);


struct FishingWords{
    Language language;
    std::vector<std::string> no_bite;
    std::vector<std::string> bite;
};

// Parts of the two texts in each language, without spaces
const FishingWords* fishing_words(Language language){
    static const std::vector<FishingWords> WORDS = {
        {Language::English, {"nibble", "noteven"}, {"hook", "onthe"}},
        {Language::French, {"rien"}, {"mordu", "hame"}},
        {Language::Italian, {"neanche", "vecchia", "ciabatta"}, {"abbocc"}},
        {Language::German, {"nichtmal", "kleines", "knabber"}, {"haken", "duhast"}},
        {Language::Spanish, {"nopican"}, {"picado", "anzuelo"}},
        // "renai", "tsurena" / "tsuriage"
        {
            Language::Japanese,
            {"\xe3\x82\x8c\xe3\x81\xaa\xe3\x81\x84", "\xe3\x81\xa4\xe3\x82\x8c\xe3\x81\xaa"},
            {"\xe3\x81\xa4\xe3\x82\x8a\xe3\x81\x82\xe3\x81\x92"}
        },
    };
    for (const FishingWords& words : WORDS){
        if (words.language == language){
            return &words;
        }
    }
    return nullptr;
}

bool contains_any(const std::string& text, const std::vector<std::string>& words){
    for (const std::string& word : words){
        if (text.find(word) != std::string::npos){
            return true;
        }
    }
    return false;
}

// The least time that another cast needs
const uint64_t MIN_EXTRA_CAST = FISHING_EARLIER_PER_CAST + FISHING_CLOSE_TEXT_DURATION + MIN_CAST_DURATION;

// The slot, or all of the time left if another cast wouldn't fit after it
uint64_t slot_or_rest(uint64_t time_left, uint64_t slot){
    return time_left < slot + MIN_EXTRA_CAST ? time_left : slot;
}

}


FishingText parse_fishing_text(Language language, const std::string& text){
    const FishingWords* words = fishing_words(language);
    if (words == nullptr){
        return FishingText::UNKNOWN;
    }
    std::string letters;
    for (char c : text){
        if (c != ' '){
            letters += c;
        }
    }
    if (contains_any(letters, words->bite)){
        return FishingText::BITE;
    }
    return contains_any(letters, words->no_bite) ? FishingText::NO_BITE : FishingText::UNKNOWN;
}

uint64_t fishing_cast_duration(uint64_t time_left){
    return slot_or_rest(time_left, CAST_DURATION);
}

FishingSlot next_fishing_slot(uint64_t time_left, FishingText text){
    if (text == FishingText::BITE || text == FishingText::UNREADABLE || time_left < MIN_EXTRA_CAST){
        return {false, time_left, 0};
    }
    if (text == FishingText::NO_BITE){
        const uint64_t left = time_left - FISHING_EARLIER_PER_CAST - FISHING_CLOSE_TEXT_DURATION;
        const uint64_t cast = fishing_cast_duration(left);
        return {true, FISHING_CLOSE_TEXT_DURATION + cast, left - cast};
    }
    const uint64_t wait = slot_or_rest(time_left, WAIT_DURATION);
    return {false, wait, time_left - wait};
}


bool prepare_fishing_text_reading(Logger& logger, Language language){
    if (fishing_words(language) == nullptr || !OCR::ocr_language_available(language)){
        logger.log("The text after a cast can't be read in this language. The rod is cast only once.", COLOR_RED);
        return false;
    }
    try{
        OCR::ensure_ocr_instances(language);
    }catch (OperationFailedException& e){
        logger.log("The rod is cast only once: " + e.message(), COLOR_RED);
        return false;
    }
    return true;
}


FishingTextWatcher::FishingTextWatcher(Logger& logger, Language language)
    : VisualInferenceCallback("FishingTextWatcher")
    , m_logger(logger)
    , m_language(language)
    , m_casts(0)
    , m_read_from(WallClock::max())
    , m_reads_left(0)
    , m_text(FishingText::UNKNOWN)
{}

void FishingTextWatcher::watch_cast(WallClock cast_time){
    WriteSpinLock lg(m_lock);
    m_casts++;
    m_read_from = cast_time + TEXT_DELAY;
    m_reads_left = MAX_READS;
    m_text = FishingText::UNKNOWN;
}
void FishingTextWatcher::stop(){
    WriteSpinLock lg(m_lock);
    m_reads_left = 0;
}
FishingText FishingTextWatcher::text() const{
    ReadSpinLock lg(m_lock);
    return m_text;
}
uint16_t FishingTextWatcher::extra_casts() const{
    ReadSpinLock lg(m_lock);
    return m_casts == 0 ? uint16_t(0) : uint16_t(m_casts - 1);
}

void FishingTextWatcher::make_overlays(VideoOverlaySet& items) const{
    const BoxOption& GAME_BOX = GameSettings::instance().GAME_BOX;
    items.add(COLOR_RED, GAME_BOX.inner_to_outer(TEXT_BOX));
}
bool FishingTextWatcher::process_frame(const ImageViewRGB32& frame, WallClock timestamp){
    WallClock read_from;
    {
        WriteSpinLock lg(m_lock);
        if (m_reads_left == 0 || m_text != FishingText::UNKNOWN || timestamp < m_read_from){
            return false;
        }
        m_reads_left--;
        read_from = m_read_from;
    }

    ImageViewRGB32 game_screen = extract_box_reference(frame, GameSettings::instance().GAME_BOX);
    ImageRGB32 black_white = to_blackwhite_rgb32_range(
        extract_box_reference(game_screen, TEXT_BOX),
        true,
        combine_rgb(0, 0, 0), combine_rgb(128, 128, 128)
    );
    std::string read = read_story_letters(m_language, black_white, (double)game_screen.height() / 160.0);
    FishingText result = parse_fishing_text(m_language, read);
    m_logger.log("Text after the cast: \"" + read + "\"");

    // Reading takes seconds on a slow pc: the text may be of a cast that was closed since.
    WriteSpinLock lg(m_lock);
    if (m_read_from == read_from){
        m_text = result == FishingText::UNKNOWN && m_reads_left == 0 ? FishingText::UNREADABLE : result;
    }
    return false;
}


}
}
}

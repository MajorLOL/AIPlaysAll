/*  RNG Fishing
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Casting the rod again while an RNG program waits for its target (experimental). Half of
 *  all casts end in "Not even a nibble...", and an attempt without a battle costs a restart
 *  of the game. The wait is cut into slots that are queued ahead, so that the button press
 *  that hits the target is never late. It comes a little earlier for each extra cast, which
 *  makes up for the RNG advances of that cast.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_RngFishing_H
#define PokemonAutomation_PokemonFRLG_RngFishing_H

#include <stdint.h>
#include <string>
#include "Common/Cpp/Time.h"
#include "Common/Cpp/Concurrency/SpinLock.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "CommonFramework/Language.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


// The game calls Random() three times in a cast: the rounds, the dots and the bite (Task_Fishing() of pret/pokefirered).
// That is what 1.5 frames of waiting do, so the button press that hits the target comes this much (ms) earlier for
// each extra cast. The half frame of an odd number shifts the advance that is hit by one, up or down.
constexpr uint64_t FISHING_EARLIER_PER_CAST = 25;

// The part (ms) of a slot with another cast that closes the text of the cast before
constexpr uint64_t FISHING_CLOSE_TEXT_DURATION = 500;


enum class FishingText{
    UNKNOWN,    // still the dots, or a text that can't be told
    UNREADABLE, // not told in any of the reads of a cast. No more reads: only the wait for the target is left.
    NO_BITE,    // "Not even a nibble..."
    BITE,       // "A POKeMON's on the hook!". The next button press starts the battle.
};

// text: as story_fold() returns it
FishingText parse_fishing_text(Language language, const std::string& text);


// All times are in ms. time_left runs until the button press that hits the target.

// How long the first cast lasts before the next slot starts: all of time_left if another cast doesn't fit after it.
uint64_t fishing_cast_duration(uint64_t time_left);

struct FishingSlot{
    bool cast;          // close the text and cast again. Otherwise only wait.
    uint64_t duration;  // never more than time_left
    uint64_t time_left; // after the slot. An extra cast also takes FISHING_EARLIER_PER_CAST off it.
};
// text: what is known of the last cast when the slot has to be queued
FishingSlot next_fishing_slot(uint64_t time_left, FishingText text);


// Loading the text reading can take a while, so this goes before the timed button presses.
// Returns false if the text of a cast can't be read. Then the rod can only be cast once.
bool prepare_fishing_text_reading(Logger& logger, Language language);


// Reads what became of the last cast while the button presses go on. Never stops the inference session.
class FishingTextWatcher : public VisualInferenceCallback{
public:
    FishingTextWatcher(Logger& logger, Language language);

    // Forget the last cast and read the text of the one at cast_time.
    void watch_cast(WallClock cast_time);
    void stop();

    FishingText text() const;
    uint16_t extra_casts() const;   // after the first

    virtual void make_overlays(VideoOverlaySet& items) const override;
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock timestamp) override;

private:
    Logger& m_logger;
    const Language m_language;

    mutable SpinLock m_lock;
    uint16_t m_casts;
    WallClock m_read_from;
    uint16_t m_reads_left;
    FishingText m_text;
};


}
}
}
#endif

/*  RNG Fishing Tests
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The slots of the wait for the target, and the two texts a cast ends with in each language.
 *
 */

#include <string>
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryWords.h"
#include "PokemonFRLG_RngFishing.h"
#include "PokemonFRLG_RngFishing_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


namespace{

// One attempt: each cast is known after "waits" slots of only waiting, and the cast after "misses" others bites.
// The slots have to add up to the total, less 25 ms for each extra cast.
std::string check_slots(uint64_t total, uint32_t misses, uint32_t waits){
    const std::string name = std::to_string(total) + " ms, " + std::to_string(misses) + " misses, "
        + std::to_string(waits) + " waits: ";
    uint64_t passed = 0;
    uint64_t left = total;
    uint64_t slot = fishing_cast_duration(left);
    uint64_t left_after = left - slot;
    uint32_t casts = 1;
    uint32_t waited = 0;
    while (true){
        if (slot == 0 || slot > left){
            return name + "a slot of " + std::to_string(slot) + " ms with " + std::to_string(left) + " ms left";
        }
        passed += slot;
        left = left_after;
        if (left == 0){
            return passed + 25 * (casts - 1) == total ? "" : name + "the target comes after " + std::to_string(passed) + " ms";
        }
        FishingText text = waited < waits ? FishingText::UNKNOWN
            : casts <= misses ? FishingText::NO_BITE
            : FishingText::BITE;
        FishingSlot next = next_fishing_slot(left, text);
        if (next.cast != (text == FishingText::NO_BITE)){
            return name + "wrong slot with " + std::to_string(left) + " ms left";
        }
        // the dots need 2.7 seconds at least
        if (next.cast && next.duration < FISHING_CLOSE_TEXT_DURATION + 2700){
            return name + "a cast in a slot of " + std::to_string(next.duration) + " ms";
        }
        if (text == FishingText::BITE && next.duration != left){
            return name + "the wait on the hook is not until the target";
        }
        waited = next.cast ? 0 : waited + 1;
        casts += next.cast;
        slot = next.duration;
        left_after = next.time_left;
    }
}

class Test_RngFishingSlots : public UnitTest{
public:
    Test_RngFishingSlots()
        : UnitTest("PokemonFRLG::RngFishing - Slots")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        // the shortest wait that check_timings() lets through is 500 ms
        for (uint64_t total = 500; total < 60000; total += 7){
            for (uint32_t misses = 0; misses <= 10; misses++){
                for (uint32_t waits = 0; waits <= 4; waits++){
                    std::string error = check_slots(total, misses, waits);
                    if (!error.empty()){
                        return error;
                    }
                }
            }
        }
        // too short for another cast: one wait, whatever the text says
        for (uint64_t total : {500ull, 3000ull, 8999ull}){
            if (fishing_cast_duration(total) != total){
                return std::to_string(total) + " ms is cut into slots";
            }
        }
        FishingSlot last = next_fishing_slot(3999, FishingText::NO_BITE);
        if (last.cast || last.duration != 3999){
            return "Another cast with 3999 ms left";
        }
        // a text that can't be read: the button press that hits the target is queued right away
        for (FishingText text : {FishingText::UNREADABLE, FishingText::BITE}){
            FishingSlot rest = next_fishing_slot(600000, text);
            if (rest.cast || rest.duration != 600000){
                return "The wait for the target is cut into slots";
            }
        }
        return true;
    }
};


struct FishingTexts{
    Language language;
    std::string no_bite;
    std::string bite;
};

class Test_RngFishingTexts : public UnitTest{
public:
    Test_RngFishingTexts()
        : UnitTest("PokemonFRLG::RngFishing - Texts")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const FishingTexts TEXTS[] = {
            {Language::English, "Not even a nibble\xe2\x80\xa6", "A POK\xc3\x89MON's on the hook!"},
            {Language::French, "Rien de rien\xe2\x80\xa6", "Un POK\xc3\x89MON a mordu \xc3\xa0 l'hame\xc3\xa7on!"},
            {Language::Italian, "Neanche una vecchia ciabatta\xe2\x80\xa6", "Ha abboccato un POK\xc3\x89MON!"},
            {Language::German, "Nicht mal ein kleines Knabbern...", "Du hast ein POK\xc3\x89MON am Haken!"},
            {Language::Spanish, "No pican...", "\xc2\xa1Un POK\xc3\x89MON ha picado el anzuelo!"},
            {
                Language::Japanese,
                "\xe3\x81\xa4\xe3\x82\x8c\xe3\x81\xaa\xe3\x81\x84\xe3\x81\xaa\xe3\x81\x82\xe3\x83\xbb\xe3\x83\xbb\xe3\x83\xbb",
                "\xe3\x83\x9d\xe3\x82\xb1\xe3\x83\xa2\xe3\x83\xb3\xe3\x82\x92\xe3\x80\x80"
                "\xe3\x81\xa4\xe3\x82\x8a\xe3\x81\x82\xe3\x81\x92\xe3\x81\x9f\xef\xbc\x81"
            },
        };
        for (const FishingTexts& texts : TEXTS){
            const std::string language = language_data(texts.language).code + ": ";
            if (parse_fishing_text(texts.language, story_fold(texts.no_bite)) != FishingText::NO_BITE){
                return language + "\"" + texts.no_bite + "\" is not read as no bite";
            }
            if (parse_fishing_text(texts.language, story_fold(texts.bite)) != FishingText::BITE){
                return language + "\"" + texts.bite + "\" is not read as a bite";
            }
            // While the letters appear, a bite must never look like no bite: that would start the battle too early.
            for (size_t length = 0; length < texts.bite.size(); length++){
                const std::string start = story_fold(texts.bite.substr(0, length));
                if (parse_fishing_text(texts.language, start) == FishingText::NO_BITE){
                    return language + "\"" + start + "\" is read as no bite";
                }
            }
            if (parse_fishing_text(texts.language, story_fold("\xc2\xb7 \xc2\xb7 \xc2\xb7 \xc2\xb7")) != FishingText::UNKNOWN){
                return language + "the dots are read as a text";
            }
        }
        if (parse_fishing_text(Language::None, "not even a nibble") != FishingText::UNKNOWN){
            return "A text is told without a language";
        }
        return true;
    }
};

}


void add_tests_RngFishing(UnitTestDatabase& database){
    database.add<Test_RngFishingSlots>();
    database.add<Test_RngFishingTexts>();
}


}
}
}

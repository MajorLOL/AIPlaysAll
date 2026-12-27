/*  Tera Rewards Detector
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_PokemonSV_TeraRewardsDetector_H
#define PokemonAutomation_PokemonSV_TeraRewardsDetector_H

#include <memory>
#include <string>
#include <vector>
#include "Common/Cpp/Color.h"
#include "CommonFramework/Language.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"

namespace PokemonAutomation{
    class CancellableScope;
    class StringSelectDatabase;
    class VideoStream;
namespace NintendoSwitch{
namespace PokemonSV{



class SparklyItemDetector : public VisualInferenceCallback{
    static const size_t ITEMS = 8;

public:
    SparklyItemDetector(Color color = COLOR_RED);

    static size_t count_sparkly_items(VideoStream& stream, CancellableScope& scope);

    size_t sparkly_items() const;

    virtual void make_overlays(VideoOverlaySet& items) const override;
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock timestamp) override;

private:
    Color m_color;
    ImageFloatBox m_boxes[ITEMS];
    ImageRGB32 m_last[ITEMS];
    bool m_sparkly[ITEMS];
    WallClock m_start_time;
};



//
//  AIPlaysAll: the names of the rewards.
//

struct TeraReward{
    std::string slug;       //  Empty if the name was not read or is unknown.
    uint16_t count = 1;     //  1 if the number was not read.
};

//  What a raid can give and the program can read.
const std::shared_ptr<const StringSelectDatabase>& TERA_REWARD_NAMES();

//  The number at the end of "Exp. Candy XL x3". 1 if there is none.
uint16_t parse_reward_count(const std::string& text);

//  Find an item in the text of a row. "slug" can also be an item that is not in the
//  list above. It is empty if there is none or if it is not clear which one it is.
TeraReward match_reward_text(Language language, const std::string& text);


class TeraRewardNameReader{
public:
    static const size_t ROWS = 8;

public:
    TeraRewardNameReader(Language language, Color color = COLOR_GREEN);

    static const LanguageSet& languages();

    void make_overlays(VideoOverlaySet& items) const;

    //  One entry per row, without the empty rows at the end. If none of them has a
    //  slug, the list of rewards is probably not on the screen.
    std::vector<TeraReward> read(Logger& logger, const ImageViewRGB32& screen) const;

private:
    Language m_language;
    Color m_color;
    ImageFloatBox m_boxes[ROWS];
};




}
}
}
#endif

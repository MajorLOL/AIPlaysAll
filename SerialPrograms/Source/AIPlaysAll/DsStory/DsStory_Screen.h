/*  AIPlaysAll Auto Story of the DS games: the picture of the DS
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The two screens of the DS, live, on the page of the program. Only to look at:
 *  the program plays.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_DsStory_Screen_H
#define PokemonAutomation_AIPlaysAll_DsStory_Screen_H

#include <memory>
#include "Common/Cpp/Options/ConfigOption.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DsStory{


class PictureFeed;


//  An option that holds nothing: its widget is the picture. Not locked while the
//  program runs.
class DsScreenOption : public UiState<DsScreenOption, ConfigOption>{
public:
    //  576 is one and a half times the size of a DS.
    explicit DsScreenOption(int height = 576);
    ~DsScreenOption();

    //  For DsEmulatorOptions::feed. The last picture stays after the program.
    const std::shared_ptr<PictureFeed>& feed() const{ return m_feed; }
    int height() const{ return m_height; }

private:
    const int m_height;
    const std::shared_ptr<PictureFeed> m_feed;
};


}
}
}
#endif

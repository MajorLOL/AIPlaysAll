/*  AIPlaysAll Arknights: Endfield (the phone, over USB)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The tile of Arknights: Endfield, for the Android phone only: AI Plays
 *  (AIPlaysAll_PhonePlay.h) for the daily tasks, for what the factory and the
 *  outposts made, and for a goal of the player's own.
 *
 *  There is no daily round by fixed rules, as Arknights has: that finds its
 *  buttons by the words on them, and no public source shows those of Endfield's
 *  pages word for word. On a PC the game has an anti-cheat, so nothing here is for
 *  the PC.
 *
 *  Experimental: not tried on a phone yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Endfield_H
#define PokemonAutomation_AIPlaysAll_Endfield_H

#include "CommonFramework/Panels/PanelList.h"
#include "AIPlaysAll_PhonePlay.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace AIPlaysAll{
namespace Endfield{


class EndfieldList : public PanelListDescriptor{
public:
    EndfieldList();

protected:
    virtual std::vector<PanelEntry> make_panels() const override;
};

const Android::PhonePreset& ai_preset();

void add_tests_Endfield(UnitTestDatabase& database);


}
}
}
#endif

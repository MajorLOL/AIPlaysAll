/*  Claude GG Claude Plays on an Android phone (through the agent on the Raspberry Pi)
 *
 *  Part of Claude GG (ClaudeGG before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Claude plays a game on the phone toward a goal the user gives: it sees the
 *  phone's live picture (MobileVideo, /v1/video of the agent; a screenshot when
 *  the video gives none) and works the phone through the agent: a tap, a swipe,
 *  text typed, and the keys BACK, ENTER and the arrows (and HOME when the user
 *  allows it). The tools of ClaudePlays_AnyGame.h, and tap, swipe and type.
 *
 *  It is in two places: the tile of Pokémon GO (Claude Plays Pokémon GO) and
 *  the tile "Other Android games" (any app or game on the phone). Both are
 *  shown for the console "mobile" only.
 *
 *  Experimental: not tried on a phone yet.
 *
 */

#ifndef PokemonAutomation_ClaudeGG_PhonePlays_H
#define PokemonAutomation_ClaudeGG_PhonePlays_H

#include <memory>
#include "CommonFramework/Panels/PanelList.h"

namespace PokemonAutomation{
namespace ClaudeGG{
namespace PhonePlays{


//  The name of the list of other Android games, as the page with the games
//  shows it (and as consoles_of_game() knows it).
extern const char* const ANDROID_LIST_NAME;

class AndroidList : public PanelListDescriptor{
public:
    AndroidList();

protected:
    virtual std::vector<PanelEntry> make_panels() const override;
};

//  How many programs the list has (for the test).
size_t android_program_count();

//  Claude Plays for the tile of Pokémon GO.
std::unique_ptr<PanelDescriptor> make_pokemon_go_descriptor();

//  A point of a picture of "width" x "height" (what Claude saw) on the phone's
//  screen of "screen_width" x "screen_height", kept inside it.
void phone_point(int x, int y, int width, int height, int screen_width, int screen_height, int& out_x, int& out_y);

//  The height of Claude's picture for a picture "width" wide of a screen of
//  "screen_width" x "screen_height" (upright: taller than wide), even, at
//  least 2. An unknown screen (0): 9:20.
int picture_height(int width, int screen_width, int screen_height);

//  The key of the agent for a button of Claude ("UP" -> "DPAD_UP"); empty:
//  not a button of the phone.
const char* phone_key(const std::string& button);


}
}
}
#endif

/*  AIPlaysAll Android games (any game on the phone, through the Raspberry Pi)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Pokemon GO has a list of its own (AIPlaysAll_PokemonGo.h), with Claude Plays
 *  of this file in it (make_pokemon_go_claude_plays). Every other game
 *  on the Android phone is in the list "Android games": the same Raspberry Pi
 *  with the agent of Mobile/agent (MobileAgent of AIPlaysAll_Mobile.h) gives the
 *  screen and takes the touches, swipes and keys, and Claude plays toward a
 *  goal with the tools of ClaudePlays_AnyGame.h, a touch and a swipe.
 *
 *  The phone can turn: every picture is of the screen as it stands, and a
 *  touch counts in the pixels of the last whole picture that Claude saw.
 *
 *  Experimental: not tried on a phone yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Android_H
#define PokemonAutomation_AIPlaysAll_Android_H

#include <stddef.h>
#include <memory>
#include "CommonFramework/Panels/PanelList.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Android{


//  The name of the list, as the page with the games shows it (and as
//  consoles_of_game() knows it).
extern const char* const ANDROID_LIST_NAME;


class AndroidList : public PanelListDescriptor{
public:
    AndroidList();

protected:
    virtual std::vector<PanelEntry> make_panels() const override;
};

//  How many programs the list has (for the test).
size_t android_program_count();

//  Claude Plays for Pokemon GO: the same program, for the list of Pokemon GO.
std::unique_ptr<PanelDescriptor> make_pokemon_go_claude_plays();

//  The point of the phone's screen ("screen_width" x "screen_height", as it
//  stands now) for (x, y) of a picture of "width" x "height" of it, kept
//  inside the screen.
void phone_point(
    int x, int y, int width, int height, int screen_width, int screen_height,
    int& phone_x, int& phone_y
);

void add_tests_Android(UnitTestDatabase& database);


}
}
}
#endif

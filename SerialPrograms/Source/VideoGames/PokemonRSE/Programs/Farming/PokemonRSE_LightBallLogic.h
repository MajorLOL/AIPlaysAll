/*  Light Ball Logic
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the Light Ball farmer decides, apart from the buttons: which Pokemon it
 *  met, what to press in a battle of the Safari Zone, and which item a caught
 *  Pokemon holds.
 *
 *  Experimental: tested against a made-up battle, not on a console yet.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_LightBallLogic_H
#define PokemonAutomation_PokemonRSE_LightBallLogic_H

#include <string>
#include "Common/Cpp/Time.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryScript.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryBattle.h"

namespace PokemonAutomation{
    class ImageViewRGB32;
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonRSE{


//  The walk from where the game puts the player in front of the gate of the
//  Safari Zone to a tile with grass on all four sides. Its only leg is 0.
const PokemonFRLG::StoryScript& light_ball_walk();

//  From "Wild PIKACHU appeared!".
enum class SafariWild{ UNREAD, PIKACHU, OTHER };
SafariWild read_safari_wild(const std::string& text);

//  From the ITEM line of the second page of the summary. A wild Pikachu holds
//  nothing, an ORAN BERRY or a LIGHT BALL.
enum class WildItem{ UNREAD, NOTHING, LIGHT_BALL, OTHER };
WildItem read_wild_item(const std::string& text);
//  The number of the LIGHT BALL in the game's memory.
constexpr int LIGHT_BALL_ITEM = 202;

//  Which page of the summary is on the screen: 1 to 4. 0: none.
int summary_page(const ImageViewRGB32& frame);


//  A battle of the Safari Zone against a Pokemon to catch: a ball every turn.
//
//  The menu there is BALL, POKeBLOCK, GO NEAR and RUN, in the places of FIGHT,
//  BAG, POKeMON and RUN. No own Pokemon takes part. After a catch come the page
//  of the Pokedex, when the kind is new, and the question for a nickname, which
//  B answers with NO.
class SafariBattle{
public:
    enum class Action{
        NONE,
        THROW,      //  The cursor to BALL, and A.
        CLOSE,      //  B.
        LOOK,       //  Does START open the menu? Then the battle is over.
        RUN,        //  No ball left for this one.
        STUCK,      //  No end in sight.
    };

    //  "balls": so many at most.
    SafariBattle(int balls)
        : m_balls(balls)
    {}

    Action next(const StoryBattleScreen::Picture& picture, WallClock now);

    int thrown() const{ return m_thrown; }
    //  The question for a nickname came: it is in the party, or in the PC when
    //  the party was full.
    bool caught() const{ return m_caught; }

private:
    Action press(Action action, WallClock now){
        m_since = now;
        return action;
    }

private:
    const int m_balls;
    int m_thrown = 0;
    bool m_caught = false;

    bool m_started = false;
    WallClock m_start;
    WallClock m_since;      //  This screen is there, or the last button was.
    StoryBattleScreen::Screen m_screen = StoryBattleScreen::Screen::OTHER;
    //  The menu did not go away since the last ball.
    bool m_ball_in_menu = false;
    bool m_looked = false;
};


void add_tests_LightBallFarmer(UnitTestDatabase& database);


}
}
}
#endif

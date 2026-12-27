/*  Pokemon RSE AutoStory Runtime
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the parts of the Emerald AutoStory share: the story that is played,
 *  where the player stands, what is known of the starter, and small tools to
 *  press buttons and look at the game's picture.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_AutoStoryRuntime_H
#define PokemonAutomation_PokemonRSE_AutoStoryRuntime_H

#include <functional>
#include <string>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "NintendoSwitch/Controllers/NintendoSwitch_ControllerButtons.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryMaps.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryScript.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryScroll.h"
#include "PokemonRSE_AutoStory.h"
#include "PokemonRSE_AutoStoryBattle.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
    class ConsoleHandle;
    class ProController;
    using ProControllerContext = ControllerContext<ProController>;
namespace PokemonRSE{


namespace AutoStoryScroll = PokemonFRLG::AutoStoryScroll;


//  A tile of the world: the map (an index into StoryScript::map_names) and
//  the tile counted from that map's top left corner. It may lie on a map
//  that joins on: a walk over the border of a map goes on counting.
struct StoryTile{
    int map = -1;
    int x = 0;
    int y = 0;

    bool known() const{ return map >= 0; }
    bool operator==(const StoryTile&) const = default;
};


struct Story{
    ConsoleHandle& console;
    ProControllerContext& context;
    const PokemonFRLG::StoryScript& script;
    AutoStory::Starter starter;
    int level;
    int extra_levels;
    //  A battle was seen to start: fight it, until the overworld is back.
    //  "where": the label of the step or leg (for the log, and which boss it
    //  is). "train": wild ones are fought too, not run away from.
    std::function<void(const std::string& where, bool train)> fight;
    //  A battle of someone else in a scene (WALLY catches RALTS).
    std::function<void(const std::string& where)> watch_battle;

    //  Whose screens are read, and the brightness of that game's maps
    //  (nullptr: PokemonRSE_AutoStoryMapsData.h, Emerald's).
    StoryGame game = StoryGame::EMERALD;
    const PokemonFRLG::AutoStoryMaps::MapSet* maps = nullptr;

    DpadPosition facing = DPAD_NONE;
    //  Where the player stands, as far as the program knows: from the video
    //  (AutoStoryPlace) or counted. Not known after a scene or a warp.
    StoryTile at;
    //  Where the story had the player after the last walk. A walk that starts
    //  elsewhere comes after a scene that moved the player on the same map.
    StoryTile planned;
    //  The player was seen standing still on "at" and nothing was pressed
    //  since: no need to look again.
    bool just_seen = false;
    //  The last look at the video told the tile (not only the count).
    bool seen_clearly = false;
    //  A trainer saw the player during the last walk, and the battle was
    //  fought on the way.
    bool battled_on_way = false;
    //  ... on the last tiles up to the trainer the walk goes to
    //  (RunKind::APPROACH): the talk to that trainer is over too.
    bool battled_on_approach = false;
    //  The last battle left the starter with little HP or PP.
    bool needs_nurse = false;
    //  The last battle was lost: the save before it is played again.
    bool battle_lost = false;


    void log(const std::string& text, Color color = Color()) const;
    //  The attempt failed: back to the last save.
    [[noreturn]] void fail(const std::string& text) const;

    VideoSnapshot snapshot() const;
    void wait(Milliseconds ms) const;
    void press(Button button, Milliseconds hold = std::chrono::milliseconds(100), Milliseconds release = std::chrono::milliseconds(250));
    void dpad(DpadPosition d, Milliseconds hold = std::chrono::milliseconds(100), Milliseconds release = std::chrono::milliseconds(250));

    //  From the battle: the text "grew to LV. ...", or the level in its health
    //  box, which also puts a wrong one right.
    void set_level(int new_level);
    //  A scene, a battle or a warp: the player may stand anywhere now.
    void place_unknown();

    std::string tile_name(const StoryTile& tile) const;
};


//  The starter's name in the story's battle rules (PokemonRSE_AutoStoryFight.h):
//  "TREECKO", also when it has evolved.
const char* lead_family(AutoStory::Starter starter);

//  GBA frames: 59.7275 a second.
Milliseconds frames_to_ms(double frames);

const char* dpad_name(DpadPosition d);
DpadPosition opposite(DpadPosition d);
int dpad_x(DpadPosition d);     //  1: to the right
int dpad_y(DpadPosition d);     //  1: down

//  "text" has "word". (Battle and dialog texts are read in lower case.)
bool has(const std::string& text, const char* word);
std::string lower_case(const std::string& text);

//  A box of the GBA picture (240 x 160 pixels) as a part of the game box.
ImageFloatBox gba_box(double x, double y, double width, double height);
//  That part of a video frame.
ImageViewRGB32 game_part(const ImageViewRGB32& frame, const ImageFloatBox& box);
//  The game at the GBA's own size, for AutoStoryScroll and AutoStoryPlace.
AutoStoryScroll::Screen sample_game(const ImageViewRGB32& frame);
//  One brightness everywhere: a fade that is at its darkest (or, out of a
//  cave, at its brightest).
bool faded(const AutoStoryScroll::Screen& screen);

//  The text of the text box at the bottom (the battle's and the overworld's
//  are in the same place), in lower case. "bright": white letters (battle),
//  else dark ones.
std::string read_text_box(const ImageViewRGB32& frame, bool bright);
//  Dark letters on a light ground in a box of the GBA picture, in lower case.
std::string read_dark_text(const ImageViewRGB32& frame, const ImageFloatBox& box, bool one_line);
//  How many pixels of the box are that dark, as a part of it (0 to 1).
double dark_part(const ImageViewRGB32& frame, const ImageFloatBox& box);

//  A battle: its teal text box, or FIGHT / BAG / POKeMON / RUN.
bool battle_shown(const ImageViewRGB32& frame, StoryGame game = StoryGame::EMERALD);
//  A text box of the overworld: someone's words, a sign, or a call on the
//  PokeNav (its window has a green edge). Its lines are green in Emerald, blue
//  in Ruby and Sapphire, where nobody calls.
bool words_shown(const ImageViewRGB32& frame, StoryGame game = StoryGame::EMERALD);
//  Such a text box with YES / NO beside it.
bool question_shown(const ImageViewRGB32& frame, StoryGame game = StoryGame::EMERALD);
//  Wait until the words are complete, before a B that reads on where a
//  question to answer YES can follow: YES / NO opens a few frames after the
//  last letter, and a B that comes just then answers NO. True: they wait for
//  a button. False: it is a question, or the text box is gone.
bool words_wait(Story& story);
//  The start menu is open.
bool start_menu_shown(const ImageViewRGB32& frame, StoryGame game = StoryGame::EMERALD);
//  START opens the menu (it is closed again): the player can walk, no script
//  is running. In a scene START does nothing. (A menu that is open already is
//  one of a script: the POKeNAV's tutorial draws the same one.)
bool player_is_free(Story& story);
//  Answer that question, and see that it is gone.
void answer_question(Story& story, bool yes);

//  Wait until the picture stands still for a moment, "longest" at most, and
//  give it. False: it did not (the last picture is given all the same).
bool still_picture(Story& story, AutoStoryScroll::Screen& screen, Milliseconds longest);


}
}
}
#endif

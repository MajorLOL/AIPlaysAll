/*  PokemonSwSh AutoStory: what its steps play on
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The console (PokemonSwSh_AutoStoryConsoleBackend.h), or a made-up game in
 *  the tests.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryBackend_H
#define PokemonAutomation_PokemonSwSh_AutoStoryBackend_H

#include <stddef.h>
#include <stdint.h>
#include <array>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/Time.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "Pokemon/AutoStory/Engine/Pokemon_StoryBackend.h"
#include "Pokemon/AutoStory/Pokemon_StoryFailure.h"
#include "VideoGames/PokemonSwSh/Programs/Battles/PokemonSwSh_BattleScreens.h"
#include "PokemonSwSh_AutoStoryAreaBanner.h"
#include "PokemonSwSh_AutoStoryFighters.h"
#include "PokemonSwSh_AutoStoryGoal.h"
#include "PokemonSwSh_AutoStoryMotion.h"
#include "PokemonSwSh_AutoStoryPartyScreen.h"
#include "PokemonSwSh_AutoStoryPlaceNames.h"
#include "PokemonSwSh_AutoStoryScreens.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


//  None: it went well.
using StoryResult = std::optional<Pokemon::StoryFailure>;


//  A frame while the stick is held.
struct StoryWalkFrame{
    //  Milliseconds on any clock.
    double at_ms = 0;
    std::optional<GroundMotion> motion = std::nullopt;
    //  A battle menu, a fade or a dialog.
    bool left_overworld = false;
    std::optional<StoryAreaBanner> area = std::nullopt;
};


enum class StoryBattleStyle{
    //  A on the move that the plan names, turn after turn. Also for double
    //  battles.
    PRESS,
    //  The program reads the battle and chooses each move.
    CHOOSE,
};
//  How a battle is fought.
struct StoryBattlePlan{
    StoryBattleStyle style = StoryBattleStyle::PRESS;
    //  The move of the first turn, 0 to 3 down the list. The next turns use it
    //  too.
    size_t move = 2;
    //  On to the next move after a few turns with the same one: it can be a
    //  move that does nothing to this opponent. For a lead whose moves are not
    //  known.
    bool change_move = false;
    //  CHOOSE: Dynamax in the first turn that offers it, instead of at the end.
    bool dynamax_at_once = false;
    //  How often this checkpoint lost a battle before.
    size_t lost = 0;
};

//  How the last battle ended, from what showed after its last menu.
enum class StoryBattleEnd{
    NO_BATTLE,
    WON,
    LOST,
    //  It is over, and nothing said who won.
    UNCLEAR,
};


class SwShStoryBackend : public Pokemon::StoryBackend{
public:
    virtual void dpad(DpadPosition direction, Milliseconds hold, Milliseconds release) = 0;

    //  The picture once every input sent so far has been done. Can be empty.
    virtual VideoSnapshot read_frame() = 0;
    //  What a reader says of it.
    template <typename Type>
    Type look(Type (*reader)(const ImageViewRGB32& frame)){
        const VideoSnapshot frame = read_frame();
        return frame ? reader(frame) : Type{};
    }

    virtual StoryScreen read_screen() = 0;
    virtual StoryNewGameScreen read_new_game_screen() = 0;

    //  Holds the move stick, and lets it go as soon as "stop" returns true
    //  for a frame. Returns whether it did.
    virtual bool hold_stick(
        double degrees, Milliseconds duration,
        const std::function<bool(const StoryWalkFrame& frame)>& stop
    ) = 0;
    //  The same without the stick: does the picture move by itself? Without
    //  frames it only waits.
    virtual bool watch(Milliseconds duration, const std::function<bool(const StoryWalkFrame& frame)>&){
        wait(duration);
        return false;
    }

    //  Turns the camera: the right stick held to the right (1) or the left (-1).
    virtual void turn_camera(double x, Milliseconds hold, Milliseconds release) = 0;

    //  The move that the cursor is on in the list of moves of a battle, 0 to 3.
    virtual std::optional<size_t> read_move_slot() = 0;
    virtual std::optional<StoryAreaBanner> read_area_banner(){
        return look(read_story_area_banner);
    }
    //  The text of the banner, in English only. Slow (OCR). "": no banner stands
    //  still on the screen.
    virtual std::string read_area_name(){
        return "";
    }
    //  The language of the game. Only in English the program knows the names of
    //  the areas (area_on_banner()) and what the game says to a loser.
    virtual bool is_english() const{
        return true;
    }

    //  What a battle shows: its lists, its texts and the HP bars.
    virtual BattleView read_battle(){
        return {};
    }
    //  The PP and the words of the list of moves that shows. Slow (OCR).
    virtual BattleMoves read_moves(){
        return {};
    }
    //  Who fights, while the battle menu shows. Slow (OCR).
    virtual StoryFighters read_fighters(){
        return {};
    }
    //  The species on these rows of the list of the Pokemon. Slow (OCR).
    virtual std::array<std::string, BATTLE_PARTY> read_party_names(const std::vector<size_t>& rows){
        return {};
    }
    //  What the text box says, when it can be read. Slow (OCR).
    virtual std::string read_text_box(){
        return "";
    }
    //  The goal of the story, while the X menu is open.
    virtual StoryGoal read_goal(){
        return look(read_story_goal);
    }
    //  The level of the first of the party, while its list is open. Slow (OCR).
    virtual std::optional<size_t> read_lead_level(){
        return look(read_story_lead_level);
    }

    //  Where the player is, while the save screen asks its question, and the
    //  places that the Town Map names. Only in English. Slow (OCR).
    virtual std::string read_save_place(){
        return look(read_story_save_place);
    }
    virtual std::vector<std::string> read_map_places(){
        return look(read_story_map_places);
    }

    //  Numbers that the program found out by trying, for the next time. On the
    //  console also after a restart of the program.
    virtual std::optional<int64_t> learned(const std::string& what){
        const auto iter = m_learned.find(what);
        return iter == m_learned.end() ? std::nullopt : std::optional<int64_t>(iter->second);
    }
    virtual void learn(const std::string& what, int64_t value){
        m_learned[what] = value;
    }

    //  The party, while its screen is open. "with_text": also the levels and the
    //  names, which is slow (OCR).
    virtual StoryParty read_party(bool with_text){
        (void)with_text;
        return {};
    }

    virtual WallClock now() = 0;
    //  A timeout fitted to the hardware (AIPlaysAll_WaitTimes.h).
    virtual Milliseconds fitted_timeout(Milliseconds timeout){
        return timeout;
    }


    //  Presses as the menus of the game take them.
    void tap(Button button, Milliseconds release){
        press(button, Milliseconds(80), release);
    }
    void tap(DpadPosition direction, Milliseconds release){
        dpad(direction, Milliseconds(80), release);
    }
    //  Whether "check" held for a screen within the time. At least one look.
    bool wait_for_screen(Milliseconds timeout, const std::function<bool(const StoryScreen& screen)>& check){
        return wait_for(timeout, [&]{ return check(read_screen()); });
    }
    bool wait_for(Milliseconds timeout, const std::function<bool()>& check){
        const WallClock deadline = now() + fitted_timeout(timeout);
        while (!check()){
            if (now() >= deadline){
                return false;
            }
            wait(Milliseconds(250));
        }
        return true;
    }

    //  For the battles from here on. Each checkpoint starts with its own.
    StoryBattlePlan battle_plan = {};
    //  How the last battle of the last mash_story() ended.
    StoryBattleEnd battle_end = StoryBattleEnd::NO_BATTLE;
    //  Whether the last battle that was fought since the checkpoint started can have
    //  been lost. This also holds when a step without a battle came after it.
    bool maybe_lost = false;
    //  How often a battle of each checkpoint was lost in this run, by its id. The
    //  next try fights in another way.
    std::map<std::string, size_t> battles_lost = {};
    //  Battles in a row that the program which chooses the moves could not read, since
    //  the checkpoint started. After two it does not wait for the next one.
    size_t unread_battles = 0;
    //  Since this was last set to false the game refused a move, because it has no
    //  PP left, or the attacks were about out of PP.
    bool move_refused = false;
    //  The goal of the story that the last note_goal step saw.
    StoryGoal noted_goal = {};
    //  The last search that ended at a door since the checkpoint started, by its id,
    //  and the hints that it had (remember_wrong_story_door()). Empty again as soon as
    //  something shows that the player is in the right place.
    struct Door{
        std::string id;
        std::string hints;
        //  Of a ladder: the way the player climbed it, clockwise from up on the screen.
        std::optional<double> climbed = {};
        //  The ladder that led to where that search started.
        std::shared_ptr<const Door> before = {};
    };
    Door last_door = {};
    //  Steps of the checkpoint that ended at a door since it was empty.
    size_t unsure_doors = 0;
    //  How often get_on_story_bike() had to guess.
    size_t bike_guesses = 0;

    //  What the walks without a route learned
    //  (PokemonSwSh_AutoStoryLearnedWays.h). The console keeps it in a file, so
    //  that it is there in the next run of the program.
    virtual std::string load_learned_ways(){
        return m_learned_ways;
    }
    virtual void save_learned_ways(const std::string& text){
        m_learned_ways = text;
    }

    //  The last flight to one of several taxi places of a town, in the checkpoint that
    //  started last. "last_taxi_bad": that place was not good for what came after it,
    //  so the next flight goes to another one, also in the next checkpoint.
    std::string last_checkpoint = {};
    std::string last_taxi = {};
    WallClock last_taxi_at = WallClock::min();
    bool last_taxi_bad = false;

private:
    std::string m_learned_ways;
    std::map<std::string, int64_t> m_learned;
};



}
}
}
#endif

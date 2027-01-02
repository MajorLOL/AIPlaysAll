/*  PokemonSwSh AutoStory: the steps on a Switch
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryConsoleBackend_H
#define PokemonAutomation_PokemonSwSh_AutoStoryConsoleBackend_H

#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/Inference/NintendoSwitch_HomeMenuDetector.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "PokemonSwSh_AutoStoryBackend.h"
#include "PokemonSwSh_AutoStoryNewGame.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


class SwShConsoleBackend : public SwShStoryBackend{
public:
    //  "language": the game's own.
    SwShConsoleBackend(ConsoleHandle& console, ProControllerContext& context, Language language = Language::English);

    virtual void press(Button button, Milliseconds hold, Milliseconds release) override;
    virtual void dpad(DpadPosition direction, Milliseconds hold, Milliseconds release) override;
    virtual void stick(double degrees, Milliseconds duration, Milliseconds release, Pokemon::StoryPace pace) override;
    virtual void wait(Milliseconds duration) override;
    virtual ScreenObservation observe() override;

    virtual VideoSnapshot read_frame() override;
    //  Throws OperationFailedException when the HOME menu shows: every button
    //  would go to the console then.
    virtual StoryScreen read_screen() override;
    virtual StoryNewGameScreen read_new_game_screen() override;
    virtual bool hold_stick(
        double degrees, Milliseconds duration,
        const std::function<bool(const StoryWalkFrame& frame)>& stop
    ) override;
    virtual bool watch(Milliseconds duration, const std::function<bool(const StoryWalkFrame& frame)>& stop) override;
    virtual void turn_camera(double x, Milliseconds hold, Milliseconds release) override;

    virtual std::optional<size_t> read_move_slot() override;
    virtual BattleView read_battle() override;
    virtual BattleMoves read_moves() override;
    virtual StoryFighters read_fighters() override;
    virtual std::array<std::string, BATTLE_PARTY> read_party_names(const std::vector<size_t>& rows) override;
    virtual std::string read_text_box() override;
    virtual StoryGoal read_goal() override;
    virtual std::string read_area_name() override;
    virtual StoryParty read_party(bool with_text) override;
    virtual bool is_english() const override{
        return m_language == Language::English;
    }

    //  A file in the settings folder.
    virtual std::string load_learned_ways() override;
    virtual void save_learned_ways(const std::string& text) override;
    virtual std::optional<int64_t> learned(const std::string& what) override;
    virtual void learn(const std::string& what, int64_t value) override;

    virtual WallClock now() override;
    virtual Milliseconds fitted_timeout(Milliseconds timeout) override;

    virtual void log(std::string_view line) override;
    virtual void log_detail(std::string_view line) override;
    virtual CancellableScope& scope() override;

private:
    ConsoleHandle& m_console;
    ProControllerContext& m_context;
    const Language m_language;
    HomeMenuDetector m_home;
};


//  Whether the HOME menu shows. Wakes a dimmed screen with one B.
bool story_on_switch_home(ConsoleHandle& console, ProControllerContext& context);

//  From HOME, the game on the first tile. A game that runs is closed.
StoryResult make_story_new_game_on_console(
    ConsoleHandle& console, ProControllerContext& context,
    SwShStoryBackend& backend, const StoryNewGameChoices& choices
);

//  Closes the game and loads its save, up to the player who can walk.
StoryResult load_story_save(ConsoleHandle& console, ProControllerContext& context, SwShStoryBackend& backend);



}
}
}
#endif

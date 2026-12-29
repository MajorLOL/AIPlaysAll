/*  BDSP AutoStory - Launch
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <chrono>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/OCR/OCR_StringNormalization.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Inference/NintendoSwitch_HomeMenuDetector.h"
#include "NintendoSwitch/Inference/NintendoSwitch_HomeTileReader.h"
#include "Pokemon/AutoStory/Pokemon_StorySwitchPrompts.h"
#include "Detect/PokemonBDSP_AutoStoryScreenEvents.h"
#include "Detect/PokemonBDSP_AutoStoryTitleDetector.h"
#include "Utils/PokemonBDSP_AutoStoryLanguage.h"
#include "PokemonBDSP_AutoStoryLaunch.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace std::chrono_literals;
using Pokemon::StoryLaunchPolicy;
using Pokemon::StoryLaunchPrompt;


namespace{

//  The names HOME shows above the game's tile, without the "Pokemon" that
//  they all start with. HOME writes them in the console's language, which
//  need not be the game's. Either version of the game.
constexpr std::string_view LATIN_TILES[] = {
    "Brilliant Diamond", "Shining Pearl",
    "Diamant Étincelant", "Perle Scintillante",
    "Strahlender Diamant", "Leuchtende Perle",
    "Diamante Lucente", "Perla Splendente",
    "Diamante Brillante", "Perla Reluciente",
};
struct OtherTiles{
    Language language;
    std::string_view diamond;
    std::string_view pearl;
};
constexpr OtherTiles OTHER_TILES[] = {
    {Language::Japanese, "ブリリアントダイヤモンド", "シャイニングパール"},
    {Language::Korean, "브릴리언트 다이아몬드", "샤이닝 펄"},
    {Language::ChineseSimplified, "晶灿钻石", "明亮珍珠"},
    {Language::ChineseTraditional, "晶燦鑽石", "明亮珍珠"},
};

bool tile_text_has(const std::string& read, std::string_view name){
    const std::u32string wanted = OCR::normalize_utf32(std::string(name));
    return !wanted.empty() && OCR::normalize_utf32(read).find(wanted) != std::u32string::npos;
}

//  Whether the selected tile of HOME is this game. The names in our letters
//  are all read at once; the others only when the game is played in one of
//  those languages.
bool home_tile_is_bdsp(const ScreenObservation& look){
    if (!look.frame || !*look.frame){
        return false;
    }
    const ImageViewRGB32 screen = *look.frame->frame;
    const std::optional<std::string> read = read_selected_home_tile_name(Language::English, screen);
    if (!read){
        return false;
    }
    for (std::string_view name : LATIN_TILES){
        if (tile_text_has(*read, name)){
            return true;
        }
    }
    for (const OtherTiles& tiles : OTHER_TILES){
        if (tiles.language != story_language()){
            continue;
        }
        const std::optional<std::string> own = read_selected_home_tile_name(tiles.language, screen);
        return own && (tile_text_has(*own, tiles.diamond) || tile_text_has(*own, tiles.pearl));
    }
    return false;
}

constexpr std::string_view NO_LAUNCH_WALK = "a launch never walks";


//  The console, for the launch alone: presses, and looks that read HOME,
//  the boot's black, BDSP's screen events and its title (the Switch's
//  prompts read the look's frame themselves).
//  code-health: allow public_methods -- the StoryBackend interface; nothing to split
class BdspLaunchBackend : public Pokemon::StoryBackend{
public:
    BdspLaunchBackend(ConsoleHandle& console, ProControllerContext& context)
        : m_console(console)
        , m_context(context)
        , m_home(console, COLOR_RED)
        , m_black(COLOR_BLUE, {0.2, 0.2, 0.6, 0.6})
        , m_observer(BattleCue::WILD_MENU, "")
    {}

    virtual void press(Button button, Milliseconds hold, Milliseconds release) override{
        pbf_press_button(m_context, button, hold, release);
    }
    virtual void stick(double, Milliseconds, Milliseconds, Pokemon::StoryPace) override{
        throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, std::string(NO_LAUNCH_WALK));
    }
    virtual void wait(Milliseconds duration) override{
        m_context.wait_for(duration);
    }
    virtual ScreenObservation observe() override;
    virtual void log(std::string_view line) override{
        m_console.log(std::string(line), COLOR_BLUE);
    }
    virtual CancellableScope& scope() override{
        return m_context;
    }

private:
    ConsoleHandle& m_console;
    ProControllerContext& m_context;
    HomeMenuDetector m_home;
    //  The boot's and the load's black, as gamemenu_to_ingame() reads it.
    BlackScreenDetector m_black;
    BdspScreenObserver m_observer;
};

ScreenObservation BdspLaunchBackend::observe(){
    m_context.wait_for_all_requests();
    VideoSnapshot frame = m_console.video().snapshot();
    ScreenObservation look;
    if (frame && m_black.detect(*frame.frame)){
        //  The game booting or loading: never HOME, whose dark theme is
        //  dark too.
        look.events.set(ScreenEvent::FADE_BLACK, true);
    }else if (frame && m_home.detect(*frame.frame)){
        //  Alone: BDSP's detectors may read HOME's plain screen as quiet.
        look.events.set(ScreenEvent::SWITCH_HOME_MENU, true);
    }else if (frame){
        look.events = m_observer.observe(frame, current_time());
        if (title_screen_shown(*frame.frame)){
            look.readings[std::string(TITLE_READING)] = 1;
        }
    }else{
        //  No frame: nothing to read, so not a quiet title either.
        look.events.set(ScreenEvent::FADE_BLACK, true);
    }
    look.when = current_time();
    look.frame = std::move(frame);
    return look;
}

} // namespace


StoryLaunchPolicy bdsp_launch_policy(std::vector<StoryLaunchPrompt> switch_prompts){
    StoryLaunchPolicy policy;
    policy.game = "bdsp";
    policy.tile_selected = home_tile_is_bdsp;
    policy.title = [](const ScreenObservation& look){
        return look.readings.contains(TITLE_READING);
    };
    //  Before the launch, a title on screen is left with HOME and the game
    //  closed, as any screen of a game in play.
    policy.title_after_launch = true;
    policy.overworld_after_load = true;
    policy.title_press = {.button = BUTTON_ZL, .hold = 160ms, .release = 1000ms};
    policy.prompts = std::move(switch_prompts);
    //  The title takes ZL through the boot's logos too, a second apart,
    //  and through the frames of the load before the overworld shows.
    policy.presses_per_screen = 20;
    return policy;
}

std::optional<Pokemon::StoryFailure> launch_bdsp_save(ConsoleHandle& console, ProControllerContext& context){
    BdspLaunchBackend backend(console, context);
    const StoryLaunchPolicy policy = bdsp_launch_policy(Pokemon::switch_launch_prompts(console));
    const Pokemon::StoryLaunchRequest request{
        .save = Pokemon::StoryLaunchRequest::Save::LATEST,
        .running = Pokemon::StoryLaunchRequest::Running::RESTART,
    };
    return Pokemon::launch_story_game(backend, policy, request);
}



} // namespace PokemonBDSP
} // namespace NintendoSwitch
} // namespace PokemonAutomation

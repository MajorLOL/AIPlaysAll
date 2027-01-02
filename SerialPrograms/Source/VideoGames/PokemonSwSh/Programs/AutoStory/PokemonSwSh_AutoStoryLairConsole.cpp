/*  PokemonSwSh AutoStory: a Dynamax Adventure on a Switch
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <format>
#include <memory>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Notifications/EventNotificationOption.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Images/SolidColorTest.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "VideoGames/PokemonSwSh/MaxLair/Framework/PokemonSwSh_MaxLair_CatchScreenTracker.h"
#include "VideoGames/PokemonSwSh/MaxLair/Framework/PokemonSwSh_MaxLair_StateMachine.h"
#include "VideoGames/PokemonSwSh/MaxLair/Inference/PokemonSwSh_MaxLair_Detect_PokemonReader.h"
#include "VideoGames/PokemonSwSh/MaxLair/Program/PokemonSwSh_MaxLair_Run_CaughtScreen.h"
#include "VideoGames/PokemonSwSh/MaxLair/Program/PokemonSwSh_MaxLair_Run_EnterLobby.h"
#include "PokemonSwSh_AutoStoryLairConsole.h"
#include "PokemonSwSh_AutoStoryMenus.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;
using namespace MaxLairInternal;
using Pokemon::StoryFailure;


namespace{


const char* const BALL = "poke-ball";

//  Without the options of the Max Lair programs: only the language.
class LairConsoleFactory : public ConsoleSpecificOptionsFactory{
public:
    virtual std::unique_ptr<ConsoleSpecificOptions> make(
        std::string label, const LanguageSet& languages, bool is_host
    ) const override{
        return std::make_unique<ConsoleSpecificOptions>(std::move(label), languages, is_host);
    }
};

class LairDecider : public EndBattleDecider{
public:
    LairDecider(const StoryLairPick& pick)
        : m_pick(pick)
    {}
    virtual std::string normal_ball(size_t) const override{
        m_throws++;
        return BALL;
    }
    virtual std::string pokemon_ball(const std::set<std::string>&) const override{
        return "";
    }
    virtual std::string boss_ball(size_t, const std::string&) const override{
        return BALL;
    }
    virtual CaughtScreenAction end_adventure_action(size_t, const std::string&, const PathStats&, bool, bool) const override{
        return CaughtScreenAction::TAKE_NON_BOSS_SHINY_AND_CONTINUE;
    }
    virtual bool wants_to_catch(
        const std::vector<std::set<std::string>>& caught, const std::set<std::string>& opponent, bool boss
    ) const override{
        const bool has_ball = !m_balls || m_balls->unknown || m_balls->quantity > 0;
        return has_ball && worth_a_story_ball(m_pick, caught, opponent, boss);
    }

    //  The balls that are left, which the game shows at each throw.
    void set_balls(const ReadableQuantity999& balls){
        m_balls = &balls;
    }
    size_t throws() const{
        return m_throws;
    }

private:
    const StoryLairPick& m_pick;
    const ReadableQuantity999* m_balls = nullptr;
    mutable size_t m_throws = 0;
};

std::string name_of(const StoryLairSpecies& species){
    std::string ret;
    for (const std::string& name : species){
        ret += (ret.empty() ? "" : " or ") + name;
    }
    return ret.empty() ? "a Pokemon that could not be read" : ret;
}


class LairOnConsole{
public:
    LairOnConsole(ProgramEnvironment& env, ConsoleHandle& console, ProControllerContext& context, Language language)
        : m_env(env)
        , m_console(console)
        , m_context(context)
        , m_options(LairConsoleFactory())
    {
        m_options.PLAYERS[0]->language.set(language);
        m_options.set_active_consoles(1);
        //  The ore is for nothing else in the story.
        m_ore_limits.pay_always = true;
    }

    StoryResult play(SwShStoryBackend& backend, const StoryLairPick& pick, bool& took){
        if (pick.first){
            m_balls.reset();
        }
        if (m_balls == 0){
            //  Back to the save: it can have more, and the number can be misread.
            return StoryFailure{
                .code = "lair_no_balls",
                .detail = "there is no Poke Ball left for the Max Lair: buy some, and come back to the scientist",
            };
        }
        LairDecider decider(pick);
        AdventureRuntime runtime(
            m_console, m_options, decider, m_ore_limits, m_hosting,
            EventNotificationOption_NOOP(), EventNotificationOption_NOOP(), m_stats
        );
        decider.set_balls(runtime.consoles[0].normal_balls);
        StoryResult failure;
        try{
            failure = play(backend, pick, decider, runtime, took);
        }catch (OperationFailedException& e){
            failure = StoryFailure{.code = "lair_error", .detail = e.message()};
        }catch (UserSetupError&){
            //  A few names in the first minutes of one adventure are enough for this,
            //  so it does not have to be the language.
            failure = StoryFailure{
                .code = "lair_error",
                .detail = "too many names of Pokemon could not be read. Is the Game Language the one of the game?"
            };
        }
        m_broke_off = failure ? failure->detail : std::string();
        const ReadableQuantity999& balls = runtime.consoles[0].normal_balls;
        if (!failure && !balls.unknown){
            m_balls = balls.quantity;
            //  For three Pokemon.
            constexpr size_t BALLS_FOR_KABU = 12;
            backend.log(std::format(
                "Max Lair: {} Poke Balls left.{}", *m_balls,
                *m_balls < BALLS_FOR_KABU ? " Kabu's Gym mission (06.11) needs about 12: buy some before that." : ""
            ));
        }
        return failure;
    }

private:
    StoryResult play(
        SwShStoryBackend& backend, const StoryLairPick& pick, const LairDecider& decider,
        AdventureRuntime& runtime, bool& took
    ){
        //  The game saves here, so what goes wrong later comes back to here.
        std::shared_ptr<const ImageRGB32> entrance;
        OreKeeper& ore = runtime.consoles[0].ore;
        try{
            entrance = enter_lobby(
                m_env.program_info(), m_console, m_context,
                /*boss_slot=*/0, /*connect_to_internet=*/false, ore, /*save_entrance=*/false
            );
        }catch (OperationFailedException&){
            //  She asked again after the program had paid.
            const ReadableQuantity999& left = ore.last_seen();
            if (left.unknown || left.quantity >= MAX_ORE_FEE){
                throw;
            }
            //  It is the price of leaving too many adventures early. The first one is
            //  3 ore. With that much it can also be that she did not get the answer.
            constexpr uint16_t LEAST_ORE_FEE = 3;
            return StoryFailure{
                .code = "lair_no_ore",
                .detail = std::format(
                    "the scientist asked for Dynite Ore again, so the {} that there is may not be enough. She wants it because the "
                    "last adventures broke off{}. Get some more, or play an adventure to its end yourself, and come back to her",
                    left.quantity, m_broke_off.empty() ? "" : " (" + m_broke_off + ")"
                ),
                .repeats = left.quantity < LEAST_ORE_FEE,
            };
        }
        if (!entrance || !*entrance){
            return StoryFailure{.code = "lair_no_lobby", .detail = "the scientist did not open a Dynamax Adventure"};
        }
        GlobalStateTracker tracker(m_context, 1);
        tracker[0].boss = read_boss_sprite(m_console);

        //  "Don't invite others".
        pbf_press_dpad(m_context, DPAD_DOWN, 80ms, 400ms);
        pbf_press_button(m_context, BUTTON_A, 80ms, 1000ms);
        m_context.wait_for_all_requests();

        runtime.caught_screen = [&](ProControllerContext&, GlobalStateTracker&){
            took = on_caught_screen(backend, pick, runtime, tracker[0].caught, *entrance);
            return StateMachineAction::DONE_WITH_ADVENTURE;
        };

        //  The longest that three won battles, a boss and the ways between them take.
        constexpr std::chrono::minutes AT_MOST(120);
        //  Texts that the Max Lair programs do not know, such as the ones of the first
        //  adventure of a game, and how long a scene can go on without one.
        size_t texts_left = 12;
        constexpr Milliseconds UP_TO_A_TEXT = 1min;
        const WallClock deadline = current_time() + AT_MOST;
        while (current_time() < deadline){
            StateMachineAction action = StateMachineAction::RESET_RECOVER;
            std::string problem = "the program did not know the screen";
            const size_t throws = decider.throws();
            try{
                action = run_state_iteration(
                    runtime, 0, m_env, m_console, m_context, /*save_path=*/false,
                    tracker, runtime.actions, *entrance
                );
            }catch (OperationFailedException& e){
                if (decider.throws() != throws){
                    //  Another try can help: maybe it only misread the balls.
                    return StoryFailure{
                        .code = "lair_no_balls",
                        .detail = "no Poke Ball was found to throw in the Max Lair. If there is none left, buy some and come back to the scientist",
                    };
                }
                problem = e.message();
            }
            switch (action){
            case StateMachineAction::KEEP_GOING:
                continue;
            case StateMachineAction::DONE_WITH_ADVENTURE:
            case StateMachineAction::STOP_PROGRAM:
                //  Up to the player who can walk: after the first adventure of a game
                //  there is more to hear.
                return mash_story(backend, StoryMash{.with_b = true, .timeout = SCENES});
            case StateMachineAction::RESET_RECOVER:
                break;
            }
            if (texts_left == 0 || !backend.wait_for(UP_TO_A_TEXT, [&]{ return text_or_overworld(backend); })){
                return StoryFailure{.code = "lair_stuck", .detail = "stuck in the Dynamax Adventure: " + problem};
            }
            texts_left--;
            if (get_past_text(backend)){
                return mash_story(backend, StoryMash{.with_b = true, .timeout = SCENES});
            }
        }
        return StoryFailure{.code = "lair_timeout", .detail = "the Dynamax Adventure did not end"};
    }

    static bool text_or_overworld(SwShStoryBackend& backend){
        const StoryScreen screen = backend.read_screen();
        return screen.dialog != StoryDialog::NONE || screen.y_comm;
    }
    //  Returns whether the adventure is over: the player can walk.
    bool get_past_text(SwShStoryBackend& backend){
        backend.log("Max Lair: a text that the program does not know. Going on.");
        const WallClock deadline = backend.now() + 2min;
        for (size_t quiet = 0; quiet < 4 && backend.now() < deadline;){
            const StoryScreen screen = backend.read_screen();
            if (screen.y_comm){
                return true;
            }
            if (screen.dialog_or_fade()){
                backend.tap(BUTTON_B, 500ms);
                quiet = 0;
            }else{
                backend.wait(500ms);
                quiet++;
            }
        }
        return false;
    }

    //  Takes one along or none, and goes on until the player can walk. Returns
    //  whether it took one.
    bool on_caught_screen(
        SwShStoryBackend& backend, const StoryLairPick& pick, AdventureRuntime& runtime,
        const std::vector<StoryLairSpecies>& caught, const ImageViewRGB32& entrance
    ){
        backend.wait(1s);
        size_t total = CaughtPokemonScreen(m_console, m_context).total();
        //  The rows can still come in.
        for (size_t looks = 0; looks < 6 && total != caught.size(); looks++){
            backend.wait(500ms);
            total = CaughtPokemonScreen(m_console, m_context).total();
        }
        std::optional<size_t> row = choose_story_lair_catch(pick, caught, total);
        if (row && !go_to_row(backend, *row, total)){
            backend.log("Max Lair: the cursor does not get to the Pokemon. Leaving without one.");
            row.reset();
        }
        if (row){
            backend.log(std::format(
                "Max Lair: taking number {}, {}.", *row + 1,
                caught.size() == total ? name_of(caught[*row]) : std::string("the last one before the boss")
            ));
        }else{
            backend.log("Max Lair: none of these is good enough. Leaving without one.");
            pbf_press_dpad(m_context, DPAD_DOWN, 80ms, 400ms);
            pbf_press_button(m_context, BUTTON_B, 80ms, 1000ms);
            pbf_press_button(m_context, BUTTON_A, 80ms, 920ms);
        }
        //  Yes to all questions, up to the scientist. The first adventure of a game
        //  has a scene behind it that is longer than this waits. The masher that
        //  comes next goes on with that.
        if (process_entrance(runtime, m_console, m_context, entrance) == StateMachineAction::RESET_RECOVER){
            backend.log("Max Lair: this takes longer than usual.");
        }
        return row.has_value();
    }

    //  The cursor starts on the first one.
    bool go_to_row(SwShStoryBackend& backend, size_t row, size_t total){
        size_t cursor = 0;
        for (size_t presses = 0; presses < 2 * total + 2; presses++){
            m_context.wait_for_all_requests();
            const VideoSnapshot screen = m_console.video().snapshot();
            cursor = (screen ? read_lair_catch_cursor(screen, total) : std::nullopt).value_or(cursor);
            if (cursor == row){
                return true;
            }
            backend.tap(DPAD_DOWN, 1s);
            cursor = (cursor + 1) % total;
        }
        return false;
    }

    //  Of the scenes after an adventure.
    static constexpr Milliseconds SCENES = std::chrono::minutes(8);

    ProgramEnvironment& m_env;
    ConsoleHandle& m_console;
    ProControllerContext& m_context;

    Consoles m_options;
    OreLimits m_ore_limits;
    HostingSettings m_hosting;
    Stats m_stats;
    //  Poke Balls. None: the game has not shown it yet.
    std::optional<size_t> m_balls;
    //  What went wrong in the last adventure. Empty: nothing.
    std::string m_broke_off;
};


}   //  namespace


StoryLairAdventure story_lair_adventure_on_console(
    ProgramEnvironment& env, ConsoleHandle& console, ProControllerContext& context, Language language
){
    //  The options read the names of all Pokemon, so only once they are needed.
    std::shared_ptr<LairOnConsole> lair;
    return [&env, &console, &context, language, lair](
        SwShStoryBackend& backend, const StoryLairPick& pick, bool& took
    ) mutable -> StoryResult{
        if (!lair){
            lair = std::make_shared<LairOnConsole>(env, console, context, language);
        }
        return lair->play(backend, pick, took);
    };
}

std::optional<size_t> read_lair_catch_cursor(const ImageViewRGB32& screen, size_t total){
    for (size_t row = 0; row < std::min<size_t>(total, 4); row++){
        //  The same places as count_catches().
        const ImageFloatBox box(0.780, 0.400 + 0.133 * (double)row, 0.030, 0.030);
        if (is_black(image_stats(extract_box_reference(screen, box)))){
            return row;
        }
    }
    return std::nullopt;
}



}
}
}

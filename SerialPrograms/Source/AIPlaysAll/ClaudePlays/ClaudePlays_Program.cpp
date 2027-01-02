/*  AIPlaysAll AI Plays: the program
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <functional>
#include <string>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/Language.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Exceptions/UnexpectedBattleException.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Joycon/NintendoSwitch_Joycon.h"
#include "NintendoSwitch/Controllers/PABotBase2/NintendoSwitch_PABotBase2_WiredController.h"
#include "NintendoSwitch/Controllers/PABotBase2/NintendoSwitch_PABotBase2_ProController.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "Controllers/StandardHid/StandardHid_Keyboard.h"
#include "ControllerInput/Keyboard/KeyboardHidButtons.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "GameConsole/Framework/ConsoleSystemSession.h"
#include "PokemonBDSP/Programs/PokemonBDSP_GameNavigation.h"
#include "VideoGames/PokemonLA/Programs/PokemonLA_GameSave.h"
#include "VideoGames/PokemonLZA/Programs/PokemonLZA_BasicNavigation.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_SaveGame.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_MenuNavigation.h"
#include "ClaudePlays_AnyGame.h"
#include "ClaudePlays_Calibrate.h"
#include "ClaudePlays_Consoles.h"
#include "ClaudePlays_DualScreen.h"
#include "ClaudePlays_Emulator.h"
#include "ClaudePlays_Ending.h"
#include "ClaudePlays_Expert.h"
#include "ClaudePlays_External.h"
#include "ClaudePlays_GameCard.h"
#include "ClaudePlays_GameRules.h"
#include "ClaudePlays_KnownGames.h"
#include "ClaudePlays_Measure.h"
#include "ClaudePlays_Orders.h"
#include "ClaudePlays_Program.h"
#include "ClaudePlays_Sees.h"
#include "ClaudePlays_Takeover.h"
#include "AIPlaysAll/AIPlaysAll_ControllerRoute.h"
#include "AIPlaysAll/AIPlaysAll_Macro.h"
#include "AIPlaysAll/AIPlaysAll_TwitchStream.h"
#include "AIPlaysAll/AIPlaysAll_VirtualPad.h"
#include "AIPlaysAll/AIPlaysAll_VirtualPadSetup.h"
#include "AIPlaysAll/AIPlaysAll_WindowVideo.h"
#include "AIPlaysAll/AIPlaysAll_SplatoonPost.h"
#include "AIPlaysAll/AIPlaysAll_SplatoonRaiders.h"
#include "AIPlaysAll/AIPlaysAll_BattleNetwork5.h"
#include "AIPlaysAll/AIPlaysAll_StarForce.h"
#include "AIPlaysAll/AIPlaysAll_AnimalCrossing.h"
#include "AIPlaysAll/AIPlaysAll_MonsterHunter.h"
#include "AIPlaysAll/AIPlaysAll_DragonQuestMonsters.h"
#include "AIPlaysAll/AIPlaysAll_PokemonOrre.h"
#include "AIPlaysAll/AIPlaysAll_PokemonSnap.h"
#include "AIPlaysAll/AIPlaysAll_PaperMario.h"
#include "AIPlaysAll/AIPlaysAll_ZeldaBotW.h"
#include "AIPlaysAll/AIPlaysAll_InazumaEleven.h"
#include "AIPlaysAll/AIPlaysAll_Gen2Shiny.h"
#include "AIPlaysAll/GameBoyStory/GameBoyStory_Program.h"
#include "AIPlaysAll/AIPlaysAll_Forza.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{

using namespace NintendoSwitch;



std::unique_ptr<PanelDescriptor> make_claude_plays(GameId game){
    return std::make_unique<GameProgram_Descriptor>(game);
}


namespace{

std::string description_of(const GameProfile& profile){
    if (profile.built_in_mgba){
        return
            "An AI plays " + profile.title + " in the emulator that is built into this program, toward a goal you "
            "write down. You only need the file of your own game: no console, no capture card and no board.";
    }
    if (profile.pad == PadKind::NINTENDO_DS){
        return
            "An AI plays your Nintendo DS game in your own emulator (melonDS, DeSmuME) toward a goal you write down: it "
            "looks at the emulator's window, presses the buttons on a virtual controller and touches the lower screen.";
    }
    //  (With a tool of their own, ClaudePlays_ScreenExperts.h.)
    if (profile.id == GameId::SUIKA_GAME){
        return
            "An AI plays Suika Game toward a goal you write down. The program brings the cloud to the place that the AI "
            "picks, drops the fruit and tells it what lies in the box. Experimental: it was never tried with the game itself.";
    }
    if (profile.id == GameId::BALATRO){
        return
            "An AI plays Balatro toward a goal you write down. The program works out for it what each hand scores with your "
            "jokers, and which cards are best to throw away. Experimental: it was never tried with the game itself.";
    }
    if (profile.id == GameId::SCARLET_VIOLET){
        return
            "An AI plays " + profile.title + " toward a goal you write down. It knows the menus, the battles and the order "
            "of the story, and has the program fight, catch, heal, fly and read on for it. Experimental: these tools were "
            "only tried with made-up screens.";
    }
    if (profile.id == GameId::LETS_GO){
        return
            "An AI plays " + profile.title + " toward a goal you write down. It knows the menus, how catching works and the "
            "order of the story, and the program holds back what cannot be undone. Experimental: it was never tried with the "
            "game itself.";
    }
    if (game_has_rules(profile.id)){
        return
            "An AI plays " + profile.title + " toward a goal you write down. It knows the menus, the battles and the order "
            "of the story, and leaves what takes many presses to the program's own routines. Experimental: these tools were "
            "only tried with pictures and made-up screens.";
    }
    return
        "An AI plays " + profile.title + " toward a goal you write down, through the AI Assistant or an AI program of your own (such as"
        " Claude Code or Codex): it looks at the screen, has the text on it read, and "
        "works the controller.";
}

}


GameProgram_Descriptor::GameProgram_Descriptor(GameId game)
    : SingleSwitchProgramDescriptor(
        game_profile(game).identifier,
        game_profile(game).category, "AI Plays",
        "",
        description_of(game_profile(game)),
        PanelQualityStanding::EXPERIMENTAL,
        game_profile(game).pad == PadKind::RIGHT_JOYCON || game_profile(game).pad == PadKind::IPHONE_KEYBOARD
            ? ProgramControllerClass::SpecializedController
            : ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        //  The keyboard works the controller while Claude plays: the user
        //  takes over with it (ClaudePlays_Takeover.h).
        AllowCommandsWhenRunning::ENABLE_COMMANDS,
        {
            //  Multi-line OCR (the text on the screen).
            "PaddleOCRDetection",
        }
    )
    , m_game(game)
{}

struct GameProgram_Descriptor::Stats : public StatsTracker{
    Stats()
        : actions(m_stats["Actions"])
        , requests(m_stats["Requests to the AI"])
        , tokens(m_stats["Tokens"])
    {
        m_display_order.emplace_back("Actions");
        m_display_order.emplace_back("Requests to the AI");
        m_display_order.emplace_back("Tokens");
        //  What it was called before, in the statistics that are saved.
        m_aliases["Requests to Claude"] = "Requests to the AI";
    }

    std::atomic<uint64_t>& actions;
    std::atomic<uint64_t>& requests;
    std::atomic<uint64_t>& tokens;
};

std::unique_ptr<StatsTracker> GameProgram_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> GameProgram_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession& system
) const{
    return std::make_unique<GameProgram>(m_game, system);
}



namespace{


//  The buttons by the names Claude uses.
bool button_of(const std::string& name, Button& button){
    struct Entry{
        const char* name;
        Button button;
    };
    static const Entry ENTRIES[] = {
        {"A",       BUTTON_A},
        {"B",       BUTTON_B},
        {"X",       BUTTON_X},
        {"Y",       BUTTON_Y},
        {"L",       BUTTON_L},
        {"R",       BUTTON_R},
        {"ZL",      BUTTON_ZL},
        {"ZR",      BUTTON_ZR},
        {"PLUS",    BUTTON_PLUS},
        {"MINUS",   BUTTON_MINUS},
        {"LSTICK",  BUTTON_LCLICK},
        {"RSTICK",  BUTTON_RCLICK},
        //  Of a right Joy-Con.
        {"STICK",   BUTTON_RCLICK},
        //  Of a Game Boy, in the mGBA built into the program.
        {"START",   BUTTON_PLUS},
        {"SELECT",  BUTTON_MINUS},
        {"HOME",    BUTTON_HOME},
    };
    for (const Entry& entry : ENTRIES){
        if (name == entry.name){
            button = entry.button;
            return true;
        }
    }
    return false;
}

//  The d-pad, from the directions that are held.
DpadPosition dpad_of(bool up, bool down, bool left, bool right){
    if (up && right){
        return DPAD_UP_RIGHT;
    }
    if (up && left){
        return DPAD_UP_LEFT;
    }
    if (down && right){
        return DPAD_DOWN_RIGHT;
    }
    if (down && left){
        return DPAD_DOWN_LEFT;
    }
    if (up){
        return DPAD_UP;
    }
    if (down){
        return DPAD_DOWN;
    }
    if (left){
        return DPAD_LEFT;
    }
    if (right){
        return DPAD_RIGHT;
    }
    return DPAD_NONE;
}

std::string read_picture(const ImageViewRGB32& picture, Language language){
    //  Every line of text in the picture, from the top.
    return OCR::ocr_read(language, picture, OCR::PageSegMode::AUTO);
}


//  The context a console's commands go to: the session's, or while an
//  action of Claude's runs, a child of it that the player stops by taking
//  the controller (ClaudePlays_Takeover.h). Stopping it lets go of what it
//  held, and frees the controller for the keyboard at once, even in the
//  middle of a long hold.
template <typename ContextType>
class InterruptibleContext{
public:
    InterruptibleContext(ContextType& session, Takeover* takeover)
        : m_session(session)
        , m_now(&session)
        , m_takeover(takeover)
    {}

    ContextType& now(){
        return *m_now;
    }

    //  PlayConsole::interruptible().
    bool run(const std::function<void()>& action){
        if (m_takeover == nullptr){
            action();
            return true;
        }
        ContextType child(m_session, m_session.controller());
        if (!m_takeover->start_action([&child]{ child.cancel_now(); })){
            return false;
        }
        //  Before the child goes: the player's key must not stop it then.
        struct Back{
            InterruptibleContext& self;
            ~Back(){
                self.m_takeover->end_action();
                self.m_now = &self.m_session;
            }
        } back{*this};
        m_now = &child;
        try{
            action();
            child.wait_for_all_requests();
        }catch (OperationCancelledException&){
            //  The program was stopped: as always.
            m_session.throw_if_cancelled();
            return false;
        }
        return true;
    }

private:
    ContextType& m_session;
    ContextType* m_now;
    Takeover* const m_takeover;
};


//  The picture of the capture card for PlayConsole::screen(). "is_new": the
//  card does not stand still (PlayConsole::picture_is_new()).
bool show_picture(VideoFeed& video, const std::function<void(const ImageViewRGB32&)>& use, bool& is_new){
    const VideoSnapshot snapshot = video.snapshot();
    is_new = snapshot && is_recent(snapshot.timestamp);
    if (!snapshot){
        return false;
    }
    use(*snapshot.frame);
    return true;
}


//  PlayConsole::why_not() of the consoles whose games have rules
//  (ClaudePlays_GameRules.h).
std::string why_not_pressed(
    SingleSwitchProgramEnvironment& env, GameId game, const GameRules& rules, Language language, const std::string& button
){
    const VideoSnapshot snapshot = env.console.video().snapshot();
    std::string why;
    if (!snapshot){
        why = "the program has no picture of the screen to check it by";
    }else if (!game_asks_nothing(game, snapshot)){
        why = game_rule_refusal(
            game, rules, read_picture(snapshot, language), language, game_shows_main_menu(game, snapshot)
        );
    }
    if (!why.empty()){
        env.log("AI Plays: a press of " + button + " refused: " + why, COLOR_ORANGE);
        env.console.overlay().add_log("Not allowed: " + one_line(why, 90), COLOR_ORANGE);
    }
    return why;
}


//  The console with a Pro Controller.
class ProConsole : public PlayConsole{
public:
    ProConsole(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context, GameId game, Language language, Takeover* takeover,
        GameRules rules = GameRules()
    )
        : m_env(env)
        , m_context(context, takeover)
        , m_emulator(EmulatorSide::of(context.controller()))
        , m_takeover(takeover)
        , m_game(game)
        , m_language(language)
        , m_rules(rules)
    {}

    virtual const PadLayout& layout() const override{
        //  (A Game Boy's or a Game Boy Advance's, where the built-in mGBA takes
        //  this controller.)
        return pad_layout(pad_that_runs(game_profile(m_game)));
    }
    virtual void hold(const PadInput& input, std::chrono::milliseconds duration) override{
        Button buttons = BUTTON_NONE;
        bool up = false;
        bool down = false;
        bool left = false;
        bool right = false;
        for (const std::string& name : input.buttons){
            Button button = BUTTON_NONE;
            if (button_of(name, button)){
                buttons |= button;
            }else if (name == "UP"){
                up = true;
            }else if (name == "DOWN"){
                down = true;
            }else if (name == "LEFT"){
                left = true;
            }else if (name == "RIGHT"){
                right = true;
            }
        }
        pbf_controller_state(
            m_context.now(), buttons, dpad_of(up, down, left, right),
            JoystickPosition(input.stick_x, input.stick_y),
            JoystickPosition(input.stick2_x, input.stick2_y),
            duration
        );
    }
    virtual void mash(const std::string& name, std::chrono::milliseconds duration) override{
        Button button = BUTTON_NONE;
        if (button_of(name, button)){
            pbf_mash_button(m_context.now(), button, duration);
        }
    }
    virtual void wait(std::chrono::milliseconds duration) override{
        pbf_wait(m_context.now(), duration);
    }
    virtual bool screen(const std::function<void(const ImageViewRGB32&)>& use) override{
        m_context.now().wait_for_all_requests();
        const std::chrono::milliseconds picture_in =
            m_emulator ? m_emulator->picture_in() : std::chrono::milliseconds(0);
        if (picture_in.count() > 0){
            m_context.now().wait_for(picture_in);
        }
        const bool shown = show_picture(m_env.console.video(), use, m_new_picture);
        if (shown && m_emulator && m_emulator->is_standing_still()){
            //  As old as the pause, and yet the game as it is now.
            m_new_picture = true;
        }
        return shown;
    }
    virtual bool picture_is_new() const override{
        return m_new_picture;
    }
    virtual void let_pass(std::chrono::milliseconds duration) override{
        m_context.now().wait_for(duration);
    }
    virtual bool screen_now(const std::function<void(const ImageViewRGB32&)>& use) override{
        VideoSnapshot snapshot = m_env.console.video().snapshot();
        if (!snapshot){
            return false;
        }
        const ImageViewRGB32& frame = *snapshot.frame;
        use(frame);
        return true;
    }
    virtual std::string read_text(const ImageViewRGB32& picture) override{
        return read_picture(picture, m_language);
    }
    virtual std::string sees(const ImageViewRGB32& picture) override{
        return game_sees(m_game, picture);
    }

    //  What only an emulator can.
    virtual GameBus* bus() override{
        return m_emulator ? &m_emulator->bus() : nullptr;
    }
    virtual bool stand_still() override{
        //  (Not under the hands of the player.)
        if (!m_emulator || player_has_it()){
            return false;
        }
        m_context.now().wait_for_all_requests();
        if (!m_emulator->stand_still()){
            return false;
        }
        if (player_has_it()){
            m_emulator->run_on();
            return false;
        }
        return true;
    }
    virtual void run_on() override{
        if (m_emulator){
            m_emulator->run_on();
        }
    }
    virtual bool can_go_back() const override{
        return m_emulator && m_emulator->can_go_back();
    }
    virtual bool keep_place(size_t slot) override{
        if (!m_emulator){
            return false;
        }
        m_context.now().wait_for_all_requests();
        return m_emulator->keep_place(slot);
    }
    virtual bool go_back(size_t slot) override{
        if (!m_emulator){
            return false;
        }
        m_context.now().wait_for_all_requests();
        return m_emulator->go_back(slot, [this]{
            pbf_wait(m_context.now(), std::chrono::milliseconds(50));
            m_context.now().wait_for_all_requests();
        });
    }

    virtual bool can_save() const override{
        return game_profile(m_game).save_routine;
    }
    virtual PlayResult save_game() override{
        PlayResult result;
        m_context.now().wait_for_all_requests();
        try{
            switch (m_game){
            case GameId::SWORD_SHIELD:
                PokemonSwSh::save_game(m_env.console, m_context.now());
                result.text = "The game is saved.";
                break;
            case GameId::BRILLIANT_DIAMOND_SHINING_PEARL:
                PokemonBDSP::save_game(m_env.console, m_context.now());
                result.text = "The routine opened the menu and saved the game.";
                break;
            case GameId::LEGENDS_ARCEUS:
                if (PokemonLA::save_game_from_overworld(m_env, m_env.console, m_context.now())){
                    result.text = "The game is saved.";
                }else{
                    result.is_error = true;
                    result.text =
                        "The game cannot be saved right now: the player is in the air, rolling or falling.";
                }
                break;
            case GameId::SCARLET_VIOLET:
                PokemonSV::save_game_from_menu_or_overworld(m_env.program_info(), m_env.console, m_context.now(), true);
                result.text = "The game is saved, and the player is back in the overworld.";
                break;
            case GameId::LEGENDS_ZA:
                if (PokemonLZA::save_game_to_menu(m_env.console, m_context.now())){
                    result.text = "The game is saved. Its main menu is open: B closes it.";
                }else{
                    result.is_error = true;
                    result.text = "The game could not be saved here: a dialog came up instead of the question to save.";
                }
                break;
            default:
                result.is_error = true;
                result.text = "This game has no routine to save.";
                break;
            }
        }catch (OperationFailedException& e){
            //  The routine did not understand the screen: for Claude to sort
            //  out, with a look at it.
            m_env.log("AI Plays: the routine that saves the game gave up: " + e.message(), COLOR_ORANGE);
            result.is_error = true;
            result.text =
                "The program's routine gave up: " + one_line(e.message(), 300) +
                " The game is as that left it: look before you go on.";
        }
        m_context.now().wait_for_all_requests();
        return result;
    }

    virtual PlayResult run_routine(
        std::chrono::milliseconds limit, const std::function<PlayResult(RoutineTools&)>& routine
    ) override{
        ProControllerContext& context = m_context.now();
        context.wait_for_all_requests();
        PlayResult result;
        const auto gave_up = [&](const std::string& why){
            m_env.log("AI Plays: a routine gave up: " + why, COLOR_ORANGE);
            result = PlayResult();
            result.is_error = true;
            result.text = why + " The game is as that left it: look before you go on.";
        };
        {
            //  A context of its own, that ends with its time.
            ProControllerContext sub(context);
            Twitch::DeviationWatch watch(sub, limit.count(), []{ return false; }, limit.count());
            try{
                RoutineTools tools{m_env.program_info(), m_env.console, sub, m_language};
                result = routine(tools);
                sub.wait_for_all_requests();
            }catch (OperationCancelledException&){
                //  (The player took the controller, or pressed Stop.)
                if (context.cancelled()){
                    throw;
                }
                gave_up("The program stopped this: it took more than " + std::to_string(limit.count() / 1000) + " seconds.");
            }catch (UnexpectedBattleException&){
                gave_up("A battle began in the middle of this.");
            }catch (OperationFailedException& e){
                gave_up("The program's routine gave up: " + one_line(e.message(), 300));
            }catch (FileException& e){
                gave_up("The program misses a file for this: " + one_line(e.message(), 200));
            }
        }
        context.wait_for_all_requests();
        return result;
    }

    virtual bool checks_button(const std::string& button) const override{
        return m_rules.any() && rules_check_button(m_game, button);
    }
    virtual std::string why_not(const std::string& button) override{
        m_context.now().wait_for_all_requests();
        return why_not_pressed(m_env, m_game, m_rules, m_language, button);
    }

    virtual bool interruptible(const std::function<void()>& action) override{
        return m_context.run(action);
    }

private:
    bool player_has_it() const{
        return m_takeover != nullptr && m_takeover->user_has_control();
    }

    SingleSwitchProgramEnvironment& m_env;
    InterruptibleContext<ProControllerContext> m_context;
    //  Null: the controller is one of a console.
    const std::unique_ptr<EmulatorSide> m_emulator;
    Takeover* const m_takeover;
    bool m_new_picture = true;
    const GameId m_game;
    const Language m_language;
    //  What the AI may not do in this game.
    const GameRules m_rules;
};


//  A PlayStation 3, with a board that plays the Switch's wired controller
//  (NS1: Wired Controller, a HORIPAD S to the console). That is a plain USB
//  gamepad, which the PlayStation 3 takes: its buttons come in the order of a
//  PlayStation pad (square, cross, circle, triangle, L1, R1, L2, R2, SELECT,
//  START, L3, R3, PS), which is the order of Y, B, A, X, L, R, ZL, ZR, MINUS,
//  PLUS and the sticks of the Switch. Not tried on a PlayStation 3 yet.
bool ps3_button_of(const std::string& name, Button& button){
    struct Entry{
        const char* name;
        Button button;
    };
    static const Entry ENTRIES[] = {
        {"SQUARE",      BUTTON_Y},
        {"CROSS",       BUTTON_B},
        {"CIRCLE",      BUTTON_A},
        {"TRIANGLE",    BUTTON_X},
        {"L1",          BUTTON_L},
        {"R1",          BUTTON_R},
        {"L2",          BUTTON_ZL},
        {"R2",          BUTTON_ZR},
        {"SELECT",      BUTTON_MINUS},
        {"START",       BUTTON_PLUS},
        {"L3",          BUTTON_LCLICK},
        {"R3",          BUTTON_RCLICK},
        {"HOME",        BUTTON_HOME},
    };
    for (const Entry& entry : ENTRIES){
        if (name == entry.name){
            button = entry.button;
            return true;
        }
    }
    return false;
}

//  An original Xbox, with the same board plugged into a Raspberry Pi Pico
//  with OGX-Mini (MIT), which plays an original Xbox controller to the
//  console. OGX-Mini takes the board as a Switch pad (a HORIPAD S is on its
//  list) and passes it on by the places of the buttons: B to A, A to B, Y to
//  X, X to Y, L to WHITE, R to BLACK, ZL and ZR to the triggers, MINUS to
//  BACK and PLUS to START (its SwitchWired host driver and XboxOG device
//  driver). Its first mode is the original Xbox. Not tried on an Xbox yet.
bool xbox_button_of(const std::string& name, Button& button){
    struct Entry{
        const char* name;
        Button button;
    };
    static const Entry ENTRIES[] = {
        {"A",           BUTTON_B},
        {"B",           BUTTON_A},
        {"X",           BUTTON_Y},
        {"Y",           BUTTON_X},
        {"WHITE",       BUTTON_L},
        {"BLACK",       BUTTON_R},
        {"LT",          BUTTON_ZL},
        {"RT",          BUTTON_ZR},
        {"BACK",        BUTTON_MINUS},
        {"START",       BUTTON_PLUS},
        {"LSTICK",      BUTTON_LCLICK},
        {"RSTICK",      BUTTON_RCLICK},
    };
    for (const Entry& entry : ENTRIES){
        if (name == entry.name){
            button = entry.button;
            return true;
        }
    }
    return false;
}

//  The retro consoles, with a wireless board (a Switch Pro Controller) and a
//  BlueRetro adapter (Apache-2.0, an ESP32 in the console's controller port).
//  BlueRetro maps a Bluetooth pad by the places of its buttons (its tables
//  of the Switch Pro Controller and of each console): the left face button
//  (Y) to the left one of the console, the bottom one (B) to the bottom one,
//  and so on; L and R to L1 and R1, ZL and ZR to L2 and R2 or the analog
//  triggers. The PlayStation and the PlayStation 2 come out as the
//  PlayStation 3 (ps3_button_of()). Not tried on any of them yet.

//  The GameCube: Y to B, B to A, A to X, X to Y, L and R both to Z, ZL and ZR
//  to the analog L and R, PLUS to START. The right stick is the C stick.
bool gamecube_button_of(const std::string& name, Button& button){
    struct Entry{
        const char* name;
        Button button;
    };
    static const Entry ENTRIES[] = {
        {"A",           BUTTON_B},
        {"B",           BUTTON_Y},
        {"X",           BUTTON_A},
        {"Y",           BUTTON_X},
        {"Z",           BUTTON_R},
        {"L",           BUTTON_ZL},
        {"R",           BUTTON_ZR},
        {"START",       BUTTON_PLUS},
    };
    for (const Entry& entry : ENTRIES){
        if (name == entry.name){
            button = entry.button;
            return true;
        }
    }
    return false;
}

//  The Nintendo 64: B to A, Y to B, A to C_DOWN, X to C_LEFT, ZL and ZR to Z,
//  L to L, R to R, PLUS to START. C_UP and C_RIGHT are only on the right
//  stick (n64_stick_of()), which BlueRetro turns into the four C buttons.
bool n64_button_of(const std::string& name, Button& button){
    struct Entry{
        const char* name;
        Button button;
    };
    static const Entry ENTRIES[] = {
        {"A",           BUTTON_B},
        {"B",           BUTTON_Y},
        {"C_DOWN",      BUTTON_A},
        {"C_LEFT",      BUTTON_X},
        {"Z",           BUTTON_ZL},
        {"L",           BUTTON_L},
        {"R",           BUTTON_R},
        {"START",       BUTTON_PLUS},
    };
    for (const Entry& entry : ENTRIES){
        if (name == entry.name){
            button = entry.button;
            return true;
        }
    }
    return false;
}
bool n64_stick_of(const std::string& name, double& x, double& y){
    if (name == "C_UP"){
        x = 0;
        y = 1;
        return true;
    }
    if (name == "C_RIGHT"){
        x = 1;
        y = 0;
        return true;
    }
    return false;
}

//  The Dreamcast: B to A, A to B, Y to X, X to Y, ZL and ZR to the analog L
//  and R, PLUS to START.
bool dreamcast_button_of(const std::string& name, Button& button){
    struct Entry{
        const char* name;
        Button button;
    };
    static const Entry ENTRIES[] = {
        {"A",           BUTTON_B},
        {"B",           BUTTON_A},
        {"X",           BUTTON_Y},
        {"Y",           BUTTON_X},
        {"L",           BUTTON_ZL},
        {"R",           BUTTON_ZR},
        {"START",       BUTTON_PLUS},
    };
    for (const Entry& entry : ENTRIES){
        if (name == entry.name){
            button = entry.button;
            return true;
        }
    }
    return false;
}

//  The Xbox 360: the same board through a Pico with OGX-Mini in its XInput
//  mode (OGX-Mini-2026 answers the console's check of a pad; the older
//  OGX-Mini only works on a console with UsbdSecPatch). OGX-Mini passes
//  the Switch pad on by the places of the buttons, as for the original Xbox,
//  with L and R to LB and RB and HOME to the Guide button.
bool xbox360_button_of(const std::string& name, Button& button){
    struct Entry{
        const char* name;
        Button button;
    };
    static const Entry ENTRIES[] = {
        {"A",           BUTTON_B},
        {"B",           BUTTON_A},
        {"X",           BUTTON_Y},
        {"Y",           BUTTON_X},
        {"LB",          BUTTON_L},
        {"RB",          BUTTON_R},
        {"LT",          BUTTON_ZL},
        {"RT",          BUTTON_ZR},
        {"BACK",        BUTTON_MINUS},
        {"START",       BUTTON_PLUS},
        {"MENU",        BUTTON_PLUS},
        {"VIEW",        BUTTON_MINUS},
        {"LSTICK",      BUTTON_LCLICK},
        {"RSTICK",      BUTTON_RCLICK},
        {"HOME",        BUTTON_HOME},
    };
    for (const Entry& entry : ENTRIES){
        if (name == entry.name){
            button = entry.button;
            return true;
        }
    }
    return false;
}

//  Remote Play: the board is a USB gamepad of the computer, and the Remote
//  Play client (chiaki-ng for a PlayStation; for an Xbox a browser on
//  xbox.com/remoteplay, through a Pico with OGX-Mini, which makes it an Xbox
//  360 controller) takes it as a standard gamepad, by the places of its buttons:
//  the bottom one (B) is CROSS or A. The PlayStation 4 and 5 are laid out as
//  the PlayStation 3, with OPTIONS for START and SHARE for SELECT; the Xbox
//  One and Series as the Xbox 360 (xbox360_button_of(), MENU and VIEW).
bool ps4_button_of(const std::string& name, Button& button){
    if (name == "OPTIONS"){
        button = BUTTON_PLUS;
        return true;
    }
    if (name == "SHARE"){
        button = BUTTON_MINUS;
        return true;
    }
    return ps3_button_of(name, button);
}

//  A console that is played with a Switch controller under other names: the
//  PlayStation 3 and the original Xbox (the wired controller), the retro
//  consoles (the wireless Pro Controller, through BlueRetro).
class WiredPadConsole : public PlayConsole{
public:
    using ButtonOf = bool (*)(const std::string& name, Button& button);
    //  A button of the console that is a push of the right stick (the C
    //  buttons of a Nintendo 64): where to push it.
    using StickOf = bool (*)(const std::string& name, double& x, double& y);

    WiredPadConsole(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context, Language language, Takeover* takeover,
        const PadLayout& layout, ButtonOf button_of, StickOf stick_of = nullptr
    )
        : m_env(env)
        , m_context(context, takeover)
        , m_language(language)
        , m_layout(layout)
        , m_button_of(button_of)
        , m_stick_of(stick_of)
    {}

    virtual const PadLayout& layout() const override{
        return m_layout;
    }
    virtual void hold(const PadInput& input, std::chrono::milliseconds duration) override{
        Button buttons = BUTTON_NONE;
        bool up = false;
        bool down = false;
        bool left = false;
        bool right = false;
        double stick2_x = input.stick2_x;
        double stick2_y = input.stick2_y;
        for (const std::string& name : input.buttons){
            Button button = BUTTON_NONE;
            double x = 0;
            double y = 0;
            if (m_button_of(name, button)){
                buttons |= button;
            }else if (m_stick_of != nullptr && m_stick_of(name, x, y)){
                stick2_x = x;
                stick2_y = y;
            }else if (name == "UP"){
                up = true;
            }else if (name == "DOWN"){
                down = true;
            }else if (name == "LEFT"){
                left = true;
            }else if (name == "RIGHT"){
                right = true;
            }
        }
        pbf_controller_state(
            m_context.now(), buttons, dpad_of(up, down, left, right),
            JoystickPosition(input.stick_x, input.stick_y),
            JoystickPosition(stick2_x, stick2_y),
            duration
        );
    }
    virtual void mash(const std::string& name, std::chrono::milliseconds duration) override{
        Button button = BUTTON_NONE;
        double x = 0;
        double y = 0;
        if (m_button_of(name, button)){
            pbf_mash_button(m_context.now(), button, duration);
        }else if (m_stick_of != nullptr && m_stick_of(name, x, y)){
            //  A push of the stick and a let go, again and again.
            const std::chrono::milliseconds STEP(50);
            for (std::chrono::milliseconds done(0); done < duration; done += 2 * STEP){
                pbf_controller_state(m_context.now(), BUTTON_NONE, DPAD_NONE, JoystickPosition(0, 0), JoystickPosition(x, y), STEP);
                pbf_controller_state(m_context.now(), BUTTON_NONE, DPAD_NONE, JoystickPosition(0, 0), JoystickPosition(0, 0), STEP);
            }
        }
    }
    virtual void wait(std::chrono::milliseconds duration) override{
        pbf_wait(m_context.now(), duration);
    }
    virtual bool screen(const std::function<void(const ImageViewRGB32&)>& use) override{
        m_context.now().wait_for_all_requests();
        return show_picture(m_env.console.video(), use, m_new_picture);
    }
    virtual bool picture_is_new() const override{
        return m_new_picture;
    }
    virtual void let_pass(std::chrono::milliseconds duration) override{
        m_context.now().wait_for(duration);
    }
    virtual bool screen_now(const std::function<void(const ImageViewRGB32&)>& use) override{
        VideoSnapshot snapshot = m_env.console.video().snapshot();
        if (!snapshot){
            return false;
        }
        const ImageViewRGB32& frame = *snapshot.frame;
        use(frame);
        return true;
    }
    virtual std::string read_text(const ImageViewRGB32& picture) override{
        return read_picture(picture, m_language);
    }

    virtual bool interruptible(const std::function<void()>& action) override{
        return m_context.run(action);
    }

private:
    SingleSwitchProgramEnvironment& m_env;
    InterruptibleContext<ProControllerContext> m_context;
    bool m_new_picture = true;
    const Language m_language;
    const PadLayout& m_layout;
    const ButtonOf m_button_of;
    const StickOf m_stick_of;
};


//  The console with a single right Joy-Con. A direction is its stick.
class JoyconConsole : public PlayConsole{
public:
    JoyconConsole(
        SingleSwitchProgramEnvironment& env, JoyconContext& context, GameId game, Language language, Takeover* takeover,
        GameRules rules
    )
        : m_env(env)
        , m_context(context, takeover)
        , m_game(game)
        , m_language(language)
        , m_rules(rules)
    {}

    virtual const PadLayout& layout() const override{
        return right_joycon_layout();
    }
    virtual void hold(const PadInput& input, std::chrono::milliseconds duration) override{
        Button buttons = BUTTON_NONE;
        for (const std::string& name : input.buttons){
            Button button = BUTTON_NONE;
            if (button_of(name, button)){
                buttons |= button;
            }
        }
        pbf_controller_state(m_context.now(), buttons, JoystickPosition(input.stick_x, input.stick_y), duration);
    }
    virtual void mash(const std::string& name, std::chrono::milliseconds duration) override{
        Button button = BUTTON_NONE;
        if (button_of(name, button)){
            pbf_mash_button(m_context.now(), button, duration);
        }
    }
    virtual void wait(std::chrono::milliseconds duration) override{
        pbf_wait(m_context.now(), duration);
    }
    virtual bool screen(const std::function<void(const ImageViewRGB32&)>& use) override{
        m_context.now().wait_for_all_requests();
        return show_picture(m_env.console.video(), use, m_new_picture);
    }
    virtual bool picture_is_new() const override{
        return m_new_picture;
    }
    virtual void let_pass(std::chrono::milliseconds duration) override{
        m_context.now().wait_for(duration);
    }
    virtual bool screen_now(const std::function<void(const ImageViewRGB32&)>& use) override{
        VideoSnapshot snapshot = m_env.console.video().snapshot();
        if (!snapshot){
            return false;
        }
        const ImageViewRGB32& frame = *snapshot.frame;
        use(frame);
        return true;
    }
    virtual std::string read_text(const ImageViewRGB32& picture) override{
        return read_picture(picture, m_language);
    }

    virtual bool checks_button(const std::string& button) const override{
        return m_rules.any() && rules_check_button(m_game, button);
    }
    virtual std::string why_not(const std::string& button) override{
        m_context.now().wait_for_all_requests();
        return why_not_pressed(m_env, m_game, m_rules, m_language, button);
    }

    virtual bool interruptible(const std::function<void()>& action) override{
        return m_context.run(action);
    }

private:
    SingleSwitchProgramEnvironment& m_env;
    InterruptibleContext<JoyconContext> m_context;
    bool m_new_picture = true;
    const GameId m_game;
    const Language m_language;
    //  What the AI may not do in this game.
    const GameRules m_rules;
};


//  An iPhone, with the wired board as a keyboard (HID: Keyboard) and Full
//  Keyboard Access turned on (Settings, Accessibility, Keyboards): the keys
//  move a frame over the items on the screen and tap the one in it. HOME is
//  Command-H. Not tried on an iPhone yet.
bool iphone_keys_of(const std::string& name, std::vector<KeyboardKey>& keys){
    struct Entry{
        const char* name;
        KeyboardKey first;
        KeyboardKey second;
    };
    static const Entry ENTRIES[] = {
        {"TAB",         KEY_TAB,        KEY_NONE},
        {"SHIFT_TAB",   KEY_LEFT_SHIFT, KEY_TAB},
        {"SPACE",       KEY_SPACE,      KEY_NONE},
        {"ENTER",       KEY_ENTER,      KEY_NONE},
        {"ESCAPE",      KEY_ESC,        KEY_NONE},
        {"BACKSPACE",   KEY_BACKSPACE,  KEY_NONE},
        {"UP",          KEY_UP,         KEY_NONE},
        {"DOWN",        KEY_DOWN,       KEY_NONE},
        {"LEFT",        KEY_LEFT,       KEY_NONE},
        {"RIGHT",       KEY_RIGHT,      KEY_NONE},
        {"HOME",        KEY_LEFT_META,  KEY_H},
    };
    for (const Entry& entry : ENTRIES){
        if (name == entry.name){
            keys.push_back(entry.first);
            if (entry.second != KEY_NONE){
                keys.push_back(entry.second);
            }
            return true;
        }
    }
    return false;
}

class KeyboardConsole : public PlayConsole{
public:
    KeyboardConsole(SingleSwitchProgramEnvironment& env, StandardHid::KeyboardContext& context, Language language, Takeover* takeover)
        : m_env(env)
        , m_context(context, takeover)
        , m_language(language)
    {}

    virtual const PadLayout& layout() const override{
        return iphone_keyboard_layout();
    }
    virtual void hold(const PadInput& input, std::chrono::milliseconds duration) override{
        std::vector<KeyboardKey> keys;
        for (const std::string& name : input.buttons){
            iphone_keys_of(name, keys);
        }
        if (keys.empty()){
            wait(duration);
            return;
        }
        m_context.now()->issue_keys(&m_context.now(), duration, duration, std::chrono::milliseconds(0), keys);
    }
    virtual void mash(const std::string& name, std::chrono::milliseconds duration) override{
        std::vector<KeyboardKey> keys;
        if (!iphone_keys_of(name, keys)){
            return;
        }
        //  A press and a let go, again and again.
        const std::chrono::milliseconds STEP(60);
        for (std::chrono::milliseconds done(0); done < duration; done += 2 * STEP){
            m_context.now()->issue_keys(&m_context.now(), 2 * STEP, STEP, std::chrono::milliseconds(0), keys);
        }
    }
    virtual void wait(std::chrono::milliseconds duration) override{
        m_context.now()->issue_nop(&m_context.now(), duration);
    }
    virtual bool screen(const std::function<void(const ImageViewRGB32&)>& use) override{
        m_context.now().wait_for_all_requests();
        return show_picture(m_env.console.video(), use, m_new_picture);
    }
    virtual bool picture_is_new() const override{
        return m_new_picture;
    }
    virtual void let_pass(std::chrono::milliseconds duration) override{
        m_context.now().wait_for(duration);
    }
    virtual bool screen_now(const std::function<void(const ImageViewRGB32&)>& use) override{
        VideoSnapshot snapshot = m_env.console.video().snapshot();
        if (!snapshot){
            return false;
        }
        const ImageViewRGB32& frame = *snapshot.frame;
        use(frame);
        return true;
    }
    virtual std::string read_text(const ImageViewRGB32& picture) override{
        return read_picture(picture, m_language);
    }

    virtual bool interruptible(const std::function<void()>& action) override{
        return m_context.run(action);
    }

private:
    SingleSwitchProgramEnvironment& m_env;
    InterruptibleContext<StandardHid::KeyboardContext> m_context;
    bool m_new_picture = true;
    const Language m_language;
};


//  The program a session runs in.
class ProgramHost : public Host{
public:
    ProgramHost(
        SingleSwitchProgramEnvironment& env, CancellableScope& scope,
        GameProgram_Descriptor::Stats& stats, bool overlay, Takeover* user_takeover
    )
        : m_env(env)
        , m_scope(scope)
        , m_stats(stats)
        , m_overlay(overlay)
        , m_takeover(user_takeover)
    {}

    virtual void log(const std::string& text, Color color) override{
        m_env.log(text, color);
    }
    virtual void show(const std::string& text, Color color) override{
        if (m_overlay){
            m_env.console.overlay().add_log(one_line(text, 110), color);
        }
    }
    virtual void count(uint64_t actions, const PlayUsage& usage) override{
        m_stats.actions += actions - m_actions;
        m_stats.requests += usage.requests - m_requests;
        m_stats.tokens += usage.tokens - m_tokens;
        m_actions = actions;
        m_requests = usage.requests;
        m_tokens = usage.tokens;
        m_env.update_stats();
    }
    virtual CancellableScope& scope() override{
        return m_scope;
    }
    virtual Takeover* takeover() override{
        return m_takeover;
    }

private:
    SingleSwitchProgramEnvironment& m_env;
    CancellableScope& m_scope;
    GameProgram_Descriptor::Stats& m_stats;
    const bool m_overlay;
    Takeover* const m_takeover;
    //  What the numbers under the video have already.
    uint64_t m_actions = 0;
    uint64_t m_requests = 0;
    uint64_t m_tokens = 0;
};


//  The expert for the game of this session, or null. "read_memory": the user
//  lets the program read it.
std::shared_ptr<GameExpert> expert_for(
    PlayConsole& console, GameId game, bool read_memory, const std::function<void(const std::string&)>& log
){
    if (read_memory && console.bus() != nullptr){
        try{
            const CartridgeHeader header = read_cartridge_header(*console.bus());
            std::shared_ptr<GameExpert> expert = make_game_expert(*console.bus(), header);
            log(expert
                ? "AI Plays: the program knows this game: " + expert->name() + "."
                : "AI Plays: the game is \"" + one_line(header.title, 20) + "\"" + (header.code.empty() ? "" : " (" + header.code + ")") +
                  ": the program knows nothing of its memory, so the AI goes by the picture."
            );
            return expert;
        }catch (ConnectionException&){
            log("AI Plays: the memory of the game cannot be read, so the AI goes by the picture.");
        }
    }
    std::shared_ptr<GameExpert> expert = make_screen_expert(game);
    if (expert){
        log(
            std::string(expert->tools().empty() ? "AI Plays: the program knows this game: " : "AI Plays: the program has tools of its own for this game: ") +
            expert->name() + "."
        );
    }
    return expert;
}


std::string setup_text(const GameProfile& profile){
    const bool other = profile.id == GameId::OTHER_GAMES;
    const bool ps3 = profile.pad == PadKind::PS3_CONTROLLER;
    const bool xbox = profile.pad == PadKind::XBOX_CONTROLLER;
    const bool retro = is_blueretro_console(profile.console);
    const std::string retro_console = profile.id == GameId::POKEMON_COLOSSEUM ? "GameCube" : profile.category;
    const std::string& console = profile.console;
    if (profile.pad == PadKind::NINTENDO_DS){
        return dual_screen_setup_text();
    }
    if (profile.built_in_mgba){
        //  For who has never seen a video input or a controller here.
        return
            "<b>Three steps:</b> choose your game file with the button above, connect an AI in the panel \"AI "
            "Assistant\" (find it with \"Say what you want\", only once), and press Start.<br>"
            "<b>What it does:</b> the game runs in the emulator mGBA, which is built into this program. The AI looks at "
            "the picture, reads the text and presses the buttons, toward the goal below.<br>"
            "<b>To keep what it reaches:</b> turn on \"The AI may save the game\" below, or save by hand: the game ends "
            "when you close this program. Its save is a .sav file next to your game file. Keep a copy of a save that "
            "matters to you.<br>"

            "<b>Experimental:</b> no whole game has been played with it yet. The AI can get lost, and asking it costs "
            "money: it stops at the limits below.";
    }
    return
        "<b>Experimental:</b> this program is new. It has not been tested on a console, and not with a real "
        "API key either: the build machine has none. Watch it. <b>Many games save by themselves:</b> what "
        "the AI does in the game can be final. Where that matters, make a save or a backup of your own "
        "first.<br>"
        "<b>What it does:</b> an AI plays " +
        (other ? std::string("whatever game is on the screen") : profile.title) +
        " toward the goal below. It gets small pictures of the screen and the text the program reads from "
        "it, and works the controller: buttons pressed, buttons and sticks held, a button mashed. After "
        "every action the program tells it how much of the picture changed, which costs next to nothing. "
        "It is slow next to a program made for one task (every decision is a request to the AI), and it can "
        "get lost: it is for things no program exists for.<br>"
        "<b>What it needs:</b> an AI, connected in the panel \"AI Assistant\" (find it with \"Say what you want\"): Claude "
        "with an API key of your own, another AI (GPT, Gemini and more) at OpenAI or OpenRouter, or a model on your own "
        "computer. The pictures of the game and the text read from it are sent to the AI that you chose, and its "
        "service bills you for each request (Anthropic, for Claude). What a session used is in the log and under "
        "the video. Without one: set \"Who plays\" to "
        "\"Another AI program\", and let one of your own play, such as Claude Code or Codex, with this program's tools (see "
        "that option).<br>"
        "<b>Setup:</b> " +
        (other
            ? std::string("a game on the screen that is played with a Pro Controller")
            : ps3
            ? std::string(
                "a PlayStation 3 with a game on the screen, and a wired board (the ESP32-S3) plugged into "
                "it, with NS1: Wired Controller as the type. The PlayStation 3 takes that as a plain USB "
                "gamepad. Not tried on a PlayStation 3 yet: first check in its menu that the d-pad moves "
                "and that CROSS picks")
            : xbox
            ? std::string(
                "an original Xbox with a game on the screen, and a wired board (the ESP32-S3) with NS1: Wired "
                "Controller as the type, plugged into a Raspberry Pi Pico with OGX-Mini, which is plugged into "
                "the Xbox. OGX-Mini takes the board as a Switch pad and plays an original Xbox controller. Not "
                "tried on an Xbox yet: first check in its menu that the d-pad moves and that A picks")
            : console == "xbox360"
            ? std::string(
                "an Xbox 360, and the wired board (the ESP32-S3) with NS1: Wired Controller as the type, plugged "
                "into a Raspberry Pi Pico with OGX-Mini-2026 in its XInput mode, which is plugged into the Xbox "
                "360 (the older OGX-Mini only works on a console with UsbdSecPatch). Not "
                "tried on an Xbox 360 yet: first check in its menu that the d-pad moves and that A picks")
            : console == "psremote" || console == "xboxremote"
            ? std::string(
                "Remote Play of the console on this computer (") +
              (console == "psremote" ? "chiaki-ng for a PlayStation 4 or 5" : "a browser on xbox.com/remoteplay for an Xbox One or Series") +
              "), its window as the video (A window on this computer, under Video Input), and the wired board (the ESP32-S3) "
              "with NS1: Wired Controller as the type, " +
              (console == "psremote"
                  ? "with both its cables in this computer: chiaki-ng takes it as a USB gamepad"
                  : "plugged into a Raspberry Pi Pico with OGX-Mini in its XInput mode, which is plugged into this "
                    "computer: the browser takes it as an Xbox 360 controller") +
              ". Or without a board: PC: Virtual Controller, a controller that the free program VIIPER makes on this "
              "computer (the setup shows how). Not tried yet: first check that the d-pad moves in the console's menu"
            : console == "iphone"
            ? std::string(
                "an iPhone with Full Keyboard Access turned on (Settings, Accessibility, Keyboards), its screen "
                "on the capture card through an HDMI adapter, and the wired board (the ESP32-S3) with HID: "
                "Keyboard as the type, plugged into the iPhone. Not tried on an iPhone yet: first check that "
                "TAB moves the frame and SPACE taps")
            : console == "steam"
            ? std::string(
                "a Steam Deck or a PC with Steam and a game on the screen, and the wired board (the ESP32-S3) "
                "with NS1: Wired Controller as the type, plugged into the Steam Deck's dock or into the PC, as "
                "its USB gamepad. For a game on this PC there is a way without a board: PC: Virtual Controller, a "
                "controller that the free program VIIPER makes (the setup shows how). Not tried yet: first check "
                "that the d-pad moves in Steam's menu")
            : console == "psdirect" || console == "xboxdirect"
            ? std::string(console == "psdirect"
                ? "a PlayStation 4 or 5 with a game on the screen, and the wired board (the ESP32-S3) with NS1: Wired "
                  "Controller as the type, plugged into a Brook Wingman XE (on a PlayStation 5 it plays PS4 games "
                  "only) or P5, which is plugged into the console"
                : "an Xbox One or Series with a game on the screen, and the wired board (the ESP32-S3) with NS1: "
                  "Wired Controller as the type, plugged into a Brook Wingman XB 3, which is plugged into the console") +
              ". The adapter is bought: it answers the console's check of a pad. Not tried yet: first check that the "
              "d-pad moves in the console's menu"
            : console == "psclassic"
            ? std::string(
                "a PlayStation Classic with a game on the screen, and the wired board (the ESP32-S3) with NS1: "
                "Wired Controller as the type, plugged into a Raspberry Pi Pico with OGX-Mini in its PlayStation "
                "Classic mode, which is plugged into a controller port of the console. Not tried on a "
                "PlayStation Classic yet: first check in its menu that the d-pad moves and that CROSS picks")
            : retro
            ? "a " + retro_console + " with a game on the screen, and a BlueRetro adapter (an "
                "ESP32 with the BlueRetro firmware) in its first controller port. A wireless board (a Pico W, "
                "a Pico 2 W or an ESP32) with NS1: Wireless Pro Controller as the type pairs with the adapter "
                "as a Switch Pro Controller, and the adapter plays the console's own pad. Not tried on a " +
                retro_console + " yet: first check that the d-pad moves in a menu and that the buttons are "
                "where the program says"
            : std::string("the game on the screen, with the controller its other programs use") +
              (profile.pad == PadKind::RIGHT_JOYCON ? " (a right Joy-Con)" : "") +
              (profile.id == GameId::POKEMON_XD
                  ? ". This is for the GameCube app of the Switch 2: for the game on a GameCube, take AI Plays under "
                    "GameCube games, which knows where its buttons are"
                  : "")) +
        ". Text is read in the language set under \"Language of the text\" (English unless you change it).";
}

//  The choices of the option "Game" of Other Games: nothing in particular, and
//  each game that has no list of its own (it has its profile, with its buttons,
//  but no tile on the page with the games).
EnumDropdownDatabase<GameId> other_games_database(){
    EnumDropdownDatabase<GameId> database;
    database.add(GameId::OTHER_GAMES, "other", "Whatever is on the screen", true);
    for (GameId id : all_games()){
        if (is_other_games_choice(id)){
            const GameProfile& profile = game_profile(id);
            database.add(id, profile.identifier, profile.title, true);
        }
    }
    return database;
}

}   //  namespace



namespace{

//  A rescue in another program, whose own numbers stay under the video.
class RescueHost : public Host{
public:
    RescueHost(SingleSwitchProgramEnvironment& env, CancellableScope& scope)
        : m_env(env)
        , m_scope(scope)
    {}
    virtual void log(const std::string& text, Color color) override{
        m_env.log(text, color);
    }
    virtual void show(const std::string& text, Color color) override{
        m_env.console.overlay().add_log(one_line(text, 110), color);
    }
    virtual void count(uint64_t, const PlayUsage&) override{}
    virtual CancellableScope& scope() override{
        return m_scope;
    }
    //  Done has to come without another step: the other program goes on from
    //  that place, and sees there whether it is the right one.
    virtual bool asks_to_check() const override{ return false; }

private:
    SingleSwitchProgramEnvironment& m_env;
    CancellableScope& m_scope;
};

}   //  namespace

std::string why_no_game_rescue(CancellableScope& scope){
    return PlaySession::why_unavailable(scope);
}

GameRescueResult play_game_rescue(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    GameId game_id, Language text_language, const std::string& goal,
    double max_cost, uint64_t max_actions, int64_t limit_ms,
    const std::string& title
){
    GameRescueResult result;
    const std::string unavailable = why_no_game_rescue(context);
    if (!unavailable.empty()){
        result.note = unavailable;
        env.log(title + ": not possible: " + unavailable, COLOR_ORANGE);
        return result;
    }

    const GameProfile& profile = game_profile(game_id);
    GameFacts facts;
    facts.name = profile.name;
    facts.notes = profile.notes;
    if (text_language != Language::English){
        facts.text_language = language_data(text_language).name;
    }
    AnyGameOptions options;
    options.readers = game_has_readers(game_id);
    //  Nobody watches: nothing of what cannot be undone.
    const GameRules rules = GameRules::all(game_id);
    options.rules = game_rule_instructions(rules);
    const ConsoleTraits& traits = console_traits(profile.console);
    options.picture_aspects = traits.picture_aspects;
    //  Kept for this console with this kind of controller (wired or wireless).
    const std::string kept_as = measured_name(traits.code, controller_route(env.console.controller(0)));
    options.timing = saved_timing(kept_as, traits.timing, [&](const std::string& text){
        env.log(text, COLOR_BLUE);
    });

    Limits limits;
    limits.max_actions = max_actions;
    limits.max_cost = max_cost;

    //  A scope of its own, that ends with its time.
    ProControllerContext sub(context);
    std::unique_ptr<PlayConsole> console;
    if (profile.pad == PadKind::GAMECUBE_CONTROLLER){
        //  A GameCube: its buttons are elsewhere on the board's controller.
        console = std::make_unique<WiredPadConsole>(
            env, sub, text_language, nullptr, pad_layout(profile.pad), &gamecube_button_of
        );
    }else{
        console = std::make_unique<ProConsole>(env, sub, game_id, text_language, nullptr, rules);
    }
    //  (With the game's own tools, as in AI Plays.)
    AnyGame game(*console, facts, options, make_screen_expert(game_id));
    RescueHost host(env, sub);
    PlaySession claude(make_setup(game, Model::HAIKU));
    host.show(title, COLOR_GREEN);
    {
        Twitch::DeviationWatch watch(sub, limit_ms, []{ return false; }, limit_ms);
        try{
            const Ending ending = play(host, game, claude, goal, limits);
            result.reached = ending.reached;
            result.actions = ending.actions;
            result.note = one_line(ending.summary, 300);
        }catch (OperationCancelledException&){
            if (context.cancelled()){
                throw;
            }
            result.note = "The time of the rescue is up.";
        }
    }
    result.cost_usd = claude.usage().cost_usd;
    env.log(title + ": " + result.note, result.reached ? COLOR_BLUE : COLOR_ORANGE);
    context.wait_for_all_requests();
    return result;
}



GameProgram::GameProgram(GameId game, GameConsole::ConsoleSystemSession& system)
    : m_game(game)
    , SETUP_TEXT(setup_text(game_profile(game)))
    , GAME(
        "<b>Game:</b><br>What the program tells the AI about the game: its name and its main controls, as "
        "far as they are certain. \"Whatever is on the screen\": nothing, the AI finds out from the screen.",
        other_games_database(),
        LockMode::LOCK_WHILE_RUNNING,
        GameId::OTHER_GAMES
    )
    , KNOWN_GAME(
        KNOWN_GAME_LABEL,
        known_games_database(known_games(game)),
        LockMode::LOCK_WHILE_RUNNING,
        0
    )
    , EASY_START(game_profile(game).built_in_mgba
        ? std::make_unique<EasyStartOption>(game, system, &KNOWN_GAME)
        : nullptr
    )
    , SCREENS(
        "<b>Screens in the window:</b><br>How the emulator shows the two screens. \"Found by the program\" takes the one "
        "above, or on the left, for the top screen.",
        {
            {ScreensLayout::AUTO,           "auto",         "Found by the program"},
            {ScreensLayout::TOP_ABOVE,      "top-above",    "The touch screen under the top screen"},
            {ScreensLayout::TOUCH_ABOVE,    "touch-above",  "The touch screen above the top screen (swapped)"},
            {ScreensLayout::TOP_LEFT,       "top-left",     "The touch screen right of the top screen"},
            {ScreensLayout::TOUCH_LEFT,     "touch-left",   "The touch screen left of the top screen (swapped)"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        ScreensLayout::AUTO
    )
    , WHO()
    , GOAL(
        "<b>Goal:</b><br>What the AI should do, in your own words (any language). Say where the game is "
        "at, if that helps, and when the goal is reached. (Not used when another AI program plays: give the "
        "goal to that program.)",
        LockMode::LOCK_WHILE_RUNNING,
        //  In the emulator there is nothing to spoil on a console: play.
        game_profile(game).id == GameId::GAME_BOY
            ? "Start a new game or continue the saved one, and get as far in the game as you can."
            : game_profile(game).built_in_mgba
            ? "Start a new game or continue the saved one, and play the story to the next badge."
            : game == GameId::SUIKA_GAME
            ? "Go on with the game on the screen or begin one, and play until it is over. Get as many points as you can."
            : game == GameId::BALATRO
            ? "Go on with the run that is there, or begin one when there is none, and get as far as you can."
            : "Look at the screen and say which game it shows, where it is at and what could be done from here. "
              "Do not press anything.",
        "For example: Open the menu, look at the first Pokemon of the party and tell me its moves."
    )
    , ABOUT(
        game_profile(game).name.empty()
            ? "<b>About the game (optional):</b><br>Which game it is and what the AI should know about it: "
              "its controls, where the save is, what to stay away from. Without it the AI finds out from the "
              "screen."
            : "<b>About the game (optional):</b><br>What the AI should know on top of what the program "
              "tells it about this game: where the save is, what to stay away from.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        "For example: The player is in the first town, right after the tutorial."
    )
    , TEXT_LANGUAGE(
        "<b>Language of the text:</b><br>The language of the text in the game. The program reads text from "
        "the screen (the tool \"read_text\") in this language, and the AI is told which it is. The AI reads "
        "the pictures it asks for in any language.",
        LanguageSet{
            Language::English, Language::Japanese, Language::Spanish, Language::French, Language::German,
            Language::Italian, Language::Korean, Language::ChineseSimplified, Language::ChineseTraditional,
        },
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , MODEL(
        "<b>Model:</b><br>(Only when the program's AI plays.) The smallest model is the fastest and by far the cheapest, and enough for simple "
        "goals. A larger one finds its way better, most of all in a 3D game, and costs many times more.",
        {
            {Model::HAIKU,  "haiku",    "Claude Haiku 5.5 (fastest, cheapest)"},
            {Model::SONNET, "sonnet",   "Claude Sonnet 5.6 (about 20 times the price)"},
            {Model::OPUS,   "opus",     "Claude Opus 5.6 (about 40 times the price)"},
            {Model::FABLE,  "fable",    "Claude Fable 5.2 (about 80 times the price)"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Model::HAIKU
    )
    , MAX_ACTIONS(
        "<b>Stop after actions:</b><br>An action is one thing the AI has the program do: a look, a reading, "
        "some button presses, a wait.",
        LockMode::LOCK_WHILE_RUNNING,
        //  (To play on: the cost below is the limit there.)
        game_profile(game).built_in_mgba ? 1000 : 100, 1, 100000
    )
    , MAX_COST(
        "<b>Stop at a cost of (US dollars):</b><br>(Only when the program's AI plays.) Estimated from the public prices; the invoice is "
        "what counts. 0: no limit. A spending limit in Anthropic's console holds whatever this program does.",
        LockMode::LOCK_WHILE_RUNNING,
        0.50, 0, 1000
    )
    , PICTURE(
        "<b>Pictures for the AI:</b><br>Of the whole screen. Larger pictures show more and cost more tokens "
        "each. A part of the screen comes at twice the detail whatever is chosen here, and text is cheaper "
        "read than looked at.",
        {
            {Picture::SMALL,    "small",    "384 x 216 (about 112 tokens a picture)"},
            {Picture::NORMAL,   "normal",   "640 x 360 (about 299 tokens)"},
            {Picture::LARGE,    "large",    "960 x 540 (about 700 tokens)"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Picture::NORMAL
    )
    , ALLOW_SAVE(
        game_profile(game).save_routine
            ? "<b>The AI may save the game:</b><br>Off: the AI is told not to save. On: it saves with the "
              "routine of this game's other programs, when the goal asks for it. Either way the AI presses "
              "the buttons, and many games save by themselves: keep a save of your own."
            : "<b>The AI may save the game:</b><br>Off: the AI is told not to save. Either way the AI presses "
              "the buttons, and many games save by themselves: keep a save of your own.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , RULES(m_game)
    , ALLOW_HOME(
        "<b>The AI may press HOME:</b><br>HOME leaves the game for the console's menu, where other games, "
        "the settings and the shop are. Off: the program does not press it, whatever the AI asks for.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , STAND_STILL(
        "<b>The game stands still while the AI thinks:</b><br>On: nothing happens in the game between two actions of "
        "the AI, so that a slow AI can play a quick game too. Off: the game goes on all the time, as on a console.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , READ_MEMORY(
        "<b>The program reads the game's memory:</b><br>Of the games that it knows (such as Pokemon Red), the program "
        "tells the AI where the player is and how the team or the enemies stand, and helps it on its way. It only "
        "reads: nothing in the game is changed. Off: the AI has the picture and the text on it, and nothing else.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , GO_BACK(
        "<b>The AI may go back:</b><br>On: the AI can undo its last few actions when something went wrong, such as a "
        "jump that fell short. A save that the game made in that time is undone too. Off: what happened in the game "
        "stays as it is.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , OVERLAY_NOTES(
        "<b>Show what the AI does on the video:</b><br>What the AI says and each action, in the log on the "
        "video (turn on \"Log\" above the video). The program's own log has all of it either way.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , MEASURE_TIMING(
        MEASURE_TIMING_LABEL,
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , STEADINESS_TEST(
        STEADINESS_TEST_LABEL,
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , PRESS_MS(
        PRESS_MS_LABEL,
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 500
    )
    , VIDEO_DELAY_MS(
        VIDEO_DELAY_MS_LABEL,
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 1000
    )
    , NOTIFICATIONS({
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    if (EASY_START){
        add_option(*EASY_START, "EASY_START");
    }
    add_option(TELL.ORDERS, "ORDERS");
    PA_ADD_STATIC(SETUP_TEXT);
    const bool two_screens = game_profile(m_game).pad == PadKind::NINTENDO_DS;
    if (two_screens){
        PA_ADD_OPTION(SCREENS);
    }
    if (m_game == GameId::OTHER_GAMES){
        PA_ADD_OPTION(GAME);
    }
    if (!known_games(m_game).empty()){
        PA_ADD_OPTION(KNOWN_GAME);
    }
    add_option(WHO.PLAYER, "PLAYER");
    add_option(WHO.PORT, "MCP_PORT");
    add_option(WHO.IDLE, "MCP_IDLE");
    PA_ADD_OPTION(GOAL);
    PA_ADD_OPTION(ABOUT);
    PA_ADD_OPTION(TEXT_LANGUAGE);
    PA_ADD_OPTION(MODEL);
    PA_ADD_OPTION(MAX_ACTIONS);
    PA_ADD_OPTION(MAX_COST);
    PA_ADD_OPTION(PICTURE);
    PA_ADD_OPTION(ALLOW_SAVE);
    if (game_has_rules(m_game)){
        PA_ADD_OPTION(RULES);
    }
    //  The emulator has no HOME, and its timing is known to the frame. (Nor has a
    //  Nintendo DS.)
    if (!EASY_START && !two_screens){
        PA_ADD_OPTION(ALLOW_HOME);
    }
    if (EASY_START){
        PA_ADD_OPTION(STAND_STILL);
        PA_ADD_OPTION(READ_MEMORY);
        PA_ADD_OPTION(GO_BACK);
    }
    PA_ADD_OPTION(OVERLAY_NOTES);
    add_option(TELL.ALOUD, "ALOUD");
    add_option(TELL.VIEWERS, "VIEWERS");
    add_option(TAKEOVER.GIVE_BACK_SECONDS, "GIVE_BACK_SECONDS");
    add_option(TAKEOVER.GIVE_BACK, "GIVE_BACK");
    if (!EASY_START){
        PA_ADD_OPTION(MEASURE_TIMING);
        PA_ADD_OPTION(STEADINESS_TEST);
        PA_ADD_OPTION(PRESS_MS);
        PA_ADD_OPTION(VIDEO_DELAY_MS);
    }
    PA_ADD_OPTION(NOTIFICATIONS);
}


void GameProgram::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    GameProgram_Descriptor::Stats& stats = env.current_stats<GameProgram_Descriptor::Stats>();
    //  In Other Games, the game that was picked there.
    const GameId selected = m_game == GameId::OTHER_GAMES ? (GameId)GAME : m_game;
    const GameProfile& profile = game_profile(selected);

    env.log(
        PROGRAM_NAME + " build " + PROGRAM_BUILD + " (AI Plays: " +
        (selected == GameId::OTHER_GAMES ? std::string(OTHER_GAMES_LIST) : profile.name.empty() ? profile.title : profile.name) + ", experimental)",
        COLOR_BLUE
    );

    //  Another AI program plays: it has its own goal, and the program has no key to
    //  ask for.
    const bool external = WHO.claude_code();
    const std::string goal = trimmed(GOAL);
    if (!external){
        if (goal.empty()){
            throw UserSetupError(env.console, "Write down a goal for the AI first.");
        }
        const std::string unavailable = PlaySession::why_unavailable(scope);
        if (!unavailable.empty()){
            throw UserSetupError(env.console, unavailable);
        }
    }

    //  The emulator has only just been started, with the page.
    if (EASY_START){
        wait_for_the_game(scope, env.console.system_session());
    }

    AnyGameOptions options;
    switch ((Picture)PICTURE){
    case Picture::SMALL:
        options.picture_width = 384;
        options.picture_height = 216;
        break;
    case Picture::NORMAL:
        options.picture_width = 640;
        options.picture_height = 360;
        break;
    case Picture::LARGE:
        options.picture_width = 960;
        options.picture_height = 540;
        break;
    }
    if (profile.pad == PadKind::NINTENDO_DS){
        //  Both screens, one above the other: as large as they are, half as much
        //  more, or twice as large.
        const int halves = (Picture)PICTURE == Picture::SMALL ? 2 : (Picture)PICTURE == Picture::NORMAL ? 3 : 4;
        options.picture_width = DS_WIDTH * halves / 2;
        options.picture_height = DS_HEIGHT * halves;
    }
    options.allow_save = ALLOW_SAVE;
    options.allow_home = ALLOW_HOME;
    options.external = external;
    options.readers = profile.pad == PadKind::PRO_CONTROLLER && game_has_readers(selected);
    //  What the program does not let the AI do.
    GameRules rules;
    if (game_has_rules(selected)){
        rules = RULES.rules(options.allow_save);
    }
    options.rules = game_rule_instructions(rules);
    //  What differs on this console: how presses are played, how late the
    //  picture comes, and what part of the capture is the game.
    const std::string traits_of = traits_code(profile);
    const ConsoleTraits& traits = console_traits(traits_of);
    options.timing = traits.timing;
    options.picture_aspects = traits.picture_aspects;
    //  A well-known game that the user picked.
    const KnownGame* known = nullptr;
    {
        known = chosen_known_game(known_games(selected), KNOWN_GAME.current_value());
        if (known != nullptr){
            options.timing = timing_for_game(options.timing, known->frame_rate);
            env.log(
                "Game: " + known->name + (known->frame_rate > 0
                    ? " (" + std::to_string(known->frame_rate) + " frames a second: longer presses)"
                    : std::string()),
                COLOR_BLUE
            );
        }
    }
    //  Set by hand.
    const uint32_t press_ms = PRESS_MS;
    const uint32_t video_delay_ms = VIDEO_DELAY_MS;
    options.timing = timing_by_hand(options.timing, press_ms, video_delay_ms);
    env.log(
        "Console " + traits.code + ": " + timing_text(options.timing) +
        (press_ms > 0 || video_delay_ms > 0 ? " (set by hand). " : ". ") + traits.why
    );
    const bool measure_timing = MEASURE_TIMING;
    const bool steadiness_test_on = STEADINESS_TEST;

    GameFacts facts;
    facts.name = profile.name;
    facts.notes = profile.notes;
    facts.user_notes = trimmed(ABOUT);
    if (known != nullptr){
        facts.name = known->name;
        facts.notes = trimmed(profile.notes) + " " + known->notes;
    }else if (EASY_START && facts.name.empty()){
        //  By its cartridge.
        facts.name = EASY_START->game_file().name;
    }
    const Language text_language = TEXT_LANGUAGE;
    if (text_language != Language::English){
        facts.text_language = language_data(text_language).name;
    }
    //  A Japanese PlayStation game: CIRCLE is yes.
    if (text_language == Language::Japanese){
        facts.yes_no = japanese_yes_no(profile.pad);
    }
    //  A game with its own way: that.
    if (known != nullptr && !known->yes_no.empty()){
        facts.yes_no = known->yes_no;
    }

    Limits limits;
    limits.max_actions = (uint64_t)(uint32_t)MAX_ACTIONS;
    limits.max_cost = MAX_COST;
    const Model model = MODEL;

    //  The user takes the controller with the keyboard: Claude waits.
    KeyboardTakeover keyboard(env.console, env.console.system_session(), TAKEOVER);
    Takeover& takeover = keyboard.takeover();

    //  The expert that a console brings along (the touch screen of a Nintendo DS).
    std::shared_ptr<GameExpert> consoles_expert;

    //  The session, on the game's controller.
    auto session = [&](PlayConsole& console, CancellableScope& controller){
        //  What is measured is kept for this console with this kind of
        //  controller (wired or wireless).
        const std::string kept_as = measured_name(traits.code, controller_route(env.console.controller(0)));
        ProgramHost host(env, controller, stats, OVERLAY_NOTES, &takeover);
        AnyGameOptions session_options = options;
        if (measure_timing){
            host.show("Measuring the timing (DOWN and UP in the menu)...", COLOR_PURPLE);
            bool ok = false;
            std::string report;
            session_options.timing = measured_timing(
                console, kept_as, options.timing,
                [&](const std::string& text, bool measured){
                    env.log(text, measured ? COLOR_BLUE : COLOR_ORANGE);
                    ok = measured;
                    if (report.empty()){
                        report = text;
                    }
                }
            );
            host.show(report, ok ? COLOR_GREEN : COLOR_ORANGE);
        }else if (press_ms == 0 && video_delay_ms == 0){
            //  Measured before on this console: that.
            session_options.timing = saved_timing(kept_as, options.timing, [&](const std::string& text){
                env.log(text, COLOR_BLUE);
            });
        }
        if (steadiness_test_on){
            host.show("Testing the reaction time (100 x DOWN and UP in the menu)...", COLOR_PURPLE);
            bool passed = false;
            std::string report;
            //  With the console's own press, or a longer one for a slow game.
            const int test_press_ms = std::max(traits.timing.direction_ms, options.timing.direction_ms);
            steadiness_test(console, kept_as, test_press_ms, [&](const std::string& text, bool ok){
                env.log(text, ok ? COLOR_BLUE : COLOR_ORANGE);
                passed = ok;
                report = text;
            });
            host.show(report, passed ? COLOR_GREEN : COLOR_ORANGE);
        }
        //  What an emulator can do besides. However the session ends, the game
        //  goes on by itself afterwards.
        struct RunOn{
            PlayConsole& console;
            ~RunOn(){
                try{
                    console.run_on();
                }catch (...){}
            }
        } run_on{console};
        const bool emulator = profile.built_in_mgba;
        const std::shared_ptr<GameExpert> expert = consoles_expert ? consoles_expert :
            expert_for(console, selected, emulator && READ_MEMORY, [&](const std::string& text){ env.log(text, COLOR_BLUE); });
        session_options.stand_still = emulator && STAND_STILL && console.stand_still();
        session_options.go_back = emulator && GO_BACK && console.can_go_back();
        if (emulator){
            env.log(
                std::string("AI Plays: the game ") +
                (session_options.stand_still ? "stands still while the AI thinks" : "goes on while the AI thinks") +
                (session_options.go_back ? ", and the AI may undo its last actions." : "."),
                COLOR_BLUE
            );
        }
        AnyGame game(console, facts, session_options, expert);
        //  What the player and the viewers say goes to the AI, what the AI says
        //  goes to the player.
        PlayerSession player(
            env.console, controller, host, game, TELL,
            (facts.name.empty() ? std::string("AI Plays") : facts.name + ": AI Plays"), external
        );
        if (external){
            const Ending ending = serve_claude_code(env.console, player.host(), player.game(), WHO, limits);
            env.log("AI Plays: " + ending.summary, ending.reached ? COLOR_BLUE : COLOR_ORANGE);
            host.show(ending.summary, ending.reached ? COLOR_GREEN : COLOR_ORANGE);
            player.ended(controller, ending);
            send_ending(env, NOTIFICATION_PROGRAM_FINISH, ending);
            return;
        }
        PlaySession::Setup setup = make_setup(player.game(), model);
        setup.viewers = player.viewers();
        PlaySession claude(std::move(setup));
        env.log(
            "AI Plays: " + PlaySession::who_answers(controller, model_id(model)) + ", at most " + std::to_string(limits.max_actions) +
            " actions" + (limits.max_cost > 0 ? ", at most about " + money(limits.max_cost) : std::string(", no cost limit")) +
            ". Goal: " + one_line(goal, 300),
            COLOR_BLUE
        );
        host.show("The AI plays: " + goal, COLOR_GREEN);

        const Ending ending = play(player.host(), player.game(), claude, goal, limits);
        player.ended(controller, ending);
        if (ending.failed){
            throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, ending.summary);
        }
        env.log("AI Plays: " + ending.summary, ending.reached ? COLOR_BLUE : COLOR_ORANGE);
        host.show(ending.summary, ending.reached ? COLOR_GREEN : COLOR_ORANGE);
        send_ending(env, NOTIFICATION_PROGRAM_FINISH, ending);
    };

    if (profile.pad == PadKind::IPHONE_KEYBOARD){
        StandardHid::KeyboardContext context(scope, env.console.controller<StandardHid::Keyboard>());
        if (!context->is_ready()){
            throw UserSetupError(context->logger(), "Controller is not ready.");
        }
        KeyboardConsole console(env, context, text_language, &takeover);
        session(console, context);
    }else if (profile.pad == PadKind::NINTENDO_DS){
        //  The user's own emulator: it takes a controller of this computer.
        ProController& controller = env.console.controller<ProController>();
        if (dynamic_cast<ProController_VirtualPad*>(&controller) == nullptr && dynamic_cast<PABotBase2_WiredController*>(&controller) == nullptr){
            throw UserSetupError(
                env.console,
                "The emulator takes a controller of this computer: pick PC: Virtual Controller as the controller. (Or "
                "NS1: Wired Controller, with both cables of the board in this computer.)"
            );
        }
        ProControllerContext context(scope, controller);
        if (!context->is_ready()){
            throw UserSetupError(context->logger(), "Controller is not ready.");
        }
        //  Its window, all of it: a point of the picture has to be found back in it.
        const WholeWindow whole_window;
        const std::shared_ptr<const VideoSourceDescriptor> video = env.console.system_session().video().descriptor();
        const VideoSourceDescriptor_Window* window = dynamic_cast<const VideoSourceDescriptor_Window*>(video.get());
        if (window == nullptr || window->title().empty()){
            env.log(
                "The video input is not a window of this computer, so the AI cannot touch the lower screen. Pick \"A window "
                "on this computer\" under Video Input, and the window of the emulator.",
                COLOR_ORANGE
            );
        }
        WiredPadConsole pad(env, context, text_language, &takeover, pad_layout(profile.pad), &button_of);
        //  A frame around each screen on the video, for the user to see whether they
        //  were found.
        std::vector<std::unique_ptr<OverlayBoxScope>> frames;
        DualScreenConsole console(pad, window == nullptr ? std::string() : window->title(), SCREENS);
        console.on_found([&](const ScreenPair& screens, int width, int height){
            const auto text = [](const AIPlaysAll::PictureBox& box){
                return std::to_string(box.width) + " x " + std::to_string(box.height) + " at (" + std::to_string(box.x) +
                    ", " + std::to_string(box.y) + ")";
            };
            env.log(
                "The two screens in the picture: the top screen is " + text(screens.top) + ", the touch screen " +
                text(screens.touch) + ".",
                COLOR_BLUE
            );
            const auto part = [&](const AIPlaysAll::PictureBox& box){
                return ImageFloatBox(
                    (double)box.x / width, (double)box.y / height, (double)box.width / width, (double)box.height / height
                );
            };
            frames.clear();
            frames.emplace_back(std::make_unique<OverlayBoxScope>(env.console.overlay(), COLOR_BLUE, part(screens.top), "Top screen"));
            frames.emplace_back(std::make_unique<OverlayBoxScope>(env.console.overlay(), COLOR_GREEN, part(screens.touch), "Touch screen"));
        });
        const std::string why_no_touch = console.why_no_touch();
        if (!why_no_touch.empty()){
            env.log("AI Plays: no touches in this session. " + why_no_touch, COLOR_ORANGE);
        }
        consoles_expert = make_touch_expert(console, options);
        session(console, context);
        consoles_expert.reset();
    }else if (
        profile.pad == PadKind::XBOX360_CONTROLLER || profile.pad == PadKind::PS4_CONTROLLER ||
        profile.pad == PadKind::XBOXONE_CONTROLLER || profile.pad == PadKind::PSCLASSIC_CONTROLLER
    ){
        //  The Xbox 360 and the PlayStation Classic (OGX-Mini), Remote Play,
        //  and the direct way through a bought adapter: the wired controller.
        //  What this computer plays takes a virtual controller too.
        ProController& controller = env.console.controller<ProController>();
        const bool virtual_pad =
            takes_virtual_pad(QString::fromStdString(profile.console)) &&
            dynamic_cast<ProController_VirtualPad*>(&controller) != nullptr;
        if (!virtual_pad && dynamic_cast<PABotBase2_WiredController*>(&controller) == nullptr){
            throw UserSetupError(
                env.console,
                profile.console == "steam"
                    ? "Steam takes the board as a plain USB gamepad: pick NS1: Wired Controller as the type of "
                      "the controller (on a wired board, the ESP32-S3). Without a board: PC: Virtual Controller."
                : profile.console == "psdirect" || profile.console == "xboxdirect"
                    ? "The adapter (a Brook Wingman) takes a Switch pad: pick NS1: Wired Controller as the type of "
                      "the controller (on a wired board, the ESP32-S3)."
                : profile.pad == PadKind::XBOX360_CONTROLLER || profile.pad == PadKind::PSCLASSIC_CONTROLLER
                    ? "The Pico with OGX-Mini takes a Switch pad: pick NS1: Wired Controller as the type of the "
                      "controller (on a wired board, the ESP32-S3)."
                    : "The Remote Play client takes a plain USB gamepad: pick NS1: Wired Controller as the type of "
                      "the controller (on a wired board, the ESP32-S3). Without a board: PC: Virtual Controller."
            );
        }
        ProControllerContext context(scope, controller);
        if (!context->is_ready()){
            throw UserSetupError(context->logger(), "Controller is not ready.");
        }
        WiredPadConsole console(
            env, context, text_language, &takeover, pad_layout(profile.pad),
            profile.pad == PadKind::PS4_CONTROLLER ? &ps4_button_of
            //  OGX-Mini passes the Switch pad on by the places of the buttons,
            //  as the PlayStation 3 takes it (B is CROSS: its mode is START and
            //  B on a Switch pad, START and CROSS on a PlayStation pad).
            : profile.pad == PadKind::PSCLASSIC_CONTROLLER ? &ps3_button_of
            : &xbox360_button_of
        );
        session(console, context);
    }else if (profile.pad == PadKind::PS3_CONTROLLER || profile.pad == PadKind::XBOX_CONTROLLER){
        const bool xbox = profile.pad == PadKind::XBOX_CONTROLLER;
        ProController& controller = env.console.controller<ProController>();
        if (dynamic_cast<PABotBase2_WiredController*>(&controller) == nullptr){
            throw UserSetupError(
                env.console,
                xbox
                    ? "The Pico with OGX-Mini takes a Switch pad: pick NS1: Wired Controller as the type of the "
                      "controller (on a wired board, the ESP32-S3)."
                    : "A PlayStation 3 takes a plain USB gamepad: pick NS1: Wired Controller as the type of the "
                      "controller (on a wired board, the ESP32-S3)."
            );
        }
        ProControllerContext context(scope, controller);
        if (!context->is_ready()){
            throw UserSetupError(context->logger(), "Controller is not ready.");
        }
        WiredPadConsole console(
            env, context, text_language, &takeover,
            pad_layout(profile.pad), xbox ? &xbox_button_of : &ps3_button_of
        );
        session(console, context);
    }else if (is_blueretro_console(profile.console)){
        ProController& controller = env.console.controller<ProController>();
        //  The wireless Pro Controller of a Pico W, a Pico 2 W or an ESP32:
        //  BlueRetro takes a Bluetooth pad. (The wired types are another
        //  class; the wired Pro Controller is this one too, and cannot be
        //  told apart here: the setup steers to the wireless boards.)
        if (dynamic_cast<PABotBase2_ProController*>(&controller) == nullptr){
            throw UserSetupError(
                env.console,
                "A BlueRetro adapter takes a Bluetooth pad: pick NS1: Wireless Pro Controller as the type of "
                "the controller (on a wireless board: a Pico W, a Pico 2 W or an ESP32)."
            );
        }
        ProControllerContext context(scope, controller);
        if (!context->is_ready()){
            throw UserSetupError(context->logger(), "Controller is not ready.");
        }
        const PadKind pad = profile.pad;
        WiredPadConsole console(
            env, context, text_language, &takeover, pad_layout(pad),
            pad == PadKind::GAMECUBE_CONTROLLER ? &gamecube_button_of
            : pad == PadKind::N64_CONTROLLER ? &n64_button_of
            : pad == PadKind::DREAMCAST_CONTROLLER ? &dreamcast_button_of
            : &ps3_button_of,
            pad == PadKind::N64_CONTROLLER ? &n64_stick_of : nullptr
        );
        session(console, context);
    }else if (profile.pad == PadKind::RIGHT_JOYCON){
        JoyconContext context(scope, env.console.controller<RightJoycon>());
        if (!context->is_ready()){
            throw UserSetupError(context->logger(), "Controller is not ready.");
        }
        JoyconConsole console(env, context, selected, text_language, &takeover, rules);
        session(console, context);
    }else{
        ProControllerContext context(scope, env.console.controller<ProController>());
        if (!context->is_ready()){
            throw UserSetupError(context->logger(), "Controller is not ready.");
        }
        ProConsole console(env, context, selected, text_language, &takeover, rules);
        session(console, context);
    }
}



namespace{

//  The picture of the list "Other Games": a controller, in the size and
//  shape of the pictures of the other lists. On a ground of its own, in the
//  color of the list's cartridge (AIPlaysAll_Home.cpp): in the list of
//  games of the light themes a white controller alone is not seen.
ImageRGB32 other_games_picture(){
    QImage image(256, 128, QImage::Format_ARGB32);
    image.fill(Qt::transparent);
    {
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setPen(Qt::NoPen);

        painter.setBrush(QColor(0x5a, 0x55, 0xb8));
        painter.drawRoundedRect(QRectF(0, 0, 256, 128), 16, 16);

        //  The body: a bar with two grips.
        const QColor body(0xf2, 0xf3, 0xf7);
        painter.setBrush(body);
        painter.drawRoundedRect(QRectF(48, 34, 160, 58), 26, 26);
        painter.drawEllipse(QPointF(70, 78), 30, 28);
        painter.drawEllipse(QPointF(186, 78), 30, 28);

        //  The d-pad and the left stick.
        const QColor dark(0x2b, 0x30, 0x40);
        painter.setBrush(dark);
        painter.drawRoundedRect(QRectF(68, 50, 9, 27), 2, 2);
        painter.drawRoundedRect(QRectF(59, 59, 27, 9), 2, 2);
        painter.drawEllipse(QPointF(104, 80), 9, 9);
        //  The right stick.
        painter.drawEllipse(QPointF(152, 80), 9, 9);

        //  The four buttons.
        const QPointF centers[4] = {
            QPointF(183, 49), QPointF(197, 63), QPointF(169, 63), QPointF(183, 77),
        };
        for (const QPointF& center : centers){
            painter.drawEllipse(center, 6.5, 6.5);
        }
    }
    return QImage_to_ImageRGB32(std::move(image));
}

}


namespace{

//  The ground of a game's card.
QRgb card_ground(GameId game){
    switch (game){
    case GameId::RED_BLUE_YELLOW:
        return qRgb(0x9a, 0x2c, 0x2c);
    case GameId::GOLD_SILVER_CRYSTAL:
        return qRgb(0x8a, 0x6a, 0x1c);
    case GameId::GAME_BOY:
        return qRgb(0x3f, 0x6b, 0x52);
    case GameId::NINTENDO_DS:
        return qRgb(0x33, 0x4e, 0x86);
    case GameId::OCTOPATH_TRAVELER_0:
        return qRgb(0x7a, 0x5c, 0x2e);
    case GameId::MEGA_MAN_BATTLE_NETWORK_5:
        return qRgb(0x2a, 0x5f, 0xb4);
    case GameId::MEGA_MAN_STAR_FORCE:
        return qRgb(0x1f, 0x3f, 0x8a);
    case GameId::MARIO_KART_8_DELUXE:
        return qRgb(0xb3, 0x34, 0x2f);
    case GameId::INAZUMA_ELEVEN_VICTORY_ROAD:
        return qRgb(0x1f, 0x5f, 0xb8);
    case GameId::SPLATOON_3:
        return qRgb(0x9a, 0x2f, 0x8c);
    case GameId::SPLATOON_RAIDERS:
        return qRgb(0x0e, 0x7c, 0x72);
    case GameId::ZELDA_BOTW:
        return qRgb(0x2f, 0x6e, 0x8c);
    case GameId::MONSTER_HUNTER_RISE:
        return qRgb(0x8c, 0x2b, 0x33);
    case GameId::MONSTER_HUNTER_XX:
        return qRgb(0x6b, 0x4a, 0x24);
    case GameId::MONSTER_HUNTER_STORIES_2:
        return qRgb(0x2c, 0x66, 0x7a);
    case GameId::NEW_POKEMON_SNAP:
        return qRgb(0x2c, 0x7d, 0x86);
    case GameId::PAPER_MARIO_TTYD:
        return qRgb(0x7c, 0x3a, 0x6e);
    case GameId::POKEMON_XD:
        return qRgb(0x4a, 0x3a, 0x86);
    case GameId::POKEMON_COLOSSEUM:
        return qRgb(0xa8, 0x5a, 0x24);
    case GameId::ANIMAL_CROSSING_NEW_HORIZONS:
        return qRgb(0x3a, 0x86, 0x58);
    case GameId::DRAGON_QUEST_MONSTERS_4:
        return qRgb(0x6e, 0x74, 0x30);
    case GameId::SUIKA_GAME:
        return qRgb(0x3f, 0x8a, 0x3c);
    case GameId::BALATRO:
        return qRgb(0x2e, 0x6b, 0x58);
    case GameId::PLAYSTATION_3:
        return qRgb(0x2a, 0x4f, 0x9a);
    case GameId::ORIGINAL_XBOX:
        return qRgb(0x3c, 0x7a, 0x34);
    case GameId::PLAYSTATION_1:
        return qRgb(0x5a, 0x5e, 0x6e);
    case GameId::PLAYSTATION_2:
        return qRgb(0x23, 0x35, 0x7a);
    case GameId::GAMECUBE:
        return qRgb(0x5b, 0x3f, 0x96);
    case GameId::NINTENDO_64:
        return qRgb(0x2f, 0x6b, 0x4a);
    case GameId::DREAMCAST:
        return qRgb(0xc0, 0x5a, 0x1e);
    case GameId::XBOX_360:
        return qRgb(0x5c, 0x9a, 0x2a);
    case GameId::PS_REMOTE_PLAY:
        return qRgb(0x1f, 0x3f, 0x8a);
    case GameId::XBOX_REMOTE_PLAY:
        return qRgb(0x1e, 0x6b, 0x2e);
    case GameId::IPHONE:
        return qRgb(0x4a, 0x4a, 0x52);
    case GameId::PS_CLASSIC:
        return qRgb(0x6a, 0x6e, 0x7c);
    case GameId::PS_DIRECT:
        return qRgb(0x2b, 0x4c, 0xa8);
    case GameId::XBOX_DIRECT:
        return qRgb(0x2a, 0x80, 0x3a);
    case GameId::STEAM:
        return qRgb(0x1b, 0x28, 0x38);
    case GameId::GRAN_TURISMO_7:
        return qRgb(0x1c, 0x2c, 0x5e);
    case GameId::FORZA_HORIZON:
        return qRgb(0xc8, 0x3a, 0x6e);
    default:
        return qRgb(0x44, 0x4a, 0x5c);
    }
}

}

//  The Switch button that a button of a pad is played with, by the names of
//  that pad (for the program Macro, AIPlaysAll_Macro.h): the tables above, as
//  the program picks them for each pad.
bool button_of_pad(PadKind pad, const std::string& name, Button& button){
    switch (pad){
    case PadKind::PRO_CONTROLLER:
    case PadKind::RIGHT_JOYCON:
    case PadKind::GAME_BOY:
    case PadKind::GAME_BOY_ADVANCE:
    case PadKind::NINTENDO_DS:
        return button_of(name, button);
    case PadKind::PS3_CONTROLLER:
    case PadKind::PS1_CONTROLLER:
    case PadKind::PS2_CONTROLLER:
    case PadKind::PSCLASSIC_CONTROLLER:
        return ps3_button_of(name, button);
    case PadKind::PS4_CONTROLLER:
        return ps4_button_of(name, button);
    case PadKind::XBOX_CONTROLLER:
        return xbox_button_of(name, button);
    case PadKind::XBOX360_CONTROLLER:
    case PadKind::XBOXONE_CONTROLLER:
        return xbox360_button_of(name, button);
    case PadKind::GAMECUBE_CONTROLLER:
        return gamecube_button_of(name, button);
    case PadKind::N64_CONTROLLER:
        return n64_button_of(name, button);
    case PadKind::DREAMCAST_CONTROLLER:
        return dreamcast_button_of(name, button);
    case PadKind::IPHONE_KEYBOARD:
        break;
    }
    return false;
}


GameOnlyList::GameOnlyList(GameId game)
    : PanelListDescriptor(game_profile(game).title)
    , m_game(game)
{
    m_icon = QImage_to_ImageRGB32(
        game == GameId::GAME_BOY
            ? make_handheld_card(game_profile(game).title, card_ground(game))
            : game == GameId::NINTENDO_DS
            ? make_dual_screen_card(game_profile(game).title, card_ground(game))
            : game == GameId::SUIKA_GAME
            ? make_fruit_box_card(game_profile(game).title, card_ground(game))
            : game == GameId::BALATRO
            ? make_playing_cards_card(game_profile(game).title, card_ground(game))
            : make_game_card(game_profile(game).title, card_ground(game))
    );
}


std::vector<PanelEntry> GameOnlyList::make_panels() const{
    std::vector<PanelEntry> ret;
    ret.emplace_back("---- AI ----");
    ret.emplace_back(make_claude_plays(m_game));
    //  Mega Man Battle Network 5: battles and the two traders.
    if (m_game == GameId::MEGA_MAN_BATTLE_NETWORK_5){
        add_battle_network_5_programs(ret);
    }
    //  Mega Man Star Force: ciphers, cards and battles.
    if (m_game == GameId::MEGA_MAN_STAR_FORCE){
        add_star_force_programs(ret);
    }
    //  Splatoon 3 has a program of its own: a picture drawn on a post.
    if (m_game == GameId::SPLATOON_3){
        add_splatoon_programs(ret);
    }
    //  Splatoon Raiders: the same den again and again.
    if (m_game == GameId::SPLATOON_RAIDERS){
        add_splatoon_raiders_programs(ret);
    }
    //  Inazuma Eleven: Victory Road: matches again and again in Commander
    //  Mode, the noodle shop and the training on the stairs.
    if (m_game == GameId::INAZUMA_ELEVEN_VICTORY_ROAD){
        add_inazuma_eleven_programs(ret);
    }
    //  The Pokemon games of the Game Boy: the story in the built-in mGBA. Gold,
    //  Silver and Crystal: shiny hunts there too.
    if (m_game == GameId::RED_BLUE_YELLOW){
        GameBoyStory::add_red_blue_yellow_story(ret);
    }
    if (m_game == GameId::GOLD_SILVER_CRYSTAL){
        GameBoyStory::add_gold_silver_crystal_story(ret);
        add_gen2_shiny_programs(ret);
    }
    //  Animal Crossing: New Horizons: wishing on stars and crafting in bulk.
    if (m_game == GameId::ANIMAL_CROSSING_NEW_HORIZONS){
        add_animal_crossing_programs(ret);
    }
    //  The two GameCube games in Orre: rounds of a colosseum, and the shiny
    //  Eevee of Pokemon XD.
    if (m_game == GameId::POKEMON_XD){
        add_pokemon_xd_programs(ret);
    }
    if (m_game == GameId::POKEMON_COLOSSEUM){
        add_pokemon_colosseum_programs(ret);
    }
    //  Breath of the Wild: Snowball bowling.
    if (m_game == GameId::ZELDA_BOTW){
        add_botw_programs(ret);
    }
    //  Monster Hunter Rise: Qurious Crafting and melding. XX: Kelbi Horns.
    if (m_game == GameId::MONSTER_HUNTER_RISE){
        add_monster_hunter_rise_programs(ret);
    }
    if (m_game == GameId::MONSTER_HUNTER_XX){
        add_monster_hunter_xx_programs(ret);
    }
    //  New Pokemon Snap: photos of a course, again and again.
    if (m_game == GameId::NEW_POKEMON_SNAP){
        add_pokemon_snap_programs(ret);
    }
    //  Paper Mario: The Thousand-Year Door: levels at one place.
    if (m_game == GameId::PAPER_MARIO_TTYD){
        add_paper_mario_programs(ret);
    }
    //  Dragon Quest Monsters 4: loading the save until the screen shows the
    //  right words, the Monster Marathons and training with Auto-Battle.
    if (m_game == GameId::DRAGON_QUEST_MONSTERS_4){
        add_dragon_quest_monsters_programs(ret);
    }
    //  A Nintendo DS: the buttons of its emulator, and AI Plays on a real one.
    if (m_game == GameId::NINTENDO_DS){
        add_dual_screen_programs(ret);
    }
    //  Forza Horizon on the PC: Drive on its own.
    if (m_game == GameId::FORZA_HORIZON){
        add_forza_programs(ret);
    }
    add_macro(ret, m_game);
    return ret;
}


OtherGamesList::OtherGamesList()
    : PanelListDescriptor(OTHER_GAMES_LIST)
{
    m_icon = other_games_picture();
}

std::vector<PanelEntry> OtherGamesList::make_panels() const{
    std::vector<PanelEntry> ret;
    ret.emplace_back("---- AI ----");
    ret.emplace_back(make_claude_plays(GameId::OTHER_GAMES));
    add_macro(ret, GameId::OTHER_GAMES);
    return ret;
}



}
}
}

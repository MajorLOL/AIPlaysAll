/*  RSE Trainer ID Finder
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A try, in pictures of the game from the soft reset (title_screen.c,
 *  main_menu.c, naming_screen.c):
 *
 *      A+B+SELECT+START    the soft reset
 *      SELECT, SELECT...   to "PRESS START". Never together with B, that opens
 *                          the menus that delete the save or set the clock
 *      A                   the menu with CONTINUE
 *      (A, A)              the message of a dry battery away
 *      DOWN, A             NEW GAME
 *      B, B...             PROF. BIRCH's talk. The menu BOY / GIRL ignores B,
 *                          so a few more than needed do no harm
 *      (DOWN) A            BOY or GIRL
 *
 *  Emerald:
 *      B                   "What's your name?" when it has been printed: the
 *                          naming screen opens, its timer starts
 *      the name            nothing for the name that the game proposes: an
 *                          empty field keeps it
 *      START, A            OK: the timer stops, that is the Trainer ID
 *      A, A...             the rest of the talk
 *
 *  Ruby and Sapphire:
 *      DOWN, A             the first name of the list
 *      A, A...             the rest of the talk, up to its last page
 *      A                   at the calculated moment: the introduction ends
 *
 *  Nothing in there waits for the picture, because the time from a picture to
 *  the next press is never twice the same: the presses go out as one row.
 *  learn_introduction() looks once how many the talk takes.
 *
 */

#include <algorithm>
#include <cmath>
#include <memory>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonTools.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_NamingScreenText.h"
#include "VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_TrainerIdTiming.h"
#include "VideoGames/PokemonRSE/Inference/Menus/PokemonRSE_BatteryDryDetector.h"
#include "VideoGames/PokemonRSE/Inference/Menus/PokemonRSE_LoadMenuDetector.h"
#include "VideoGames/PokemonRSE/Inference/Menus/PokemonRSE_StartMenuDetector.h"
#include "VideoGames/PokemonRSE/Inference/PokemonRSE_DigitReader.h"
#include "VideoGames/PokemonRSE/Inference/PokemonRSE_NewGameScreens.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Navigation.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Settings.h"
#include "PokemonRSE_RngCore.h"
#include "PokemonRSE_RngTiming.h"
#include "PokemonRSE_TrainerIds.h"
#include "PokemonRSE_TrainerIdFinder.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{

using PokemonFRLG::TrainerIdSearch;
using PokemonFRLG::TrainerIdTiming;
using PokemonFRLG::trainer_id_distance;
using PokemonFRLG::trainer_id_text;
namespace NamingScreen = PokemonFRLG::NamingScreen;


TrainerIdFinder_Descriptor::TrainerIdFinder_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonRSE:TrainerIdFinder",
        Pokemon::STRING_POKEMON + " RSE", "Trainer ID Finder",
        "",
        "Start new games of Emerald, or of Ruby and Sapphire with a dry battery, until one gets the Trainer ID you want. "
        "Experimental: not tried on a console yet.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_RequiresPrecision,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct TrainerIdFinder_Descriptor::Stats : public StatsTracker{
    Stats()
        : games(m_stats["New Games"])
        , lost(m_stats["Lost Tries"])
        , found(m_stats["Found"])
    {
        m_display_order.emplace_back("New Games");
        m_display_order.emplace_back("Lost Tries", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Found", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& games;
    std::atomic<uint64_t>& lost;
    std::atomic<uint64_t>& found;
};
std::unique_ptr<StatsTracker> TrainerIdFinder_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}

TrainerIdFinder::~TrainerIdFinder(){
    GAME.remove_listener(*this);
}
TrainerIdFinder::TrainerIdFinder()
    : HOW_TO(
        "<b>Setup:</b><br>There has to be a save, with Text Speed: Fast in the game options: a new game takes that over. "
        "Start the program in the game."
        "<br>The program never saves, so that save stays until you save the new game yourself. When the ID is found, the "
        "program stops on the Trainer Card."
        "<br><b>Emerald:</b> on average, one ID takes 70 to 350 new games of about two minutes: 3 to 12 hours. More IDs, "
        "or a ?, go faster. What the program learns is kept for the next time."
        "<br><b>Ruby and Sapphire:</b> only when the clock of the cartridge does not run: the game says that its battery is "
        "dry, or the emulator or copy has no clock. The program calculates the moment. That takes a few new games, each with "
        "a wait of up to an hour."
        "<br>These times were calculated, not measured on a console."
    )
    , GAME(
        "<b>Game:</b>",
        {
            {Game::EMERALD, "emerald", "Emerald"},
            {Game::RUBY_SAPPHIRE, "ruby-sapphire", "Ruby or Sapphire with a dry battery"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Game::EMERALD
    )
    , TRAINER_IDS(
        false,
        "<b>Trainer IDs:</b><br>Five digits, as on the Trainer Card, up to 65535, with commas between them. "
        "Any of them is good. A ? is any digit: ?7777 is 07777, 17777 and so on to 57777.",
        LockMode::LOCK_WHILE_RUNNING,
        "", "00000, 55555"
    )
    , GENDER(
        "<b>Boy or girl:</b>",
        {
            {Gender::BOY, "boy", "Boy"},
            {Gender::GIRL, "girl", "Girl"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Gender::BOY
    )
    , PLAYER_NAME(
        false,
        "<b>Your name:</b><br>Up to 7 characters. Empty: the name that the game proposes. "
        "Typing a name needs the English game.",
        LockMode::LOCK_WHILE_RUNNING,
        "", "RED"
    )
    , PICTURES_PER_SECOND_OPTION(
        "<b>Pictures per Second:</b><br>59.7275 on a Game Boy Advance and in most emulators. "
        "Set 60 if your emulator or device follows a screen of 60 Hz.",
        LockMode::LOCK_WHILE_RUNNING,
        PICTURES_PER_SECOND, 50, 70
    )
    , GO_HOME_WHEN_DONE(false)
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATION_FOUND("Trainer ID found", true, true, ImageAttachmentMode::JPG, {"Notifs", "Showcase"})
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_FOUND,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(GAME);
    PA_ADD_OPTION(TRAINER_IDS);
    PA_ADD_OPTION(GENDER);
    PA_ADD_OPTION(PLAYER_NAME);
    PA_ADD_OPTION(PICTURES_PER_SECOND_OPTION);
    PA_ADD_OPTION(SIDS_DISPLAY);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
    TrainerIdFinder::on_config_value_changed(this);
    GAME.add_listener(*this);
}
void TrainerIdFinder::on_config_value_changed(void*){
    //  Ruby and Sapphire have a list of names: the first one is taken.
    PLAYER_NAME.set_visibility(GAME == Game::EMERALD ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
}



namespace{

using Stats = TrainerIdFinder_Descriptor::Stats;

//  A player's name (PLAYER_NAME_LENGTH).
const int NAME_LENGTH = 7;

//  A try without the two waits, in seconds.
const double SECONDS_PER_TRY = 100;

//  The talk goes on with an A or B every 40 pictures: held for 26, which makes
//  the text run faster, and up for 14.
const int TALK_HOLD = 26;
const int TALK_UP = 14;
const int TALK_PERIOD = TALK_HOLD + TALK_UP;

//  The end of the talk of Ruby and Sapphire. Slower, so that learn_introduction()
//  can tell which press was the last one.
const int END_HOLD = 40;
const int END_UP = 20;
const int END_PERIOD = END_HOLD + END_UP;

//  A few more presses than the talk takes: the menu ignores them.
const int SPARE_PRESSES = 6;

//  Emerald: the numbers between the pictures on which the name's screen and the
//  text box got black, and the one that becomes the SID. After the text box the
//  player gets small in 48 pictures and white in 23, and the new game begins.
const double SID_AFTER_BLACK = 54;
const size_t SID_CANDIDATES = 15;


//  Buttons at whole pictures of the game from the first one. The queue gets
//  milliseconds that are rounded from the start, so that nothing adds up.
class PictureRow{
public:
    explicit PictureRow(double pictures_per_second)
        : m_milliseconds(1000 / pictures_per_second)
    {}

    int pictures() const{ return m_pictures; }
    double milliseconds() const{ return m_pictures * m_milliseconds; }

    template <typename ButtonType>
    void press(ButtonType button, int hold, int up){
        const int64_t start = std::llround(m_pictures * m_milliseconds);
        const int64_t end = std::llround((m_pictures + hold) * m_milliseconds);
        m_row.press(static_cast<double>(start), button, end - start);
        m_pictures += hold + up;
    }
    void wait(int pictures){
        m_pictures += pictures;
    }
    void run(ProControllerContext& context) const{
        m_row.run(context, milliseconds());
    }

private:
    const double m_milliseconds;
    TimedPresses m_row;
    int m_pictures = 0;
};


//  What the introduction takes, in presses and pictures.
struct Introduction{
    //  The message of a dry battery comes before the menu.
    bool battery_message = false;
    //  The B presses until the menu BOY / GIRL. 0: not known yet.
    int talk_presses = 0;
    //  From BOY / GIRL until the text about the name has been printed.
    int name_text = 200;
    //  Ruby and Sapphire: the A presses from the name to the last page. The
    //  one after them ends the introduction.
    int end_presses = 0;
};

//  What a person asked for that is the same in every try.
struct NewGame{
    bool emerald = true;
    bool girl = false;
    std::vector<NamingScreen::Press> name;
    double pictures_per_second = PICTURES_PER_SECOND;
};


//  From anywhere in the game to the menu with CONTINUE, or to the message of a
//  dry battery before it.
void to_load_menu(PictureRow& row){
    row.press(BUTTON_B | BUTTON_A | BUTTON_MINUS | BUTTON_PLUS, 22, 86);
    const Milliseconds mash = GameSettings::instance().SELECT_BUTTON_MASH0;
    const int presses = std::max(1, static_cast<int>(mash.count() / 200));
    for (int c = 0; c < presses; c++){
        row.press(BUTTON_MINUS, 6, 6);
    }
    row.wait(60);
    row.press(BUTTON_A, 10, 290);
}
void close_battery_message(PictureRow& row){
    //  Two pages. Only A closes the second one, and on the menu it would load
    //  the save: so no more than two, each when its page has long been printed.
    row.wait(120);
    row.press(BUTTON_A, 10, 290);
    row.press(BUTTON_A, 10, 110);
}
void to_birch(PictureRow& row, const Introduction& introduction){
    if (introduction.battery_message){
        close_battery_message(row);
    }
    row.press(DPAD_DOWN, 10, 36);
    row.press(BUTTON_A, 10, 36);
}
void choose_gender(PictureRow& row, bool girl){
    if (girl){
        //  Twice: the cursor stays on GIRL, and one of them can get lost.
        row.press(DPAD_DOWN, 8, 60);
        row.press(DPAD_DOWN, 8, 60);
    }
    row.press(BUTTON_A, 10, 0);
}

void press_key(PictureRow& row, NamingScreen::Press press){
    switch (press){
    case NamingScreen::Press::A:
        row.press(BUTTON_A, 5, 21);
        return;
    case NamingScreen::Press::B:
        row.press(BUTTON_B, 5, 13);
        return;
    case NamingScreen::Press::SELECT:
        row.press(BUTTON_MINUS, 5, 54);
        return;
    case NamingScreen::Press::START:
        row.press(BUTTON_PLUS, 5, 30);
        return;
    case NamingScreen::Press::UP:
        row.press(DPAD_UP, 5, 11);
        return;
    case NamingScreen::Press::DOWN:
        row.press(DPAD_DOWN, 5, 11);
        return;
    case NamingScreen::Press::LEFT:
        row.press(DPAD_LEFT, 5, 11);
        return;
    case NamingScreen::Press::RIGHT:
        row.press(DPAD_RIGHT, 5, 11);
        return;
    }
}


[[noreturn]] void fail(SingleSwitchProgramEnvironment& env, std::string message){
    OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::NO_ERROR_REPORT, std::move(message), env.console);
}


//  Goes through a new game once and looks how long it takes: up to the naming
//  screen, or to the end of the introduction (Ruby and Sapphire).
void learn_introduction(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    Introduction& introduction, const NewGame& game
){
    env.log("Looking how long the introduction takes, once.", COLOR_BLUE);

    //  A new game takes over the text speed of the save. Without a save, the
    //  menu has NEW GAME and OPTION, and DOWN would choose the options.
    bool has_save = false;
    for (int attempt = 0; attempt < 2 && !has_save; attempt++){
        {
            PictureRow row(game.pictures_per_second);
            to_load_menu(row);
            row.run(context);
            context.wait_for_all_requests();
        }
        introduction.battery_message = false;
        for (int look = 0; look < 15 && !has_save; look++){
            VideoSnapshot screen = env.console.video().snapshot();
            if (screen && !introduction.battery_message && BatteryDryDetector(COLOR_BLUE).detect(screen)){
                env.log("The game says that its battery is dry.", COLOR_BLUE);
                introduction.battery_message = true;
                PictureRow row(game.pictures_per_second);
                close_battery_message(row);
                row.run(context);
                context.wait_for_all_requests();
                continue;
            }
            has_save = screen && LoadMenuDetector(COLOR_RED).detect(screen) && load_menu_has_save(screen);
            context.wait_for(200ms);
        }
    }
    if (!has_save){
        throw UserSetupError(
            env.console,
            "No menu with CONTINUE after a soft reset. A new game takes over the text speed of the save that is there, so "
            "there has to be one: start a game, set Text Speed to Fast in the options, save, and start the program again. "
            "If there is a save, check that the game is on the screen, that Device in the Game Settings is right, and that "
            "the program's buttons reach the game."
        );
    }

    {
        PictureRow row(game.pictures_per_second);
        to_birch(row, Introduction());
        row.run(context);
        context.wait_for_all_requests();
    }
    const WallClock start = current_time();
    {
        GenderMenuWatcher menu;
        const int ret = run_until<ProControllerContext>(
            env.console, context,
            [&](ProControllerContext& subcontext){
                PictureRow row(game.pictures_per_second);
                for (int c = 0; c < 180; c++){
                    row.press(BUTTON_B, TALK_HOLD, TALK_UP);
                }
                row.run(subcontext);
            },
            {menu}
        );
        if (ret < 0){
            fail(env, "PROF. BIRCH's question \"Are you a boy? Or are you a girl?\" did not come in two minutes.");
        }
    }
    const double talk = static_cast<double>(std::chrono::duration_cast<Milliseconds>(current_time() - start).count());
    const double picture = 1000 / game.pictures_per_second;
    const int talk_presses = static_cast<int>(std::ceil(talk / picture / TALK_PERIOD)) + SPARE_PRESSES;

    {
        PictureRow row(game.pictures_per_second);
        row.wait(30);
        choose_gender(row, game.girl);
        row.wait(introduction.name_text);
        row.run(context);
        context.wait_for_all_requests();
    }
    if (game.emerald){
        for (int extra = 0; ; extra++){
            NamingScreenWatcher naming_screen;
            const int ret = run_until<ProControllerContext>(
                env.console, context,
                [&](ProControllerContext& subcontext){
                    PictureRow row(game.pictures_per_second);
                    row.press(BUTTON_B, 10, 140);
                    row.run(subcontext);
                },
                {naming_screen}
            );
            if (ret >= 0){
                introduction.name_text += extra * 150;
                break;
            }
            if (extra >= 4){
                fail(env, "The screen to type your name on did not come after PROF. BIRCH's question.");
            }
        }
    }else{
        NewGameTimesWatcher end(false);
        const WallClock from = current_time();
        const int ret = run_until<ProControllerContext>(
            env.console, context,
            [&](ProControllerContext& subcontext){
                PictureRow row(game.pictures_per_second);
                row.press(DPAD_DOWN, 10, 20);
                for (int c = 0; c < 60; c++){
                    row.press(BUTTON_A, END_HOLD, END_UP);
                }
                row.run(subcontext);
            },
            {end}
        );
        if (ret < 0){
            fail(env, "PROF. BIRCH's talk did not end after the name was chosen.");
        }
        //  The text box is black 15 pictures after the press that ended the talk, and the picture gets here some
        //  hundredths of a second later: a third of the time between two presses in all.
        const double pictures = static_cast<double>(
            std::chrono::duration_cast<Milliseconds>(end.text_black() - from).count()
        ) / picture - 30 - 15;
        introduction.end_presses = std::max(1, static_cast<int>(std::floor(pictures / END_PERIOD)));
        env.log(
            "The end of the talk takes " + std::to_string(introduction.end_presses) + " presses and one more.", COLOR_BLUE
        );
    }
    introduction.talk_presses = talk_presses;
    env.log(
        "PROF. BIRCH's talk takes " + std::to_string(static_cast<int>(talk / 1000 + 0.5)) + " seconds: " +
        std::to_string(talk_presses) + " presses. Then " +
        std::to_string(static_cast<int>(introduction.name_text * picture)) + " ms until the name."
    );
}


//  In the truck after the introduction: the Trainer Card, and its ID.
uint16_t read_id_in_truck(SingleSwitchProgramEnvironment& env, ProControllerContext& context, const NewGame& game){
    //  START does nothing until the truck has stopped, after 15 seconds.
    const StartMenuState STATE = StartMenuState::PRE_POKEMON;
    const WallClock deadline = current_time() + 60s;
    bool open = false;
    while (!open){
        if (current_time() > deadline){
            fail(env, "The START menu did not open in the truck.");
        }
        pbf_press_button(context, BUTTON_PLUS, 100ms, 0ms);
        context.wait_for_all_requests();
        for (int look = 0; look < 6 && !open; look++){
            context.wait_for(150ms);
            VideoSnapshot screen = env.console.video().snapshot();
            open = screen && StartMenuDetector(COLOR_RED, STATE).detect(screen);
        }
    }
    //  BAG, the player, SAVE, OPTION, EXIT. Never A on anything but the player.
    bool chosen = false;
    for (int c = 0; c < 10 && !chosen; c++){
        for (int look = 0; look < 3 && !chosen; look++){
            context.wait_for(150ms);
            VideoSnapshot screen = env.console.video().snapshot();
            chosen = screen && StartMenuSlotDetector(COLOR_RED, StartMenuSlot::TRAINER, STATE).detect(screen);
        }
        if (!chosen){
            pbf_press_dpad(context, DPAD_DOWN, 80ms, 170ms);
            context.wait_for_all_requests();
        }
    }
    if (!chosen){
        fail(env, "The player's name could not be chosen in the START menu.");
    }
    pbf_press_button(context, BUTTON_A, 100ms, 900ms);
    context.wait_for_all_requests();

    //  The same number twice: the first one can be from a picture that is still being drawn.
    const DigitFont font = game.emerald ? DigitFont::EMERALD : DigitFont::RUBY_SAPPHIRE;
    std::optional<uint16_t> last;
    for (int look = 0; look < 30; look++){
        VideoSnapshot screen = env.console.video().snapshot();
        const std::optional<uint16_t> tid = screen ? read_trainer_id(env.logger(), screen, font) : std::nullopt;
        if (tid && last == tid){
            return *tid;
        }
        last = tid;
        context.wait_for(200ms);
    }
    fail(env, "The Trainer ID could not be read from the Trainer Card.");
}


//  The pictures from the reset to the B that opens the naming screen, or to the
//  DOWN that chooses a name (Ruby and Sapphire).
void to_name(PictureRow& row, const Introduction& introduction, const NewGame& game, int opening){
    to_load_menu(row);
    to_birch(row, introduction);
    for (int c = 0; c < introduction.talk_presses; c++){
        row.press(BUTTON_B, TALK_HOLD, TALK_UP);
    }
    row.wait(30);
    choose_gender(row, game.girl);
    row.wait(introduction.name_text + opening);
}

//  Emerald: a new game with these waits. Throws OperationFailedException when
//  it does not get to the Trainer Card. "sid_numbers": the random numbers from
//  the Trainer ID to the secret ID, as far as the picture tells.
uint16_t try_emerald(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    const Introduction& introduction, const NewGame& game, const TrainerIdTiming::Moment& moment,
    double& sid_numbers
){
    //  The screen fades in for about half a second and takes no buttons then.
    const int FADE = 60;
    PictureRow row(game.pictures_per_second);
    to_name(row, introduction, game, moment.opening);
    const double opens = row.milliseconds();
    row.press(BUTTON_B, 10, FADE + 110);
    for (NamingScreen::Press press : game.name){
        press_key(row, press);
    }
    row.wait(moment.wait);
    row.press(BUTTON_PLUS, 5, 30);
    row.press(BUTTON_A, 5, 95);
    for (int c = 0; c < 90; c++){
        row.press(BUTTON_A, TALK_HOLD, TALK_UP);
    }

    context.wait_for_all_requests();
    const WallClock start = current_time();
    //  The check is over before START is pressed.
    NamingScreenMissing missing(
        start + Milliseconds(static_cast<int64_t>(opens)),
        start + Milliseconds(static_cast<int64_t>(opens + (FADE + 80) * 1000 / game.pictures_per_second))
    );
    NewGameTimesWatcher times(true, start + Milliseconds(static_cast<int64_t>(opens)));
    const int ret = run_until<ProControllerContext>(
        env.console, context,
        [&](ProControllerContext& subcontext){
            row.run(subcontext);
        },
        {missing, times}
    );
    if (ret == 0){
        fail(env, "The screen to type your name on did not come when it should.");
    }
    if (ret != 1){
        fail(env, "PROF. BIRCH's talk did not end after the name.");
    }
    sid_numbers = static_cast<double>(
        std::chrono::duration_cast<Milliseconds>(times.text_black() - times.name_black()).count()
    ) * game.pictures_per_second / 1000 + SID_AFTER_BLACK;
    return read_id_in_truck(env, context, game);
}

//  Ruby and Sapphire: the presses up to the last page of the talk, and the
//  pictures until the earliest last press.
PictureRow to_last_page(const Introduction& introduction, const NewGame& game){
    PictureRow row(game.pictures_per_second);
    to_name(row, introduction, game, 0);
    row.press(DPAD_DOWN, 10, 20);
    for (int c = 0; c < introduction.end_presses; c++){
        row.press(BUTTON_A, END_HOLD, END_UP);
    }
    row.wait(60);
    return row;
}
uint16_t try_ruby_sapphire(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    const Introduction& introduction, const NewGame& game, double pictures
){
    PictureRow row = to_last_page(introduction, game);
    row.wait(static_cast<int>(std::lround(pictures)) - row.pictures());
    row.press(BUTTON_A, 10, 0);

    context.wait_for_all_requests();
    const WallClock last_press = current_time() + Milliseconds(static_cast<int64_t>(pictures * 1000 / game.pictures_per_second));
    //  The last page has been on the screen for a second then.
    NewGameTimesWatcher end(false, last_press - 900ms);
    const int ret = run_until<ProControllerContext>(
        env.console, context,
        [&](ProControllerContext& subcontext){
            row.run(subcontext);
            subcontext.wait_for_all_requests();
            subcontext.wait_for(5s);
        },
        {end}
    );
    if (ret < 0){
        fail(env, "The introduction did not end with the last press.");
    }
    if (end.text_black() < last_press){
        fail(env, "The introduction ended before the last press.");
    }
    return read_id_in_truck(env, context, game);
}



//  ---- What was learned, kept in the settings folder -------------------------

std::string learned_path(){
    return SETTINGS_PATH() + "PokemonRSE-TrainerIdFinder.json";
}

JsonObject read_learned(){
    if (!Filesystem::exists(learned_path())){
        return JsonObject();
    }
    try{
        JsonValue json = load_json_file(learned_path());
        JsonObject* object = json.to_object();
        if (object != nullptr){
            return std::move(*object);
        }
    }catch (...){}
    return JsonObject();
}

//  What a try's timing depends on, besides the game and the console.
std::string learned_key(const NewGame& game, const std::string& name){
    return std::string("1, ") + (game.emerald ? "emerald" : "ruby-sapphire") + ", " + (game.girl ? "girl" : "boy") +
        ", \"" + name + "\", " +
        std::to_string(static_cast<Milliseconds>(GameSettings::instance().SELECT_BUTTON_MASH0).count()) + " ms, " +
        std::to_string(game.pictures_per_second);
}

struct Learned{
    Introduction introduction;
    //  Emerald.
    std::vector<TrainerIdTiming::Try> tries;
    std::vector<double> sid_numbers;
    //  Ruby and Sapphire.
    std::vector<double> offsets;
};

//  The newest are enough.
const size_t MOST_TRIES = 3000;
const size_t MOST_NUMBERS = 200;

std::vector<double> numbers_of(const JsonObject& entry, const std::string& key){
    std::vector<double> ret;
    const JsonArray* array = entry.get_array(key);
    if (array != nullptr){
        for (const JsonValue& value : *array){
            double number = 0;
            if (value.read_float(number) && std::abs(number) < 100000){
                ret.emplace_back(number);
            }
        }
    }
    return ret;
}
JsonArray to_array(const std::vector<double>& numbers){
    JsonArray ret;
    for (size_t c = numbers.size() > MOST_NUMBERS ? numbers.size() - MOST_NUMBERS : 0; c < numbers.size(); c++){
        ret.push_back(numbers[c]);
    }
    return ret;
}

Learned load_learned(const std::string& key){
    Learned learned;
    const JsonObject saved = read_learned();
    const JsonObject* entry = saved.get_object(key);
    if (entry == nullptr){
        return learned;
    }
    const int64_t talk_presses = entry->get_integer_default("TalkPresses", 0);
    const int64_t name_text = entry->get_integer_default("NameText", 0);
    const int64_t end_presses = entry->get_integer_default("EndPresses", 0);
    if (talk_presses < 1 || talk_presses > 400 || name_text < 1 || name_text > 2000 || end_presses < 0 || end_presses > 100){
        return learned;
    }
    learned.introduction.battery_message = entry->get_boolean_default("BatteryMessage", false);
    learned.introduction.talk_presses = static_cast<int>(talk_presses);
    learned.introduction.name_text = static_cast<int>(name_text);
    learned.introduction.end_presses = static_cast<int>(end_presses);
    learned.sid_numbers = numbers_of(*entry, "SidNumbers");
    learned.offsets = numbers_of(*entry, "Offsets");
    const JsonArray* tries = entry->get_array("Tries");
    if (tries == nullptr){
        return learned;
    }
    for (const JsonValue& value : *tries){
        const JsonArray* item = value.to_array();
        if (item == nullptr || item->size() != 3){
            continue;
        }
        int64_t numbers[3] = {-1, -1, -1};
        for (size_t c = 0; c < 3; c++){
            (*item)[c].read_integer(numbers[c]);
        }
        if (numbers[0] < 0 || numbers[0] >= TrainerIdTiming::OPENINGS ||
            numbers[1] < 0 || numbers[1] >= TrainerIdTiming::WAITS ||
            numbers[2] < 0 || numbers[2] > 65535
        ){
            continue;
        }
        learned.tries.emplace_back(TrainerIdTiming::Try{
            {static_cast<int>(numbers[0]), static_cast<int>(numbers[1])}, static_cast<uint16_t>(numbers[2])
        });
    }
    return learned;
}

void save_learned(Logger& logger, const std::string& key, const Learned& learned){
    const std::vector<TrainerIdTiming::Try>& tries = learned.tries;
    JsonArray list;
    for (size_t c = tries.size() > MOST_TRIES ? tries.size() - MOST_TRIES : 0; c < tries.size(); c++){
        JsonArray item;
        item.push_back(static_cast<int64_t>(tries[c].moment.opening));
        item.push_back(static_cast<int64_t>(tries[c].moment.wait));
        item.push_back(static_cast<int64_t>(tries[c].tid));
        list.push_back(std::move(item));
    }
    JsonObject entry;
    entry["BatteryMessage"] = learned.introduction.battery_message;
    entry["TalkPresses"] = static_cast<int64_t>(learned.introduction.talk_presses);
    entry["NameText"] = static_cast<int64_t>(learned.introduction.name_text);
    entry["EndPresses"] = static_cast<int64_t>(learned.introduction.end_presses);
    entry["Tries"] = std::move(list);
    entry["SidNumbers"] = to_array(learned.sid_numbers);
    entry["Offsets"] = to_array(learned.offsets);
    try{
        JsonObject saved = read_learned();
        saved[key] = std::move(entry);
        JsonValue(std::move(saved)).dump(learned_path());
    }catch (...){
        logger.log("What was learned could not be kept: the settings folder cannot be written.", COLOR_ORANGE);
    }
}


//  The presses that type the name. Throws UserSetupError when the game's
//  keyboard cannot. (It is the same keyboard as in FireRed and LeafGreen.)
std::vector<NamingScreen::Press> name_presses(Logger& logger, const std::string& name){
    std::vector<NamingScreen::Press> presses;
    if (name.empty()){
        return presses;
    }
    std::u32string characters;
    bool good = name.size() <= static_cast<size_t>(NAME_LENGTH) && name.find_first_not_of(' ') != std::string::npos;
    for (char c : name){
        const unsigned char byte = static_cast<unsigned char>(c);
        good &= byte < 128 && NamingScreen::can_type(static_cast<char32_t>(byte));
        characters += static_cast<char32_t>(byte);
    }
    std::vector<NamingScreen::TypingStep> steps;
    if (good){
        steps = NamingScreen::typing_steps(characters, NAME_LENGTH, NamingScreen::Keys());
    }
    if (steps.empty()){
        throw UserSetupError(
            logger,
            "\"Your name\" cannot be typed in the game: up to 7 letters, digits and the signs of its keyboard."
        );
    }
    for (const NamingScreen::TypingStep& step : steps){
        presses.insert(presses.end(), step.presses.begin(), step.presses.end());
    }
    return presses;
}

double middle_of(std::vector<double> numbers){
    std::sort(numbers.begin(), numbers.end());
    return numbers[numbers.size() / 2];
}

std::string minutes_text(double pictures, double pictures_per_second){
    const int64_t seconds = std::llround(pictures / pictures_per_second);
    return seconds < 120 ? std::to_string(seconds) + " seconds" : std::to_string((seconds + 30) / 60) + " minutes";
}


}   //  namespace



void TrainerIdFinder::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    Stats& stats = env.current_stats<Stats>();

    std::vector<uint16_t> targets;
    {
        std::string error;
        if (!PokemonFRLG::parse_trainer_ids(TRAINER_IDS, targets, error)){
            throw UserSetupError(env.console, "Trainer IDs: " + error);
        }
    }

    NewGame game;
    game.emerald = GAME == Game::EMERALD;
    game.girl = GENDER == Gender::GIRL;
    game.pictures_per_second = PICTURES_PER_SECOND_OPTION;
    const std::string name = game.emerald ? static_cast<std::string>(PLAYER_NAME) : std::string();
    game.name = name_presses(env.console, name);

    SIDS_DISPLAY.reset();
    home_black_border_check(env.console, context);

    const std::string key = learned_key(game, name);
    Learned learned = load_learned(key);
    auto search = std::make_unique<TrainerIdSearch>(targets, SECONDS_PER_TRY, learned.tries);
    DryBatteryTiming dry_battery;
    dry_battery.set_offsets(learned.offsets);
    env.log(
        "Looking for " + (targets.size() == 1 ? "Trainer ID " + trainer_id_text(targets[0]) : std::to_string(targets.size()) + " Trainer IDs") +
        ". New games that taught the timing before: " +
        std::to_string(game.emerald ? learned.tries.size() : learned.offsets.size()) + ".",
        COLOR_BLUE
    );

    //  The presses change, and so do the IDs that they give.
    auto forget = [&]{
        search = std::make_unique<TrainerIdSearch>(targets, SECONDS_PER_TRY, std::vector<TrainerIdTiming::Try>());
        learned.tries.clear();
        learned.sid_numbers.clear();
        learned.offsets.clear();
        dry_battery.set_offsets({});
    };

    bool look_again = learned.introduction.talk_presses == 0;
    int lost_in_a_row = 0;
    int strange_in_a_row = 0;
    uint16_t found = 0;
    IdPair found_dry;
    while (true){
        env.update_stats();
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);

        uint16_t tid = 0;
        double sid_numbers = 0;
        double pictures = 0;
        TrainerIdTiming::Choice choice;
        bool complete = false;
        try{
            if (look_again){
                Introduction now;
                learn_introduction(env, context, now, game);
                look_again = false;
                //  The presses that were enough still are: then they stay as
                //  they were, and what was learned with them still holds.
                Introduction& before = learned.introduction;
                if (now.talk_presses - SPARE_PRESSES >= before.talk_presses || now.name_text > before.name_text ||
                    now.end_presses != before.end_presses || now.battery_message != before.battery_message
                ){
                    before = now;
                    forget();
                }
            }
            if (game.emerald){
                choice = search->next();
                env.log(
                    "New game " + std::to_string(stats.games + 1) + ": the name's screen opens " +
                    std::to_string(choice.moment.opening) + " pictures later and stays " +
                    std::to_string(choice.moment.wait) + " pictures longer. Estimated chance: 1 in " +
                    std::to_string(static_cast<int64_t>(std::llround(1 / std::max(choice.chance, 1e-6)))) + "."
                );
                tid = try_emerald(env, context, learned.introduction, game, choice.moment, sid_numbers);
            }else{
                const double earliest = to_last_page(learned.introduction, game).pictures();
                pictures = earliest;
                //  The first one only tells how the pictures and the random numbers go together.
                if (dry_battery.learned()){
                    const std::optional<DryBatteryTiming::Plan> plan = dry_battery.next(targets, earliest);
                    if (!plan){
                        throw UserSetupError(
                            env.console,
                            "None of these Trainer IDs comes within two hours after a reset. Add more IDs, or use a ?."
                        );
                    }
                    pictures = plan->pictures;
                    env.log(
                        "New game " + std::to_string(stats.games + 1) + ": Trainer ID " + trainer_id_text(plan->ids.tid) +
                        " is due " + minutes_text(pictures, game.pictures_per_second) + " after the reset."
                    );
                }else{
                    env.log("New game " + std::to_string(stats.games + 1) + ": to learn the timing.");
                }
                tid = try_ruby_sapphire(env, context, learned.introduction, game, pictures);
            }
            complete = true;
        }catch (OperationFailedException& e){
            env.log("This try is lost: " + e.message(), COLOR_ORANGE);
        }

        if (!complete){
            stats.lost++;
            lost_in_a_row++;
            if (lost_in_a_row >= 9){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "Nine new games in a row did not get to the Trainer Card. Check that Game and Pictures per Second are "
                    "right, that the save has Text Speed: Fast, and that the program's buttons reach the game.",
                    env.console
                );
            }
            if (lost_in_a_row == 3){
                look_again = true;
            }
            if (lost_in_a_row == 6){
                //  The introduction is as long as before, and still it goes
                //  wrong: more time for everything.
                learned.introduction.talk_presses += 5;
                learned.introduction.name_text += 60;
                forget();
            }
            continue;
        }
        lost_in_a_row = 0;
        stats.games++;

        if (game.emerald){
            if (!search->add(TrainerIdTiming::Try{choice.moment, tid})){
                env.log(
                    "What was learned before does not fit this game: another version, console or controller. Starting over.",
                    COLOR_ORANGE
                );
            }
            learned.tries = search->timing().tries();
            learned.sid_numbers.emplace_back(sid_numbers);
        }else{
            const bool known = dry_battery.add(pictures, tid);
            learned.offsets = dry_battery.offsets();
            strange_in_a_row = known ? 0 : strange_in_a_row + 1;
            if (!known){
                env.log(
                    "Trainer ID " + trainer_id_text(tid) + " is not one that a dry battery gives around this moment.", COLOR_ORANGE
                );
                if (strange_in_a_row == 2 && !learned.offsets.empty()){
                    forget();
                }
                if (strange_in_a_row >= 3){
                    throw UserSetupError(
                        env.console,
                        "The Trainer IDs do not come from the random numbers of a dry battery (seed 05A0). The clock of this "
                        "cartridge or emulator runs: then Ruby and Sapphire start differently every minute, and this program "
                        "cannot aim. In an emulator, switch its real-time clock off."
                    );
                }
            }
        }
        save_learned(env.logger(), key, learned);

        const uint16_t closest = search->timing().closest_target(tid);
        if (tid == closest){
            found = tid;
            if (!game.emerald){
                const uint32_t middle = static_cast<uint32_t>(std::max(1.0, std::round(pictures + dry_battery.offset())));
                const std::vector<IdPair> ways = dry_battery_ids_with(tid, middle - std::min(middle - 1, 60u), middle + 60, 1);
                found_dry = ways.empty() ? IdPair() : ways[0];
            }
            break;
        }
        env.log(
            "Trainer ID " + trainer_id_text(tid) + (
                game.emerald
                    ? ": " + std::to_string(trainer_id_distance(tid, closest)) + " away from " + trainer_id_text(closest) + "."
                    : "."
            )
        );
    }

    stats.found++;
    env.update_stats();
    env.log("Trainer ID " + trainer_id_text(found) + " after " + std::to_string(stats.games) + " new games.", COLOR_GREEN);

    std::vector<std::pair<std::string, std::string>> sids;
    if (game.emerald){
        const uint32_t middle = static_cast<uint32_t>(std::max(1.0, std::round(middle_of(learned.sid_numbers))));
        for (const IdPair& ids : emerald_sids(found, middle, SID_CANDIDATES)){
            sids.emplace_back(std::to_string(ids.advance) + " Advances", trainer_id_text(ids.sid));
        }
    }else if (found_dry.advance != 0){
        sids.emplace_back(std::to_string(found_dry.advance) + " Advances", trainer_id_text(found_dry.sid));
    }
    SIDS_DISPLAY.set(found, sids);
    //  With its zeros in front.
    SIDS_DISPLAY.tid.set(trainer_id_text(found));
    for (const auto& sid : sids){
        env.log("Possible SID: " + sid.second + " (" + sid.first + ")");
    }

    sids.insert(sids.begin(), {"Trainer ID", trainer_id_text(found)});
    sids.emplace_back("Not saved yet", "Save the game yourself to keep it: that replaces the save that is there.");
    send_program_notification(
        env, NOTIFICATION_FOUND, COLOR_GREEN,
        "Trainer ID found", sids, "",
        env.console.video().snapshot(), true
    );

    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}



}
}
}

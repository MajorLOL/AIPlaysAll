/*  Trainer ID Finder
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A try, in frames from the soft reset (oak_speech.c, naming_screen.c):
 *
 *      A+B+SELECT+START    the soft reset
 *      SELECT, SELECT...   to "Press Start", as in the other programs
 *      B                   the end of the title's animation. An A does that
 *                          too, and then does not open the menu
 *      A                   the load menu
 *      DOWN, A             NEW GAME
 *      A, A...             the pages of the controls guide and of Pikachu's
 *                          introduction (there B goes a page back)
 *      B, B...             Oak's talk. The menu BOY / GIRL ignores B, so a few
 *                          more than needed do no harm
 *      (DOWN) A            BOY or GIRL
 *      B                   "Let's begin with your name." when it has been
 *                          printed: the naming screen opens, its timer starts
 *      B, B...             the name that the game proposes away
 *      the name            nothing for the name that the game proposes: an
 *                          empty field keeps it
 *      START, A            OK: the timer stops, that is the Trainer ID
 *
 *  Nothing in there waits for the picture, because the time from a picture to
 *  the next press is never twice the same: the presses go out as one row, at
 *  whole frames from the first one. How many presses Oak's talk takes depends
 *  on the language and the text speed: learn_introduction() looks once.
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
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_LoadMenuDetector.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_NamingScreenText.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_SelectionArrowDetector.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Navigation.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Settings.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryNewGame.h"
#include "PokemonFRLG_RngCalibration.h"
#include "PokemonFRLG_HardReset.h"
#include "PokemonFRLG_SidHelper.h"
#include "PokemonFRLG_TrainerIdFinder.h"
#include "PokemonFRLG_TrainerIdTiming.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

using namespace std::chrono_literals;


TrainerIdFinder_Descriptor::TrainerIdFinder_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonFRLG:TrainerIdFinder",
        Pokemon::STRING_POKEMON + " FRLG", "Trainer ID Finder",
        "",
        "Start new games until one gets the Trainer ID you want, such as 00000 or 55555, "
        "and list the secret IDs that can go with it.",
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

TrainerIdFinder::TrainerIdFinder()
    : HOW_TO(
        "<b>Setup:</b><br>There has to be a save, with Text Speed: Fast and Button Mode: Help in the game options: "
        "a new game takes them over. Start the program in the game."
        "<br>The program never saves, so that save stays until you save the new game yourself. When the ID is found, "
        "the program stops on the Trainer Card."
        "<br>On average, one ID takes 70 to 350 new games of a minute and a half: 2 to 9 hours. One search in ten takes "
        "more than twice as long. That was calculated, not measured on a console. More IDs, or a ?, go faster. "
        "What the program learns is kept for the next time."
    )
    , LANGUAGE(
        "<b>Game Language:</b>",
        {
            Language::English,
            Language::Japanese,
            Language::Spanish,
            Language::French,
            Language::German,
            Language::Italian,
        },
        LockMode::LOCK_WHILE_RUNNING,
        true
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
    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(TRAINER_IDS);
    PA_ADD_OPTION(GENDER);
    PA_ADD_OPTION(PLAYER_NAME);
    PA_ADD_OPTION(SIDS_DISPLAY);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}



namespace{

using Stats = TrainerIdFinder_Descriptor::Stats;

//  The secret ID is set as early as SID Helper can: the least advances it
//  takes, and an odd number.
const uint32_t SID_ADVANCES = 2275;
const uint8_t SID_CANDIDATES = 5;

//  A player's name (PLAYER_NAME_LENGTH).
const int NAME_LENGTH = 7;

//  A try without the two waits, in seconds.
const double SECONDS_PER_TRY = 90;

//  Oak's talk goes on with an A or B every 40 frames: held for 26, which
//  makes the text run faster, and up for 14.
const int TALK_HOLD = 26;
const int TALK_UP = 14;
const int TALK_PERIOD = TALK_HOLD + TALK_UP;


//  The buttons at whole frames from the first one: each time is rounded from
//  the start, so that the parts of a millisecond do not add up. Without a
//  context nothing is pressed, only counted.
class FrameRow{
public:
    FrameRow() = default;
    FrameRow(ProControllerContext& context)
        : m_context(&context)
    {}

    int frames() const{ return m_frames; }

    void press(Button button, int hold, int up){
        const Milliseconds held = step(hold);
        const Milliseconds after = step(up);
        if (m_context != nullptr){
            pbf_press_button(*m_context, button, held, after);
        }
    }
    void press(DpadPosition direction, int hold, int up){
        const Milliseconds held = step(hold);
        const Milliseconds after = step(up);
        if (m_context != nullptr){
            pbf_press_dpad(*m_context, direction, held, after);
        }
    }
    void wait(int frames){
        const Milliseconds time = step(frames);
        if (m_context != nullptr && time > 0ms){
            pbf_wait(*m_context, time);
        }
    }

    static Milliseconds duration(int frames){
        return Milliseconds((int64_t)std::llround(frames * FRLG_FRAME_DURATION));
    }

private:
    Milliseconds step(int frames){
        const Milliseconds before = duration(m_frames);
        m_frames += frames;
        return duration(m_frames) - before;
    }

    ProControllerContext* m_context = nullptr;
    int m_frames = 0;
};


//  A few more presses than Oak's talk takes: the menu ignores them.
const int SPARE_PRESSES = 6;

//  What the introduction takes, in presses and frames.
struct Introduction{
    //  The A presses for the pages before Oak: 6 pages, with a few seconds of
    //  fading in between.
    int page_presses = 26;
    //  The B presses until the menu BOY / GIRL. 0: not known yet.
    int talk_presses = 0;
    //  From BOY / GIRL until "What is it?" has been printed.
    int name_text = 180;
};

//  What a person asked for that is the same in every try.
struct NewGame{
    bool girl = false;
    std::vector<NamingScreen::Press> name;
    SidTiming sid;
};


NamingScreen::Pixel game_pixels(const ImageViewRGB32& game){
    return NamingScreen::game_pixels(game.data(), game.bytes_per_row(), game.width(), game.height());
}
ImageViewRGB32 game_part(const ImageViewRGB32& screen){
    return extract_box_reference(screen, GameSettings::instance().GAME_BOX);
}

//  Oak's menu BOY / GIRL (oak_speech.c, WIN_INTRO_BOYGIRL: tiles (18, 9) to
//  (27, 13)): a white window with the arrow at BOY.
class GenderMenuWatcher : public VisualInferenceCallback{
public:
    GenderMenuWatcher()
        : VisualInferenceCallback("GenderMenuWatcher")
        , m_box((144 - 1.8) / 240.0, (73 - 0.06) / 160.0, 0.0373, 0.0906)
        , m_arrow(COLOR_RED, nullptr, m_box)
    {}

    virtual void make_overlays(VideoOverlaySet& items) const override{
        items.add(COLOR_RED, GameSettings::instance().GAME_BOX.inner_to_outer(m_box));
    }
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock timestamp) override{
        if (!is_menu(frame)){
            m_since = WallClock::max();
            return false;
        }
        m_since = std::min(m_since, timestamp);
        return timestamp - m_since >= 250ms;
    }

private:
    bool is_menu(const ImageViewRGB32& frame){
        const ImageViewRGB32 game = game_part(frame);
        if (game.width() < 240 || game.height() < 160){
            return false;
        }
        const NamingScreen::Pixel pixel = game_pixels(game);
        int white = 0;
        int total = 0;
        for (int y = 74; y < 103; y += 2){
            for (int x = 154; x < 214; x += 2){
                const uint32_t p = pixel(x + 0.5, y + 0.5);
                total++;
                white += ((p >> 16) & 0xff) > 200 && ((p >> 8) & 0xff) > 200 && (p & 0xff) > 200 ? 1 : 0;
            }
        }
        return white * 100 >= total * 60 && m_arrow.detect(frame);
    }

    const ImageFloatBox m_box;
    SelectionArrowDetector m_arrow;
    WallClock m_since = WallClock::max();
};

bool is_naming_screen(const ImageViewRGB32& frame){
    const ImageViewRGB32 game = game_part(frame);
    return game.width() >= 240 && game.height() >= 160 && NamingScreen::keyboard_page(game_pixels(game)) >= 0;
}

//  Stops as soon as the naming screen is seen.
class NamingScreenWatcher : public VisualInferenceCallback{
public:
    NamingScreenWatcher()
        : VisualInferenceCallback("NamingScreenWatcher")
    {}
    virtual void make_overlays(VideoOverlaySet&) const override{}
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock) override{
        return is_naming_screen(frame);
    }
};

//  Stops when the naming screen was not seen in the time it should be there.
//  The presses go out blind: this makes sure that START, which opens the menu
//  with SAVE in a game that goes on, is never pressed anywhere else than on
//  the naming screen.
class NamingScreenMissing : public VisualInferenceCallback{
public:
    NamingScreenMissing(WallClock from, WallClock until)
        : VisualInferenceCallback("NamingScreenMissing")
        , m_from(from)
        , m_until(until)
    {}
    virtual void make_overlays(VideoOverlaySet&) const override{}
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock) override{
        if (m_seen){
            return false;
        }
        const WallClock now = current_time();
        if (now >= m_from && is_naming_screen(frame)){
            m_seen = true;
            return false;
        }
        return now >= m_until;
    }

private:
    const WallClock m_from;
    const WallClock m_until;
    bool m_seen = false;
};


//  From anywhere in the game to its load menu.
void to_load_menu(FrameRow& row){
    //  (The times of the other programs of this game.)
    row.press(BUTTON_B | BUTTON_A | BUTTON_MINUS | BUTTON_PLUS, 22, 86);
    const Milliseconds mash = GameSettings::instance().SELECT_BUTTON_MASH0;
    const int presses = std::max(1, (int)(mash.count() / 200));
    for (int c = 0; c < presses; c++){
        row.press(BUTTON_MINUS, 6, 6);
    }
    //  The title is still being drawn: the first button only ends that
    //  (title_screen.c). At "Press Start", B does nothing.
    row.press(BUTTON_B, 10, 20);
    row.press(BUTTON_A, 10, 290);
}
void to_oak(FrameRow& row, const Introduction& introduction){
    row.press(DPAD_DOWN, 10, 36);
    row.press(BUTTON_A, 10, 36);
    for (int c = 0; c < introduction.page_presses; c++){
        row.press(BUTTON_A, TALK_HOLD, TALK_UP);
    }
}
void choose_gender(FrameRow& row, bool girl){
    if (girl){
        //  Twice: the cursor stays on GIRL, and one of them can get lost.
        row.press(DPAD_DOWN, 8, 12);
        row.press(DPAD_DOWN, 8, 12);
    }
    row.press(BUTTON_A, 10, 0);
}

void press_key(FrameRow& row, NamingScreen::Press press){
    //  (The times of Box Namer.)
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


//  Goes through a new game up to the naming screen, once, and looks how long
//  it takes. Throws OperationFailedException when it does not get there.
void learn_introduction(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    Introduction& introduction, bool girl
){
    env.log("Looking how long the introduction takes, once.", COLOR_BLUE);

    //  A new game takes over the text speed of the save, and without a save
    //  it is slow. That also is what the program tells the user.
    bool has_save = false;
    for (int attempt = 0; attempt < 2 && !has_save; attempt++){
        FrameRow row(context);
        to_load_menu(row);
        context.wait_for_all_requests();
        for (int look = 0; look < 10 && !has_save; look++){
            VideoSnapshot screen = env.console.video().snapshot();
            has_save = screen && LoadMenuDetector(COLOR_RED).detect(screen) && load_menu_has_save(screen);
            context.wait_for(200ms);
        }
    }
    if (!has_save){
        throw UserSetupError(
            env.console,
            "No load menu with CONTINUE after a soft reset. A new game takes over the text speed of the save "
            "that is there, so there has to be one: start a game, set Text Speed to Fast and Button Mode to "
            "Help in the options, save, and start the program again. If there is a save, check that the game "
            "is on the screen and that the program's buttons reach it."
        );
    }

    {
        FrameRow row(context);
        to_oak(row, introduction);
        context.wait_for_all_requests();
    }
    const WallClock start = current_time();
    {
        GenderMenuWatcher menu;
        const int ret = run_until<ProControllerContext>(
            env.console, context,
            [](ProControllerContext& subcontext){
                FrameRow row(subcontext);
                for (int c = 0; c < 180; c++){
                    row.press(BUTTON_B, TALK_HOLD, TALK_UP);
                }
            },
            {menu}
        );
        if (ret < 0){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                "Oak's question \"Are you a boy? Or are you a girl?\" did not come in two minutes.",
                env.console
            );
        }
    }
    const double talk = (double)std::chrono::duration_cast<Milliseconds>(current_time() - start).count();
    const int talk_presses = (int)std::ceil(talk / FRLG_FRAME_DURATION / TALK_PERIOD) + SPARE_PRESSES;

    {
        FrameRow row(context);
        row.wait(30);
        choose_gender(row, girl);
        row.wait(introduction.name_text);
        context.wait_for_all_requests();
    }
    for (int extra = 0; ; extra++){
        NamingScreenWatcher naming_screen;
        const int ret = run_until<ProControllerContext>(
            env.console, context,
            [](ProControllerContext& subcontext){
                FrameRow row(subcontext);
                row.press(BUTTON_B, 10, 140);
            },
            {naming_screen}
        );
        if (ret >= 0){
            introduction.name_text += extra * 150;
            break;
        }
        if (extra >= 4){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                "The screen to type your name on did not come after Oak's question.",
                env.console
            );
        }
    }
    introduction.talk_presses = talk_presses;
    env.log(
        "Oak's talk takes " + std::to_string((int)(talk / 1000 + 0.5)) + " seconds: " +
        std::to_string(talk_presses) + " presses. Then " +
        std::to_string((int)(FrameRow::duration(introduction.name_text).count())) + " ms until the name."
    );
}


//  A new game with these waits, up to its Trainer Card: its Trainer ID.
//  Throws OperationFailedException when it does not get there.
uint16_t try_new_game(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context, Language language,
    const Introduction& introduction, const NewGame& game, const TrainerIdTiming::Moment& moment
){
    //  The frames until the B that opens the naming screen.
    auto to_naming_screen = [&](FrameRow& row){
        to_load_menu(row);
        to_oak(row, introduction);
        for (int c = 0; c < introduction.talk_presses; c++){
            row.press(BUTTON_B, TALK_HOLD, TALK_UP);
        }
        choose_gender(row, game.girl);
        row.wait(introduction.name_text + moment.opening);
    };

    //  It fades in for about a second. The name that the game proposes is
    //  taken away for three seconds after that, so the check is done long
    //  before START is pressed.
    const int FADE = 100;
    FrameRow count;
    to_naming_screen(count);
    context.wait_for_all_requests();
    const WallClock start = current_time();
    NamingScreenMissing missing(
        start + FrameRow::duration(count.frames()) - 500ms,
        start + FrameRow::duration(count.frames() + FADE) + 1500ms
    );

    const int ret = run_until<ProControllerContext>(
        env.console, context,
        [&](ProControllerContext& subcontext){
            FrameRow row(subcontext);
            to_naming_screen(row);
            row.press(BUTTON_B, 10, FADE - 10);
            for (int c = 0; c < 10; c++){
                press_key(row, NamingScreen::Press::B);
            }
            for (NamingScreen::Press press : game.name){
                press_key(row, press);
            }
            row.wait(moment.wait);
            set_sid_from_name_screen(env, subcontext, game.sid.delay, game.sid.extra_press_at_end);
        },
        {missing}
    );
    if (ret >= 0){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::NO_ERROR_REPORT,
            "The screen to type your name on did not come when it should.",
            env.console
        );
    }
    finish_intro_animations(env, context);
    navigate_to_trainer_card(env, context);
    return read_tid(env, context, language);
}



//  ---- What was learned, kept in the settings folder -------------------------

std::string learned_path(){
    return SETTINGS_PATH() + "PokemonFRLG-TrainerIdFinder.json";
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
std::string learned_key(Language language, const NewGame& game, const std::string& name){
    return "1, " + language_data(language).code + ", " + (game.girl ? "girl" : "boy") + ", \"" + name + "\", " +
        std::to_string(((Milliseconds)GameSettings::instance().SELECT_BUTTON_MASH0).count()) + " ms";
}

struct Learned{
    Introduction introduction;
    std::vector<TrainerIdTiming::Try> tries;
};

Learned load_learned(const std::string& key){
    Learned learned;
    const JsonObject saved = read_learned();
    const JsonObject* entry = saved.get_object(key);
    if (entry == nullptr){
        return learned;
    }
    const int64_t page_presses = entry->get_integer_default("PagePresses", 0);
    const int64_t talk_presses = entry->get_integer_default("TalkPresses", 0);
    const int64_t name_text = entry->get_integer_default("NameText", 0);
    const JsonArray* tries = entry->get_array("Tries");
    if (page_presses < 1 || page_presses > 100 || talk_presses < 1 || talk_presses > 400 ||
        name_text < 1 || name_text > 2000 || tries == nullptr
    ){
        return learned;
    }
    learned.introduction.page_presses = (int)page_presses;
    learned.introduction.talk_presses = (int)talk_presses;
    learned.introduction.name_text = (int)name_text;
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
        learned.tries.emplace_back(TrainerIdTiming::Try{{(int)numbers[0], (int)numbers[1]}, (uint16_t)numbers[2]});
    }
    return learned;
}

void save_learned(Logger& logger, const std::string& key, const Introduction& introduction, const std::vector<TrainerIdTiming::Try>& tries){
    //  The newest are enough.
    const size_t MOST = 3000;
    JsonArray list;
    for (size_t c = tries.size() > MOST ? tries.size() - MOST : 0; c < tries.size(); c++){
        JsonArray item;
        item.push_back((int64_t)tries[c].moment.opening);
        item.push_back((int64_t)tries[c].moment.wait);
        item.push_back((int64_t)tries[c].tid);
        list.push_back(std::move(item));
    }
    JsonObject entry;
    entry["PagePresses"] = (int64_t)introduction.page_presses;
    entry["TalkPresses"] = (int64_t)introduction.talk_presses;
    entry["NameText"] = (int64_t)introduction.name_text;
    entry["Tries"] = std::move(list);
    try{
        JsonObject saved = read_learned();
        saved[key] = std::move(entry);
        JsonValue(std::move(saved)).dump(learned_path());
    }catch (...){
        logger.log("What was learned could not be kept: the settings folder cannot be written.", COLOR_ORANGE);
    }
}


//  The presses that type the name. Throws UserSetupError when the game's
//  keyboard cannot.
std::vector<NamingScreen::Press> name_presses(Logger& logger, const std::string& name, Language language){
    std::vector<NamingScreen::Press> presses;
    if (name.empty()){
        return presses;
    }
    if (language != Language::English){
        throw UserSetupError(
            logger,
            "The program can only type a name in the English game. Leave \"Your name\" empty for the name that the game proposes."
        );
    }
    std::u32string characters;
    bool good = name.size() <= (size_t)NAME_LENGTH && name.find_first_not_of(' ') != std::string::npos;
    for (char c : name){
        good &= (unsigned char)c < 128 && NamingScreen::can_type((char32_t)(unsigned char)c);
        characters += (char32_t)(unsigned char)c;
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


}   //  namespace



void TrainerIdFinder::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    Stats& stats = env.current_stats<Stats>();

    std::vector<uint16_t> targets;
    {
        std::string error;
        if (!parse_trainer_ids(TRAINER_IDS, targets, error)){
            throw UserSetupError(env.console, "Trainer IDs: " + error);
        }
    }
    const Language language = LANGUAGE;
    const std::string name = PLAYER_NAME;

    NewGame game;
    game.girl = GENDER == Gender::GIRL;
    game.name = name_presses(env.console, name, language);
    game.sid = sid_timing(language, SID_ADVANCES);

    SIDS_DISPLAY.reset();
    require_switch_for_rng(env.console);
    home_black_border_check(env.console, context);

    const std::string key = learned_key(language, game, name);
    const Learned learned = load_learned(key);
    Introduction introduction = learned.introduction;
    auto search = std::make_unique<TrainerIdSearch>(targets, SECONDS_PER_TRY, learned.tries);
    env.log(
        "Looking for " + (targets.size() == 1 ? "Trainer ID " + trainer_id_text(targets[0]) : std::to_string(targets.size()) + " Trainer IDs") +
        ". New games that taught the timing before: " + std::to_string(learned.tries.size()) + ".",
        COLOR_BLUE
    );

    //  The presses change, and so do the IDs that they give.
    auto forget = [&]{
        search = std::make_unique<TrainerIdSearch>(targets, SECONDS_PER_TRY, std::vector<TrainerIdTiming::Try>());
    };

    bool look_again = introduction.talk_presses == 0;
    int lost_in_a_row = 0;
    uint16_t found = 0;
    while (true){
        env.update_stats();
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);

        uint16_t tid = 0;
        bool complete = false;
        TrainerIdTiming::Choice choice;
        try{
            if (look_again){
                Introduction now;
                now.page_presses = introduction.page_presses;
                learn_introduction(env, context, now, game.girl);
                look_again = false;
                //  The presses that were enough still are: then they stay as
                //  they were, and what was learned with them still holds.
                if (now.talk_presses - SPARE_PRESSES >= introduction.talk_presses ||
                    now.name_text > introduction.name_text
                ){
                    introduction = now;
                    forget();
                }
            }
            choice = search->next();
            env.log(
                "New game " + std::to_string(stats.games + 1) + ": the name's screen opens " +
                std::to_string(choice.moment.opening) + " frames later and stays " +
                std::to_string(choice.moment.wait) + " frames longer. Estimated chance: 1 in " +
                std::to_string((int64_t)std::llround(1 / std::max(choice.chance, 1e-6))) + "."
            );
            tid = try_new_game(env, context, language, introduction, game, choice.moment);
            complete = !search->timing().is_target(tid) || read_tid(env, context, language) == tid;
            if (!complete){
                env.log("The Trainer ID was read in two ways. This try does not count.", COLOR_ORANGE);
            }
        }catch (OperationFailedException& e){
            env.log("This try is lost: " + e.message(), COLOR_ORANGE);
        }

        if (!complete){
            stats.lost++;
            lost_in_a_row++;
            if (lost_in_a_row >= 9){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "Nine new games in a row did not get to the Trainer Card. Check that Game Language is the "
                    "language of the game, that the save has Text Speed: Fast, and that the program's buttons "
                    "reach the game.",
                    env.console
                );
            }
            if (lost_in_a_row == 3){
                look_again = true;
            }
            if (lost_in_a_row == 6){
                //  The introduction is as long as before, and still it goes
                //  wrong: more time for everything.
                introduction.talk_presses += 5;
                introduction.name_text += 60;
                forget();
            }
            continue;
        }
        lost_in_a_row = 0;
        stats.games++;

        if (!search->add(TrainerIdTiming::Try{choice.moment, tid})){
            env.log(
                "What was learned before does not fit this game: another version, console or controller. Starting over.",
                COLOR_ORANGE
            );
        }
        save_learned(env.logger(), key, introduction, search->timing().tries());

        const uint16_t closest = search->timing().closest_target(tid);
        if (tid == closest){
            found = tid;
            break;
        }
        env.log(
            "Trainer ID " + trainer_id_text(tid) + ": " + std::to_string(trainer_id_distance(tid, closest)) +
            " away from " + trainer_id_text(closest) + "."
        );
    }

    stats.found++;
    env.update_stats();
    env.log("Trainer ID " + trainer_id_text(found) + " after " + std::to_string(stats.games) + " new games.", COLOR_GREEN);

    std::vector<std::pair<std::string, std::string>> sids = get_sid_messages(
        env, context, found, SID_ADVANCES, SID_CANDIDATES
    );
    SIDS_DISPLAY.set(found, sids);
    //  With its zeros in front.
    SIDS_DISPLAY.tid.set(trainer_id_text(found));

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

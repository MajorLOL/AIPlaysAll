/*  AIPlaysAll Pokemon Ruby and Sapphire: a shiny Jirachi from the bonus disc
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <cmath>
#include <map>
#include <string>
#include <utility>
#include <QFile>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Options/BatchOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/PathOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Language.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Images/ImageFilter.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "ComputerPrograms/ComputerProgram.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Settings.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryBattle.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryRuntime.h"
#include "AIPlaysAll_PokemonWishmaker.h"
#include "AIPlaysAll_PokemonWishmakerPrograms.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;
using namespace Pokemon;
using namespace std::chrono_literals;


//
//  The screens
//

namespace{

//  A piece of a window without letters.
bool white(const ImageViewRGB32& frame, double x, double y, double width, double height){
    const ImageStats stats = image_stats(PokemonRSE::game_part(frame, PokemonRSE::gba_box(x, y, width, height)));
    return stats.average.sum() > 600 && stats.stddev.sum() < 40;
}

//  A GameCube on an adapter from its analog cable gives a soft picture, in which
//  a letter of one pixel wide is gray. So everything that is not nearly white
//  counts as a letter. Its shadow, (208, 208, 200), does not.
constexpr uint32_t LETTER_MAX = 155;

//  How much of a piece of a window is letters.
double letters(const ImageViewRGB32& frame, double x, double y, double width, double height){
    const ImageViewRGB32 image = PokemonRSE::game_part(frame, PokemonRSE::gba_box(x, y, width, height));
    size_t count = 0;
    for (size_t row = 0; row < image.height(); row++){
        for (size_t column = 0; column < image.width(); column++){
            const uint32_t pixel = image.pixel(column, row);
            count += std::max({(pixel >> 16) & 0xff, (pixel >> 8) & 0xff, pixel & 0xff}) <= LETTER_MAX ? 1 : 0;
        }
    }
    return (double)count / (double)std::max<size_t>(1, image.width() * image.height());
}

}

//  start_menu.c: a window with a line for each entry, and the red outline of the
//  cursor around one of them. SAVE is the third from below, with and without the
//  PokeNav: OPTION and EXIT come after it.
WishmakerMenu wishmaker_menu(const ImageViewRGB32& frame){
    const int lines = PokemonRSE::StoryBattleScreen::read_start_menu_lines(frame);
    const int row = lines > 0 ? PokemonRSE::StoryBattleScreen::read_start_menu_row(frame) : -1;
    if (row < 0){
        return WishmakerMenu::CLOSED;
    }
    return row == lines - 3 ? WishmakerMenu::ON_SAVE : WishmakerMenu::OPEN;
}
//  save_menu_util.c: the window from tile (0, 0) to (13, 11), with a line of
//  letters on every other tile. White between BADGES and its number, and between
//  PLAY TIME and the time.
bool wishmaker_save_window(const ImageViewRGB32& frame){
    return white(frame, 54, 43, 36, 10) && white(frame, 62, 75, 9, 10)
        && letters(frame, 8, 74, 50, 12) > 0.10;
}
//  start_menu.c: YES and NO in the window from tile (20, 8) to (26, 13). White
//  right of the words.
bool wishmaker_question(const ImageViewRGB32& frame){
    return white(frame, 189, 75, 16, 9) && white(frame, 184, 91, 20, 10)
        && letters(frame, 168, 74, 18, 12) > 0.10;
}

int64_t wishmaker_read_minutes(const std::string& text){
    //  The letters are thin: a 0 can be read as an O, a 1 as an l.
    std::string digits;
    bool separate = false;
    size_t after_colon = 0;
    for (char c : text){
        switch (c){
        case 'o': case 'O': case 'D': case 'Q':             c = '0'; break;
        case 'l': case 'I': case 'i': case '|': case '!':   c = '1'; break;
        case 's': case 'S':                                 c = '5'; break;
        case 'B':                                           c = '8'; break;
        case 'z': case 'Z':                                 c = '2'; break;
        default: break;
        }
        if (c >= '0' && c <= '9'){
            digits += c;
            after_colon++;
        }else if (c == ':' || c == '.' || c == ';' || c == ','){
            separate = true;
            after_colon = 0;
        }else if (c != ' ' && c != '\n'){
            return -1;
        }
    }
    if (digits.size() < 3 || digits.size() > 5 || (separate && after_colon != 2)){
        return -1;
    }
    const int minutes = std::stoi(digits.substr(digits.size() - 2));
    if (minutes > 59){
        return -1;
    }
    return std::stoi(digits.substr(0, digits.size() - 2)) * 60 + minutes;
}
int64_t wishmaker_read_window(const ImageViewRGB32& frame){
    const ImageRGB32 text = to_blackwhite_rgb32_range(
        PokemonRSE::game_part(frame, PokemonRSE::gba_box(65, 73, 40, 14)),
        true, combine_rgb(0, 0, 0), combine_rgb(LETTER_MAX, LETTER_MAX, LETTER_MAX)
    );
    return wishmaker_read_minutes(OCR::ocr_read(Language::English, text, OCR::PageSegMode::SINGLE_LINE));
}



namespace{


//
//  The options of both programs
//

const std::string& tile_name(){
    static const std::string name = STRING_POKEMON + " RSE";
    return name;
}

//  What both programs say above their options.
class GuideOption : public BatchOption{
public:
    GuideOption()
        : BatchOption(LockMode::LOCK_WHILE_RUNNING)
        , NEEDS(
            "<b>What you need:</b> an American GameCube (or one that plays American discs) with the American bonus disc of Pokemon "
            "Colosseum, a GameCube - Game Boy Advance link cable, a Game Boy Advance, and an American cartridge of Pokemon Ruby or "
            "Sapphire <b>with an empty battery</b> (the game says \"The internal battery has run dry\"). There are only nine shiny "
            "ones, each with its own nature and IVs, and a save file gets a Jirachi only once. This is not for the Jirachi of "
            "Pokemon Channel or of an e-Reader card."
        )
        , BEFORE(
            "<b>Before you start:</b> begin a new game and write down your name, your ID, and what you set the clock in your "
            "bedroom to. Set the text speed to FAST. Play until Professor Birch gives you the Pokedex, with as few other wild "
            "Pokemon as you can: every kind that you see counts, so write those down too. Then save one time. Never save in a "
            "Pokemon Center. Leave the order and the mode of the Pokedex as they are, and keep a place free in your party."
        )
    {
        PA_ADD_STATIC(NEEDS);
        PA_ADD_STATIC(BEFORE);
    }

private:
    StaticTextOption NEEDS;
    StaticTextOption BEFORE;
};

//  The nine, with "any" for all of them.
const IntegerEnumDropdownDatabase& shiny_database(){
    static const IntegerEnumDropdownDatabase database = []{
        IntegerEnumDropdownDatabase ret;
        ret.add(0, "any", "Any shiny one");
        for (uint16_t checksum : wishmaker_shiny_checksums()){
            const WishmakerJirachi jirachi = wishmaker_jirachi(checksum);
            std::string slug = xd_nature_names()[(size_t)jirachi.nature];
            slug[0] = (char)(slug[0] - 'A' + 'a');
            ret.add((size_t)jirachi.nature + 1, slug, jirachi.to_str());
        }
        return ret;
    }();
    return database;
}

const IntegerEnumDropdownDatabase& seen_nature_database(){
    static const IntegerEnumDropdownDatabase database = []{
        IntegerEnumDropdownDatabase ret;
        for (size_t c = 0; c < xd_nature_names().size(); c++){
            std::string slug = xd_nature_names()[c];
            slug[0] = (char)(slug[0] - 'A' + 'a');
            ret.add(c, slug, xd_nature_names()[c]);
        }
        return ret;
    }();
    return database;
}

enum class Starter{ TREECKO, TORCHIC, MUDKIP };

//  Numbers with anything between them.
std::vector<int> read_numbers(const std::string& text){
    std::vector<int> ret;
    static const QRegularExpression between("[^0-9]+");
    for (const QString& part : QString::fromStdString(text).split(between, Qt::SkipEmptyParts)){
        ret.emplace_back(part.toInt());
    }
    return ret;
}

//  The save of the player: from a file, or as typed.
class SaveOption : public BatchOption{
public:
    SaveOption()
        : BatchOption(LockMode::LOCK_WHILE_RUNNING)
        , FILE(
            "<b>File of the save (optional):</b><br>Only with a cartridge reader: the .sav file of this game, read after your "
            "last save. The program then takes everything from that file, and does not look at what is typed below.",
            LockMode::LOCK_WHILE_RUNNING,
            "", "*.sav", "sapphire.sav"
        )
        , NAME(
            false,
            "<b>Your name in the game:</b><br>Exactly as it is there: a small letter is another one than a capital.",
            LockMode::LOCK_WHILE_RUNNING,
            "", "LANDON"
        )
        , GIRL("<b>You play as the girl</b>", LockMode::LOCK_WHILE_RUNNING, false)
        , TRAINER_ID(
            "<b>ID No.:</b><br>From your trainer card.",
            LockMode::LOCK_WHILE_RUNNING,
            0, 0, 65535
        )
        , SECRET_ID(
            "<b>Secret ID:</b><br>-1 calculates it from the ID No., which works for a new game that began with an empty "
            "battery.",
            LockMode::LOCK_WHILE_RUNNING,
            -1, -1, 65535
        )
        , CLOCK(
            false,
            "<b>The clock in your bedroom:</b><br>The time that you set, with 24 hours: 10:00 when you left it as it was.",
            LockMode::LOCK_WHILE_RUNNING,
            "10:00", "10:00"
        )
        , STARTER(
            "<b>First Pokemon:</b>",
            {
                {Starter::TREECKO,  "treecko",  "Treecko"},
                {Starter::TORCHIC,  "torchic",  "Torchic"},
                {Starter::MUDKIP,   "mudkip",   "Mudkip"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            Starter::TREECKO
        )
        , ALSO_SEEN(
            false,
            "<b>Other Pokemon that you met:</b><br>Their numbers in the National Pokedex, with a comma between them: "
            "Zigzagoon 263, Wurmple 265, Lotad 270, Seedot 273, Wingull 278, Ralts 280. Poochyena (261) and the first "
            "Pokemon of you and your rival are counted already.",
            LockMode::LOCK_WHILE_RUNNING,
            "", "263, 265"
        )
        , SCENE("<b>Option BATTLE SCENE is ON</b>", LockMode::LOCK_WHILE_RUNNING, true)
        , SET_STYLE("<b>Option BATTLE STYLE is SET</b>", LockMode::LOCK_WHILE_RUNNING, false)
        , STEREO("<b>Option SOUND is STEREO</b>", LockMode::LOCK_WHILE_RUNNING, false)
        , BUTTONS(
            "<b>Option BUTTON MODE:</b>",
            {
                {0, "normal",   "NORMAL"},
                {1, "lr",       "LR"},
                {2, "l-is-a",   "L=A"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            0
        )
        , FRAME(
            "<b>Option FRAME, TYPE:</b>",
            LockMode::LOCK_WHILE_RUNNING,
            1, 1, 20
        )
    {
        PA_ADD_OPTION(FILE);
        PA_ADD_OPTION(NAME);
        PA_ADD_OPTION(GIRL);
        PA_ADD_OPTION(TRAINER_ID);
        PA_ADD_OPTION(SECRET_ID);
        PA_ADD_OPTION(CLOCK);
        PA_ADD_OPTION(STARTER);
        PA_ADD_OPTION(ALSO_SEEN);
        PA_ADD_OPTION(SCENE);
        PA_ADD_OPTION(SET_STYLE);
        PA_ADD_OPTION(STEREO);
        PA_ADD_OPTION(BUTTONS);
        PA_ADD_OPTION(FRAME);
    }

    bool from_file() const{
        return !std::string(FILE).empty();
    }

    //  The save, or a UserSetupError.
    WishmakerBlock block(Logger& logger) const{
        WishmakerBlock ret;
        const std::string path = FILE;
        if (!path.empty()){
            QFile file(QString::fromStdString(path));
            if (!file.open(QIODevice::ReadOnly)){
                throw UserSetupError(logger, "The file of the save cannot be opened: " + file.errorString().toStdString() + ".");
            }
            const QByteArray data = file.read(1 << 20);
            std::string error;
            if (!read_wishmaker_block(std::vector<uint8_t>(data.begin(), data.end()), ret, error)){
                throw UserSetupError(logger, "The file of the save cannot be used: " + error + ".");
            }
            return ret;
        }

        WishmakerSave save;
        save.name = NAME;
        save.girl = GIRL;
        save.trainer_id = (uint16_t)(uint32_t)TRAINER_ID;
        const int32_t secret_id = SECRET_ID;
        if (secret_id >= 0){
            save.secret_id = (uint16_t)secret_id;
        }else{
            const std::vector<uint16_t> ids = wishmaker_secret_ids(save.trainer_id);
            if (ids.empty()){
                throw UserSetupError(
                    logger,
                    "A new game with an empty battery does not give ID No. " + std::to_string(save.trainer_id) + " in the first ten "
                    "minutes. Look at your trainer card again, or type the Secret ID."
                );
            }
            save.secret_id = ids[0];
            logger.log("The Secret ID of this game: " + std::to_string(ids[0]) + ".", COLOR_BLUE);
            if (ids.size() > 1){
                std::string others;
                for (size_t c = 1; c < ids.size(); c++){
                    others += (c == 1 ? "" : ", ") + std::to_string(ids[c]);
                }
                logger.log(
                    "Less likely, for a very quick or a very slow start of the game: " + others + ".",
                    COLOR_ORANGE
                );
            }
        }
        const std::vector<int> clock = read_numbers(CLOCK);
        if (clock.size() != 2 || clock[0] > 23 || clock[1] > 59){
            throw UserSetupError(logger, "The clock in your bedroom must be a time like 10:00.");
        }
        save.clock_hour = clock[0];
        save.clock_minute = clock[1];
        save.starter = (int)(Starter)STARTER;
        save.also_seen = read_numbers(ALSO_SEEN);
        save.scene = SCENE;
        save.set_style = SET_STYLE;
        save.stereo = STEREO;
        save.buttons = (int)BUTTONS.current_value();
        save.frame = FRAME;
        if (!wishmaker_block(save, ret)){
            throw UserSetupError(logger, "Your name in the game must have one to seven letters or digits.");
        }
        return ret;
    }

private:
    PathOption FILE;
    StringOption NAME;
    BooleanCheckBoxOption GIRL;
    SimpleIntegerOption<uint32_t> TRAINER_ID;
    SimpleIntegerOption<int32_t> SECRET_ID;
    StringOption CLOCK;
    EnumDropdownOption<Starter> STARTER;
    StringOption ALSO_SEEN;
    BooleanCheckBoxOption SCENE;
    BooleanCheckBoxOption SET_STYLE;
    BooleanCheckBoxOption STEREO;
    IntegerEnumDropdownOption BUTTONS;
    SimpleIntegerOption<uint16_t> FRAME;
};

void log_other_options(Logger& logger, const WishmakerBlock& block, int nature, int64_t from, int64_t to){
    const std::vector<WishmakerOptions> others = wishmaker_other_options(block, nature, from, to);
    if (others.empty()){
        logger.log("No other options in the game make it sooner.");
        return;
    }
    logger.log("Sooner with other options in the game (the text speed stays FAST):", COLOR_BLUE);
    for (size_t c = 0; c < std::min<size_t>(others.size(), 5); c++){
        logger.log(
            "Play time " + play_time_text(others[c].moment.frames) + ": " + others[c].to_str() + ". "
            + others[c].moment.jirachi.to_str() + "."
        );
    }
}



//
//  Jirachi Calculator
//

enum class Task{
    WHEN,
    CHECK,
};

class JirachiCalculator : public ComputerProgramInstance{
public:
    JirachiCalculator()
        : HOW_TO(
            "The American bonus disc of Pokemon Colosseum makes its Jirachi from your save of Ruby or Sapphire: the play time in "
            "it, to the frame, decides if it is shiny. This program calculates on which play times you have to save. \"Shiny "
            "Jirachi\" can do that saving for you. No console is needed for the calculation itself.<br><br>"
            "Experimental: the calculation was checked with the save of a player, not on a console."
        )
        , TASK(
            "<b>What to calculate:</b>",
            {
                {Task::WHEN,    "when",     "When to save for a shiny Jirachi"},
                {Task::CHECK,   "check",    "A Jirachi came: how far was my save off?"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            Task::WHEN
        )
        , JIRACHI(
            "<b>Which Jirachi:</b><br>IVs: HP, Attack, Defense, Sp. Atk, Sp. Def, Speed.",
            shiny_database(),
            LockMode::LOCK_WHILE_RUNNING,
            0
        )
        , TIME(
            false,
            "<b>Play time:</b><br>To calculate from, or for the second task the play time on which it should have been "
            "saved: hours, minutes, seconds and frames, such as 0:12:34.20.",
            LockMode::LOCK_WHILE_RUNNING,
            "0:12:00", "0:12:34.20"
        )
        , HOURS(
            "<b>Hours to look ahead:</b>",
            LockMode::LOCK_WHILE_RUNNING,
            3, 1, 100
        )
        , NATURE(
            "<b>The Jirachi that came, nature:</b><br>Only for the second task.",
            seen_nature_database(),
            LockMode::LOCK_WHILE_RUNNING,
            0
        )
        , STATS(
            false,
            "<b>The Jirachi that came, stats at level 5:</b><br>HP, Attack, Defense, Sp. Atk, Sp. Def, Speed, with a comma "
            "between them.",
            LockMode::LOCK_WHILE_RUNNING,
            "", "26, 16, 16, 15, 16, 17"
        )
        , BERRY(
            "<b>The Jirachi that came, berry:</b>",
            {
                {0, "salac",    "Salac Berry"},
                {1, "ganlon",   "Ganlon Berry"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            0
        )
    {
        PA_ADD_STATIC(HOW_TO);
        PA_ADD_OPTION(GUIDE);
        PA_ADD_OPTION(TASK);
        PA_ADD_OPTION(JIRACHI);
        PA_ADD_OPTION(TIME);
        PA_ADD_OPTION(HOURS);
        PA_ADD_OPTION(NATURE);
        PA_ADD_OPTION(STATS);
        PA_ADD_OPTION(BERRY);
        PA_ADD_OPTION(SAVE);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope&) override{
        env.log(PROGRAM_NAME + " build " + PROGRAM_BUILD + " (Jirachi Calculator, experimental)", COLOR_BLUE);
        const WishmakerBlock block = SAVE.block(env.logger());
        const int64_t time = read_play_time(TIME);
        if (time < 0){
            throw UserSetupError(env.logger(), "The play time must be hours, minutes, seconds and frames, such as 0:12:34.20.");
        }
        if ((Task)TASK == Task::CHECK){
            check(env, block, time);
        }else{
            when(env, block, time);
        }
    }

private:
    void when(ProgramEnvironment& env, const WishmakerBlock& block, int64_t from){
        if (SAVE.from_file()){
            const WishmakerJirachi now = wishmaker_jirachi(wishmaker_checksum(block));
            env.log(
                "The save in this file has play time " + play_time_text(get_play_time(block)) + ". The disc gives it this Jirachi: "
                + (now.shiny ? "shiny, " : "not shiny, ") + now.to_str() + ".",
                now.shiny ? COLOR_GREEN : COLOR_BLUE
            );
        }
        const int nature = (int)JIRACHI.current_value() - 1;
        const int64_t to = from + (int64_t)(uint32_t)HOURS * PLAY_FRAMES_PER_HOUR;
        const std::vector<WishmakerMoment> moments = wishmaker_moments(block, nature, from, to);
        if (moments.empty()){
            env.log("With these options in the game no such Jirachi comes in this time.", COLOR_ORANGE);
        }else{
            env.log(
                "A save on one of these play times gives a shiny Jirachi (" + std::to_string(moments.size()) + " in all):",
                COLOR_GREEN
            );
            for (size_t c = 0; c < std::min<size_t>(moments.size(), 20); c++){
                env.log("Play time " + play_time_text(moments[c].frames) + ": " + moments[c].jirachi.to_str() + ".");
            }
            env.log(
                "That is the time in the save itself. The last A (on YES, when the game asks if it is okay to overwrite the "
                "file) has to come " + std::to_string(SAVE_FRAMES) + " frames before it.",
                COLOR_BLUE
            );
        }
        log_other_options(env.logger(), block, nature, from, to);
    }

    void check(ProgramEnvironment& env, const WishmakerBlock& block, int64_t planned){
        WishmakerSeen seen;
        seen.nature = (int)NATURE.current_value();
        seen.ganlon = BERRY.current_value() == 1;
        const std::vector<int> stats = read_numbers(STATS);
        if (stats.size() != seen.stats.size()){
            throw UserSetupError(env.logger(), "The stats of the Jirachi must be six numbers, such as 26, 16, 16, 15, 16, 17.");
        }
        std::copy(stats.begin(), stats.end(), seen.stats.begin());
        const std::vector<int64_t> off = wishmaker_frames_off(block, planned, seen, 10 * 60);
        if (off.empty()){
            env.log(
                "No save within ten seconds of that play time gives this Jirachi. Then something else in the save is different: "
                "look at the name, the ID, the clock, the options and the Pokemon that you met.",
                COLOR_RED
            );
            return;
        }
        for (size_t c = 0; c < std::min<size_t>(off.size(), 3); c++){
            const std::string frames = std::to_string(std::abs(off[c]));
            env.log(
                off[c] == 0
                ? "The save was exactly on that play time."
                : "The save was " + frames + " frames too " + (off[c] < 0 ? "early" : "late") + ". Next time, type "
                    + std::to_string(-off[c]) + " at \"Correction\" of Shiny Jirachi.",
                c == 0 ? COLOR_GREEN : COLOR_BLACK
            );
        }
        if (off.size() > 1){
            env.log("More than one fits. The first one is the most likely.");
        }
    }

private:
    StaticTextOption HOW_TO;
    GuideOption GUIDE;
    EnumDropdownOption<Task> TASK;
    IntegerEnumDropdownOption JIRACHI;
    StringOption TIME;
    SimpleIntegerOption<uint32_t> HOURS;
    IntegerEnumDropdownOption NATURE;
    StringOption STATS;
    IntegerEnumDropdownOption BERRY;
    SaveOption SAVE;
};

class JirachiCalculator_Descriptor : public ComputerProgramDescriptor{
public:
    JirachiCalculator_Descriptor()
        : ComputerProgramDescriptor(
            "PokemonRSE:JirachiCalculator",
            tile_name(), "Jirachi Calculator",
            "",
            "Calculate when to save Ruby or Sapphire, so that the bonus disc gives a shiny Jirachi. No controller needed.",
            PanelQualityStanding::EXPERIMENTAL
        )
    {}
    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override{
        return std::make_unique<JirachiCalculator>();
    }
};



//
//  Shiny Jirachi
//

enum class ButtonPlaces{
    BLUERETRO,
    NAMES,
};

//  Presses the buttons on the second, and looks at the save window.
class JirachiPlayer{
public:
    JirachiPlayer(SingleSwitchProgramEnvironment& env, ProControllerContext& context, ButtonPlaces places)
        : m_env(env)
        , m_context(context)
        , m_a(places == ButtonPlaces::BLUERETRO ? BUTTON_B : BUTTON_A)
        , m_b(places == ButtonPlaces::BLUERETRO ? BUTTON_Y : BUTTON_B)
        , m_start(current_time())
    {}

    //  Seconds since the program began.
    double now() const{
        return std::chrono::duration<double>(current_time() - m_start).count();
    }
    VideoSnapshot look(){
        m_context.wait_for_all_requests();
        return m_env.console.video().snapshot();
    }

    //  The menu of START, with the cursor on SAVE.
    void open_menu(){
        for (int tries = 0; tries < 5; tries++){
            VideoSnapshot frame = look();
            if (!frame){
                throw UserSetupError(m_env.logger(), "There is no picture of the console: check the capture card.");
            }
            if (wishmaker_menu(*frame.frame) == WishmakerMenu::CLOSED){
                press(tries == 0 ? BUTTON_PLUS : m_b, 1000ms);
                if (tries > 0){
                    press(m_b, 1000ms);
                    press(BUTTON_PLUS, 1000ms);
                }
                frame = look();
            }
            for (int c = 0; c < 9 && frame; c++){
                const WishmakerMenu menu = wishmaker_menu(*frame.frame);
                if (menu == WishmakerMenu::ON_SAVE){
                    return;
                }
                if (menu == WishmakerMenu::CLOSED){
                    break;
                }
                pbf_press_dpad(m_context, DPAD_DOWN, 100ms, 400ms);
                frame = look();
            }
        }
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::NO_ERROR_REPORT,
            "SAVE could not be chosen in the menu of START. Stand still in the game with every window closed, and look if \"Device\" "
            "in the Game Settings of this tile is right.",
            m_env.console
        );
    }

    //  Presses A on this second.
    void press_a_at(double when){
        m_context.wait_for_all_requests();
        const WallClock at = m_start + std::chrono::duration_cast<WallClock::duration>(std::chrono::duration<double>(when));
        if (at - current_time() > 1500ms){
            m_context.wait_until(at - 1000ms);
        }
        //  The board keeps the time of the last second.
        const Milliseconds left = std::chrono::round<Milliseconds>(at - current_time());
        if (left > 0ms){
            pbf_wait(m_context, left);
        }
        pbf_press_button(m_context, m_a, 100ms, 100ms);
        m_context.wait_for_all_requests();
    }
    void press_a(){
        press(m_a, 200ms);
    }
    void press_b(){
        press(m_b, 200ms);
    }

    //  Waits for the save window with its question (or, "open" false, until the
    //  question is gone).
    bool wait_for_question(bool open, Milliseconds longest){
        const WallClock end = current_time() + longest;
        do{
            VideoSnapshot frame = look();
            if (frame && (wishmaker_save_window(*frame.frame) && wishmaker_question(*frame.frame)) == open){
                return true;
            }
            m_context.wait_for(30ms);
        }while (current_time() < end);
        return false;
    }
    //  What the window says, or -1: two times the same.
    int64_t read_window(){
        std::map<int64_t, int> votes;
        for (int c = 0; c < 6; c++){
            VideoSnapshot frame = look();
            const int64_t minutes = frame ? wishmaker_read_window(*frame.frame) : -1;
            if (minutes >= 0 && ++votes[minutes] == 2){
                return minutes;
            }
            m_context.wait_for(50ms);
        }
        return -1;
    }

private:
    void press(Button button, Milliseconds wait){
        pbf_press_button(m_context, button, 100ms, wait);
        m_context.wait_for_all_requests();
    }

private:
    SingleSwitchProgramEnvironment& m_env;
    ProControllerContext& m_context;
    const Button m_a;
    const Button m_b;
    const WallClock m_start;
};


class ShinyJirachi_Descriptor : public SingleSwitchProgramDescriptor{
public:
    ShinyJirachi_Descriptor()
        : SingleSwitchProgramDescriptor(
            "PokemonRSE:ShinyJirachi",
            tile_name(), "Shiny Jirachi",
            "",
            "Save Ruby or Sapphire on the frame that makes the Jirachi of the bonus disc shiny.",
            PanelQualityStanding::EXPERIMENTAL,
            ProgramControllerClass::StandardController_NoRestrictions,
            FeedbackType::REQUIRED,
            AllowCommandsWhenRunning::DISABLE_COMMANDS
        )
    {}

    struct Stats : public StatsTracker{
        Stats()
            : looks(m_stats["Looks at the play time"])
            , saves(m_stats["Saves"])
        {
            m_display_order.emplace_back("Looks at the play time");
            m_display_order.emplace_back("Saves");
        }
        std::atomic<uint64_t>& looks;
        std::atomic<uint64_t>& saves;
    };
    virtual std::unique_ptr<StatsTracker> make_stats() const override{
        return std::unique_ptr<StatsTracker>(new Stats());
    }
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession&
    ) const override;
};

class ShinyJirachi : public SingleSwitchProgramInstance{
public:
    ShinyJirachi()
        : HOW_TO(
            "The American bonus disc of Pokemon Colosseum makes its Jirachi from your save of Ruby or Sapphire: the play time in "
            "it, to the frame, decides if it is shiny. This program saves the game on that frame. For that you also need a Game "
            "Boy Player (with its start-up disc) under the GameCube, a BlueRetro adapter for the GameCube, a board that acts as a "
            "wireless Pro Controller, and a capture card on the GameCube.<br><br>"
            "When the game is ready (see below), stand still with every window closed, set \"Device\" in the Game Settings of this tile to GameBoyPlayer, type in "
            "the options below exactly what is in your game, and start this program.<br><br>"
            "The program opens the save window again and again, around the change of a minute, until it knows the play time to the "
            "frame (ten to twenty minutes). Then it waits for the right moment and saves. After that turn the game off without "
            "saving again, and get the Jirachi with the bonus disc yourself, with the cartridge in the Game Boy Advance.<br><br>"
            "It can be a frame early or late, and then another Jirachi comes. Type that one in at \"Jirachi Calculator\", which "
            "says what to correct, and try again with a new game. With a cartridge reader you can check the save before you use "
            "the disc.<br><br>"
            "Experimental: the calculation was checked with the save of a player, the program was not tried on a console yet."
        )
        , JIRACHI(
            "<b>Which Jirachi:</b><br>IVs: HP, Attack, Defense, Sp. Atk, Sp. Def, Speed. One of them can take hours, or never come "
            "with the options that you have.",
            shiny_database(),
            LockMode::LOCK_WHILE_RUNNING,
            0
        )
        , LONGEST(
            "<b>Wait at most this many hours for the moment:</b>",
            LockMode::LOCK_WHILE_RUNNING,
            3, 1, 100
        )
        , CORRECTION(
            "<b>Correction:</b><br>In frames, from \"Jirachi Calculator\": below zero saves earlier.",
            LockMode::LOCK_WHILE_RUNNING,
            0, -600, 600
        )
        , PLACES(
            "<b>Buttons:</b><br>A BlueRetro adapter passes them on by their places: the A of the GameCube is where the B of the "
            "Switch is.",
            {
                {ButtonPlaces::BLUERETRO,   "blueretro",    "By their places (BlueRetro on a GameCube)"},
                {ButtonPlaces::NAMES,       "names",        "By their names (A is A)"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            ButtonPlaces::BLUERETRO
        )
        , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
        , NOTIFICATIONS({
            &NOTIFICATION_STATUS_UPDATE,
            &NOTIFICATION_PROGRAM_FINISH,
            &NOTIFICATION_ERROR_FATAL,
        })
    {
        PA_ADD_STATIC(HOW_TO);
        PA_ADD_OPTION(GUIDE);
        PA_ADD_OPTION(JIRACHI);
        PA_ADD_OPTION(SAVE);
        PA_ADD_OPTION(LONGEST);
        PA_ADD_OPTION(CORRECTION);
        PA_ADD_OPTION(PLACES);
        PA_ADD_OPTION(NOTIFICATIONS);
    }

    virtual void start_program_border_check(VideoStream&, FeedbackType) override{}

    virtual void program(SingleSwitchProgramEnvironment& env, CancellableScope& scope) override{
        ProControllerContext context(scope, env.console.controller<ProController>());
        if (!context->is_ready()){
            throw UserSetupError(env.logger(), "Controller is not ready.");
        }
        const WishmakerBlock block = SAVE.block(env.logger());
        const int nature = (int)JIRACHI.current_value() - 1;
        const int64_t longest = (int64_t)(uint32_t)LONGEST * PLAY_FRAMES_PER_HOUR;

        //  The first text takes the longest: the model is loaded.
        OCR::ensure_ocr_instances(Language::English, 1);
        JirachiPlayer player(env, context, PLACES);
        PlayClock clock;

        //  Is there one at all? A first look tells the hours and minutes.
        look_at_clock(env, player, clock);
        {
            const int64_t from = clock.play_time(player.now());
            if (wishmaker_moments(block, nature, from, from + longest).empty()){
                log_other_options(env.logger(), block, nature, from, from + longest);
                throw UserSetupError(
                    env.logger(),
                    "With these options in the game no such Jirachi comes in the next hours. Change the options in the game to one of "
                    "the sets in the log, or choose another Jirachi."
                );
            }
        }
        for (int tries = 0; tries < MAX_SAVES; tries++){
            find_time(env, player, clock);

            //  The first one that leaves the time to get there.
            const int64_t from = clock.play_time(player.now() + PREPARE_SECONDS + 5);
            const std::vector<WishmakerMoment> moments = wishmaker_moments(block, nature, from, from + longest);
            if (moments.empty()){
                throw UserSetupError(env.logger(), "No such Jirachi comes in the next hours any more. Change the options in the game.");
            }
            const WishmakerMoment& moment = moments[0];
            const int64_t aim = moment.frames + CORRECTION;
            env.log(
                "The save has to be on play time " + play_time_text(moment.frames) + ", in "
                + std::to_string((int)((clock.press_for(aim) - player.now()) / 60)) + " minutes: " + moment.jirachi.to_str() + ".",
                COLOR_PURPLE
            );
            keep_time(env, context, player, clock, aim);
            if (!save(env, context, player, clock, aim)){
                env.log("The game was not saved: the next moment is tried.", COLOR_ORANGE);
                player.open_menu();
                continue;
            }

            env.log(
                "Saved. If it was on play time " + play_time_text(moment.frames) + ", the disc gives a shiny Jirachi: "
                + moment.jirachi.to_str() + ".",
                COLOR_GREEN
            );
            for (int off : {-1, +1}){
                WishmakerBlock other = block;
                set_play_time(other, moment.frames + off);
                env.log(
                    std::string("One frame ") + (off < 0 ? "earlier" : "later") + " it is: "
                    + wishmaker_jirachi(wishmaker_checksum(other)).to_str() + "."
                );
            }
            env.log("Turn the game off now, and do not save it again before you use the bonus disc.", COLOR_BLUE);
            send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
            return;
        }
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::NO_ERROR_REPORT, "The game could not be saved on the right moment.", env.console
        );
    }

private:
    //  Before the last A: this long for the way there.
    static constexpr double PREPARE_SECONDS = 15;
    static constexpr int MAX_SAVES = 5;
    static constexpr int MAX_UNREADABLE = 6;

    //  Opens the save window at the next useful moment, and closes it again.
    void look_at_clock(SingleSwitchProgramEnvironment& env, JirachiPlayer& player, PlayClock& clock){
        ShinyJirachi_Descriptor::Stats& stats = env.current_stats<ShinyJirachi_Descriptor::Stats>();
        for (int tries = 0; tries < MAX_UNREADABLE; tries++){
            player.open_menu();
            const double when = clock.next(player.now() + 1);
            player.press_a_at(when);
            const bool open = player.wait_for_question(true, 5000ms);
            const int64_t minutes = open ? player.read_window() : -1;
            if (open){
                player.press_b();
                (void)player.wait_for_question(false, 2000ms);
            }
            if (minutes < 0){
                env.log("The play time in the save window could not be read.", COLOR_ORANGE);
                continue;
            }
            if (!clock.add(when, minutes)){
                env.log(
                    "The window says " + std::to_string(minutes / 60) + ":" + (minutes % 60 < 10 ? "0" : "") + std::to_string(minutes % 60)
                    + ", which does not fit with the look before it: this one does not count.",
                    COLOR_ORANGE
                );
                if (clock.looks() == 1){
                    //  Nothing says that the first look was the right one.
                    clock = PlayClock();
                    (void)clock.add(when, minutes);
                }
                continue;
            }
            stats.looks++;
            env.update_stats();
            const double error = clock.error_frames();
            env.log(
                "Play time " + std::to_string(minutes / 60) + ":" + (minutes % 60 < 10 ? "0" : "") + std::to_string(minutes % 60) + ", known to "
                + (error > 60 ? std::to_string((int)(error / 60) + 1) + " seconds" : std::to_string((int)std::ceil(error)) + " frames") + "."
            );
            return;
        }
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::NO_ERROR_REPORT,
            "The save window did not open, or its play time could not be read. The game must be in English, you need the Pokedex, "
            "and \"Device\" in the Game Settings of this tile must be right.",
            env.console
        );
    }
    //  The play time to the frame.
    void find_time(SingleSwitchProgramEnvironment& env, JirachiPlayer& player, PlayClock& clock){
        const size_t most = clock.looks() + 40;
        while (!clock.ready()){
            if (clock.looks() >= most){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::NO_ERROR_REPORT,
                    "The play time could not be found to the frame: the buttons do not come through steadily enough.", env.console
                );
            }
            look_at_clock(env, player, clock);
        }
    }
    //  Waits until shortly before the moment. Looks at the clock every now and then
    //  and in the last minutes: the clocks of the game and the computer run a little
    //  differently.
    void keep_time(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context, JirachiPlayer& player, PlayClock& clock, int64_t aim
    ){
        constexpr double FEW_MINUTES = 5 * 60;
        constexpr double BETWEEN = 15 * 60;
        for (;;){
            send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);
            const double end = clock.press_for(aim) - PREPARE_SECONDS;
            const double now = player.now();
            double next = clock.next(now + 1);
            if (end - now > FEW_MINUTES){
                next = clock.next(std::min(now + BETWEEN, end - FEW_MINUTES));
            }
            //  A look takes some ten seconds.
            if (next + 15 > end){
                break;
            }
            if (next - now > 10){
                context.wait_for(std::chrono::duration_cast<Milliseconds>(std::chrono::duration<double>(next - now - 5)));
            }
            look_at_clock(env, player, clock);
        }
        player.open_menu();
        const double wait = clock.press_for(aim) - PREPARE_SECONDS - player.now();
        if (wait > 0){
            context.wait_for(std::chrono::duration_cast<Milliseconds>(std::chrono::duration<double>(wait)));
        }
    }
    bool save(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context, JirachiPlayer& player, const PlayClock& clock, int64_t aim
    ){
        //  "Would you like to save the game?", and "Is it okay to overwrite it?"
        player.press_a();
        if (!player.wait_for_question(true, 4000ms)){
            return false;
        }
        context.wait_for(300ms);
        player.press_a();
        if (!player.wait_for_question(false, 1500ms) || !player.wait_for_question(true, 5000ms)){
            player.press_b();
            return false;
        }
        const double when = clock.press_for(aim);
        if (player.now() + 0.5 > when){
            player.press_b();
            return false;
        }
        player.press_a_at(when);
        if (!player.wait_for_question(false, 2000ms)){
            player.press_b();
            return false;
        }
        //  "SAVING... DON'T TURN OFF THE POWER."
        context.wait_for(10s);
        ShinyJirachi_Descriptor::Stats& stats = env.current_stats<ShinyJirachi_Descriptor::Stats>();
        stats.saves++;
        env.update_stats();
        return true;
    }

private:
    StaticTextOption HOW_TO;
    GuideOption GUIDE;
    IntegerEnumDropdownOption JIRACHI;
    SaveOption SAVE;
    SimpleIntegerOption<uint32_t> LONGEST;
    SimpleIntegerOption<int32_t> CORRECTION;
    EnumDropdownOption<ButtonPlaces> PLACES;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};

std::unique_ptr<GameConsole::ConsoleProgramInstance> ShinyJirachi_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<ShinyJirachi>();
}


}   //  namespace


void add_wishmaker_programs(std::vector<PanelEntry>& list){
    list.emplace_back("---- Shiny Jirachi (GameCube, experimental) ----");
    list.emplace_back(std::make_unique<ShinyJirachi_Descriptor>());
    list.emplace_back(std::make_unique<JirachiCalculator_Descriptor>());
}



//
//  Tests
//

namespace{

class Test_PokemonWishmaker_Window : public UnitTest{
public:
    Test_PokemonWishmaker_Window()
        : UnitTest("AIPlaysAll::PokemonWishmaker - the time in the save window")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        for (const auto& [text, minutes] : {
            std::pair<const char*, int64_t>
            {"0:10", 10}, {"0 : 10\n", 10}, {"o:1o", 10}, {"12:34", 12 * 60 + 34}, {"0:07", 7}, {"107", 67},
            {"999:59", 999 * 60 + 59}, {"0:60", -1}, {"10", -1}, {"0:1", -1}, {"play", -1}, {"", -1}, {"1:234", -1},
        }){
            const int64_t read = wishmaker_read_minutes(text);
            if (read != minutes){
                failures += std::string(text) + " is read as " + std::to_string(read) + "\n";
            }
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


//  The menu of START, drawn here: five to eight lines in the window from tile
//  (22, 0) on, its frame in "border". No picture of the game is in this file.
ImageRGB32 drawn_start_menu(size_t height, int lines, int cursor, uint32_t border){
    const size_t width = height * 16 / 9;
    const ImageFloatBox game = PokemonRSE::GameSettings::instance().GAME_BOX;
    ImageRGB32 ret(width, height);
    ret.fill(0xff101010);
    auto box = [&](double x, double y, double box_width, double box_height, uint32_t color){
        auto column = [&](double place){
            return std::min((size_t)((game.x + game.width * place / 240) * (double)width + 0.5), width);
        };
        auto row = [&](double place){
            return std::min((size_t)((game.y + game.height * place / 160) * (double)height + 0.5), height);
        };
        for (size_t r = row(y); r < row(y + box_height); r++){
            for (size_t c = column(x); c < column(x + box_width); c++){
                ret.pixel(c, r) = color;
            }
        }
    };
    box(0, 0, 240, 160, 0xff73c6a5);
    if (lines == 0){
        return ret;
    }
    box(176, 0, 64, 16 * lines + 32, border);
    box(184, 8, 48, 16 * lines + 16, 0xffffffff);
    for (int line = 0; line < lines; line++){
        //  Something like letters, with their shadow.
        for (int letter = 0; letter < 4 + line % 4; letter++){
            const double x = 184 + 6 * letter;
            const double y = 18 + 16 * line;
            box(x + 1, y + 1, 5, 11, 0xffd0d0c8);
            box(x, y, 1, 11, 0xff4a4a4a);
            box(x + 4, y, 1, 11, 0xff4a4a4a);
            box(x, y + 5, 5, 1, 0xff4a4a4a);
        }
    }
    const double top = 16 + 16 * cursor;
    box(184, top, 48, 1, 0xffff635a);
    box(184, top + 15, 48, 1, 0xffff635a);
    box(183, top + 1, 1, 14, 0xffff635a);
    box(232, top + 1, 1, 14, 0xffff635a);
    return ret;
}

class Test_PokemonWishmaker_StartMenu : public UnitTest{
public:
    Test_PokemonWishmaker_StartMenu()
        : UnitTest("AIPlaysAll::PokemonWishmaker - SAVE in the menu of START")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        for (size_t height : {480u, 720u, 1080u}){
            if (wishmaker_menu(drawn_start_menu(height, 0, 0, 0)) != WishmakerMenu::CLOSED){
                return "A menu was seen where there is none, at " + std::to_string(height) + "p.";
            }
            //  A frame of the windows can be as red as the cursor.
            for (uint32_t border : {0xff6b84bdu, 0xffe6524au}){
                for (int lines = 5; lines <= 8; lines++){
                    for (int cursor = 0; cursor < lines; cursor++){
                        //  SAVE, OPTION, EXIT.
                        const WishmakerMenu expected = cursor == lines - 3 ? WishmakerMenu::ON_SAVE : WishmakerMenu::OPEN;
                        const WishmakerMenu read = wishmaker_menu(drawn_start_menu(height, lines, cursor, border));
                        if (read != expected){
                            return "Line " + std::to_string(cursor + 1) + " of " + std::to_string(lines) + " at " + std::to_string(height) +
                                "p was read as " + (read == WishmakerMenu::CLOSED ? "no menu" : read == WishmakerMenu::OPEN ? "not SAVE" : "SAVE") + ".";
                        }
                    }
                }
            }
        }
        return true;
    }
};

}

void add_tests_PokemonWishmakerPrograms(UnitTestDatabase& database){
    database.add<Test_PokemonWishmaker_Window>();
    database.add<Test_PokemonWishmaker_StartMenu>();
}



}
}

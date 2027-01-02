/*  AIPlaysAll Pokémon Ultra Sun and Ultra Moon: "Auto Story"
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stdint.h>
#include <string>
#include <QByteArray>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QIODevice>
#include <QSaveFile>
#include <QString>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "../AIPlaysAll_3DS.h"
#include "../AIPlaysAll_UsumRngPrograms.h"
#include "UsumStory_Beginning.h"
#include "UsumStory_Story_Program.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace UsumStory{


namespace{


enum class TextSpeed : uint8_t{
    SLOW,
    NORMAL,
    FAST,
};
enum class BattleStyle : uint8_t{
    SWITCH,
    SET,
};
//  In the order of the screen.
enum class Photo : uint8_t{
    BOY1,
    BOY2,
    BOY3,
    BOY4,
    GIRL1,
    GIRL2,
    GIRL3,
    GIRL4,
};
enum class Starter : uint8_t{
    ROWLET,
    LITTEN,
    POPPLIO,
};


QString story_folder(){
    return QString::fromStdString(USER_FILE_PATH()) + "3DS/";
}

//  The way that the program has found, for the next time.
class MapFile{
public:
    std::string read() const{
        QFile file(path());
        return file.open(QIODevice::ReadOnly) ? file.readAll().toStdString() : std::string();
    }
    void write(const std::string& json){
        if (json.empty() || json == m_written){
            return;
        }
        QDir().mkpath(story_folder());
        //  (The old one stays until the new one is complete.)
        QSaveFile file(path());
        const QByteArray bytes = QByteArray::fromStdString(json);
        if (file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit()){
            m_written = json;
        }else{
            m_ok = false;
        }
    }
    bool ok() const{ return m_ok; }
    std::string name() const{ return path().toStdString(); }

private:
    static QString path(){ return story_folder() + "UltraSunMoon-map.json"; }
    std::string m_written;
    bool m_ok = true;
};

//  One line after the other, each in the file at once: nothing is lost when something
//  breaks off.
class RunFile{
public:
    RunFile(){
        QDir().mkpath(story_folder());
        m_file.setFileName(story_folder() + "UltraSunMoon-story-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss") + ".jsonl");
    }
    bool open(){
        return m_file.open(QIODevice::WriteOnly);
    }
    void write(const std::string& line){
        m_ok = m_ok && m_file.write(QByteArray::fromStdString(line + "\n")) >= 0 && m_file.flush();
    }
    bool ok() const{ return m_ok; }
    std::string name() const{ return m_file.fileName().toStdString(); }

private:
    QFile m_file;
    bool m_ok = true;
};


class AutoStory : public ComputerProgramInstance{
public:
    AutoStory()
        : SETUP_TEXT(
            "<b>Experimental:</b> new, and played only in a made-up game, not on a 3DS yet: tell us how it goes.<br>"
            "<b>What it does:</b> the beginning of a new game. It chooses the language and the photo, types your name, goes through the film and the "
            "conversations, sets the options, walks from the bedroom to Route 1, takes the first Pokémon that you want, without a nickname, and saves. "
            "There it stops: it does not play the rest of the story yet.<br>"
            "<b>How it finds the way:</b> nobody has published where the walls and the doors are, so it tries where it can walk, and remembers it for the next "
            "time. Where it finds no way, it asks you in the log to walk a piece by hand, and goes on by itself after that.<br>"
            "<b>Before you start:</b> open a game without a save, and wait for the first screen: the choice of the language. Or start the program "
            "later, anywhere before the first Pokémon: it goes on from where the game is. It never begins a new game over a save: at the menu with "
            "CONTINUE it stops.<br>"
            "<b>Take care:</b> the game does not let you change the language, the photo and the name later. Do not touch the 3DS while the program plays, "
            "unless it asks you to.<br>"
            "<b>At the end:</b> send us the file that the log names, also when it went wrong: with it the next version knows the way. Your name, your "
            "trainer ID and the address of the 3DS are not in it."
        )
        , LANGUAGE(
            "<b>Language of the game:</b><br>It cannot be changed later. In Japanese, Korean and Chinese you type the name yourself: the program does not "
            "know those keyboards.",
            {
                {Language::ENGLISH,             "english",              "English"},
                {Language::SPANISH,             "spanish",              "Español"},
                {Language::FRENCH,              "french",               "Français"},
                {Language::GERMAN,              "german",               "Deutsch"},
                {Language::ITALIAN,             "italian",              "Italiano"},
                {Language::JAPANESE,            "japanese",             "日本語 (Japanese)"},
                {Language::KOREAN,              "korean",               "한국어 (Korean)"},
                {Language::CHINESE_SIMPLIFIED,  "chinese-simplified",   "简体中文 (Simplified Chinese)"},
                {Language::CHINESE_TRADITIONAL, "chinese-traditional",  "繁體中文 (Traditional Chinese)"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            Language::ENGLISH
        )
        , PHOTO(
            "<b>Photo:</b><br>The four boys should be in the upper row of the screen and the four girls below them, each counted from the left. The second "
            "one of each row is the player in the pictures of the game.",
            {
                {Photo::BOY1,   "boy1",     "Boy 1"},
                {Photo::BOY2,   "boy2",     "Boy 2"},
                {Photo::BOY3,   "boy3",     "Boy 3"},
                {Photo::BOY4,   "boy4",     "Boy 4"},
                {Photo::GIRL1,  "girl1",    "Girl 1"},
                {Photo::GIRL2,  "girl2",    "Girl 2"},
                {Photo::GIRL3,  "girl3",    "Girl 3"},
                {Photo::GIRL4,  "girl4",    "Girl 4"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            Photo::BOY1
        )
        , NAME(
            false,
            "<b>Your name in the game:</b><br>At most 12 letters. It cannot be changed later.",
            LockMode::LOCK_WHILE_RUNNING,
            "", "1 to 12 letters"
        )
        , TEXT_SPEED(
            "<b>Text speed:</b>",
            {
                {TextSpeed::SLOW,   "slow",     "Slow"},
                {TextSpeed::NORMAL, "normal",   "Normal"},
                {TextSpeed::FAST,   "fast",     "Fast"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            TextSpeed::FAST
        )
        , BATTLE_EFFECTS(
            "<b>Battle effects:</b><br>The films of the moves. Battles are faster without them.",
            LockMode::LOCK_WHILE_RUNNING,
            false
        )
        , BATTLE_STYLE(
            "<b>Battle style:</b><br>Switch: the game asks whether you want another Pokémon when one of a Trainer faints. Set: it does not ask.",
            {
                {BattleStyle::SWITCH,   "switch",   "Switch"},
                {BattleStyle::SET,      "set",      "Set"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            BattleStyle::SET
        )
        , L_IS_A(
            "<b>L does the same as A:</b><br>The option \"L=A\" of the game.",
            LockMode::LOCK_WHILE_RUNNING,
            false
        )
        , STARTER(
            "<b>First Pokémon:</b><br>It gets no nickname.",
            {
                {Starter::ROWLET,   "rowlet",   "Rowlet"},
                {Starter::LITTEN,   "litten",   "Litten"},
                {Starter::POPPLIO,  "popplio",  "Popplio"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            Starter::LITTEN
        )
        , SAVE(
            "<b>Save at the end:</b><br>Off: the program stops as soon as you have your first Pokémon, for example to look at it before you save.",
            LockMode::LOCK_WHILE_RUNNING,
            true
        )
        , MAY_ASK(
            "<b>The program may ask you for help:</b><br>Where it finds no way, it waits at most 30 minutes until you have walked a piece by hand. Off: it "
            "stops there.",
            LockMode::LOCK_WHILE_RUNNING,
            true
        )
        , NOTIFICATION_HELP("The program needs your help", true, true, ImageAttachmentMode::NO_SCREENSHOT, {"Notifs"})
        , NOTIFICATIONS({
            &NOTIFICATION_HELP,
            &NOTIFICATION_PROGRAM_FINISH,
            &NOTIFICATION_ERROR_FATAL,
        })
    {
        PA_ADD_OPTION(SETUP_TEXT);
        PA_ADD_STATIC(NEEDS);
        PA_ADD_OPTION(LANGUAGE);
        PA_ADD_OPTION(PHOTO);
        PA_ADD_OPTION(NAME);
        PA_ADD_OPTION(TEXT_SPEED);
        PA_ADD_OPTION(BATTLE_EFFECTS);
        PA_ADD_OPTION(BATTLE_STYLE);
        PA_ADD_OPTION(L_IS_A);
        PA_ADD_OPTION(STARTER);
        PA_ADD_OPTION(SAVE);
        PA_ADD_OPTION(MAY_ASK);
        PA_ADD_OPTION(NOTIFICATIONS);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        env.log(PROGRAM_NAME + " build " + PROGRAM_BUILD + " (Ultra Sun and Ultra Moon: Auto Story, experimental)", COLOR_BLUE);
        BeginningSettings settings;
        settings.language = LANGUAGE;
        settings.photo = (int)(Photo)PHOTO;
        settings.name = QString::fromStdString(NAME).trimmed().toStdString();
        if (!name_is_typed_by_hand(settings.language)){
            if (const std::string problem = problem_with_name(settings.name); !problem.empty()){
                throw UserSetupError(env.logger(), "Your name in the game: " + problem);
            }
        }
        settings.options.text_speed = (int)(TextSpeed)TEXT_SPEED;
        settings.options.battle_effects = BATTLE_EFFECTS;
        settings.options.battle_style_set = BATTLE_STYLE == BattleStyle::SET;
        settings.options.l_is_a = L_IS_A;
        settings.starter = (int)(Starter)STARTER;
        settings.save = SAVE;
        settings.may_ask = MAY_ASK;
        MapFile map;
        settings.map = map.read();

        const std::unique_ptr<UsumRng::Console> console = ThreeDS::make_luma_console(env.logger(), scope);
        try{
            if (!console->find_game()){
                throw UsumRng::Trouble{
                    "Ultra Sun or Ultra Moon does not run on the 3DS. Open it, wait until it asks for the language, and start the program again."
                };
            }
        }catch (UsumRng::Trouble& trouble){
            throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, trouble.message);
        }

        RunFile file;
        if (!file.open()){
            throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, "Could not write the file " + file.name() + ".");
        }
        BeginningTold told;
        told.line = [&](const std::string& line){ file.write(line); };
        told.map = [&](const std::string& json){ map.write(json); };
        told.ask = [&](const std::string& what){
            send_program_notification(env, NOTIFICATION_HELP, COLOR_ORANGE, "The program needs your help", {{"What to do:", what}}, "");
        };
        Beginning beginning(*console, settings, std::move(told));
        Beginning::End end;
        try{
            end = beginning.run();
        }catch (UsumRng::Trouble& trouble){
            close(env, file, map, beginning);
            throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, trouble.message);
        }catch (...){
            //  (Stop.)
            close(env, file, map, beginning);
            throw;
        }
        close(env, file, map, beginning);

        const std::string text =
            std::string("You have your first Pokémon: ") + starter_name(end.starter) + "." +
            (end.saved ? " The game is saved." : " The game is not saved: that is up to you.");
        env.log(text, COLOR_GREEN);
        send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, text);
    }

private:
    static void close(ProgramEnvironment& env, RunFile& file, MapFile& map, const Beginning& beginning){
        map.write(beginning.learned());
        if (!map.ok()){
            env.log("The way that the program found could not be written in " + map.name() + ". Is the disk full?", COLOR_RED);
        }
        if (file.ok()){
            env.log("Send us this file: " + file.name(), COLOR_BLUE);
        }else{
            env.log("Something could not be written in " + file.name() + ". Is the disk full?", COLOR_RED);
        }
    }

private:
    StaticTextOption SETUP_TEXT;
    StaticTextOption NEEDS{ThreeDS::USUM_NEEDS};
    EnumDropdownOption<Language> LANGUAGE;
    EnumDropdownOption<Photo> PHOTO;
    StringOption NAME;
    EnumDropdownOption<TextSpeed> TEXT_SPEED;
    BooleanCheckBoxOption BATTLE_EFFECTS;
    EnumDropdownOption<BattleStyle> BATTLE_STYLE;
    BooleanCheckBoxOption L_IS_A;
    EnumDropdownOption<Starter> STARTER;
    BooleanCheckBoxOption SAVE;
    BooleanCheckBoxOption MAY_ASK;
    EventNotificationOption NOTIFICATION_HELP;
    EventNotificationsOption NOTIFICATIONS;
};


}   //  namespace



AutoStory_Descriptor::AutoStory_Descriptor()
    : ComputerProgramDescriptor(
        "AIPlaysAll:USUMAutoStory",
        ThreeDS::USUM_LIST_NAME, "Auto Story",
        "",
        "Plays the beginning of a new game by itself, until you have your first Pokémon.",
        PanelQualityStanding::EXPERIMENTAL
    )
{}
std::unique_ptr<ComputerProgramInstance> AutoStory_Descriptor::make_instance() const{
    return std::make_unique<AutoStory>();
}


}
}
}

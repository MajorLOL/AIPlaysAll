/*  AIPlaysAll Pokémon Ultra Sun and Ultra Moon: "Record My Walk"
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <string>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Globals.h"
#include "../AIPlaysAll_3DS.h"
#include "../AIPlaysAll_UsumRngPrograms.h"
#include "UsumStory_Recorder.h"
#include "UsumStory_Program.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace UsumStory{


namespace{


//  One line after the other, each in the file at once: nothing is lost when something
//  breaks off.
class WalkFile{
public:
    WalkFile(){
        const QString folder = QString::fromStdString(USER_FILE_PATH()) + "3DS/";
        QDir().mkpath(folder);
        m_file.setFileName(folder + "UltraSunMoon-walk-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss") + ".jsonl");
    }
    bool open(){
        return m_file.open(QIODevice::WriteOnly);
    }
    void write(const std::string& line){
        m_ok = m_ok && m_file.write(QByteArray::fromStdString(line + "\n")) >= 0 && m_file.flush();
    }
    void remove(){ m_file.remove(); }
    bool ok() const{ return m_ok; }
    std::string name() const{ return m_file.fileName().toStdString(); }

private:
    QFile m_file;
    bool m_ok = true;
};


class RecordMyWalk : public ComputerProgramInstance{
public:
    RecordMyWalk()
        : SETUP_TEXT(
            "<b>Experimental:</b> new, and not tried on a 3DS yet: tell us how it goes.<br>"
            "<b>What it is for:</b> an Auto Story for these games. Nobody has published where the walls, the doors and the people are, so the "
            "program has to learn the way from players. You play, and it writes down where you walk.<br>"
            "<b>What it does:</b> it reads from the memory of the 3DS where you are, which doors you take, when somebody talks to you, which "
            "buttons you press then, whom you battle, and what changes in the story. It changes nothing and plays nothing.<br>"
            "<b>Before you start:</b> load your save, stand in the world, and press Start. Then play a piece of the story as you always do, "
            "with few detours. Any piece helps. The beginning helps most: from a new game to the first trial.<br>"
            "<b>At the end:</b> press Stop, and send us the file. The log says where it is. Your name, your trainer ID and the address of "
            "the 3DS are not in it, and neither is what you type on the keyboard."
        )
        , WALK_FIRST(
            "<b>Let the program walk a few steps first:</b><br>It holds the circle pad up, right, down and left for a second each. That shows how fast the "
            "player goes, and which way is up. Stand in the open for it, away from tall grass and doors.",
            LockMode::LOCK_WHILE_RUNNING,
            false
        )
    {
        PA_ADD_OPTION(SETUP_TEXT);
        PA_ADD_STATIC(NEEDS);
        PA_ADD_OPTION(WALK_FIRST);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        const std::string name = PROGRAM_NAME + " build " + PROGRAM_BUILD;
        env.log(name + " (Ultra Sun and Ultra Moon: Record My Walk, experimental)", COLOR_BLUE);
        const std::unique_ptr<UsumRng::Console> console = ThreeDS::make_luma_console(env.logger(), scope);
        try{
            if (!console->find_game()){
                throw UsumRng::Trouble{"Ultra Sun or Ultra Moon does not run on the 3DS. Open it, load the save, and start again."};
            }
        }catch (UsumRng::Trouble& trouble){
            throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, trouble.message);
        }

        WalkFile file;
        if (!file.open()){
            throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, "Could not write the file " + file.name() + ".");
        }
        Recorder recorder(*console, [&](const std::string& line){ file.write(line); });
        bool began = false;
        try{
            began = recorder.begin(name);
        }catch (World::Gone&){
            //  (Below.)
        }catch (UsumRng::Trouble& trouble){
            file.remove();
            throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, trouble.message);
        }catch (...){
            file.remove();
            throw;
        }
        if (!began){
            file.remove();
            throw OperationFailedException(
                ErrorReportMode::NO_ERROR_REPORT,
                "The memory of the game is not as expected, so there is nothing to record. It has to be version 1.2, with the save loaded and the "
                "player in the world. Send us the log: it says what was different."
            );
        }
        try{
            record(scope, *console, recorder);
        }catch (World::Gone&){
            close(env, file, recorder);
            throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, "The game was closed, or started again, during the first steps.");
        }catch (UsumRng::Trouble& trouble){
            close(env, file, recorder);
            throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, trouble.message);
        }catch (...){
            //  (Stop.)
            close(env, file, recorder);
            throw;
        }
    }

private:
    void record(CancellableScope& scope, UsumRng::Console& console, Recorder& recorder) const{
        if (WALK_FIRST){
            recorder.walk_to_all_sides();
        }
        while (true){
            double wait_ms = 0;
            try{
                wait_ms = recorder.step();
            }catch (World::Gone&){
                //  (An older 3DS restarts then, and Luma3DS has to be turned on again.)
                recorder.was_away();
                console.log("The game is gone: it was closed, or started again. The program waits until it is back.", UsumRng::Console::Say::BAD);
                while (!console.find_game()){
                    scope.wait_for(std::chrono::seconds(2));
                }
                console.log("The game is back.", UsumRng::Console::Say::STEP);
            }
            scope.wait_for(std::chrono::milliseconds(std::max<int64_t>(std::llround(wait_ms), 1)));
        }
    }
    static void close(ProgramEnvironment& env, WalkFile& file, Recorder& recorder){
        recorder.end();
        const Recorder::Totals& totals = recorder.totals();
        env.log(
            "Recorded: " + std::to_string(totals.doors) + " doors, " + std::to_string(totals.events) + " conversations or other events, " +
            std::to_string(totals.battles) + " battles."
        );
        if (file.ok()){
            env.log("Send us this file: " + file.name(), COLOR_BLUE);
        }else{
            env.log("Something could not be written in " + file.name() + ". Is the disk full?", COLOR_RED);
        }
    }

private:
    StaticTextOption SETUP_TEXT;
    StaticTextOption NEEDS{ThreeDS::USUM_NEEDS};
    BooleanCheckBoxOption WALK_FIRST;
};


}   //  namespace



RecordMyWalk_Descriptor::RecordMyWalk_Descriptor()
    : ComputerProgramDescriptor(
        "AIPlaysAll:USUMRecordMyWalk",
        ThreeDS::USUM_LIST_NAME, "Record My Walk",
        "",
        "You play, and the program writes down where you walk: the first step to an Auto Story for these games.",
        PanelQualityStanding::EXPERIMENTAL
    )
{}
std::unique_ptr<ComputerProgramInstance> RecordMyWalk_Descriptor::make_instance() const{
    return std::make_unique<RecordMyWalk>();
}


}
}
}

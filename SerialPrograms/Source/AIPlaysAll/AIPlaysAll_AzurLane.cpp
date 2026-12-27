/*  AIPlaysAll Azur Lane (the phone, over USB)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <atomic>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/Tools/ProgramEnvironment.h"
#include "ComputerPrograms/ComputerProgram.h"
#include "ClaudePlays/ClaudePlays_GameCard.h"
#include "AIPlaysAll_StuckWatch.h"
#include "AIPlaysAll_AzurLanePlay.h"
#include "AIPlaysAll_AzurLane.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace AzurLane{

using namespace PhoneGame;

namespace{


const char* const LIST_NAME = "Azur Lane";

const char* const SETUP =
    "<b>Experimental:</b> new, and not tried on a phone yet. Stay with it the first time, and tell us how it goes.<br>"
    "<b>A program that plays for you is most likely against the rules of Azur Lane</b> and can get the account "
    "suspended: use a spare account, at your own risk.<br>"
    "<b>What it needs:</b> an Android phone on this computer's USB (the setup, console \"Android phone\") with the "
    "English version of Azur Lane, signed in.<br>"
    "<b>It never spends</b> Gems or money, and never retires, scraps or enhances a ship.";


struct AzurLaneStats : public StatsTracker{
    AzurLaneStats()
        : sorties(m_stats["Sorties"])
        , commissions(m_stats["Commissions"])
        , collected(m_stats["Collected"])
    {
        m_display_order.emplace_back("Sorties");
        m_display_order.emplace_back("Commissions");
        m_display_order.emplace_back("Collected");
    }

    std::atomic<uint64_t>& sorties;
    std::atomic<uint64_t>& commissions;
    std::atomic<uint64_t>& collected;
};

void count(ProgramEnvironment& env, Event event){
    AzurLaneStats& stats = env.current_stats<AzurLaneStats>();
    switch (event){
    case Event::SORTIE:         stats.sorties++;        break;
    case Event::COMMISSION:     stats.commissions++;    break;
    case Event::COLLECTED:      stats.collected++;      break;
    case Event::STILL_BUSY:
        //  A sortie takes minutes: not stuck.
        note_run_progress();
        return;
    }
    env.update_stats();
}

PhoneOptions phone_options(){
    PhoneOptions options;
    options.game = LIST_NAME;
    options.package = PACKAGE;
    return options;
}


class AzurLaneDescriptor : public ComputerProgramDescriptor{
public:
    using Make = std::unique_ptr<ComputerProgramInstance> (*)();

    AzurLaneDescriptor(const std::string& identifier, const std::string& name, const std::string& description, Make make)
        : ComputerProgramDescriptor(identifier, LIST_NAME, name, "", description, PanelQualityStanding::EXPERIMENTAL)
        , m_make(make)
    {}
    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override{
        return m_make();
    }
    virtual std::unique_ptr<StatsTracker> make_stats() const override{
        return std::make_unique<AzurLaneStats>();
    }

private:
    const Make m_make;
};


//  What the programs have in common.
class AzurLaneProgram : public ComputerProgramInstance{
protected:
    explicit AzurLaneProgram(const char* about)
        : SETUP_TEXT(SETUP)
        , ABOUT_TEXT(about)
        , DOWNLOAD(
            "<b>Let the game download its data:</b><br>After an update the game asks this before it opens. Off: the "
            "program stops there. Have the phone on Wi-Fi.",
            LockMode::LOCK_WHILE_RUNNING,
            true
        )
    {
        PA_ADD_OPTION(SETUP_TEXT);
        PA_ADD_OPTION(ABOUT_TEXT);
    }

    void play(ProgramEnvironment& env, CancellableScope& scope, const std::function<void(AgentPhone&, AzurLanePlayer&)>& what) const{
        env.log(PROGRAM_NAME + " build " + PROGRAM_BUILD + " (Azur Lane, experimental)", COLOR_BLUE);
        AgentPhone phone(env, scope, phone_options());
        PlayOptions options;
        options.download = DOWNLOAD;
        options.happened = [&env](Event event){ count(env, event); };
        AzurLanePlayer player(phone, std::move(options));
        play_program([&]{ what(phone, player); });
    }

    StaticTextOption SETUP_TEXT;
    StaticTextOption ABOUT_TEXT;
    BooleanCheckBoxOption DOWNLOAD;
};


//  ---- The daily round

class DailyRound : public AzurLaneProgram{
public:
    DailyRound()
        : AzurLaneProgram(
            "<b>What it does:</b> starts the game and goes through the parts below one after the other, each from the "
            "home screen. A part that does not work out is skipped, and named at the end."
        )
        , COMMISSIONS(
            "<b>Commissions:</b><br>Collect the ones that are done, and send out every free fleet with the ships that "
            "the game recommends: the urgent ones first. Some take a little Oil.",
            LockMode::LOCK_WHILE_RUNNING, true
        )
        , MISSIONS("<b>Missions:</b><br>Collect the missions that are done.", LockMode::LOCK_WHILE_RUNNING, true)
        , CLOSE_GAME("<b>Close the game at the end</b>", LockMode::LOCK_WHILE_RUNNING, true)
    {
        PA_ADD_OPTION(COMMISSIONS);
        PA_ADD_OPTION(MISSIONS);
        PA_ADD_OPTION(DOWNLOAD);
        PA_ADD_OPTION(CLOSE_GAME);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        play(env, scope, [&](AgentPhone& phone, AzurLanePlayer& player){
            RoundOptions round;
            round.commissions = COMMISSIONS;
            round.missions = MISSIONS;
            player.start();
            QStringList missed;
            player.daily_round(round, missed);
            if (CLOSE_GAME){
                phone.stop_app(PACKAGE);
            }
            if (missed.isEmpty()){
                phone.log("The daily round is done.", COLOR_GREEN);
            }else{
                phone.log("The daily round is done, without: " + missed.join(", ") + ". The log above says why.", COLOR_ORANGE);
            }
        });
    }

private:
    BooleanCheckBoxOption COMMISSIONS;
    BooleanCheckBoxOption MISSIONS;
    BooleanCheckBoxOption CLOSE_GAME;
};


//  ---- A stage, again and again

class RepeatStage : public AzurLaneProgram{
public:
    RepeatStage()
        : AzurLaneProgram(
            "<b>What it does:</b> starts the stage that is open on the phone again and again, with the game's own "
            "Auto-Search. Touch the stage on its chapter first, so that its window with the start button is open. A stage "
            "has Auto-Search once it is safe and has Clearing Mode. With Repeat Sortie on in the game, each start counts "
            "once. The program stops when the dock is full, the ships are tired, the Oil is used up or a battle is lost."
        )
        , TIMES(
            "<b>How many times:</b><br>0: until something ends it.",
            LockMode::LOCK_WHILE_RUNNING, 10, 0, 9999
        )
    {
        PA_ADD_OPTION(TIMES);
        PA_ADD_OPTION(DOWNLOAD);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        play(env, scope, [&](AgentPhone&, AzurLanePlayer& player){
            player.repeat_stage((int)TIMES);
        });
    }

private:
    SimpleIntegerOption<uint32_t> TIMES;
};


template <typename Program>
std::unique_ptr<ComputerProgramInstance> make(){
    return std::make_unique<Program>();
}


}   //  namespace


AzurLaneList::AzurLaneList()
    : PanelListDescriptor(LIST_NAME)
{
    m_icon = QImage_to_ImageRGB32(ClaudePlays::make_game_card(LIST_NAME, qRgb(0x1f, 0x5f, 0xb8)));
}

std::vector<PanelEntry> AzurLaneList::make_panels() const{
    std::vector<PanelEntry> ret;
    ret.emplace_back("---- Azur Lane (experimental) ----");
    ret.emplace_back(std::make_unique<AzurLaneDescriptor>(
        "AIPlaysAll:AzurLaneDailyRound", "Daily Round",
        "Collects the commissions and starts new ones, and collects the missions.",
        make<DailyRound>
    ));
    ret.emplace_back(std::make_unique<AzurLaneDescriptor>(
        "AIPlaysAll:AzurLaneRepeatStage", "Repeat a Stage",
        "Plays the open stage again and again with Auto-Search.",
        make<RepeatStage>
    ));
    return ret;
}


}
}
}

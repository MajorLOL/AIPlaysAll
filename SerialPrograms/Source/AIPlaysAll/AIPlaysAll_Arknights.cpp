/*  AIPlaysAll Arknights (the phone, over USB)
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
#include "AIPlaysAll_ArknightsPlay.h"
#include "AIPlaysAll_Arknights.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Arknights{

using namespace PhoneGame;

namespace{


const char* const LIST_NAME = "Arknights";

const char* const SETUP =
    "<b>Experimental:</b> new, and not tried on a phone yet. Stay with it the first time, and tell us how it goes.<br>"
    "<b>A program that plays for you is most likely against the rules of Arknights</b> and can get the account "
    "suspended: use a spare account, at your own risk.<br>"
    "<b>What it needs:</b> an Android phone on this computer's USB (the setup, console \"Android phone\") with the "
    "English version of Arknights, signed in, and its standard home screen (no other theme).<br>"
    "<b>It never spends</b> Originite Prime, Orundum or money.";


struct ArknightsStats : public StatsTracker{
    ArknightsStats()
        : battles(m_stats["Battles"])
        , lost(m_stats["Lost"])
        , recruited(m_stats["Recruited"])
        , hired(m_stats["Hired"])
        , collected(m_stats["Collected"])
        , potions(m_stats["Potions"])
    {
        m_display_order.emplace_back("Battles");
        m_display_order.emplace_back("Lost", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Recruited");
        m_display_order.emplace_back("Hired");
        m_display_order.emplace_back("Collected");
        m_display_order.emplace_back("Potions", HIDDEN_IF_ZERO);
    }

    std::atomic<uint64_t>& battles;
    std::atomic<uint64_t>& lost;
    std::atomic<uint64_t>& recruited;
    std::atomic<uint64_t>& hired;
    std::atomic<uint64_t>& collected;
    std::atomic<uint64_t>& potions;
};

void count(ProgramEnvironment& env, Event event){
    ArknightsStats& stats = env.current_stats<ArknightsStats>();
    switch (event){
    case Event::BATTLE_WON:     stats.battles++;    break;
    case Event::BATTLE_LOST:    stats.lost++;       break;
    case Event::RECRUITED:      stats.recruited++;  break;
    case Event::HIRED:          stats.hired++;      break;
    case Event::COLLECTED:      stats.collected++;  break;
    case Event::POTION:         stats.potions++;    break;
    case Event::STILL_BUSY:
        //  A battle takes minutes: not stuck.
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


class ArknightsDescriptor : public ComputerProgramDescriptor{
public:
    using Make = std::unique_ptr<ComputerProgramInstance> (*)();

    ArknightsDescriptor(const std::string& identifier, const std::string& name, const std::string& description, Make make)
        : ComputerProgramDescriptor(identifier, LIST_NAME, name, "", description, PanelQualityStanding::EXPERIMENTAL)
        , m_make(make)
    {}
    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override{
        return m_make();
    }
    virtual std::unique_ptr<StatsTracker> make_stats() const override{
        return std::make_unique<ArknightsStats>();
    }

private:
    const Make m_make;
};


//  What the three programs have in common.
class ArknightsProgram : public ComputerProgramInstance{
protected:
    explicit ArknightsProgram(const char* about)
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

    void play(ProgramEnvironment& env, CancellableScope& scope, const std::function<void(AgentPhone&, ArknightsPlayer&)>& what) const{
        env.log(PROGRAM_NAME + " build " + PROGRAM_BUILD + " (Arknights, experimental)", COLOR_BLUE);
        AgentPhone phone(env, scope, phone_options());
        PlayOptions options;
        options.download = DOWNLOAD;
        options.happened = [&env](Event event){ count(env, event); };
        ArknightsPlayer player(phone, std::move(options));
        play_program([&]{ what(phone, player); });
    }

    StaticTextOption SETUP_TEXT;
    StaticTextOption ABOUT_TEXT;
    BooleanCheckBoxOption DOWNLOAD;
};


//  ---- The daily round

class DailyRound : public ArknightsProgram{
public:
    DailyRound()
        : ArknightsProgram(
            "<b>What it does:</b> starts the game and goes through the parts below one after the other, each from the "
            "home screen. A part that does not work out is skipped, and named at the end."
        )
        , BASE("<b>Base:</b><br>Collect the products, the orders and the trust.", LockMode::LOCK_WHILE_RUNNING, true)
        , FRIENDS("<b>Friends:</b><br>Visit the Bases of friends, for credits.", LockMode::LOCK_WHILE_RUNNING, true)
        , CREDITS("<b>Credit Store:</b><br>Claim the credits of the day. Nothing is bought.", LockMode::LOCK_WHILE_RUNNING, true)
        , RECRUIT(
            "<b>Recruit:</b><br>Hire who is ready and start new recruitments of nine hours, with the tags that promise "
            "the most stars.",
            LockMode::LOCK_WHILE_RUNNING, true
        )
        , LEAVE_SENIOR(
            "<b>Leave the tag Senior Operator to me:</b><br>A recruitment with Top Operator among its tags is always "
            "left for you to choose. With this on, one with Senior Operator too.",
            LockMode::LOCK_WHILE_RUNNING, false
        )
        , STAGE(
            "<b>Use up the Sanity:</b><br>Repeat the stage you played last (\"To the most recent stage\") with Auto "
            "Deploy until the Sanity is used up. Without potions.",
            LockMode::LOCK_WHILE_RUNNING, false
        )
        , MISSIONS("<b>Missions:</b><br>Collect the daily and the weekly missions.", LockMode::LOCK_WHILE_RUNNING, true)
        , CLOSE_GAME("<b>Close the game at the end</b>", LockMode::LOCK_WHILE_RUNNING, true)
    {
        PA_ADD_OPTION(BASE);
        PA_ADD_OPTION(FRIENDS);
        PA_ADD_OPTION(CREDITS);
        PA_ADD_OPTION(RECRUIT);
        PA_ADD_OPTION(LEAVE_SENIOR);
        PA_ADD_OPTION(STAGE);
        PA_ADD_OPTION(MISSIONS);
        PA_ADD_OPTION(DOWNLOAD);
        PA_ADD_OPTION(CLOSE_GAME);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        play(env, scope, [&](AgentPhone& phone, ArknightsPlayer& player){
            RoundOptions round;
            round.base = BASE;
            round.friends = FRIENDS;
            round.credits = CREDITS;
            round.recruit = RECRUIT;
            round.recruitment.leave_senior = LEAVE_SENIOR;
            round.stage = STAGE;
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
    BooleanCheckBoxOption BASE;
    BooleanCheckBoxOption FRIENDS;
    BooleanCheckBoxOption CREDITS;
    BooleanCheckBoxOption RECRUIT;
    BooleanCheckBoxOption LEAVE_SENIOR;
    BooleanCheckBoxOption STAGE;
    BooleanCheckBoxOption MISSIONS;
    BooleanCheckBoxOption CLOSE_GAME;
};


//  ---- A stage, again and again

class RepeatStage : public ArknightsProgram{
public:
    RepeatStage()
        : ArknightsProgram(
            "<b>What it does:</b> starts the stage that is open on the phone again and again, with the game's own Auto "
            "Deploy. Open the page of the stage first (the one with the blue Start button). A stage has Auto Deploy "
            "once you cleared it with 3 stars. With more than one battle a start in the game, each start counts once."
        )
        , TIMES(
            "<b>How many times:</b><br>0: until the Sanity is used up.",
            LockMode::LOCK_WHILE_RUNNING, 0, 0, 9999
        )
        , POTIONS(
            "<b>Sanity potions:</b><br>When the Sanity is used up, take a potion at most this many times. Originite "
            "Prime is never used.",
            LockMode::LOCK_WHILE_RUNNING, 0, 0, 99
        )
    {
        PA_ADD_OPTION(TIMES);
        PA_ADD_OPTION(POTIONS);
        PA_ADD_OPTION(DOWNLOAD);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        play(env, scope, [&](AgentPhone&, ArknightsPlayer& player){
            StageOptions options;
            options.times = (int)TIMES;
            options.potions = (int)POTIONS;
            player.repeat_stage(options);
        });
    }

private:
    SimpleIntegerOption<uint32_t> TIMES;
    SimpleIntegerOption<uint32_t> POTIONS;
};


//  ---- Recruit

class Recruit : public ArknightsProgram{
public:
    Recruit()
        : ArknightsProgram(
            "<b>What it does:</b> hires who is ready and fills the empty slots: it reads the five tags, chooses those "
            "that promise the most stars and starts a recruitment of nine hours. A recruitment with the tag Top Operator is always left for you to choose."
        )
        , MOST(
            "<b>New recruitments:</b><br>Start at most this many. Each one takes a Recruitment Permit.",
            LockMode::LOCK_WHILE_RUNNING, 4, 0, 4
        )
        , LEAVE_SENIOR(
            "<b>Leave the tag Senior Operator to me:</b><br>A recruitment with Top Operator among its tags is always "
            "left for you to choose. With this on, one with Senior Operator too.",
            LockMode::LOCK_WHILE_RUNNING, false
        )
        , REFRESH(
            "<b>Refresh the tags:</b><br>When no tag promises more than 3 stars, ask for new tags as long as the game "
            "allows it.",
            LockMode::LOCK_WHILE_RUNNING, true
        )
    {
        PA_ADD_OPTION(MOST);
        PA_ADD_OPTION(LEAVE_SENIOR);
        PA_ADD_OPTION(REFRESH);
        PA_ADD_OPTION(DOWNLOAD);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        play(env, scope, [&](AgentPhone&, ArknightsPlayer& player){
            RecruitOptions options;
            options.most = (int)MOST;
            options.leave_senior = LEAVE_SENIOR;
            options.refresh = REFRESH;
            //  Recruit stays as it is when it is open already. Otherwise the game is brought to its home screen first.
            if (place_of(player.look()) != Place::RECRUIT){
                player.start();
            }
            player.open_recruit();
            player.recruit(options);
        });
    }

private:
    SimpleIntegerOption<uint32_t> MOST;
    BooleanCheckBoxOption LEAVE_SENIOR;
    BooleanCheckBoxOption REFRESH;
};


template <typename Program>
std::unique_ptr<ComputerProgramInstance> make(){
    return std::make_unique<Program>();
}


}   //  namespace


ArknightsList::ArknightsList()
    : PanelListDescriptor(LIST_NAME)
{
    m_icon = QImage_to_ImageRGB32(ClaudePlays::make_game_card(LIST_NAME, qRgb(0x2b, 0x30, 0x38)));
}

std::vector<PanelEntry> ArknightsList::make_panels() const{
    std::vector<PanelEntry> ret;
    ret.emplace_back("---- Arknights (experimental) ----");
    ret.emplace_back(std::make_unique<ArknightsDescriptor>(
        "AIPlaysAll:ArknightsDailyRound", "Daily Round",
        "Collects the Base, visits friends, claims credits, recruits and collects the missions.",
        make<DailyRound>
    ));
    ret.emplace_back(std::make_unique<ArknightsDescriptor>(
        "AIPlaysAll:ArknightsRepeatStage", "Repeat a Stage",
        "Plays the open stage again and again with Auto Deploy, until the Sanity is used up.",
        make<RepeatStage>
    ));
    ret.emplace_back(std::make_unique<ArknightsDescriptor>(
        "AIPlaysAll:ArknightsRecruit", "Recruit",
        "Hires who is ready and recruits again, with the tags that promise the most stars.",
        make<Recruit>
    ));
    return ret;
}


}
}
}

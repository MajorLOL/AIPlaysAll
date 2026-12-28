/*  AIPlaysAll Arknights: what its programs have in common
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "Common/Cpp/CancellableScope.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/Tools/ProgramEnvironment.h"
#include "AIPlaysAll_StuckWatch.h"
#include "AIPlaysAll_ArknightsProgram.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Arknights{

using namespace PhoneGame;


const char* const LIST_NAME = "Arknights";


ArknightsStats::ArknightsStats()
    : battles(m_stats["Battles"])
    , lost(m_stats["Lost"])
    , recruited(m_stats["Recruited"])
    , hired(m_stats["Hired"])
    , collected(m_stats["Collected"])
    , potions(m_stats["Potions"])
    , crafted(m_stats["Crafted"])
    , operators(m_stats["Operators"])
    , starts(m_stats["Starts"])
{
    m_display_order.emplace_back("Battles");
    m_display_order.emplace_back("Lost", HIDDEN_IF_ZERO);
    m_display_order.emplace_back("Recruited");
    m_display_order.emplace_back("Hired");
    m_display_order.emplace_back("Collected");
    m_display_order.emplace_back("Potions", HIDDEN_IF_ZERO);
    m_display_order.emplace_back("Crafted", HIDDEN_IF_ZERO);
    m_display_order.emplace_back("Operators", HIDDEN_IF_ZERO);
    m_display_order.emplace_back("Starts", HIDDEN_IF_ZERO);
}


ArknightsDescriptor::ArknightsDescriptor(const std::string& identifier, const std::string& name, const std::string& description, Make make)
    : ComputerProgramDescriptor(identifier, LIST_NAME, name, "", description, PanelQualityStanding::EXPERIMENTAL)
    , m_make(make)
{}


namespace{

const char* const SETUP =
    "<b>Experimental:</b> new, and not tried on a phone yet. Stay with it the first time, and tell us how it goes.<br>"
    "<b>A program that plays for you is most likely against the rules of Arknights</b> and can get the account "
    "suspended: use a spare account, at your own risk.<br>"
    "<b>What it needs:</b> an Android phone on this computer's USB (the setup, console \"Android phone\") with the "
    "English version of Arknights, signed in, and its standard home screen (no other theme).<br>"
    "<b>It never spends</b> Originite Prime, Orundum or money.";
const char* const SETUP_WINDOW =
    "<b>Experimental:</b> new, and not tried on a PC yet. Stay with it the first time, and tell us how it goes.<br>"
    "<b>A program that plays for you is most likely against the rules of Arknights</b> and can get the account "
    "suspended: use a spare account, at your own risk.<br>"
    "<b>What it needs:</b> Windows, with the English version of Arknights open and signed in: its PC version, or the one "
    "in Google Play Games on PC. Its standard home screen (no other theme), in a window of 1280x720 or larger. "
    "Arknights: Endfield is another game, and is not played.<br>"
    "<b>It never spends</b> Originite Prime, Orundum or money.";


void count(ProgramEnvironment& env, Event event){
    ArknightsStats& stats = env.current_stats<ArknightsStats>();
    switch (event){
    case Event::BATTLE_WON:     stats.battles++;    break;
    case Event::BATTLE_LOST:    stats.lost++;       break;
    case Event::RECRUITED:      stats.recruited++;  break;
    case Event::HIRED:          stats.hired++;      break;
    case Event::COLLECTED:      stats.collected++;  break;
    case Event::POTION:         stats.potions++;    break;
    case Event::CRAFTED:        stats.crafted++;    break;
    case Event::OPERATOR:       stats.operators++;  break;
    case Event::START_SEEN:     stats.starts++;     break;
    case Event::STILL_BUSY:
        //  A battle takes minutes: not stuck.
        note_run_progress();
        return;
    }
    env.update_stats();
}

}   //  namespace


ArknightsProgram::~ArknightsProgram(){
    GAME.WHERE.remove_listener(*this);
}
ArknightsProgram::ArknightsProgram(const char* about)
    : SETUP_TEXT(SETUP)
    , SETUP_WINDOW_TEXT(SETUP_WINDOW)
    , ABOUT_TEXT(about)
    , DOWNLOAD(
        "<b>Let the game download its data:</b><br>After an update the game asks this before it opens. Off: the "
        "program stops there. Have the phone on Wi-Fi.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
{
    PA_ADD_OPTION(SETUP_TEXT);
    PA_ADD_OPTION(SETUP_WINDOW_TEXT);
    PA_ADD_OPTION(ABOUT_TEXT);
    PA_ADD_OPTION(GAME);
    ArknightsProgram::on_config_value_changed(this);
    GAME.WHERE.add_listener(*this);
}

void ArknightsProgram::on_config_value_changed(void*){
    const bool window = GAME.WHERE == Where::WINDOW;
    SETUP_TEXT.set_visibility(window ? ConfigOptionState::HIDDEN : ConfigOptionState::ENABLED);
    SETUP_WINDOW_TEXT.set_visibility(window ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
}

void ArknightsProgram::play(
    ProgramEnvironment& env, CancellableScope& scope,
    const std::function<void(PhoneGame::Host&, ArknightsPlayer&)>& what
) const{
    env.log(PROGRAM_NAME + " build " + PROGRAM_BUILD + " (Arknights, experimental)", COLOR_BLUE);
    PhoneOptions phone;
    phone.game = LIST_NAME;
    phone.package = PACKAGE;
    play_where(env, scope, GAME, phone, [&](Host& host){
        PlayOptions options;
        options.download = DOWNLOAD;
        options.happened = [&env](Event event){ count(env, event); };
        ArknightsPlayer player(host, std::move(options));
        what(host, player);
    });
}


}
}
}

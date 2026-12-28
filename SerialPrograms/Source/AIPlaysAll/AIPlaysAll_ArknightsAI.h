/*  AIPlaysAll Arknights: AI Plays (the phone, over USB)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  AI Plays of AIPlaysAll_PhonePlay.h for Arknights: what no fixed rule can play,
 *  because it is new each time. The player chooses what to play (a minigame or the
 *  stages of an event, Integrated Strategies, Reclamation Algorithm, or a goal of
 *  their own), and the AI is told how that part of the game works.
 *
 *  Originite Prime, Orundum and money are never spent: the AI is told so, and the
 *  program reads each window before it lets a touch through (PhoneLimits).
 *
 *  Experimental: not tried on a phone yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ArknightsAI_H
#define PokemonAutomation_AIPlaysAll_ArknightsAI_H

#include <stdint.h>
#include <memory>
#include <string>
#include "AIPlaysAll_PhonePlay.h"

namespace PokemonAutomation{
    class CancellableScope;
    class Logger;
    class UnitTestDatabase;
namespace AIPlaysAll{
namespace Arknights{


//  What AI Plays is for Arknights. Tools of its own for a battle belong in its make_tools.
const Android::PhonePreset& ai_preset();


//  ---- Integrated Strategies: an AI that plays a run past its first two floors, for the program of AIPlaysAll_ArknightsStrategies.h

//  The game as it plays it, on the same phone, and what it is told to do.
std::unique_ptr<ClaudePlays::Game> make_two_floors_game(Logger& logger, PhoneGame::Host& phone);
extern const char* const TWO_FLOORS_GOAL;

//  The session of that AI. The program looks at the screen itself and ends it when the run is on floor 3 or over.
class TwoFloorsHost : public ClaudePlays::Host{
public:
    enum class Run{
        UNDER_WAY,
        PASSED,         //  on floor 3
        OVER,           //  the page of the theme, without a run
    };
    TwoFloorsHost(PhoneGame::Host& phone, CancellableScope& scope);

    virtual void log(const std::string& text, Color color = Color()) override;
    virtual void show(const std::string& text, Color color) override;
    virtual void count(uint64_t actions, const ClaudePlays::PlayUsage& usage) override;
    virtual CancellableScope& scope() override{ return m_scope; }
    virtual bool asks_to_check() const override{ return false; }
    virtual std::string before_done(bool reached, uint64_t actions) override;
    virtual std::string after_action(uint64_t actions, bool& reached) override;

    //  How the run on the screen stands now.
    Run look();

private:
    PhoneGame::Host& m_phone;
    CancellableScope& m_scope;
    int m_sent_back = 0;
};


void add_tests_ArknightsAI(UnitTestDatabase& database);


}
}
}
#endif

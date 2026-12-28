/*  AIPlaysAll Arknights: what its programs have in common
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The programs on the tile of Arknights share what they count, the text above
 *  their options, and how they reach the game.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ArknightsProgram_H
#define PokemonAutomation_AIPlaysAll_ArknightsProgram_H

#include <atomic>
#include <functional>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "ComputerPrograms/ComputerProgram.h"
#include "AIPlaysAll_ArknightsPlay.h"
#include "AIPlaysAll_PhoneGameWindow.h"

namespace PokemonAutomation{
    class CancellableScope;
    class ProgramEnvironment;
namespace AIPlaysAll{
namespace Arknights{


extern const char* const LIST_NAME;


struct ArknightsStats : public StatsTracker{
    ArknightsStats();

    std::atomic<uint64_t>& battles;
    std::atomic<uint64_t>& lost;
    std::atomic<uint64_t>& recruited;
    std::atomic<uint64_t>& hired;
    std::atomic<uint64_t>& collected;
    std::atomic<uint64_t>& potions;
    std::atomic<uint64_t>& crafted;
    std::atomic<uint64_t>& operators;
    std::atomic<uint64_t>& starts;
};


class ArknightsDescriptor : public ComputerProgramDescriptor{
public:
    using Make = std::unique_ptr<ComputerProgramInstance> (*)();

    ArknightsDescriptor(const std::string& identifier, const std::string& name, const std::string& description, Make make);
    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override{
        return m_make();
    }
    virtual std::unique_ptr<StatsTracker> make_stats() const override{
        return std::make_unique<ArknightsStats>();
    }

private:
    const Make m_make;
};

template <typename Program>
std::unique_ptr<ComputerProgramInstance> make(){
    return std::make_unique<Program>();
}


class ArknightsProgram : public ComputerProgramInstance, private ConfigOption::Listener{
public:
    virtual ~ArknightsProgram();

protected:
    explicit ArknightsProgram(const char* about);

    //  Connects with the game and runs "what"; what only the player can do becomes the program's message.
    void play(
        ProgramEnvironment& env, CancellableScope& scope,
        const std::function<void(PhoneGame::Host&, ArknightsPlayer&)>& what
    ) const;

    StaticTextOption SETUP_TEXT;
    StaticTextOption SETUP_WINDOW_TEXT;
    StaticTextOption ABOUT_TEXT;
    PhoneGame::WhereOption GAME;
    BooleanCheckBoxOption DOWNLOAD;

private:
    //  The first text is for the phone or for the window.
    virtual void on_config_value_changed(void* object) override;
};


}
}
}
#endif

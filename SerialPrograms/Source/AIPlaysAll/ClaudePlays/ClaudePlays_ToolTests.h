/*  AIPlaysAll AI Plays: a made-up console for the tests of a game's tools
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Without the game: what the tools take and refuse, and what happens to a
 *  press when the screen says something that is not allowed. (The routines
 *  themselves need the game.)
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_ToolTests_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_ToolTests_H

#include <stddef.h>
#include <stdint.h>
#include <algorithm>
#include <chrono>
#include <functional>
#include <string>
#include <vector>
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "ClaudePlays_AnyGame.h"
#include "ClaudePlays_GameRules.h"
#include "ClaudePlays_Games.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


//  A console with one line of text on it, that goes on to the next one with
//  each press of A.
class TextConsole : public PlayConsole{
public:
    explicit TextConsole(GameId game) : m_game(game) {}

    std::vector<std::string> texts;
    GameRules rules;
    bool can_run = false;

    //  What reached the game.
    std::vector<std::string> pressed;
    size_t mashes = 0;
    //  The time that each routine was given.
    std::vector<std::chrono::milliseconds> routines;

    virtual const PadLayout& layout() const override{ return pro_controller_layout(); }
    virtual void hold(const PadInput& input, std::chrono::milliseconds) override{
        for (const std::string& button : input.buttons){
            pressed.push_back(button);
            if (button == "A"){
                m_at++;
            }
        }
    }
    virtual void mash(const std::string&, std::chrono::milliseconds) override{ mashes++; }
    virtual void wait(std::chrono::milliseconds) override{}
    virtual bool screen(const std::function<void(const ImageViewRGB32&)>& use) override{
        ImageRGB32 picture(320, 180);
        picture.fill(0xff808080u + (uint32_t)(m_at % 16) * 0x00080808u);
        use(picture);
        return true;
    }
    virtual std::string read_text(const ImageViewRGB32&) override{ return text(); }

    virtual bool checks_button(const std::string& button) const override{
        return rules.any() && rules_check_button(m_game, button);
    }
    virtual std::string why_not(const std::string&) override{
        return game_rule_refusal(m_game, rules, text());
    }
    virtual PlayResult run_routine(
        std::chrono::milliseconds limit, const std::function<PlayResult(RoutineTools&)>& routine
    ) override{
        if (!can_run){
            return PlayConsole::run_routine(limit, routine);
        }
        routines.push_back(limit);
        PlayResult result;
        result.text = "It ran.";
        return result;
    }

    size_t count(const std::string& button) const{
        return (size_t)std::count(pressed.begin(), pressed.end(), button);
    }

private:
    std::string text() const{
        return m_at < texts.size() ? texts[m_at] : std::string();
    }
    const GameId m_game;
    size_t m_at = 0;
};

//  Calls a tool of "game" as the AI does.
PlayResult call_tool(PlayConsole& console, GameId game, const std::string& name, const std::string& input);


struct ToolCase{
    const char* tool;
    const char* input;
    //  It runs a routine, or else it says that nothing was done.
    bool runs;
};
//  Empty: every tool of "game" is among "cases", each does what is said there,
//  and on a console that cannot run routines each one says so.
std::string tool_cases_failure(GameId game, const std::vector<ToolCase>& cases);


}
}
}
#endif

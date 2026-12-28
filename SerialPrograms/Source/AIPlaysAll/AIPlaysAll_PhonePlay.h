/*  AIPlaysAll Phone Play (AI Plays for one game on the phone)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  AI Plays on the phone is one program (AIPlaysAll_Android.cpp): an AI gets the
 *  screen of the phone and touches and swipes it toward a goal. What it is for one
 *  game is a preset: the tile it is on, the texts of its page, what the AI should
 *  know about the game, which app is started and what is never done there. A tile
 *  adds the program with
 *
 *      static const PhonePreset PRESET = ...;
 *      ret.emplace_back(make_phone_play(PRESET));
 *
 *  Android games and Pokemon GO are presets too (in AIPlaysAll_Android.cpp).
 *
 *  A preset can have topics, a choice on the page of what to play (a mode of the
 *  game), each with its own explanation for the AI, and tools of its own next to
 *  "touch" and "swipe" (PhoneTools): something the game needs and that a touch at a
 *  time is too slow for, such as the orders of a battle.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PhonePlay_H
#define PokemonAutomation_AIPlaysAll_PhonePlay_H

#include <stdint.h>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "ClaudePlays/ClaudePlays_Engine.h"
#include "AIPlaysAll_PhoneRules.h"

namespace PokemonAutomation{
    class Logger;
    class PanelDescriptor;
    class UnitTestDatabase;
namespace AIPlaysAll{
namespace PhoneGame{
    class Host;
}
namespace Android{


//  What to play in a game: a choice on the page of the program.
struct PlayTopic{
    //  Its name in the settings. Never change it.
    const char* slug;
    //  Its name in the list (a drop-down list stays English).
    const char* name;
    //  For the AI: how this part of the game works, which buttons it has, what a
    //  sensible plan is and when to stop.
    const char* notes;
    //  The goal when the player writes none. Empty: the player has to write one.
    const char* goal;
};


//  Tools of a game's own, next to those of any game on the phone. They are made
//  for one session.
//
//  A tool that touches the phone does it past the check of PhoneLimits and
//  PhoneRules: it has to know on which screen it is, or ask phone_touch_refusal().
class PhoneTools{
public:
    virtual ~PhoneTools() = default;
    //  Their names must be others than those of ClaudePlays_AnyGame.h, "touch" and "swipe".
    virtual std::vector<ClaudePlays::PlayTool> tools() const = 0;
    //  A paragraph for the AI's instructions: when to use them.
    virtual std::string instructions() const{ return std::string(); }
    //  Runs a call. Nothing: the call is not of one of these tools.
    virtual std::optional<ClaudePlays::PlayResult> run(const ClaudePlays::PlayCall& call) = 0;
};


struct PhonePreset{
    //  The program's identifier, which its settings are kept under. Never change it.
    std::string identifier;
    //  The tile it is on (the name of its list), and what the program says it does.
    std::string list_name;
    std::string description;
    //  The text at the top of its page.
    std::string setup;

    //  The game for the AI ("Arknights"; empty: the AI finds out), and what it
    //  should know about it, whatever the topic.
    std::string game;
    std::string notes;
    //  The app, which is brought to the front first. Empty: the player opens it.
    std::string package;

    //  The goal that stands on the page, and the examples in the empty fields.
    std::string goal;
    std::string goal_example;
    std::string about_example;
    //  What to play. Empty: no choice, the goal is all there is.
    std::vector<PlayTopic> topics;

    //  The rules of Pokemon GO are on the page too (PhoneRulesOption).
    bool pokemon_go_rules = false;
    //  What is never done in this game. With it the game has to be in English, so
    //  the page has no choice of the language of the text. Needs a package.
    std::optional<PhoneLimits> limits;

    //  What the options stand on.
    bool large_pictures = false;
    uint32_t max_actions = 100;
    double max_cost = 0.50;

    //  Tools of its own, for the phone it plays on and what the player chose to play
    //  (null without topics). Empty: none.
    std::function<std::unique_ptr<PhoneTools>(PhoneGame::Host& phone, const PlayTopic* topic)> make_tools;
};


//  The program, for the tile of the preset. The preset has to stay (a static).
std::unique_ptr<PanelDescriptor> make_phone_play(const PhonePreset& preset);


//  What the player wrote and chose, as the goal for the AI. Empty: there is none yet.
std::string phone_play_goal(const PlayTopic* topic, const std::string& written);

//  The game as the AI plays it, on any phone: for the tests, with a phone that is
//  only made up (AIPlaysAll_PhoneGamePretend.h), and for a program of the game that
//  has an AI play a part of it.
std::unique_ptr<ClaudePlays::Game> make_phone_play_game(
    Logger& logger, PhoneGame::Host& phone, const PhonePreset& preset, const PlayTopic* topic, const PhoneRules& rules
);

//  What is wrong with a preset: a text that must be there, or two topics of one
//  name. Empty if all is well.
std::string phone_preset_failures(const PhonePreset& preset);

void add_tests_PhonePlay(UnitTestDatabase& database);


}
}
}
#endif

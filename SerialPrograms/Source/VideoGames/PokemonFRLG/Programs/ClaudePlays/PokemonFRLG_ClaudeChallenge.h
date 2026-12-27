/*  Pokemon FRLG AI Plays: challenge rules (Nuzlocke, a solo run and more)
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll's own file (experimental).
 *
 *  The rules themselves are in AIPlaysAll/ClaudePlays/ClaudePlays_Challenge.h,
 *  which knows no game. This is what FireRed and LeafGreen add: how it stands,
 *  from the game's memory (the emulator mGBA only: who is in the party, the area,
 *  the battle, the Pokemon under the cursor), and which press on which screen
 *  would break a rule, from the words on it.
 *
 *  On a Switch there is only the picture. The program then keeps what the words on
 *  the screen tell by themselves (an item in battle, a healing item in a shop, a
 *  REVIVE, the free switch, a nickname that is declined), and the AI is asked to
 *  keep the rest: kept_rules(). The words are the English game's.
 *
 *  Where things are in memory: at the same distance from the player's party in
 *  FireRed and LeafGreen, 1.0 and 1.1 (from the symbol files of the
 *  pret/pokefirered disassembly). In another version what does not look right is
 *  not used. Tested on made-up memory only, not yet on a real game.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_ClaudeChallenge_H
#define PokemonAutomation_PokemonFRLG_ClaudeChallenge_H

#include <optional>
#include <set>
#include <string>
#include <vector>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/GroupOption.h"
#include "CommonFramework/Language.h"
#include "AIPlaysAll/AIPlaysAll_FrlgMemory.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_Challenge.h"
#include "PokemonFRLG_ClaudeBattle.h"
#include "PokemonFRLG_ClaudeRules.h"

namespace PokemonAutomation{
class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonFRLG{


//  How it stands, from the game's memory.
struct ChallengeSight{
    using Monster = AIPlaysAll::ClaudePlays::Challenge::Monster;

    //  The memory could be read. Everything else is worth nothing without it.
    bool memory = false;
    //  "RED-01234-56789": the player's name, trainer ID and secret ID. Empty: not
    //  found (nothing is saved then).
    std::string trainer;
    //  "Route 3", "Mt. Moon" (all its floors). Empty: not known.
    std::string area;
    //  Where the player stands: map and tile. Empty: not known.
    std::string map;
    int x = 0;
    int y = 0;
    //  In the order of the party. (While the party menu of a battle is open, the
    //  game itself has them in the order of the battle.)
    std::vector<Monster> party;
    //  The highest level there may be now, by the badges. 0: none any more.
    int limit = 0;
    //  A ball is in the bag.
    bool balls = false;
    //  The numbers of the species that the Pokedex has as caught.
    std::vector<int> owned;

    //  The Pokemon on the other side, of a battle that goes on or of the last one.
    //  "battle": which battle it is (empty: there was none yet).
    std::string battle;
    std::optional<Monster> foe;
    bool in_battle = false;
    //  A wild Pokemon that a ball can catch.
    bool wild = false;
    bool safari = false;
    //  How the last battle ended, the game's number: 0 as long as it goes on.
    int outcome = 0;
    //  Those of the player that are in front, by their ids.
    std::vector<std::string> fighters;
    //  One of them has fainted: the game wants another one.
    bool forced = false;
    //  The cursor of the battle's menu (0: the top left one).
    int battle_cursor = 0;

    //  The Pokemon that the cursor of the party menu is on, or was. -1: not known.
    int party_cursor = -1;
    //  The item that was picked last in the bag, the game's number.
    int item = 0;

    //  The one in front that may still fight, outside of a battle the first of the
    //  party that can. Null: nobody.
    const Monster* first() const;
};
//  Throws what "read" throws.
ChallengeSight read_challenge(
    const AIPlaysAll::FrlgMemory::ReadMemory& read,
    const AIPlaysAll::FrlgMemory::Snapshot& snapshot
);

//  "badges": as in FrlgMemory::Progress. 0: no limit any more.
int challenge_level_limit(uint8_t badges, bool champion);
AIPlaysAll::ClaudePlays::Challenge::Item challenge_item(int number);
//  The item that a screen is about ("POTION is selected.", "POTION? Certainly."),
//  by its name in English. "words": rule_words() of it. 0: none.
int challenge_item_on_screen(const std::string& words);

//  The rules that the program keeps by itself in a game of this language, with or
//  without its memory. The others are up to the AI.
std::set<AIPlaysAll::ClaudePlays::Challenge::Rule> kept_rules(bool memory, Language language);


//  The challenge of a session.
class ClaudeChallenge{
public:
    using Rules = AIPlaysAll::ClaudePlays::Challenge::Rules;
    using Monster = AIPlaysAll::ClaudePlays::Challenge::Monster;

    //  "path": the file it is saved in. Empty: not saved.
    ClaudeChallenge(const Rules& rules, Language language, std::string path);

    //  The session begins: what was written down of this trainer's run comes back,
    //  unless "start_over". Lines for the log.
    std::vector<std::string> begin(const ChallengeSight& sight, bool start_over);

    //  How it stands now. For the AI and the log: what is new, or nothing. (The
    //  memory of a game that has no Pokemon yet is not found: then the challenge
    //  begins for real with the first one.)
    std::string update(const ChallengeSight& sight);
    //  From the picture alone: the whole party fainted.
    std::string whited_out();

    bool over() const{ return m_run.over(); }
    //  Every Pokemon gets a nickname.
    bool nicknames() const{ return m_rules.nicknames; }
    const std::string& why_over() const{ return m_run.state().over; }

    enum class Press{
        A,
        //  B, a direction, START, SELECT, L or R.
        OTHER,
    };
    //  Why this press may not be made on this screen (what the OCR read of it), or
    //  nothing.
    std::string refusal(const std::string& screen, Press press, const ChallengeSight& sight) const;
    //  Why the nurse may not heal the party, or nothing.
    std::string heal_refusal(const ChallengeSight& sight) const;
    //  Why the program's own routine may not fight this battle (then the AI does it
    //  button by button, where each press is checked), or nothing.
    std::string battle_refusal(const ChallengeSight& sight, bool runs) const;

    //  A battle that begins now is one to stop for: the area's first Pokemon, or
    //  one of the party may not fight, which the program's own routine does not know.
    bool stops_for_wild(const ChallengeSight& sight) const;
    //  The one in front is at the limit: it gets no experience from wild Pokemon.
    bool runs_from_wild(const ChallengeSight& sight) const;
    //  What the battle's advice has to leave out.
    BattleLimits battle_limits(const ChallengeSight& sight) const;

    //  What the AI may not do by the options above gives way where a rule asks for
    //  it: nicknames, the PC and the order of the party.
    void give_way(ClaudeRules& rules) const;
    //  The menu of a Pokemon at the PC, whose first entry is STORE: allowed, though
    //  RELEASE is on it as well.
    bool may_store(const std::string& screen) const;

    //  For the AI's instructions, and for the start of a conversation.
    std::string instructions() const;
    std::string state_words(const ChallengeSight& sight) const;
    std::string report() const{ return m_run.report(); }

    const AIPlaysAll::ClaudePlays::Challenge::Run& run() const{ return m_run; }

private:
    void save();
    //  battle_refusal(), of any battle.
    std::string routine_refusal(const ChallengeSight& sight) const;

    Rules m_rules;
    Language m_language;
    std::string m_path;
    std::string m_trainer;
    bool m_memory = false;
    bool m_start_over = false;
    AIPlaysAll::ClaudePlays::Challenge::Run m_run;
    AIPlaysAll::ClaudePlays::Challenge::State m_saved;
    //  The battle that was seen last, and whether its end was.
    std::string m_battle;
    bool m_battle_over = false;
    std::string m_save_problem;
};

//  A screen asks whether to give a nickname (not the screen where it is written).
bool asks_for_nickname(const std::string& screen, Language language);


//  The rules as options of AI Plays, all off.
class ClaudeChallengeOption : public GroupOption{
public:
    ClaudeChallengeOption();
    AIPlaysAll::ClaudePlays::Challenge::Rules rules() const;

    BooleanCheckBoxOption FAINTED_IS_GONE;
    BooleanCheckBoxOption FIRST_OF_AREA;
    BooleanCheckBoxOption SPECIES_CLAUSE;
    BooleanCheckBoxOption SHINY_EXCEPTION;
    BooleanCheckBoxOption NICKNAMES;
    BooleanCheckBoxOption SOLO;
    BooleanCheckBoxOption NO_BATTLE_ITEMS;
    BooleanCheckBoxOption NO_BOUGHT_HEALING;
    BooleanCheckBoxOption LEVEL_LIMIT;
    BooleanCheckBoxOption SET_MODE;
    BooleanCheckBoxOption END_OF_RUN;
    BooleanCheckBoxOption START_OVER;
};


void add_tests_ClaudeChallenge(UnitTestDatabase& database);


}
}
}
#endif

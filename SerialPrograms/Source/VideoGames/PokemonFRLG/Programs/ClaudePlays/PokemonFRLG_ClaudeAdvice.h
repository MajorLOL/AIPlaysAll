/*  Pokemon FRLG AI Plays: what the program itself keeps in mind
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll's own file.
 *
 *  The AI sees the HP of its party only when it opens the party menu and looks
 *  at a picture. The program reads the HP bar in every battle: so it is the one
 *  to say that it is time to heal, before the party faints. The same for what
 *  was said before: an AI whose conversation has started over listens to the
 *  same person again.
 *
 *  Nothing here knows a screen or a console, so that it can be tested without
 *  a game.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_ClaudeAdvice_H
#define PokemonAutomation_PokemonFRLG_ClaudeAdvice_H

#include <deque>
#include <string>
#include <vector>

namespace PokemonAutomation{
class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonFRLG{


//  What is known of the party's health.
struct PartyHealth{
    //  The HP bar of the one that fought last, 0 to 1. -1: not known.
    double fighter_hp = -1;
    //  The first of the party fainted since the last heal.
    bool lead_fainted = false;
    //  Of its moves that do damage: the PP left, of how many. 0 of 0: not known.
    int pp_left = 0;
    int pp_total = 0;
    //  Each of the party in its order (no eggs), 0 to 1, from the game's own
    //  memory (mGBA). Then this is what counts for the HP. Empty: not known.
    std::vector<double> team_hp;
};

enum class HealNeed{
    NONE,
    //  Before the next trainer or gym.
    SOON,
    //  Before anything else.
    NOW,
};
HealNeed heal_need(const PartyHealth& party);
//  What the AI is told, or nothing.
std::string heal_advice(const PartyHealth& party);
//  The need to heal comes from the game's own memory, as it is now. Otherwise
//  from what the program saw in the battles: a POTION since then is not in it.
bool heal_need_is_sure(const PartyHealth& party);
//  Whether a text says that the party was healed: the nurse, or the player's
//  mother.
bool says_healed(const std::string& text);


//  When the AI is told.
class HealReminder{
public:
    //  While it has to heal now, and goes on without: again after so many
    //  actions, and so many times.
    static constexpr int EVERY = 10;
    static constexpr int MOST = 3;

    //  After a battle: the advice, or nothing. SOON is told once, until it gets
    //  better or worse.
    std::string after_battle(const PartyHealth& party);
    //  An action that was no battle was done. Whether it is time to say it
    //  again: then again() does, with the party as it is now (if that is
    //  sure).
    bool action();
    std::string again(const PartyHealth& party);
    //  The party is healed.
    void healed();

private:
    HealNeed m_told = HealNeed::NONE;
    int m_actions = 0;
    int m_times = 0;
};


//  The texts of a session, to know one that was there before.
class HeardTexts{
public:
    //  The ones that are remembered of each kind.
    static constexpr size_t REMEMBERED = 60;

    //  A whole scene. False: the AI heard it before.
    bool scene(const std::string& text);
    //  A page that is on the screen. False: it was there before.
    bool page(const std::string& text);

private:
    static bool add(std::deque<std::string>& texts, const std::string& text);

    std::deque<std::string> m_scenes;
    std::deque<std::string> m_pages;
};


//  What the program's own tools did in a session, to check "the goal is
//  reached" against.
struct SessionRecord{
    int won = 0;
    //  Not lost, and a Pokemon of the party fainted in it.
    int fainted = 0;
    int lost = 0;
    int ran = 0;
    int caught = 0;
    int healed = 0;
    int saved = 0;

    //  Empty: nothing of that.
    std::string words() const;
};


void add_tests_ClaudeAdvice(UnitTestDatabase& database);


}
}
}
#endif

/*  BDSP AutoStory - Battler
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the story knows about its own side in a battle, and when it spends a turn
 *  on medicine or a battle item instead of a move. The rules are those of the
 *  simulation that the levels come from (Tools/SinnohStoryGen/BattleSim/policy.js).
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_AutoStoryBattler_H
#define PokemonAutomation_PokemonBDSP_AutoStoryBattler_H

#include <array>
#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Logging/Logger.h"
#include "PokemonBDSP/Programs/AutoStory/Data/PokemonBDSP_AutoStoryTeams.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


//  Whether to be sparing with the moves that have few uses.
enum class BattleWeight{
    ALONE,          //  An everyday battle
    BOSS_NEXT,      //  One that counts comes before the next Pokemon Center
    BOSS,           //  This is one
};

//  Our side, from the start of a checkpoint on.
struct StoryBattler{
    StarterChoice starter = StarterChoice::CHIMCHAR;
    std::string checkpoint = {};
    //  A battle that counts comes before the next Pokemon Center.
    bool boss_next = false;
    //  The lead's level when it was last read; 0: not yet.
    int level = 0;
    //  Once the legendary Pokemon should lead: the line of the one that does.
    std::string_view leader = {};
    //  The one that was caught for this checkpoint's battles leads them (recruit_at()).
    bool recruit_leads = false;
    //  The four moves of the lead by slug; empty until all of them were read.
    std::vector<std::string> moves = {};
    //  Those of the starter while it is behind the recruit.
    std::vector<std::string> starter_moves = {};
    //  What it was asked to learn and we said yes to, since the start of the checkpoint.
    std::set<std::string> learned = {};
    //  At the last battle menu: our HP, 0 to 1, and how often we can still attack.
    //  Below 0: not read.
    double hp = -1;
    int attacks_left = -1;

    //  From Floaroma Town on the story follows the plans of the Sinnoh Story
    //  Generator, and these rules; before it, the ones that were tried on a console.
    bool journey() const;
    //  Whether Dialga or Palkia goes first by now.
    bool legendary_leads() const;
    //  The line of the lead: "chimchar", "dialga"... "" when we do not know which of the two it is.
    std::string_view line() const;
    //  The line of ours among the species `who` whose four moves we know, so that it can
    //  learn: the lead's, or the starter's behind the recruit. "" for any other.
    std::string_view learner(const std::set<std::string>& who) const;
    //  The moves of the lead, or of the starter behind the recruit.
    std::vector<std::string>& moves_of(std::string_view of);
    const std::vector<std::string>& moves_of(std::string_view of) const;
    //  The battle items for this checkpoint's battles that count, in the order of use.
    std::vector<std::string_view> boosts() const;

    //  A level from the lead's plate: taken when it can be, since a battle gives a
    //  few levels at most and takes none, or when it comes three times.
    void saw_level(int read);
    //  The names on the lead's move menu, "" where none was read.
    void saw_moves(const std::array<std::string, 4>& names);

private:
    int m_odd_level = 0;
    size_t m_odd_reads = 0;
};
//  Set at the start of each attempt at a checkpoint.
StoryBattler& story_battler();
//  For an attempt at `checkpoint`: who leads, and the moves, as `saved` had them at its save.
StoryBattler battler_from_save(const StoryBattler& saved, StarterChoice starter, std::string checkpoint);


//  Medicine at the start of a turn: under a third of the HP, or when another hit
//  like the last one would be too much. Not when the last medicine only just
//  undid what they do to us, nor against hits that no medicine keeps up with.
class BattleCare{
public:
    //  `part`: our HP, 0 to 1. Once per turn.
    bool wants_medicine(double part, size_t turn);
    //  It was given in that turn.
    void healed(double part, size_t turn);
    //  A battle item: when another hit like the last one leaves us standing.
    bool wants_boost(double part) const;

private:
    std::optional<size_t> m_turn;
    double m_part = 1;
    double m_hit = 0;
    std::optional<size_t> m_healed_turn;
    double m_healed_from = 0;
};

//  After a battle the lead gets medicine under this part of its HP.
double care_below(bool boss_next);

//  The medicines for `missing` HP, the one to look for first in front: the weakest
//  that gives all of it back, then what gives most of it, then the strongest.
std::vector<std::string_view> medicine_for(int missing);


//  The plate of the Pokemon that we have out, bottom left, in a battle against one
//  opponent: its species by the names in the story's language ("" when it does not
//  read, as with a nickname) and its level (0 when it does not).
struct OwnPlate{
    std::string species = {};
    int level = 0;
};
OwnPlate read_own_plate(Logger& logger, const ImageViewRGB32& screen);

//  The form of ours that the plate names, else what the lead of `battler` should be.
//  Nothing for another Pokemon of the party.
const OwnForm* form_in_battle(const StoryBattler& battler, const OwnPlate& plate);



}
}
}
#endif

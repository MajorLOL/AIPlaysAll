/*  Auto Story Run
 *
 *  AIPlaysAll's own.
 *
 *  What goes around the checkpoints of the Auto Story: the save at the start of each one, the
 *  tries that fail, and the badges of the story.
 *
 */

#ifndef PokemonAutomation_PokemonSV_AutoStoryRun_H
#define PokemonAutomation_PokemonSV_AutoStoryRun_H

#include <functional>
#include <optional>
#include <set>
#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll/AIPlaysAll_PartCounts.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"

namespace PokemonAutomation{
    struct ProgramInfo;
namespace NintendoSwitch{
namespace PokemonSV{

struct AutoStoryStats;


struct StoryBadge{
    size_t checkpoint;      //  The one that wins it.
    std::string name;       //  "Bug": shown as "Bug Badge".
};
//  The 8 gyms, the 5 Titans and the 5 bases of Team Star, in the order in which the program wins them.
const std::vector<StoryBadge>& story_badges();
std::vector<std::string> story_badge_names();
//  How many of them are had where this checkpoint starts.
size_t badges_before_checkpoint(size_t checkpoint);


//  "028 - 12: Cortondo Gym (Bug): Gym battle", from a checkpoint_text().
std::string checkpoint_name_in(const std::string& checkpoint_text);


//  How often a checkpoint failed in a row with the same message, apart from its numbers.
class SameFailures{
public:
    size_t failed(const std::string& message);
    //  In all, whatever the message was.
    size_t total() const{ return m_total; }
    //  How many different messages.
    size_t kinds() const{ return m_kinds.size(); }

    //  Why another try makes no sense. Empty: go on. `limit`: so many times in a row the same, or
    //  twice as many times with different ones. 0: never.
    std::string stop_reason(size_t limit) const;
private:
    std::string m_last;
    size_t m_in_a_row = 0;
    size_t m_total = 0;
    std::set<std::string> m_kinds;
};


//  Follows the tries of one checkpoint, for "What failed", the overlay and the resets of the
//  programs page, and stops the ones that only repeat the same failure.
class CheckpointTries{
public:
    CheckpointTries(const AutoStoryStats& stats, std::string checkpoint_text);

    void start();
    void passed();
    //  Keeps a picture of each new kind of failure. Throws if it failed too often, see
    //  SameFailures::stop_reason() with AutoStoryStats::m_same_failure_limit.
    void failed(VideoStream& stream, const std::string& message);
    //  The game was reset for another try, `to` where.
    void went_back(const std::string& to = "the last save");

private:
    const AutoStoryStats& m_stats;
    const std::string m_checkpoint_text;
    size_t m_tries = 0;
    SameFailures m_same_failures;
    std::optional<AIPlaysAll::PartCounts::Go> m_go;
};


//  The save at the start of a checkpoint: tries `save` up to 3 times, with `back_to_overworld`
//  before each new try. Throws if it still fails, or once `back_to_overworld` returns false: a wild
//  battle was not won, so the game is not where the save belongs. It never resets the game.
void save_with_retries(
    VideoStream& stream, const std::string& checkpoint_text,
    const std::function<void()>& save,
    const std::function<bool()>& back_to_overworld
);

//  Closes what is open, and wins a wild battle that is in the way. False if that is not won.
bool back_to_overworld_to_save(const ProgramInfo& info, VideoStream& stream, ProControllerContext& context);

//  If this failure of a checkpoint is a battle that was lost, from its message.
bool is_lost_battle(const std::string& message);

//  Heals the lead with items, from the menu: the player stays where they are. False if that
//  fails, so another try of the checkpoint need not do it again.
bool heal_lead_with_items(const ProgramInfo& info, VideoStream& stream, ProControllerContext& context);


void add_tests_AutoStoryRun(UnitTestDatabase& database);


}
}
}
#endif

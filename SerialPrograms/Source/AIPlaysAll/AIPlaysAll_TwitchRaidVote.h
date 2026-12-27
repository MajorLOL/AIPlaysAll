/*  AIPlaysAll Twitch: the chat chooses the next raid
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  For a program that hosts raids from a table (Sword/Shield, Auto-Host
 *  Multi-Game): viewers vote in the chat of the host's Twitch channel for the
 *  line of the table that is hosted next. (Experimental: not tried on a stream.)
 *
 *  The chat can only choose a line of the host's own table. No button, no
 *  setting and no raid code can come from the chat, and no raid code goes to
 *  it. The host keeps the pace: a vote never starts, stops or shortens a raid.
 *
 *      !den 2      a vote for line 2 (one per viewer, the last one counts)
 *      !dens       what the lines are, in the words of the host
 *
 *  Who voted is only kept in memory until the votes are counted. It is not in
 *  the log and not in the chat.
 *
 *  The account, the token and the channel are those of the panel Twitch.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_TwitchRaidVote_H
#define PokemonAutomation_AIPlaysAll_TwitchRaidVote_H

#include <stddef.h>
#include <deque>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include "Common/Cpp/Options/GroupOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "AIPlaysAll_Twitch.h"

namespace PokemonAutomation{
    class Logger;
    class UnitTestDatabase;
namespace AIPlaysAll{
namespace Twitch{


//  The votes for one raid. Lines are counted from 0 here, and from 1 in the chat.
class RaidVotes{
public:
    explicit RaidVotes(size_t lines);

    enum class Command{
        NONE,
        VOTE,
        LIST,       //  !dens, or !den without a number
    };
    //  "choice": the line of a VOTE, from 1. It can be one that does not exist.
    static Command parse(const std::string& text, size_t& choice);

    //  A line from Twitch. True: someone asks what the lines are.
    bool handle(const IrcLine& line);

    struct Winner{
        size_t line = 0;
        size_t votes = 0;
    };
    //  The line with the most votes, if there are votes. The votes start again after
    //  it. Of two with the same votes it is the one that comes first in the table,
    //  from "next" on.
    std::optional<Winner> take(size_t next);

private:
    size_t m_lines;
    std::map<std::string, size_t> m_votes;      //  login -> line
};


//  Which line of the table is hosted when. Without votes it is the order of the table.
class RaidOrder{
public:
    //  "ahead": so many raids after the current one are planned already, as the friend
    //  requests for them are accepted now ("Forward Friend Accept").
    RaidOrder(size_t lines, size_t ahead);

    struct Raid{
        size_t line = 0;            //  To host now.
        size_t planned = 0;         //  "ahead" raids from now.
        size_t votes = 0;           //  For "planned".
    };
    Raid next(RaidVotes& votes);

private:
    size_t plan(RaidVotes& votes, size_t& count);

private:
    size_t m_lines;
    size_t m_ahead;
    size_t m_next = 0;              //  The next one in the order of the table.
    std::deque<size_t> m_planned;
};

//  What the chat is told when a raid starts.
std::string raid_vote_text(const RaidOrder::Raid& raid, size_t lines, size_t ahead);
//  The answer to !dens. "names" is the text of the host.
std::string raid_list_text(const std::string& names, size_t lines);


class RaidVoteOption : public GroupOption{
public:
    RaidVoteOption();

public:
    StaticTextOption TEXT;
    StringOption DENS;
};


//  Reads the chat while it exists, on a thread of its own.
class RaidVoteChat{
public:
    //  Throws UserSetupError when the panel Twitch has no channel.
    RaidVoteChat(Logger& logger, const RaidVoteOption& option, size_t lines, size_t ahead);
    ~RaidVoteChat();
    RaidVoteChat(const RaidVoteChat&) = delete;
    void operator=(const RaidVoteChat&) = delete;

    //  Counts the votes. Call it when the program goes to the next raid.
    RaidOrder::Raid next();

private:
    struct Data;
    std::unique_ptr<Data> m_data;
};


void add_tests_TwitchRaidVote(UnitTestDatabase& database);


}
}
}
#endif

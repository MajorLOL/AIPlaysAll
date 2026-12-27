/*  Auto-Host Multi-Game
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: Auto-Host that takes turns between both versions of the game and
 *  the users of the Switch.
 *
 */

#ifndef PokemonAutomation_PokemonSV_AutoHostMultiGame_H
#define PokemonAutomation_PokemonSV_AutoHostMultiGame_H

#include <vector>
#include "Common/Cpp/Options/EditableTableOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "VideoGames/PokemonSV/Options/PokemonSV_TeraAIOption.h"
#include "VideoGames/PokemonSV/Options/PokemonSV_AutoHostOptions.h"
#include "VideoGames/PokemonSV/Options/PokemonSV_PlayerList.h"
#include "PokemonSV_JoinTracker.h"
#include "PokemonSV_TeraRoutines.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonSV{


//  Whose turn it is, and where that game is on the HOME screen now.
class MultiGameHostPlan{
public:
    struct Entry{
        uint8_t game;       //  1 or 2: position on the HOME screen when the program starts.
        uint8_t user;       //  1 - 8
        uint16_t raids;     //  Play this many raids, then go on with the next entry.
    };

    MultiGameHostPlan(std::vector<Entry> entries, uint16_t max_failures);

    size_t index() const{ return m_index; }
    const Entry& entry() const{ return m_entries[m_index]; }

    //  The HOME screen puts the game that was started last in front, so the two
    //  games trade places. Returns 1 or 2.
    uint8_t home_position() const;

    void on_game_started();

    //  Both return true if it is the turn of the next entry now.
    bool on_raid_played();
    bool on_failure();

private:
    void next_entry();

private:
    std::vector<Entry> m_entries;
    uint16_t m_max_failures;
    size_t m_index = 0;
    uint16_t m_raids = 0;
    uint16_t m_failures = 0;
    uint8_t m_first_on_home = 1;
};


class AutoHostMultiGameRow : public EditableTableRow{
public:
    AutoHostMultiGameRow(EditableTableOption& parent_table);
    virtual std::unique_ptr<EditableTableRow> clone() const override;

public:
    IntegerEnumDropdownCell game_slot;
    IntegerEnumDropdownCell user_slot;
    SimpleIntegerCell<uint16_t> raids;
    StringCell description;
};

class AutoHostMultiGameTable : public EditableTableOption_t<AutoHostMultiGameRow>{
public:
    AutoHostMultiGameTable();
    virtual std::vector<std::string> make_header() const override;

private:
    std::vector<std::unique_ptr<EditableTableRow>> make_defaults();
};



class AutoHostMultiGame_Descriptor : public SingleSwitchProgramDescriptor{
public:
    AutoHostMultiGame_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class AutoHostMultiGame : public SingleSwitchProgramInstance{
public:
    using Descriptor = AutoHostMultiGame_Descriptor;
    AutoHostMultiGame();
    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    //  From the overworld, in front of the den. Returns false if the raid was
    //  not played: nobody is at fault then.
    bool host_raid(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        const std::string& description, HostingMode mode,
        MultiLanguageJoinTracker& join_tracker, const std::string& report_name
    );

    //  In the lobby. Returns false if the lobby closed without a raid.
    bool start_raid(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        WallClock lobby_start_time
    );

private:
    AutoHostMultiGameTable GAMES;
    SimpleIntegerOption<uint16_t> MAX_ENTRY_FAILURES;

    EnumDropdownOption<HostingMode> MODE;

    LobbyWaitDelay LOBBY_WAIT_DELAY;
    StartRaidPlayers START_RAID_PLAYERS;
    ShowRaidCode SHOW_RAID_CODE;
    RemoteKillSwitch REMOTE_KILL_SWITCH;
    ConsecutiveFailurePause CONSECUTIVE_FAILURE_PAUSE;
    FailurePauseMinutes FAILURE_PAUSE_MINUTES;

    RolloverPrevention ROLLOVER_PREVENTION;
    TeraAIOption BATTLE_AI;

    RaidPlayerBanList BAN_LIST;
    RaidJoinReportOption JOIN_REPORT;

    RaidPostNotification NOTIFICATION_RAID_POST;
    RaidStartNotification NOTIFICATION_RAID_START;
    JoinReportNotification NOTIFICATION_JOIN_REPORT;
    EventNotificationsOption NOTIFICATIONS;
};


void add_tests_AutoHostMultiGame(UnitTestDatabase& database);


}
}
}
#endif

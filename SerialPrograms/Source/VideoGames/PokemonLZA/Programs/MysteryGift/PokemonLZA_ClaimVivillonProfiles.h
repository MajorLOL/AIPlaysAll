/*  PokemonLZA - Claim the free Vivillon for several users
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  The same gift as PokemonLZA_ClaimMysteryGift, in the save of each user of
 *  the console. It logs in nowhere: the users and their Nintendo Accounts must
 *  be on the console already.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_ClaimVivillonProfiles_H
#define PokemonAutomation_PokemonLZA_ClaimVivillonProfiles_H

#include <memory>
#include <string>
#include <vector>
#include "Common/Cpp/Options/EditableTableOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "PokemonLZA_ProfileClaims.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


class GiftProfileRow : public EditableTableRow{
public:
    explicit GiftProfileRow(EditableTableOption& parent_table);
    virtual std::unique_ptr<EditableTableRow> clone() const override;
    GiftProfile snapshot() const;

    SimpleIntegerCell<uint8_t> user;
    OCR::LanguageOCRCell language;
};

class GiftProfileTable : public EditableTableOption_t<GiftProfileRow>{
public:
    GiftProfileTable();
    virtual std::vector<std::string> make_header() const override;
    std::vector<GiftProfile> profiles() const;

private:
    std::vector<std::unique_ptr<EditableTableRow>> make_defaults();
};


class ClaimVivillonProfiles_Descriptor : public SingleSwitchProgramDescriptor{
public:
    ClaimVivillonProfiles_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class ClaimVivillonProfiles : public SingleSwitchProgramInstance{
public:
    using Descriptor = ClaimVivillonProfiles_Descriptor;
    ClaimVivillonProfiles();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    GiftProfileTable PROFILES;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;
    EventNotificationsOption NOTIFICATIONS;
};



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif

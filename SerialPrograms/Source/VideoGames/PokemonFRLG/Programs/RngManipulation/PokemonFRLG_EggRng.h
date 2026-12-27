/*  Egg RNG
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_EggRng_H
#define PokemonAutomation_PokemonFRLG_EggRng_H

#include <memory>
#include <optional>
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/TextEditOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonFramework/Options/LabelCellOption.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "Pokemon/Options/Pokemon_NameSelectOption.h"
#include "Pokemon/Pokemon_AdvRng.h"
#include "PokemonFRLG_BlindNavigation.h"
#include "PokemonFRLG_RngCalibration.h"
#include "PokemonFRLG_RngStatsDatabase.h"
#include "PokemonFRLG_RngDisplays.h"
#include "PokemonFRLG_RngLoopRoutines.h"
#include "PokemonFRLG_SeedsDatabase.h"
#include "PokemonFRLG_ShinyEggPlan.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

class ParentIVsRow : public StaticTableRow{
public:
    ParentIVsRow(int index, std::string&& label);
    LabelCellOption parent;
    SimpleIntegerCell<uint8_t> hp;
    SimpleIntegerCell<uint8_t> atk;
    SimpleIntegerCell<uint8_t> def;
    SimpleIntegerCell<uint8_t> spa;
    SimpleIntegerCell<uint8_t> spd;
    SimpleIntegerCell<uint8_t> spe;
    int index;
};

class ParentIVsTable : public StaticTableOption {
public:
    ParentIVsTable();
    virtual std::vector<std::string> make_header() const;
};


class EggRng_Descriptor : public SingleSwitchProgramDescriptor{
public:
    EggRng_Descriptor();
    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};

class EggRng : public SingleSwitchProgramInstance, public ConfigOption::Listener{
public:
    using Descriptor = EggRng_Descriptor;
    ~EggRng();
    EggRng();
    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext &context) override;
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    virtual void on_config_value_changed(void* object) override;

    enum class GameVersion{
        firered,
        leafgreen
    };

    enum class EggProgramState{
        held_prep,
        held_calibration,
        pickup_calibration,
        finished
    };

    void prep_held_resets(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

    //  AIPlaysAll: "Make the egg shiny". The program aims at a pickup of ShinyEggPlan instead of the Pickup Seed and
    //  Pickup Advances, and saves any egg that it knows well enough. The functions below that take one get a null
    //  when it is off.
    struct ShinyEggHunt;

    //  Reads the TID and the SIDs. Throws if they are wrong.
    std::unique_ptr<ShinyEggHunt> start_shiny_egg(
        SingleSwitchProgramEnvironment& env, const SeedsDatabase& seeds_db, const RngStats& EGG_STATS,
        const AdvIVs& PARENT_A, const AdvIVs& PARENT_B
    );
    ShinyEggFilters shiny_egg_filters(const ShinyEggHunt& hunt) const;
    //  Finds a pickup for the egg that waits, one of "held_eggs". Returns why there is none, or an empty text. So do the
    //  others that return a text.
    std::string plan_shiny_egg(
        SingleSwitchProgramEnvironment& env, ShinyEggHunt& hunt,
        EggFrameTargets& frame_targets, bool egg_in_save, std::vector<HeldEgg> held_eggs
    );
    double least_probability(const ShinyEggHunt& hunt) const;
    std::string aim_at_shiny_egg(
        SingleSwitchProgramEnvironment& env, ShinyEggHunt& hunt,
        EggFrameTargets& frame_targets, const std::optional<ShinyEggTarget>& target
    );
    RngCalibrations shiny_egg_calibrations(
        SingleSwitchProgramEnvironment& env, const ShinyEggHunt& hunt,
        const EggCalibrationHistories& hist, const EggFrameTarget& target, bool pickup_frame, uint16_t times_not_held
    );
    //  Held part: the advance on which this egg was made, if it is worth saving.
    std::optional<uint64_t> shiny_egg_to_save(
        SingleSwitchProgramEnvironment& env, const ShinyEggHunt& hunt, const RngCalibrations& calibrations,
        const EggFrameTarget& target, uint16_t current_seed
    );
    void remember_held_egg(Logger& logger, uint16_t seed, uint64_t advances);
    //  Pickup part: after an egg that was not shiny. It can change the pickup target.
    std::string learn_from_egg(
        SingleSwitchProgramEnvironment& env, EggRng_Descriptor::Stats& stats, ShinyEggHunt& hunt,
        EggCalibrationHistories& hist, EggFrameTargets& frame_targets
    );
    void set_pickup_history(const ShinyEggHunt& hunt, EggCalibrationHistories& hist, const EggFrameTarget& target);
    std::string go_to_shiny_egg(
        SingleSwitchProgramEnvironment& env, ShinyEggHunt& hunt,
        EggCalibrationHistories& hist, EggFrameTargets& frame_targets, const std::optional<ShinyEggTarget>& target
    );
    std::string aim_at_other_parity(
        SingleSwitchProgramEnvironment& env, ShinyEggHunt& hunt,
        EggCalibrationHistories& hist, EggFrameTargets& frame_targets
    );

    bool reset_and_check_seed(
        SingleSwitchProgramEnvironment& env,
        ProControllerContext& context,
        EggRng_Descriptor::Stats& stats,
        EggCalibrationHistories& hist,
        const EggFrameTargets& frame_targets,
        AdvRngWildSearcher& wild_searcher,
        WallClock& timestamp,
        uint16_t& current_seed,
        uint64_t& balls_left,
        uint64_t& candies_left,
        uint16_t& failed_searches,
        uint16_t& times_not_held,
        bool& shiny_found,
        const bool& previously_hit_held_frame,
        Milliseconds& launch_delay,
        const std::set<std::string>& SPECIES_LIST,
        bool pickup_frame,
        ShinyEggHunt* hunt
    );
    
    bool held_frame_check(
        SingleSwitchProgramEnvironment& env,
        ProControllerContext& context,
        EggRng_Descriptor::Stats& stats,
        EggCalibrationHistories& hist,
        AdvRngEggSearcher& egg_searcher,
        const WallClock& timestamp,
        const uint16_t& current_seed,
        uint64_t& candies_left,
        uint16_t& failed_searches,
        bool& shiny_found,
        bool& previously_hit_held_frame,
        const EggFrameTarget& TARGET,
        const RngStats& EGG_STATS,
        AdvIVs& PARENT_A,
        AdvIVs& PARENT_B,
        ShinyEggHunt* hunt
    );

    bool pickup_frame_check(
        SingleSwitchProgramEnvironment& env,
        ProControllerContext& context,
        EggRng_Descriptor::Stats& stats,
        EggCalibrationHistories& hist,
        AdvRngEggSearcher& egg_searcher,
        uint64_t& candies_left,
        uint16_t& failed_searches,
        bool& shiny_found,
        const EggFrameTargets& TARGETS,
        const RngStats& EGG_STATS,
        AdvIVs& PARENT_A,
        AdvIVs& PARENT_B,
        std::vector<AdvRngMethod>& methods_hit,
        ShinyEggHunt* hunt
    );


    RngGameOptionsText GAME_OPTIONS;

    SectionDividerOption m_calibration_displays;
    RngTargetDisplay RNG_TARGET;
    RngFilterDisplay RNG_FILTERS;
    RngCalibrationDisplay HELD_CALIBRATION;
    RngCalibrationDisplay PICKUP_CALIBRATION;

    SectionDividerOption m_game_info;
    OCR::LanguageOCROption LANGUAGE;
    EnumDropdownOption<GameVersion> GAME_VERSION;
    EnumDropdownOption<SoundSetting> SOUND;

    SectionDividerOption m_target_settings;
    PokemonNameSelectOption EGG_SPECIES;
    EnumDropdownOption<AdvEggCompatibility> COMPATIBILITY;
    ParentIVsTable PARENT_IVS;

    SectionDividerOption m_held_settings;
    StringOption HELD_SEED;
    SimpleIntegerOption<uint64_t>HELD_ADVANCES;

    SectionDividerOption m_pickup_settings;
    StringOption PICKUP_SEED;
    SimpleIntegerOption<uint64_t>PICKUP_ADVANCES;
    EnumDropdownOption<AdvRngMethod> EGG_METHOD;

    //  AIPlaysAll
    SectionDividerOption m_shiny_egg_settings;
    BooleanCheckBoxOption SHINY_EGG;
    SimpleIntegerOption<uint16_t> TID;
    TextEditOption SIDS;
    IntegerEnumDropdownOption SHINY_EGG_NATURE;
    SimpleIntegerOption<uint16_t> SHINY_EGG_MIN_IVS;
    SimpleIntegerOption<uint64_t> SHINY_EGG_MIN_ADVANCES;
    SimpleIntegerOption<uint64_t> SHINY_EGG_MAX_ADVANCES;

    SectionDividerOption m_program_settings;
    SimpleIntegerOption<uint16_t> SEED_RADIUS;
    EnumDropdownOption<EggProgramState> STARTING_POINT;
    BooleanCheckBoxOption ROCK_SMASH;
    SimpleIntegerOption<uint64_t> MAX_RESETS;
    SimpleIntegerOption<uint64_t> MAX_RARE_CANDIES;
    SimpleIntegerOption<uint64_t> MAX_BALL_THROWS;
    SimpleIntegerOption<uint8_t> PROFILE;
    BooleanCheckBoxOption TAKE_VIDEO;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;
    EventNotificationOption NOTIFICATION_SHINY;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};

}
}
}
#endif

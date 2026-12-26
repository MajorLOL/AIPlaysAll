/*  Strength Sap
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "VideoGames/PokemonSV/Inference/Battles/PokemonSV_NormalBattleMenus.h"
#include "PokemonSV_StrengthSap.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

using namespace Pokemon;


namespace{

struct StrengthSapTarget{
    const char* slug;
    const char* name;
    uint8_t base_attack;
    uint8_t level;
};

//  The ones that Stats Reset can catch, and that don't have fixed IVs.
const std::vector<StrengthSapTarget>& STRENGTH_SAP_TARGETS(){
    static const std::vector<StrengthSapTarget> targets{
        {"ting-lu",     "Ting-Lu",      110, 60},
        {"chien-pao",   "Chien-Pao",    120, 60},
        {"wo-chien",    "Wo-Chien",      85, 60},
        {"chi-yu",      "Chi-Yu",        80, 60},
        {"okidogi",     "Okidogi",      128, 70},
        {"munkidori",   "Munkidori",     75, 70},
        {"fezandipiti", "Fezandipiti",   91, 70},
        {"articuno",    "Articuno",      85, 70},
        {"zapdos",      "Zapdos",        90, 70},
        {"moltres",     "Moltres",      100, 70},
        {"raikou",      "Raikou",        85, 70},
        {"entei",       "Entei",        115, 70},
        {"suicune",     "Suicune",       75, 70},
        {"lugia",       "Lugia",         90, 70},
        {"ho-oh",       "Ho-Oh",        130, 70},
        {"latias",      "Latias",        80, 70},
        {"latios",      "Latios",        90, 70},
        {"kyogre",      "Kyogre",       100, 70},
        {"groudon",     "Groudon",      150, 70},
        {"rayquaza",    "Rayquaza",     150, 70},
        {"cobalion",    "Cobalion",      90, 70},
        {"terrakion",   "Terrakion",    129, 70},
        {"virizion",    "Virizion",      90, 70},
        {"reshiram",    "Reshiram",     120, 70},
        {"zekrom",      "Zekrom",       150, 70},
        {"kyurem",      "Kyurem",       130, 70},
        {"meloetta",    "Meloetta",      77, 70},
        {"solgaleo",    "Solgaleo",     137, 70},
        {"lunala",      "Lunala",       113, 70},
        {"necrozma",    "Necrozma",     107, 70},
        {"kubfu",       "Kubfu",         90, 30},
        {"glastrier",   "Glastrier",    145, 70},
        {"spectrier",   "Spectrier",     65, 70},
    };
    return targets;
}

const IntegerEnumDropdownDatabase& strength_sap_target_database(){
    static const IntegerEnumDropdownDatabase database = [](){
        IntegerEnumDropdownDatabase ret;
        const std::vector<StrengthSapTarget>& targets = STRENGTH_SAP_TARGETS();
        for (size_t c = 0; c < targets.size(); c++){
            ret.add(c, targets[c].slug, std::string(targets[c].name) + " (Lv. " + std::to_string(targets[c].level) + ")");
        }
        ret.add(targets.size(), "other", "Another one: fill in the two boxes below");
        return ret;
    }();
    return database;
}


//  Watches the own HP during a turn.
class HealWatcher : public VisualInferenceCallback{
public:
    HealWatcher(VideoStream& stream)
        : VisualInferenceCallback("HealWatcher")
        , m_stream(stream)
    {}

    const HealFinder& finder() const{ return m_finder; }

    virtual void make_overlays(VideoOverlaySet& items) const override{
        m_reader.make_overlays(items);
    }
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock timestamp) override{
        const std::optional<OwnHp> hp = m_reader.read(frame);
        if (hp != m_last){
            m_last = hp;
            m_stream.log("Own HP: " + (hp ? hp->to_str() : std::string("not on the screen")), LogLevel::Debug);
        }
        m_finder.add(timestamp, hp);
        return m_finder.state() != HealFinder::State::WAITING;
    }

private:
    VideoStream& m_stream;
    OwnHpReader m_reader;
    std::optional<OwnHp> m_last;
    HealFinder m_finder;
};

}



StrengthSapOption::~StrengthSapOption(){
    TARGET.remove_listener(*this);
}
StrengthSapOption::StrengthSapOption()
    : GroupOption(
        "Check the Attack with Strength Sap before the first ball (experimental)",
        LockMode::LOCK_WHILE_RUNNING,
        GroupOption::EnableMode::DEFAULT_DISABLED
    )
    , DESCRIPTION(
        "Your lead uses Strength Sap on the first turn. That heals it by exactly the Attack stat of the target. "
        "So the program knows during the battle if the target can still match your Stop Conditions, "
        "and it resets at once if it can't. With an Attack IV of No Good, that saves about 9 out of 10 catches.<br>"
        "<b>What you need:</b><br>"
        "Every row of the Stop Conditions asks for an Attack IV or a nature. Remove the rows that take any Attack.<br>"
        "Your lead knows Strength Sap and survives a hit. Drifblim is a good choice, because it has a lot of HP.<br>"
        "Your lead misses more HP than the Attack stat of the target, usually 100 to 250. "
        "To take away half of its HP, let it faint and use a Revive. Save after that.<br>"
        "Your lead holds no item that heals or that changes a heal, such as Leftovers or Big Root.<br>"
        "The moves of the Move Table come after Strength Sap. No Quick Ball is thrown, because that one is for the first turn.<br>"
        "Not tested on a console yet."
    )
    , MOVE(
        "<b>Strength Sap is:</b>",
        Battle_move_enum_database(),
        LockMode::LOCK_WHILE_RUNNING,
        BattleMoveType::Move1
    )
    , TARGET(
        "<b>Pokemon you are resetting for:</b><br>The program needs its base Attack and its level.",
        strength_sap_target_database(),
        LockMode::LOCK_WHILE_RUNNING,
        0
    )
    , BASE_ATTACK(
        "<b>Its base Attack:</b><br>Gimmighoul has 30.",
        LockMode::LOCK_WHILE_RUNNING,
        30, 1, 255
    )
    , LEVEL(
        "<b>Its level:</b><br>You see it next to its name in the battle.",
        LockMode::LOCK_WHILE_RUNNING,
        50, 1, 100
    )
{
    PA_ADD_STATIC(DESCRIPTION);
    PA_ADD_OPTION(MOVE);
    PA_ADD_OPTION(TARGET);
    PA_ADD_OPTION(BASE_ATTACK);
    PA_ADD_OPTION(LEVEL);

    StrengthSapOption::on_config_value_changed(this);
    TARGET.add_listener(*this);
}
void StrengthSapOption::on_config_value_changed(void* object){
    const ConfigOptionState state = TARGET.current_value() < STRENGTH_SAP_TARGETS().size()
        ? ConfigOptionState::HIDDEN
        : ConfigOptionState::ENABLED;
    BASE_ATTACK.set_visibility(state);
    LEVEL.set_visibility(state);
}

uint8_t StrengthSapOption::move_slot() const{
    switch (MOVE){
    case BattleMoveType::Move1: return 0;
    case BattleMoveType::Move2: return 1;
    case BattleMoveType::Move3: return 2;
    case BattleMoveType::Move4: return 3;
    }
    return 0;
}

AttackCheck StrengthSapOption::make_check(const StatsHuntIvJudgeFilterTable& stop_conditions) const{
    std::vector<AttackWish> wishes;
    for (const std::unique_ptr<StatsHuntIvJudgeFilterRow>& row : stop_conditions.copy_snapshot()){
        wishes.emplace_back(AttackWish{row->misc.nature, row->iv_atk});
    }

    const std::vector<StrengthSapTarget>& targets = STRENGTH_SAP_TARGETS();
    const size_t index = TARGET.current_value();
    return index < targets.size()
        ? AttackCheck(targets[index].base_attack, targets[index].level, wishes)
        : AttackCheck(BASE_ATTACK, LEVEL, wishes);
}
void StrengthSapOption::check_settings(Logger& logger, const StatsHuntIvJudgeFilterTable& stop_conditions) const{
    if (!enabled() || make_check(stop_conditions).can_rule_out()){
        return;
    }
    throw UserSetupError(
        logger,
        "The check with Strength Sap can't skip a catch, because your Stop Conditions together take every Attack stat "
        "that this Pokemon can have, or because there are none. Ask for an Attack IV in every row, or turn the check off."
    );
}



StrengthSapResult use_strength_sap(
    VideoStream& stream, ProControllerContext& context,
    const AttackCheck& check, uint8_t move_slot
){
    //  Often enough to see HP that stands still for half a second.
    const std::chrono::milliseconds PERIOD(100);

    HealWatcher watcher(stream);

    //  Look at the HP first.
    context.wait_for_all_requests();
    const WallClock deadline = current_time() + std::chrono::seconds(5);
    while (!watcher.finder().hp()){
        if (current_time() > deadline){
            stream.log("Unable to read the HP of your lead.", COLOR_RED);
            return {false, std::nullopt};
        }
        const VideoSnapshot screen = stream.video().snapshot();
        if (screen){
            watcher.process_frame(screen, screen.timestamp);
        }
        context.wait_for(PERIOD);
    }

    const OwnHp hp = *watcher.finder().hp();
    const uint16_t highest = *check.wanted().rbegin();
    if (hp.max - hp.current <= highest){
        throw UserSetupError(
            stream.logger(),
            "Your lead has " + hp.to_str() + " HP. Strength Sap only shows the Attack of the target if your lead misses at least " +
            std::to_string(highest + 1) + " HP. "
            "Let it faint, use a Revive so that it has half of its HP, and save. "
            "If that is not enough, use a lead with more HP."
        );
    }

    //  Choose the move. A second A in the list of moves would use the wrong one, so press it again
    //  only if the battle menu is still there.
    MoveSelectWatcher move_menu(COLOR_BLUE);
    int ret = -1;
    for (size_t attempts = 0; ret != 0 && attempts < 3; attempts++){
        if (attempts > 0 && !NormalBattleMenuDetector(COLOR_YELLOW).detect(stream.video().snapshot())){
            break;
        }
        ret = run_until<ProControllerContext>(
            stream, context,
            [](ProControllerContext& context){
                pbf_press_button(context, BUTTON_A, 80ms, 2000ms);
            },
            {move_menu}
        );
        context.wait_for_all_requests();
    }
    if (ret != 0 || !move_menu.move_to_slot(stream, context, move_slot)){
        stream.log("Unable to choose Strength Sap.", COLOR_RED);
        pbf_mash_button(context, BUTTON_B, 1000ms);
        context.wait_for_all_requests();
        return {false, std::nullopt};
    }

    //  The battle menu is not on the screen anymore after this.
    stream.log("Using Strength Sap.");
    ret = run_until<ProControllerContext>(
        stream, context,
        [](ProControllerContext& context){
            pbf_mash_button(context, BUTTON_A, 1200ms);
            pbf_wait(context, 800ms);
        },
        {{watcher, PERIOD}}
    );
    if (ret < 0){
        NormalBattleMenuWatcher battle_menu(COLOR_YELLOW);
        SwapMenuWatcher fainted(COLOR_YELLOW);
        wait_until(
            stream, context, std::chrono::seconds(60),
            {{watcher, PERIOD}, battle_menu, fainted}
        );
    }

    switch (watcher.finder().state()){
    case HealFinder::State::WAITING:
        stream.log("Strength Sap did not heal your lead. Is it the right move, and does it have PP left?", COLOR_RED);
        return {true, std::nullopt};
    case HealFinder::State::MISSED:
        stream.log("Your lead has more HP now, but the heal itself was not seen.", COLOR_RED);
        return {true, std::nullopt};
    case HealFinder::State::FOUND:
        break;
    }

    const HealFinder::Heal& heal = watcher.finder().heal();
    const AttackCheck::Verdict verdict = check.check(heal);
    const std::string attack = heal.to_max
        ? "The target has an Attack of " + std::to_string(heal.hp) + " or more: "
        : "The target has an Attack of " + std::to_string(heal.hp) + " (" + check.describe(heal.hp) + "): ";
    switch (verdict){
    case AttackCheck::Verdict::FITS:
        stream.log(attack + "it can be a match.", COLOR_BLUE);
        break;
    case AttackCheck::Verdict::DOES_NOT_FIT:
        stream.log(attack + "no match.", COLOR_PURPLE);
        break;
    case AttackCheck::Verdict::UNSURE:
        stream.log(
            attack + "that does not say enough." +
            (heal.to_max ? " If your lead misses more HP, the check can tell more." : ""),
            COLOR_ORANGE
        );
        break;
    case AttackCheck::Verdict::IMPOSSIBLE:
        stream.log(
            attack + "that can't be right, unless it changed its own Attack first. It must be " +
            std::to_string(*check.possible().begin()) + " to " + std::to_string(*check.possible().rbegin()) + ".",
            COLOR_RED
        );
        break;
    }
    return {true, verdict};
}


}
}
}

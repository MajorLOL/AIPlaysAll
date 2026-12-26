/*  Attack Check
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Pokemon/Pokemon_StatsCalculation.h"
#include "Tests/TestUtils.h"
#include "PokemonSV_AttackCheck.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

using namespace Pokemon;


void HealFinder::add(WallClock time, const std::optional<OwnHp>& hp){
    //  HP that is in this many pictures, for this long, stands still.
    const size_t MIN_PICTURES = 3;
    const std::chrono::milliseconds MIN_TIME(200);

    //  The bar shows the old HP for almost 2 seconds, and then the new HP at once. When it was
    //  gone in between, the target had its turn.
    const std::chrono::milliseconds MAX_GAP(1000);

    if (m_state != State::WAITING || !hp){
        return;
    }

    if (m_current_hp == hp && time - m_current_end <= MAX_GAP){
        m_current_end = time;
        m_current_pictures++;
    }else{
        m_current_hp = hp;
        m_current_start = time;
        m_current_end = time;
        m_current_pictures = 1;
    }
    if (m_current_pictures < MIN_PICTURES || m_current_end - m_current_start < MIN_TIME){
        return;
    }

    //  Another maximum is another Pokemon, or a wrong reading.
    if (m_still_hp && m_still_hp->max != hp->max){
        return;
    }

    if (m_still_hp && hp->current > m_still_hp->current){
        const bool seen =
            hp->place == OwnHpPlace::MESSAGE &&
            m_still_hp->place == OwnHpPlace::MESSAGE &&
            m_current_start - m_still_end <= MAX_GAP;
        if (seen){
            m_heal.hp = uint16_t(hp->current - m_still_hp->current);
            m_heal.to_max = hp->current == hp->max;
        }
        m_state = seen ? State::FOUND : State::MISSED;
    }
    m_still_hp = hp;
    m_still_end = m_current_end;
}



namespace{

const NatureAdjustment ADJUSTMENTS[] = {
    NatureAdjustment::NEGATIVE,
    NatureAdjustment::NEUTRAL,
    NatureAdjustment::POSITIVE,
};

const NatureCheckerValue NATURES[] = {
    NatureCheckerValue::Bashful,
    NatureCheckerValue::Docile,
    NatureCheckerValue::Hardy,
    NatureCheckerValue::Quirky,
    NatureCheckerValue::Serious,
    NatureCheckerValue::Bold,
    NatureCheckerValue::Modest,
    NatureCheckerValue::Calm,
    NatureCheckerValue::Timid,
    NatureCheckerValue::Lonely,
    NatureCheckerValue::Mild,
    NatureCheckerValue::Gentle,
    NatureCheckerValue::Hasty,
    NatureCheckerValue::Adamant,
    NatureCheckerValue::Impish,
    NatureCheckerValue::Careful,
    NatureCheckerValue::Jolly,
    NatureCheckerValue::Naughty,
    NatureCheckerValue::Lax,
    NatureCheckerValue::Rash,
    NatureCheckerValue::Naive,
    NatureCheckerValue::Brave,
    NatureCheckerValue::Relaxed,
    NatureCheckerValue::Quiet,
    NatureCheckerValue::Sassy,
};

NatureAdjustment attack_adjustment(NatureCheckerValue nature){
    switch (nature){
    case NatureCheckerValue::Bold:
    case NatureCheckerValue::Modest:
    case NatureCheckerValue::Calm:
    case NatureCheckerValue::Timid:
        return NatureAdjustment::NEGATIVE;
    case NatureCheckerValue::Lonely:
    case NatureCheckerValue::Adamant:
    case NatureCheckerValue::Naughty:
    case NatureCheckerValue::Brave:
        return NatureAdjustment::POSITIVE;
    default:
        return NatureAdjustment::NEUTRAL;
    }
}

//  What the judge of the boxes says about an IV.
IvJudgeValue judge_iv(uint8_t iv){
    if (iv == 0)    return IvJudgeValue::NoGood;
    if (iv <= 15)   return IvJudgeValue::Decent;
    if (iv <= 25)   return IvJudgeValue::PrettyGood;
    if (iv <= 29)   return IvJudgeValue::VeryGood;
    if (iv == 30)   return IvJudgeValue::Fantastic;
    return IvJudgeValue::Best;
}

}


AttackCheck::AttackCheck(uint8_t base_attack, uint8_t level, const std::vector<AttackWish>& wishes)
    : m_base_attack(base_attack)
    , m_level(level)
{
    for (const NatureCheckerValue nature : NATURES){
        for (uint8_t iv = 0; iv < 32; iv++){
            const uint16_t attack = calc_stats_nonhp(base_attack, level, iv, 0, attack_adjustment(nature));
            m_possible.insert(attack);
            for (const AttackWish& wish : wishes){
                if (NatureChecker_filter_match(wish.nature, nature) &&
                    IvJudge_filter_match(wish.iv, judge_iv(iv))
                ){
                    m_wanted.insert(attack);
                }
            }
        }
    }
}

bool AttackCheck::can_rule_out() const{
    return !m_wanted.empty() && m_wanted != m_possible;
}

AttackCheck::Verdict AttackCheck::check(const HealFinder::Heal& heal) const{
    if (heal.to_max){
        //  The Attack stat is at least this much. Never a reason to reset: a match that used Swords
        //  Dance first fills the HP bar too.
        return heal.hp <= *m_possible.rbegin()
            ? Verdict::UNSURE
            : Verdict::IMPOSSIBLE;
    }
    if (m_wanted.contains(heal.hp)){
        return Verdict::FITS;
    }

    //  The target may have changed its own Attack before Strength Sap (Bulk Up, Swords Dance,
    //  Superpower).
    for (const uint16_t attack : m_wanted){
        if (heal.hp == attack * 3 / 2 || heal.hp == attack * 2 || heal.hp == attack * 2 / 3){
            return Verdict::UNSURE;
        }
    }

    return m_possible.contains(heal.hp)
        ? Verdict::DOES_NOT_FIT
        : Verdict::IMPOSSIBLE;
}

std::string AttackCheck::describe(uint16_t attack) const{
    std::string ret;
    for (const NatureAdjustment adjustment : ADJUSTMENTS){
        const IvRange range = calc_iv_range(false, m_base_attack, m_level, 0, attack, adjustment);
        if (range.low < 0){
            continue;
        }
        if (!ret.empty()){
            ret += ", or ";
        }
        ret += "IV " + std::to_string(range.low);
        if (range.high != range.low){
            ret += " to " + std::to_string(range.high);
        }
        switch (adjustment){
        case NatureAdjustment::NEGATIVE:
            ret += " with a nature that lowers Attack";
            break;
        case NatureAdjustment::NEUTRAL:
            ret += " with a nature that leaves Attack alone";
            break;
        case NatureAdjustment::POSITIVE:
            ret += " with a nature that raises Attack";
            break;
        }
    }
    return ret.empty() ? "no IV gives this" : ret;
}



namespace{

const std::vector<AttackWish> ATTACK_IV_0 = {{NatureCheckerFilter::Any, IvJudgeFilter::NoGood}};


//  The Attack stats with an IV of 0 that players use for this by hand, from the tables of
//  yakkun.com/sv/theory/n3337.
class Test_AttackCheck_Stats : public UnitTest{
public:
    Test_AttackCheck_Stats()
        : UnitTest("PokemonSV::AttackCheck - Attack stats")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        struct Row{
            std::string name;
            uint8_t base_attack;
            uint8_t level;
            std::set<uint16_t> attack;
        };
        for (const Row& row : std::vector<Row>{
            {"Gimmighoul", 30, 50, {31, 35, 38}},
            {"Wo-Chien", 85, 60, {96, 107, 117}},
            {"Chi-Yu", 80, 60, {90, 101, 111}},
            {"Munkidori", 75, 70, {99, 110, 121}},
            {"Fezandipiti", 91, 70, {118, 132, 145}},
            {"Articuno", 85, 70, {111, 124, 136}},
            {"Zapdos", 90, 70, {117, 131, 144}},
            {"Moltres", 100, 70, {130, 145, 159}},
            {"Latias", 80, 70, {105, 117, 128}},
            {"Reshiram", 120, 70, {155, 173, 190}},
            {"Kyurem", 130, 70, {168, 187, 205}},
            {"Meloetta", 77, 70, {100, 112, 123}},
            {"Lunala", 113, 70, {146, 163, 179}},
            {"Necrozma", 107, 70, {138, 154, 169}},
            {"Kubfu", 90, 30, {53, 59, 64}},
            {"Spectrier", 65, 70, {86, 96, 105}},
        }){
            const AttackCheck check(row.base_attack, row.level, ATTACK_IV_0);
            if (check.wanted() != row.attack || !check.can_rule_out()){
                return row.name + ": other Attack stats than in the table";
            }
        }
        return true;
    }
};


class Test_AttackCheck_Verdict : public UnitTest{
public:
    Test_AttackCheck_Verdict()
        : UnitTest("PokemonSV::AttackCheck - verdict")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using enum AttackCheck::Verdict;
        struct Row{
            uint16_t hp;
            bool to_max;
            AttackCheck::Verdict verdict;
        };

        //  Wo-Chien, level 60, with an Attack IV of 0: 96, 107 or 117. Its Attack is 96 to 137.
        const AttackCheck wo_chien(85, 60, ATTACK_IV_0);
        for (const Row& row : {
            Row{96, false, FITS}, Row{107, false, FITS}, Row{117, false, FITS},
            Row{97, false, DOES_NOT_FIT}, Row{108, false, DOES_NOT_FIT}, Row{125, false, DOES_NOT_FIT},
            Row{95, false, IMPOSSIBLE}, Row{12, false, IMPOSSIBLE}, Row{300, false, IMPOSSIBLE},
            //  107 after Bulk Up, after Swords Dance and after Superpower.
            Row{160, false, UNSURE}, Row{214, false, UNSURE}, Row{71, false, UNSURE},
            //  The HP is full: the Attack can be higher than this.
            Row{50, true, UNSURE}, Row{108, true, UNSURE}, Row{117, true, UNSURE},
            //  117 after Bulk Up fills it too, so this is no reason to reset.
            Row{118, true, UNSURE}, Row{137, true, UNSURE},
            //  A raised Attack, another move or another Pokemon.
            Row{138, true, IMPOSSIBLE}, Row{252, true, IMPOSSIBLE},
        }){
            const HealFinder::Heal heal{row.hp, row.to_max};
            TEST_RESULT_COMPONENT_EQUAL_STR(
                int(wo_chien.check(heal)), int(row.verdict),
                "+" + std::to_string(row.hp) + (row.to_max ? " to full HP" : "")
            );
        }

        //  A nature alone says something too: the lowest Attack stats are only for Timid & co.
        const AttackCheck timid(85, 60, {{NatureCheckerFilter::Timid, IvJudgeFilter::Anything}});
        TEST_RESULT_COMPONENT_EQUAL_STR(int(timid.check({96, false})), int(FITS), "Timid");
        TEST_RESULT_COMPONENT_EQUAL_STR(int(timid.check({130, false})), int(DOES_NOT_FIT), "not Timid");

        //  One row that takes any Attack: nothing to check.
        const AttackCheck any(85, 60, {
            {NatureCheckerFilter::Any, IvJudgeFilter::NoGood},
            {NatureCheckerFilter::Any, IvJudgeFilter::Anything},
        });
        TEST_RESULT_COMPONENT_EQUAL_STR(any.can_rule_out(), false, "any Attack");
        TEST_RESULT_COMPONENT_EQUAL_STR(AttackCheck(85, 60, {}).can_rule_out(), false, "no rows");

        TEST_RESULT_COMPONENT_EQUAL_STR(
            wo_chien.describe(107),
            std::string(
                "IV 20 to 21 with a nature that lowers Attack, "
                "or IV 0 to 1 with a nature that leaves Attack alone"
            ),
            "107"
        );
        return true;
    }
};


//  What the bar shows, and for how long. No HP: the bar is gone.
struct BarStep{
    int milliseconds;
    std::optional<OwnHp> hp;
};
HealFinder watch(const std::vector<BarStep>& steps){
    HealFinder finder;
    WallClock now = WallClock() + std::chrono::hours(1);
    for (const BarStep& step : steps){
        for (int c = 0; c < step.milliseconds; c += 100){
            finder.add(now, step.hp);
            now += std::chrono::milliseconds(100);
        }
    }
    return finder;
}

class Test_AttackCheck_Heal : public UnitTest{
public:
    Test_AttackCheck_Heal()
        : UnitTest("PokemonSV::AttackCheck - heal")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using enum HealFinder::State;
        const auto menu = [](uint16_t hp){ return OwnHp{hp, 504, OwnHpPlace::MENU}; };
        const auto turn = [](uint16_t hp){ return OwnHp{hp, 504, OwnHpPlace::MESSAGE}; };
        struct Row{
            std::string name;
            std::vector<BarStep> steps;
            HealFinder::State state;
            uint16_t hp = 0;
            bool to_max = false;
        };
        for (const Row& row : std::vector<Row>{
            //  With the times of a video of a real battle (Drifblim against Gimmighoul).
            {"the target is slower", {
                {4000, menu(252)}, {7000, std::nullopt}, {1900, turn(252)}, {2400, turn(302)},
                {3000, std::nullopt}, {2000, menu(302)},
            }, FOUND, 50},
            {"the target hits first", {
                {4000, menu(252)}, {5000, std::nullopt}, {1500, turn(252)}, {1500, turn(180)},
                {7000, std::nullopt}, {1900, turn(180)}, {2400, turn(287)},
            }, FOUND, 107},
            {"the HP counts up", {
                {4000, menu(252)}, {7000, std::nullopt}, {1900, turn(252)},
                {100, turn(270)}, {100, turn(291)}, {100, turn(320)}, {100, turn(341)}, {2400, turn(359)},
            }, FOUND, 107},
            {"to full HP", {
                {4000, menu(452)}, {7000, std::nullopt}, {1900, turn(452)}, {2400, turn(504)},
            }, FOUND, 52, true},
            {"one wrong reading", {
                {4000, menu(252)}, {200, menu(262)}, {1000, menu(252)}, {7000, std::nullopt},
                {900, turn(252)}, {200, turn(262)}, {900, turn(252)}, {2400, turn(302)},
            }, FOUND, 50},
            //  252 - 40 + 107 would look like +67.
            {"the hit was not seen", {
                {4000, menu(252)}, {15000, std::nullopt}, {2000, turn(319)},
            }, MISSED},
            {"only seen in the next menu", {
                {4000, menu(252)}, {15000, std::nullopt}, {2000, menu(319)},
            }, MISSED},
            {"the bar was gone in between", {
                {4000, menu(252)}, {5000, std::nullopt}, {1500, turn(252)}, {3000, std::nullopt},
                {2000, turn(319)},
            }, MISSED},
            {"no heal", {
                {4000, menu(252)}, {5000, std::nullopt}, {1500, turn(252)}, {1500, turn(180)},
                {7000, std::nullopt}, {2000, menu(180)},
            }, WAITING},
            {"another Pokemon", {
                {4000, menu(52)}, {5000, std::nullopt}, {1500, turn(52)}, {1500, turn(0)},
                {7000, std::nullopt}, {2000, OwnHp{300, 300, OwnHpPlace::MENU}},
            }, WAITING},
        }){
            const HealFinder finder = watch(row.steps);
            TEST_RESULT_COMPONENT_EQUAL_STR(int(finder.state()), int(row.state), row.name);
            if (row.state == FOUND){
                TEST_RESULT_COMPONENT_EQUAL_STR(finder.heal().hp, row.hp, row.name);
                TEST_RESULT_COMPONENT_EQUAL_STR(finder.heal().to_max, row.to_max, row.name);
            }
        }
        return true;
    }
};

}


void add_tests_AttackCheck(UnitTestDatabase& database){
    database.add<Test_AttackCheck_Stats>();
    database.add<Test_AttackCheck_Verdict>();
    database.add<Test_AttackCheck_Heal>();
}


}
}
}

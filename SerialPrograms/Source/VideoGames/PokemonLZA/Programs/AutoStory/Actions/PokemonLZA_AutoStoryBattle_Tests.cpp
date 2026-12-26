/*  PokemonLZA AutoStory - Story battle Tests
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "Tests/ImageUnitTest.h"
#include "VideoGames/PokemonLZA/Inference/Battles/PokemonLZA_BattleHudDetectors.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStory_Tests.h"
#include "PokemonLZA_AutoStoryBattle.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


namespace{

struct LossLook{
    bool black_fade = false;
    std::optional<double> lead_hp = std::nullopt;
};

struct BattleLossCase{
    std::string name;
    std::vector<LossLook> looks;
    //  The look (from 0) that shows the loss.
    std::optional<size_t> lost_at = std::nullopt;
};

const BattleLossCase BATTLE_LOSS_CASES[] = {
    {
        .name = "the lead faints and the screen fades to black",
        .looks = {{false, 0.89}, {false, 0.35}, {false, 0.0}, {false, std::nullopt}, {true, std::nullopt}},
        .lost_at = 4,
    },
    {
        .name = "a black fade with a healthy lead is a cutscene",
        .looks = {{false, 0.89}, {false, 0.35}, {true, std::nullopt}, {false, std::nullopt}},
    },
    {
        .name = "a black fade before the bar was ever read is the start of the battle",
        .looks = {{true, std::nullopt}, {false, 0.89}},
    },
    {
        .name = "a lead healed after it was nearly out is not lost",
        .looks = {{false, 0.04}, {false, 0.89}, {true, std::nullopt}},
    },
    {
        .name = "no fade: nearly out is not lost yet",
        .looks = {{false, 0.04}, {false, 0.04}, {false, std::nullopt}},
    },
};

class Test_BattleLossWatch : public UnitTest{
public:
    explicit Test_BattleLossWatch(const BattleLossCase& test)
        : UnitTest(std::format("PokemonLZA::AutoStory - battle lost: {}", test.name))
        , m_test(test)
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        BattleLossWatch watch;
        std::optional<size_t> lost_at;
        for (size_t c = 0; c < m_test.looks.size() && !lost_at; c++){
            if (watch.update(m_test.looks[c].black_fade, m_test.looks[c].lead_hp)){
                lost_at = c;
            }
        }
        if (lost_at != m_test.lost_at){
            return std::format(
                "Expected the loss at look {}, got {}.",
                m_test.lost_at ? std::to_string(*m_test.lost_at) : "none", lost_at ? std::to_string(*lost_at) : "none"
            );
        }
        return true;
    }

private:
    const BattleLossCase& m_test;
};


//  The bar as it reads: monotonic, not the exact share (only its left 70% is
//  read). Under 0.1 is a lost battle's.
struct LeadHpCase{
    std::string name;
    std::string_view file;  //  In CommandLineTests/PokemonLZA/AutoStoryScreenEvents/.
    double at_least = 0;
    double at_most = 0;     //  0: no bar.
};

const LeadHpCase LEAD_HP_CASES[] = {
    {.name = "26 of 26 over grass", .file = "de_0302b_battle_frame1_no_hint.png", .at_least = 0.8, .at_most = 1},
    {.name = "24 of 26 over a wall", .file = "de_0302b_battle_archway_no_hint.png", .at_least = 0.75, .at_most = 1},
    {.name = "18 of 26 over flowers", .file = "it_0308b_zone_pillar_wild_battle.png", .at_least = 0.8, .at_most = 1},
    {.name = "9 of 25, yellow", .file = "es_0302b_tepig_battle_low_hp.png", .at_least = 0.3, .at_most = 0.6},
    {.name = "4 of 24, red", .file = "it_0302b_battle_no_lock_on.png", .at_least = 0.11, .at_most = 0.3},
    {.name = "no panel under a dialog", .file = "it_0309_lab_gate_ryon_dialog.png"},
    {.name = "no panel with the lead walking along", .file = "it_0102_parla_talk_prompt.png"},
    {.name = "no panel in the lobby", .file = "de_0205_lobby_start_party1.png"},
};

class Test_LeadHp : public ImageUnitTest{
public:
    explicit Test_LeadHp(const LeadHpCase& test)
        : ImageUnitTest(
            std::format("PokemonLZA::AutoStory - the lead's HP bar: {}", test.name),
            {std::format("PokemonLZA/AutoStoryScreenEvents/{}", test.file)}
        )
        , m_test(test)
    {}
    virtual UnitTestResult run_on_images(
        Logger&, CancellableScope&, const std::vector<ImageRGB32>& images
    ) const override{
        const std::optional<double> hp = read_lead_hp(images[0]);
        if (m_test.at_most == 0){
            return hp ? UnitTestResult(UnitTestResult::FAILED, std::format("Expected no bar, got {:.2f}.", *hp)) : UnitTestResult(true);
        }
        if (!hp || *hp < m_test.at_least || *hp > m_test.at_most){
            return std::format(
                "Expected {:.2f} to {:.2f}, got {}.", m_test.at_least, m_test.at_most, hp ? std::format("{:.2f}", *hp) : std::string("no bar")
            );
        }
        return true;
    }

private:
    const LeadHpCase& m_test;
};

} // namespace


void add_tests_AutoStoryBattle(UnitTestDatabase& database){
    for (const BattleLossCase& test : BATTLE_LOSS_CASES){
        database.add<Test_BattleLossWatch>(test);
    }
    for (const LeadHpCase& test : LEAD_HP_CASES){
        database.add<Test_LeadHp>(test);
    }
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation

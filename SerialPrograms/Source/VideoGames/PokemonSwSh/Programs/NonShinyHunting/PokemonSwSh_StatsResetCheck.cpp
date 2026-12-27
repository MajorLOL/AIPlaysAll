/*  Stats Reset Check
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <array>
#include <format>
#include <utility>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_BoxNatureDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_IvJudgeReader.h"
#include "PokemonSwSh_StatsResetCheck.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace Pokemon;


StatsMatch match_stats(
    const StatsResetFilter& filter,
    const IvJudgeReader::Results& ivs, NatureCheckerValue nature
){
    bool unsure = false;

    const std::array<std::pair<IvJudgeFilter, IvJudgeValue>, 6> STATS{{
        {filter.hp,         ivs.hp},
        {filter.attack,     ivs.attack},
        {filter.defense,    ivs.defense},
        {filter.spatk,      ivs.spatk},
        {filter.spdef,      ivs.spdef},
        {filter.speed,      ivs.speed},
    }};
    for (const std::pair<IvJudgeFilter, IvJudgeValue>& stat : STATS){
        if (stat.first == IvJudgeFilter::Anything){
            continue;
        }
        if (stat.second == IvJudgeValue::UnableToDetect){
            unsure = true;
        }else if (!IvJudge_filter_match(stat.first, stat.second)){
            return StatsMatch::NO;
        }
    }

    if (filter.nature != NatureCheckerFilter::Any){
        if (nature == NatureCheckerValue::UnableToDetect){
            unsure = true;
        }else if (!NatureChecker_filter_match(filter.nature, nature)){
            return StatsMatch::NO;
        }
    }

    return unsure ? StatsMatch::UNSURE : StatsMatch::YES;
}


std::set<std::string> read_pokemon_name(
    VideoStream& stream, ProControllerContext& context,
    Language language, const ImageFloatBox& box
){
    OverlayBoxScope overlay(stream.overlay(), box);
    std::set<std::string> slugs;
    for (size_t attempts = 0; attempts < 3 && slugs.empty(); attempts++){
        context.wait_for_all_requests();
        context.wait_for(std::chrono::milliseconds(500));
        VideoSnapshot screen = stream.video().snapshot();
        const OCR::StringMatchResult result = PokemonNameReader::instance().read_substring(
            stream.logger(), language, extract_box_reference(screen, box),
            OCR::BLACK_TEXT_FILTERS()
        );
        for (const auto& item : result.results){
            slugs.insert(item.second.token);
        }
    }
    return slugs;
}

std::string names_to_string(const std::set<std::string>& slugs){
    std::string ret;
    for (const std::string& slug : slugs){
        ret += (ret.empty() ? "" : ", ") + slug;
    }
    return ret;
}

const ImageFloatBox& BOX_POKEMON_KIND(){
    static const ImageFloatBox box(0.70, 0.100, 0.22, 0.040);
    return box;
}


StatsMatch check_stats_in_box(
    VideoStream& stream, ProControllerContext& context,
    Language language, const StatsResetFilter& filter,
    std::atomic<uint64_t>& errors, VideoSnapshot& screen
){
    IvJudgeReaderScope judge(stream.overlay(), language);
    BoxNatureDetector nature_detector(stream.overlay());
    for (size_t attempts = 1;; attempts++){
        context.wait_for_all_requests();
        screen = stream.video().snapshot();
        const IvJudgeReader::Results ivs = judge.read(stream.logger(), screen);
        const NatureReader::Results nature = nature_detector.read(stream.logger(), screen);
        stream.log("Judge: " + ivs.to_string() + ", Nature: " + nature.to_string());

        const StatsMatch match = match_stats(filter, ivs, nature.nature);
        if (match != StatsMatch::UNSURE){
            return match;
        }
        errors++;
        if (attempts >= 3){
            stream.log("Not everything could be read. This can be the right one.", COLOR_RED);
            return match;
        }
        context.wait_for(std::chrono::milliseconds(1000));
    }
}



namespace{

class Test_StatsMatch : public UnitTest{
public:
    Test_StatsMatch()
        : UnitTest("PokemonSwSh::StatsReset_StatsMatch")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using F = IvJudgeFilter;
        using V = IvJudgeValue;
        using N = NatureCheckerValue;

        StatsResetFilter any{F::Anything, F::Anything, F::Anything, F::Anything, F::Anything, F::Anything, NatureCheckerFilter::Any};
        StatsResetFilter attack = any;
        attack.attack = F::NoGood;
        StatsResetFilter modest = attack;
        modest.nature = NatureCheckerFilter::Modest;
        modest.speed = F::Best;

        const IvJudgeReader::Results NOTHING;
        const IvJudgeReader::Results RIGHT{V::Decent, V::NoGood, V::Decent, V::Best, V::Decent, V::Best};
        IvJudgeReader::Results wrong_attack = RIGHT;
        wrong_attack.attack = V::Decent;
        IvJudgeReader::Results no_attack = RIGHT;
        no_attack.attack = V::UnableToDetect;
        IvJudgeReader::Results no_attack_wrong_speed = no_attack;
        no_attack_wrong_speed.speed = V::Fantastic;
        IvJudgeReader::Results no_hp = RIGHT;
        no_hp.hp = V::UnableToDetect;

        struct Case{
            const char* name;
            StatsResetFilter filter;
            IvJudgeReader::Results ivs;
            N nature;
            StatsMatch expected;
        };
        for (const Case& item : {
            Case{"anything, not read",              any,    NOTHING,                N::UnableToDetect,  StatsMatch::YES},
            Case{"right attack",                    attack, RIGHT,                  N::UnableToDetect,  StatsMatch::YES},
            Case{"wrong attack",                    attack, wrong_attack,           N::Modest,          StatsMatch::NO},
            Case{"attack not read",                 attack, no_attack,              N::Modest,          StatsMatch::UNSURE},
            Case{"nothing read",                    attack, NOTHING,                N::UnableToDetect,  StatsMatch::UNSURE},
            Case{"all right",                       modest, RIGHT,                  N::Modest,          StatsMatch::YES},
            Case{"wrong nature",                    modest, RIGHT,                  N::Timid,           StatsMatch::NO},
            Case{"nature not read",                 modest, RIGHT,                  N::UnableToDetect,  StatsMatch::UNSURE},
            Case{"nature not read, wrong attack",   modest, wrong_attack,           N::UnableToDetect,  StatsMatch::NO},
            Case{"attack not read, wrong speed",    modest, no_attack_wrong_speed,  N::Modest,          StatsMatch::NO},
            Case{"what doesn't matter not read",    modest, no_hp,                  N::Modest,          StatsMatch::YES},
        }){
            const StatsMatch actual = match_stats(item.filter, item.ivs, item.nature);
            if (actual != item.expected){
                return std::format("{}: {} instead of {}", item.name, (int)actual, (int)item.expected);
            }
        }
        return true;
    }
};

}

void add_tests_StatsResetCheck(UnitTestDatabase& database){
    database.add<Test_StatsMatch>();
}



}
}
}

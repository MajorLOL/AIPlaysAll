/*  Tera Roll Filter
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/Tools/ErrorDumper.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonSV/Inference/Tera/PokemonSV_TeraCardDetector.h"
#include "VideoGames/PokemonSV/Programs/TeraRaids/PokemonSV_TeraRoutines.h"
#include "VideoGames/PokemonSV/Resources/PokemonSV_PokemonSprites.h"
#include "PokemonSV_TeraRollFilter.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{


TeraRollFilter::TeraRollFilter(uint8_t default_max_stars, bool enable_herb_filter)
    : GroupOption("Opponent Filter", LockMode::UNLOCK_WHILE_RUNNING)
    , EVENT_CHECK_MODE(
        "<b>Event Tera Raid Action:</b><br>Choose how the program interacts with event/non-event raids."
        "<br>Check only non-event can be further sped up if you exclude 6 star from your filters.",
        {
            {EventCheckMode::CHECK_ALL,             "check_all",        "Check everything. Don't filter by event."},
            {EventCheckMode::CHECK_ONLY_EVENT,      "check_event",      "Check only event raids."},
            {EventCheckMode::CHECK_ONLY_NONEVENT,   "check_nonevent",   "Check only non-event raids."},
        },
        LockMode::UNLOCK_WHILE_RUNNING,
        EventCheckMode::CHECK_ALL
    )
    , MIN_STARS(
        "<b>Min Stars:</b><br>Skip raids with less than this many stars.",
        LockMode::UNLOCK_WHILE_RUNNING,
        1, 1, 7
    )
    , MAX_STARS(
        "<b>Max Stars:</b><br>Skip raids with more than this many stars.",
        LockMode::UNLOCK_WHILE_RUNNING,
        default_max_stars, 1, 7
    )
    , SKIP_NON_HERBA(
        "<b>Skip Non-Herba Raids:</b><br>"
        "Skip raids that don't have the possibility to reward all types of Herba Mystica. Enable this if you are searching for an herba raid.",
        LockMode::UNLOCK_WHILE_RUNNING,
        false
    )
{
    PA_ADD_OPTION(EVENT_CHECK_MODE);
    PA_ADD_OPTION(MIN_STARS);
    PA_ADD_OPTION(MAX_STARS);
    if (enable_herb_filter){
        PA_ADD_OPTION(SKIP_NON_HERBA);
    }
}

std::string TeraRollFilter::check_validity() const{
    if (MIN_STARS > MAX_STARS){
        return "\"Min Stars\" is bigger than \"Max Stars\".";
    }
    if (SKIP_NON_HERBA && MAX_STARS < 5){
        return
            "Setting \"Max Stars\" below 5 and \"Skip Herba\" to "
            "true will never yield results because all herb raids are 5-star or higher.";
    }
    if (SKIP_NON_HERBA && EVENT_CHECK_MODE == EventCheckMode::CHECK_ONLY_EVENT){
        return "\"Check only event raids\" and \"Skip Non-Herba Raids\" is incompatible because only non-event raids can have all herbs.";
    }
    return "";
}

TeraRollFilter::FilterResult TeraRollFilter::run_filter(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    TeraRaidData& data
) const{
    uint8_t min_stars = MIN_STARS;
    uint8_t max_stars = MAX_STARS;
    EventCheckMode event_check_mode = EVENT_CHECK_MODE;

    bool sparkling_raid = false;

    switch (event_check_mode){
    case EventCheckMode::CHECK_ALL:
        break;
    case EventCheckMode::CHECK_ONLY_EVENT:
        // this makes sure that we only check sparkling raids
        // and that includes event & 6 star raids
        // a later star check will be performed to exclude 6 star raids
        if (!is_sparkling_raid(stream, context)){
            stream.log("No sparkling raid detected, skipping...", COLOR_ORANGE);
//            data.event_type = TeraRaidData::EventType::NORMAL;
            return FilterResult::NO_RAID;
        }
        break;
    case EventCheckMode::CHECK_ONLY_NONEVENT:
        if (is_sparkling_raid(stream, context)){
            // if the user excluded 6 star raids, skip sparkling raids
            if (min_stars > 6 || max_stars < 6){
                stream.log("Sparkling raid detected, skipping...", COLOR_ORANGE);
                return FilterResult::FAILED;
            }
            // if the user included 6 star raids, defer skip decision
            sparkling_raid = true;
        }
        break;
    }

    if (!open_raid(stream, context)){
        return FilterResult::NO_RAID;
    }
    context.wait_for(std::chrono::milliseconds(500));

    VideoSnapshot screen = stream.video().snapshot();
    TeraCardReader reader(COLOR_RED);

    read_card(info, stream, screen, reader, data);

    switch (event_check_mode){
    case EventCheckMode::CHECK_ALL:
        break;
    case EventCheckMode::CHECK_ONLY_EVENT:
        // only sparkling raids at this point
        // skip 6 star raids
        if (data.stars == 6){
            stream.log("Detected non-event 6 star raid, skipping...", COLOR_ORANGE);
            close_raid(info, stream, context);
            return FilterResult::NO_RAID;
        }
        break;
    case EventCheckMode::CHECK_ONLY_NONEVENT:
        // skip sparkling raids unless 6 stars
        if (sparkling_raid && data.stars != 6){
            stream.log("Detected event raid, skipping...", COLOR_ORANGE);
            close_raid(info, stream, context);
            return FilterResult::NO_RAID;
        }
        break;
    }

    if (data.stars < min_stars || data.stars > max_stars){
        stream.log("Raid stars is out of range. Skipping...");
        close_raid(info, stream, context);
        return FilterResult::FAILED;
    }

    // TODO: Add species filter

    if (!check_herba(data)){
        stream.log("Raid cannot have all herbas. Skipping...");
        close_raid(info, stream, context);
        return FilterResult::FAILED;
    }

    return FilterResult::PASSED;
}


void TeraRollFilter::read_card(
    const ProgramInfo& info, VideoStream& stream, const ImageViewRGB32& screen,
    TeraCardReader& reader, TeraRaidData& data
) const{
    data.stars = reader.stars(stream.logger(), info, screen);
    data.tera_type = reader.tera_type(stream.logger(), info, screen);
    data.species = reader.pokemon_slug(stream.logger(), info, screen);

    std::string stars = data.stars == 0
        ? "?"
        : std::to_string(data.stars);
    std::string tera_type = data.tera_type.empty()
        ? "? tera"
        : data.tera_type;

    std::string pokemon;
    if (data.species.empty()){
        pokemon = "unknown " + Pokemon::STRING_POKEMON;
    }else if (data.species.size() == 1){
        pokemon = *data.species.begin();
    }else{
        pokemon = set_to_str(data.species);
    }

    stream.overlay().add_log(
        stars + "* " + tera_type + " " + pokemon,
        COLOR_GREEN
    );
    std::string log = "Detected a " + stars + "* " + tera_type + " " + pokemon;
    stream.log(log);
}
bool TeraRollFilter::check_herba(const TeraRaidData& data) const{
    return !SKIP_NON_HERBA || raid_can_have_all_herbas(data.stars, data.species);
}


//  AIPlaysAll: the raids that can drop all types of Herba Mystica. The slugs
//  are those of the silhouettes, so a species with more forms needs every form.
static const std::set<std::string>& HERBA_RAIDS_5STAR(){
    static const std::set<std::string> slugs{
        "gengar", "glalie", "amoonguss", "dondozo", "palafin-zero", "finizen", "blissey", "eelektross", "drifblim", "cetitan",
        "snorlax", "dusknoir", "mandibuzz", "basculegion-male", "basculegion-female"
    };
    return slugs;
}
static const std::set<std::string>& HERBA_RAIDS_6STAR(){
    static const std::set<std::string> slugs{
        "blissey", "vaporeon", "amoonguss", "farigiraf", "cetitan", "dondozo",
        "poliwrath", "snorlax", "basculegion-male", "basculegion-female"
    };
    return slugs;
}

bool raid_can_have_all_herbas(uint8_t stars, const std::set<std::string>& pokemon_slugs){
    //  A species of the lists can also be in a raid with fewer stars, or in one
    //  of the other list's stars where it does not drop all types.
    if (stars != 5 && stars != 6){
        return false;
    }
    const std::set<std::string>& herba_raids = stars == 5 ? HERBA_RAIDS_5STAR() : HERBA_RAIDS_6STAR();

    //  When the silhouette fits several species, one of them is enough.
    for (const std::string& slug : pokemon_slugs){
        if (herba_raids.contains(slug)){
            return true;
        }
    }
    return false;
}



namespace{

class Test_TeraHerbaRaid : public UnitTest{
public:
    Test_TeraHerbaRaid(const std::string& name, uint8_t stars, std::set<std::string> slugs, bool expected)
        : UnitTest("PokemonSV::TeraRollFilter - herba raid: " + name)
        , m_stars(stars)
        , m_slugs(std::move(slugs))
        , m_expected(expected)
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        return raid_can_have_all_herbas(m_stars, m_slugs) == m_expected;
    }

private:
    const uint8_t m_stars;
    const std::set<std::string> m_slugs;
    const bool m_expected;
};

//  A slug that no silhouette has would never match a raid.
class Test_TeraHerbaSlugs : public UnitTest{
public:
    Test_TeraHerbaSlugs()
        : UnitTest("PokemonSV::TeraRollFilter - herba slugs have a silhouette")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        for (const std::set<std::string>* slugs : {&HERBA_RAIDS_5STAR(), &HERBA_RAIDS_6STAR()}){
            for (const std::string& slug : *slugs){
                if (ALL_POKEMON_SILHOUETTES().get_nothrow(slug) == nullptr){
                    return "No silhouette is named: " + slug;
                }
            }
        }
        return true;
    }
};

}

void add_tests_TeraRollFilter(UnitTestDatabase& database){
    database.add<Test_TeraHerbaSlugs>();
    database.add<Test_TeraHerbaRaid>("5 star gengar", (uint8_t)5, std::set<std::string>{"gengar"}, true);
    database.add<Test_TeraHerbaRaid>("4 star gengar", (uint8_t)4, std::set<std::string>{"gengar"}, false);
    database.add<Test_TeraHerbaRaid>("6 star gengar", (uint8_t)6, std::set<std::string>{"gengar"}, false);
    database.add<Test_TeraHerbaRaid>("5 star vaporeon", (uint8_t)5, std::set<std::string>{"vaporeon"}, false);
    database.add<Test_TeraHerbaRaid>("6 star vaporeon", (uint8_t)6, std::set<std::string>{"vaporeon"}, true);
    database.add<Test_TeraHerbaRaid>("7 star blissey", (uint8_t)7, std::set<std::string>{"blissey"}, false);
    database.add<Test_TeraHerbaRaid>("5 star basculegion", (uint8_t)5, std::set<std::string>{"basculegion-female"}, true);
    database.add<Test_TeraHerbaRaid>("one of two species", (uint8_t)5, std::set<std::string>{"applin", "dusknoir"}, true);
    database.add<Test_TeraHerbaRaid>("other species", (uint8_t)5, std::set<std::string>{"applin", "pineco"}, false);
    database.add<Test_TeraHerbaRaid>("species not read", (uint8_t)5, std::set<std::string>{}, false);
}




}
}
}

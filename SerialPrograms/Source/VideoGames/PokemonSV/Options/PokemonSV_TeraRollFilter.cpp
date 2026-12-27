/*  Tera Roll Filter
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/Tools/ErrorDumper.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Pokemon/Resources/Pokemon_PokemonNames.h"
#include "Pokemon/Resources/Pokemon_PokemonSlugs.h"
#include "VideoGames/PokemonSV/Inference/Tera/PokemonSV_TeraCardDetector.h"
#include "VideoGames/PokemonSV/Programs/TeraRaids/PokemonSV_TeraRoutines.h"
#include "VideoGames/PokemonSV/Resources/PokemonSV_PokemonSprites.h"
#include "PokemonSV_TeraRollFilter.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{


namespace{

using Pokemon::STRING_POKEMON;

//  Every species that a silhouette can be matched to. Some have only silhouettes
//  of their forms, such as "mimikyu-disguised". A few of the newest ones have no
//  silhouette at all, so they would never be found and are not in the list.
const std::vector<std::string>& SILHOUETTE_SPECIES(){
    static const std::vector<std::string> list = []{
        std::set<std::string> species;
        for (const auto& item : ALL_POKEMON_SILHOUETTES()){
            species.insert(species_of_silhouette(item.first));
        }
        std::vector<std::string> ret;
        for (const std::string& slug : Pokemon::NATIONAL_DEX_SLUGS()){
            if (species.contains(slug)){
                ret.emplace_back(slug);
            }
        }
        return ret;
    }();
    return list;
}
const std::shared_ptr<const StringSelectDatabase>& SILHOUETTE_SPECIES_DATABASE(){
    static const std::shared_ptr<const StringSelectDatabase> database = []{
        const SpriteDatabase& sprites = ALL_POKEMON_SPRITES();
        auto ret = std::make_shared<StringSelectDatabase>();
        for (const std::string& slug : SILHOUETTE_SPECIES()){
            const SpriteDatabase::Sprite* sprite = sprites.get_nothrow(slug);
            ret->add_entry(StringSelectEntry(
                slug,
                Pokemon::get_pokemon_name(slug).display_name(),
                sprite == nullptr ? ImageViewRGB32() : ImageViewRGB32(sprite->icon)
            ));
        }
        return ret;
    }();
    return database;
}
const std::shared_ptr<const StringSelectDatabase>& TERA_TYPE_DATABASE(){
    static const std::shared_ptr<const StringSelectDatabase> database = std::make_shared<StringSelectDatabase>(
        create_string_select_database(std::vector<std::string>(TERA_TYPE_NAMES.begin(), TERA_TYPE_NAMES.end()))
    );
    return database;
}
std::set<std::string> to_set(const StringSelectTableOption& table){
    std::vector<std::string> slugs = table.all_slugs();
    return std::set<std::string>(slugs.begin(), slugs.end());
}

}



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
    , SPECIES(
        "<b>Wanted " + STRING_POKEMON + ":</b><br>"
        "Only take raids of these " + STRING_POKEMON + ". Leave the table empty to take all of them. "
        "All forms of a " + STRING_POKEMON + " count. "
        "The program compares the silhouette. If it doesn't recognize it, it skips the raid.<br>"
        "IVs are not visible before the catch, and resetting the game gives the same raid again. "
        "The program \"Box Sorter\" can sort what you caught by the number of \"Best\" IVs.",
        STRING_POKEMON, SILHOUETTE_SPECIES_DATABASE(), "ditto",
        LockMode::UNLOCK_WHILE_RUNNING
    )
    , TERA_TYPES(
        "<b>Wanted Tera Types:</b><br>"
        "Only take raids of these Tera Types. Leave the table empty to take all of them.",
        "Tera Type", TERA_TYPE_DATABASE(), "Normal",
        LockMode::UNLOCK_WHILE_RUNNING
    )
{
    PA_ADD_OPTION(EVENT_CHECK_MODE);
    PA_ADD_OPTION(MIN_STARS);
    PA_ADD_OPTION(MAX_STARS);
    if (enable_herb_filter){
        PA_ADD_OPTION(SKIP_NON_HERBA);
    }
    PA_ADD_OPTION(SPECIES);
    PA_ADD_OPTION(TERA_TYPES);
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
    if (SKIP_NON_HERBA && !can_find_wanted_herba_raid(MIN_STARS, MAX_STARS, to_set(SPECIES))){
        return
            "None of the \"Wanted " + STRING_POKEMON + "\" can reward all types of Herba Mystica in a raid with these stars. "
            "Change that table, or turn off \"Skip Non-Herba Raids\".";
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
    const std::set<std::string> wanted_species = to_set(SPECIES);
    const std::set<std::string> wanted_types = to_set(TERA_TYPES);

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

    //  AIPlaysAll: a silhouette or a type that was not read is not what the user
    //  is looking for. Skipping it costs one more raid, but taking it would be
    //  a battle and maybe a ball for something else.
    if (!is_wanted_tera_type(data.tera_type, wanted_types)){
        stream.log(
            data.tera_type.empty()
                ? "Unable to read the Tera Type, which is needed for \"Wanted Tera Types\". Skipping..."
                : "Raid is not one of the wanted Tera Types. Skipping...",
            data.tera_type.empty() ? COLOR_RED : COLOR_ORANGE
        );
        close_raid(info, stream, context);
        return FilterResult::FAILED;
    }
    const std::set<std::string> species = wanted_silhouettes(data.species, wanted_species);
    if (!wanted_species.empty() && species.empty()){
        stream.log(
            data.species.empty()
                ? "Unable to recognize the silhouette, which is needed for \"Wanted " + STRING_POKEMON + "\". Skipping..."
                : "Raid is not one of the wanted " + STRING_POKEMON + ". Skipping...",
            data.species.empty() ? COLOR_RED : COLOR_ORANGE
        );
        close_raid(info, stream, context);
        return FilterResult::FAILED;
    }

    if (!check_herba(data.stars, species)){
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
bool TeraRollFilter::check_herba(uint8_t stars, const std::set<std::string>& species) const{
    return !SKIP_NON_HERBA || raid_can_have_all_herbas(stars, species);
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



std::string species_of_silhouette(const std::string& slug){
    const std::map<std::string, size_t>& species = Pokemon::SLUGS_TO_NATIONAL_DEX();
    std::string ret = slug;
    while (!species.contains(ret)){
        size_t pos = ret.rfind('-');
        if (pos == std::string::npos){
            return slug;
        }
        ret.resize(pos);
    }
    return ret;
}
std::set<std::string> wanted_silhouettes(
    const std::set<std::string>& pokemon_slugs,
    const std::set<std::string>& wanted
){
    if (wanted.empty()){
        return pokemon_slugs;
    }
    std::set<std::string> ret;
    for (const std::string& slug : pokemon_slugs){
        const std::string species = species_of_silhouette(slug);
        for (const std::string& item : wanted){
            if (item == slug || item == species || (slug == species && species_of_silhouette(item) == species)){
                ret.insert(slug);
                break;
            }
        }
    }
    return ret;
}
bool is_wanted_tera_type(const std::string& tera_type, const std::set<std::string>& wanted){
    return wanted.empty() || wanted.contains(tera_type);
}
bool can_find_wanted_herba_raid(uint8_t min_stars, uint8_t max_stars, const std::set<std::string>& wanted){
    for (uint8_t stars : {(uint8_t)5, (uint8_t)6}){
        if (stars < min_stars || stars > max_stars){
            continue;
        }
        const std::set<std::string>& herba_raids = stars == 5 ? HERBA_RAIDS_5STAR() : HERBA_RAIDS_6STAR();
        if (!wanted_silhouettes(herba_raids, wanted).empty()){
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

//  AIPlaysAll: every species and type of the tables can be read from a raid.
class Test_TeraWantedNames : public UnitTest{
public:
    Test_TeraWantedNames()
        : UnitTest("PokemonSV::TeraRollFilter - every choice can match a raid")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::map<std::string, std::string> forms;   //  Species -> one of its silhouettes
        for (const auto& item : ALL_POKEMON_SILHOUETTES()){
            const std::string species = species_of_silhouette(item.first);
            if (!Pokemon::SLUGS_TO_NATIONAL_DEX().contains(species)){
                return "A silhouette of an unknown species: " + item.first;
            }
            forms[species] = item.first;
        }
        const StringSelectDatabase& species = *SILHOUETTE_SPECIES_DATABASE();
        if (species.size() < 1000){
            return "Only " + std::to_string(species.size()) + " species to choose from.";
        }
        for (const StringSelectEntry& entry : species.case_list()){
            auto iter = forms.find(entry.slug);
            if (iter == forms.end()){
                return "No silhouette of: " + entry.slug;
            }
            if (wanted_silhouettes({iter->second}, {entry.slug}).size() != 1){
                return "The silhouette \"" + iter->second + "\" doesn't match: " + entry.slug;
            }
        }
        for (const char* slug : {"ditto", "mimikyu", "basculegion", "palafin", "tauros", "porygon-z", "mr-mime"}){
            if (species.search_index_by_slug(slug) == SIZE_MAX){
                return std::string("Not in the list: ") + slug;
            }
        }
        const StringSelectDatabase& types = *TERA_TYPE_DATABASE();
        if (types.size() != NUM_TERA_TYPE || types.search_index_by_slug("Normal") == SIZE_MAX){
            return "The list of Tera Types is wrong.";
        }
        return true;
    }
};

class Test_TeraWantedSpecies : public UnitTest{
public:
    Test_TeraWantedSpecies(
        const std::string& name,
        std::set<std::string> slugs, std::set<std::string> wanted,
        std::set<std::string> expected
    )
        : UnitTest("PokemonSV::TeraRollFilter - wanted species: " + name)
        , m_slugs(std::move(slugs))
        , m_wanted(std::move(wanted))
        , m_expected(std::move(expected))
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::set<std::string> actual = wanted_silhouettes(m_slugs, m_wanted);
        if (actual != m_expected){
            return "Expected " + set_to_str(m_expected) + ", got " + set_to_str(actual);
        }
        return true;
    }

private:
    const std::set<std::string> m_slugs;
    const std::set<std::string> m_wanted;
    const std::set<std::string> m_expected;
};

class Test_TeraFilterOptions : public UnitTest{
public:
    Test_TeraFilterOptions()
        : UnitTest("PokemonSV::TeraRollFilter - options")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        if (!is_wanted_tera_type("Fire", {}) || !is_wanted_tera_type("", {})){
            return "No wanted types should be every type.";
        }
        if (!is_wanted_tera_type("Fire", {"Fire", "Water"}) || is_wanted_tera_type("Bug", {"Fire", "Water"})){
            return "Wrong type.";
        }
        if (is_wanted_tera_type("", {"Fire"})){
            return "A type that was not read should not pass.";
        }

        TeraRollFilter filter(7, true);
        std::string error = filter.check_validity();
        if (!error.empty()){
            return "The defaults are refused: " + error;
        }
        if (!to_set(filter.SPECIES).empty() || !to_set(filter.TERA_TYPES).empty()){
            return "The tables should be empty by default.";
        }
        filter.SPECIES.append_row(filter.SPECIES.make_row());
        filter.TERA_TYPES.append_row(filter.TERA_TYPES.make_row());
        if (to_set(filter.SPECIES) != std::set<std::string>{"ditto"} || to_set(filter.TERA_TYPES) != std::set<std::string>{"Normal"}){
            return "A new row has the wrong value.";
        }
        if (!filter.check_validity().empty()){
            return "Raids of Ditto are possible.";
        }
        filter.SKIP_NON_HERBA = true;
        if (filter.check_validity().empty()){
            return "Raids of Ditto never have all herbs.";
        }

        //  From the settings and back.
        TeraRollFilter copy(7, true);
        copy.load_json(filter.to_json());
        if (to_set(copy.SPECIES) != std::set<std::string>{"ditto"} || to_set(copy.TERA_TYPES) != std::set<std::string>{"Normal"}){
            return "The tables were not saved.";
        }

        if (!can_find_wanted_herba_raid(1, 5, {}) || can_find_wanted_herba_raid(1, 4, {})){
            return "Herba raids of all species are wrong.";
        }
        if (!can_find_wanted_herba_raid(1, 5, {"basculegion", "ditto"})){
            return "Basculegion can have all herbs.";
        }
        if (can_find_wanted_herba_raid(1, 5, {"vaporeon"}) || !can_find_wanted_herba_raid(1, 6, {"vaporeon"})){
            return "Vaporeon has all herbs only in raids with 6 stars.";
        }
        return true;
    }
};

}

void add_tests_TeraRollFilter(UnitTestDatabase& database){
    database.add<Test_TeraWantedNames>();
    database.add<Test_TeraFilterOptions>();
    using Slugs = std::set<std::string>;
    database.add<Test_TeraWantedSpecies>("empty list", Slugs{"applin", "pineco"}, Slugs{}, Slugs{"applin", "pineco"});
    database.add<Test_TeraWantedSpecies>("one of two", Slugs{"applin", "pineco"}, Slugs{"pineco", "ditto"}, Slugs{"pineco"});
    database.add<Test_TeraWantedSpecies>("none", Slugs{"applin", "pineco"}, Slugs{"ditto"}, Slugs{});
    database.add<Test_TeraWantedSpecies>("not read", Slugs{}, Slugs{"ditto"}, Slugs{});
    database.add<Test_TeraWantedSpecies>("form on screen", Slugs{"basculegion-male", "arcanine-hisuian"}, Slugs{"basculegion"}, Slugs{"basculegion-male"});
    database.add<Test_TeraWantedSpecies>("form in list", Slugs{"dudunsparce"}, Slugs{"dudunsparce-three-segment"}, Slugs{"dudunsparce"});
    database.add<Test_TeraWantedSpecies>("same form", Slugs{"wooper-paldean"}, Slugs{"wooper-paldean"}, Slugs{"wooper-paldean"});
    database.add<Test_TeraWantedSpecies>("other form", Slugs{"tauros-paldean-aqua-breed"}, Slugs{"tauros-paldean-blaze-breed"}, Slugs{});
    database.add<Test_TeraWantedSpecies>("name with a dash", Slugs{"porygon-z"}, Slugs{"porygon"}, Slugs{});
    database.add<Test_TeraWantedSpecies>("start of a name", Slugs{"mewtwo"}, Slugs{"mew"}, Slugs{});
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

/*  Tera Roll Filter
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_PokemonSV_TeraRollFilter_H
#define PokemonAutomation_PokemonSV_TeraRollFilter_H

#include <set>
#include "Common/Cpp/Options/GroupOption.h"
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "CommonTools/Options/StringSelectTableOption.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"

namespace PokemonAutomation{
    class Logger;
    class ImageViewRGB32;
    struct ProgramInfo;
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonSV{

class TeraCardReader;


struct TeraRaidData{

#if 0
    enum class EventType{
        UNKNOWN,
        NORMAL,
        EVENT,
    };
    EventType event_type = EventType::UNKNOWN;
#endif

    uint8_t stars = 0;
    std::string tera_type;
    std::set<std::string> species;
};



class TeraRollFilter : public GroupOption{
public:
    TeraRollFilter(uint8_t default_max_stars, bool enable_herb_filter);

    virtual std::string check_validity() const override;

    enum class FilterResult{
        NO_RAID,
        FAILED,
        PASSED,
    };

    FilterResult run_filter(
        const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
        TeraRaidData& data
    ) const;


private:
    void read_card(
        const ProgramInfo& info, VideoStream& stream, const ImageViewRGB32& screen,
        TeraCardReader& reader, TeraRaidData& data
    ) const;
    bool check_herba(uint8_t stars, const std::set<std::string>& species) const;

public:
    enum class EventCheckMode{
        CHECK_ALL,
        CHECK_ONLY_EVENT,
        CHECK_ONLY_NONEVENT,
    };
    EnumDropdownOption<EventCheckMode> EVENT_CHECK_MODE;

    SimpleIntegerOption<uint8_t> MIN_STARS;
    SimpleIntegerOption<uint8_t> MAX_STARS;

    BooleanCheckBoxOption SKIP_NON_HERBA;

    //  AIPlaysAll: an empty table is every species or every type.
    StringSelectTableOption SPECIES;
    StringSelectTableOption TERA_TYPES;
};


//  AIPlaysAll: true if a raid of this many stars can drop all types of Herba
//  Mystica. "pokemon_slugs" are the species that the raid's silhouette fits.
//  False if the species was not read.
bool raid_can_have_all_herbas(uint8_t stars, const std::set<std::string>& pokemon_slugs);

//  AIPlaysAll: the species that has this form. "basculegion-male" -> "basculegion".
//  Returns the slug itself if there is no such species.
std::string species_of_silhouette(const std::string& slug);

//  AIPlaysAll: the slugs of the silhouette that the user is looking for. A species
//  in "wanted" stands for all of its forms, a form only for itself and for a
//  silhouette that doesn't tell the form. If "wanted" is empty, it's all of them.
std::set<std::string> wanted_silhouettes(
    const std::set<std::string>& pokemon_slugs,
    const std::set<std::string>& wanted
);

//  AIPlaysAll: false if there are types in "wanted" and this isn't one of them.
//  "tera_type" is empty if it was not read.
bool is_wanted_tera_type(const std::string& tera_type, const std::set<std::string>& wanted);

//  AIPlaysAll: false if "Skip Non-Herba Raids" would skip every raid of the
//  wanted species.
bool can_find_wanted_herba_raid(uint8_t min_stars, uint8_t max_stars, const std::set<std::string>& wanted);

void add_tests_TeraRollFilter(UnitTestDatabase& database);



}
}
}
#endif

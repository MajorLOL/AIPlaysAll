/*  Raid Ban List
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <map>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Images/ImageFilter.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "CommonTools/OCR/OCR_StringNormalization.h"
#include "CommonTools/OCR/OCR_TextMatcher.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "VideoGames/PokemonSwSh/PokemonSwSh_CheckUnitTest.h"
#include "PokemonSwSh_RaidBanList.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


RaidBanRow::RaidBanRow(EditableTableOption& parent_table)
    : EditableTableRow(parent_table)
    , enabled(LockMode::UNLOCK_WHILE_RUNNING, true)
    , language(
        Pokemon::PokemonNameReader::instance().languages(),
        LockMode::UNLOCK_WHILE_RUNNING
    )
    , name(false, LockMode::UNLOCK_WHILE_RUNNING, "", "Trainer name")
    , notes(false, LockMode::UNLOCK_WHILE_RUNNING, "", "")
{
    PA_ADD_OPTION(enabled);
    PA_ADD_OPTION(language);
    PA_ADD_OPTION(name);
    PA_ADD_OPTION(notes);
}
std::unique_ptr<EditableTableRow> RaidBanRow::clone() const{
    std::unique_ptr<RaidBanRow> ret(new RaidBanRow(parent()));
    ret->enabled = enabled.current_value();
    ret->language.set(language);
    ret->name.set(name);
    ret->notes.set(notes);
    return ret;
}

RaidBanList::RaidBanList()
    : EditableTableOption_t<RaidBanRow>(
        "<b>Ban List (experimental):</b><br>"
        "Trainers you do not want in your raids. When one of them is in the lobby, the program closes the game "
        "and hosts again. The other players in that lobby have to join again too.<br>"
        "The names are read from the screen, so this needs a capture card. Another player with the same name, or "
        "nearly the same name, is refused as well. Choose the language that the name is written in. "
        "Empty: nobody is refused.",
        LockMode::UNLOCK_WHILE_RUNNING
    )
{}
std::vector<std::string> RaidBanList::make_header() const{
    return std::vector<std::string>{
        "Enabled",
        "Language",
        "Trainer Name",
        "Notes",
    };
}
std::vector<RaidBanEntry> RaidBanList::entries() const{
    std::vector<RaidBanEntry> ret;
    size_t line = 0;
    for (const std::unique_ptr<RaidBanRow>& row : copy_snapshot()){
        line++;
        RaidBanEntry entry;
        entry.line = line;
        entry.enabled = row->enabled;
        entry.language = row->language;
        entry.name = row->name;
        if (entry.enabled && !OCR::normalize_utf32(entry.name).empty()){
            ret.emplace_back(std::move(entry));
        }
    }
    return ret;
}
void RaidBanList::check_setup(VideoStream& stream) const{
    if (!entries().empty() && !stream.video().snapshot()){
        throw UserSetupError(
            stream.logger(),
            "The ban list needs a capture card: the names are read from the screen. Empty the list to host without one."
        );
    }
}



bool raider_name_matches(const std::string& read, const std::string& banned){
    const std::u32string read32 = OCR::normalize_utf32(read);
    const std::u32string banned32 = OCR::normalize_utf32(banned);
    if (read32.empty() || banned32.empty()){
        return false;
    }
    return OCR::levenshtein_distance(read32, banned32) <= banned32.size() / 4;
}

ImageFloatBox raider_name_box(size_t player){
    //  Between the icon of the trainer and the sprite of the Pokemon.
    return ImageFloatBox(0.665, 0.340 + 0.0775 * (double)player, 0.150, 0.056);
}

ImageRGB32 filter_raider_name(const ImageViewRGB32& name_box){
    //  Most of the box is the background. The letters are dark on a light row. A row
    //  that is dark has light letters.
    const FloatPixel average = image_average(name_box);
    const double background = (average.r + average.g + average.b) / 3;
    if (background >= 128){
        const uint32_t limit = (uint32_t)std::clamp(background * 0.65, 0., 255.);
        return to_blackwhite_rgb32_range(
            name_box, true,
            0xff000000, 0xff000000 | (limit << 16) | (limit << 8) | limit
        );
    }
    const uint32_t limit = (uint32_t)std::clamp(background + (255 - background) * 0.45, 0., 255.);
    return to_blackwhite_rgb32_range(
        name_box, true,
        0xff000000 | (limit << 16) | (limit << 8) | limit, 0xffffffff
    );
}

size_t find_banned_raider(
    Logger& logger,
    const ImageViewRGB32& screen, const RaidLobbyState& state,
    const std::vector<RaidBanEntry>& bans
){
    if (!screen || !state.valid || bans.empty()){
        return 0;
    }
    const RaidLobbySlot players[] = {state.player1, state.player2, state.player3};
    for (size_t player = 1; player <= 3; player++){
        if (players[player - 1] == RaidLobbySlot::EMPTY){
            continue;
        }
        const ImageRGB32 image = filter_raider_name(extract_box_reference(screen, raider_name_box(player)));
        std::map<Language, std::string> names;
        for (const RaidBanEntry& entry : bans){
            auto iter = names.find(entry.language);
            if (iter == names.end()){
                iter = names.emplace(entry.language, OCR::ocr_read(entry.language, image)).first;
            }
            if (raider_name_matches(iter->second, entry.name)){
                logger.log(
                    "Player " + std::to_string(player + 1) + " in the lobby has the name of line " +
                    std::to_string(entry.line) + " of the ban list.",
                    COLOR_RED
                );
                return player;
            }
        }
    }
    return 0;
}

bool banned_raider_in_lobby(
    VideoStream& stream, ProControllerContext& context,
    const ImageViewRGB32& screen, const RaidLobbyState& state,
    const RaidBanList& ban_list
){
    const std::vector<RaidBanEntry> bans = ban_list.entries();
    const size_t player = find_banned_raider(stream.logger(), screen, state, bans);
    if (player == 0){
        return false;
    }
    context.wait_for(std::chrono::milliseconds(500));
    return find_banned_raider(stream.logger(), stream.video().snapshot(), state, bans) == player;
}



namespace{


UnitTestResult test_raider_names(Logger& logger, CancellableScope& scope){
    struct Case{
        const char* read;
        const char* banned;
        bool expected;
    };
    const Case CASES[] = {
        //  The same name, as text recognition gives it.
        {"Marianne", "Marianne", true},
        {" marianne\n", "Marianne", true},
        {"Marlanne", "Marianne", true},
        {"Mar1anme", "Marianne", true},
        {"M a r i a n n e", "Marianne", true},
        //  Accents and signs do not matter.
        {"Zoe", "Zo\xc3\xab", true},
        {"xX_Raid_Xx", "xXRaidXx", true},
        //  Others.
        {"Mark", "Marianne", false},
        {"Mariette", "Marianne", false},
        {"Mariannedore", "Marianne", false},
        {"", "Marianne", false},
        {"Marianne", "", false},
        {"\n", " ", false},
        //  A short name must be the same.
        {"Ash", "Ash", true},
        {"Ask", "Ash", false},
        {"As", "Ash", false},
        {"Dawn", "Down", true},
        {"Dave", "Down", false},
        //  Kanji and kana.
        {"\xe3\x82\xb5\xe3\x83\x88\xe3\x82\xb7", "\xe3\x82\xb5\xe3\x83\x88\xe3\x82\xb7", true},
        {"\xe3\x82\xb7\xe3\x82\xb2\xe3\x83\xab", "\xe3\x82\xb5\xe3\x83\x88\xe3\x82\xb7", false},
    };
    for (const Case& item : CASES){
        if (raider_name_matches(item.read, item.banned) != item.expected){
            return std::string("\"") + item.read + "\" against \"" + item.banned + "\"";
        }
    }
    return true;
}

UnitTestResult test_ban_table(Logger& logger, CancellableScope& scope){
    RaidBanList list;
    if (!list.entries().empty()){
        return std::string("a new list is not empty");
    }
    auto add = [&](bool enabled, const std::string& name){
        std::unique_ptr<EditableTableRow> row = list.make_row();
        static_cast<RaidBanRow&>(*row).enabled = enabled;
        static_cast<RaidBanRow&>(*row).name.set(name);
        list.insert_row(list.current_rows(), std::move(row));
    };
    add(true, "Marianne");
    add(false, "Rose");
    add(true, " ");
    add(true, "Leon");
    const std::vector<RaidBanEntry> entries = list.entries();
    if (entries.size() != 2){
        return "entries: " + std::to_string(entries.size());
    }
    if (entries[0].line != 1 || entries[0].name != "Marianne" || entries[1].line != 4 || entries[1].name != "Leon"){
        return std::string("wrong entries");
    }

    //  An empty lobby, and a picture of nothing: nobody is refused.
    ImageRGB32 blank(1280, 720);
    blank.fill(0xffc0c8d0);
    RaidLobbyState state;
    if (find_banned_raider(logger, blank, state, entries) != 0){
        return std::string("a lobby that was not read");
    }
    state.valid = true;
    state.player0 = RaidLobbySlot::NOT_READY;
    if (find_banned_raider(logger, blank, state, entries) != 0){
        return std::string("an empty lobby");
    }
    return true;
}

UnitTestResult test_name_filter(Logger& logger, CancellableScope& scope){
    //  Stripes like letters, dark on light and light on dark: black on white after it.
    struct Case{
        uint32_t background;
        uint32_t letter;
    };
    const Case CASES[] = {
        {0xffc8ccd6, 0xff303236},
        {0xffb0b8cc, 0xff505058},
        {0xffffffff, 0xff000000},
        {0xff181818, 0xfff0f0f0},
        {0xff303236, 0xffc8ccd6},
    };
    for (const Case& item : CASES){
        ImageRGB32 image(180, 40);
        image.fill(item.background);
        for (size_t y = 10; y < 30; y++){
            for (size_t x = 10; x < 80; x++){
                if (x % 7 < 2){
                    image.pixel(x, y) = item.letter;
                }
            }
        }
        const ImageRGB32 filtered = filter_raider_name(image);
        for (size_t y = 0; y < 40; y++){
            for (size_t x = 0; x < 180; x++){
                const bool letter = image.pixel(x, y) == item.letter;
                if (filtered.pixel(x, y) != (letter ? 0xff000000 : 0xffffffff)){
                    return "a pixel at " + std::to_string(x) + ", " + std::to_string(y);
                }
            }
        }
    }
    return true;
}


}


void add_tests_RaidBanList(UnitTestDatabase& database){
    database.add<CheckUnitTest>("PokemonSwSh::RaidBanList - names", test_raider_names);
    database.add<CheckUnitTest>("PokemonSwSh::RaidBanList - table", test_ban_table);
    database.add<CheckUnitTest>("PokemonSwSh::RaidBanList - filter", test_name_filter);
}


}
}
}

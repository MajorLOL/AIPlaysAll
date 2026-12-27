/*  Raid Ban List
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A list of the host's own with the names of trainers that are not welcome in
 *  the raids of the auto-host programs. The names of the players who joined are
 *  read from the raid lobby. There is no list on the internet, and nothing of
 *  this list leaves the computer.
 *
 *  The players of a raid lobby are 4 rows: the check mark (RaidLobbyReader), the
 *  icon and the name of the trainer, the sprite (RaidLobbyReader) and the name of
 *  the Pokemon. The host is the first row.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_RaidBanList_H
#define PokemonAutomation_PokemonSwSh_RaidBanList_H

#include <string>
#include <vector>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/Options/EditableTableOption.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "VideoGames/PokemonSwSh/Inference/Dens/PokemonSwSh_RaidLobbyReader.h"

namespace PokemonAutomation{
    class Logger;
    class ImageRGB32;
    class ImageViewRGB32;
    class VideoStream;
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonSwSh{


struct RaidBanEntry{
    size_t line = 0;        //  In the table, from 1.
    bool enabled = false;
    Language language = Language::None;
    std::string name;
};


class RaidBanRow : public EditableTableRow{
public:
    RaidBanRow(EditableTableOption& parent_table);
    virtual std::unique_ptr<EditableTableRow> clone() const override;

public:
    BooleanCheckBoxCell enabled;
    OCR::LanguageOCRCell language;
    StringCell name;
    StringCell notes;
};
class RaidBanList : public EditableTableOption_t<RaidBanRow>{
public:
    RaidBanList();

    virtual std::vector<std::string> make_header() const override;

    //  The lines that are turned on and have a name.
    std::vector<RaidBanEntry> entries() const;

    //  Stops the program with an error if there are names in the list, but there is
    //  no video to read the lobby from.
    void check_setup(VideoStream& stream) const;
};



//  The name that was read is the one of the list. One letter in four may be read
//  wrong. (Names of 1 to 3 letters must be the same.)
bool raider_name_matches(const std::string& read, const std::string& banned);

//  Where the lobby has the name of player 0 (the host) to 3.
ImageFloatBox raider_name_box(size_t player);

//  The picture of a name as black letters on white.
ImageRGB32 filter_raider_name(const ImageViewRGB32& name_box);

//  A player who joined and is on the list: 1 to 3. (0: nobody)
//  The log gets the line of the list, but not the names of the players.
size_t find_banned_raider(
    Logger& logger,
    const ImageViewRGB32& screen, const RaidLobbyState& state,
    const std::vector<RaidBanEntry>& bans
);

//  The same, but only if a second picture says the same.
bool banned_raider_in_lobby(
    VideoStream& stream, ProControllerContext& context,
    const ImageViewRGB32& screen, const RaidLobbyState& state,
    const RaidBanList& ban_list
);


void add_tests_RaidBanList(UnitTestDatabase& database);


}
}
}
#endif

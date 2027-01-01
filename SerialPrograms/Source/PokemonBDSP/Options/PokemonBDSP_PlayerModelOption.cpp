/*  Player Model Select
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <string>
#include <utility>
#include <vector>
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "PokemonBDSP_PlayerModelOption.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


namespace{

struct PlayerModelIcons{
    std::vector<ImageRGB32> icons;
    std::shared_ptr<const StringSelectDatabase> database;

    PlayerModelIcons(){
        icons.reserve(BDSP_PLAYER_MODEL_COUNT);
        StringSelectDatabase entries;
        for (uint8_t model = 1; model <= BDSP_PLAYER_MODEL_COUNT; model++){
            std::string number = std::to_string(model);
            icons.emplace_back(
                RESOURCE_PATH() + "PokemonBDSP/Rng/ModelIcons/Model-" + number + ".png"
            );
            entries.add_entry(StringSelectEntry(
                "model-" + number, "Model " + number, icons.back()
            ));
        }
        database = std::make_shared<const StringSelectDatabase>(std::move(entries));
    }
};
const PlayerModelIcons& PLAYER_MODEL_ICONS(){
    static PlayerModelIcons icons;
    return icons;
}
}


PlayerModelOption::PlayerModelOption()
    : PlayerModelOption(
        "<b>Character model:</b><br>The appearance chosen for the player character. "
        "Each one is watched through a different eye template."
    )
{}
PlayerModelOption::PlayerModelOption(std::string label)
    : StringSelectOption(
        std::move(label),
        PLAYER_MODEL_ICONS().database,
        LockMode::LOCK_WHILE_RUNNING,
        "model-1"
    )
{}


}
}
}

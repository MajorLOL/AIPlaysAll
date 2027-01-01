/*  AIPlaysAll: the capture cards of the test images
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "AIPlaysAll_TestImageColors.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


const std::map<std::string, std::string>& more_test_image_labels(){
    //  dayfine's captures. Pokemon Automation measured "Mac-Mirabox" for each of
    //  the 22 images that dayfine added to its repository (FRLG and BDSP), and
    //  the colors of the menus and the black of these fit it best too.
    static const std::string DAYFINE = "Mac-Mirabox";
    //  The Elgato HD60 X that the FRLG pictures in TesterPictures come from.
    static const std::string HD60X = "Win-Elgato";
    static const std::map<std::string, std::string> LABELS{
        {"NintendoSwitch/HomeTileReader",           DAYFINE},
        {"NintendoSwitch/SystemKeyboardDetector",   DAYFINE},
        {"PokemonBDSP/AutoStory",                   DAYFINE},
        {"PokemonBDSP/MenuDetector/FrenchCursorOnMap_True.png", DAYFINE},
        {"PokemonFRLG/BattleTextBoxDetector",       DAYFINE},
        {"PokemonFRLG/ItemListReader",              DAYFINE},
        {"PokemonFRLG/OptionMenuReader",            DAYFINE},
        {"PokemonFRLG/PartyMemberMenuReader",       DAYFINE},
        {"PokemonFRLG/PcScreenReader",              DAYFINE},
        {"PokemonFRLG/PokemonCenterFloorReader",    DAYFINE},
        {"PokemonFRLG/SaveCardReader",              DAYFINE},
        {"PokemonFRLG/SummaryMovesReader",          DAYFINE},
        {"PokemonFRLG/TeachScreenReader",           DAYFINE},
        {"PokemonLZA/AutoStoryConfirmChoices",      DAYFINE},
        {"PokemonLZA/AutoStoryDetectors",           DAYFINE},
        {"PokemonLZA/AutoStoryDialogChoices",       DAYFINE},
        {"PokemonLZA/AutoStoryNewGame",             DAYFINE},
        {"PokemonLZA/AutoStoryScreenEvents",        DAYFINE},
        {"PokemonLZA/AutoStoryStarts",              DAYFINE},
        {"PokemonLZA/PartyBarDetector",             DAYFINE},
        {"PokemonSwSh/AutoStoryScreens",            DAYFINE},
        {"TesterPictures/save-question-oaks-lab.jpg",       HD60X},
        {"TesterPictures/save-question-pewter-center.jpg",  HD60X},
    };
    return LABELS;
}



}
}

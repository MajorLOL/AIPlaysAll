/*  AIPlaysAll AI Plays: what the program's own readers see
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <vector>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "PokemonBDSP/Inference/Battles/PokemonBDSP_BattleMenuDetector.h"
#include "PokemonBDSP/Inference/PokemonBDSP_DexListDetector.h"
#include "PokemonBDSP/Inference/PokemonBDSP_DialogDetector.h"
#include "PokemonBDSP/Inference/PokemonBDSP_ItemWheelDetector.h"
#include "PokemonBDSP/Inference/PokemonBDSP_MenuDetector.h"
#include "Tests/TestUtils.h"    //  DummyVideoOverlay
#include "VideoGames/PokemonLA/Inference/Battles/PokemonLA_BattleMenuDetector.h"
#include "VideoGames/PokemonLA/Inference/Battles/PokemonLA_BattlePokemonSwitchDetector.h"
#include "VideoGames/PokemonLA/Inference/Battles/PokemonLA_TransparentDialogueDetector.h"
#include "VideoGames/PokemonLA/Inference/PokemonLA_BlackOutDetector.h"
#include "VideoGames/PokemonLA/Inference/PokemonLA_DialogDetector.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_DialogDetector.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_MainMenuDetector.h"
#include "VideoGames/PokemonSV/Inference/Battles/PokemonSV_NormalBattleMenus.h"
#include "VideoGames/PokemonSV/Inference/Dialogs/PokemonSV_DialogDetector.h"
#include "VideoGames/PokemonSV/Inference/Map/PokemonSV_MapDetector.h"
#include "VideoGames/PokemonSV/Inference/Map/PokemonSV_MapMenuDetector.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_OverworldDetector.h"
#include "VideoGames/PokemonSV/Inference/Picnics/PokemonSV_PicnicDetector.h"
#include "VideoGames/PokemonSV/Inference/PokemonSV_MainMenuDetector.h"
#include "VideoGames/PokemonSV/Inference/PokemonSV_TutorialDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_MainMenuDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_YCommDetector.h"
#include "VideoGames/PokemonSwSh/Programs/AutoStory/PokemonSwSh_AutoStoryScreens.h"
#include "ClaudePlays_BrilliantDiamond.h"
#include "ClaudePlays_LegendsArceus.h"
#include "ClaudePlays_LegendsZA.h"
#include "ClaudePlays_RubySapphireEmerald.h"
#include "ClaudePlays_Sees.h"
#include "ClaudePlays_SwordShield.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


//  In all of these the detectors are made for each picture (they keep state
//  from the last one they looked at) and get no overlay: nothing is drawn on
//  the video. All the readers of a game together take some 2 ms a picture.
//
//  Readers that are left out because they also answer on other screens of the
//  stored pictures: the main menu and the swap menu of Scarlet and Violet (on
//  the lists of the sandwiches and the item printer), the map of Legends:
//  Arceus (on a Pokemon's status).
namespace{


using Seen = std::vector<std::string>;

Seen sword_shield_sees(const ImageViewRGB32& frame){
    using namespace NintendoSwitch::PokemonSwSh;
    Seen found;
    const StoryScreen screen = read_story_screen(frame);
    if (screen.main_menu){
        found.emplace_back("the X menu");
    }
    if (screen.options){
        found.emplace_back("the Options");
    }
    if (screen.save == StorySaveScreen::PROMPT){
        found.emplace_back("the question whether to save");
    }
    if (screen.save == StorySaveScreen::SAVING_OR_DONE){
        found.emplace_back("the save screen, saving or saved");
    }
    if (PartyMenuDetector().detect(frame)){
        found.emplace_back("the party");
    }
    if (BoxMenuDetector().detect(frame)){
        found.emplace_back("the boxes");
    }
    if (YCommMenuDetector(true).detect(frame)){
        found.emplace_back("the Y-Comm");
    }
    if (screen.battle_slot){
        found.emplace_back("the battle menu");
    }
    const StoryNewGameScreen new_game = read_new_game_screen(frame);
    if (new_game.language || new_game.look || new_game.confirm_yes){
        found.emplace_back("a question of a new game");
    }else if (screen.dialog == StoryDialog::WHITE && !screen.y_comm){
        //  (White ground at the bottom looks the same. The Y-Comm icon is gone
        //  while somebody speaks.)
        found.emplace_back("a white dialog box");
    }
    if (screen.dialog == StoryDialog::BLACK){
        found.emplace_back("a dark dialog box");
    }
    if (screen.y_comm){
        found.emplace_back("the Y-Comm icon, so the player can walk");
    }
    return found;
}

Seen brilliant_diamond_shining_pearl_sees(const ImageViewRGB32& frame){
    using namespace NintendoSwitch::PokemonBDSP;
    Seen found;
    if (MenuDetector().detect(frame)){
        found.emplace_back("the X menu");
    }
    if (DexListDetector::list_open(frame)){
        found.emplace_back("the list of the Pokedex");
    }
    if (ItemWheelDetector::wheel_shown(frame)){
        found.emplace_back("the wheel of registered items");
    }
    //  (TRAINER: without the ball button, which only a wild battle has.)
    if (BattleMenuDetector(BattleType::TRAINER).detect(frame)){
        found.emplace_back("the battle menu");
    }
    if (ShortDialogDetector().detect(frame)){
        found.emplace_back("a dialog box");
    }
    return found;
}

//  The readers of Legends: Arceus log the buttons they find: not here.
class NoLogger final : public Logger{
public:
    using Logger::log;
    virtual void log(const std::string&, Color, LogLevel) override{}
};

Seen legends_arceus_sees(const ImageViewRGB32& frame){
    using namespace NintendoSwitch::PokemonLA;
    NoLogger logger;
    DummyVideoOverlay overlay;
    //  (The time is asked anew each time: a reader wants one after it was made.)
    if (BlackOutDetector(logger, overlay).process_frame(frame, current_time())){
        return {"the text after the player blacked out"};
    }
    Seen found;
    if (BattleMenuDetector(logger, overlay, true).process_frame(frame, current_time())){
        found.emplace_back("the battle menu");
    }
    if (BattlePokemonSwitchDetector(logger, overlay, true).process_frame(frame, current_time())){
        found.emplace_back("the choice of a Pokemon in a battle");
    }
    if (NormalDialogDetector(logger, overlay, true).process_frame(frame, current_time())){
        found.emplace_back("a light dialog box");
    }
    if (EventDialogDetector(logger, overlay, true).process_frame(frame, current_time())){
        found.emplace_back("a dark dialog box");
    }
    if (TransparentDialogueDetector(logger, overlay, true).process_frame(frame, current_time())){
        found.emplace_back("a transparent dialog box");
    }
    return found;
}

Seen scarlet_violet_sees(const ImageViewRGB32& frame){
    using namespace NintendoSwitch::PokemonSV;
    Seen found;
    if (MapFixedViewDetector().detect(frame) || MapRotatedViewDetector().detect(frame)){
        //  (The two small menus are told from the rest only on the map.)
        found.emplace_back(
            MapFlyMenuDetector(COLOR_RED).detect(frame) ? "the map, with the question whether to fly there" :
            MapDestinationMenuDetector(COLOR_RED).detect(frame) ? "the map, with the question whether to make this the destination" :
            "the map"
        );
    }
    if (PicnicDetector().detect(frame)){
        found.emplace_back("a picnic");
    }
    const bool moves = MoveSelectDetector(COLOR_RED).detect(frame);
    if (!moves && OverworldDetector().detect(frame)){
        //  (The moves are in the corner of the minimap, and some capture cards
        //  color them so that they look like it.)
        found.emplace_back("the minimap, so the player is out in the world");
    }
    if (moves){
        found.emplace_back(
            TerastallizingDetector(COLOR_RED).detect(frame)
                ? "the moves of a battle, with the Tera Orb ready"
                : "the moves of a battle"
        );
    }
    if (NormalBattleMenuDetector(COLOR_RED).detect(frame)){
        found.emplace_back("the battle menu");
    }
    if (TutorialDetector(COLOR_RED).detect(frame)){
        found.emplace_back("a page that explains something");
    }
    if (DialogBoxDetector().detect(frame)){
        found.emplace_back(PromptDialogDetector(COLOR_RED).detect(frame) ? "a dialog box with a question" : "a dialog box");
    }
    return found;
}


}


std::string seen_words(const std::vector<std::string>& found){
    std::string words;
    for (size_t c = 0; c < found.size(); c++){
        if (c != 0){
            words += c + 1 == found.size() ? " and " : ", ";
        }
        words += found[c];
    }
    return words;
}


bool game_has_readers(GameId game){
    switch (game){
    case GameId::SWORD_SHIELD:
    case GameId::BRILLIANT_DIAMOND_SHINING_PEARL:
    case GameId::LEGENDS_ARCEUS:
    case GameId::SCARLET_VIOLET:
    case GameId::LEGENDS_ZA:
    case GameId::RUBY_SAPPHIRE_EMERALD:
        return true;
    default:
        return false;
    }
}


LegendsZaFindings legends_za_findings(const ImageViewRGB32& frame){
    using namespace NintendoSwitch::PokemonLZA;
    LegendsZaFindings findings;
    {
        MainMenuDetector detector(COLOR_RED, nullptr);
        findings.main_menu = detector.detect(frame);
    }
    {
        FlatWhiteDialogDetector detector(COLOR_RED, nullptr);
        findings.white_dialog = detector.detect(frame);
    }
    {
        TransparentBattleDialogDetector detector(COLOR_RED, nullptr);
        findings.battle_dialog = detector.detect(frame);
    }
    {
        BlueDialogDetector detector(COLOR_RED, nullptr);
        findings.blue_dialog = detector.detect(frame);
    }
    return findings;
}

std::string legends_za_words(const LegendsZaFindings& findings){
    std::vector<std::string> found;
    if (findings.main_menu){
        found.emplace_back("the main menu");
    }
    if (findings.white_dialog){
        found.emplace_back("a white dialog box");
    }
    if (findings.battle_dialog){
        found.emplace_back("a transparent battle dialog box");
    }
    if (findings.blue_dialog){
        found.emplace_back("a blue message box");
    }
    return seen_words(found);
}


std::string game_sees(GameId game, const ImageViewRGB32& frame){
    try{
        switch (game){
        case GameId::SWORD_SHIELD:
            return seen_words(sword_shield_sees(frame));
        case GameId::BRILLIANT_DIAMOND_SHINING_PEARL:
            return seen_words(brilliant_diamond_shining_pearl_sees(frame));
        case GameId::LEGENDS_ARCEUS:
            return seen_words(legends_arceus_sees(frame));
        case GameId::SCARLET_VIOLET:
            return seen_words(scarlet_violet_sees(frame));
        case GameId::LEGENDS_ZA:
            return legends_za_words(legends_za_findings(frame));
        case GameId::RUBY_SAPPHIRE_EMERALD:
            return seen_words(RubySapphireEmerald::sees(frame));
        default:
            return std::string();
        }
    }catch (FileException&){
        //  A picture a detector compares with is not there: the detectors
        //  are a hint, and play does not stop for a hint.
        return std::string();
    }
}


bool game_asks_nothing(GameId game, const ImageViewRGB32& frame){
    try{
        switch (game){
        case GameId::SWORD_SHIELD:
            return SwordShield::asks_nothing(frame);
        case GameId::BRILLIANT_DIAMOND_SHINING_PEARL:
            return BrilliantDiamond::asks_nothing(frame);
        case GameId::LEGENDS_ARCEUS:
            return LegendsArceus::asks_nothing(frame);
        case GameId::SCARLET_VIOLET:{
            using namespace NintendoSwitch::PokemonSV;
            if (MoveSelectDetector(COLOR_RED).detect(frame) || NormalBattleMenuDetector(COLOR_RED).detect(frame)){
                return true;
            }
            if (AdvanceDialogDetector(COLOR_RED).detect(frame)){
                //  Somebody speaks, and A only goes on.
                return !PromptDialogDetector(COLOR_RED).detect(frame);
            }
            return
                OverworldDetector().detect(frame) ||
                MapFixedViewDetector().detect(frame) || MapRotatedViewDetector().detect(frame);
        }
        case GameId::LEGENDS_ZA:
            return LegendsZA::asks_nothing(frame);
        case GameId::RUBY_SAPPHIRE_EMERALD:
            return RubySapphireEmerald::asks_nothing(frame);
        default:
            return false;
        }
    }catch (FileException&){
        return false;
    }
}
bool game_shows_main_menu(GameId game, const ImageViewRGB32& frame){
    try{
        switch (game){
        case GameId::SWORD_SHIELD:
            return NintendoSwitch::PokemonSwSh::read_story_screen(frame).main_menu;
        case GameId::BRILLIANT_DIAMOND_SHINING_PEARL:
            return NintendoSwitch::PokemonBDSP::MenuDetector().detect(frame);
        case GameId::LEGENDS_ARCEUS:
            return LegendsArceus::shows_main_menu(frame);
        case GameId::SCARLET_VIOLET:
            return NintendoSwitch::PokemonSV::MainMenuDetector(COLOR_RED).detect(frame);
        case GameId::LEGENDS_ZA:
            return legends_za_findings(frame).main_menu;
        case GameId::RUBY_SAPPHIRE_EMERALD:
            return RubySapphireEmerald::shows_main_menu(frame);
        default:
            return false;
        }
    }catch (FileException&){
        return false;
    }
}


}
}
}

/*  AIPlaysAll: tester pictures, kept as tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <cstdlib>
#include <filesystem>
#include <format>
#include <memory>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "Tests/ImageUnitTest.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_BattleDialogs.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_DialogDetector.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_OptionMenuReader.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_BattleTextBoxDetector.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_SelectionArrowDetector.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryBattle.h"
#include <opencv2/imgproc.hpp>
#include "AIPlaysAll_PokemonGoGifts.h"
#include "AIPlaysAll_PokemonGoLock.h"
#include "AIPlaysAll_PokemonGoLoop.h"
#include "AIPlaysAll_PokemonGoMap.h"
#include "AIPlaysAll_PokemonGoPhone.h"
#include "AIPlaysAll_PokemonGoQuests.h"
#include "AIPlaysAll_PokemonGoThrow.h"
#include "AIPlaysAll_PokemonGoVision.h"
#include "AIPlaysAll_TesterPictures.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

namespace FRLG = NintendoSwitch::PokemonFRLG;
namespace GO = PokemonGo;


namespace{

std::string yes_no(bool value){
    return value ? "true" : "false";
}

//  A check that is a detector: true or false.
std::string compare_bool(const std::string& check, bool read, const JsonValue& expected){
    if (!expected.is_boolean()){
        return check + ": the expected value must be true or false.";
    }
    const bool want = expected.to_boolean_default();
    if (read == want){
        return std::string();
    }
    return check + ": expected " + yes_no(want) + ", read " + yes_no(read) + ".";
}

std::string check_option_menu(Logger& logger, const ImageViewRGB32& frame, const JsonValue& expected){
    const JsonObject* object = expected.to_object();
    if (object == nullptr || object->empty()){
        return "frlg_option_menu: the expected value must be an object with text_speed, battle_scene and/or battle_style.";
    }
    struct Item{
        const char* key;
        FRLG::OptionMenuItem item;
    };
    const Item ITEMS[] = {
        {"text_speed",      FRLG::OptionMenuItem::TEXT_SPEED},
        {"battle_scene",    FRLG::OptionMenuItem::BATTLE_SCENE},
        {"battle_style",    FRLG::OptionMenuItem::BATTLE_STYLE},
    };
    std::string out;
    size_t known = 0;
    for (const Item& item : ITEMS){
        const std::string* want = object->get_string(item.key);
        if (want == nullptr){
            continue;
        }
        known++;
        const std::string read = FRLG::read_option_value(logger, Language::English, frame, item.item);
        if (read != *want){
            out += std::format("frlg_option_menu: {} expected \"{}\", read \"{}\". ", item.key, *want, read);
        }
    }
    if (known != object->size()){
        out += "frlg_option_menu: only text_speed, battle_scene and battle_style can be checked. ";
    }
    return out;
}

std::string check_fight_moves(Logger& logger, const ImageViewRGB32& frame, const JsonValue& expected){
    const JsonArray* array = expected.to_array();
    if (array == nullptr || array->size() != 4){
        return "frlg_fight_moves: the expected value must be a list of 4 names (\"\" = none, \"*\" = not checked).";
    }
    std::string out;
    for (size_t slot = 0; slot < 4; slot++){
        const std::string* want = (*array)[slot].to_string();
        if (want == nullptr){
            return "frlg_fight_moves: the expected value must be a list of 4 names (\"\" = none, \"*\" = not checked).";
        }
        if (*want == "*"){
            continue;
        }
        const std::string read = FRLG::read_fight_menu_move(logger, frame, slot);
        if (read != *want){
            out += std::format("frlg_fight_moves: slot {} expected \"{}\", read \"{}\". ", slot + 1, *want, read);
        }
    }
    return out;
}

std::string check_bag_text(const ImageViewRGB32& frame, const JsonValue& expected){
    const JsonArray* array = expected.to_array();
    if (array == nullptr || array->size() == 0){
        return "frlg_bag_text: the expected value must be a list of words that are in the text.";
    }
    const std::string read = FRLG::read_story_bag_text(frame);
    std::string out;
    for (size_t i = 0; i < array->size(); i++){
        const std::string* want = (*array)[i].to_string();
        if (want == nullptr){
            return "frlg_bag_text: the expected value must be a list of words that are in the text.";
        }
        if (read.find(*want) == std::string::npos){
            out += std::format("frlg_bag_text: \"{}\" is not in \"{}\". ", *want, read);
        }
    }
    return out;
}

//  A picture of the phone as the Pokemon GO bot sees it: BGR, on its canvas
//  (Phone::canvas_of(), as AgentHost::screenshot() gives it to the readers).
cv::Mat go_canvas(const ImageViewRGB32& frame){
    //  ImageRGB32's pixels are 0xAARRGGBB: in memory B, G, R, A.
    const cv::Mat bgra((int)frame.height(), (int)frame.width(), CV_8UC4, (void*)frame.data(), frame.bytes_per_row());
    cv::Mat bgr;
    cv::cvtColor(bgra, bgr, cv::COLOR_BGRA2BGR);
    return GO::Phone::canvas_of(bgr);
}

//  The readers of the Pokemon GO bot that say yes or no about a picture.
bool go_check(const std::string& check, const cv::Mat& canvas, bool& known){
    known = true;
    if (check == "go_map")          return GO::Loop::map_visible(canvas);
    if (check == "go_encounter")    return GO::Throw::in_encounter(canvas);
    if (check == "go_dimmed")       return GO::Lock::is_dimmed(canvas);
    if (check == "go_stop_spun")    return GO::Map::ring_spun(canvas);
    if (check == "go_bag_full")     return GO::Map::bag_full(canvas);
    if (check == "go_gift_screen")  return GO::Gifts::is_gift_screen(canvas);
    if (check == "go_quest_gold")   return GO::Quests::quest_gold(canvas);
    if (check == "go_versus")       return GO::Vision::is_versus(canvas);
    if (check == "go_fight_hud")    return GO::Vision::hud_visible(canvas);
    known = false;
    return false;
}

}   //  namespace


const std::vector<std::string>& tester_picture_checks(){
    static const std::vector<std::string> CHECKS = {
        "black_screen",
        "frlg_white_dialog",
        "frlg_selection_dialog",
        "frlg_yes_arrow",
        "frlg_no_arrow",
        "frlg_battle_menu",
        "frlg_battle_dialog",
        "frlg_battle_text_box",
        "frlg_option_menu",
        "frlg_fight_moves",
        "frlg_bag_text",
        "go_map",
        "go_encounter",
        "go_dimmed",
        "go_stop_spun",
        "go_bag_full",
        "go_gift_screen",
        "go_quest_gold",
        "go_versus",
        "go_fight_hud",
    };
    return CHECKS;
}


std::string run_tester_picture_check(
    Logger& logger, const ImageViewRGB32& frame,
    const std::string& check, const JsonValue& expected
){
    if (check == "black_screen"){
        BlackScreenDetector detector;
        return compare_bool(check, detector.detect(frame), expected);
    }
    if (check == "frlg_white_dialog"){
        FRLG::AdvanceWhiteDialogDetector detector(COLOR_RED);
        return compare_bool(check, detector.detect(frame), expected);
    }
    if (check == "frlg_selection_dialog"){
        FRLG::SelectionDialogDetector detector(COLOR_RED);
        return compare_bool(check, detector.detect(frame), expected);
    }
    if (check == "frlg_yes_arrow"){
        FRLG::SelectionArrowDetector detector(COLOR_RED, nullptr, FRLG::SelectionArrowPositionConfirmationMenu::YES);
        return compare_bool(check, detector.detect(frame), expected);
    }
    if (check == "frlg_no_arrow"){
        FRLG::SelectionArrowDetector detector(COLOR_RED, nullptr, FRLG::SelectionArrowPositionConfirmationMenu::NO);
        return compare_bool(check, detector.detect(frame), expected);
    }
    if (check == "frlg_battle_menu"){
        FRLG::BattleMenuDetector detector(COLOR_RED);
        return compare_bool(check, detector.detect(frame), expected);
    }
    if (check == "frlg_battle_dialog"){
        FRLG::AdvanceBattleDialogDetector detector(COLOR_RED);
        return compare_bool(check, detector.detect(frame), expected);
    }
    if (check == "frlg_battle_text_box"){
        FRLG::BattleTextBoxDetector detector(COLOR_RED);
        return compare_bool(check, detector.detect(frame), expected);
    }
    if (check == "frlg_option_menu"){
        return check_option_menu(logger, frame, expected);
    }
    if (check == "frlg_fight_moves"){
        return check_fight_moves(logger, frame, expected);
    }
    if (check == "frlg_bag_text"){
        return check_bag_text(frame, expected);
    }
    if (check.starts_with("go_")){
        bool known = false;
        const bool read = go_check(check, go_canvas(frame), known);
        if (known){
            return compare_bool(check, read, expected);
        }
    }
    return "Unknown check \"" + check + "\".";
}


std::string run_tester_picture_case(Logger& logger, const std::string& json_file, bool* skipped){
    if (skipped != nullptr){
        *skipped = false;
    }
    JsonValue json;
    try{
        json = load_json_file(json_file);
    }catch (Exception& e){
        return "The case cannot be read: " + e.message();
    }
    const JsonObject* object = json.to_object();
    if (object == nullptr){
        return "The case is not a JSON object.";
    }
    const JsonObject* checks = object->get_object("checks");
    if (checks == nullptr || checks->empty()){
        return "The case has no \"checks\".";
    }

    //  The picture: next to the case, or in Pokemon Automation's test
    //  repository, or the case's own name with a picture's extension.
    const Filesystem::Path file(json_file);
    std::string picture;
    const std::string named = object->get_string_default("picture");
    const std::string REPOSITORY = "CommandLineTests/";
    if (named.starts_with(REPOSITORY)){
        if (!Filesystem::is_directory(UNIT_TEST_RESOURCE_PATH())){
            if (skipped != nullptr){
                *skipped = true;
            }
            return "Pokemon Automation's test repository (CommandLineTests) is not next to the program.";
        }
        picture = UNIT_TEST_RESOURCE_PATH() + named.substr(REPOSITORY.size());
    }else if (!named.empty()){
        picture = (file.parent_path() / named).string();
    }else{
        for (const char* extension : {".png", ".jpg", ".jpeg"}){
            Filesystem::Path candidate = file;
            candidate.replace_extension(extension);
            if (Filesystem::exists(candidate)){
                picture = candidate.string();
                break;
            }
        }
    }
    if (picture.empty() || !Filesystem::is_regular_file(picture)){
        return "The picture is not there: " + (picture.empty() ? file.stem().string() + ".png/.jpg" : picture);
    }
    //  Its name in the list of the capture cards of the test images.
    const std::string label_path = named.starts_with(REPOSITORY)
        ? named.substr(REPOSITORY.size())
        : "TesterPictures/" + Filesystem::Path(picture).filename().string();
    std::unique_ptr<ImageRGB32> frame;
    try{
        frame = std::make_unique<ImageRGB32>(load_test_image_file(picture, label_path));
    }catch (Exception& e){
        return "The picture cannot be loaded: " + e.message();
    }
    if (frame->width() == 0 || frame->height() == 0){
        return "The picture cannot be loaded: " + picture;
    }

    std::string out;
    for (const auto& item : *checks){
        const std::string result = run_tester_picture_check(logger, *frame, item.first, item.second);
        if (!result.empty()){
            out += result + " ";
        }
    }
    return out;
}


std::string find_tester_pictures(){
    if (const char* folder = std::getenv("AIPLAYSALL_TESTER_PICTURES")){
        if (Filesystem::is_directory(folder)){
            return folder;
        }
    }
    std::string up;
    for (int level = 0; level <= 4; level++){
        for (const char* where : {"TesterPictures", "SerialPrograms/TesterPictures"}){
            const std::string folder = up + where;
            if (Filesystem::is_directory(folder)){
                return folder;
            }
        }
        up += "../";
    }
    return std::string();
}



//  --  The unit tests  -------------------------------------------------------

namespace{

//  One case: its own test, so that a failure names the picture.
class Test_TesterPicture : public UnitTest{
public:
    Test_TesterPicture(std::string name, std::string file)
        : UnitTest("AIPlaysAll::TesterPictures - " + name)
        , m_file(std::move(file))
    {
        //  The frame, and the OCR of the readers that read text.
        m_memory = MAX_TEST_IMAGE_RGB32_BYTES + PADDLE_OCR_SINGLE_LINE_MEMORY_ESTIMATE;
    }
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        return run_with_test_image_distortions(logger, scope, name(), [&]() -> UnitTestResult{
            bool skipped = false;
            const std::string result = run_tester_picture_case(logger, m_file, &skipped);
            if (skipped){
                return UnitTestResult(UnitTestResult::SKIPPED, result);
            }
            if (result.empty()){
                return true;
            }
            return result;
        });
    }
private:
    const std::string m_file;
};

//  No folder: say so (skipped), rather than nothing.
class Test_NoTesterPictures : public UnitTest{
public:
    Test_NoTesterPictures()
        : UnitTest("AIPlaysAll::TesterPictures - the folder")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        return UnitTestResult(UnitTestResult::SKIPPED, "No folder TesterPictures found.");
    }
};

//  The checks themselves, on made-up frames: what a case says is compared
//  as it should be, and a mistake in a case fails.
class Test_TesterPictureChecks : public UnitTest{
public:
    Test_TesterPictureChecks()
        : UnitTest("AIPlaysAll::TesterPictures - the checks")
    {
        m_memory = 2 * 1920ull * 1080ull * 4 + 3 * 1080ull * 2340ull * 4;
    }
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        ImageRGB32 black(1920, 1080);
        black.fill(0xff000000);
        ImageRGB32 grey(1920, 1080);
        grey.fill(0xff808080);

        if (!run_tester_picture_check(logger, black, "black_screen", JsonValue(true)).empty()){
            return "A black frame is not a black screen.";
        }
        if (run_tester_picture_check(logger, grey, "black_screen", JsonValue(true)).empty()){
            return "A grey frame passed as a black screen.";
        }
        if (!run_tester_picture_check(logger, grey, "black_screen", JsonValue(false)).empty()){
            return "A grey frame is a black screen.";
        }
        if (run_tester_picture_check(logger, grey, "black_screen", JsonValue("yes")).empty()){
            return "\"yes\" passed as true or false.";
        }
        if (run_tester_picture_check(logger, grey, "no_such_check", JsonValue(true)).empty()){
            return "An unknown check passed.";
        }
        //  The readers that look for something white or grey find nothing
        //  on black. (Not the battle ones: dark boxes, which black can pass.)
        for (const char* check : {"frlg_white_dialog", "frlg_selection_dialog", "frlg_yes_arrow", "frlg_no_arrow"}){
            const std::string result = run_tester_picture_check(logger, black, check, JsonValue(false));
            if (!result.empty()){
                return "On a black frame: " + result;
            }
        }
        JsonArray three;
        three.push_back(JsonValue("*"));
        three.push_back(JsonValue("*"));
        three.push_back(JsonValue("*"));
        if (run_tester_picture_check(logger, black, "frlg_fight_moves", JsonValue(std::move(three))).empty()){
            return "frlg_fight_moves with 3 names passed.";
        }
        JsonArray none;
        for (int c = 0; c < 4; c++){
            none.push_back(JsonValue("*"));
        }
        if (!run_tester_picture_check(logger, black, "frlg_fight_moves", JsonValue(std::move(none))).empty()){
            return "frlg_fight_moves with nothing to check failed.";
        }
        JsonObject typo;
        typo["text_sped"] = JsonValue("fast");
        if (run_tester_picture_check(logger, black, "frlg_option_menu", JsonValue(std::move(typo))).empty()){
            return "frlg_option_menu with an unknown option passed.";
        }
        //  The readers of the Pokemon GO bot, on a phone's black screen
        //  (what Mobile/spin_stop.py and battle_vision.py say of it).
        ImageRGB32 phone(1080, 2340);
        phone.fill(0xff000000);
        for (const char* check : {"go_map", "go_encounter", "go_stop_spun", "go_bag_full", "go_versus", "go_fight_hud"}){
            const std::string result = run_tester_picture_check(logger, phone, check, JsonValue(false));
            if (!result.empty()){
                return "On a black phone screen: " + result;
            }
        }
        if (!run_tester_picture_check(logger, phone, "go_dimmed", JsonValue(true)).empty()){
            return "A black phone screen is not dimmed.";
        }
        phone.fill(0xff808080);
        if (!run_tester_picture_check(logger, phone, "go_dimmed", JsonValue(false)).empty()){
            return "A grey phone screen is dimmed.";
        }
        if (run_tester_picture_check(logger, phone, "go_no_such_check", JsonValue(true)).empty()){
            return "An unknown check of Pokemon GO passed.";
        }
        if (run_tester_picture_case(logger, "TesterPictures/no such case.json").empty()){
            return "A case that is not there passed.";
        }
        return true;
    }
};

}   //  namespace


void add_tests_TesterPictures(UnitTestDatabase& database){
    database.add<Test_TesterPictureChecks>();
    const std::string folder = find_tester_pictures();
    if (folder.empty()){
        database.add<Test_NoTesterPictures>();
        return;
    }
    const Filesystem::Path root(folder);
    for (const Filesystem::Path& file : Filesystem::list_directory(root, true)){
        if (file.extension().string() != ".json" || !Filesystem::is_regular_file(file)){
            continue;
        }
        std::error_code ec;
        std::string name = Filesystem::Path(std::filesystem::relative(file, root, ec)).string_slash_normalized();
        if (ec || name.empty()){
            name = file.filename().string();
        }
        database.add<Test_TesterPicture>(name, file.string());
    }
}


}
}

/*  AIPlaysAll AI Plays: tests of the tools for Legends: Arceus
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Without the game: what the tools take and refuse, the helpers that need no
 *  screen, and what is recognized on the stored pictures. There are none of
 *  the list of moves, the menus, the shops or a noble: the list of moves is
 *  drawn here.
 *
 */

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <iterator>
#include <string>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Color.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "Tests/ImageUnitTest.h"
#include "ClaudePlays_LegendsArceus.h"
#include "ClaudePlays_ToolTests.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


namespace{

using namespace LegendsArceus;


const char* screen_name(Screen screen){
    switch (screen){
    case Screen::OTHER:         return "other";
    case Screen::BATTLE:        return "battle";
    case Screen::NEXT_POKEMON:  return "next Pokemon";
    case Screen::BLACKED_OUT:   return "blacked out";
    case Screen::QUESTION:      return "question";
    case Screen::TEXT:          return "text";
    case Screen::WORLD:         return "world";
    case Screen::MAP:           return "map";
    }
    return "?";
}

//  Where A cannot say yes to anything.
bool harmless(Screen screen){
    return screen == Screen::BATTLE || screen == Screen::BLACKED_OUT || screen == Screen::TEXT || screen == Screen::WORLD;
}

//  Empty: the picture is recognized as "expected".
std::string screen_failure(const ImageViewRGB32& picture, Screen expected){
    const Screen seen = screen_of(picture);
    if (seen != expected){
        return std::string("seen as ") + screen_name(seen) + ", not as " + screen_name(expected);
    }
    if (asks_nothing(picture) != harmless(expected)){
        return "asks_nothing()";
    }
    if (shows_main_menu(picture)){
        return "shows_main_menu()";
    }
    return "";
}


class Test_LegendsArceusScreen : public ImageUnitTest{
public:
    Test_LegendsArceusScreen(const std::string& image, Screen expected)
        : ImageUnitTest(
            "AIPlaysAll::ClaudePlays Legends Arceus Screen - " + image + " is " + screen_name(expected), {image}
        )
        , m_expected(expected)
    {}
private:
    virtual UnitTestResult run_on_images(Logger&, CancellableScope&, const std::vector<ImageRGB32>& images) const override{
        const std::string failure = screen_failure(images[0], m_expected);
        if (failure.empty()){
            return true;
        }
        return failure;
    }
    const Screen m_expected;
};


//  Whole folders of the other readers' pictures.
class Test_LegendsArceusFolder : public UnitTest{
public:
    Test_LegendsArceusFolder(const std::string& folder, Screen expected)
        : UnitTest("AIPlaysAll::ClaudePlays Legends Arceus Folder - " + folder + " is " + screen_name(expected))
        , m_folder(folder)
        , m_expected(expected)
    {}
    virtual UnitTestResult run(Logger&, CancellableScope& scope) const override{
        std::string failures;
        size_t pictures = 0;
        for (const auto& entry : std::filesystem::recursive_directory_iterator(UNIT_TEST_RESOURCE_PATH() + m_folder)){
            std::string extension = entry.path().extension().string();
            std::transform(extension.begin(), extension.end(), extension.begin(), [](char x){
                return (char)std::tolower((unsigned char)x);
            });
            if (extension != ".png" && extension != ".jpg" && extension != ".jpeg"){
                continue;
            }
            scope.throw_if_cancelled();
            pictures++;
            const std::string failure = screen_failure(ImageRGB32(entry.path().string()), m_expected);
            if (!failure.empty()){
                failures += entry.path().filename().string() + ": " + failure + ". ";
            }
        }
        if (pictures == 0){
            return "no pictures in " + m_folder;
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }
private:
    const std::string m_folder;
    const Screen m_expected;
};


//  The hand in the lower right corner: an item, or a Pokemon.
class Test_LegendsArceusHand : public ImageUnitTest{
public:
    Test_LegendsArceusHand(const std::string& image, bool item)
        : ImageUnitTest("AIPlaysAll::ClaudePlays Legends Arceus Hand - " + image + (item ? " an item" : " a Pokemon"), {image})
        , m_item(item)
    {}
private:
    virtual UnitTestResult run_on_images(Logger&, CancellableScope&, const std::vector<ImageRGB32>& images) const override{
        return item_in_hand(images[0]) == m_item;
    }
    const bool m_item;
};


void paint(ImageRGB32& picture, double x, double y, double width, double height, Color color){
    const size_t left = (size_t)(x * (double)picture.width());
    const size_t top = (size_t)(y * (double)picture.height());
    const size_t right = (size_t)((x + width) * (double)picture.width());
    const size_t bottom = (size_t)((y + height) * (double)picture.height());
    for (size_t r = top; r < bottom; r++){
        for (size_t c = left; c < right; c++){
            picture.pixel(c, r) = (uint32_t)color;
        }
    }
}


class Test_LegendsArceusTools : public UnitTest{
public:
    Test_LegendsArceusTools()
        : UnitTest("AIPlaysAll::ClaudePlays Legends Arceus - what the tools take, and their helpers")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  Names as they are read.
        if (letters_of("Pok\xc3\xa9 Balls x12") != "pokeballsx" || !letters_of("12 - !").empty()){
            return "the letters of a name";
        }
        if (!is_name("Pok\xc3\xa9 Balls", "poke-ball") || !is_name("Ultra Ball", "ultra-ball") || !is_name("U1tra Balls", "ultra-ball") ||
            !is_name("Luxray", "luxray") || !is_name("UItra Balls", "ultra-ball")
        ){
            return "a name is not recognized";
        }
        if (is_name("Great Balls", "ultra-ball") || is_name("Origin Ball", "poke-ball") || is_name("", "poke-ball") ||
            is_name("Heavy Balls", "leaden-ball") || is_name("Luxio", "luxray") || is_name("Razz Berries", "jet-ball") ||
            is_name("x", "")
        ){
            return "a name is taken for another one";
        }
        for (const std::string& one : balls()){
            if (one == "master-ball" || one == "origin-ball"){
                return "the ball " + one;
            }
            for (const std::string& other : balls()){
                if (one != other && is_name(one + "s", other)){
                    return one + " is taken for " + other;
                }
            }
        }
        for (size_t c = 0; c < regions().size(); c++){
            if (region_of(regions()[c]) != (int)c){
                return "the region " + regions()[c];
            }
        }
        if (region_of("Alabaster Icelands") != 4 || region_of("Jubilife Village") != -1 || region_of("") != -1){
            return "the title of the map";
        }
        const std::vector<std::string> answers = {"Continue my excursion", "Return to the village", "Gotta go!"};
        if (answer_with(answers, "village") != 1 || answer_with(answers, "continue") != 0 || answer_with(answers, "defeat") != -1 ||
            answer_with({}, "village") != -1
        ){
            return "the answer with a word";
        }
        if (camera_push(0.5) != 0 || camera_push(0.52) != 0 || camera_push(0.3) >= 0 || camera_push(0.7) <= 0 ||
            camera_push(-5) != camera_push(0) || camera_push(9) != camera_push(1) || camera_push(1) > 300
        ){
            return "the push of the camera";
        }

        //  The list of moves.
        ImageRGB32 picture(1920, 1080);
        paint(picture, 0, 0, 1, 1, Color(40, 60, 60));
        if (selected_move(picture) != -1){
            return "a move where there is none";
        }
        const double ROWS[] = {0.6220, 0.6875, 0.7530, 0.8185};
        const double ENDS[] = {0.820, 0.799, 0.778, 0.757};
        for (int c = 0; c < 4; c++){
            ImageRGB32 list = picture.copy();
            paint(list, ENDS[c] - 0.16, ROWS[c] - 0.01, 0.17, 0.052, Color(250, 246, 225));
            if (selected_move(list) != c){
                return "the chosen move " + std::to_string(c + 1);
            }
        }
        paint(picture, 0, 0, 1, 1, Color(250, 246, 225));
        if (selected_move(picture) != -1){
            return "a chosen move on snow";
        }
        if (screen_of(picture) != Screen::OTHER || asks_nothing(picture)){
            return "a white screen";
        }

        const ToolCase cases[] = {
            {"fight", R"({"moves":[1]})", true},
            {"fight", R"({"moves":[4,2,1],"style":"agile","send_next":false})", true},
            {"fight", R"({"moves":[1],"style":"normal"})", true},
            {"fight", R"({"moves":[1],"style":"fast"})", false},
            {"fight", R"({"moves":[5]})", false},
            {"fight", R"({"moves":[1,0]})", false},
            {"fight", R"({"moves":[]})", false},
            {"fight", "{}", false},
            {"run_away", "{}", true},
            {"start_battle", "{}", true},
            {"start_battle", R"({"pokemon":"Luxray"})", true},
            {"catch_pokemon", R"({"ball":"in-hand"})", true},
            {"catch_pokemon", R"({"ball":"feather-ball","max_balls":100000})", true},
            {"catch_pokemon", R"({"ball":"master-ball"})", false},
            {"catch_pokemon", R"({"ball":"origin-ball"})", false},
            {"catch_pokemon", "{}", false},
            {"next_text", "{}", true},
            {"next_text", R"({"max_texts":-1})", true},
            {"close_menus", "{}", true},
            {"ride", R"({"pokemon":"braviary"})", true},
            {"ride", R"({"pokemon":"off"})", true},
            {"ride", R"({"pokemon":"koraidon"})", false},
            {"ride", "{}", false},
            {"go_to_camp", "{}", true},
            {"go_to_camp", R"({"then":"rest"})", true},
            {"go_to_camp", R"({"then":"village","region":"alabaster-icelands"})", true},
            {"go_to_camp", R"({"then":"save"})", false},
            {"go_to_camp", R"({"then":"rest","region":"kanto"})", false},
            {"go_to_marker", R"({"seconds":100000})", true},
            {"fight_noble", R"({"moves":[2],"style":"strong","max_losses":3})", true},
            {"fight_noble", R"({"moves":[7]})", false},
        };
        const std::string failure = tool_cases_failure(
            GameId::LEGENDS_ARCEUS, std::vector<ToolCase>(std::begin(cases), std::end(cases))
        );
        if (!failure.empty()){
            return failure;
        }
        return true;
    }
};


}   //  namespace


void add_tests_LegendsArceus(UnitTestDatabase& database){
    database.add<Test_LegendsArceusTools>();

    struct Picture{
        const char* image;
        Screen screen;
    };
    const Picture PICTURES[] = {
        {"PokemonLA/BattleMenuDetector/CoastlandsMidday_True.png", Screen::BATTLE},
        {"PokemonLA/BattleMenuDetector/CoastlandsSeaMidday_True.jpg", Screen::BATTLE},
        //  In a battle, but not at its menu.
        {"PokemonLA/BlackOutDetector/macOS_bright/Mirelands_False.png", Screen::OTHER},
        {"PokemonLA/BlackOutDetector/WinPowcxy/BlackOut_True.png", Screen::BLACKED_OUT},
        {"PokemonLA/BlackOutDetector/macOS_bright/BlackOut1_True.png", Screen::BLACKED_OUT},
        {"PokemonLA/BlackOutDetector/macOS_bright/BlackOut2_True.png", Screen::BLACKED_OUT},
        {"PokemonLA/BlackOutDetector/macOS_bright/Coastlands_False.png", Screen::WORLD},
        {"PokemonLA/BlackOutDetector/macOS_bright/Fieldlands_False.jpg", Screen::WORLD},
        {"PokemonLA/BlackOutDetector/macOS_bright/Village_False.png", Screen::WORLD},
        {"PokemonLA/FlagTrackerPerformance/Braviary_Fly_10.png", Screen::WORLD},
        //  A text with answers beside it, and texts without.
        {"PokemonLA/DialogueYellowArrowDetector/WinMyPin/ProfessorNight_True.png", Screen::QUESTION},
        {"PokemonLA/DialogueYellowArrowDetector/WinShadowCast/ProfessorNight_True.png", Screen::QUESTION},
        {"PokemonLA/DialogueYellowArrowDetector/macOS_bright/MirelandsMai_True.png", Screen::TEXT},
        {"PokemonLA/TransparentDialogueDetector/macOS_bright/Avalugg_1_False.png", Screen::OTHER},
        {"PokemonLA/TransparentDialogueDetector/macOS_bright/Avalugg_2_False.png", Screen::OTHER},
        {"PokemonLA/TransparentDialogueDetector/macOS_bright/BrenDay_True.png", Screen::TEXT},
        {"PokemonLA/TransparentDialogueDetector/macOS_bright/BrenEvening_1_True.png", Screen::TEXT},
        {"PokemonLA/TransparentDialogueDetector/macOS_bright/BrenEvening_2_True.png", Screen::TEXT},
        {"PokemonLA/TransparentDialogueDetector/macOS_bright/BrenMorning_True.png", Screen::TEXT},
        {"PokemonLA/TransparentDialogueDetector/macOS_bright/BrenNight_True.png", Screen::TEXT},
        {"PokemonLA/TransparentDialogueDetector/macOS_bright/FieldlandsCoinDay_True.png", Screen::TEXT},
        {"PokemonLA/TransparentDialogueDetector/macOS_bright/MirelandsCoinEvening_True.png", Screen::TEXT},
        {"PokemonLA/TransparentDialogueDetector/macOS_bright/WendyNight_True.png", Screen::TEXT},
    };
    for (const Picture& picture : PICTURES){
        database.add<Test_LegendsArceusScreen>(picture.image, picture.screen);
    }
    const Picture FOLDERS[] = {
        {"PokemonLA/BattlePokemonSwitchDetector", Screen::NEXT_POKEMON},
        {"PokemonLA/DroppedItemsDetector", Screen::OTHER},
        {"PokemonLA/EventDialogDetector", Screen::TEXT},
        {"PokemonLA/MMOQuestionMarkDetector", Screen::MAP},
        //  (Cut out of the map: without its frame.)
        {"PokemonLA/MMOSpriteMatcher", Screen::OTHER},
        {"PokemonLA/MapZoomLevelReader", Screen::MAP},
        {"PokemonLA/StatusInfoScreenDetector", Screen::OTHER},
    };
    for (const Picture& folder : FOLDERS){
        database.add<Test_LegendsArceusFolder>(folder.image, folder.screen);
    }

    database.add<Test_LegendsArceusHand>("PokemonLA/BlackOutDetector/macOS_bright/Fieldlands_False.jpg", true);
    database.add<Test_LegendsArceusHand>("PokemonLA/BlackOutDetector/macOS_bright/Village_False.png", true);
    database.add<Test_LegendsArceusHand>("PokemonLA/FlagTrackerPerformance/Braviary_Fly_10.png", true);
    database.add<Test_LegendsArceusHand>("PokemonLA/BlackOutDetector/macOS_bright/Coastlands_False.png", false);
    database.add<Test_LegendsArceusHand>("PokemonLA/BattleMenuDetector/CoastlandsMidday_True.png", false);
    database.add<Test_LegendsArceusHand>("PokemonLA/BattleMenuDetector/CoastlandsSeaMidday_True.jpg", false);
}


}
}
}

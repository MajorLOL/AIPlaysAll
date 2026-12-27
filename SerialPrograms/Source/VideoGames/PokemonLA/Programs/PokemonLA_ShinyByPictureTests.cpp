/*  Shiny by Picture: tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The search around the player runs against a made-up game. There is no
 *  picture of the real tab of a focused Pokemon among the test images, so the
 *  tab is drawn here: at the place and with the symbols that the detectors
 *  look for. That shows that the pieces fit together, not that they fit the
 *  game.
 *
 */

#include <cmath>
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "Tests/ImageUnitTest.h"
#include "Tests/TestUtils.h"
#include "VideoGames/PokemonLA/Options/PokemonLA_CustomPathTable.h"
#include "PokemonLA_ShinyByPicture.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLA{

namespace{

FocusReading pokemon(bool shiny, bool alpha = false){
    FocusReading reading;
    reading.focused = true;
    reading.shiny = shiny;
    reading.alpha = alpha;
    return reading;
}

//  A player with some Pokemon in each direction.
class MadeUpField : public LookAroundGame{
public:
    explicit MadeUpField(std::vector<std::vector<FocusReading>> p_field)
        : field(std::move(p_field))
    {}
    virtual void hold_focus() override{
        ok &= !holding;
        holding = true;
        index = 0;
        log += "Z";
    }
    virtual void next_focus() override{
        ok &= holding;
        //  A goes round: after the last one the first one comes again.
        index = (index + 1) % field[direction].size();
        log += "A";
    }
    virtual void release_focus() override{
        ok &= holding;
        holding = false;
        log += "z";
    }
    virtual FocusReading read() override{
        ok &= holding;
        if (field[direction].empty()){
            return FocusReading();
        }
        FocusReading reading = field[direction][index];
        reading.can_change = field[direction].size() > 1;
        return reading;
    }
    virtual void turn(double degrees) override{
        ok &= !holding;
        turned += degrees;
        direction++;
        log += "T";
    }

    std::vector<std::vector<FocusReading>> field;
    size_t direction = 0;
    size_t index = 0;
    double turned = 0;
    bool holding = false;
    bool ok = true;         //  the calls came in an order the game can do
    std::string log;
};


class Test_LookAround : public UnitTest{
public:
    Test_LookAround() : UnitTest("PokemonLA::ShinyByPicture_LookAround"){}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        const auto shiny = [](const FocusReading& reading){ return reading.shiny; };
        {
            //  Nothing anywhere: every direction once, a whole turn less one.
            MadeUpField game({{}, {}, {}, {}});
            const LookAroundResult result = look_around(game, 4, 5, shiny);
            TEST_RESULT_COMPONENT_EQUAL_STR(result.found, false, "empty field");
            TEST_RESULT_COMPONENT_EQUAL_STR(result.looked_at, (size_t)0, "empty field, looked at");
            TEST_RESULT_COMPONENT_EQUAL_STR(result.directions, (size_t)4, "empty field, directions");
            TEST_RESULT_COMPONENT_EQUAL_STR(game.log, std::string("ZzTZzTZzTZz"), "empty field, order");
            TEST_RESULT_COMPONENT_EQUAL_STR(std::abs(game.turned - 270) < 0.001, true, "empty field, turned");
            TEST_RESULT_COMPONENT_EQUAL_STR(game.ok && !game.holding, true, "empty field, ZL");
        }
        {
            //  The shiny is the third one of the second direction.
            MadeUpField game({
                {pokemon(false)},
                {pokemon(false), pokemon(false, true), pokemon(true, true)},
                {pokemon(true)},
                {},
            });
            const LookAroundResult result = look_around(game, 4, 5, shiny);
            TEST_RESULT_COMPONENT_EQUAL_STR(result.found, true, "shiny");
            TEST_RESULT_COMPONENT_EQUAL_STR(result.reading.alpha, true, "shiny, alpha");
            TEST_RESULT_COMPONENT_EQUAL_STR(result.looked_at, (size_t)4, "shiny, looked at");
            TEST_RESULT_COMPONENT_EQUAL_STR(result.directions, (size_t)2, "shiny, directions");
            //  No A when there is only one.
            TEST_RESULT_COMPONENT_EQUAL_STR(game.log, std::string("ZzTZAAz"), "shiny, order");
            TEST_RESULT_COMPONENT_EQUAL_STR(game.ok && !game.holding, true, "shiny, ZL");
        }
        {
            //  Going round among two: the limit stops it.
            MadeUpField game({{pokemon(false), pokemon(false)}});
            const LookAroundResult result = look_around(game, 1, 5, shiny);
            TEST_RESULT_COMPONENT_EQUAL_STR(result.found, false, "limit");
            TEST_RESULT_COMPONENT_EQUAL_STR(result.looked_at, (size_t)5, "limit, looked at");
            TEST_RESULT_COMPONENT_EQUAL_STR(game.log, std::string("ZAAAAz"), "limit, order");
            TEST_RESULT_COMPONENT_EQUAL_STR(game.turned == 0, true, "limit, turned");
        }
        {
            //  Another wish: an alpha.
            MadeUpField game({{pokemon(true), pokemon(false, true)}});
            const LookAroundResult result = look_around(
                game, 1, 5, [](const FocusReading& reading){ return reading.alpha; }
            );
            TEST_RESULT_COMPONENT_EQUAL_STR(result.found, true, "alpha");
            TEST_RESULT_COMPONENT_EQUAL_STR(result.looked_at, (size_t)2, "alpha, looked at");
        }
        return true;
    }
};


class Test_CombineReadings : public UnitTest{
public:
    Test_CombineReadings() : UnitTest("PokemonLA::ShinyByPicture_CombineReadings"){}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        const FocusReading none;
        TEST_RESULT_COMPONENT_EQUAL_STR(combine_readings({}).focused, false, "no pictures");
        TEST_RESULT_COMPONENT_EQUAL_STR(combine_readings({none, none, none}).focused, false, "no tab");
        //  One picture of three is a flicker, two are a shiny.
        TEST_RESULT_COMPONENT_EQUAL_STR(combine_readings({pokemon(false), pokemon(true), pokemon(false)}).shiny, false, "1 of 3");
        TEST_RESULT_COMPONENT_EQUAL_STR(combine_readings({pokemon(true), pokemon(true), pokemon(false)}).shiny, true, "2 of 3");
        TEST_RESULT_COMPONENT_EQUAL_STR(combine_readings({pokemon(true), pokemon(false)}).shiny, false, "1 of 2");
        //  Pictures without the tab do not count.
        TEST_RESULT_COMPONENT_EQUAL_STR(combine_readings({none, none, pokemon(true, true)}).shiny, true, "1 of 1");
        TEST_RESULT_COMPONENT_EQUAL_STR(combine_readings({none, none, pokemon(true, true)}).alpha, true, "1 of 1, alpha");
        FocusReading more = pokemon(false);
        more.can_change = true;
        TEST_RESULT_COMPONENT_EQUAL_STR(combine_readings({pokemon(false), more, pokemon(false)}).can_change, true, "A seen once");
        return true;
    }
};


class Test_EmptyVisits : public UnitTest{
public:
    Test_EmptyVisits() : UnitTest("PokemonLA::ShinyByPicture_EmptyVisits"){}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        std::atomic<size_t> visits(0);
        for (int round = 0; round < 2; round++){
            for (int c = 0; c < 2; c++){
                TEST_RESULT_COMPONENT_EQUAL_STR(too_many_empty_visits(visits, 0, 3), false, "before the limit");
            }
            TEST_RESULT_COMPONENT_EQUAL_STR(too_many_empty_visits(visits, 0, 3), true, "the limit");
            TEST_RESULT_COMPONENT_EQUAL_STR(visits.load(), (size_t)0, "starts again");
        }
        too_many_empty_visits(visits, 0, 3);
        too_many_empty_visits(visits, 0, 3);
        TEST_RESULT_COMPONENT_EQUAL_STR(too_many_empty_visits(visits, 1, 3), false, "a Pokemon");
        TEST_RESULT_COMPONENT_EQUAL_STR(too_many_empty_visits(visits, 0, 3), false, "counts again from 0");
        return true;
    }
};


void draw_box(ImageRGB32& image, double x0, double y0, double x1, double y1, uint32_t color){
    const size_t right = (size_t)((double)image.width() * x1);
    const size_t bottom = (size_t)((double)image.height() * y1);
    for (size_t y = (size_t)((double)image.height() * y0); y < bottom; y++){
        for (size_t x = (size_t)((double)image.width() * x0); x < right; x++){
            image.pixel(x, y) = color;
        }
    }
}
void draw_resource(ImageRGB32& image, const std::string& path, double center_x, double center_y, double scale){
    const ImageRGB32 symbol(RESOURCE_PATH() + path);
    const size_t width = (size_t)((double)symbol.width() * scale);
    const size_t height = (size_t)((double)symbol.height() * scale);
    const size_t x0 = (size_t)((double)image.width() * center_x) - width / 2;
    const size_t y0 = (size_t)((double)image.height() * center_y) - height / 2;
    for (size_t y = 0; y < height; y++){
        for (size_t x = 0; x < width; x++){
            const uint32_t pixel = symbol.pixel((size_t)((double)x / scale), (size_t)((double)y / scale));
            if ((pixel >> 24) >= 128){
                image.pixel(x0 + x, y0 + y) = pixel | 0xff000000;
            }
        }
    }
}

//  Drawn at 1080p and made smaller from there, like a capture card does.
ImageRGB32 draw_tab(size_t width, size_t height, bool tab, bool shiny, bool alpha, bool more){
    ImageRGB32 image(1920, 1080);
    image.fill(0xffa0b0a8);
    if (tab){
        draw_box(image, 0.1055, 0.863, 0.352, 0.955, 0xff303438);
    }
    if (shiny){
        draw_resource(image, "PokemonLA/ShinySymbol-Original.png", 0.335, 0.890, 1);
    }
    if (alpha){
        draw_box(image, 0.309, 0.924, 0.321, 0.945, 0xffe62832);
    }
    if (more){
        draw_resource(image, "PokemonLA/Buttons/ButtonA-Original.png", 0.257, 0.8385, 1);
    }
    return height == 1080 ? std::move(image) : image.scale_to(width, height);
}

class Test_ReadFocus : public UnitTest{
public:
    Test_ReadFocus() : UnitTest("PokemonLA::ShinyByPicture_ReadFocus"){}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        DummyVideoOverlay overlay;
        for (size_t height : {(size_t)1080, (size_t)720}){
            const std::string size = " (" + std::to_string(height) + "p)";
            const size_t width = height * 16 / 9;
            for (int bits = 0; bits < 8; bits++){
                const bool shiny = (bits & 1) != 0;
                const bool alpha = (bits & 2) != 0;
                const bool more = (bits & 4) != 0;
                const std::string what = size + (shiny ? " shiny" : "") + (alpha ? " alpha" : "") + (more ? " more" : "");
                const FocusReading reading = read_focus(logger, overlay, draw_tab(width, height, true, shiny, alpha, more));
                TEST_RESULT_COMPONENT_EQUAL_STR(reading.focused, true, "focused" + what);
                TEST_RESULT_COMPONENT_EQUAL_STR(reading.shiny, shiny, "shiny" + what);
                TEST_RESULT_COMPONENT_EQUAL_STR(reading.alpha, alpha, "alpha" + what);
                TEST_RESULT_COMPONENT_EQUAL_STR(reading.can_change, more, "more" + what);
            }
            //  The symbols without the tab are nothing.
            const FocusReading reading = read_focus(logger, overlay, draw_tab(width, height, false, true, true, true));
            TEST_RESULT_COMPONENT_EQUAL_STR(reading.focused, false, "no tab" + size);
            TEST_RESULT_COMPONENT_EQUAL_STR(reading.shiny, false, "no tab, shiny" + size);
        }
        return true;
    }
};


//  Screens of the game where nothing is locked on to, of several capture
//  cards. The map screens have symbols like the shiny one.
const char* const NO_FOCUS_IMAGES[] = {
    "BattleMenuDetector/CoastlandsMidday_True.png",
    "BlackOutDetector/macOS_bright/Coastlands_False.png",
    "BlackOutDetector/macOS_bright/Mirelands_False.png",
    "BlackOutDetector/macOS_bright/Village_False.png",
    "DroppedItemsDetector/WinPowcxy/DroppedItems_True.png",
    "EventDialogDetector/WinShadowCast/Icelands_True.png",
    "FlagTrackerPerformance/Braviary_Fly_10.png",
    "MMOQuestionMarkDetector/WinElgato/MMO_Hisui_3_4.png",
    "MMOQuestionMarkDetector/macOS_bright/All_Hisui_0_1_2_3_4.png",
    "StatusInfoScreenDetector/WinMyPin/eng_gardevoir_Shiny_Alpha_Female.png",
    "StatusInfoScreenDetector/WinShadowCast/eng_gardevoir_Shiny_Alpha_Female.png",
    "StatusInfoScreenDetector/macOS_bright/eng_graveler_Shiny_Alpha_Male.png",
    "TransparentDialogueDetector/macOS_bright/WendyNight_True.png",
};
class Test_NoFocus : public ImageUnitTest{
public:
    explicit Test_NoFocus(const std::string& image)
        : ImageUnitTest("PokemonLA::ShinyByPicture_NoFocus - " + image, {image})
    {}
    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        DummyVideoOverlay overlay;
        const FocusReading reading = read_focus(logger, overlay, images[0]);
        TEST_RESULT_COMPONENT_EQUAL_STR(reading.focused, false, "focused");
        TEST_RESULT_COMPONENT_EQUAL_STR(reading.shiny, false, "shiny");
        return true;
    }
};


class Test_CustomPathLook : public UnitTest{
public:
    Test_CustomPathLook() : UnitTest("PokemonLA::ShinyByPicture_CustomPathRow"){}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        CustomPathTable table;
        CustomPathTableRow row(table);
        row.action.set(PathAction::LOOK_FOR_SHINY);
        row.parameters.look_directions.set(6);
        const JsonValue json = row.to_json();

        CustomPathTableRow loaded(table);
        loaded.load_json(json);
        TEST_RESULT_COMPONENT_EQUAL_STR((PathAction)loaded.action == PathAction::LOOK_FOR_SHINY, true, "action");
        TEST_RESULT_COMPONENT_EQUAL_STR((int)(uint8_t)loaded.parameters.look_directions, 6, "directions");

        const std::unique_ptr<EditableTableRow> copy = loaded.clone();
        const CustomPathTableRow& copied = static_cast<const CustomPathTableRow&>(*copy);
        TEST_RESULT_COMPONENT_EQUAL_STR((int)(uint8_t)copied.parameters.look_directions, 6, "copied directions");

        //  A path that was saved before this action was there.
        JsonObject old;
        old["Action"] = "wait";
        old["WaitMs"] = "1200 ms";
        CustomPathTableRow older(table);
        older.load_json(JsonValue(std::move(old)));
        TEST_RESULT_COMPONENT_EQUAL_STR((PathAction)older.action == PathAction::WAIT, true, "old action");
        TEST_RESULT_COMPONENT_EQUAL_STR((int)(uint8_t)older.parameters.look_directions, 4, "old row, directions");
        return true;
    }
};

}


void add_tests_ShinyByPicture(UnitTestDatabase& database){
    database.add<Test_LookAround>();
    database.add<Test_CombineReadings>();
    database.add<Test_EmptyVisits>();
    database.add<Test_ReadFocus>();
    database.add<Test_CustomPathLook>();
    for (const char* image : NO_FOCUS_IMAGES){
        database.add<Test_NoFocus>(std::string("PokemonLA/") + image);
    }
}



}
}
}

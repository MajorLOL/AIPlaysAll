/*  AIPlaysAll: a picture that stands still
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <string>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "AIPlaysAll_StillPicture.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


PictureGrid picture_grid(const ImageViewRGB32& image){
    //  5 x 5 pixels of each place: enough to take away the noise, and cheap.
    const size_t PIXELS = 5;
    PictureGrid grid{};
    const size_t width = image.width() / PICTURE_COLUMNS;
    const size_t height = image.height() / PICTURE_ROWS;
    if (width < PIXELS || height < PIXELS){
        return grid;
    }
    for (size_t row = 0; row < PICTURE_ROWS; row++){
        for (size_t column = 0; column < PICTURE_COLUMNS; column++){
            uint32_t sum = 0;
            for (size_t dy = 0; dy < PIXELS; dy++){
                for (size_t dx = 0; dx < PIXELS; dx++){
                    const uint32_t argb = image.pixel(
                        column * width + (2 * dx + 1) * width / (2 * PIXELS),
                        row * height + (2 * dy + 1) * height / (2 * PIXELS)
                    );
                    sum += (((argb >> 16) & 0xff) * 3 + ((argb >> 8) & 0xff) * 6 + (argb & 0xff)) / 10;
                }
            }
            grid[row * PICTURE_COLUMNS + column] = (uint8_t)(sum / (PIXELS * PIXELS));
        }
    }
    return grid;
}

size_t changed_places(const PictureGrid& before, const PictureGrid& after){
    //  Of 255.
    const int CHANGE = 14;
    size_t changed = 0;
    for (size_t c = 0; c < before.size(); c++){
        const int difference = (int)after[c] - (int)before[c];
        changed += difference >= CHANGE || difference <= -CHANGE ? 1 : 0;
    }
    return changed;
}


StillPicture::StillPicture(uint64_t limit_ms, size_t places)
    : m_limit_ms(limit_ms)
    , m_places(places)
{}

bool StillPicture::look(uint64_t now_ms, const ImageViewRGB32& image){
    const PictureGrid grid = picture_grid(image);
    m_last_ms = now_ms;
    if (!m_any || changed_places(m_grid, grid) >= m_places){
        m_any = true;
        m_grid = grid;
        m_since_ms = now_ms;
        return false;
    }
    return still_ms() >= m_limit_ms;
}



namespace{

class Test_StillPicture : public UnitTest{
public:
    Test_StillPicture()
        : UnitTest("AIPlaysAll::StillPicture - when a picture stands still")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        //  Hills under a sky, moved "shift" pixels to the side, with the noise
        //  of a card, and a cursor of "cursor" pixels.
        auto picture = [](size_t width, size_t height, size_t shift, int noise, size_t cursor, bool cursor_on){
            ImageRGB32 image(width, height);
            for (size_t y = 0; y < height; y++){
                for (size_t x = 0; x < width; x++){
                    const size_t hill = ((x + shift) * 1920 / width / 120) % 3;
                    const bool sky = y * 1080 / height < 400 + hill * 120;
                    int value = sky ? 190 : 60 + (int)hill * 20;
                    value += ((x * 7 + y * 13 + shift) % 3 == 0 ? noise : 0) - ((x * 5 + y * 3 + shift) % 4 == 0 ? noise : 0);
                    image.pixel(x, y) = 0xff000000 | (uint32_t)value << 16 | (uint32_t)value << 8 | (uint32_t)value;
                }
            }
            for (size_t y = 0; cursor_on && y < cursor; y++){
                for (size_t x = 0; x < cursor; x++){
                    image.pixel(width / 3 + x, height / 2 + y) = 0xffffffff;
                }
            }
            return image;
        };

        //  A menu: the same picture, with noise and a small cursor that blinks.
        {
            StillPicture still(180000);
            uint64_t first = 0;
            for (uint64_t now = 0; now <= 200000 && first == 0; now += 5000){
                const bool odd = now / 5000 % 2 == 1;
                if (still.look(now, picture(1280, 720, 0, odd ? 8 : 0, 40, odd))){
                    first = now;
                }
            }
            check(first == 180000, "a menu stands still, after the limit: " + std::to_string(first));
        }
        //  A game: the hills go by, slowly.
        {
            StillPicture still(180000);
            bool stood = false;
            for (uint64_t now = 0; now <= 400000; now += 5000){
                stood = still.look(now, picture(1920, 1080, now / 5000 * 9, 6, 0, false)) || stood;
            }
            check(!stood, "hills that go by do not stand still");
        }
        //  A menu, then the game goes on, then a menu again.
        {
            StillPicture still(60000);
            check(!still.look(0, picture(640, 360, 0, 0, 0, false)), "one look is never still");
            check(!still.look(59000, picture(640, 360, 0, 0, 0, false)), "not yet");
            check(!still.look(60000, picture(640, 360, 20, 0, 0, false)), "just in time it changes");
            check(still.still_ms() == 0, "and the time starts again");
            check(!still.look(119000, picture(640, 360, 20, 0, 0, false)) && still.look(120000, picture(640, 360, 20, 0, 0, false)),
                "the time counts from the last change");
        }
        //  Only another picture altogether counts: hills that go by a little do
        //  not, a black screen in between does.
        {
            StillPicture still(60000, OTHER_PICTURE);
            ImageRGB32 dark(1280, 720);
            dark.fill(0xff101010);
            check(!still.look(0, picture(1280, 720, 0, 0, 0, false)) && !still.look(30000, picture(1280, 720, 5, 0, 60, true)) &&
                still.still_ms() == 30000, "a cursor and a little movement are the same scene");
            check(!still.look(50000, dark) && still.still_ms() == 0, "a black screen is another one");
            check(!still.look(60000, picture(1280, 720, 0, 0, 0, false)) && still.look(120000, picture(1280, 720, 5, 0, 0, false)),
                "and then the time runs again");
        }
        //  The places that change: none for the noise of a card, nearly all for
        //  another view.
        check(changed_places(picture_grid(picture(1280, 720, 0, 8, 0, false)), picture_grid(picture(1920, 1080, 0, 0, 0, false))) < 40,
            "the same picture from another card: " +
            std::to_string(changed_places(picture_grid(picture(1280, 720, 0, 8, 0, false)), picture_grid(picture(1920, 1080, 0, 0, 0, false)))));
        {
            ImageRGB32 dark(1280, 720);
            dark.fill(0xff202020);
            check(changed_places(picture_grid(dark), picture_grid(picture(1280, 720, 0, 0, 0, false))) == 576, "another picture altogether");
        }
        check(picture_grid(ImageRGB32(100, 50)) == PictureGrid{}, "a picture that is too small is not looked at");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_StillPicture(UnitTestDatabase& database){
    database.add<Test_StillPicture>();
}



}
}

/*  Pokemon FRLG Summary Kind Reader
 *
 *  AIPlaysAll's own.
 *
 */

#include <stddef.h>
#include <stdint.h>
#include <set>
#include <string>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "Tests/ImageUnitTest.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Settings.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_PokemonSpriteReader.h"
#include "PokemonFRLG_SummaryKindReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


namespace{

//  In pixels of the game's picture.
constexpr double GAME_WIDTH = 240;
constexpr double GAME_HEIGHT = 160;

ImageFloatBox game_box(double x, double y, double width, double height){
    return ImageFloatBox(x / GAME_WIDTH, y / GAME_HEIGHT, width / GAME_WIDTH, height / GAME_HEIGHT);
}

//  Inside the second and the third dot, and on the bar between them.
const ImageFloatBox DOT_2 = game_box(122.5, 5.5, 3, 5);
const ImageFloatBox DOT_3 = game_box(138.5, 5.5, 3, 5);
const ImageFloatBox BAR = game_box(130, 5, 4, 6);

//  The top of the frame around the Pokemon's picture, with its level and its
//  name on it.
const ImageFloatBox FRAME = game_box(4, 18, 112, 14);

}   //  namespace


SummaryKind read_summary_kind_of_game(const ImageViewRGB32& game){
    const ImageStats dot2 = image_stats(extract_box_reference(game, DOT_2));
    const ImageStats dot3 = image_stats(extract_box_reference(game, DOT_3));
    const ImageStats bar = image_stats(extract_box_reference(game, BAR));
    if (dot2.stddev.sum() > 40 || dot3.stddev.sum() > 40 || bar.stddev.sum() > 40){
        return SummaryKind::UNCLEAR;
    }
    const double light = bar.average.sum();
    if (light < 60){
        //  Black: a fade.
        return SummaryKind::UNCLEAR;
    }
    //  The dots are less than half as bright as the bar they are on. Of an egg
    //  all three are the same blue.
    const double ratio2 = dot2.average.sum() / light;
    const double ratio3 = dot3.average.sum() / light;
    if (ratio2 < 0.65 && ratio3 < 0.65){
        return SummaryKind::POKEMON;
    }
    if (ratio2 > 0.85 && ratio2 < 1.18 && ratio3 > 0.85 && ratio3 < 1.18){
        return SummaryKind::EGG;
    }
    return SummaryKind::UNCLEAR;
}

SummaryFrame read_summary_frame_of_game(const ImageViewRGB32& game){
    const ImageViewRGB32 frame = extract_box_reference(game, FRAME);
    const size_t total = frame.width() * frame.height();
    if (total == 0){
        return SummaryFrame::UNCLEAR;
    }
    size_t purple = 0;
    size_t cyan = 0;
    for (size_t y = 0; y < frame.height(); y++){
        for (size_t x = 0; x < frame.width(); x++){
            const Color color(frame.pixel(x, y));
            const int r = color.red();
            const int g = color.green();
            const int b = color.blue();
            if (g - r > 50 && b - r > 50){
                cyan++;
            }else if (b - g > 25 && r - g > 8){
                purple++;
            }
        }
    }
    //  The rest is the text.
    const double purple_share = (double)purple / (double)total;
    const double cyan_share = (double)cyan / (double)total;
    if (purple_share > 0.35 && cyan_share < 0.10){
        return SummaryFrame::NORMAL;
    }
    if (cyan_share > 0.35 && purple_share < 0.10){
        return SummaryFrame::SHINY;
    }
    return SummaryFrame::UNCLEAR;
}

SummaryKind read_summary_kind(const ImageViewRGB32& screen){
    return read_summary_kind_of_game(extract_box_reference(screen, GameSettings::instance().GAME_BOX));
}
SummaryFrame read_summary_frame(const ImageViewRGB32& screen){
    return read_summary_frame_of_game(extract_box_reference(screen, GameSettings::instance().GAME_BOX));
}

std::optional<SummaryGender> read_summary_gender(
    const ImageViewRGB32& screen, const PokemonFRLG_Stats& stats, bool shiny
){
    if (stats.gender == SummaryGender::Male || stats.gender == SummaryGender::Female){
        return stats.gender;
    }
    static const std::set<std::string> NIDORAN{"nidoran-f", "nidoran-m"};
    if (!NIDORAN.contains(stats.name)){
        return std::nullopt;
    }
    //  The text reading does not see the symbol in the name, and what
    //  StatsReader makes of it can be a guess. The two look nothing alike: the
    //  picture has to say the same.
    const ImageMatch::ImageMatchResult sprite = SummarySpriteReader(NIDORAN, COLOR_RED, shiny).read(screen);
    if (sprite.results.size() != 1 || sprite.results.begin()->second != stats.name){
        return std::nullopt;
    }
    return stats.name == "nidoran-f" ? SummaryGender::Female : SummaryGender::Male;
}



namespace{

//  The top left part of the page as the game draws it, in the game's own
//  colors (its palette), "scale" times as large.
ImageRGB32 draw_page(size_t scale, bool egg, bool shiny, double light){
    auto rgb = [&](int r, int g, int b){
        auto shade = [&](int value){
            const double out = value * light;
            return (uint8_t)(out > 255 ? 255 : out);
        };
        return combine_rgb(shade(r), shade(g), shade(b));
    };
    ImageRGB32 image((size_t)GAME_WIDTH * scale, (size_t)GAME_HEIGHT * scale);
    auto fill = [&](size_t x0, size_t y0, size_t x1, size_t y1, uint32_t color){
        for (size_t y = y0 * scale; y < y1 * scale; y++){
            for (size_t x = x0 * scale; x < x1 * scale; x++){
                image.pixel(x, y) = color;
            }
        }
    };
    fill(0, 0, 240, 160, rgb(255, 246, 238));
    //  The top of the screen, and the first dot.
    fill(0, 0, 118, 16, rgb(230, 222, 156));
    fill(118, 0, 240, 16, rgb(0, 123, 197));
    fill(105, 4, 111, 12, rgb(255, 255, 255));
    if (!egg){
        fill(118, 0, 149, 16, rgb(106, 197, 205));
        fill(121, 4, 127, 12, rgb(0, 74, 148));
        fill(137, 4, 143, 12, rgb(0, 74, 148));
    }
    //  The frame, with a text on it (white, with its shadow).
    fill(2, 18, 118, 98, shiny ? rgb(106, 230, 230) : rgb(205, 172, 238));
    fill(4, 33, 116, 95, rgb(238, 238, 238));
    for (size_t x = 6; x < 80; x += 6){
        fill(x, 20, x + 2, 29, rgb(255, 255, 255));
        fill(x + 2, 21, x + 3, 30, rgb(98, 98, 98));
    }
    return image;
}

class Test_SummaryKindReader : public UnitTest{
public:
    Test_SummaryKindReader()
        : UnitTest("PokemonFRLG::SummaryKindReader")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        for (size_t scale : {2, 4, 6}){
            for (double light : {0.7, 0.85, 1.0, 1.1}){
                for (int kind = 0; kind < 3; kind++){
                    const bool egg = kind == 1;
                    const bool shiny = kind == 2;
                    const ImageRGB32 page = draw_page(scale, egg, shiny, light);
                    const std::string what = std::string(egg ? "an egg" : shiny ? "a shiny" : "a Pokemon") +
                        ", scale " + std::to_string(scale) + ", light " + std::to_string(light);
                    if (read_summary_kind_of_game(page) != (egg ? SummaryKind::EGG : SummaryKind::POKEMON)){
                        return "The wrong kind of page: " + what;
                    }
                    if (read_summary_frame_of_game(page) != (shiny ? SummaryFrame::SHINY : SummaryFrame::NORMAL)){
                        return "The wrong frame: " + what;
                    }
                }
            }
        }
        //  Black and white pictures are neither.
        for (uint32_t color : {0xff000000, 0xffffffff}){
            ImageRGB32 plain(480, 320);
            plain.fill(color);
            if (read_summary_frame_of_game(plain) != SummaryFrame::UNCLEAR){
                return "A frame on a plain picture.";
            }
            if (color == 0xff000000 && read_summary_kind_of_game(plain) != SummaryKind::UNCLEAR){
                return "A page on a black picture.";
            }
        }
        return true;
    }
};

//  Real pages of Pokemon, of several capture cards and languages. There is none
//  of an egg yet.
class Test_SummaryKindReaderImage : public ImageUnitTest{
public:
    Test_SummaryKindReaderImage(const std::string& image, bool shiny)
        : ImageUnitTest("PokemonFRLG::SummaryKindReader - " + image, {image})
        , m_shiny(shiny)
    {}
    virtual UnitTestResult run_on_images(
        Logger&, CancellableScope&, const std::vector<ImageRGB32>& images
    ) const override{
        if (read_summary_kind(images[0]) != SummaryKind::POKEMON){
            return "Not the page of a Pokemon.";
        }
        if (read_summary_frame(images[0]) != (m_shiny ? SummaryFrame::SHINY : SummaryFrame::NORMAL)){
            return "The wrong frame.";
        }
        return true;
    }

private:
    bool m_shiny;
};

//  The gender with the name that was read: also of a Nidoran, which has no
//  symbol there, and never a guess.
class Test_SummaryGender : public ImageUnitTest{
public:
    Test_SummaryGender(
        const std::string& image, const std::string& name, bool shiny, std::optional<SummaryGender> expected
    )
        : ImageUnitTest("PokemonFRLG::SummaryKindReader - gender - " + name + " - " + image, {image})
        , m_name(name)
        , m_shiny(shiny)
        , m_expected(expected)
    {}
    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope&, const std::vector<ImageRGB32>& images
    ) const override{
        PokemonFRLG_Stats stats;
        StatsReader(COLOR_RED).read_page1(logger, Language::English, images[0], stats);
        stats.name = m_name;
        if (read_summary_gender(images[0], stats, m_shiny) != m_expected){
            return "The wrong gender.";
        }
        return true;
    }

private:
    std::string m_name;
    bool m_shiny;
    std::optional<SummaryGender> m_expected;
};

}   //  namespace

void add_tests_SummaryKindReader(UnitTestDatabase& database){
    database.add<Test_SummaryKindReader>();
    const std::string page1 = "PokemonFRLG/StatsReader/Page1/";
    database.add<Test_SummaryGender>(page1 + "nidoran_m_eng.png", "nidoran-m", true, SummaryGender::Male);
    database.add<Test_SummaryGender>(page1 + "nidoran_m_eng.png", "nidoran-f", true, std::nullopt);
    database.add<Test_SummaryGender>(page1 + "nidoran_m_eng.png", "", true, std::nullopt);
    database.add<Test_SummaryGender>(page1 + "magnemite_usb3_eng.png", "magnemite", true, std::nullopt);
    database.add<Test_SummaryGender>(page1 + "nidoqueen_hd60pro_eng.png", "nidoqueen", false, SummaryGender::Female);
    database.add<Test_SummaryGender>(page1 + "nidoking_hd60pro_eng.png", "nidoking", false, SummaryGender::Male);
    //  (Another page, with the same picture on it. There is none of the first.)
    database.add<Test_SummaryGender>(
        "PokemonFRLG/StatsReader/Page2/nidoranf_1_eng.jpg", "nidoran-f", false, SummaryGender::Female
    );
    for (const char* name : {
        "abra_1_deu", "arbok_hd60pro_eng", "bulbasaur_1_eng", "bulbasaur_1_fra", "bulbasaur_1_jpn",
        "deoxys_1_jpn", "dragonite_hd60pro_eng", "horsea_1_deu", "magikarp_1_spa", "moltres_1_eng",
        "pidgey_1_ita", "unown_h_eng", "venonat_4k_eng",
    }){
        database.add<Test_SummaryKindReaderImage>(page1 + name + ".png", false);
    }
    for (const char* name : {
        "dragonite_usb3_eng", "gengar_usb3_eng", "magnemite_usb3_eng", "mewtwo_usb3_eng", "nidoran_m_eng",
        "unown_ex_eng", "unown_qu_eng",
    }){
        database.add<Test_SummaryKindReaderImage>(page1 + name + ".png", true);
    }
}


}
}
}

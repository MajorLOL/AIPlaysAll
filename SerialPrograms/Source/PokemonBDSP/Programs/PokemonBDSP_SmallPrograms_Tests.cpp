/*  BDSP Small Programs Tests
 *
 *  From: AIPlaysAll
 *
 */

#include <string>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "PokemonBDSP/Programs/Farming/PokemonBDSP_DailyLottery.h"
#include "PokemonBDSP/Programs/ShinyHunting/PokemonBDSP_FossilReset.h"
#include "PokemonBDSP/Programs/ShinyHunting/PokemonBDSP_RoamerHunt.h"
#include "Tests/ImageUnitTest.h"
#include "PokemonBDSP_SmallPrograms_Tests.h"

//  After the headers of the RNG programs: they have members called "slots", which Qt has a macro for.
#include <QDateTime>

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


namespace{


class Test_LotteryTime : public UnitTest{
public:
    Test_LotteryTime()
        : UnitTest("PokemonBDSP::DailyLottery - NextDraw")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        struct Case{
            const char* now;
            int hour;
            int minute;
            const char* expected;
        };
        const Case CASES[] = {
            {"2026-12-27T14:30:00", 0, 10, "2026-12-28T00:10:00"},
            {"2026-12-27T23:59:59", 0, 10, "2026-12-28T00:10:00"},
            //  Already past midnight: this day has had its draw.
            {"2026-12-28T00:05:00", 0, 10, "2026-12-29T00:10:00"},
            {"2026-12-28T00:10:03", 0, 10, "2026-12-29T00:10:00"},
            {"2026-12-28T03:00:00", 8, 30, "2026-12-29T08:30:00"},
            {"2026-12-28T20:00:00", 8, 30, "2026-12-29T08:30:00"},
            {"2026-12-31T12:00:00", 0, 0, "2027-01-01T00:00:00"},
            {"2028-02-28T12:00:00", 0, 10, "2028-02-29T00:10:00"},
        };
        for (const Case& item : CASES){
            const QDateTime next = next_lottery_draw(
                QDateTime::fromString(item.now, Qt::ISODate), item.hour, item.minute
            );
            const std::string actual = next.toString(Qt::ISODate).toStdString();
            if (actual != item.expected){
                return std::string("After ") + item.now + ": " + actual + " instead of " + item.expected + ".";
            }
        }
        return true;
    }
};


class Test_LotteryTexts : public UnitTest{
public:
    Test_LotteryTexts()
        : UnitTest("PokemonBDSP::DailyLottery - Texts")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        LotteryTexts texts;
        if (texts.picture()){
            return "There is a picture without any text box.";
        }
        //  Each "text" is a dark block at another place in the box.
        auto screen = [](size_t text){
            ImageRGB32 image(1280, 720);
            image.fill(0xffffffff);
            for (size_t y = 620; y < 650; y++){
                for (size_t x = 300 + 40 * text; x < 420 + 40 * text; x++){
                    image.pixel(x, y) = 0xff202020;
                }
            }
            return image;
        };
        texts.add(screen(0));
        texts.add(screen(0));
        texts.add(screen(1));
        texts.add(screen(1));
        texts.add(screen(0));
        if (texts.size() != 3){
            return std::to_string(texts.size()) + " texts instead of 3.";
        }
        const size_t height = texts.picture().height();
        for (size_t c = 0; c < 40; c++){
            texts.add(screen(c % 10));
        }
        if (texts.size() != 14 || texts.picture().height() != height / 3 * 14){
            return "Too many texts were kept: " + std::to_string(texts.size()) + ".";
        }
        return true;
    }
};


class Test_Sparkle : public UnitTest{
public:
    Test_Sparkle()
        : UnitTest("PokemonBDSP::FossilReset - Sparkle")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  The test pictures of the summary have 0.100 to 0.101 with a sparkle, and 0 without.
        if (judge_sparkle(0.10) != SummarySparkle::Shiny || judge_sparkle(0.06) != SummarySparkle::Shiny){
            return "A sparkle was missed.";
        }
        if (judge_sparkle(0) != SummarySparkle::NotShiny || judge_sparkle(0.002) != SummarySparkle::NotShiny){
            return "Not shiny was not seen as such.";
        }
        if (judge_sparkle(0.01) != SummarySparkle::Doubt || judge_sparkle(0.045) != SummarySparkle::Doubt){
            return "A doubt was not seen as such.";
        }
        if (judge_sparkle(-1) != SummarySparkle::Unreadable){
            return "An unreadable page was not seen as such.";
        }
        return true;
    }
};


class Test_FindRoamer : public UnitTest{
public:
    Test_FindRoamer()
        : UnitTest("PokemonBDSP::RoamerHunt - FindRoamer")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::string either = find_roamer({"mesprit"}, Roamer::Either) + find_roamer({"cresselia"}, Roamer::Either);
        if (either != "mesprit" "cresselia"){
            return "Either: \"" + either + "\".";
        }
        if (find_roamer({"mesprit"}, Roamer::Mesprit) != "mesprit"
            || find_roamer({"cresselia"}, Roamer::Cresselia) != "cresselia"
        ){
            return "The wanted roamer was missed.";
        }
        if (!find_roamer({"mesprit"}, Roamer::Cresselia).empty()
            || !find_roamer({"cresselia"}, Roamer::Mesprit).empty()
            || !find_roamer({}, Roamer::Either).empty()
            || !find_roamer({"onix", "bidoof"}, Roamer::Either).empty()
        ){
            return "Another Pokemon was taken for the roamer.";
        }
        return true;
    }
};


class Test_WildName : public ImageUnitTest{
public:
    Test_WildName(const std::string& image, std::string expected)
        : ImageUnitTest("PokemonBDSP::RoamerHunt - WildName - " + image, {image})
        , m_expected(std::move(expected))
    {
        //  Plus the PaddleOCR (ONNX) recognition session and its working set.
        m_memory += PADDLE_OCR_SINGLE_LINE_MEMORY_ESTIMATE;
    }
    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope&, const std::vector<ImageRGB32>& images
    ) const override{
        std::string actual;
        for (const std::string& name : read_wild_name(logger, Language::English, images[0])){
            actual += (actual.empty() ? "" : " ") + name;
        }
        if (actual != m_expected){
            return "Read \"" + actual + "\" instead of \"" + m_expected + "\".";
        }
        return true;
    }

private:
    const std::string m_expected;
};


}


void add_tests_SmallPrograms(UnitTestDatabase& database){
    database.add<Test_LotteryTime>();
    database.add<Test_LotteryTexts>();
    database.add<Test_Sparkle>();
    database.add<Test_FindRoamer>();
    database.add<Test_WildName>("PokemonBDSP/MenuDetector/NotMenu_Battle.png", "onix");
}


}
}
}

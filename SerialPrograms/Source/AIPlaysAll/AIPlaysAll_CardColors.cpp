/*  AIPlaysAll Card Colors
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <cmath>
#include <cstdio>
#include <QColor>
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Logging/Logger.h"
#include "AIPlaysAll_CardColors.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using NintendoSwitch::CaptureCardColorPage;
using NintendoSwitch::capture_card_read_page;
using NintendoSwitch::capture_card_other_page;
using NintendoSwitch::capture_card_match;

namespace{

std::string number(double v, int precision){
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.*f", precision, v);
    return buf;
}

//  The profiles that show the colors as they are: the picture of the
//  console itself, an undistorted card, and an Elgato.
bool is_true_profile(const std::string& label){
    return label == "Reference" || label == "Console-Screenshot" || label == "Win-Elgato";
}

}



void CardColorCheck::start(double now){
    m_step = Step::FIRST;
    m_last_look = now - 1.0;
    m_second_since = now;
    m_first = CaptureCardColorPage();
    m_candidate = CaptureCardColorPage();
    m_candidate_seen = 0;
    m_result = NintendoSwitch::CaptureCardColorResult();
    global_logger_tagged().log("Card colors: started. " + NintendoSwitch::capture_card_profiles_source());
}
void CardColorCheck::stop(){
    if (m_step == Step::FIRST || m_step == Step::SECOND){
        global_logger_tagged().log("Card colors: closed before the end.");
    }
    m_step = Step::OFF;
}

bool CardColorCheck::look(const QImage& picture, double now){
    if (m_step != Step::FIRST && m_step != Step::SECOND){
        return false;
    }
    if (picture.isNull()){
        return look(ImageViewRGB32(), now);
    }
    //  The page's picture is ARGB32 already; anything else is made so.
    if (picture.format() == QImage::Format_ARGB32 || picture.format() == QImage::Format_RGB32){
        return look(ImageViewRGB32((uint32_t*)picture.constBits(), (size_t)picture.bytesPerLine(), (size_t)picture.width(), (size_t)picture.height()), now);
    }
    const QImage argb = picture.convertToFormat(QImage::Format_ARGB32);
    return look(ImageViewRGB32((uint32_t*)argb.constBits(), (size_t)argb.bytesPerLine(), (size_t)argb.width(), (size_t)argb.height()), now);
}

bool CardColorCheck::look(const ImageViewRGB32& picture, double now){
    if (m_step != Step::FIRST && m_step != Step::SECOND){
        return false;
    }
    if (m_step == Step::SECOND && now - m_second_since >= SECOND_PAGE_TIMEOUT){
        finish(false);
        return true;
    }
    if (now - m_last_look < 0.25){
        return false;
    }
    m_last_look = now;
    if (!picture || picture.width() == 0 || picture.height() == 0){
        return false;
    }
    const CaptureCardColorPage page = capture_card_read_page(picture);
    if (!page.found){
        m_candidate_seen = 0;
        return false;
    }
    //  The same page on two pictures in a row: the list is not scrolling.
    if (m_candidate_seen > 0 && m_candidate.switch2 == page.switch2 && m_candidate.up == page.up){
        m_candidate_seen++;
    }else{
        m_candidate_seen = 1;
    }
    m_candidate = page;
    if (m_candidate_seen < 2){
        return false;
    }
    if (m_step == Step::FIRST){
        m_first = page;
        m_step = Step::SECOND;
        m_second_since = now;
        m_candidate_seen = 0;
        global_logger_tagged().log(
            std::string("Card colors: read the ") + (page.up ? "Up" : "Down") + " rows on " +
            (page.switch2 ? "Switch 2" : "Switch 1") + "; waiting for the other end of the list."
        );
        return true;
    }
    if (capture_card_other_page(m_first, page)){
        m_candidate = page;
        finish(true);
        return true;
    }
    return false;
}

void CardColorCheck::finish(bool both){
    m_result = capture_card_match(m_first, both ? &m_candidate : nullptr);
    m_step = Step::DONE;
    std::string text = "Card colors: ";
    if (m_result.matched){
        //  Not the word "error": the output log would count the line as one
        //  (AIPlaysAll_Language.cpp), and so would Copy for Claude.
        text += "the card shows the colors as \"" + m_result.label + "\" (" + number(m_result.error, 2) + " levels off";
    }else{
        text += "no known profile (closest \"" + m_result.label + "\", " + number(m_result.error, 2) + " levels off";
    }
    text += ", " + std::to_string(m_result.colors) + " colors on " + m_result.console + ").";
    for (size_t i = 0; i < m_result.ranking.size() && i < 3; i++){
        text += "\n    " + m_result.ranking[i].second + ": " + number(m_result.ranking[i].first, 2) + " levels";
    }
    if (!m_result.matched){
        text += "\n    Fitted transform, for color_profile_to_transform.json:\n    " + m_result.raw_transform;
    }
    global_logger_tagged().log(text, m_result.matched ? COLOR_BLUE : COLOR_ORANGE);
}

bool CardColorCheck::true_colors() const{
    return m_step == Step::DONE && m_result.matched && is_true_profile(m_result.label);
}



int card_color_tests(QStringList& report){
    int failures = 0;
    auto check = [&](bool ok, const QString& what){
        if (!ok){
            failures++;
            report += "FAILED: card colors: " + what;
        }
    };
    using NintendoSwitch::capture_card_test_page;

    //  Both pages, on both consoles, at the size of the page's picture and at 1080p.
    for (bool switch2 : {false, true}){
        for (bool up : {true, false}){
            for (size_t width : {(size_t)640, (size_t)1920}){
                const ImageRGB32 image = capture_card_test_page(switch2, up, width, width * 9 / 16, "Win-Elgato");
                const CaptureCardColorPage page = capture_card_read_page(image);
                const QString what = QString(switch2 ? "Switch 2" : "Switch 1") + (up ? " up" : " down") + " at " + QString::number(width);
                check(page.found, what + " is the picker");
                check(page.switch2 == switch2 && page.up == up, what + " is that page");
            }
        }
    }
    //  A dark screen is flat but not the picker.
    {
        ImageRGB32 dark(640, 360);
        dark.fill(0xff101010);
        check(!capture_card_read_page(dark).found, "a dark screen is not the picker");
    }

    //  The whole check: first page, scrolling (nothing), the other page.
    struct Case{
        const char* profile;
        bool true_colors;
    };
    for (const Case& c : {Case{"Win-Elgato", true}, Case{"Win-CheapCard-HighContrast", false}, Case{"Mac-Mirabox", false}}){
        const QString name = c.profile;
        CardColorCheck check_run;
        check_run.start(0);
        //  As the page has them: a 1080p picture made smaller, as a QImage.
        const ImageRGB32 up_1080 = capture_card_test_page(false, true, 1920, 1080, c.profile);
        const ImageRGB32 down_1080 = capture_card_test_page(false, false, 1920, 1080, c.profile);
        const QImage up = QImage((const uchar*)up_1080.data(), 1920, 1080, (qsizetype)up_1080.bytes_per_row(), QImage::Format_ARGB32)
            .scaledToWidth(640, Qt::FastTransformation);
        const QImage down = QImage((const uchar*)down_1080.data(), 1920, 1080, (qsizetype)down_1080.bytes_per_row(), QImage::Format_ARGB32)
            .scaledToWidth(640, Qt::FastTransformation);
        QImage dark(640, 360, QImage::Format_RGB32);
        dark.fill(QColor(16, 16, 16));
        double t = 0;
        for (int i = 0; i < 4; i++){
            t += 0.3;
            (void)check_run.look(up, t);
        }
        check(check_run.step() == CardColorCheck::Step::SECOND, name + ": the first page is read");
        t += 0.3;
        (void)check_run.look(dark, t);
        check(check_run.step() == CardColorCheck::Step::SECOND, name + ": not done while scrolling");
        for (int i = 0; i < 4; i++){
            t += 0.3;
            (void)check_run.look(down, t);
        }
        check(check_run.step() == CardColorCheck::Step::DONE, name + ": done with the other page");
        check(check_run.result().colors == 60, name + ": with all 60 colors");
        check(check_run.result().matched && check_run.result().label == c.profile,
            name + ": named (got " + QString::fromStdString(check_run.result().label) + ")");
        check(check_run.true_colors() == c.true_colors, name + ": true colors or not");
    }

    //  The other page never comes: the answer with one page.
    {
        CardColorCheck check_run;
        check_run.start(0);
        const ImageRGB32 up = capture_card_test_page(true, true, 640, 360, "Reference");
        double t = 0;
        for (int i = 0; i < 4; i++){
            t += 0.3;
            (void)check_run.look(up, t);
        }
        t += CardColorCheck::SECOND_PAGE_TIMEOUT + 1;
        (void)check_run.look(up, t);
        check(check_run.step() == CardColorCheck::Step::DONE, "one page after the time is up");
        check(check_run.result().colors == 30 && check_run.result().console == "Switch 2", "with 30 colors, on the Switch 2");
    }
    return failures;
}


}
}

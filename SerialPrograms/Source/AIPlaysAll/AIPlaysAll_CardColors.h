/*  AIPlaysAll Card Colors
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  "Check the colors" on the picture of the page with the programs: Pokemon
 *  Automation's Capture Card Calibration (NintendoSwitch/DevPrograms, PA pull
 *  request #1960) for everyone, not only under Developer Tools. The Switch shows
 *  the color picker of the background of a user icon (a grid of flat colors);
 *  the check reads both pages of it from the picture that the page already
 *  shows, and says whether the card shows the colors as they are (a known
 *  profile, such as an Elgato) or shifts them (a cheap card, high contrast, a
 *  green shift), which can make programs that look at colors miss things.
 *
 *  It needs no program and no board: the person scrolls on the Switch. Only for
 *  the Switch 1 and the Switch 2; experimental, not tried on a card yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_CardColors_H
#define PokemonAutomation_AIPlaysAll_CardColors_H

#include <QImage>
#include <QString>
#include <QStringList>
#include "NintendoSwitch/DevPrograms/CaptureCardCalibration.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


class CardColorCheck{
public:
    enum class Step{
        OFF,        //  not started, or closed
        FIRST,      //  waiting for the color picker
        SECOND,     //  one page read: waiting for the other end of the list
        DONE,       //  the answer is there
    };

    //  "now" in seconds, on any clock that goes up.
    void start(double now);
    void stop();
    Step step() const{ return m_step; }

    //  The newest picture of the card. It is read at most four times a second
    //  (a 1080p picture or the small one of the page: the places scale).
    //  Returns true when the step changed.
    bool look(const QImage& picture, double now);
    bool look(const ImageViewRGB32& picture, double now);

    //  When the second page does not come: the answer with one page.
    static constexpr double SECOND_PAGE_TIMEOUT = 120.0;

    //  The page that was read first (FIRST is over).
    bool switch2() const{ return m_first.switch2; }
    bool first_up() const{ return m_first.up; }
    //  The answer (DONE).
    const NintendoSwitch::CaptureCardColorResult& result() const{ return m_result; }
    //  The colors are as a known card shows them and close to the real ones
    //  (an Elgato, the console's own screenshot), or shifted.
    bool true_colors() const;

private:
    void finish(bool both);

private:
    Step m_step = Step::OFF;
    double m_last_look = -1e9;
    double m_second_since = 0;
    NintendoSwitch::CaptureCardColorPage m_first;
    NintendoSwitch::CaptureCardColorPage m_candidate;
    int m_candidate_seen = 0;
    NintendoSwitch::CaptureCardColorResult m_result;
};


//  The checks of the program's own tests (--self-test, own_tests).
int card_color_tests(QStringList& report);


}
}
#endif

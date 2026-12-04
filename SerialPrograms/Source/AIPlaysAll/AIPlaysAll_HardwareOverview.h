/*  AIPlaysAll Hardware Overview
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the hardware measured at the start of the last program (the wait
 *  times, AIPlaysAll_WaitTimes.h) as one overview: each part with its value
 *  and a rating Good, Fair or Poor, and which of the two, the computer or the
 *  capture card, is most likely the cause when something is slow.
 *
 *  The self-test shows it at the top of its list (in colour) and puts it in
 *  its report and JSON; "Copy for Claude" puts it in the debug report. So a
 *  tester's report says at once whether the computer or the card is slow.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_HardwareOverview_H
#define PokemonAutomation_AIPlaysAll_HardwareOverview_H

#include <vector>
#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace PokemonAutomation{
namespace AIPlaysAll{


enum class HardwareRating{
    UNKNOWN,    //  Not measured (the processor's load outside Windows).
    GOOD,
    FAIR,       //  It works, but worth a look.
    POOR,       //  This makes the programs slow or stuck.
};

//  "good", "fair", "poor", "unknown" (the JSON), "GOOD", ... (the text).
const char* hardware_rating_code(HardwareRating rating);

enum class HardwarePart{
    CAPTURE_CARD,
    COMPUTER,
};

struct HardwareRow{
    HardwarePart part = HardwarePart::COMPUTER;
    QString name;           //  English: "Frames a second".
    QString value;          //  "60 fps", "12 ms", "1920x1080": the same in every language.
    QString good_when;      //  English: what Good is ("50 to 65").
    HardwareRating rating = HardwareRating::UNKNOWN;
};

struct HardwareOverview{
    bool measured = false;      //  Something was measured.
    QString date;
    QString program;
    double factor = 1.0;        //  The wait times' factor for this hardware.
    std::vector<HardwareRow> rows;
    HardwareRating card = HardwareRating::UNKNOWN;      //  The worst of the card's rows.
    HardwareRating computer = HardwareRating::UNKNOWN;  //  The worst of the computer's rows.
    HardwareRating overall = HardwareRating::UNKNOWN;   //  From the factor.
    //  The card sends more than 65 frames a second and the computer is slow to
    //  get them: the computer looks slow, but the card's setting is the cause.
    bool too_many_frames = false;

    //  Which one is most likely the cause, in English and in the language of
    //  the program.
    QString cause_en() const;
    QString cause_shown() const;

    //  English lines for a report (the self-test's text, "Copy for Claude"),
    //  each with its rating first.
    QStringList text_lines() const;
    //  For the self-test's list, in the language of the program, with the
    //  colours given for Good, Fair, Poor and not known.
    QString html(const QString& good, const QString& fair, const QString& poor, const QString& unknown) const;
    //  The rows with their ratings, for the JSON of the self-test.
    QJsonObject json() const;
};

//  From "hardware" in AIPlaysAll-WaitTimes.json (empty: not measured).
HardwareOverview hardware_overview(const QJsonObject& hardware);

//  That "hardware" of the settings folder (with a slash at the end; empty:
//  the program's own).
QJsonObject last_hardware_measurement(const QString& settings_folder = QString());

//  The unit test of the ratings (the self-test's "own checks"). 0: all good.
int hardware_overview_tests(QStringList& report);


}
}
#endif

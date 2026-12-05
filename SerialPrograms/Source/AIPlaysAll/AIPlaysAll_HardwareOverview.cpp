/*  AIPlaysAll Hardware Overview
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include "CommonFramework/GlobalAutoPaths.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_HardwareOverview.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

namespace{

//  The lines between Good, Fair and Poor. They follow the advice of the wait
//  times (AIPlaysAll_WaitTimes.cpp: hardware_advice() and hardware_factor()),
//  so a part that gets advice there is Fair or Poor here.
const double FPS_POOR_BELOW = 25;       //  "low_fps"
const double FPS_GOOD_FROM = 50;        //  The card advice on the page of the programs: under 50 is worth a look.
//  More frames than that is never rated lower: a computer that cannot keep
//  up with them shows in "Time to get a picture" (and "fps_high" names it).
const double FPS_HIGH_ABOVE = 65;       //  "fps_high" above it (with a slow computer).
const double CONVERT_GOOD_UP_TO = 15;   //  The factor grows from here.
const double CONVERT_FAIR_UP_TO = 25;   //  "slow_convert" above it.
const double AGE_GOOD_UP_TO = 80;
const double AGE_FAIR_UP_TO = 150;      //  "late_picture" above it.
const double BUSY_GOOD_UP_TO = 60;
const double BUSY_FAIR_UP_TO = 85;      //  "cpu_busy" above it.
const int THREADS_FAIR_UP_TO = 4;       //  The factor grows a little at 4 or fewer.
const double FACTOR_GOOD_UP_TO = 1.1;
const double FACTOR_FAIR_UP_TO = 1.5;

const char* const WAIT_TIMES_FILE = "AIPlaysAll-WaitTimes.json";

//  UNKNOWN counts as GOOD when two are compared: what is not known is not a cause.
int weight(HardwareRating rating){
    switch (rating){
    case HardwareRating::FAIR:  return 1;
    case HardwareRating::POOR:  return 2;
    default:                    return 0;
    }
}
HardwareRating worse(HardwareRating a, HardwareRating b){
    if (a == HardwareRating::UNKNOWN){
        return b;
    }
    if (b == HardwareRating::UNKNOWN){
        return a;
    }
    return weight(b) > weight(a) ? b : a;
}

QString number(double value){
    return QString::number(value, 'f', 0);
}

const char* rating_word(HardwareRating rating){
    switch (rating){
    case HardwareRating::GOOD:  return "Good";
    case HardwareRating::FAIR:  return "Fair";
    case HardwareRating::POOR:  return "Poor";
    default:                    return "Not known";
    }
}
const char* part_word(HardwarePart part){
    return part == HardwarePart::CAPTURE_CARD ? "Capture card" : "Computer";
}

const char* cause_text(const HardwareOverview& overview){
    if (!overview.measured){
        return "";
    }
    const int card = weight(overview.card);
    const int computer = weight(overview.computer);
    if (overview.too_many_frames){
        return "Most likely cause: the capture card sends more frames than this computer keeps up with. Set it to 60 frames a second under the video.";
    }
    if (card == 0 && computer == 0){
        return "The computer and the capture card are fast enough: when a program is slow or stuck, the hardware is not the cause.";
    }
    if (card > computer){
        return "Most likely cause: the capture card or its settings.";
    }
    if (computer > card){
        return "Most likely cause: the computer.";
    }
    return "Both the computer and the capture card are worth a look.";
}

}   //  namespace


const char* hardware_rating_code(HardwareRating rating){
    switch (rating){
    case HardwareRating::GOOD:  return "good";
    case HardwareRating::FAIR:  return "fair";
    case HardwareRating::POOR:  return "poor";
    default:                    return "unknown";
    }
}


HardwareOverview hardware_overview(const QJsonObject& hardware){
    HardwareOverview overview;
    if (hardware.isEmpty()){
        return overview;
    }
    overview.measured = true;
    overview.date = hardware.value("date").toString();
    overview.program = hardware.value("program").toString();
    overview.factor = hardware.value("factor").toDouble(1.0);

    auto add = [&](HardwarePart part, const char* name, const QString& value, const char* good_when, HardwareRating rating){
        HardwareRow row;
        row.part = part;
        row.name = QString::fromUtf8(name);
        row.value = value;
        row.good_when = QString::fromUtf8(good_when);
        row.rating = rating;
        overview.rows.push_back(row);
        if (part == HardwarePart::CAPTURE_CARD){
            overview.card = worse(overview.card, rating);
        }else{
            overview.computer = worse(overview.computer, rating);
        }
    };

    //  The capture card.
    const bool picture = hardware.value("picture").toBool();
    const int width = hardware.value("width").toInt();
    const int height = hardware.value("height").toInt();
    if (!picture){
        add(HardwarePart::CAPTURE_CARD, "Picture", tr_ui("none"), "1080p", HardwareRating::POOR);
    }else{
        add(HardwarePart::CAPTURE_CARD, "Picture", QString("%1x%2").arg(width).arg(height), "1080p",
            height > 1080 || height < 720 ? HardwareRating::FAIR : HardwareRating::GOOD
        );
        const double fps = hardware.value("fps").toDouble();
        add(HardwarePart::CAPTURE_CARD, "Frames a second", number(fps) + " fps", ">= 50 fps",
            fps <= 0 ? HardwareRating::UNKNOWN :
            fps < FPS_POOR_BELOW ? HardwareRating::POOR :
            fps < FPS_GOOD_FROM ? HardwareRating::FAIR : HardwareRating::GOOD
        );
        const double age = hardware.value("age_ms").toDouble();
        add(HardwarePart::CAPTURE_CARD, "Age of the picture", number(age) + " ms", "<= 80 ms",
            age <= 0 ? HardwareRating::UNKNOWN :
            age <= AGE_GOOD_UP_TO ? HardwareRating::GOOD :
            age <= AGE_FAIR_UP_TO ? HardwareRating::FAIR : HardwareRating::POOR
        );
    }

    //  The computer.
    if (picture){
        const double convert = hardware.value("convert_ms").toDouble();
        add(HardwarePart::COMPUTER, "Time to get a picture", QString::number(convert, 'f', 1) + " ms", "<= 15 ms",
            convert <= CONVERT_GOOD_UP_TO ? HardwareRating::GOOD :
            convert <= CONVERT_FAIR_UP_TO ? HardwareRating::FAIR : HardwareRating::POOR
        );
        //  As "fps_high" of the wait times' advice.
        overview.too_many_frames = hardware.value("fps").toDouble() > FPS_HIGH_ABOVE && convert > CONVERT_GOOD_UP_TO;
    }
    const double busy = hardware.value("cpu_busy").toDouble(-1);
    add(HardwarePart::COMPUTER, "Processor load", busy < 0 ? QString("-") : number(busy) + "%", "<= 60%",
        busy < 0 ? HardwareRating::UNKNOWN :
        busy <= BUSY_GOOD_UP_TO ? HardwareRating::GOOD :
        busy <= BUSY_FAIR_UP_TO ? HardwareRating::FAIR : HardwareRating::POOR
    );
    const int threads = hardware.value("threads").toInt();
    const QString cpu = hardware.value("cpu").toString().trimmed();
    QString processor = cpu;
    if (threads > 0){
        processor += (processor.isEmpty() ? QString() : ", ") + tr_ui("%1 threads").arg(threads);
    }
    add(HardwarePart::COMPUTER, "Processor", processor.isEmpty() ? QString("-") : processor, "> 4 threads",
        threads <= 0 ? HardwareRating::UNKNOWN :
        threads <= THREADS_FAIR_UP_TO ? HardwareRating::FAIR : HardwareRating::GOOD
    );

    overview.overall =
        overview.factor <= FACTOR_GOOD_UP_TO ? HardwareRating::GOOD :
        overview.factor <= FACTOR_FAIR_UP_TO ? HardwareRating::FAIR : HardwareRating::POOR;
    return overview;
}


QString HardwareOverview::cause_en() const{
    return QString::fromUtf8(cause_text(*this));
}
QString HardwareOverview::cause_shown() const{
    const char* text = cause_text(*this);
    return *text == 0 ? QString() : tr_ui(text);
}

QStringList HardwareOverview::text_lines() const{
    QStringList lines;
    if (!measured){
        lines += "Hardware: not measured yet (it is measured at the start of each program).";
        return lines;
    }
    lines += QString("Hardware, measured %1 at the start of %2: the programs wait x%3 as long [%4].").arg(
        date.isEmpty() ? QString("?") : date,
        program.isEmpty() ? QString("a program") : program,
        QString::number(factor, 'f', 2),
        QString::fromLatin1(hardware_rating_code(overall)).toUpper()
    );
    for (const HardwareRow& row : rows){
        lines += QString("  [%1] %2, %3: %4 (good: %5)").arg(
            QString::fromLatin1(hardware_rating_code(row.rating)).toUpper(),
            QString::fromUtf8(part_word(row.part)), row.name, row.value, row.good_when
        );
    }
    lines += "  " + cause_en();
    return lines;
}

QString HardwareOverview::html(const QString& good, const QString& fair, const QString& poor, const QString& unknown) const{
    auto color = [&](HardwareRating rating){
        switch (rating){
        case HardwareRating::GOOD:  return good;
        case HardwareRating::FAIR:  return fair;
        case HardwareRating::POOR:  return poor;
        default:                    return unknown;
        }
    };
    auto badge = [&](HardwareRating rating){
        return "<b style='color:" + color(rating) + "'>&#9679; " + tr_ui(rating_word(rating)).toHtmlEscaped() + "</b>";
    };
    QString html = "<p><b>" + tr_ui("Hardware").toHtmlEscaped() + "</b>";
    if (!measured){
        html += "<br>" + tr_ui("Not measured yet: it is measured at the start of each program (Settings, \"Wait times\" on Automatic).").toHtmlEscaped() + "</p>";
        return html;
    }
    html += " <span style='color:" + unknown + "'>" + tr_ui("measured %1 at the start of %2").arg(
        date, program.isEmpty() ? QString("?") : program
    ).toHtmlEscaped() + "</span></p>";

    //  The two parts first, each with its worst row: that is what a look at a
    //  tester's report needs.
    html += "<table cellspacing='0' cellpadding='4'>";
    html += "<tr><td>" + badge(card) + "</td><td><b>" + tr_ui(part_word(HardwarePart::CAPTURE_CARD)).toHtmlEscaped() + "</b></td>"
            "<td>" + badge(computer) + "</td><td><b>" + tr_ui(part_word(HardwarePart::COMPUTER)).toHtmlEscaped() + "</b></td>"
            "<td>" + badge(overall) + "</td><td><b>" + tr_ui("Wait times x%1").arg(QString::number(factor, 'f', 2)).toHtmlEscaped() + "</b></td></tr>";
    html += "</table>";

    html += "<table cellspacing='0' cellpadding='3'>";
    for (const HardwareRow& row : rows){
        html += "<tr><td valign='top'>" + badge(row.rating) + "</td>"
            "<td>" + tr_ui(part_word(row.part)).toHtmlEscaped() + "</td>"
            "<td><b>" + tr_ui(row.name).toHtmlEscaped() + "</b></td>"
            "<td>" + row.value.toHtmlEscaped() + "</td>"
            "<td style='color:" + unknown + "'>" + tr_ui("good: %1").arg(row.good_when).toHtmlEscaped() + "</td></tr>";
    }
    html += "</table>";
    const HardwareRating worst = worse(card, computer);
    html += "<p><b style='color:" + color(worst == HardwareRating::UNKNOWN ? HardwareRating::GOOD : worst) + "'>" +
        cause_shown().toHtmlEscaped() + "</b></p>";
    return html;
}

QJsonObject HardwareOverview::json() const{
    QJsonObject object;
    object["measured"] = measured;
    if (!measured){
        return object;
    }
    object["date"] = date;
    object["program"] = program;
    object["factor"] = factor;
    object["overall"] = QString::fromLatin1(hardware_rating_code(overall));
    object["capture_card"] = QString::fromLatin1(hardware_rating_code(card));
    object["computer"] = QString::fromLatin1(hardware_rating_code(computer));
    object["cause"] = cause_en();
    QJsonArray list;
    for (const HardwareRow& row : rows){
        QJsonObject entry;
        entry["part"] = row.part == HardwarePart::CAPTURE_CARD ? "capture_card" : "computer";
        entry["name"] = row.name;
        entry["value"] = row.value;
        entry["good"] = row.good_when;
        entry["rating"] = QString::fromLatin1(hardware_rating_code(row.rating));
        list.append(entry);
    }
    object["rows"] = list;
    return object;
}


QJsonObject last_hardware_measurement(const QString& settings_folder){
    const QString folder = settings_folder.isEmpty() ? QString::fromStdString(SETTINGS_PATH()) : settings_folder;
    QFile file(folder + WAIT_TIMES_FILE);
    if (!file.open(QIODevice::ReadOnly)){
        return QJsonObject();
    }
    return QJsonDocument::fromJson(file.readAll()).object().value("hardware").toObject();
}


int hardware_overview_tests(QStringList& report){
    int failures = 0;
    auto check = [&](bool ok, const QString& what){
        if (!ok){
            failures++;
            report += "FAILED: hardware overview: " + what;
        }
    };
    auto rating_of = [](const HardwareOverview& overview, const QString& name){
        for (const HardwareRow& row : overview.rows){
            if (row.name == name){
                return row.rating;
            }
        }
        return HardwareRating::UNKNOWN;
    };

    check(!hardware_overview(QJsonObject()).measured, "nothing measured is said as such");
    check(hardware_overview(QJsonObject()).cause_en().isEmpty(), "no cause without a measurement");

    QJsonObject fast;
    fast["picture"] = true;
    fast["width"] = 1920;
    fast["height"] = 1080;
    fast["fps"] = 60.0;
    fast["convert_ms"] = 6.0;
    fast["age_ms"] = 40.0;
    fast["cpu_busy"] = 20.0;
    fast["threads"] = 16;
    fast["factor"] = 1.0;
    const HardwareOverview good = hardware_overview(fast);
    check(good.measured && good.card == HardwareRating::GOOD && good.computer == HardwareRating::GOOD, "a fast setup is good");
    check(good.overall == HardwareRating::GOOD, "x1 is good");
    check(good.cause_en().contains("not the cause"), "a fast setup is not the cause");

    //  A slow computer with a fine card: the computer.
    QJsonObject slow_pc = fast;
    slow_pc["convert_ms"] = 40.0;
    slow_pc["cpu_busy"] = 95.0;
    slow_pc["factor"] = 1.8;
    const HardwareOverview pc = hardware_overview(slow_pc);
    check(rating_of(pc, "Time to get a picture") == HardwareRating::POOR, "40 ms to get a picture is poor");
    check(rating_of(pc, "Processor load") == HardwareRating::POOR, "95% busy is poor");
    check(pc.card == HardwareRating::GOOD && pc.computer == HardwareRating::POOR, "the computer is the slow part");
    check(pc.cause_en() == "Most likely cause: the computer.", "the computer is named as the cause");
    check(pc.overall == HardwareRating::POOR, "x1.8 is poor");

    //  A card at 4K and 20 fps on a fast computer: the card.
    QJsonObject slow_card = fast;
    slow_card["width"] = 3840;
    slow_card["height"] = 2160;
    slow_card["fps"] = 20.0;
    const HardwareOverview card = hardware_overview(slow_card);
    check(rating_of(card, "Picture") == HardwareRating::FAIR, "4K is fair");
    check(rating_of(card, "Frames a second") == HardwareRating::POOR, "20 fps is poor");
    check(card.cause_en() == "Most likely cause: the capture card or its settings.", "the card is named as the cause");

    //  120 fps: more than needed is never rated lower (build 160 rated 250 fps "Fair").
    QJsonObject high = fast;
    high["fps"] = 120.0;
    check(rating_of(hardware_overview(high), "Frames a second") == HardwareRating::GOOD, "120 fps is good");
    check(hardware_overview(high).card == HardwareRating::GOOD, "120 fps on a fast computer: the card is good");
    QJsonObject fair = fast;
    fair["fps"] = 40.0;
    check(rating_of(hardware_overview(fair), "Frames a second") == HardwareRating::FAIR, "40 fps is fair");
    high["convert_ms"] = 30.0;
    check(hardware_overview(high).cause_en().contains("60 frames a second"), "120 fps on a slow computer: the card's setting is the cause");

    //  No picture: the card is poor; the load outside Windows is not known and not a cause.
    QJsonObject none;
    none["picture"] = false;
    none["cpu_busy"] = -1.0;
    none["threads"] = 8;
    const HardwareOverview blind = hardware_overview(none);
    check(blind.card == HardwareRating::POOR, "no picture is poor");
    check(rating_of(blind, "Processor load") == HardwareRating::UNKNOWN, "an unknown load is not known");
    check(blind.computer == HardwareRating::GOOD, "what is not known does not make the computer worse");
    check(blind.cause_en().contains("capture card"), "no picture names the card");

    //  The text and the JSON.
    const QStringList lines = pc.text_lines();
    check(lines.size() == (int)pc.rows.size() + 2, "one line per part, a title and the cause");
    check(lines.join("\n").contains("[POOR] Computer, Processor load: 95%"), "a line says the part, its rating and its value");
    const QJsonObject json = pc.json();
    check(json.value("computer").toString() == "poor" && json.value("capture_card").toString() == "good", "the JSON has the two parts");
    check(json.value("rows").toArray().size() == (int)pc.rows.size(), "the JSON has every row");
    check(pc.html("#0f0", "#fa0", "#f00", "#888").contains("#f00"), "a poor part is shown in its colour");
    return failures;
}


}
}

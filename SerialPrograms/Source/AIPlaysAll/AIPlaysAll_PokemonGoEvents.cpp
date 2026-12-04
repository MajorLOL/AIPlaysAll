/*  AIPlaysAll Pokemon GO Events (the events of the game, so that the daily run plays when they are on)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See AIPlaysAll_PokemonGoEvents.h.
 *
 */

#include <algorithm>
#include <cmath>
#include <exception>
#include <stdexcept>
#include <utility>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QTime>
#include "AIPlaysAll_PokemonGoEvents.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Events{

namespace{

QDateTime to_local(double moment, const QTimeZone& zone){
    return QDateTime::fromSecsSinceEpoch((qint64)std::floor(moment), zone);
}

//  "2026-12-03T18:00:00.000" in `zone`, or "2026-12-01T21:00:00.000Z" in UTC.  Nothing when it is no such time.
std::optional<QDateTime> read_time(const QJsonValue& value, const QTimeZone& zone){
    if (!value.isString()){
        return std::nullopt;
    }
    static const QRegularExpression pattern("^(\\d{4})-(\\d{2})-(\\d{2})[T ](\\d{2}):(\\d{2})(?::(\\d{2})(?:\\.\\d+)?)?(Z|[+-]00:?00)?$");
    const QRegularExpressionMatch m = pattern.match(value.toString().trimmed());
    if (!m.hasMatch()){
        return std::nullopt;
    }
    const QDate date(m.captured(1).toInt(), m.captured(2).toInt(), m.captured(3).toInt());
    const QTime time(m.captured(4).toInt(), m.captured(5).toInt(), m.captured(6).isEmpty() ? 0 : m.captured(6).toInt());
    if (!date.isValid() || !time.isValid()){
        return std::nullopt;
    }
    const QDateTime out(date, time, m.captured(7).isEmpty() ? zone : QTimeZone::utc());
    if (!out.isValid()){
        return std::nullopt;
    }
    return out;
}

QString hhmm(double moment, const QTimeZone& zone){
    return to_local(moment, zone).toString("HH:mm");
}

bool plays_through(const QString& type){
    return type == "community-day" || type == "pokemon-spotlight-hour";
}

}


bool is_catching(const QString& type, bool has_spawns, double hours){
    if (hours <= 0 || hours > MAX_CATCH_HOURS){
        return false;
    }
    if (plays_through(type)){
        return true;
    }
    //  A short event of its own with more Pokémon on the map (a Hatch Day, a Safari-like afternoon).  Not raids, Max Battles or battles.
    return has_spawns && type == "event";
}


std::vector<Window> parse(const QByteArray& json, const QTimeZone& zone, QString* error){
    std::vector<Window> out;
    QJsonParseError problem;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &problem);
    if (doc.isNull() || !doc.isArray()){
        if (error != nullptr){
            *error = doc.isNull() ? "no JSON (" + problem.errorString() + ")" : QString("no list of events");
        }
        return out;
    }
    for (const QJsonValue& item : doc.array()){
        if (!item.isObject()){
            continue;
        }
        const QJsonObject e = item.toObject();
        const QString id = e.value("eventID").toString();
        const QString name = e.value("name").toString().trimmed();
        const QString type = e.value("eventType").toString();
        const std::optional<QDateTime> start = read_time(e.value("start"), zone);
        const std::optional<QDateTime> end = read_time(e.value("end"), zone);
        if (id.isEmpty() || name.isEmpty() || !start.has_value() || !end.has_value() || *end <= *start){
            continue;
        }
        const bool spawns = e.value("extraData").toObject().value("generic").toObject().value("hasSpawns").toBool(false);
        const double s = (double)start->toSecsSinceEpoch();
        const double t = (double)end->toSecsSinceEpoch();
        //  Community Day over a weekend: "14:00 on Saturday to 17:00 on Sunday" is 14:00 - 17:00 on each day.
        const QDateTime local_start = start->toTimeZone(zone);
        const QDateTime local_end = end->toTimeZone(zone);
        if (plays_through(type) && (t - s) / 3600 > MAX_CATCH_HOURS && local_end.time() > local_start.time()
            && local_start.date().daysTo(local_end.date()) <= 7){
            for (QDate day = local_start.date(); day <= local_end.date(); day = day.addDays(1)){
                Window w;
                w.id = id + "@" + day.toString("yyyy-MM-dd");
                w.name = name;
                w.type = type;
                w.start = (double)QDateTime(day, local_start.time(), zone).toSecsSinceEpoch();
                w.end = (double)QDateTime(day, local_end.time(), zone).toSecsSinceEpoch();
                w.catching = is_catching(type, spawns, (w.end - w.start) / 3600);
                out.push_back(std::move(w));
            }
            continue;
        }
        Window w;
        w.id = id;
        w.name = name;
        w.type = type;
        w.start = s;
        w.end = t;
        w.catching = is_catching(type, spawns, (t - s) / 3600);
        out.push_back(std::move(w));
    }
    std::stable_sort(out.begin(), out.end(), [](const Window& a, const Window& b){ return a.start < b.start; });
    return out;
}


std::optional<Window> catching_now(const std::vector<Window>& windows, double now){
    std::optional<Window> best;
    for (const Window& w : windows){
        if (w.catching && w.start <= now && now < w.end && (!best.has_value() || w.end > best->end)){
            best = w;
        }
    }
    return best;
}

std::optional<Window> next_catching(const std::vector<Window>& windows, double now){
    std::optional<Window> best;
    for (const Window& w : windows){
        if (w.catching && w.start > now && (!best.has_value() || w.start < best->start)){
            best = w;
        }
    }
    return best;
}

QString when(double moment, double now, const QTimeZone& zone){
    const QDateTime m = to_local(moment, zone);
    return m.date() == to_local(now, zone).date() ? m.toString("HH:mm") : m.toString("yyyy-MM-dd HH:mm");
}

QStringList today_notes(const std::vector<Window>& windows, double now, const QTimeZone& zone){
    QStringList out;
    const QDate today = to_local(now, zone).date();
    const double day_start = (double)QDateTime(today, QTime(0, 0), zone).toSecsSinceEpoch();
    const double day_end = (double)QDateTime(today.addDays(1), QTime(0, 0), zone).toSecsSinceEpoch();
    for (const Window& w : windows){
        if (w.end <= day_start || w.start >= day_end){
            continue;
        }
        const QString hours = hhmm(w.start, zone) + "-" + hhmm(w.end, zone);
        if (w.catching){
            out << w.name + " " + hours + " (the daily run plays while it is on)";
        }else if (w.type == "raid-hour" || w.type == "raid-day"){
            out << w.name + " " + hours + " (the bot plays no raids)";
        }else if (w.type == "max-battles" || w.type == "max-mondays"){
            out << w.name + " " + hours + " (the bot plays no Max Battles)";
        }else if (w.type == "event" && w.start >= day_start){
            //  A longer event that begins today (the rest of a week is not told every day).
            out << w.name + " from " + hhmm(w.start, zone) + " until " + when(w.end, now, zone);
        }
    }
    return out;
}


Calendar::Calendar(std::function<QByteArray(const QString& url)> fetch, const QString& folder, std::function<void(const QString&)> log, const QTimeZone& zone)
    : m_fetch(std::move(fetch))
    , m_folder(folder)
    , m_log(std::move(log))
    , m_zone(zone)
{}

void Calendar::use(const QByteArray& data, double fetched){
    QString error;
    std::vector<Window> windows = parse(data, m_zone, &error);
    if (!error.isEmpty()){
        throw std::runtime_error(error.toStdString());
    }
    m_windows = std::move(windows);
    m_fetched = fetched;
}

void Calendar::load_file(){
    m_loaded = true;
    if (m_folder.isEmpty()){
        return;
    }
    QFile file(m_folder + "/" + CACHE_FILE);
    if (!file.open(QIODevice::ReadOnly)){
        return;
    }
    const QJsonObject o = QJsonDocument::fromJson(file.readAll()).object();
    try{
        use(QJsonDocument(o.value("events").toArray()).toJson(QJsonDocument::Compact), o.value("fetched").toDouble());
    }catch (const std::exception&){
        m_windows.clear();
        m_fetched = 0;
    }
}

const std::vector<Window>& Calendar::windows(double now){
    if (!m_loaded){
        load_file();
    }
    if (now - m_fetched < REFRESH_EVERY || now - m_tried < RETRY_AFTER || !m_fetch){
        return m_windows;
    }
    m_tried = now;
    try{
        const QByteArray data = m_fetch(QString::fromLatin1(SOURCE_URL));
        use(data, now);
        if (!m_folder.isEmpty()){
            QJsonObject o;
            o["source"] = QString::fromLatin1(SOURCE_URL);
            o["fetched"] = now;
            o["events"] = QJsonDocument::fromJson(data).array();
            QDir().mkpath(m_folder);
            QSaveFile file(m_folder + "/" + CACHE_FILE);
            if (file.open(QIODevice::WriteOnly)){
                file.write(QJsonDocument(o).toJson(QJsonDocument::Compact));
                (void)file.commit();
            }
        }
        int catching = 0;
        for (const Window& w : m_windows){
            catching += (w.catching && w.end > now) ? 1 : 0;
        }
        if (m_log){
            m_log(QString("events: the calendar of %1 is read: %2 events, %3 to play through").arg(
                QString::fromLatin1(SOURCE_NAME), QString::number(m_windows.size()), QString::number(catching)));
        }
    }catch (const std::exception& e){
        if (m_log){
            m_log(QString("events: the calendar of %1 cannot be read (%2) - %3").arg(
                QString::fromLatin1(SOURCE_NAME), QString::fromUtf8(e.what()),
                m_fetched > 0 ? "the one of " + to_local(m_fetched, m_zone).toString("yyyy-MM-dd HH:mm") + " is used" : QString("no events are known")));
        }
    }
    return m_windows;
}


//  ---- the check

int run_event_checks(QStringList& report){
    int failed = 0;
    int done = 0;
    const auto check = [&](bool ok, const QString& what){
        done++;
        if (!ok){
            failed++;
            report << "FAILED: events: " + what;
        }
    };
    const QTimeZone zone(3600);                         //  one hour east of UTC, no summer time
    const auto at = [&](const char* text){
        const QDateTime read = QDateTime::fromString(QString::fromLatin1(text), "yyyy-MM-dd HH:mm");
        return (double)QDateTime(read.date(), read.time(), zone).toSecsSinceEpoch();
    };
    const QByteArray json = R"([
        {"eventID":"raidhour20261202","name":"Regidrago Raid Hour","eventType":"raid-hour","start":null,"end":null},
        {"eventID":"spot-wimpod","name":"Wimpod Spotlight Hour","eventType":"pokemon-spotlight-hour","start":"2026-12-03T18:00:00.000","end":"2026-12-03T19:00:00.000",
         "extraData":{"generic":{"hasSpawns":true}}},
        {"eventID":"raid-hour-1209","name":"Unannounced Raid Hour","eventType":"raid-hour","start":"2026-12-09T18:00:00.000","end":"2026-12-09T19:00:00.000"},
        {"eventID":"tropical","name":"Tropical Paradise","eventType":"event","start":"2026-12-01T10:00:00.000","end":"2026-12-07T20:00:00.000",
         "extraData":{"generic":{"hasSpawns":true}}},
        {"eventID":"gbl","name":"Great League","eventType":"go-battle-league","start":"2026-12-01T21:00:00.000Z","end":"2026-12-08T21:00:00.000Z"},
        {"eventID":"cd-dec","name":"December Community Day 2026","eventType":"community-day","start":"2026-12-12T14:00:00.000","end":"2026-12-13T17:00:00.000"},
        {"eventID":"hatch","name":"Chingling Hatch Day","eventType":"event","start":"2026-12-26T11:00:00.000","end":"2026-12-26T17:00:00.000",
         "extraData":{"generic":{"hasSpawns":true}}},
        {"eventID":"max","name":"Max Battle Day","eventType":"max-battles","start":"2026-12-09T14:00:00.000","end":"2026-12-09T17:00:00.000"},
        {"eventID":"tour","name":"GO Tour","eventType":"pokemon-go-tour","start":"2027-02-19T01:00:00.000Z","end":"2027-02-21T09:00:00.000Z"},
        {"eventID":"broken","name":"Backwards","eventType":"community-day","start":"2026-12-20T17:00:00.000","end":"2026-12-20T14:00:00.000"},
        "not an event"
    ])";
    QString error;
    const std::vector<Window> windows = parse(json, zone, &error);
    check(error.isEmpty(), "the calendar is read without an error (" + error + ")");
    check(windows.size() == 9, QString("9 windows (no time, backwards and the text are left out; Community Day is two days): %1").arg(windows.size()));

    const std::optional<Window> spot = catching_now(windows, at("2026-12-03 18:30"));
    check(spot.has_value() && spot->id == "spot-wimpod", "Spotlight Hour is on at 18:30 on its day");
    check(spot.has_value() && spot->end == at("2026-12-03 19:00"), "Spotlight Hour ends at 19:00 local time");
    check(!catching_now(windows, at("2026-12-03 19:00")).has_value(), "nothing to play through at 19:00 (the end is not in the window)");
    check(!catching_now(windows, at("2026-12-09 18:30")).has_value(), "Raid Hour is not played through");
    check(!catching_now(windows, at("2026-12-09 15:00")).has_value(), "a Max Battle Day is not played through");
    check(!catching_now(windows, at("2026-12-05 12:00")).has_value(), "a week-long event is not played through");

    const std::optional<Window> sat = catching_now(windows, at("2026-12-12 15:00"));
    const std::optional<Window> sun = catching_now(windows, at("2026-12-13 16:59"));
    check(sat.has_value() && sat->id == "cd-dec@2026-12-12", "Community Day is on at 15:00 on Saturday");
    check(sun.has_value() && sun->id == "cd-dec@2026-12-13" && sun->start == at("2026-12-13 14:00"), "Community Day is on again from 14:00 on Sunday");
    check(!catching_now(windows, at("2026-12-12 20:00")).has_value(), "not on Saturday evening (between the two days)");
    check(!catching_now(windows, at("2026-12-13 10:00")).has_value(), "not on Sunday morning");
    const std::optional<Window> hatch = catching_now(windows, at("2026-12-26 12:00"));
    check(hatch.has_value() && hatch->id == "hatch", "a short event with more spawns (6 hours) is played through");

    const std::optional<Window> next = next_catching(windows, at("2026-12-04 09:00"));
    check(next.has_value() && next->id == "cd-dec@2026-12-12", "the next event to play through after 4 December is Community Day");
    check(when(at("2026-12-12 14:00"), at("2026-12-04 09:00"), zone) == "2026-12-12 14:00", "a moment of another day has its date");
    check(when(at("2026-12-04 18:00"), at("2026-12-04 09:00"), zone) == "18:00", "a moment of today is only the time");

    const QStringList dec9 = today_notes(windows, at("2026-12-09 08:00"), zone);
    check(dec9.size() == 2 && dec9.value(0) == "Max Battle Day 14:00-17:00 (the bot plays no Max Battles)"
        && dec9.value(1) == "Unannounced Raid Hour 18:00-19:00 (the bot plays no raids)", "9 December: " + dec9.join(" | "));
    const QStringList dec1 = today_notes(windows, at("2026-12-01 08:00"), zone);
    check(dec1.size() == 1 && dec1.value(0) == "Tropical Paradise from 10:00 until 2026-12-07 20:00", "1 December: " + dec1.join(" | "));
    check(today_notes(windows, at("2026-12-02 08:00"), zone).isEmpty(), "2 December: the week-long event and the battle league are not told again");
    const QStringList dec3 = today_notes(windows, at("2026-12-03 08:00"), zone);
    check(dec3.size() == 1 && dec3.value(0) == "Wimpod Spotlight Hour 18:00-19:00 (the daily run plays while it is on)", "3 December: " + dec3.join(" | "));

    QString bad;
    check(parse("{\"a\":1}", zone, &bad).empty() && !bad.isEmpty(), "a file that is no list is an error");
    check(parse("not json", zone, &bad).empty() && !bad.isEmpty(), "a file that is no JSON is an error");

    //  The Calendar: downloads, keeps the file, uses it when the download fails, does not download again too soon.
    QTemporaryDir dir;
    check(dir.isValid(), "a folder for the calendar");
    int downloads = 0;
    bool fail = false;
    QStringList lines;
    const auto fetch = [&](const QString& url) -> QByteArray{
        downloads++;
        if (url != QString::fromLatin1(SOURCE_URL)){
            throw std::runtime_error("wrong address");
        }
        if (fail){
            throw std::runtime_error("no internet");
        }
        return json;
    };
    const double t0 = at("2026-12-03 08:00");
    {
        Calendar calendar(fetch, dir.path(), [&](const QString& line){ lines << line; }, zone);
        check(calendar.windows(t0).size() == 9 && downloads == 1, "the calendar is downloaded the first time");
        check(calendar.windows(t0 + 3600).size() == 9 && downloads == 1, "not again an hour later");
        check(QFileInfo::exists(dir.path() + "/" + CACHE_FILE), "the calendar is kept in go_events.json");
    }
    {
        fail = true;
        Calendar calendar(fetch, dir.path(), [&](const QString& line){ lines << line; }, zone);
        check(calendar.windows(t0 + 600).size() == 9 && downloads == 1, "a new start reads the file and does not download within 12 hours");
        check(calendar.windows(t0 + REFRESH_EVERY + 60).size() == 9 && downloads == 2, "after 12 hours it downloads; when that fails the file is used");
        check(!lines.isEmpty() && lines.last().contains("cannot be read") && lines.last().contains("2026-12-03 08:00 is used"),
            "a failed download says so: " + lines.value(lines.size() - 1));
        check(calendar.windows(t0 + REFRESH_EVERY + 600).size() == 9 && downloads == 2, "no new try within an hour of a failed one");
        fail = false;
        check(calendar.windows(t0 + REFRESH_EVERY + RETRY_AFTER + 120).size() == 9 && downloads == 3, "an hour later it tries again");
    }
    {
        Calendar calendar(std::function<QByteArray(const QString&)>(), QString(), std::function<void(const QString&)>(), zone);
        check(calendar.windows(t0).empty(), "no download and no file: no events");
    }

    report << QString("events: %1 of %2 checks failed").arg(failed).arg(done);
    return failed;
}


}
}
}
}

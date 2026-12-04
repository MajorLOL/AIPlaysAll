/*  AIPlaysAll Pokemon GO Events (the events of the game, so that the daily run plays when they are on)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Pokémon GO has short events with many Pokémon of one kind on the map: Community Day (three hours on a Saturday or Sunday afternoon), Spotlight Hour
 *  (an hour on a weekday evening), and now and then another event of a few hours with more spawns.  The daily run plays once a day from its start time;
 *  with these events it also plays while they are on:
 *  - an event that begins while no run is going starts a run of its own, for the time of the event: the apps share it, the battles are left out;
 *  - a run that is going when an event is on plays on until the event is over, also past its own time limit.
 *  Raids (Raid Hour, Raid Day), Max Battles and GO Battle League are only told in the log once a day: the bot plays no raids, and fights battles only
 *  when they are chosen.
 *
 *  Where the events come from: the public calendar of LeekDuck (leekduck.com/events), as the open project ScrapedDuck (github.com/bigfoott/ScrapedDuck)
 *  puts it in a JSON file for other programs: https://raw.githubusercontent.com/bigfoott/ScrapedDuck/data/events.min.json.  It is read at most every 12
 *  hours and kept in the folder of the bot (go_events.json), so that a day without internet still knows the events.  Nothing is sent: a plain download of
 *  a public file.  No Discord, no scan of the map, no change of the place of the phone.
 *
 *  The times of the file: "2026-12-03T18:00:00.000" is a local time (most events of Pokémon GO are at the same clock time everywhere), with a "Z" at the
 *  end it is UTC (an event at one moment for the whole world).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonGoEvents_H
#define PokemonAutomation_AIPlaysAll_PokemonGoEvents_H

#include <functional>
#include <optional>
#include <vector>
#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QTimeZone>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Events{


inline constexpr const char* SOURCE_URL = "https://raw.githubusercontent.com/bigfoott/ScrapedDuck/data/events.min.json";
inline constexpr const char* SOURCE_NAME = "LeekDuck (through ScrapedDuck)";
inline constexpr const char* CACHE_FILE = "go_events.json";
inline constexpr double REFRESH_EVERY = 12 * 3600;     //  s between two downloads of the calendar
inline constexpr double RETRY_AFTER = 3600;             //  s before another try when a download failed
inline constexpr double MAX_CATCH_HOURS = 6;            //  an event with more spawns that is longer than this is no event to play through (a week)


//  One stretch of time of an event.  An event of more than a day with the same hours every day (December's Community Day weekend: 14:00 - 17:00 on the
//  Saturday and on the Sunday) is one Window per day.
struct Window{
    QString id;                                         //  the event's id, with the day for an event of more days ("community-day-dec@2026-12-13")
    QString name;                                       //  "Starly Spotlight Hour"
    QString type;                                       //  "pokemon-spotlight-hour", "community-day", "raid-hour", ...
    double start = 0;                                   //  s since 1970 (UTC)
    double end = 0;
    bool catching = false;                              //  the daily run plays while it is on
};


//  The windows of the events of the file (the JSON list of ScrapedDuck), the local times in `zone`.  Events without a start or an end, or that end before
//  they start, are left out.  `error` says what was wrong with the file when nothing could be read.
std::vector<Window> parse(const QByteArray& json, const QTimeZone& zone, QString* error = nullptr);

//  Is it an event to catch in: Community Day, Spotlight Hour, or a short event with more spawns.
bool is_catching(const QString& type, bool has_spawns, double hours);

//  The catching window that is on at `now` (the one that ends last when there are more).
std::optional<Window> catching_now(const std::vector<Window>& windows, double now);
//  The next catching window that starts after `now`.
std::optional<Window> next_catching(const std::vector<Window>& windows, double now);
//  The other events on the local day of `now`, for the log: "Regidrago Raid Hour 18:00-19:00 (the bot plays no raids)".
QStringList today_notes(const std::vector<Window>& windows, double now, const QTimeZone& zone);
//  "18:00" (today) or "2026-12-10 18:00" in `zone`.
QString when(double moment, double now, const QTimeZone& zone);


//  The calendar of a running bot: downloaded when it is older than REFRESH_EVERY, kept in a file, read back when the download fails.
class Calendar{
public:
    //  `fetch`: downloads a URL (throws std::exception when it fails).  `folder`: where go_events.json is kept (empty: only in memory).
    Calendar(std::function<QByteArray(const QString& url)> fetch, const QString& folder, std::function<void(const QString&)> log,
        const QTimeZone& zone = QTimeZone::systemTimeZone());

    //  The windows as they are known at `now` (downloads first when it is time).
    const std::vector<Window>& windows(double now);
    const QTimeZone& zone() const{ return m_zone; }

private:
    void load_file();
    void use(const QByteArray& data, double fetched);

    std::function<QByteArray(const QString&)> m_fetch;
    QString m_folder;
    std::function<void(const QString&)> m_log;
    QTimeZone m_zone;
    std::vector<Window> m_windows;
    double m_fetched = 0;                               //  when the calendar that is used was downloaded
    double m_tried = 0;                                 //  when a download was last tried
    bool m_loaded = false;
};


//  ---- the check

//  Reads a small calendar in the format of ScrapedDuck (local and UTC times, an event of two days, raids, a week-long event, broken entries) and checks
//  the windows, the catching windows at several moments, the notes of the day, and that the Calendar keeps the file and falls back on it.  Returns how
//  many checks failed ("FAILED: ..." lines in `report`; the last line says how many were done).
int run_event_checks(QStringList& report);


}
}
}
}
#endif

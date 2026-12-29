/*  AIPlaysAll: which parts of a program fail, and what that costs
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <chrono>
#include <mutex>
#include <utility>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStringList>
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Logging/Logger.h"
#include "AIPlaysAll_Discord.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_OldSettings.h"
#include "AIPlaysAll_RunStats.h"
#include "AIPlaysAll_PartCounts.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PartCounts{


namespace{

//  The names of the two parts that every program has.
const char* const WHOLE_RUN = "The whole run";
const char* const ERROR_COUNTER = "The program itself (its counter Errors)";

//  Of each part so many different reasons are counted, and so many are kept
//  in the list of the runs.
const size_t REASONS_COUNTED = 20;
const size_t REASONS_KEPT = 3;
//  So many parts of a run are kept in the list of the runs: all of them, in
//  practice. (One that worked has to be there too: it ends the row of
//  failures that an earlier run has in that list.)
const size_t PARTS_KEPT = 500;
const qsizetype REASON_LENGTH = 160;

std::string times_text(uint64_t count){
    return std::to_string(count) + (count == 1 ? " time" : " times");
}

std::string moment_text(int64_t when){
    return QDateTime::fromMSecsSinceEpoch(when).toString("yyyy-MM-dd HH:mm").toStdString();
}

std::string time_text(int64_t ms){
    return RunStats::duration_text(ms).toStdString();
}

void add_reason(std::map<std::string, Reason>& reasons, const std::string& text, uint64_t count){
    if (text.empty()){
        return;
    }
    const std::string key = reason_key(text);
    const auto it = reasons.find(key);
    if (it == reasons.end()){
        if (reasons.size() < REASONS_COUNTED){
            reasons[key] = Reason{text, count};
        }
        return;
    }
    it->second.text = text;
    it->second.count += count;
}

std::vector<Reason> sorted_reasons(const std::map<std::string, Reason>& reasons){
    std::vector<Reason> out;
    for (const auto& item : reasons){
        out.push_back(item.second);
    }
    std::stable_sort(out.begin(), out.end(), [](const Reason& a, const Reason& b){
        return a.count > b.count;
    });
    return out;
}

std::string reasons_text(const std::vector<Reason>& reasons, size_t most){
    std::string out;
    for (size_t c = 0; c < reasons.size() && c < most; c++){
        out += (out.empty() ? "" : "; ") + reasons[c].text + " (" + std::to_string(reasons[c].count) + "x)";
    }
    if (reasons.size() > most){
        out += "; and " + std::to_string(reasons.size() - most) + " more";
    }
    return out;
}

}


//  ---------------------------------------------------------------------
//  The counts
//  ---------------------------------------------------------------------

uint64_t limit_of(Kind kind, uint64_t limit){
    return kind == Kind::LUCK ? limit * LUCK_FACTOR : limit;
}

bool keeps_failing(const Part& part, uint64_t limit){
    return limit > 0 && part.row >= limit_of(part.kind, limit) &&
        (part.kind != Kind::LUCK || part.row_ms >= LUCK_LOST_MS);
}

std::string clean_reason(const std::string& reason){
    QString text = QString::fromStdString(reason).simplified();
    if (text.size() > REASON_LENGTH){
        text = text.left(REASON_LENGTH - 3).trimmed() + "...";
    }
    return text.toStdString();
}

std::string reason_key(const std::string& reason){
    static const QRegularExpression brackets("\\([^()]*\\)");
    static const QRegularExpression numbers("[0-9]+");
    QString text = QString::fromStdString(reason);
    text.remove(brackets);
    //  (A bracket that the cut of clean_reason() left open.)
    const qsizetype open = text.indexOf('(');
    if (open > 0){
        text.truncate(open);
    }
    text.replace(numbers, "#");
    text = text.simplified();
    return text.isEmpty() ? reason : text.toStdString();
}

void Counts::start(const std::string& program){
    m_program = program;
    m_items.clear();
}

std::optional<Alert> Counts::note(
    const std::string& name, Outcome outcome, Kind kind,
    const std::string& why, int64_t took_ms, int64_t now, uint64_t limit
){
    took_ms = std::max<int64_t>(0, took_ms);
    Item& item = m_items[name];
    Part& part = item.part;
    part.name = name;
    part.kind = kind;
    std::map<std::string, Row>& rows = m_rows[m_program];
    const auto found = rows.find(name);

    std::optional<Alert> alert;
    const auto make_alert = [&](const Row& row, bool works_again){
        Alert out;
        out.works_again = works_again;
        out.program = m_program;
        out.part = name;
        out.failures = row.failures;
        out.lost_ms = row.lost_ms;
        out.since = row.since;
        if (!works_again){
            out.why = clean_reason(why);
        }
        return out;
    };
    switch (outcome){
    case Outcome::WORKED:
        part.worked++;
        part.worked_ms += took_ms;
        if (found != rows.end()){
            if (limit > 0 && found->second.told > 0){
                alert = make_alert(found->second, true);
            }
            rows.erase(found);
        }
        break;
    case Outcome::NOTHING:
        part.nothing++;
        part.nothing_ms += took_ms;
        break;
    case Outcome::FAILED:{
        part.failed++;
        part.failed_ms += took_ms;
        add_reason(item.reasons, clean_reason(why), 1);
        Row& row = rows[name];
        if (row.failures == 0){
            row.since = now - took_ms;
        }
        row.failures++;
        row.lost_ms += took_ms;
        row.last = now;
        const uint64_t tell_at = std::max(limit_of(kind, limit), 2 * row.told);
        if (limit > 0 && row.failures >= tell_at && (kind != Kind::LUCK || row.lost_ms >= LUCK_LOST_MS)){
            row.told = row.failures;
            alert = make_alert(row, false);
        }
        break;
    }
    }
    const auto row = rows.find(name);
    part.row = row == rows.end() ? 0 : row->second.failures;
    part.row_ms = row == rows.end() ? 0 : row->second.lost_ms;
    part.row_since = row == rows.end() ? 0 : row->second.since;
    return alert;
}

void Counts::failed_after(const std::string& part, int64_t ran_ms){
    std::map<std::string, Row>& rows = m_rows[m_program];
    const auto row = rows.find(part);
    if (row != rows.end()){
        row->second.longest_ms = std::max(row->second.longest_ms, ran_ms);
    }
}
int64_t Counts::longest_failure(const std::string& part) const{
    const auto rows = m_rows.find(m_program);
    if (rows == m_rows.end()){
        return 0;
    }
    const auto row = rows->second.find(part);
    return row == rows->second.end() ? 0 : row->second.longest_ms;
}

std::vector<Part> Counts::parts() const{
    std::vector<Part> out;
    for (const auto& item : m_items){
        out.push_back(item.second.part);
        out.back().reasons = sorted_reasons(item.second.reasons);
    }
    sort_parts(out);
    return out;
}

QJsonObject Counts::rows_json(int64_t now) const{
    QJsonArray list;
    for (const auto& program : m_rows){
        for (const auto& item : program.second){
            const Row& row = item.second;
            if (row.failures == 0 || row.last < now - ROW_DAYS * 24 * 3600 * 1000){
                continue;
            }
            QJsonObject json;
            json["program"] = QString::fromStdString(program.first);
            json["part"] = QString::fromStdString(item.first);
            json["failures"] = (qint64)row.failures;
            json["lost_ms"] = (qint64)row.lost_ms;
            json["since"] = (qint64)row.since;
            json["last"] = (qint64)row.last;
            json["told"] = (qint64)row.told;
            if (row.longest_ms > 0){
                json["longest_ms"] = (qint64)row.longest_ms;
            }
            list.append(json);
        }
    }
    QJsonObject out;
    out["rows"] = list;
    return out;
}

void Counts::load_rows(const QJsonObject& json, int64_t now){
    m_rows.clear();
    for (const QJsonValue& value : json.value("rows").toArray()){
        const QJsonObject item = value.toObject();
        Row row;
        row.failures = (uint64_t)std::max<qint64>(0, item.value("failures").toInteger());
        row.lost_ms = std::max<qint64>(0, item.value("lost_ms").toInteger());
        row.since = item.value("since").toInteger();
        row.last = item.value("last").toInteger();
        row.told = (uint64_t)std::max<qint64>(0, item.value("told").toInteger());
        row.longest_ms = std::max<qint64>(0, item.value("longest_ms").toInteger());
        const std::string program = program_name_now(item.value("program").toString().toStdString());
        const std::string part = item.value("part").toString().toStdString();
        if (program.empty() || part.empty() || row.failures == 0 || row.last < now - ROW_DAYS * 24 * 3600 * 1000){
            continue;
        }
        m_rows[program][part] = row;
    }
}

bool fails_more(const Part& a, const Part& b){
    if ((a.failed > 0) != (b.failed > 0)){
        return a.failed > 0;
    }
    if (a.failed_ms != b.failed_ms){
        return a.failed_ms > b.failed_ms;
    }
    if (a.failed != b.failed){
        return a.failed > b.failed;
    }
    return a.name < b.name;
}

void sort_parts(std::vector<Part>& parts){
    std::stable_sort(parts.begin(), parts.end(), fails_more);
}

void add_counts(Part& total, const Part& part){
    total.name = part.name;
    total.kind = part.kind;
    total.worked += part.worked;
    total.failed += part.failed;
    total.nothing += part.nothing;
    total.worked_ms += part.worked_ms;
    total.failed_ms += part.failed_ms;
    total.nothing_ms += part.nothing_ms;
    std::map<std::string, Reason> reasons;
    for (const std::vector<Reason>* list : {&std::as_const(total.reasons), &part.reasons}){
        for (const Reason& reason : *list){
            add_reason(reasons, reason.text, reason.count);
        }
    }
    total.reasons = sorted_reasons(reasons);
}


namespace{

bool has_any(const std::string& text, std::initializer_list<const char*> words){
    for (const char* word : words){
        if (text.find(word) != std::string::npos){
            return true;
        }
    }
    return false;
}

}

CounterWatch::Step CounterWatch::step(const std::map<std::string, uint64_t>& counters){
    Step out;
    std::map<std::string, std::pair<uint64_t, bool>> tries;     //  how many more, and is it a step of a try
    for (const auto& item : counters){
        const auto last = m_last.find(item.first);
        const uint64_t before = last == m_last.end() ? 0 : last->second;
        if (item.second <= before){
            continue;
        }
        const uint64_t more = item.second - before;
        const std::string name = QString::fromStdString(item.first).toLower().toStdString();
        if (has_any(name, {"error"})){
            out.errors += more;
        }else if (has_any(name, {"fail", "loss", "fled", "timeout", "disconnect"})){
            //  (Went wrong in the game: says nothing about the program.)
        }else if (has_any(name, {"move attempt", "skip", "step", "press", "search", "turn", "fetches", "seed read"})){
            tries[item.first] = {more, true};
        }else if (has_any(name, {"attempt", "reset", "loop", "round", "iteration", "visit"})){
            tries[item.first] = {more, false};
        }else{
            out.worked = true;
        }
    }
    m_last = counters;
    if (out.errors > 0){
        m_tries.clear();
    }
    //  A shiny hunt only counts its resets, one per go. The second one after
    //  an error says that a whole go went by without one. (Of those that came
    //  together with an error one can be the go after it, not more.)
    for (const auto& item : tries){
        uint64_t& count = m_tries[item.first];
        count += out.errors > 0 ? std::min<uint64_t>(1, item.second.first) : item.second.first;
        if (count >= (item.second.second ? STEPS_THAT_WORK : TRIES_THAT_WORK)){
            out.worked = true;
        }
    }
    if (out.worked && out.errors == 0){
        m_tries.clear();
    }
    return out;
}

void CounterWatch::reset(){
    m_last.clear();
    m_tries.clear();
}


//  ---------------------------------------------------------------------
//  As text and as JSON
//  ---------------------------------------------------------------------

std::string part_text(const Part& part){
    std::string out = part.name + ": failed " + std::to_string(part.failed) + " of " + times_text(part.worked + part.failed);
    if (part.failed_ms >= 1000){
        out += " (" + time_text(part.failed_ms) + ")";
    }
    if (part.row >= 2){
        out += ", " + std::to_string(part.row) + " in a row";
        if (part.row_since > 0){
            out += " since " + moment_text(part.row_since);
        }
    }else if (part.row == 0 && part.failed > 0){
        out += ", it worked the last time";
    }
    out += ".";
    const std::string why = reasons_text(part.reasons, REASONS_KEPT);
    if (!why.empty()){
        out += " Why: " + why;
    }
    return out;
}

std::vector<std::string> block(const std::vector<Part>& parts){
    std::vector<std::string> out;
    if (parts.empty()){
        return out;
    }
    int64_t lost = 0;
    size_t failing = 0;
    std::string nothing;
    std::string worked;
    for (const Part& part : parts){
        lost += part.failed_ms;
        failing += part.failed > 0 ? 1 : 0;
        if (part.nothing > 0){
            nothing += (nothing.empty() ? "" : ", ") + part.name + " " + times_text(part.nothing) +
                (part.nothing_ms >= 1000 ? " (" + time_text(part.nothing_ms) + ")" : "");
        }
        if (part.failed == 0 && part.worked > 0){
            worked += (worked.empty() ? "" : ", ") + part.name + " " + times_text(part.worked);
        }
    }
    if (failing > 0){
        out.emplace_back(
            "What failed in this run, the most time lost first" +
            (lost >= 1000 ? " (" + time_text(lost) + " together):" : std::string(":"))
        );
        for (const Part& part : parts){
            if (part.failed > 0){
                out.emplace_back("  " + part_text(part));
            }
        }
    }else{
        out.emplace_back("Nothing failed in this run.");
    }
    if (!nothing.empty()){
        out.emplace_back("  Nothing to do, or cut short: " + nothing + ".");
    }
    if (!worked.empty()){
        out.emplace_back("  Never failed: " + worked + ".");
    }
    return out;
}

std::string short_list(const std::vector<Part>& parts, size_t most){
    std::string out;
    size_t shown = 0;
    size_t more = 0;
    for (const Part& part : parts){
        if (part.failed == 0){
            continue;
        }
        if (shown >= most){
            more++;
            continue;
        }
        shown++;
        Part one = part;
        if (one.reasons.size() > 1){
            one.reasons.resize(1);
        }
        out += (out.empty() ? "" : "\n") + part_text(one);
    }
    if (more > 0){
        out += "\nand " + std::to_string(more) + " more (the button Runs on the programs page)";
    }
    return out;
}

std::string alert_title(const Alert& alert){
    return alert.works_again
        ? "Works again: " + alert.part
        : "Failed " + std::to_string(alert.failures) + " times in a row: " + alert.part;
}

std::vector<std::pair<std::string, std::string>> alert_fields(const Alert& alert, const std::string& installation){
    std::string what;
    if (alert.works_again){
        what = "It worked, after " + times_text(alert.failures) + " without.";
    }else{
        what = alert.part == WHOLE_RUN
            ? "Each run stopped by an error since " + moment_text(alert.since) + "."
            : alert.part == ERROR_COUNTER
            ? "Since " + moment_text(alert.since) + " its counter Errors goes up, with little or nothing done in between. "
            "The program goes on: look at it, and at its log."
            : "It did not work once since " + moment_text(alert.since) + ". The program goes on and keeps trying it: "
            "look at it, or turn that part off.";
    }
    return {
        {"Program:", alert.program},
        {"Installation:", installation},
        {"What:", what},
        {"Why:", alert.why},
        {"Time lost:", alert.lost_ms >= 1000 ? time_text(alert.lost_ms) : std::string()},
    };
}

QJsonArray to_json(const std::vector<Part>& parts){
    QJsonArray out;
    for (const Part& part : parts){
        if ((size_t)out.size() >= PARTS_KEPT){
            break;
        }
        QJsonObject json;
        json["part"] = QString::fromStdString(part.name);
        if (part.kind == Kind::LUCK){
            json["luck"] = true;
        }
        const auto put = [&](const char* key, int64_t value){
            if (value != 0){
                json[key] = (qint64)value;
            }
        };
        put("worked", (int64_t)part.worked);
        put("failed", (int64_t)part.failed);
        put("nothing", (int64_t)part.nothing);
        put("worked_ms", part.worked_ms);
        put("failed_ms", part.failed_ms);
        put("nothing_ms", part.nothing_ms);
        put("row", (int64_t)part.row);
        put("row_ms", part.row_ms);
        put("row_since", part.row_since);
        QJsonArray why;
        for (size_t c = 0; c < part.reasons.size() && c < REASONS_KEPT; c++){
            why.append(QJsonArray{QString::fromStdString(part.reasons[c].text), (qint64)part.reasons[c].count});
        }
        if (!why.isEmpty()){
            json["why"] = why;
        }
        out.append(json);
    }
    return out;
}

std::vector<Part> from_json(const QJsonArray& json){
    std::vector<Part> out;
    for (const QJsonValue& value : json){
        const QJsonObject item = value.toObject();
        Part part;
        part.name = item.value("part").toString().toStdString();
        if (part.name.empty()){
            continue;
        }
        const auto get = [&](const char* key){
            return std::max<qint64>(0, item.value(key).toInteger());
        };
        part.kind = item.value("luck").toBool() ? Kind::LUCK : Kind::NORMAL;
        part.worked = (uint64_t)get("worked");
        part.failed = (uint64_t)get("failed");
        part.nothing = (uint64_t)get("nothing");
        part.worked_ms = get("worked_ms");
        part.failed_ms = get("failed_ms");
        part.nothing_ms = get("nothing_ms");
        part.row = (uint64_t)get("row");
        part.row_ms = get("row_ms");
        part.row_since = get("row_since");
        for (const QJsonValue& reason : item.value("why").toArray()){
            const QJsonArray pair = reason.toArray();
            part.reasons.push_back(Reason{
                pair.at(0).toString().toStdString(),
                (uint64_t)std::max<qint64>(0, pair.at(1).toInteger())
            });
        }
        out.push_back(std::move(part));
    }
    return out;
}


//  ---------------------------------------------------------------------
//  The run that goes on
//  ---------------------------------------------------------------------

namespace{

//  The rows are written at most this often while a program runs (and at its
//  end, and with each warning): what a crash can lose.
const int64_t WRITE_EVERY_MS = 60 * 1000;

struct Live{
    std::mutex lock;
    Counts counts;
    CounterWatch counters;
    bool rows_loaded = false;
    bool known = false;
    bool running = false;
    bool own = false;               //  the program tells its parts itself
    int64_t counters_moved = 0;     //  when they last changed
    //  An error of the counters, which is noted at the next look: when the
    //  program stops by it, the run counts it (WHOLE_RUN).
    struct Error{
        std::string why;
        int64_t took_ms = 0;
    };
    std::optional<Error> error;
    int64_t written = 0;
    bool noted = false;             //  since the rows were written
    std::vector<Alert> alerts;
};
Live& live(){
    static Live out;
    return out;
}

int64_t now_ms(){
    return QDateTime::currentMSecsSinceEpoch();
}

QString rows_path(){
    return QString::fromStdString(SETTINGS_PATH()) + "AIPlaysAll-Parts.json";
}

//  Without the lock of live(). (Two threads at once: the last one that writes
//  also took the newest rows.)
void write_rows(){
    static std::mutex file_lock;
    std::lock_guard<std::mutex> lg(file_lock);
    QJsonObject rows;
    {
        Live& now = live();
        std::lock_guard<std::mutex> lg_live(now.lock);
        now.written = now_ms();
        now.noted = false;
        rows = now.counts.rows_json(now.written);
    }
    QDir().mkpath(QString::fromStdString(SETTINGS_PATH()));
    QSaveFile file(rows_path());
    if (file.open(QIODevice::WriteOnly)){
        file.write(QJsonDocument(rows).toJson(QJsonDocument::Compact));
        file.commit();
    }
}

uint64_t told_limit(){
    return Discord::discord_settings().MESSAGES.PARTS_LIMIT;
}

void log_alert(const Alert& alert){
    std::string text = "Parts: " + alert_title(alert);
    if (alert.works_again){
        text += " (after " + times_text(alert.failures) + " without).";
    }else{
        text += " (since " + moment_text(alert.since) +
            (alert.lost_ms >= 1000 ? ", " + time_text(alert.lost_ms) + " lost" : std::string()) + ")." +
            (alert.why.empty() ? std::string() : " Why: " + alert.why);
    }
    global_logger_tagged().log(text, alert.works_again ? COLOR_BLUE : COLOR_RED);
}

//  With the lock of live() held: notes it, and gives the alert it makes.
std::optional<Alert> note_locked(
    Live& now, const std::string& part, Outcome outcome, const std::string& why,
    int64_t took_ms, Kind kind, uint64_t limit
){
    std::optional<Alert> alert = now.counts.note(part, outcome, kind, why, took_ms, now_ms(), limit);
    now.noted = true;
    if (alert.has_value()){
        now.alerts.push_back(*alert);
    }
    return alert;
}

//  With the lock of live() held: is it time to write the rows? (Asked once:
//  another thread does not write them too.)
bool time_to_write(Live& now, bool told){
    const int64_t time = now_ms();
    if (!now.noted || (!told && time - now.written < WRITE_EVERY_MS)){
        return false;
    }
    now.written = time;
    return true;
}

}

void run_started(const std::string& program){
    if (is_test_run()){
        return;
    }
    Live& now = live();
    std::lock_guard<std::mutex> lg(now.lock);
    if (!now.rows_loaded){
        now.rows_loaded = true;
        QFile file(rows_path());
        if (file.open(QIODevice::ReadOnly)){
            now.counts.load_rows(QJsonDocument::fromJson(file.readAll()).object(), now_ms());
        }
    }
    now.counts.start(program);
    now.counters.reset();
    now.error.reset();
    now.known = true;
    now.running = true;
    now.own = false;
    now.counters_moved = now_ms();
    now.written = now_ms();
}

void tells_its_parts(){
    Live& now = live();
    std::lock_guard<std::mutex> lg(now.lock);
    now.own = true;
}

void note(const std::string& part, Outcome outcome, const std::string& why, int64_t took_ms, Kind kind){
    if (is_test_run()){
        return;
    }
    const uint64_t limit = told_limit();
    Live& now = live();
    std::optional<Alert> alert;
    bool write = false;
    {
        std::lock_guard<std::mutex> lg(now.lock);
        if (!now.running){
            return;
        }
        now.own = true;
        alert = note_locked(now, part, outcome, why, took_ms, kind, limit);
        write = time_to_write(now, alert.has_value());
    }
    if (alert.has_value()){
        log_alert(*alert);
    }
    if (write){
        write_rows();
    }
}

namespace{

//  With the lock of live() held. "end": the program just ended (else it goes
//  on).
void watch_counters_locked(
    Live& now, const std::string& stats, uint64_t limit, std::vector<Alert>& told,
    std::optional<End> end = std::nullopt
){
    const CounterWatch::Step step = now.counters.step(RunStats::parse_counters(stats));
    if (now.own){
        return;
    }
    const auto tell = [&](Outcome outcome, const std::string& why, int64_t took_ms){
        const std::optional<Alert> alert = note_locked(now, ERROR_COUNTER, outcome, why, took_ms, Kind::NORMAL, limit);
        if (alert.has_value()){
            told.push_back(*alert);
        }
    };
    const auto tell_error = [&]{
        if (now.error.has_value()){
            tell(Outcome::FAILED, now.error->why, now.error->took_ms);
            now.error.reset();
        }
    };
    const int64_t time = now_ms();
    const int64_t took = time - now.counters_moved;
    if (step.errors > 0 || step.worked){
        now.counters_moved = time;
    }
    if (end == End::FAILED){
        now.error.reset();
        return;
    }
    tell_error();
    if (step.errors > 0){
        //  One failure, by however many it went up: a program can count one
        //  thing that went wrong twice, or each try to get out of it.
        now.error = Live::Error{
            "its counter Errors went up" + (step.errors > 1 ? " (+" + std::to_string(step.errors) + ")" : std::string()) +
            ", the log says why",
            took
        };
    }
    if (step.worked || end.has_value()){
        tell_error();
    }
    if (step.worked){
        tell(Outcome::WORKED, std::string(), step.errors == 0 ? took : 0);
    }
}

}

void watch_counters(const std::string& stats){
    if (is_test_run()){
        return;
    }
    const uint64_t limit = told_limit();
    Live& now = live();
    std::vector<Alert> told;
    bool write = false;
    {
        std::lock_guard<std::mutex> lg(now.lock);
        if (!now.running){
            return;
        }
        watch_counters_locked(now, stats, limit, told);
        write = time_to_write(now, !told.empty());
    }
    for (const Alert& alert : told){
        log_alert(alert);
    }
    if (write){
        write_rows();
    }
}

void run_ended(End end, const std::string& why, int64_t ran_ms, const std::string& stats){
    if (is_test_run()){
        return;
    }
    const uint64_t limit = told_limit();
    Live& now = live();
    std::vector<Alert> told;
    std::vector<Part> parts;
    {
        std::lock_guard<std::mutex> lg(now.lock);
        if (!now.running){
            return;
        }
        watch_counters_locked(now, stats, limit, told, end);
        std::optional<Alert> alert;
        if (end == End::FAILED){
            alert = note_locked(now, WHOLE_RUN, Outcome::FAILED, why, 0, Kind::NORMAL, limit);
            now.counts.failed_after(WHOLE_RUN, ran_ms);
        }else if (end == End::FINISHED || (ran_ms >= 60 * 1000 && ran_ms > now.counts.longest_failure(WHOLE_RUN))){
            //  (Stopped within a minute, or sooner than the runs that failed:
            //  it says nothing.)
            alert = note_locked(now, WHOLE_RUN, Outcome::WORKED, std::string(), 0, Kind::NORMAL, limit);
        }
        if (alert.has_value()){
            told.push_back(*alert);
        }
        now.running = false;
        parts = now.counts.parts();
    }
    for (const Alert& alert : told){
        log_alert(alert);
    }
    //  Only the whole run, and it went well: nothing to say.
    if (end == End::FAILED || std::any_of(parts.begin(), parts.end(), [](const Part& part){
        return part.name != WHOLE_RUN;
    })){
        for (const std::string& line : block(parts)){
            global_logger_tagged().log(line, line.rfind("  ", 0) == 0 ? Color() : COLOR_BLUE);
        }
    }
    write_rows();
}

std::vector<Alert> take_alerts(){
    Live& now = live();
    std::lock_guard<std::mutex> lg(now.lock);
    std::vector<Alert> out;
    out.swap(now.alerts);
    return out;
}

RunParts run_parts(){
    Live& now = live();
    std::lock_guard<std::mutex> lg(now.lock);
    RunParts out;
    out.known = now.known;
    out.running = now.running;
    out.program = now.counts.program();
    out.parts = now.counts.parts();
    return out;
}

Part failing_now(std::string& program){
    const uint64_t limit = told_limit();
    const RunParts now = run_parts();
    program = now.program;
    Part out;
    for (const Part& part : now.parts){
        if (part.failed > 0 && keeps_failing(part, limit) && (out.name.empty() || part.row_ms > out.row_ms)){
            out = part;
        }
    }
    return out;
}


Go::Go(std::string part, Kind kind)
    : m_part(std::move(part))
    , m_kind(kind)
    , m_start(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count())
{}
Go::~Go(){
    if (!m_outcome.has_value()){
        return;
    }
    const int64_t now = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    try{
        note(m_part, *m_outcome, m_why, now - m_start, m_kind);
    }catch (...){
        //  (Out of memory at the end of a go: it is not counted.)
    }
}


//  ---------------------------------------------------------------------
//  The check
//  ---------------------------------------------------------------------

int run_self_check(QString& log){
    int failed = 0;
    const auto check = [&](bool ok, const char* what){
        log += QString(ok ? "  ok: " : "  FAILED: ") + what + "\n";
        failed += ok ? 0 : 1;
    };
    const int64_t MIN = 60 * 1000;
    const int64_t START = 1790000000000;

    //  A part that never works: told at 5, 10 and 20 in a row, and once when
    //  it works again. The rest of the program goes on.
    {
        Counts counts;
        counts.start("Pokemon GO: Auto Play");
        std::vector<uint64_t> told;
        for (int c = 1; c <= 21; c++){
            counts.note("Gifts", Outcome::WORKED, Kind::NORMAL, "", MIN, START + c * 10 * MIN, 5);
            const std::optional<Alert> alert = counts.note(
                "Rocket", Outcome::FAILED, Kind::NORMAL, "too many screens (" + std::to_string(c) + " s)",
                2 * MIN, START + c * 10 * MIN, 5
            );
            if (alert.has_value()){
                told.push_back(alert->failures);
                check(!alert->works_again && alert->program == "Pokemon GO: Auto Play" && alert->part == "Rocket" &&
                    alert->since == START + 8 * MIN && alert->lost_ms == (int64_t)alert->failures * 2 * MIN,
                    "a warning says which part, since when and what it cost");
            }
        }
        check(told == std::vector<uint64_t>{5, 10, 20}, "told at 5 in a row, and then at twice as many");
        std::vector<Part> parts = counts.parts();
        check(parts.size() == 2 && parts[0].name == "Rocket" && parts[0].failed == 21 && parts[0].row == 21 &&
            parts[0].failed_ms == 42 * MIN && parts[1].worked == 21 && parts[1].row == 0,
            "the part that failed first, with its time");
        check(parts[0].reasons.size() == 1 && parts[0].reasons[0].count == 21, "a reason with another number is the same one");
        counts.note("Rocket", Outcome::NOTHING, Kind::NORMAL, "", 0, START, 5);
        check(counts.parts()[0].row == 21, "nothing to do does not end the row");

        //  Another run, and another start of AIPlaysAll: the row goes on.
        Counts later;
        later.load_rows(counts.rows_json(START + 300 * MIN), START + 300 * MIN);
        later.start("Pokemon GO: Auto Play");
        later.note("Rocket", Outcome::FAILED, Kind::NORMAL, "x", 0, START + 301 * MIN, 5);
        check(later.parts().size() == 1 && later.parts()[0].failed == 1 && later.parts()[0].row == 22, "the row goes on in the next run");
        std::optional<Alert> alert = later.note("Rocket", Outcome::WORKED, Kind::NORMAL, "", 0, START + 302 * MIN, 5);
        check(alert.has_value() && alert->works_again && alert->failures == 22, "it works again: told once");
        alert = later.note("Rocket", Outcome::WORKED, Kind::NORMAL, "", 0, START + 303 * MIN, 5);
        check(!alert.has_value() && later.rows_json(START).value("rows").toArray().isEmpty(), "and then no more");
        later.start("Pokemon FRLG: Auto Story");
        later.note("Rocket", Outcome::FAILED, Kind::NORMAL, "x", 0, START, 5);
        later.load_rows(later.rows_json(START), START + (ROW_DAYS + 1) * 24 * 60 * MIN);
        check(later.rows_json(START).value("rows").toArray().isEmpty(), "a row of long ago is forgotten");
    }
    {
        Counts counts;
        counts.start("x");
        int told = 0;
        for (int c = 0; c < 19; c++){
            told += counts.note("Spin", Outcome::FAILED, Kind::LUCK, "", MIN, START, 5).has_value() ? 1 : 0;
        }
        check(told == 0 && counts.note("Spin", Outcome::FAILED, Kind::LUCK, "", MIN, START, 5).has_value(),
            "what often fails by itself is told after 20");
        for (int c = 0; c < 100; c++){
            told += counts.note("Fast", Outcome::FAILED, Kind::LUCK, "", 1000, START, 5).has_value() ? 1 : 0;
        }
        check(told == 0, "and not when it cost next to nothing");
        for (int c = 0; c < 50; c++){
            told += counts.note("Off", Outcome::FAILED, Kind::NORMAL, "", 0, START, 0).has_value() ? 1 : 0;
        }
        check(told == 0, "the option at 0: never told");
        for (int c = 0; c < 5; c++){
            counts.note("Gym", Outcome::FAILED, Kind::NORMAL, "", 0, START, 5);
        }
        for (int c = 5; c < 99; c++){
            told += counts.note("Gym", Outcome::FAILED, Kind::NORMAL, "", 0, START, 100).has_value() ? 1 : 0;
        }
        check(told == 0 && counts.note("Gym", Outcome::FAILED, Kind::NORMAL, "", 0, START, 100).has_value(),
            "a higher number in the option counts for a row that was told too");
        check(!counts.note("Gym", Outcome::WORKED, Kind::NORMAL, "", 0, START, 0).has_value() && counts.parts().size() == 4 &&
            counts.rows_json(START).value("rows").toArray().size() == 3, "the option at 0: works again is not told either");
        counts.failed_after("Off", 10 * MIN);
        counts.failed_after("Off", 7 * MIN);
        Counts later;
        later.load_rows(counts.rows_json(START), START);
        later.start("x");
        check(later.longest_failure("Off") == 10 * MIN && later.longest_failure("Gym") == 0, "how long the longest run that failed ran");
    }

    //  The programs that only have counters.
    {
        CounterWatch watch;
        CounterWatch::Step step = watch.step({{"Resets", 1}, {"Errors", 0}});
        check(step.errors == 0 && !step.worked, "one reset says nothing yet");
        step = watch.step({{"Resets", 2}, {"Errors", 1}});
        check(step.errors == 1 && !step.worked, "an error with the reset after it: not worked");
        step = watch.step({{"Resets", 3}, {"Errors", 2}});
        check(step.errors == 1 && !step.worked, "and again");
        step = watch.step({{"Resets", 4}, {"Errors", 2}});
        check(step.errors == 0 && step.worked, "a second reset after an error: a whole go went by without one");
        step = watch.step({{"Resets", 6}, {"Errors", 2}});
        check(step.errors == 0 && step.worked, "and more of them");
        step = watch.step({{"Resets", 6}, {"Errors", 2}, {"Eggs", 1}});
        check(step.worked, "an egg: it works");
        step = watch.step({{"Resets", 6}, {"Errors", 2}, {"Eggs", 1}});
        check(step.errors == 0 && !step.worked, "nothing moved");
        //  Fails each time: one new try and a few turns per error.
        watch.reset();
        bool worked = false;
        uint64_t errors = 0;
        for (uint64_t c = 1; c <= 20; c++){
            worked |= watch.step({{"Attempts", c}, {"Errors", c - 1}, {"Turns", 5 * c - 2}}).worked;
            const CounterWatch::Step each = watch.step({{"Attempts", c}, {"Errors", c}, {"Turns", 5 * c}, {"Losses", c}});
            worked |= each.worked;
            errors += each.errors;
        }
        check(!worked && errors == 20, "a program that fails each time never works");
        step = watch.step({{"Attempts", 20}, {"Errors", 20}, {"Turns", 130}, {"Losses", 20}});
        check(step.worked, "and one that goes on for many turns does");
    }

    //  The texts, and the list of the runs.
    {
        Part rocket;
        rocket.name = "Team GO Rocket battle";
        rocket.failed = 7;
        rocket.failed_ms = 21 * MIN;
        rocket.row = 12;
        rocket.row_ms = 40 * MIN;
        rocket.row_since = START;
        rocket.reasons = {{"too many screens", 6}, {"back on the map", 1}};
        Part eggs;
        eggs.name = "Eggs";
        eggs.nothing = 3;
        Part gifts;
        gifts.name = "Gifts";
        gifts.worked = 4;
        const std::vector<Part> parts{rocket, eggs, gifts};
        const std::string text = part_text(rocket);
        check(text.find("failed 7 of 7 times (21 min), 12 in a row since ") != std::string::npos &&
            text.find("Why: too many screens (6x); back on the map (1x)") != std::string::npos, "a line of the block");
        const std::vector<std::string> lines = block(parts);
        check(lines.size() == 4 && lines[0].find("21 min together") != std::string::npos &&
            lines[2].find("Eggs 3 times") != std::string::npos && lines[3].find("Gifts 4 times") != std::string::npos, "the block of a run");
        check(block({gifts}).front() == "Nothing failed in this run." && block({}).empty(), "the block of a run without failures, or without parts");
        check(short_list(parts).find('\n') == std::string::npos && short_list({gifts}).empty(), "the short list for Discord");
        const std::vector<Part> back = from_json(to_json(parts));
        check(back.size() == 3 && back[0].name == rocket.name && back[0].failed == 7 && back[0].failed_ms == rocket.failed_ms &&
            back[0].row == 12 && back[0].row_since == START && back[0].reasons.size() == 2 && back[0].reasons[0].count == 6 &&
            back[1].nothing == 3 && back[2].worked == 4, "the parts come back from the list of the runs");
        Part sum;
        add_counts(sum, rocket);
        add_counts(sum, rocket);
        check(sum.failed == 14 && sum.reasons.size() == 2 && sum.reasons[0].count == 12, "the parts of two runs add up");

        Alert alert;
        alert.program = "Pokemon GO: Auto Play";
        alert.part = rocket.name;
        alert.failures = 5;
        alert.lost_ms = 10 * MIN;
        alert.since = START;
        alert.why = "too many screens";
        check(alert_title(alert) == "Failed 5 times in a row: Team GO Rocket battle" && alert_fields(alert, "1").size() == 5 &&
            alert_fields(alert, "1")[4].second == "10 min", "the message");
        alert.works_again = true;
        check(alert_title(alert) == "Works again: Team GO Rocket battle", "the message that it works again");
        std::vector<Part> many(200, gifts);
        check(to_json(many).size() == 200, "all parts of a long run are kept");
        check(clean_reason("a\n  b") == "a b" && clean_reason(std::string(500, 'x')).size() <= 160, "a reason is one line, and not long");
        check(reason_key("no name read ('Nido 12') at 3") == reason_key("no name read ('x') at 44"), "what was read is no other reason");
    }
    return failed;
}


}
}
}

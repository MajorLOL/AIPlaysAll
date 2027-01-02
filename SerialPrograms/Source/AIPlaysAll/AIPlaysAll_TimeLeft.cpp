/*  AIPlaysAll: how long a program still takes
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStringList>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll_InstancePaths.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_RunStats.h"
#include "AIPlaysAll_StoryProgress.h"
#include "AIPlaysAll_TimeLeft.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace TimeLeft{


namespace{

const int64_t SECOND = 1000;
const int64_t MINUTE = 60 * SECOND;
const int64_t HOUR = 60 * MINUTE;

//  The last runs count, not those of months ago on an older build.
const size_t LAST_RUNS = 20;
const size_t LAST_PARTS = 5;
//  So many runs with the same options, or of the same installation, are enough
//  to leave the others out.
const size_t ENOUGH_RUNS = 3;
//  So many parts must be known before the others count as the average one.
const size_t ENOUGH_PARTS = 5;
//  Shorter than this a part was passed over, not played.
const int64_t PASSED_OVER = 3 * SECOND;
//  The file of the pieces keeps this many, of about this many bytes each.
const size_t KEEP_PIECES = 5000;
const qint64 PIECE_BYTES = 250;

int64_t clock_ms(){
    return QDateTime::currentMSecsSinceEpoch();
}

//  The value at "part" (0 to 1) of a sorted list that is not empty.
int64_t at_part(const std::vector<int64_t>& sorted, double part){
    const double place = part * (double)(sorted.size() - 1);
    const size_t low = (size_t)place;
    const size_t high = std::min(low + 1, sorted.size() - 1);
    return sorted[low] + (int64_t)std::llround((place - (double)low) * (double)(sorted[high] - sorted[low]));
}
int64_t middle(std::vector<int64_t> values){
    std::sort(values.begin(), values.end());
    return at_part(values, 0.5);
}

//  One number when they are alike, else from low to high.
void set_times(Estimate& out, std::vector<int64_t> times){
    std::sort(times.begin(), times.end());
    const bool many = times.size() >= 4;
    out.low_ms = at_part(times, many ? 0.25 : 0);
    out.high_ms = at_part(times, many ? 0.75 : 1);
    if (out.high_ms - out.low_ms < 5 * MINUTE || out.high_ms < out.low_ms + out.low_ms / 2){
        out.low_ms = out.high_ms = at_part(times, 0.5);
    }
}

//  "Pokemon FRLG" and "PokemonFRLG" are the same game.
std::string plain(const std::string& name){
    std::string out;
    for (char ch : name){
        if (ch >= 'A' && ch <= 'Z'){
            out += (char)(ch - 'A' + 'a');
        }else if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')){
            out += ch;
        }
    }
    return out;
}

bool ended_by_itself(const RunStats::Run& run){
    return run.end == RunStats::End::FINISHED || run.end == RunStats::End::MISSED;
}

}


//  ---------------------------------------------------------------------
//  From the runs
//  ---------------------------------------------------------------------

bool same_program(const RunStats::Run& run, const Asked& asked){
    if (!run.id.empty() && !asked.id.empty()){
        return run.id == asked.id;
    }
    if (!asked.title.empty()){
        return run.program == asked.title;
    }
    const size_t colon = run.program.rfind(": ");
    return colon != std::string::npos && run.program.substr(colon + 2) == asked.name &&
        plain(run.program.substr(0, colon)) == plain(asked.id.substr(0, asked.id.find(':')));
}

bool is_luck(const std::string& name){
    const QString text = QString::fromStdString(name).toLower();
    if (text.contains("rng")){
        return false;   //  It knows when it comes.
    }
    return text.contains("shiny hunt") || text.contains("reset");
}

Estimate from_runs(const std::vector<RunStats::Run>& runs, const Asked& asked){
    Estimate out;
    std::vector<const RunStats::Run*> own;
    for (const RunStats::Run& run : runs){
        if (run.ran_ms > 0 && same_program(run, asked)){
            own.push_back(&run);
        }
    }

    //  A story goes on from its save: how long its runs took says nothing.
    if (std::any_of(own.begin(), own.end(), [](const RunStats::Run* run){ return run->badges_had >= 0; })){
        out.story = true;
        return out;
    }

    if (is_luck(asked.name)){
        int64_t ran_ms = 0;
        uint64_t ended = 0;
        uint64_t shinies = 0;
        for (const RunStats::Run* run : own){
            ran_ms += run->ran_ms;
            ended += ended_by_itself(*run) ? 1 : 0;
            shinies += run->shinies;
        }
        const uint64_t came = std::max(ended, shinies);
        out.kind = Kind::LUCK;
        out.runs = own.size();
        if (came > 0){
            out.low_ms = out.high_ms = ran_ms / (int64_t)came;
        }
        return out;
    }

    //  The runs that ended by themselves, those that are most like this one.
    const auto times = [&](bool settings, bool installation){
        std::vector<int64_t> list;
        for (const RunStats::Run* run : own){
            if (ended_by_itself(*run) && (!settings || run->settings == asked.settings) &&
                (!installation || run->installation == asked.installation)
            ){
                list.push_back(run->ran_ms);
            }
        }
        //  One that was done at once had nothing to do.
        if (std::any_of(list.begin(), list.end(), [](int64_t ms){ return ms >= MINUTE; })){
            std::erase_if(list, [](int64_t ms){ return ms < MINUTE; });
        }
        if (list.size() > LAST_RUNS){
            list.erase(list.begin(), list.end() - (std::ptrdiff_t)LAST_RUNS);
        }
        return list;
    };
    std::vector<int64_t> took;
    if (!asked.settings.empty()){
        took = times(true, true);
        if (took.size() < ENOUGH_RUNS){
            took = times(true, false);
        }
    }
    if (took.empty()){
        took = times(false, true);
        if (took.size() < ENOUGH_RUNS){
            took = times(false, false);
        }
    }

    if (took.empty()){
        const auto stopped = std::count_if(own.begin(), own.end(), [](const RunStats::Run* run){
            return run->end == RunStats::End::STOPPED && run->ran_ms >= 5 * MINUTE;
        });
        if (stopped >= 2){
            out.kind = Kind::UNTIL_STOP;
            out.runs = (size_t)stopped;
        }
        return out;
    }
    out.runs = took.size();

    //  What is left of those that took longer than this one does by now.
    std::vector<int64_t> left;
    for (int64_t ms : took){
        if (ms > asked.ran_ms){
            left.push_back(ms - asked.ran_ms);
        }
    }
    //  (A single one of many that took very long says little.)
    if (left.empty() || (took.size() >= 5 && left.size() * 5 <= took.size())){
        out.kind = Kind::LONGER;
        out.low_ms = out.high_ms = middle(took);
        return out;
    }
    out.kind = Kind::ENDS;
    set_times(out, std::move(left));
    return out;
}

std::string settings_key(const std::string& options_json){
    const QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(options_json));
    if (!doc.isObject()){
        return std::string();
    }
    QJsonObject options = doc.object();
    for (const QString& key : options.keys()){
        if (key.contains("NOTIF", Qt::CaseInsensitive)){
            options.remove(key);
        }
    }
    if (options.isEmpty()){
        return std::string();
    }
    return QCryptographicHash::hash(
        QJsonDocument(options).toJson(QJsonDocument::Compact), QCryptographicHash::Sha256
    ).toHex().left(12).toStdString();
}


//  ---------------------------------------------------------------------
//  From the parts of a story
//  ---------------------------------------------------------------------

QJsonObject to_json(const Piece& piece){
    QJsonObject json;
    json["ended"] = (qint64)piece.ended;
    json["game"] = QString::fromStdString(piece.game);
    if (!piece.installation.empty()){
        json["installation"] = QString::fromStdString(piece.installation);
    }
    json["part"] = QString::fromStdString(piece.part);
    json["number"] = (qint64)piece.number;
    json["count"] = (qint64)piece.count;
    json["ms"] = (qint64)piece.ms;
    if (!piece.from_start){
        json["from_start"] = false;
    }
    if (!piece.done){
        json["done"] = false;
    }
    return json;
}
Piece piece_from_json(const QJsonObject& json){
    Piece piece;
    piece.ended = json.value("ended").toInteger();
    piece.game = json.value("game").toString().toStdString();
    piece.installation = json.value("installation").toString().toStdString();
    piece.part = json.value("part").toString().toStdString();
    piece.number = (size_t)std::max<qint64>(0, json.value("number").toInteger());
    piece.count = (size_t)std::max<qint64>(0, json.value("count").toInteger());
    piece.ms = std::max<qint64>(0, json.value("ms").toInteger());
    piece.from_start = json.value("from_start").toBool(true);
    piece.done = json.value("done").toBool(true);
    return piece;
}

Estimate from_story(const std::vector<Piece>& pieces, const std::vector<RunStats::Run>& runs, const StoryNow& now){
    Estimate out;
    out.story = true;

    //  The pieces of a part, one after the other, until it was done. A part of
    //  which the beginning is not here does not count.
    struct Open{
        int64_t ms = 0;
        bool whole = true;
    };
    std::map<std::string, std::map<std::string, Open>> open;    //  installation -> part
    std::map<std::string, std::vector<int64_t>> played;         //  part -> how long, oldest first
    std::map<size_t, std::string> place;                        //  number -> part, as the story is now
    for (const Piece& piece : pieces){
        if (piece.game != now.game){
            continue;
        }
        std::map<std::string, Open>& here = open[piece.installation];
        if (piece.number == 1 && piece.from_start){
            here.clear();       //  A new game: what was not finished of the old one is over.
        }
        if (piece.count == now.count){
            place[piece.number] = piece.part;
        }
        const auto [it, fresh] = here.try_emplace(piece.part);
        if (fresh){
            it->second.whole = piece.from_start;
        }
        it->second.ms += piece.ms;
        if (piece.done){
            if (it->second.whole){
                played[piece.part].push_back(it->second.ms);
            }
            here.erase(it);
        }
    }

    //  How long a part takes: -1 when it was never played.
    const auto takes = [&](const std::string& part) -> int64_t{
        const auto it = played.find(part);
        if (it == played.end()){
            return -1;
        }
        std::vector<int64_t> list;
        for (int64_t ms : it->second){
            if (ms >= PASSED_OVER){
                list.push_back(ms);
            }
        }
        if (list.empty()){
            return 0;           //  It is passed over each time.
        }
        if (list.size() > LAST_PARTS){
            list.erase(list.begin(), list.end() - (std::ptrdiff_t)LAST_PARTS);
        }
        return middle(std::move(list));
    };
    int64_t sum = 0;
    size_t known = 0;
    for (const auto& item : played){
        const int64_t ms = takes(item.first);
        if (ms > 0){
            sum += ms;
            known++;
        }
    }
    const int64_t average = known > 0 ? sum / (int64_t)known : 0;

    //  This part.
    int64_t whole_part = takes(now.part);
    if (whole_part < 0 && !now.title.empty()){
        for (const RunStats::Run& run : runs){
            if (run.badges_had < 0){
                continue;
            }
            for (const PartCounts::Part& part : run.parts){
                if (part.name == now.title && part.worked > 0 && part.worked_ms >= PASSED_OVER){
                    whole_part = (part.worked_ms + part.failed_ms) / (int64_t)part.worked;      //  (the last run counts)
                }
            }
        }
    }
    int64_t before = 0;
    double begun_at = now.begun_at;
    if (const auto here = open.find(now.installation); here != open.end()){
        if (const auto it = here->second.find(now.part); it != here->second.end() && it->second.whole){
            before = it->second.ms;
            begun_at = 0;
        }
    }
    const auto left_of = [&](int64_t whole){
        return std::max<int64_t>(0, (int64_t)std::llround((double)whole * (1.0 - std::clamp(begun_at, 0.0, 1.0))) - before - now.ms);
    };
    if (whole_part > 0){
        out.part_ms = left_of(whole_part);
    }

    //  And the parts after it.
    int64_t whole = out.part_ms >= 0 ? out.part_ms : left_of(average);
    size_t not_known = 0;
    size_t come = 0;
    for (size_t number = now.number + 1; number <= now.count; number++){
        come++;
        const auto it = place.find(number);
        const int64_t ms = it == place.end() ? -1 : takes(it->second);
        whole += ms < 0 ? average : ms;
        not_known += ms < 0 ? 1 : 0;
    }
    if (not_known == 0 ? out.part_ms >= 0 : known >= ENOUGH_PARTS){
        out.low_ms = out.high_ms = whole;
        out.rough = not_known * 2 > come;
    }
    if (out.part_ms >= 0 || out.low_ms >= 0){
        out.kind = Kind::STORY;
    }
    return out;
}


//  ---------------------------------------------------------------------
//  The run that goes on
//  ---------------------------------------------------------------------

namespace{

struct Live{
    bool on = false;
    std::string id;
    std::string title;
    std::string settings;
    std::string installation;
    int64_t started = 0;
    int64_t average = 0;        //  tell_average()
    int64_t latest_end = 0;     //  tell_latest_end()
    //  The story.
    std::string game;           //  empty: none
    std::string part;           //  empty: no part yet
    std::string part_title;
    size_t number = 0;
    size_t count = 0;
    size_t first_step = 0;      //  the first step of it in this run; 0: not told yet
    size_t last_step = 0;
    size_t steps = 0;
    int64_t part_started = 0;
    int64_t story_over = 0;     //  the story ended, and the program is about to
};
struct State{
    std::mutex lock;
    Live live;
    int64_t worked_out = 0;     //  when "last" was
    Estimate last;
    std::optional<Estimate> sample;
};
State& state(){
    static State one;
    return one;
}

QString pieces_path(){
    return QFileInfo(RunStats::runs_path()).dir().filePath("AIPlaysAll-StoryTimes.jsonl");
}
std::vector<Piece> read_pieces(const QString& path){
    std::vector<Piece> pieces;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)){
        return pieces;
    }
    for (const QByteArray& line : file.readAll().split('\n')){
        const QJsonDocument doc = QJsonDocument::fromJson(line.trimmed());
        if (doc.isObject() && doc.object().contains("part")){
            pieces.push_back(piece_from_json(doc.object()));
        }
    }
    return pieces;
}
bool append_piece(const QString& path, const Piece& piece){
    QDir().mkpath(QFileInfo(path).absolutePath());
    const QByteArray line = QJsonDocument(to_json(piece)).toJson(QJsonDocument::Compact) + "\n";
    if (QFileInfo(path).size() > (qint64)KEEP_PIECES * PIECE_BYTES){
        std::vector<Piece> pieces = read_pieces(path);
        pieces.push_back(piece);
        if (pieces.size() > KEEP_PIECES / 2){
            pieces.erase(pieces.begin(), pieces.end() - (std::ptrdiff_t)(KEEP_PIECES / 2));
        }
        QSaveFile out(path);
        if (!out.open(QIODevice::WriteOnly)){
            return false;
        }
        for (const Piece& item : pieces){
            out.write(QJsonDocument(to_json(item)).toJson(QJsonDocument::Compact) + "\n");
        }
        return out.commit();
    }
    QFile file(path);
    return file.open(QIODevice::Append) && file.write(line) == line.size();
}

//  The part that goes on ends here. Under the lock.
void close_part(Live& live, bool done, int64_t when){
    if (live.part.empty()){
        return;
    }
    Piece piece;
    piece.ended = when;
    piece.game = live.game;
    piece.installation = live.installation;
    piece.part = live.part;
    piece.number = live.number;
    piece.count = live.count;
    piece.ms = std::max<int64_t>(0, when - live.part_started);
    piece.from_start = live.first_step <= 1;
    piece.done = done;
    live.part.clear();
    if (!is_test_run() && (done || piece.ms >= SECOND)){
        (void)append_piece(pieces_path(), piece);
    }
}

//  The lists, read again only when their file changed.
struct Lists{
    std::shared_ptr<const std::vector<RunStats::Run>> runs;
    std::shared_ptr<const std::vector<Piece>> pieces;
};
template <typename Item, typename Read>
std::shared_ptr<const std::vector<Item>> kept(const QString& path, Read&& read){
    struct Kept{
        std::mutex lock;
        QString path;
        QDateTime modified;
        qint64 size = -2;
        std::shared_ptr<const std::vector<Item>> list;
    };
    static Kept one;
    std::lock_guard<std::mutex> lg(one.lock);
    const QFileInfo info(path);
    const bool there = info.exists();
    const QDateTime modified = there ? info.lastModified() : QDateTime();
    const qint64 size = there ? info.size() : -1;
    if (one.list == nullptr || one.path != path || one.size != size || one.modified != modified){
        one.list = std::make_shared<const std::vector<Item>>(read(path));
        one.path = path;
        one.modified = modified;
        one.size = size;
    }
    return one.list;
}
Lists lists(){
    Lists out;
    out.runs = kept<RunStats::Run>(RunStats::runs_path(), [](const QString& path){ return RunStats::read_runs(path); });
    out.pieces = kept<Piece>(pieces_path(), [](const QString& path){ return read_pieces(path); });
    return out;
}

}

void run_started(const std::string& id, const std::string& title, const std::string& options_json){
    Live live;
    live.on = true;
    live.id = id;
    live.title = title;
    live.settings = settings_key(options_json);
    live.installation = is_test_run() ? std::string() : RunStats::installation_name();
    live.started = clock_ms();
    std::lock_guard<std::mutex> lg(state().lock);
    state().live = std::move(live);
    state().worked_out = 0;
}
void run_ended(bool finished){
    std::lock_guard<std::mutex> lg(state().lock);
    Live& live = state().live;
    if (live.on){
        //  (A run that was to stop at this part is done with it too.)
        const bool done = finished && (live.number == live.count || (live.steps > 0 && live.last_step >= live.steps));
        close_part(live, done, live.story_over > 0 ? live.story_over : clock_ms());
    }
    live = Live();
}
std::pair<std::string, std::string> run_key(){
    std::lock_guard<std::mutex> lg(state().lock);
    return {state().live.id, state().live.settings};
}

void story_started(const std::string& game){
    std::lock_guard<std::mutex> lg(state().lock);
    Live& live = state().live;
    if (!live.on){
        return;
    }
    close_part(live, false, live.story_over > 0 ? live.story_over : clock_ms());
    live.game = game;
    live.story_over = 0;
}
void story_part(const std::string& id, const std::string& title, size_t number, size_t count){
    std::lock_guard<std::mutex> lg(state().lock);
    Live& live = state().live;
    const std::string& part = id.empty() ? title : id;
    if (!live.on || live.game.empty() || part == live.part){
        return;     //  (The same one again: back at the save in it.)
    }
    const int64_t when = clock_ms();
    close_part(live, number > live.number, when);
    live.part = part;
    live.part_title = title;
    live.number = number;
    live.count = count;
    live.first_step = 0;
    live.last_step = 0;
    live.steps = 0;
    live.part_started = when;
    state().worked_out = 0;
}
void story_step(size_t step, size_t count){
    std::lock_guard<std::mutex> lg(state().lock);
    Live& live = state().live;
    if (!live.part.empty()){
        live.first_step = live.first_step == 0 ? step : live.first_step;
        live.last_step = step;
        live.steps = count;
    }
}
void story_ended(){
    std::lock_guard<std::mutex> lg(state().lock);
    Live& live = state().live;
    if (live.on && !live.game.empty()){
        live.story_over = clock_ms();
    }
}

void tell_average(int64_t ms){
    std::lock_guard<std::mutex> lg(state().lock);
    if (state().live.on){
        state().live.average = ms;
    }
}
void tell_latest_end(int64_t when){
    std::lock_guard<std::mutex> lg(state().lock);
    if (state().live.on){
        state().live.latest_end = when;
    }
}

namespace{

Estimate work_out(const Live& live, int64_t when){
    if (!live.game.empty() && !live.part.empty() && live.count > 0){
        StoryNow story;
        story.game = live.game;
        story.installation = live.installation;
        story.part = live.part;
        story.title = live.part_title;
        story.number = live.number;
        story.count = live.count;
        story.ms = when - live.part_started;
        if (live.first_step > 1 && live.steps > 0){
            story.begun_at = (double)(live.first_step - 1) / (double)live.steps;
        }
        const Lists all = lists();
        return from_story(*all.pieces, *all.runs, story);
    }
    if (!live.game.empty()){
        Estimate out;
        out.story = true;       //  It is about to say which part it plays.
        return out;
    }
    if (live.latest_end > 0){
        Estimate out;
        out.kind = Kind::ENDS;
        out.at_most = true;
        out.low_ms = out.high_ms = std::max<int64_t>(0, live.latest_end - when);
        return out;
    }
    if (live.average > 0){
        Estimate out;
        out.kind = Kind::LUCK;
        out.low_ms = out.high_ms = live.average;
        return out;
    }
    Asked asked;
    asked.id = live.id;
    asked.title = live.title;
    const size_t colon = live.title.rfind(": ");
    asked.name = colon == std::string::npos ? live.title : live.title.substr(colon + 2);
    asked.installation = live.installation;
    asked.settings = live.settings;
    asked.ran_ms = when - live.started;
    return from_runs(*lists().runs, asked);
}

Estimate work_out_usual(const std::string& id, const std::string& name){
    Asked asked;
    asked.id = id;
    asked.title = program_title(id);
    asked.name = name;
    asked.installation = RunStats::installation_name();
    const Estimate out = from_runs(*lists().runs, asked);
    return (out.kind == Kind::ENDS || out.kind == Kind::LUCK) && out.low_ms > 0 ? out : Estimate();
}

}

//  (The pages ask with each frame.)
Estimate now(){
    const int64_t when = clock_ms();
    Live live;
    {
        std::lock_guard<std::mutex> lg(state().lock);
        if (state().sample.has_value()){
            return *state().sample;
        }
        if (!state().live.on){
            return Estimate();
        }
        if (std::abs(when - state().worked_out) < SECOND){
            return state().last;
        }
        live = state().live;
    }
    const Estimate out = work_out(live, when);
    std::lock_guard<std::mutex> lg(state().lock);
    if (state().live.started == live.started && state().live.part == live.part){
        state().last = out;
        state().worked_out = when;
    }
    return out;
}

Estimate usual(const std::string& id, const std::string& name){
    {
        std::lock_guard<std::mutex> lg(state().lock);
        if (state().sample.has_value()){
            return *state().sample;
        }
    }
    struct Known{
        int64_t when = 0;
        std::string id;
        Estimate estimate;
    };
    static std::mutex lock;
    static Known known;
    const int64_t when = clock_ms();
    std::lock_guard<std::mutex> lg(lock);
    if (known.id != id || std::abs(when - known.when) >= 3 * SECOND){
        known.estimate = work_out_usual(id, name);
        known.id = id;
        known.when = when;
    }
    return known.estimate;
}

void show_sample(const std::optional<Estimate>& estimate){
    std::lock_guard<std::mutex> lg(state().lock);
    state().sample = estimate;
}

void forget_story_times(){
    std::lock_guard<std::mutex> lg(state().lock);
    QFile::remove(pieces_path());
}


//  ---------------------------------------------------------------------
//  In words
//  ---------------------------------------------------------------------

QString about(int64_t ms){
    const int64_t step = ms < 10 * MINUTE ? MINUTE
        : ms < HOUR ? 5 * MINUTE
        : ms < 5 * HOUR ? 10 * MINUTE
        : ms < 10 * HOUR ? 30 * MINUTE
        : HOUR;
    const int64_t minutes = std::max<int64_t>(1, (ms + step / 2) / step * step / MINUTE);
    if (minutes < 60){
        return QString::number(minutes) + " min";
    }
    QString text = QString::number(minutes / 60) + " h";
    if (minutes % 60 != 0){
        text += " " + QString::number(minutes % 60) + " min";
    }
    return text;
}

namespace{

//  The time of day after "left", when that is today or tonight.
QString time_at(int64_t now, int64_t left, bool exact){
    if (left >= 24 * HOUR){
        return QString();
    }
    const int64_t step = exact || left < 10 * MINUTE ? MINUTE : 5 * MINUTE;
    return QDateTime::fromMSecsSinceEpoch((now + left + step / 2) / step * step).toString("HH:mm");
}
//  "20 min - 3 h"
QString range(const Estimate& estimate){
    return about(estimate.low_ms) + " - " + about(estimate.high_ms);
}
bool one_number(const Estimate& estimate){
    return about(estimate.low_ms) == about(estimate.high_ms);
}

}

QString line(const Estimate& estimate, int64_t now){
    switch (estimate.kind){
    case Kind::ENDS:{
        if (estimate.high_ms < MINUTE){
            return tr_ui("Almost done");
        }
        if (!one_number(estimate)){
            return tr_ui("About %1 to %2 left").arg(about(estimate.low_ms), about(estimate.high_ms));
        }
        const QString until = time_at(now, estimate.low_ms, estimate.at_most);
        if (estimate.at_most){
            return until.isEmpty() ? tr_ui("At most %1 left").arg(about(estimate.low_ms))
                : tr_ui("At most %1 left, until %2").arg(about(estimate.low_ms), until);
        }
        return until.isEmpty() ? tr_ui("About %1 left").arg(about(estimate.low_ms))
            : tr_ui("About %1 left, until about %2").arg(about(estimate.low_ms), until);
    }
    case Kind::STORY:{
        QStringList parts;
        if (estimate.part_ms == 0){
            parts << tr_ui("This part takes longer than before");
        }else if (estimate.part_ms > 0){
            parts << tr_ui("This part: about %1 left").arg(about(estimate.part_ms));
        }
        if (estimate.low_ms >= 0){
            parts << (estimate.rough ? tr_ui("The story: roughly %1 left") : tr_ui("The story: about %1 left")).arg(about(estimate.low_ms));
        }
        return parts.join(QString("  ") + QChar(0x00B7) + "  ");
    }
    case Kind::LUCK:
        return estimate.low_ms > 0
            ? tr_ui("A matter of luck: every %1 on average").arg(about(estimate.low_ms))
            : tr_ui("A matter of luck: no average from your runs yet");
    case Kind::UNTIL_STOP:
        return tr_ui("No end time: you stopped your earlier runs yourself");
    case Kind::LONGER:
        return tr_ui("Takes longer than before (that was about %1)").arg(about(estimate.low_ms));
    default:
        return estimate.story
            ? tr_ui("Time left: known after a few parts of the story")
            : tr_ui("Time left: known once a run has ended by itself");
    }
}

QString short_line(const Estimate& estimate){
    if ((estimate.kind != Kind::ENDS && estimate.kind != Kind::STORY) || estimate.low_ms < 0){
        return QString();
    }
    if (estimate.high_ms < MINUTE){
        return tr_ui("Almost done");
    }
    if (estimate.at_most){
        return tr_ui("At most %1 left").arg(about(estimate.low_ms));
    }
    return tr_ui("%1 left").arg(one_number(estimate) ? "~" + about(estimate.low_ms) : range(estimate));
}

QString usual_line(const Estimate& estimate){
    if (estimate.low_ms <= 0){
        return QString();
    }
    if (estimate.kind == Kind::LUCK){
        return tr_ui("A matter of luck: every %1 on average").arg(about(estimate.low_ms));
    }
    if (estimate.kind != Kind::ENDS){
        return QString();
    }
    if (estimate.runs == 1){
        return tr_ui("Took about %1 the last time").arg(about(estimate.low_ms));
    }
    return one_number(estimate)
        ? tr_ui("Takes about %1, from your last %2 runs").arg(about(estimate.low_ms)).arg((qulonglong)estimate.runs)
        : tr_ui("Takes about %1 to %2, from your last %3 runs").arg(about(estimate.low_ms), about(estimate.high_ms)).arg((qulonglong)estimate.runs);
}

std::vector<std::pair<QString, QString>> numbers(const Estimate& estimate, int64_t now){
    std::vector<std::pair<QString, QString>> out;
    switch (estimate.kind){
    case Kind::ENDS:{
        if (estimate.high_ms < MINUTE){
            break;
        }
        if (!one_number(estimate)){
            out.emplace_back(range(estimate), tr_ui("still to go"));
            break;
        }
        const QString until = time_at(now, estimate.low_ms, estimate.at_most);
        if (estimate.at_most){
            out.emplace_back(about(estimate.low_ms), until.isEmpty() ? tr_ui("still to go at most") : tr_ui("still to go at most, until %1").arg(until));
        }else{
            out.emplace_back("~" + about(estimate.low_ms), until.isEmpty() ? tr_ui("still to go") : tr_ui("still to go, until about %1").arg(until));
        }
        break;
    }
    case Kind::STORY:
        if (estimate.part_ms > 0){
            out.emplace_back("~" + about(estimate.part_ms), tr_ui("still to go in this part"));
        }
        if (estimate.low_ms > 0){
            out.emplace_back("~" + about(estimate.low_ms), estimate.rough ? tr_ui("roughly, still to go in the story") : tr_ui("still to go in the story"));
        }
        break;
    case Kind::LUCK:
        if (estimate.low_ms > 0){
            out.emplace_back("~" + about(estimate.low_ms), tr_ui("on average, by luck"));
        }
        break;
    default:
        break;
    }
    return out;
}

QJsonObject to_json(const Estimate& estimate){
    QJsonObject json;
    json["kind"] = (int)estimate.kind;
    json["low"] = (qint64)estimate.low_ms;
    json["high"] = (qint64)estimate.high_ms;
    json["part"] = (qint64)estimate.part_ms;
    json["at_most"] = estimate.at_most;
    json["rough"] = estimate.rough;
    json["story"] = estimate.story;
    json["runs"] = (qint64)estimate.runs;
    return json;
}
Estimate estimate_from_json(const QJsonObject& json){
    Estimate out;
    const int kind = json.value("kind").toInt();
    if (kind < 0 || kind > (int)Kind::LONGER){
        return out;
    }
    out.kind = (Kind)kind;
    out.low_ms = json.value("low").toInteger(-1);
    out.high_ms = json.value("high").toInteger(-1);
    out.part_ms = json.value("part").toInteger(-1);
    out.at_most = json.value("at_most").toBool();
    out.rough = json.value("rough").toBool();
    out.story = json.value("story").toBool();
    out.runs = (size_t)std::max<qint64>(0, json.value("runs").toInteger());
    return out;
}


//  ---------------------------------------------------------------------
//  The test
//  ---------------------------------------------------------------------

namespace{

class Test_TimeLeft : public UnitTest{
public:
    Test_TimeLeft()
        : UnitTest("AIPlaysAll::TimeLeft")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        std::string wrong = check_runs();
        if (wrong.empty()){
            wrong = check_story();
        }
        if (wrong.empty()){
            wrong = check_words();
        }
        if (!wrong.empty()){
            return wrong;
        }
        return true;
    }

private:
    static RunStats::Run one(
        const std::string& program, int64_t minutes, RunStats::End end = RunStats::End::FINISHED,
        const std::string& settings = "a", const std::string& installation = "", uint64_t shinies = 0
    ){
        static int64_t ended = 1000;
        RunStats::Run run;
        run.ended = ended++;
        run.program = program;
        run.ran_ms = minutes * MINUTE;
        run.end = end;
        run.settings = settings;
        run.installation = installation;
        run.shinies = shinies;
        return run;
    }
    static std::string text(const Estimate& e){
        return "kind " + std::to_string((int)e.kind) + ", " + std::to_string(e.low_ms / MINUTE) + " to " +
            std::to_string(e.high_ms / MINUTE) + " min, part " + std::to_string(e.part_ms / MINUTE) + ", runs " + std::to_string(e.runs);
    }

    static std::string check_runs(){
        using RunStats::End;
        const std::string EGGS = "Pokemon SV: Egg Hatcher";
        Asked asked;
        asked.id = "PokemonSV:EggHatcher";
        asked.title = EGGS;
        asked.name = "Egg Hatcher";
        asked.settings = "a";
        const auto is = [&](const std::vector<RunStats::Run>& runs, Kind kind, int64_t low, int64_t high){
            const Estimate e = from_runs(runs, asked);
            return e.kind == kind && e.low_ms == (low < 0 ? -1 : low * MINUTE) && e.high_ms == (high < 0 ? -1 : high * MINUTE);
        };

        std::vector<RunStats::Run> runs;
        if (!is(runs, Kind::UNKNOWN, -1, -1)){
            return "Without runs: " + text(from_runs(runs, asked));
        }
        runs = {one(EGGS, 60), one(EGGS, 64), one(EGGS, 62), one("Pokemon SV: Other", 5), one(EGGS, 20, End::STOPPED)};
        asked.ran_ms = 20 * MINUTE;
        if (!is(runs, Kind::ENDS, 42, 42)){
            return "Three runs that are alike: " + text(from_runs(runs, asked));
        }
        asked.ran_ms = 61 * MINUTE;
        if (!is(runs, Kind::ENDS, 2, 2)){
            return "At the end of a run: " + text(from_runs(runs, asked));
        }
        asked.ran_ms = 70 * MINUTE;
        if (!is(runs, Kind::LONGER, 62, 62)){
            return "Longer than all: " + text(from_runs(runs, asked));
        }
        //  Another number of boxes: the run with the same options counts.
        runs.push_back(one(EGGS, 200, End::FINISHED, "b"));
        asked.settings = "b";
        if (!is(runs, Kind::ENDS, 130, 130)){
            return "The same options: " + text(from_runs(runs, asked));
        }
        //  Options that were never used: all of them, which are far apart.
        asked.settings = "c";
        asked.ran_ms = 0;
        if (const Estimate e = from_runs(runs, asked);
            e.kind != Kind::ENDS || e.runs != 4 || e.low_ms != 61 * MINUTE + 30 * SECOND || e.high_ms != 98 * MINUTE
        ){
            return "Other options: " + text(e);
        }
        //  This installation has enough runs of its own.
        for (int c = 0; c < 3; c++){
            runs.push_back(one(EGGS, 90, End::FINISHED, "a", "Second"));
        }
        asked.installation = "Second";
        if (!is(runs, Kind::ENDS, 90, 90)){
            return "The own installation: " + text(from_runs(runs, asked));
        }
        //  One that was done at once had nothing to do, and one very long one
        //  of many is not what this run becomes.
        runs = {one(EGGS, 0), one(EGGS, 30), one(EGGS, 31), one(EGGS, 29), one(EGGS, 30), one(EGGS, 600)};
        runs[0].ran_ms = 4 * SECOND;
        asked.installation.clear();
        if (!is(runs, Kind::ENDS, 30, 30)){
            return "One that was done at once: " + text(from_runs(runs, asked));
        }
        asked.ran_ms = 40 * MINUTE;
        if (!is(runs, Kind::LONGER, 30, 30)){
            return "One very long one: " + text(from_runs(runs, asked));
        }
        runs = {one(EGGS, 90, End::STOPPED), one(EGGS, 300, End::STOPPED), one(EGGS, 10, End::FAILED)};
        if (!is(runs, Kind::UNTIL_STOP, -1, -1)){
            return "Always stopped: " + text(from_runs(runs, asked));
        }
        runs.push_back(one(EGGS, 120));
        runs.back().badges_had = 2;
        if (const Estimate e = from_runs(runs, asked); e.kind != Kind::UNKNOWN || !e.story){
            return "The runs of a story: " + text(e);
        }

        //  Luck: two shinies in ten hours, and what this run did by now does
        //  not count.
        const std::string HUNT = "Pokemon FRLG: Shiny Hunt - Fishing";
        runs = {one(HUNT, 400, End::STOPPED), one(HUNT, 50, End::FINISHED, "", "", 1), one(HUNT, 150, End::FINISHED, "", "", 1)};
        asked.title = HUNT;
        asked.name = "Shiny Hunt - Fishing";
        asked.ran_ms = 2000 * MINUTE;
        if (!is(runs, Kind::LUCK, 300, 300)){
            return "Luck: " + text(from_runs(runs, asked));
        }
        runs.erase(runs.begin() + 1, runs.end());
        if (!is(runs, Kind::LUCK, -1, -1)){
            return "Luck without a shiny: " + text(from_runs(runs, asked));
        }
        if (!is_luck("Stats Reset - Regi") || is_luck("Overworld Shiny RNG") || is_luck("Egg Autonomous")){
            return "Which programs wait for luck.";
        }

        //  A run of before the identifiers, and one of after.
        Asked by_id;
        by_id.id = "PokemonSV:EggHatcher";
        by_id.name = "Egg Hatcher";
        RunStats::Run run = one(EGGS, 1);
        if (!same_program(run, by_id) || same_program(one("Pokemon BDSP: Egg Hatcher", 1), by_id) || same_program(one("Pokemon SV: Egg", 1), by_id)){
            return "A run without an identifier.";
        }
        run.id = "PokemonSV:EggHatcher";
        run.program = "Pokemon SV: A Newer Name";
        if (!same_program(run, by_id)){
            return "A run with an identifier.";
        }
        const RunStats::Run back = RunStats::from_json(RunStats::to_json(run));
        if (back.id != run.id || back.settings != "a"){
            return "The identifier and the options do not come back from the list.";
        }
        const std::string key = settings_key(R"({"BOXES": 3, "NOTIFICATIONS": {"x": 1}})");
        if (key.empty() || key != settings_key(R"({"NOTIFICATIONS": {"x": 2}, "BOXES": 3})") ||
            key == settings_key(R"({"BOXES": 4, "NOTIFICATIONS": {"x": 1}})") || !settings_key("").empty()
        ){
            return "The key of the options.";
        }
        return std::string();
    }

    static std::string check_story(){
        const std::string GAME = "Pokemon FireRed: Auto Story";
        std::vector<Piece> pieces;
        const auto add = [&](size_t number, int64_t minutes, bool done = true, bool from_start = true){
            Piece piece;
            piece.ended = (int64_t)pieces.size();
            piece.game = GAME;
            piece.part = "P" + std::to_string(number);
            piece.number = number;
            piece.count = 8;
            piece.ms = minutes * MINUTE;
            piece.done = done;
            piece.from_start = from_start;
            pieces.push_back(piece_from_json(to_json(piece)));
        };
        StoryNow now;
        now.game = GAME;
        now.part = "P2";
        now.title = "Second part";
        now.number = 2;
        now.count = 8;
        now.ms = 5 * MINUTE;
        Estimate e = from_story(pieces, {}, now);
        if (e.kind != Kind::UNKNOWN || !e.story){
            return "A story that was never played: " + text(e);
        }
        //  The time of this part is in the runs of an older build.
        RunStats::Run old = one("Pokemon FRLG: Auto Story", 100);
        old.badges_had = 1;
        PartCounts::Part part;
        part.name = "Second part";
        part.worked = 2;
        part.worked_ms = 40 * MINUTE;
        old.parts = {part};
        e = from_story(pieces, {old}, now);
        if (e.kind != Kind::STORY || e.part_ms != 15 * MINUTE || e.low_ms != -1){
            return "A part of the older runs: " + text(e);
        }

        //  The whole story once: part 2 in two evenings, part 5 passed over.
        add(1, 10);
        add(2, 12, false);
        add(2, 18, true, false);
        add(3, 20);
        add(4, 40);
        add(5, 0);
        add(6, 60);
        add(7, 20);
        add(8, 30);
        e = from_story(pieces, {old}, now);
        if (e.part_ms != 25 * MINUTE || e.low_ms != (25 + 20 + 40 + 0 + 60 + 20 + 30) * MINUTE || e.rough){
            return "The story played once: " + text(e);
        }
        //  A part of which the beginning is not known says nothing of it.
        add(3, 1, true, false);
        //  A new game, of which part 2 was begun yesterday.
        add(1, 10);
        add(2, 20, false);
        e = from_story(pieces, {}, now);
        if (e.part_ms != 5 * MINUTE || e.low_ms != 175 * MINUTE){
            return "A part that was begun yesterday: " + text(e);
        }
        now.ms = 15 * MINUTE;
        e = from_story(pieces, {}, now);
        if (e.part_ms != 0 || e.low_ms != 170 * MINUTE){
            return "A part that takes longer: " + text(e);
        }
        //  The run began halfway, with a save of another program.
        now.installation = "Second";
        now.begun_at = 0.5;
        now.ms = 5 * MINUTE;
        e = from_story(pieces, {}, now);
        if (e.part_ms != 10 * MINUTE){
            return "Begun halfway: " + text(e);
        }
        //  A newer build has more parts: those are not known by their number.
        now.count = 18;
        e = from_story(pieces, {}, now);
        if (e.part_ms != 10 * MINUTE || e.low_ms != (10 + 16 * 30) * MINUTE || !e.rough){
            return "More parts than before: " + text(e);
        }
        now.game = "Pokemon LeafGreen: Auto Story";
        if (from_story(pieces, {}, now).kind != Kind::UNKNOWN){
            return "Another game.";
        }
        return std::string();
    }

    static std::string check_words(){
        if (about(20 * SECOND) != "1 min" || about(7 * MINUTE + 40 * SECOND) != "8 min" || about(43 * MINUTE) != "45 min" ||
            about(59 * MINUTE) != "1 h" || about(3 * HOUR + 18 * MINUTE) != "3 h 20 min" || about(7 * HOUR + 50 * MINUTE) != "8 h" ||
            about(31 * HOUR + 10 * MINUTE) != "31 h"
        ){
            return "The times are not rounded well.";
        }
        //  (Each kind has something to say, in every language.)
        const int64_t now = QDateTime(QDate(2027, 1, 2), QTime(13, 32)).toMSecsSinceEpoch();
        Estimate e;
        for (int kind = 0; kind <= (int)Kind::LONGER; kind++){
            e.kind = (Kind)kind;
            e.low_ms = e.high_ms = 45 * MINUTE;
            e.part_ms = 8 * MINUTE;
            e.runs = 3;
            if (line(e, now).isEmpty() || estimate_from_json(to_json(e)) != e){
                return "Nothing is said of kind " + std::to_string(kind) + ", or it does not come back.";
            }
        }
        e.kind = Kind::ENDS;
        if (!line(e, now).contains("45 min") || !line(e, now).contains("14:15") || !usual_line(e).contains("3") ||
            numbers(e, now).size() != 1 || !short_line(e).contains("~45 min")
        ){
            return "The line of a run that ends: " + line(e, now).toStdString();
        }
        e.low_ms = e.high_ms = 30 * HOUR;
        if (line(e, now).contains(":")){
            return "A time of day for a day later: " + line(e, now).toStdString();
        }
        e.kind = Kind::STORY;
        if (numbers(e, now).size() != 2 || !line(e, now).contains("8 min") || !line(e, now).contains("30 h")){
            return "The line of a story: " + line(e, now).toStdString();
        }
        e.kind = Kind::UNTIL_STOP;
        if (!numbers(e, now).empty() || !short_line(e).isEmpty() || !usual_line(e).isEmpty()){
            return "A number for a program that goes on until Stop.";
        }
        return std::string();
    }
};

}

void add_tests_TimeLeft(UnitTestDatabase& database){
    database.add<Test_TimeLeft>();
}


}
}
}

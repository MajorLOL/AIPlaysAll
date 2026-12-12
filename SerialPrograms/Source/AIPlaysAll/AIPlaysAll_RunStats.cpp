/*  AIPlaysAll: the statistics of the runs
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <memory>
#include <mutex>
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonDocument>
#include <QLabel>
#include <QPushButton>
#include <QSaveFile>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>
#include "AIPlaysAll_InstancePaths.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_Panel.h"
#include "AIPlaysAll_StoryProgress.h"
#include "AIPlaysAll_RunStats.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace RunStats{


namespace{

//  The list keeps this many runs.
const size_t KEEP = 1000;

std::mutex& file_lock(){
    static std::mutex lock;
    return lock;
}

const char* end_code(End end){
    switch (end){
    case End::STOPPED:
        return "stopped";
    case End::FAILED:
        return "error";
    default:
        return "finished";
    }
}
End end_of(const QString& code){
    if (code == "stopped"){
        return End::STOPPED;
    }
    if (code == "error"){
        return End::FAILED;
    }
    return End::FINISHED;
}

QString lower(const std::string& text){
    return QString::fromStdString(text).toLower();
}

}


std::map<std::string, uint64_t> parse_counters(const std::string& stats){
    std::map<std::string, uint64_t> out;
    //  The program's counters: "Label: 1,234" with " - " between them (also
    //  one a line).
    QString text = QString::fromStdString(stats);
    text.replace("\r", "");
    text.replace("\n", " - ");
    for (const QString& part : text.split(" - ", Qt::SkipEmptyParts)){
        const qsizetype colon = part.lastIndexOf(':');
        if (colon <= 0){
            continue;
        }
        const QString name = part.left(colon).trimmed();
        QString number = part.mid(colon + 1).trimmed();
        number.remove(',');
        bool ok = false;
        const qulonglong value = number.toULongLong(&ok);
        if (!ok || name.isEmpty()){
            continue;
        }
        out[name.toStdString()] += value;
    }
    return out;
}

uint64_t shinies_of(const std::map<std::string, uint64_t>& counters){
    uint64_t shinies = 0;
    for (const auto& item : counters){
        const QString name = lower(item.first);
        if (!name.contains("shin")){
            continue;
        }
        if (name.contains("non-shin") || name.contains("non shin") || name.contains("not shin") || name.contains("no shin")){
            continue;
        }
        shinies += item.second;
    }
    return shinies;
}

QJsonObject to_json(const Run& run){
    QJsonObject json;
    json["ended"] = (qint64)run.ended;
    json["ran_ms"] = (qint64)run.ran_ms;
    json["program"] = QString::fromStdString(run.program);
    if (!run.installation.empty()){
        json["installation"] = QString::fromStdString(run.installation);
    }
    json["end"] = end_code(run.end);
    if (!run.reason.empty()){
        json["reason"] = QString::fromStdString(run.reason);
    }
    if (!run.counters.empty()){
        json["counters"] = QString::fromStdString(run.counters);
    }
    json["shinies"] = (qint64)run.shinies;
    if (run.resets >= 0){
        json["resets"] = (qint64)run.resets;
    }
    if (run.badges_had >= 0){
        json["badges_won"] = run.badges_won;
        json["badges_had"] = run.badges_had;
        json["where"] = QString::fromStdString(run.where);
    }
    return json;
}

Run from_json(const QJsonObject& json){
    Run run;
    run.ended = json.value("ended").toInteger();
    run.ran_ms = json.value("ran_ms").toInteger();
    run.program = json.value("program").toString().toStdString();
    run.installation = json.value("installation").toString().toStdString();
    run.end = end_of(json.value("end").toString());
    run.reason = json.value("reason").toString().toStdString();
    run.counters = json.value("counters").toString().toStdString();
    run.shinies = (uint64_t)std::max<qint64>(0, json.value("shinies").toInteger());
    run.resets = json.contains("resets") ? json.value("resets").toInteger() : -1;
    if (json.contains("badges_had")){
        run.badges_won = json.value("badges_won").toInt();
        run.badges_had = json.value("badges_had").toInt();
        run.where = json.value("where").toString().toStdString();
    }
    return run;
}

Totals totals(const std::vector<Run>& runs, int64_t since){
    Totals out;
    for (const Run& run : runs){
        if (run.ended < since){
            continue;
        }
        out.runs++;
        switch (run.end){
        case End::FINISHED:
            out.finished++;
            break;
        case End::STOPPED:
            out.stopped++;
            break;
        case End::FAILED:
            out.failed++;
            break;
        }
        out.ran_ms += std::max<int64_t>(0, run.ran_ms);
        out.badges += std::max(0, run.badges_won);
        out.shinies += run.shinies;
        if (run.resets > 0){
            out.resets += (uint64_t)run.resets;
        }
    }
    return out;
}

QString duration_text(int64_t ms){
    const int64_t seconds = std::max<int64_t>(0, ms) / 1000;
    if (seconds < 60){
        return QString::number(seconds) + " s";
    }
    const int64_t minutes = seconds / 60;
    if (minutes < 60){
        return QString::number(minutes) + " min";
    }
    return QString::number(minutes / 60) + " h " + QString::number(minutes % 60) + " min";
}

QString totals_text(const Totals& totals){
    const QString dot = QString("  ") + QChar(0x00B7) + "  ";
    QString text = tr_ui("Runs: %1").arg((qulonglong)totals.runs);
    text += dot + duration_text(totals.ran_ms);
    text += dot + tr_ui("Badges: %1").arg(totals.badges);
    text += dot + tr_ui("Shinies: %1").arg((qulonglong)totals.shinies);
    text += dot + tr_ui("Errors: %1").arg((qulonglong)totals.failed);
    text += dot + tr_ui("Resets: %1").arg((qulonglong)totals.resets);
    return text;
}

QString runs_path(){
    return QDir(QString::fromStdString(shared_base_path())).filePath("UserSettings/AIPlaysAll-Runs.jsonl");
}
QString obs_text_path(){
    return QDir(QString::fromStdString(shared_base_path())).filePath("UserSettings/AIPlaysAll-Runs.txt");
}

std::vector<Run> read_runs(const QString& path){
    std::vector<Run> runs;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)){
        return runs;
    }
    for (const QByteArray& line : file.readAll().split('\n')){
        const QByteArray trimmed = line.trimmed();
        if (trimmed.isEmpty()){
            continue;
        }
        const QJsonDocument doc = QJsonDocument::fromJson(trimmed);
        if (!doc.isObject() || !doc.object().contains("ended")){
            continue;
        }
        runs.push_back(from_json(doc.object()));
    }
    return runs;
}

bool append_run(const QString& path, const Run& run){
    std::lock_guard<std::mutex> lg(file_lock());
    QDir().mkpath(QFileInfo(path).absolutePath());
    const QByteArray line = QJsonDocument(to_json(run)).toJson(QJsonDocument::Compact) + "\n";
    //  Now and then the list is cut back to the last KEEP runs.
    if (QFileInfo(path).size() > (qint64)KEEP * 600){
        std::vector<Run> runs = read_runs(path);
        runs.push_back(run);
        if (runs.size() > KEEP){
            runs.erase(runs.begin(), runs.end() - (ptrdiff_t)KEEP);
        }
        QSaveFile out(path);
        if (!out.open(QIODevice::WriteOnly)){
            return false;
        }
        for (const Run& item : runs){
            out.write(QJsonDocument(to_json(item)).toJson(QJsonDocument::Compact) + "\n");
        }
        return out.commit();
    }
    QFile file(path);
    if (!file.open(QIODevice::Append)){
        return false;
    }
    return file.write(line) == line.size();
}

namespace{

int64_t start_of_today(){
    return QDateTime(QDate::currentDate(), QTime(0, 0)).toMSecsSinceEpoch();
}

void write_obs_text(const std::vector<Run>& runs){
    const Totals today = totals(runs, start_of_today());
    const Totals all = totals(runs, 0);
    QString text = tr_ui("Today") + ": " + totals_text(today) + "\n";
    text += tr_ui("All runs") + ": " + totals_text(all) + "\n";
    QSaveFile out(obs_text_path());
    if (out.open(QIODevice::WriteOnly)){
        out.write(text.toUtf8());
        (void)out.commit();
    }
}

}

void record_program_end(
    const std::string& title, End end, const std::string& reason,
    const std::string& stats, int64_t ran_ms
){
    if (is_test_run()){
        return;
    }
    Run run;
    run.ended = QDateTime::currentMSecsSinceEpoch();
    run.ran_ms = ran_ms;
    run.program = title;
    run.end = end;
    run.reason = reason.size() > 300 ? reason.substr(0, 300) + "..." : reason;
    run.counters = stats;
    run.shinies = shinies_of(parse_counters(stats));
    if (!is_main_instance()){
        const QString id = QString::fromStdString(current_instance());
        QString name = InstanceRegistry(shared_base_path()).read(id, run.ended, false).name;
        if (name.isEmpty()){
            name = "Installation " + id;
        }
        run.installation = name.toStdString();
    }
    //  The resets of this program, when it counts them.
    const RunResets resets = run_resets();
    if (resets.known && !resets.program.empty() && title.size() >= resets.program.size() &&
        title.compare(title.size() - resets.program.size(), resets.program.size(), resets.program) == 0
    ){
        run.resets = (int64_t)resets.resets;
    }
    //  A story program of this run: its badges.
    const StoryProgress story = last_story_progress();
    if (!story.game.empty() && story.started_when > 0 && story.started_when >= run.ended - ran_ms - 5000){
        int had = 0;
        for (bool b : story.badges_had){
            had += b ? 1 : 0;
        }
        run.badges_had = had;
        run.badges_won = story.badges_at_start >= 0 ? std::max(0, had - story.badges_at_start) : 0;
        run.where = story.part;
    }
    const QString path = runs_path();
    (void)append_run(path, run);
    write_obs_text(read_runs(path));
}


//  ---------------------------------------------------------------------
//  The panel
//  ---------------------------------------------------------------------

namespace{

QLabel* label(QWidget* parent, const char* object_name, const QString& text){
    QLabel* out = new QLabel(text, parent);
    out->setObjectName(object_name);
    out->setWordWrap(true);
    out->setTextFormat(Qt::PlainText);
    return out;
}

QPushButton* button(QWidget* parent, const QString& text){
    QPushButton* out = new QPushButton(text, parent);
    out->setObjectName("ppSecondary");
    out->setCursor(Qt::PointingHandCursor);
    return out;
}

QString end_text(const Run& run){
    switch (run.end){
    case End::STOPPED:
        return tr_ui("Stopped");
    case End::FAILED:
        return tr_ui("Error");
    default:
        return tr_ui("Done");
    }
}

QString badges_text(const Run& run){
    if (run.badges_had < 0){
        return QString();
    }
    return run.badges_won > 0
        ? QString("+%1 (%2)").arg(run.badges_won).arg(run.badges_had)
        : QString::number(run.badges_had);
}

//  The text that Copy puts on the clipboard.
QString runs_as_text(const std::vector<Run>& runs, int64_t since, const QString& period){
    QString text = period + ": " + totals_text(totals(runs, since)) + "\n";
    for (auto iter = runs.rbegin(); iter != runs.rend(); ++iter){
        if (iter->ended < since){
            continue;
        }
        text += QDateTime::fromMSecsSinceEpoch(iter->ended).toString("yyyy-MM-dd HH:mm") + "  " +
            QString::fromStdString(iter->program);
        if (!iter->installation.empty()){
            text += " (" + QString::fromStdString(iter->installation) + ")";
        }
        text += "  " + duration_text(iter->ran_ms) + "  " + end_text(*iter);
        if (iter->badges_had >= 0){
            text += "  " + tr_ui("Badges: %1").arg(badges_text(*iter));
        }
        if (iter->shinies > 0){
            text += "  " + tr_ui("Shinies: %1").arg((qulonglong)iter->shinies);
        }
        if (iter->resets > 0){
            text += "  " + tr_ui("Resets: %1").arg((qlonglong)iter->resets);
        }
        if (iter->end == End::FAILED && !iter->reason.empty()){
            text += "  " + QString::fromStdString(iter->reason);
        }
        text += "\n";
    }
    return text;
}

}

QWidget* make_runs_panel(QWidget* parent){
    QWidget* page = new QWidget(parent);
    page->setObjectName("ppStreamPanel");
    page->setMinimumSize(820, 540);
    QVBoxLayout* layout = new QVBoxLayout(page);
    layout->setContentsMargins(4, 4, 12, 4);
    layout->setSpacing(10);

    layout->addWidget(label(page, "ppCardText",
        tr_ui("Every program that ends is kept here, from all installations: how long it ran, how it ended, "
            "the badges a story program won, the shinies of its counters and the resets back to the save. "
            "For a Text source in OBS (\"Read from file\"): %1").arg(QDir::toNativeSeparators(obs_text_path()))
    ));

    QHBoxLayout* row = new QHBoxLayout();
    row->setSpacing(8);
    QComboBox* period = new QComboBox(page);
    period->addItem(tr_ui("Today"));
    period->addItem(tr_ui("Last 7 days"));
    period->addItem(tr_ui("All runs"));
    period->setCurrentIndex(2);
    row->addWidget(period);
    QPushButton* copy = button(page, tr_ui("Copy"));
    QPushButton* clear = button(page, tr_ui("Clear the list"));
    row->addWidget(copy);
    row->addWidget(clear);
    row->addStretch(1);
    layout->addLayout(row);

    QLabel* summary = label(page, "ppCardTitle", QString());
    layout->addWidget(summary);
    QLabel* detail = label(page, "ppCardText", QString());
    layout->addWidget(detail);

    //  Nothing yet (or nothing in the period): what to do for a first one.
    QLabel* empty = label(page, "ppCardText",
        tr_ui("No runs here yet. A run is added when a program ends: start one on the page of a game, or choose All runs.")
    );
    empty->setVisible(false);
    layout->addWidget(empty);

    QTableWidget* table = new QTableWidget(page);
    table->setColumnCount(8);
    table->setHorizontalHeaderLabels({
        "Ended", "Program", "Installation", "Ran", "How", "Badges", "Shinies", "Resets"
    });
    table->verticalHeader()->setVisible(false);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setWordWrap(false);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    table->setMinimumHeight(300);
    layout->addWidget(table, 1);

    struct State{
        std::vector<Run> runs;
        QDateTime modified;
        qint64 size = -1;
    };
    std::shared_ptr<State> state = std::make_shared<State>();

    const auto since_of = [period]() -> int64_t{
        switch (period->currentIndex()){
        case 0:
            return start_of_today();
        case 1:
            return QDateTime::currentMSecsSinceEpoch() - 7LL * 24 * 3600 * 1000;
        default:
            return 0;
        }
    };
    const auto show = [state, since_of, summary, detail, table, empty]{
        const int64_t since = since_of();
        const Totals t = totals(state->runs, since);
        summary->setText(totals_text(t));
        const QString dot = QString("  ") + QChar(0x00B7) + "  ";
        detail->setText(
            tr_ui("Done: %1").arg((qulonglong)t.finished) + dot +
            tr_ui("Stopped: %1").arg((qulonglong)t.stopped) + dot +
            tr_ui("Errors: %1").arg((qulonglong)t.failed)
        );
        table->setRowCount(0);
        int r = 0;
        for (auto iter = state->runs.rbegin(); iter != state->runs.rend(); ++iter){
            const Run& run = *iter;
            if (run.ended < since){
                continue;
            }
            table->insertRow(r);
            const QStringList cells{
                QDateTime::fromMSecsSinceEpoch(run.ended).toString("yyyy-MM-dd HH:mm"),
                QString::fromStdString(run.program),
                run.installation.empty() ? QString("1") : QString::fromStdString(run.installation),
                duration_text(run.ran_ms),
                end_text(run),
                badges_text(run),
                run.shinies > 0 ? QString::number(run.shinies) : QString(),
                run.resets >= 0 ? QString::number(run.resets) : QString(),
            };
            //  The reason of an error, the counters and where the story was,
            //  when the mouse is on the row.
            QStringList tip;
            if (!run.reason.empty()){
                tip << QString::fromStdString(run.reason);
            }
            if (!run.where.empty()){
                tip << QString::fromStdString(run.where);
            }
            if (!run.counters.empty()){
                tip << QString::fromStdString(run.counters);
            }
            for (int c = 0; c < cells.size(); c++){
                QTableWidgetItem* item = new QTableWidgetItem(cells[c]);
                if (!tip.isEmpty()){
                    item->setToolTip(tip.join("\n"));
                }
                if (c == 4 && run.end == End::FAILED){
                    item->setForeground(QColor(255, 120, 110));
                }
                table->setItem(r, c, item);
            }
            r++;
        }
        empty->setVisible(r == 0);
    };
    //  Read again when the file changed (another installation, or a run
    //  that just ended).
    const auto reload = [state, show](bool force){
        const QFileInfo info(runs_path());
        const QDateTime modified = info.exists() ? info.lastModified() : QDateTime();
        const qint64 size = info.exists() ? info.size() : -1;
        if (!force && modified == state->modified && size == state->size){
            return;
        }
        state->modified = modified;
        state->size = size;
        state->runs = read_runs(runs_path());
        show();
    };
    reload(true);

    QObject::connect(period, &QComboBox::currentIndexChanged, page, [show](int){
        show();
    });
    QObject::connect(copy, &QPushButton::clicked, page, [state, since_of, period](bool){
        QApplication::clipboard()->setText(runs_as_text(state->runs, since_of(), period->currentText()));
    });
    QObject::connect(clear, &QPushButton::clicked, page, [page, reload](bool){
        confirm_in_panel(page, tr_ui("Clear the list"),
            tr_ui("Remove all runs from the list? The programs' own counters stay."),
            tr_ui("Clear the list"),
            [reload]{
                {
                    std::lock_guard<std::mutex> lg(file_lock());
                    QFile::remove(runs_path());
                }
                write_obs_text({});
                reload(true);
            }
        );
    });
    QTimer* timer = new QTimer(page);
    timer->setInterval(3000);
    QObject::connect(timer, &QTimer::timeout, page, [reload]{
        reload(false);
    });
    timer->start();
    return page;
}


//  ---------------------------------------------------------------------
//  The check
//  ---------------------------------------------------------------------

int run_runs_self_check(QString& log){
    int failed = 0;
    const auto check = [&](bool ok, const char* what){
        log += QString(ok ? "  ok: " : "  FAILED: ") + what + "\n";
        if (!ok){
            failed++;
        }
    };

    {
        const std::map<std::string, uint64_t> c = parse_counters("Encounters: 1,234 - Shinies: 2 - Errors: 0");
        check(c.size() == 3 && c.at("Encounters") == 1234 && c.at("Shinies") == 2, "the counters are read, with their commas");
        check(shinies_of(c) == 2, "the shinies are found");
        check(shinies_of(parse_counters("Resets: 40 - Non-Shiny: 39 - Shiny: 1\nShinies Caught: 3")) == 4,
            "Non-Shiny does not count, a counter on its own line does");
        check(parse_counters("").empty() && parse_counters("No counters here").empty(), "nothing to read is nothing");
    }

    {
        Run run;
        run.ended = 1790000000000;
        run.ran_ms = 3 * 3600 * 1000 + 5 * 60 * 1000;
        run.program = "Pokemon FRLG: AutoStory";
        run.installation = "Second";
        run.end = End::FAILED;
        run.reason = "Player does not move.";
        run.counters = "Resets: 3";
        run.shinies = 1;
        run.resets = 3;
        run.badges_won = 2;
        run.badges_had = 4;
        run.where = "Defeat Erika (Rainbow Badge)";
        const Run back = from_json(to_json(run));
        check(back.ended == run.ended && back.ran_ms == run.ran_ms && back.program == run.program &&
            back.installation == run.installation && back.end == End::FAILED && back.reason == run.reason &&
            back.shinies == 1 && back.resets == 3 && back.badges_won == 2 && back.badges_had == 4 && back.where == run.where,
            "a run comes back from its line");
        Run plain;
        plain.ended = 1;
        const Run plain_back = from_json(to_json(plain));
        check(plain_back.resets == -1 && plain_back.badges_had == -1 && plain_back.end == End::FINISHED,
            "a program without resets or badges stays without them");

        const QString path = QDir(QDir::tempPath()).filePath(
            "AIPlaysAll-RunsCheck-" + QString::number(QDateTime::currentMSecsSinceEpoch()) + ".jsonl"
        );
        QFile::remove(path);
        Run done;
        done.ended = run.ended + 1000;
        done.ran_ms = 60 * 1000;
        done.program = "Pokemon SV: Egg Fetcher";
        done.counters = "Eggs: 30 - Shinies: 1";
        done.shinies = 1;
        check(append_run(path, run) && append_run(path, done), "two runs are written");
        {
            QFile file(path);
            if (file.open(QIODevice::Append)){
                file.write("not a run\n\n");
            }
        }
        const std::vector<Run> runs = read_runs(path);
        check(runs.size() == 2 && runs[0].program == run.program && runs[1].program == done.program,
            "and read back in their order, a broken line skipped");
        const Totals all = totals(runs, 0);
        check(all.runs == 2 && all.failed == 1 && all.finished == 1 && all.badges == 2 && all.shinies == 2 &&
            all.resets == 3 && all.ran_ms == run.ran_ms + done.ran_ms,
            "the totals add up");
        const Totals later = totals(runs, done.ended);
        check(later.runs == 1 && later.shinies == 1 && later.badges == 0, "a period counts only its runs");
        QFile::remove(path);
    }

    check(duration_text(40 * 1000) == "40 s" && duration_text(12 * 60 * 1000) == "12 min" &&
        duration_text((5 * 60 + 12) * 60 * 1000) == "5 h 12 min", "the times read well");
    return failed;
}


}
}
}

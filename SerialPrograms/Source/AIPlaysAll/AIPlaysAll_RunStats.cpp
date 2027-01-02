/*  AIPlaysAll: the statistics of the runs
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <memory>
#include <mutex>
#include <tuple>
#include <utility>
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
#include <QPointer>
#include <QPushButton>
#include <QSaveFile>
#include <QScrollArea>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>
#include "AIPlaysAll_InstancePaths.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_OldSettings.h"
#include "AIPlaysAll_Panel.h"
#include "AIPlaysAll_Scrub.h"
#include "AIPlaysAll_StoryProgress.h"
#include "AIPlaysAll_TimeLeft.h"
#include "AIPlaysAll_RunStats.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace RunStats{


namespace{

//  The list keeps this many runs, of about this many bytes each.
const size_t KEEP = 1000;
const qint64 LINE_BYTES = 3000;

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
    case End::MISSED:
        //  (An older build reads this as "finished", as it was before.)
        return "goal-missed";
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
    if (code == "goal-missed"){
        return End::MISSED;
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
    if (!run.id.empty()){
        json["id"] = QString::fromStdString(run.id);
    }
    if (!run.settings.empty()){
        json["settings"] = QString::fromStdString(run.settings);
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
    if (!run.parts.empty()){
        json["parts"] = PartCounts::to_json(run.parts);
    }
    return json;
}

Run from_json(const QJsonObject& json){
    Run run;
    run.ended = json.value("ended").toInteger();
    run.ran_ms = json.value("ran_ms").toInteger();
    run.program = program_name_now(json.value("program").toString().toStdString());
    run.installation = json.value("installation").toString().toStdString();
    run.id = json.value("id").toString().toStdString();
    run.settings = json.value("settings").toString().toStdString();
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
    run.parts = PartCounts::from_json(json.value("parts").toArray());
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
        case End::MISSED:
            out.missed++;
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

std::vector<Failing> failing_parts(const std::vector<Run>& runs, int64_t since){
    std::map<std::string, Failing> all;
    //  (Oldest first: the row of the last run stays.)
    for (const Run& run : runs){
        if (run.ended < since){
            continue;
        }
        for (const PartCounts::Part& part : run.parts){
            Failing& one = all[run.program + "\n" + run.installation + "\n" + part.name];
            one.program = run.program;
            one.installation = run.installation;
            PartCounts::add_counts(one.part, part);
            one.part.row = part.row;
            one.part.row_ms = part.row_ms;
            one.part.row_since = part.row_since;
        }
    }
    std::vector<Failing> out;
    for (auto& item : all){
        if (item.second.part.failed > 0){
            out.emplace_back(std::move(item.second));
        }
    }
    std::stable_sort(out.begin(), out.end(), [](const Failing& a, const Failing& b){
        return PartCounts::fails_more(a.part, b.part);
    });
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

std::string installation_name(){
    if (is_main_instance()){
        return std::string();
    }
    const QString id = QString::fromStdString(current_instance());
    const QString name = InstanceRegistry(shared_base_path()).read(id, QDateTime::currentMSecsSinceEpoch(), false).name;
    return (name.isEmpty() ? "Installation " + id : name).toStdString();
}

QString runs_path(){
    return QDir(QString::fromStdString(shared_base_path())).filePath("UserSettings/AIPlaysAll-Runs.jsonl");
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
    if (QFileInfo(path).size() > (qint64)KEEP * LINE_BYTES){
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
    run.installation = installation_name();
    std::tie(run.id, run.settings) = TimeLeft::run_key();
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
    run.parts = PartCounts::run_parts().parts;
    const QString path = runs_path();
    (void)append_run(path, run);
}


namespace{
//  The reason of the run on this thread. (A program and its ProgramSession are
//  on one thread, and another program can run on another.)
std::string& missed_goal(){
    static thread_local std::string why;
    return why;
}
}
void goal_was_missed(const std::string& why){
    missed_goal() = why.empty() ? "The goal was not reached." : why;
}
std::string take_goal_missed(){
    return std::exchange(missed_goal(), std::string());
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
    case End::MISSED:
        return tr_ui("Goal not reached");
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
        if ((iter->end == End::FAILED || iter->end == End::MISSED) && !iter->reason.empty()){
            text += "  " + QString::fromStdString(iter->reason);
        }
        text += "\n";
    }
    const std::vector<Failing> parts = failing_parts(runs, since);
    if (!parts.empty()){
        text += "\n" + tr_ui("What failed") + ":\n";
    }
    for (const Failing& one : parts){
        text += QString::fromStdString(one.program);
        if (!one.installation.empty()){
            text += " (" + QString::fromStdString(one.installation) + ")";
        }
        text += "  " + QString::fromStdString(PartCounts::part_text(one.part)) + "\n";
    }
    return text;
}

QString installation_text(const std::string& installation){
    return installation.empty() ? QString("1") : QString::fromStdString(installation);
}

QTableWidget* list(QWidget* parent, const QStringList& columns, int stretched, int height){
    QTableWidget* out = new QTableWidget(parent);
    out->setColumnCount((int)columns.size());
    out->setHorizontalHeaderLabels(columns);
    out->verticalHeader()->setVisible(false);
    out->setEditTriggers(QAbstractItemView::NoEditTriggers);
    out->setSelectionBehavior(QAbstractItemView::SelectRows);
    out->setSelectionMode(QAbstractItemView::SingleSelection);
    out->setWordWrap(false);
    out->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    out->horizontalHeader()->setSectionResizeMode(stretched, QHeaderView::Stretch);
    out->setMinimumHeight(height);
    return out;
}

//  The table "What failed".
void show_failing(QTableWidget* table, const std::vector<Failing>& parts){
    table->setRowCount(0);
    int r = 0;
    for (const Failing& one : parts){
        const PartCounts::Part& part = one.part;
        QStringList why;
        for (const PartCounts::Reason& reason : part.reasons){
            why << QString::fromStdString(reason.text) + " (" + QString::number((qulonglong)reason.count) + "x)";
        }
        const QStringList cells{
            QString::fromStdString(part.name),
            QString::fromStdString(one.program),
            installation_text(one.installation),
            tr_ui("%1 of %2").arg((qulonglong)part.failed).arg((qulonglong)(part.failed + part.worked)),
            part.row > 0 ? QString::number((qulonglong)part.row) : QString(),
            part.failed_ms >= 1000 ? duration_text(part.failed_ms) : QString(),
            why.isEmpty() ? QString() : why.first(),
        };
        const QString tip = (QStringList{QString::fromStdString(part.name)} + why).join("\n");
        const bool often = PartCounts::keeps_failing(part, PartCounts::STANDARD_LIMIT);
        table->insertRow(r);
        for (int c = 0; c < cells.size(); c++){
            QTableWidgetItem* item = new QTableWidgetItem(cells[c]);
            item->setToolTip(tip);
            if (c == 4 && often){
                item->setForeground(QColor(255, 120, 110));
            }
            table->setItem(r, c, item);
        }
        r++;
    }
}

}

QWidget* make_runs_panel(QWidget* parent){
    //  (In a window that is too low for both lists the panel scrolls.)
    QScrollArea* scroll = new QScrollArea(parent);
    scroll->setObjectName("ppStreamPanel");
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setMinimumSize(400, 300);
    QWidget* page = new QWidget(scroll);
    page->setObjectName("ppStreamPanelPage");
    page->setMinimumSize(820, 620);
    scroll->setWidget(page);
    QVBoxLayout* layout = new QVBoxLayout(page);
    layout->setContentsMargins(4, 4, 12, 4);
    layout->setSpacing(10);

    layout->addWidget(label(page, "ppCardText",
        tr_ui("Every program that ends is kept here, from all installations: how long it ran, how it ended, "
            "the badges a story program won, the shinies of its counters and the resets back to the save.")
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

    QTableWidget* table = list(page, {
        "Ended", "Program", "Installation", "Ran", "How", "Badges", "Shinies", "Resets"
    }, 1, 200);
    layout->addWidget(table, 3);

    //  What failed in these runs, or in the one that is picked.
    QHBoxLayout* parts_row = new QHBoxLayout();
    parts_row->setSpacing(8);
    QLabel* parts_title = label(page, "ppCardTitle", QString());
    QPushButton* parts_all = button(page, tr_ui("Of all these runs"));
    parts_row->addWidget(parts_title, 1);
    parts_row->addWidget(parts_all);
    layout->addLayout(parts_row);
    QLabel* parts_text = label(page, "ppCardText", QString());
    layout->addWidget(parts_text);
    QTableWidget* parts = list(page, {
        "Part", "Program", "Installation", "Failed", "In a row", "Time lost", "Why"
    }, 6, 170);
    layout->addWidget(parts, 2);

    struct State{
        std::vector<Run> runs;
        int64_t picked = 0;     //  when the run ended whose parts are shown; 0: all of the period
        bool filling = false;   //  the table is filled: what is picked then was not picked by a click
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
    const auto show_parts = [state, since_of, parts_title, parts_all, parts_text, parts]{
        std::vector<Failing> failing;
        if (state->picked == 0){
            failing = failing_parts(state->runs, since_of());
            parts_title->setText(tr_ui("What failed"));
        }else{
            std::vector<Run> one;
            for (const Run& run : state->runs){
                if (run.ended == state->picked){
                    one.push_back(run);
                }
            }
            failing = failing_parts(one, 0);
            parts_title->setText(tr_ui("What failed in the run that ended at %1").arg(
                QDateTime::fromMSecsSinceEpoch(state->picked).toString("yyyy-MM-dd HH:mm")
            ));
        }
        parts_all->setVisible(state->picked != 0);
        parts_text->setText(failing.empty()
            ? tr_ui("Nothing failed here. (Runs of an older build did not count their parts.)")
            : tr_ui("The most time lost first. Pick a run above to see only that one. In a row: the failures since it "
                "last worked, over all runs; the Discord panel says after how many you get a message.")
        );
        parts->setVisible(!failing.empty());
        show_failing(parts, failing);
    };
    const auto show = [state, since_of, summary, detail, table, empty, show_parts]{
        const int64_t since = since_of();
        const Totals t = totals(state->runs, since);
        summary->setText(totals_text(t));
        const QString dot = QString("  ") + QChar(0x00B7) + "  ";
        detail->setText(
            tr_ui("Done: %1").arg((qulonglong)t.finished) + dot +
            //  (Only AI Plays has a goal.)
            (t.missed == 0 ? QString() : tr_ui("Goal not reached: %1").arg((qulonglong)t.missed) + dot) +
            tr_ui("Stopped: %1").arg((qulonglong)t.stopped) + dot +
            tr_ui("Errors: %1").arg((qulonglong)t.failed)
        );
        state->filling = true;
        table->setRowCount(0);
        int r = 0;
        int picked = -1;
        for (auto iter = state->runs.rbegin(); iter != state->runs.rend(); ++iter){
            const Run& run = *iter;
            if (run.ended < since){
                continue;
            }
            table->insertRow(r);
            const QStringList cells{
                QDateTime::fromMSecsSinceEpoch(run.ended).toString("yyyy-MM-dd HH:mm"),
                QString::fromStdString(run.program),
                installation_text(run.installation),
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
                if (c == 4 && run.end == End::MISSED){
                    item->setForeground(QColor(240, 180, 80));
                }
                item->setData(Qt::UserRole, (qlonglong)run.ended);
                table->setItem(r, c, item);
            }
            if (run.ended == state->picked){
                picked = r;
            }
            r++;
        }
        empty->setVisible(r == 0);
        if (picked >= 0){
            table->selectRow(picked);
        }else{
            state->picked = 0;
            table->clearSelection();
            table->setCurrentItem(nullptr);
        }
        state->filling = false;
        show_parts();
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
    QObject::connect(table, &QTableWidget::itemSelectionChanged, page, [state, table, show_parts]{
        if (state->filling){
            return;
        }
        const QList<QTableWidgetItem*> items = table->selectedItems();
        state->picked = items.isEmpty() ? 0 : (int64_t)items.first()->data(Qt::UserRole).toLongLong();
        show_parts();
    });
    QObject::connect(parts_all, &QPushButton::clicked, page, [state, show](bool){
        state->picked = 0;
        show();
    });
    QObject::connect(copy, &QPushButton::clicked, page, [state, since_of, period](bool){
        QApplication::clipboard()->setText(scrub_private_text(runs_as_text(state->runs, since_of(), period->currentText())));
    });
    QObject::connect(clear, &QPushButton::clicked, page, [page, reload](bool){
        confirm_in_panel(page, tr_ui("Clear the list"),
            tr_ui("Remove all runs from the list? The programs' own counters stay."),
            tr_ui("Clear the list"),
            //  (The question can take the place of this page, which is gone
            //  then: the list is read again when it is opened.)
            [reload, alive = QPointer<QWidget>(page)]{
                {
                    std::lock_guard<std::mutex> lg(file_lock());
                    QFile::remove(runs_path());
                }
                TimeLeft::forget_story_times();
                if (alive != nullptr){
                    reload(true);
                }
            }
        );
    });
    QTimer* timer = new QTimer(page);
    timer->setInterval(3000);
    QObject::connect(timer, &QTimer::timeout, page, [reload]{
        reload(false);
    });
    timer->start();
    return scroll;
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
        run.program = "Pokemon FRLG: Auto Story";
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

        //  AI Plays that ended without its goal.
        (void)take_goal_missed();
        check(take_goal_missed().empty(), "no goal was missed");
        goal_was_missed("");
        check(!take_goal_missed().empty(), "a goal that was missed, without a reason");
        goal_was_missed("The AI says the goal is not reached. The gym is shut.");
        Run missed;
        missed.ended = 5;
        missed.end = End::MISSED;
        missed.reason = take_goal_missed();
        const Run missed_back = from_json(to_json(missed));
        const Totals of_missed = totals({missed_back, plain_back}, 0);
        check(missed_back.end == End::MISSED && missed_back.reason == "The AI says the goal is not reached. The gym is shut." &&
            take_goal_missed().empty() && of_missed.missed == 1 && of_missed.finished == 1 && of_missed.failed == 0,
            "a run that missed its goal is not one that is done");
    }

    //  What failed in the runs.
    {
        PartCounts::Part rocket;
        rocket.name = "Rocket";
        rocket.failed = 3;
        rocket.failed_ms = 6 * 60 * 1000;
        rocket.row = 3;
        PartCounts::Part spin;
        spin.name = "Spin";
        spin.failed = 9;
        spin.worked = 90;
        spin.failed_ms = 60 * 1000;
        PartCounts::Part gifts;
        gifts.name = "Gifts";
        gifts.worked = 5;
        std::vector<Run> runs(3);
        runs[0].ended = 1000;
        runs[0].program = runs[1].program = runs[2].program = "GO";
        runs[0].parts = {rocket, spin, gifts};
        runs[1].ended = 2000;
        rocket.row = 6;
        runs[1].parts = {rocket};
        runs[2].ended = 3000;
        runs[2].installation = "Second";
        runs[2].parts = {spin};
        const std::vector<Failing> all = failing_parts(runs, 0);
        check(all.size() == 3 && all[0].part.name == "Rocket" && all[0].part.failed == 6 && all[0].part.row == 6 &&
            all[0].part.failed_ms == 12 * 60 * 1000, "a part that failed in two runs is added up, with the row of the last");
        check(all[1].part.name == "Spin" && all[2].part.name == "Spin" && all[1].installation != all[2].installation,
            "each installation has its own");
        check(failing_parts(runs, 3000).size() == 1 && failing_parts({}, 0).empty(), "only the runs of the period");
        const Run back = from_json(to_json(runs[0]));
        check(back.parts.size() == 3 && back.parts[1].worked == 90, "the parts are kept with the run");
        //  A long story run has many parts, and one that works again now can
        //  be the last of them.
        std::vector<Run> story(2);
        story[0].parts = {rocket};
        for (int c = 0; c < 226; c++){
            gifts.name = "Part " + std::to_string(c);
            story[1].parts.push_back(gifts);
        }
        gifts.name = "Rocket";
        story[1].parts.push_back(gifts);
        story[1] = from_json(to_json(story[1]));
        const std::vector<Failing> again = failing_parts(story, 0);
        check(again.size() == 1 && again[0].part.failed == 3 && again[0].part.worked == 5 && again[0].part.row == 0,
            "a part that works again is no longer in a row, also in a run with many parts");
    }
    log += "What fails (AIPlaysAll_PartCounts.h):\n";
    failed += PartCounts::run_self_check(log);

    check(duration_text(40 * 1000) == "40 s" && duration_text(12 * 60 * 1000) == "12 min" &&
        duration_text((5 * 60 + 12) * 60 * 1000) == "5 h 12 min", "the times read well");
    return failed;
}


}
}
}

/*  AIPlaysAll Pokemon GO Sight (the sight diary: how well the bot sees the Pokémon on the map)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <vector>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include "AIPlaysAll_PokemonGoSight.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Sight{


namespace{

const double PLAIN_PICTURE_EVERY = 30.0;                        //  s: at most one picture of a look that led to nothing
const int SUMMARY_EVERY = 20;                                   //  taps between two lines of numbers in the log
const double NIGHT_BELOW = 80.0;                                //  the mean brightness of the night map (a guess, to be checked)

double round2(double x){
    return std::round(x * 100.0) / 100.0;
}

QString percent(int part, int all){
    return all == 0 ? QString("-") : QString::number((int)std::lround(100.0 * part / all)) + "%";
}

}


double lightness(const cv::Mat& img){
    if (img.empty()){
        return 0.0;
    }
    //  the map itself: below the top bar, above the buttons at the bottom
    const int y0 = std::min(img.rows / 8, img.rows - 1);
    const int y1 = std::max(img.rows * 6 / 8, y0 + 1);
    const cv::Mat part = img(cv::Rect(0, y0, img.cols, y1 - y0));
    cv::Mat gray;
    if (part.channels() == 1){
        gray = part;
    }else{
        cv::cvtColor(part, gray, cv::COLOR_BGR2GRAY);
    }
    return cv::mean(gray)[0];
}

bool is_night(double light){
    return light < NIGHT_BELOW;
}

QString band(double score){
    if (score >= 0.7){
        return "0.7+";
    }
    if (score >= 0.5){
        return "0.5-0.7";
    }
    if (score >= 0.4){
        return "0.4-0.5";
    }
    return "0.25-0.4";
}

bool load_thresholds(const QString& file, Brain::Thresholds& th, QString& said){
    QFile in(file);
    if (!in.exists() || !in.open(QIODevice::ReadOnly)){
        return false;
    }
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(in.readAll(), &error);
    if (!doc.isObject()){
        said = "sight: " + QFileInfo(file).fileName() + " is not a JSON object (" + error.errorString() + ") - the usual bars are used";
        return true;
    }
    const QJsonObject o = doc.object();
    QStringList taken;
    auto take = [&](const char* key, double& value){
        const QJsonValue v = o.value(QLatin1String(key));
        if (v.isDouble() && v.toDouble() > 0.0 && v.toDouble() < 1.0){
            value = v.toDouble();
            taken.append(QString("%1 %2").arg(key).arg(value));
        }
    };
    take("pokemon", th.pokemon);
    take("weak", th.weak);
    take("tile", th.tile);
    take("vote", th.vote);
    said = "sight: bars of the map looks from " + QFileInfo(file).fileName() + ": "
        + (taken.isEmpty() ? QString("nothing usable in it, the usual bars are used") : taken.join(", "));
    return true;
}


Diary::Diary(const QString& folder, std::function<void(const QString&)> log, int64_t most)
    : m_log(std::move(log))
    , m_run(QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss"))
    , m_most(most)
{
    if (folder.isEmpty()){
        return;
    }
    m_folder = folder + "/sight";
    if (!QDir().mkpath(m_folder)){
        m_folder.clear();
        return;
    }
    QDirIterator it(m_folder, QStringList{"*.jpg"}, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()){
        it.next();
        m_bytes += it.fileInfo().size();
    }
}

Diary::~Diary(){
    flush();
    if (m_all.taps > 0 || m_gone > 0 || m_vote_yes + m_vote_no > 0){
        m_log(summary());
    }
}

void Diary::write(const QJsonObject& record){
    if (m_folder.isEmpty()){
        return;
    }
    QFile out(m_folder + "/" + QDateTime::currentDateTime().toString("yyyyMMdd") + ".jsonl");
    if (out.open(QIODevice::WriteOnly | QIODevice::Append)){
        out.write(QJsonDocument(record).toJson(QJsonDocument::Compact));
        out.write("\n");
    }
}

//  The diary is full: the pictures of the oldest day go, never those of today.  What the game looks like now is what one wants to see (it had been full
//  since 21 December 2026, so there was no picture of what the holiday event of the next day put on the map).
bool Diary::drop_oldest_day(){
    static const QRegularExpression DAY("^\\d{8}$");
    const QString today = QDateTime::currentDateTime().toString("yyyyMMdd");
    const QStringList days = QDir(m_folder).entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QString& day : days){
        if (!DAY.match(day).hasMatch() || day >= today){
            continue;
        }
        int64_t freed = 0;
        const QFileInfoList pictures = QDir(m_folder + "/" + day).entryInfoList(QStringList{"*.jpg"}, QDir::Files);
        for (const QFileInfo& picture : pictures){
            const int64_t size = picture.size();
            if (QFile::remove(picture.filePath())){
                freed += size;
            }
        }
        QDir(m_folder).rmdir(day);                  //  (only when nothing else is in it)
        if (freed > 0){
            m_bytes -= freed;
            m_log(QString("sight: the pictures of the diary were full - those of %1 are gone (%2 MB)").arg(day).arg(freed / (1024 * 1024)));
            return true;
        }
    }
    return false;
}

bool Diary::save_picture(const cv::Mat& img, QString& name){
    if (m_folder.isEmpty() || img.empty()){
        return false;
    }
    while (m_bytes >= m_most && drop_oldest_day()){}
    if (m_bytes >= m_most){
        if (!m_full_told){
            m_full_told = true;
            m_log("sight: the pictures of today are full - no more pictures today (the numbers go on), in " + m_folder);
        }
        return false;
    }
    const QDateTime now = QDateTime::currentDateTime();
    const QString day = now.toString("yyyyMMdd");
    if (!QDir().mkpath(m_folder + "/" + day)){
        return false;
    }
    name = day + "/" + now.toString("HHmmss_zzz") + QString("_%1.jpg").arg(m_pending.id);
    std::vector<uchar> bytes;
    try{
        if (!cv::imencode(".jpg", img, bytes, {cv::IMWRITE_JPEG_QUALITY, 85})){
            return false;
        }
    }catch (const cv::Exception&){
        return false;
    }
    QFile out(m_folder + "/" + name);
    if (!out.open(QIODevice::WriteOnly)){
        return false;
    }
    out.write(reinterpret_cast<const char*>(bytes.data()), (qint64)bytes.size());
    m_bytes += (int64_t)bytes.size();
    return true;
}

void Diary::flush(){
    if (!m_pending.active){
        return;
    }
    Pending& p = m_pending;
    QJsonObject record{
        {"run", m_run},
        {"look", p.id},
        {"t", round2(p.wall)},
        {"time", QDateTime::currentDateTime().toString(Qt::ISODate)},
        {"light", round2(p.light)},
        {"night", is_night(p.light)},
        {"tiles", p.tiles},
        {"hits", p.hits},
        {"events", p.events},
    };
    const bool plain_due = p.wall - m_last_plain_picture >= PLAIN_PICTURE_EVERY;
    if (p.keep || plain_due){
        QString name;
        if (save_picture(p.img, name)){
            record.insert("picture", name);
            if (!p.keep){
                m_last_plain_picture = p.wall;
            }
        }
    }
    write(record);
    p = Pending();
}

void Diary::look(double wall, const cv::Mat& img, const std::vector<Brain::RawHit>& raw, bool tiles){
    flush();
    Pending& p = m_pending;
    p.active = true;
    p.id = ++m_looks;
    p.wall = wall;
    p.img = img.clone();                            //  (the screenshot's buffer can be used again for the next one)
    p.light = lightness(img);
    p.tiles = tiles;
    for (const Brain::RawHit& h : raw){
        const Brain::Detection& o = h.found;
        p.hits.append(QJsonArray{QString::fromStdString(o.label), round2(o.score), o.cx, o.cy, o.w, o.h, QString(QChar(h.source))});
        if (o.label == "pokemon" && o.score >= 0.2){
            p.weak = true;
        }
    }
}

void Diary::event(const QString& what, int x, int y, double score){
    if (m_pending.active){
        m_pending.events.append(QJsonArray{what, x, y, round2(score)});
        m_pending.keep = m_pending.keep || (what != "too_far" && what != "stop_foot");
    }
    if (what == "tap"){
        m_tap = Tap{m_pending.id, x, y, score, m_pending.active && is_night(m_pending.light), m_next_tap_voted};
        m_next_tap_voted = false;
    }else if (what == "gone"){
        m_gone++;
    }else if (what == "vote_yes"){
        m_vote_yes++;
        m_next_tap_voted = true;
    }else if (what == "vote_no"){
        m_vote_no++;
    }
}

void Diary::outcome(double wall, bool opened, const QString& screen){
    if (!m_tap.has_value()){
        return;
    }
    const Tap tap = *m_tap;
    m_tap.reset();
    write(QJsonObject{
        {"run", m_run},
        {"outcome", QString(opened ? "opened" : "nothing")},
        {"look", tap.look},
        {"t", round2(wall)},
        {"xy", QJsonArray{tap.x, tap.y}},
        {"score", round2(tap.score)},
        {"screen", screen},
        {"voted", tap.voted},
    });
    auto add = [&](Count& c){
        c.taps++;
        c.opened += opened ? 1 : 0;
    };
    add(m_all);
    add(m_bands[band(tap.score)]);
    add(tap.night ? m_night : m_day);
    if (tap.voted){
        add(m_voted);
    }
    if (m_all.taps % SUMMARY_EVERY == 0){
        m_log(summary());
    }
}

QString Diary::summary() const{
    QString text = QString("sight: %1 of %2 taps on a Pokémon opened the catch screen (%3)")
        .arg(m_all.opened).arg(m_all.taps).arg(percent(m_all.opened, m_all.taps));
    QStringList bands;
    for (const char* b : {"0.25-0.4", "0.4-0.5", "0.5-0.7", "0.7+"}){
        const auto it = m_bands.find(b);
        if (it != m_bands.end()){
            bands.append(QString("%1: %2/%3").arg(b).arg(it->second.opened).arg(it->second.taps));
        }
    }
    if (!bands.isEmpty()){
        text += " - by how sure: " + bands.join(", ");
    }
    text += QString(" - day %1/%2, night %3/%4").arg(m_day.opened).arg(m_day.taps).arg(m_night.opened).arg(m_night.taps);
    text += QString(" - gone at the second look: %1").arg(m_gone);
    if (m_vote_yes + m_vote_no > 0){
        text += QString(" - vote over pictures: %1 of %2 weak hits seen in every picture, %3/%4 of those opened")
            .arg(m_vote_yes).arg(m_vote_yes + m_vote_no).arg(m_voted.opened).arg(m_voted.taps);
    }
    return text;
}


}
}
}
}

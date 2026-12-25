/*  AIPlaysAll Pokemon GO Sight (the sight diary: how well the bot sees the Pokémon on the map)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Nobody knew how often the map detector is right.  The diary measures it while the bot plays (only the C++ bot, not the Python bot of
 *  before), and keeps what is needed to set the bars of Brain::Eyes by numbers instead of by feel:
 *
 *  - every map look: every box that every look found (Brain::Eyes::raw: label, how sure, where, which look), how light the map was, and
 *    what the bot did with it (tapped a Pokémon, the second look saw nothing there, a weak hit that won or lost the vote over pictures);
 *  - the end of every tap on a Pokémon: did the catch screen open?  That is the one answer the game gives for free: a tap that opened
 *    nothing was most likely no Pokémon (or a buddy), so the share that opened is how often a tap was right, per band of how sure the
 *    detector was and for day and night;
 *  - pictures of the screen (JPEG) of the looks that led to something, and now and then (at most one in 30 s) of a look with only a weak
 *    hit or nothing at all: those show what was missed.  At most 1 GB in all: then the pictures of the oldest day make room (the numbers of
 *    that day stay).
 *
 *  All of it stays on this computer, in the folder of the bot: sight/<date>.jsonl and sight/<date>/ (the .jpg files).  Pictures of the game never go
 *  into the repository.  Every 20 taps (and at the end) the log gets one line with the numbers so far.
 *
 *  The bars themselves can be set without a new build: sight-thresholds.json in the folder of the bot, for example
 *  {"pokemon": 0.4, "weak": 0.35, "tile": 0.5, "vote": 0.25}; what is not in it keeps its value.
 *
 *  Experimental: not tried on a real phone yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonGoSight_H
#define PokemonAutomation_AIPlaysAll_PokemonGoSight_H

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <vector>
#include <opencv2/core.hpp>
#include <QJsonArray>
#include <QString>
#include "AIPlaysAll_PokemonGoBrain.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Sight{


//  How light the map part of the screen is (the mean brightness, 0-255), and whether that is the night map.
double lightness(const cv::Mat& img);
bool is_night(double light);

//  The band of how sure the detector was, for the numbers: "0.25-0.4", "0.4-0.5", "0.5-0.7", "0.7+".
QString band(double score);

//  Reads the bars of the looks from `file` (a JSON object, see above) into `th`.  False when there is no such file; `said` tells what was
//  taken (or what was wrong with the file).
bool load_thresholds(const QString& file, Brain::Thresholds& th, QString& said);


//  Bytes: at most this much of pictures in the folder sight/.
inline constexpr int64_t PICTURES_MAX = (int64_t)1024 * 1024 * 1024;


class Diary{
public:
    //  `folder`: the folder of the bot (the diary is its folder sight/); empty: the numbers only, nothing is written.  `most`: the bytes of pictures
    //  that are kept.
    Diary(const QString& folder, std::function<void(const QString&)> log, int64_t most = PICTURES_MAX);
    ~Diary();

    //  A look at the map: what the looks found.  `wall`: the time (s).
    void look(double wall, const cv::Mat& img, const std::vector<Brain::RawHit>& raw, bool tiles);
    //  What the bot did with the last look: "tap" (a Pokémon was tapped at x, y), "gone" (the second look saw nothing there), "vote_yes" /
    //  "vote_no" (a weak hit that was / was not seen in every picture of the vote), "too_far" / "stop_foot" (the surest "Pokémon" of the look that was
    //  left alone only for its place: too high up on the screen, or at the foot of a PokéStop; one of six looks has one, so no picture is kept for
    //  it).  A tap waits for its outcome().
    void event(const QString& what, int x, int y, double score);
    //  How the last tap on a Pokémon ended: `opened` = the catch screen came; `screen`: the screen that came instead.
    void outcome(double wall, bool opened, const QString& screen);

    //  "sight: 31 of 40 taps on a Pokémon opened the catch screen (78%) - 0.4-0.5: 5/10, ...".
    QString summary() const;

private:
    struct Count{
        int taps = 0;
        int opened = 0;
    };
    void flush();
    void write(const QJsonObject& record);
    bool save_picture(const cv::Mat& img, QString& name);
    bool drop_oldest_day();

    QString m_folder;                   //  .../sight (empty: nothing is written)
    std::function<void(const QString&)> m_log;
    QString m_run;                      //  when this bot started: the looks of a run are numbered from 1 again (records carry it)
    const int64_t m_most;
    int64_t m_bytes = 0;                //  what the pictures of the diary take now
    bool m_full_told = false;
    int m_looks = 0;
    double m_last_plain_picture = -1e9;

    //  the last look, until the next one (its record is written then, with or without a picture)
    struct Pending{
        bool active = false;
        int id = 0;
        double wall = 0.0;
        cv::Mat img;
        double light = 0.0;
        bool tiles = false;
        QJsonArray hits;
        QJsonArray events;
        bool weak = false;              //  a Pokémon from 0.2 on was seen
        bool keep = false;              //  something was done with it: always a picture
    };
    Pending m_pending;

    //  the tap that waits for its outcome
    struct Tap{
        int look = 0;
        int x = 0;
        int y = 0;
        double score = 0.0;
        bool night = false;
        bool voted = false;
    };
    std::optional<Tap> m_tap;
    bool m_next_tap_voted = false;

    Count m_all;
    std::map<QString, Count> m_bands;
    Count m_day;
    Count m_night;
    Count m_voted;
    int m_gone = 0;
    int m_vote_yes = 0;
    int m_vote_no = 0;
};


}
}
}
}
#endif

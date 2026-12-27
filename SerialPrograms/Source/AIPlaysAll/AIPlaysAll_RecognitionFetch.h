/*  AIPlaysAll Recognition Fetch (where the repairs come from)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The repairs of a game (AIPlaysAll_Recognition.h) are in three places, and the one
 *  with the highest number counts:
 *    - in the program: the file as it was when this build was made;
 *    - on this computer: the file that was fetched the last time (it also counts
 *      without internet);
 *    - on GitHub: the release "recognition-1" of this repository, which is not a
 *      build. The workflow aiplaysall-recognition.yml puts every file there, a
 *      minute after it is merged, as "<game>-<number>.json".
 *
 *  It is asked for when a program of the game starts, every half hour while it runs,
 *  and sooner when it is stuck. What is fetched is used from the next look on; the
 *  program does not have to start again.
 *
 *  A file is held to the same proof as an update of the program
 *  (AIPlaysAll_UpdateSignature.h): its SHA-256 has to be the one that GitHub gives,
 *  and in a build with a public key it needs a right signature (<file>.json.sig). The
 *  number in its name, which is signed, has to be the one in the file, and a lower
 *  number than the one that is used is never taken: an old file cannot be passed off
 *  as a new one. What is not right is not used, and what was used goes on.
 *
 *  A file of one's own, to try a repair before it is published: "own.json" in the
 *  same folder. Its repairs come first; a change in it is seen within seconds.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_RecognitionFetch_H
#define PokemonAutomation_AIPlaysAll_RecognitionFetch_H

#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <QByteArray>
#include <QDateTime>
#include <QString>
#include <QStringList>
#include "Common/Cpp/Concurrency/AsyncTask.h"
#include "Common/Cpp/Concurrency/ConditionVariable.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "AIPlaysAll_Recognition.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Recognition{


extern const char* const RELEASE;           //  "recognition-1": the tag of the release
QString release_url();                      //  what GitHub's API says of it
QString file_url(const QString& name);      //  a file of it


//  May the repairs be fetched? (Updates.ini: one choice for every installation; on as it begins)
bool fetch_repairs();
void set_fetch_repairs(bool on);

//  The repairs of a game in this build; empty: it has none.
QByteArray built_in(const QString& game);


//  Fetches at most `most` bytes. Throws std::runtime_error (what went wrong) when it does not work, or `stop` says yes; NotThere when the site
//  answers that there is no such thing.
struct NotThere : std::runtime_error{
    using std::runtime_error::runtime_error;
};
typedef std::function<QByteArray(const QString& url, qint64 most, const std::function<bool()>& stop)> Download;
QByteArray download(const QString& url, qint64 most, const std::function<bool()>& stop);


struct KeeperOptions{
    Game game;
    QString folder;                         //  where the file of the last time is kept, and own.json; empty: nowhere
    int build = 0;                          //  the version_number() of this build; 0: a build of one's own
    QByteArray in_the_program;              //  built_in()
    bool fetch = true;
    Download download;                      //  empty: from the internet
    std::function<void(const QString& line, bool warning)> log;     //  (from any thread)
};

class Keeper{
public:
    //  Reads what is on this computer.
    explicit Keeper(KeeperOptions options);
    //  A fetch that is going on is broken off.
    ~Keeper();
    Keeper(const Keeper&) = delete;
    Keeper& operator=(const Keeper&) = delete;

    //  The repairs as they are now; never null.
    std::shared_ptr<const Book> book() const;

    //  Fetches from now on: at once, every half hour, and after ask_now().
    void start();
    //  The program is stuck: perhaps there is a repair for it by now (at most every 5 minutes).
    void ask_now();

    //  One look on GitHub. True: newer repairs are used from now on.
    bool look();
    //  Reads own.json when it changed. True: it did.
    bool read_own();

    QString cache_file() const;             //  "<folder>/<game>.json"
    QString own_file() const;               //  "<folder>/own.json"

    static constexpr std::chrono::seconds LOOK_EVERY{30 * 60};
    static constexpr std::chrono::seconds LOOK_AGAIN{5 * 60};
    static constexpr std::chrono::milliseconds POLL{3000};

private:
    void run() noexcept;
    bool stopping() const;
    void log(const QString& line, bool warning = false) const;
    //  Tells of what is left out of a file.
    void tell_left_out(const Book& book, const QString& file) const;
    void read_cache();
    void publish();                         //  makes m_now of m_best and m_own
    //  Is this the file `name` that was published? Empty: yes, otherwise why not.
    QString not_signed(const QByteArray& data, const QByteArray& signature, const QString& name) const;

    KeeperOptions m_options;
    mutable Mutex m_lock;
    std::shared_ptr<const Book> m_now;
    Book m_best;
    Book m_own;
    QDateTime m_own_time;
    qint64 m_own_size = -1;
    std::set<int> m_refused;                //  the numbers that turned out not to be right: not fetched again in this run
    QString m_told;                         //  the last thing that went wrong: not told every half hour
    bool m_looked = false;

    ConditionVariable m_cv;
    bool m_stopping = false;
    bool m_asked = false;
    AsyncTask m_thread;
};


}
}
}
#endif

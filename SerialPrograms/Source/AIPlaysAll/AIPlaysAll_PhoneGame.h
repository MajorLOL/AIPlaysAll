/*  AIPlaysAll Phone Game (what a program for one game on the phone is made of)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A game on the Android phone (over this computer's USB, AIPlaysAll_PhoneUsb)
 *  that is played by its own program: Arknights, Azur Lane, Fate/Grand Order
 *  (Arknights: Endfield has a tile of its own too, with AI Plays alone).
 *  Pokemon GO has a host of its own (AIPlaysAll_PokemonGoPhone).
 *
 *    - Host: what such a program sees and does (a picture, the text on it, a
 *      tap, a swipe, BACK, a wait, the app). The rules of a game are written
 *      against it, so that a test plays them with a phone that is only made up.
 *    - AgentPhone: the Host of the real phone. A cable that is out for a moment
 *      is waited for; a phone that stays away, or whose Android takes no
 *      touches from a computer, ends the program with what to do about it.
 *      (The game in a window on this computer: AIPlaysAll_PhoneGameWindow.h.)
 *    - Screen: a picture and the lines of text that were read on it, and the
 *      search for words in them. The words may have a letter or two read wrong.
 *
 *  Buttons are found by the words on them and touched where the words are: no
 *  picture of any game is in the program, and a phone of another shape is no
 *  matter.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PhoneGame_H
#define PokemonAutomation_AIPlaysAll_PhoneGame_H

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include <QImage>
#include <QPoint>
#include <QRect>
#include <QString>
#include <QStringList>
#include "Common/Cpp/Color.h"
#include "CommonFramework/Language.h"

namespace PokemonAutomation{
    class CancellableScope;
    class ProgramEnvironment;
    class UnitTestDatabase;
namespace AIPlaysAll{

class MobileAgent;
class MobileContact;

namespace PhoneGame{


//  The names of the lists of the games that are played on this layer: each has a tile of
//  its own, which the page with the games shows for the phone only (AIPlaysAll_Home.cpp).
const QStringList& own_lists();


//  ---- The text on a picture

//  A piece of text and where it is, in pixels of the picture.
struct TextLine{
    QString text;
    double confidence = 1;      //  0 to 1
    QRect box;
};

//  Part of the screen, each side as a part of its width or height (0 to 1).
struct Area{
    double left = 0;
    double top = 0;
    double right = 1;
    double bottom = 1;
};

enum class Match{
    WHOLE,      //  the line says these words and nothing else
    PART,       //  these words are somewhere in the line
};

//  Words that were found.
struct Found{
    QString text;               //  the whole line
    QRect box;                  //  of the words (a part of the line's box for Match::PART)
    int mistakes = 0;           //  how many letters were read otherwise
    QPoint middle() const{ return box.center(); }
};

//  Letters and digits only, in lower case, with those that are read for each other
//  made the same (0 and o; 1, i, l and |).
QString plain(const QString& text);
//  How many letters of words of this length may be read otherwise.
int mistakes_allowed(int length);
//  Which of the names this text is: the one read best (an accent is no matter). Nothing: none of them, or two that are as near.
std::optional<size_t> closest_name(const QString& text, const std::vector<QString>& names);

class Screen{
public:
    Screen() = default;
    Screen(QImage picture, std::vector<TextLine> lines);

    const QImage& picture() const{ return m_picture; }
    const std::vector<TextLine>& lines() const{ return m_lines; }
    int width() const{ return m_picture.width(); }
    int height() const{ return m_picture.height(); }

    //  The words, in the lines whose middle is in the area: the one read best, and
    //  among those that are as good the topmost.
    std::optional<Found> find(const QString& words, const Area& area = Area(), Match match = Match::WHOLE) const;
    //  All of them, from top to bottom.
    std::vector<Found> find_all(const QString& words, const Area& area = Area(), Match match = Match::WHOLE) const;
    bool has(const QString& words, const Area& area = Area(), Match match = Match::WHOLE) const;
    //  The first of the words that is there.
    std::optional<Found> find_any(const QStringList& words, const Area& area = Area(), Match match = Match::WHOLE) const;

    //  Is this said in the area, also when it runs on over several lines (the text of a window)?
    bool says(const QString& words, const Area& area = Area()) const;

    //  The lines whose middle is in the area, from top to bottom and left to right.
    std::vector<TextLine> lines_in(const Area& area) const;
    //  Their text, with " | " between the lines.
    QString text_in(const Area& area = Area()) const;
    //  "118/135" in the area: the two numbers. Nothing when there is none.
    std::optional<std::pair<int, int>> fraction_in(const Area& area) const;
    //  The pixel at a part of the width and of the height.
    QPoint at(double x, double y) const;

private:
    bool inside(const QRect& box, const Area& area) const;

    QImage m_picture;
    std::vector<TextLine> m_lines;
};

//  One of a list of names that stands on the screen.
struct NameOnScreen{
    size_t index = 0;           //  which one of the list
    QRect box;                  //  of its line, or of its two lines
    QRect first;                //  of its first line
    //  False: a line beside it was read badly, and with that it could be a longer name of the list.
    bool sure = true;
};
//  All of them, from top to bottom. A name may run on over two lines ("Integrated" over "Device" is not a Device).
std::vector<NameOnScreen> names_on_screen(const Screen& screen, const std::vector<QString>& names, const Area& area = Area());

//  Reads a picture whole and in two halves that overlap: the text finder makes a picture smaller before it looks, and the small
//  text of a whole phone screen is lost in that. What the halves say counts; a line that runs over both comes from the whole.
std::vector<TextLine> read_in_parts(const QImage& picture, const std::function<std::vector<TextLine>(const QImage&)>& read);

//  The text on a picture of a game, with the program's own text finder.
std::vector<TextLine> read_text(const QImage& picture, Language language);

//  Keeps a picture in ErrorDumps (which the zip for the testers takes along), with the game and what it is in its name.
struct KeptPicture{
    bool saved = false;
    QString file;
};
KeptPicture save_picture(const QImage& picture, const QString& game, const QString& what);

//  "118/135", also when the line was read as "118 / 135" or with an O for a 0.
std::optional<std::pair<int, int>> read_fraction(const QString& text);


//  ---- What a program of a game does

class Host{
public:
    virtual ~Host() = default;

    //  Seconds of a clock that only goes up.
    virtual double now() = 0;
    //  Ends at once (with an OperationCancelledException) when the program is stopped.
    virtual void wait(int msec) = 0;
    virtual void log(const QString& text, Color color = Color()) = 0;

    //  The screen of the phone as it stands now, in full size.
    virtual QImage picture() = 0;
    //  The text on a picture, with the places in its pixels.
    virtual std::vector<TextLine> read(const QImage& picture) = 0;

    //  In pixels of the last picture.
    virtual void tap(int x, int y, int msec = 120) = 0;
    virtual void swipe(int x1, int y1, int x2, int y2, int msec = 300) = 0;
    //  Android's back key.
    virtual void back() = 0;

    //  The app, by the name of its package: start it (or bring it to the front when it runs) and close it.
    virtual void start_app(const QString& package) = 0;
    virtual void stop_app(const QString& package) = 0;

    //  Keeps a picture for who looks into a run that went wrong (in ErrorDumps, which the zip for the testers takes along).
    virtual void keep_picture(const QImage& picture, const QString& what) = 0;

    //  The two together, and a tap in the middle of words.
    Screen look();
    void tap(const Found& found, int msec = 120);
    void tap(const QPoint& point, int msec = 120);
};

//  Looks until "seen" says yes, at most this long. Nothing: it did not come.
std::optional<Screen> wait_for(Host& host, double seconds, const std::function<bool(const Screen&)>& seen, int every_msec = 700);


//  ---- The phone

struct PhoneOptions{
    //  The game's name for the log and the errors, and its package.
    QString game;
    QString package;
    Language language = Language::English;
    //  A phone that did not answer for so long is gone: the program ends with an error.
    double give_up_seconds = 180;
};

class AgentPhone : public Host{
public:
    //  Asks the phone who it is, wakes it and takes the swipe lock screen away. An
    //  error when there is no phone, or one that only its owner can unlock.
    AgentPhone(ProgramEnvironment& env, CancellableScope& scope, const PhoneOptions& options);
    virtual ~AgentPhone();

    virtual double now() override;
    virtual void wait(int msec) override;
    virtual void log(const QString& text, Color color = Color()) override;
    virtual QImage picture() override;
    virtual std::vector<TextLine> read(const QImage& picture) override;
    using Host::tap;
    virtual void tap(int x, int y, int msec = 120) override;
    virtual void swipe(int x1, int y1, int x2, int y2, int msec = 300) override;
    virtual void back() override;
    virtual void start_app(const QString& package) override;
    virtual void stop_app(const QString& package) override;
    virtual void keep_picture(const QImage& picture, const QString& what) override;

    //  Is the game on the phone? (true as well when the phone does not say)
    bool installed(const QString& package);

    const MobileAgent& agent() const{ return *m_agent; }

private:
    //  After a call that did not come through: waits a moment, or ends the program when the phone is gone or refuses touches.
    void failed(const QString& what, const QString& error);

    ProgramEnvironment& m_env;
    CancellableScope& m_scope;
    const PhoneOptions m_options;
    std::shared_ptr<MobileContact> m_contact;
    std::unique_ptr<MobileAgent> m_agent;
    QString m_last_failure;
};


void add_tests_PhoneGame(UnitTestDatabase& database);


}
}
}
#endif

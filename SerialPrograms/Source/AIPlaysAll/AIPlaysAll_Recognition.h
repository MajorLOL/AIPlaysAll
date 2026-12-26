/*  AIPlaysAll Recognition (repairs of what a program knows of the screens of a game, as data)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A game on the phone gets an update every two weeks, and now and then one of them
 *  changes a screen: a new card is in the way, a button says something else or is in
 *  another place. The program that plays it is stuck then, until a new build of
 *  AIPlaysAll knows the screen. A repair does the same with a few lines of JSON: a
 *  file per game (Resources/recognition/<game>.json) that the program fetches by
 *  itself, also in the middle of a run (AIPlaysAll_RecognitionFetch.h).
 *  docs/RECOGNITION.md says how to make one.
 *
 *  A file holds data and no code. What it can say is one of these:
 *    - card: a screen that is in the way, known by its words or its colours, and what
 *      takes it away: a tap on a word, on a button, on a place, BACK, or a wait.
 *    - words: what the game says now, and what the program looks for.
 *    - screen: which of the screens that the program knows this is, by its colours.
 *    - place: a touch in this part of a screen goes to another place.
 *    - number: one of a few numbers of the game's program, within its limits.
 *
 *  What it cannot do: type, swipe, open an app, or touch what buys, pays, transfers,
 *  trades, throws away or signs out (Game::refuses, asked when the file is read and
 *  again before every touch). A repair that is not understood is left out, never
 *  guessed at; the others of its file are used.
 *
 *  This file: the format, and holding a picture to it. It knows no game and no phone;
 *  the places are parts of the picture (0 to 1), so that the size does not matter.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Recognition_H
#define PokemonAutomation_AIPlaysAll_Recognition_H

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <vector>
#include <opencv2/core.hpp>
#include <QByteArray>
#include <QString>
#include <QStringList>
#include "Common/Cpp/Concurrency/Mutex.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Recognition{


//  The newest format of a file that this build reads.
inline constexpr int FORMAT = 1;


struct Spot{
    double x = 0;
    double y = 0;
};
struct Area{
    double x0 = 0;
    double y0 = 0;
    double x1 = 1;
    double y1 = 1;
    bool holds(const Spot& spot) const{ return x0 <= spot.x && spot.x <= x1 && y0 <= spot.y && spot.y <= y1; }
};

//  A word that was read, and its middle. In the order of reading: line after line.
struct Word{
    QString text;
    Spot at;
    int line = 0;
};
typedef std::vector<Word> Words;

//  Words that are looked for one after the other, as plain() writes them ("LET'S GO!" is LETS, GO).
typedef QStringList Phrase;

//  A colour at a place: the mean of a small square there, each of red, green and blue at most `off` away.
struct Pixel{
    Spot at;
    int color[3] = {0, 0, 0};
    int off = 30;
};

//  What a picture has to show: every phrase, none of the others, every colour.
struct When{
    std::vector<Phrase> words;
    std::vector<Phrase> not_words;
    Area area;                              //  where the words are looked for
    std::vector<Pixel> pixels;
};

struct Action{
    enum Kind{ TAP_WORD, TAP_BUTTON, TAP, BACK, WAIT };
    Kind kind = WAIT;
    Phrase word;                            //  TAP_WORD: the lowest place on the screen that says it
    QString button;                         //  TAP_BUTTON: one of Game::buttons
    Spot at;                                //  TAP
};

struct Repair{
    QString id;
    QString why;
};
struct Card : Repair{
    When when;
    QStringList on;                         //  only on these screens; empty: on every one but Game::play_screens
    std::vector<Action> actions;            //  the first that can be done
};
struct Said : Repair{
    Phrase read;                            //  what the game says ...
    QStringList means;                      //  ... and what the program looks for, in capitals
    std::vector<Phrase> with;               //  only when these are read as well
};
struct Screen : Repair{
    When when;                              //  (colours only: this is asked at every look)
    QString is;
};
struct Place : Repair{
    When when;
    Area from;
    Spot to;
};
struct Number : Repair{
    QString name;
    double value = 0;
};


//  What there is to repair in a game. The checks and the files go by it.
struct Game{
    struct Range{
        double low = 0;
        double high = 0;
    };
    QString id;                             //  the name of its file: "pokemon-go"
    QString name;                           //  for the log: "Pokémon GO"
    QStringList screens;                    //  the names of its screens
    QStringList moments;                    //  other names for where a card is looked for: "start", "menus"
    QStringList play_screens;               //  ... those where it is played: a card is looked for there only when it names the screen, and by colours
    std::map<QString, QString> buttons;     //  the kinds of buttons its program finds by itself, and what one says that has no words ("CLOSE")
    std::map<QString, Range> numbers;
    //  Why a touch on a button that says this may not be made on a screen that says that; empty: it may. A button without words says "".
    std::function<QString(const QString& button, const QString& screen)> refuses;
    //  Why these words of the game may not be read as other ones (its program goes by them to keep off a button); empty: they may.
    std::function<QString(const QString& read)> keeps;
    //  What is read this near to a touch (parts of the screen) is what its button says ...
    double touch_width = 0.44;
    double touch_height = 0.07;
    //  ... and when that is nothing, what is read this near: an icon with its name under it.
    double icon_width = 0.3;
    double icon_height = 0.22;
};


//  The repairs of one file.
struct Book{
    int number = 0;                         //  counts up with every file that is published
    QString date;                           //  "2026-12-26"
    std::vector<Card> cards;
    std::vector<Said> said;
    std::vector<Screen> screens;
    std::vector<Place> places;
    std::vector<Number> numbers;
    int done = 0;                           //  repairs that this build has in its code by now ("until")
    QStringList left_out;                   //  "<id>: why": repairs that cannot be used

    size_t size() const{ return cards.size() + said.size() + screens.size() + places.size() + numbers.size(); }
    //  "number 7 of 2026-12-26 (3 repairs)"
    QString about() const;
};

//  Reads a file. Nothing when it cannot be used at all (`error` says why): no JSON, of another game, of a later format, without a number.
//  `build`: the version_number() of this build; 0: a build of one's own, for which every repair counts.
std::optional<Book> read_book(const QByteArray& json, const Game& game, int build, QString& error);

//  The repairs of `own` before those of `book`; the number and the date are those of `book`.
Book joined(const Book& own, const Book& book);


//  Letters and digits in capitals, without accents ("Pokémon?" is POKEMON).
QString plain(const QString& word);
Phrase phrase_of(const QString& text);
//  Is this word, as it was read, the one that is meant? One letter may be read wrong in a word of 6 letters or more, two from 10 on.
bool same_word(const QString& read, const QString& meant);
//  Are these words somewhere in what was read, one after the other, or written as one word (POWERUP)?
bool is_said(const Phrase& read, const Phrase& phrase);
//  The places where a phrase is read: the index of its first and last word. Words without a letter or a digit do not count.
std::vector<std::pair<size_t, size_t>> find_phrase(const Words& words, const Phrase& phrase);

//  The mean colour of the small square at a place (red, green, blue).
void color_at(const cv::Mat& img, const Spot& at, int color[3]);


//  A picture that is held to the repairs. Its words are read when a repair asks for them, once.
class Look{
public:
    Look(const cv::Mat& img, std::function<Words()> read)
        : m_img(img)
        , m_read(std::move(read))
    {}
    const cv::Mat& img() const{ return m_img; }
    const Words& words();
    //  All of it.
    QString text();
    //  With `misses` everything is looked at, and what is not as it should be is said there (for who makes a repair).
    bool fits(const When& when, QStringList* misses = nullptr);
    //  The middle of the lowest place that says it.
    std::optional<Spot> find(const Phrase& phrase, const Area& area = Area());
    //  What is read in a box with this place in its middle.
    QString around(const Spot& at, double width, double height);

private:
    bool colors_fit(const When& when, QStringList* misses) const;

    const cv::Mat m_img;
    std::function<Words()> m_read;
    std::optional<Words> m_words;
};


//  What the repairs ask of the program of the game.
class Hands{
public:
    virtual ~Hands() = default;
    virtual void repair_tap(const Spot& at) = 0;
    virtual void repair_back() = 0;
    //  A button of Game::buttons on the picture.
    virtual std::optional<Spot> repair_button(const cv::Mat& img, const QString& kind) = 0;
};


//  The repairs at work, for the program that plays the game.
class Repairs{
public:
    //  `book`: the repairs as they are now (they can change during a run); `clock`: seconds that only go up.
    Repairs(Game game, std::function<std::shared_ptr<const Book>()> book, std::function<void(const QString&)> log, std::function<double()> clock);

    const Game& game() const{ return m_game; }

    //  A card of the repairs on this screen is taken away. False: there is none, and nothing was done.
    bool card(Look& look, const QString& screen, Hands& hands);
    //  What a reading says, in the words that the program looks for. False: nothing changes.
    bool say(Words& words);
    //  The screen that this is, by the repairs (nothing is read for it).
    std::optional<QString> screen(Look& look);
    //  Is there a repair for a touch at this place, or for any? (cheap: no picture is looked at)
    bool moves(const Spot& at) const;
    bool moves_any() const;
    //  Where a touch at this place goes. Nothing: it is not to be made (the new place is a button that is kept off).
    std::optional<Spot> place(Look& look, const Spot& at);
    double number(const QString& name, double usual) const;

    //  A card that does not go away is left alone after this many times in so many seconds, for so long: what the program does by itself
    //  (BACK, starting the game again) gets its turn.
    static constexpr int CARD_TIMES = 8;
    static constexpr double CARD_WITHIN = 120;
    static constexpr double CARD_REST = 600;

private:
    std::shared_ptr<const Book> book() const;
    //  The same, and other repairs than the last time begin anew: what was used of the old ones does not count for them.
    std::shared_ptr<const Book> current();
    //  Why the touch may not be made; empty: it may.
    QString refused(Look& look, const Spot& at, const QString& says) const;
    bool may_use(const Card& card);
    void used(const Card& card);
    //  Tells the log of a repair the first time that it is used.
    void tell_once(const Repair& repair, const QString& what);

    const Game m_game;
    const std::function<std::shared_ptr<const Book>()> m_book;
    const std::function<void(const QString&)> m_log;
    const std::function<double()> m_clock;
    Mutex m_lock;
    std::shared_ptr<const Book> m_last;             //  the repairs that the three below are of
    std::map<QString, std::vector<double>> m_used;
    std::map<QString, double> m_rests;
    std::set<QString> m_told;
};


}
}
}
#endif

/*  AIPlaysAll Fate/Grand Order: seeing the game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Fate/Grand Order is seen as Fate/Grand Automata does it (FGA,
 *  https://github.com/Fate-Grand-Automata/FGA, MIT, Copyright (c) 2017 Jerry
 *  Ho; see CREDITS.md): small gray pictures of the game's buttons and marks are
 *  looked for in the picture of the phone, each only in the place where it can
 *  be. The way it searches, the places and the small pictures are FGA's; the
 *  C++ is written anew.
 *
 *    - Layout: where the game is in the picture of the phone, and FGA's places
 *      (2560 x 1440, wider on a wide phone) in pixels of that picture.
 *    - Sight: one picture of the phone, made small, and the search in it.
 *    - Pictures: the small pictures of one version of the game. They are not in
 *      AIPlaysAll: PictureFolder downloads them from FGA (at one commit, each
 *      with its SHA-256) and keeps them. A picture in the folder "own" is used
 *      in place of FGA's.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_FateGrandOrder_Vision_H
#define PokemonAutomation_AIPlaysAll_FateGrandOrder_Vision_H

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include <opencv2/core/mat.hpp>
#include <QImage>
#include <QPoint>
#include <QRect>
#include <QString>

namespace PokemonAutomation{
    class CancellableScope;
    class Logger;
namespace AIPlaysAll{
namespace FateGrandOrder{


//  The version of the game: each is an app of its own, with its own words on the buttons.
enum class Server{
    EN,
    JP,
    CN,
    TW,
    KR,
};
//  "En", "Jp", ...: the folder of FGA's pictures.
const char* server_folder(Server server);


//  ---- Places

//  In FGA's units: the height of the game is 1440, and its width 2560 or more.
struct Place{
    int x = 0;
    int y = 0;
};
struct Area{
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;

    Place middle() const{ return Place{x + width / 2, y + height / 2}; }
    Area moved(int dx, int dy) const{ return Area{x + dx, y + dy, width, height}; }
    Area at_y(int new_y) const{ return Area{x, new_y, width, height}; }
    //  The part that lies in the other one as well (width or height 0: nothing).
    Area within(const Area& other) const;
};

class Layout{
public:
    Layout() = default;
    //  A phone whose picture is this large. strip_left and strip_right: pixels at the
    //  sides that the game leaves black (beside the camera, on some phones).
    Layout(int picture_width, int picture_height, int strip_left = 0, int strip_right = 0);

    //  Wider than 18:9: the game then moves its buttons to the sides.
    bool wide() const{ return m_wide; }
    //  The game in FGA's units.
    int width() const{ return m_width; }
    int height() const{ return m_height; }
    //  The game in pixels of the picture.
    const QRect& game() const{ return m_game; }

    //  Places that are given from the middle, the right side or the bottom.
    Place middle(Place place) const{ return Place{place.x + m_width / 2, place.y}; }
    Area middle(Area area) const{ return area.moved(m_width / 2, 0); }
    Place right(Place place) const{ return Place{place.x + m_width, place.y}; }
    Area right(Area area) const{ return area.moved(m_width, 0); }
    Place bottom(Place place) const{ return Place{place.x, place.y + m_height}; }
    Area bottom(Area area) const{ return area.moved(0, m_height); }

    //  Where a place is in the picture of the phone.
    QPoint pixel(Place place) const;

    bool operator==(const Layout& other) const{ return m_game == other.m_game && m_scale == other.m_scale; }

private:
    QRect m_game;
    double m_scale = 1;         //  pixels per unit
    int m_width = 2560;
    int m_height = 1440;
    bool m_wide = false;
};

//  How many columns at the left and the right of a picture are black from top to bottom. Nothing
//  when more than a tenth of it is black at a side: a dark picture says nothing about the phone.
std::optional<std::pair<int, int>> black_strips(const QImage& picture);


//  ---- The search

//  Black and white, as the search wants it.
cv::Mat gray_of(const QImage& picture);

struct Seen{
    Area area;
    double alike = 0;           //  1: the very same
};

constexpr double ALIKE = 0.80;

class Sight{
public:
    Sight() = default;
    Sight(const QImage& picture, const Layout& layout);

    const Layout& layout() const{ return m_layout; }
    const QImage& picture() const{ return m_picture; }

    //  Where the small picture is in the area, if it is as alike as asked. An
    //  empty small picture is never seen.
    std::optional<Seen> find(const cv::Mat& mark, const Area& area, double alike = ALIKE) const;
    bool has(const cv::Mat& mark, const Area& area, double alike = ALIKE) const;
    //  The same for white letters that stand on something that can be seen through: only what is white counts, and not
    //  what moves behind them. Never when there is nothing white.
    bool has_white(const cv::Mat& mark, const Area& area, double alike) const;
    //  Each place where it is, from top to bottom.
    std::vector<Seen> find_all(const cv::Mat& mark, const Area& area, double alike = ALIKE) const;
    //  How alike the best place is (0 to 1), whatever it is.
    double best(const cv::Mat& mark, const Area& area) const;

    //  A part of this picture, to look for it in a later one.
    cv::Mat cut(const Area& area) const;
    //  The brightest pixel of a part, 0 to 255.
    double brightest(const Area& area) const;
    //  How bright a part is on average, and how much that differs from pixel to pixel.
    std::pair<double, double> brightness(const Area& area) const;
    //  How much of a part has a color, 0 to 1. The search is in black and white: this is for what only its color tells.
    double colored(const Area& area, const std::function<bool(int red, int green, int blue)>& color) const;
    //  A part as it is in the picture of the phone, in color and full size, to read what is written there.
    QImage picture_of(const Area& area) const{ return m_picture.copy(pixels(area)); }
    QRect pixels(const Area& area) const;

private:
    cv::Rect box(const Area& area) const;

    Layout m_layout;
    QImage m_picture;
    cv::Mat m_gray;             //  the game only, 720 high (half of FGA's units)
};


//  The line with the Noble Phantasm of a support. Its text is white, and yellow when the Noble Phantasm is at level 5.
//  At its end stands "Lv.3", with an arrow behind it when the Noble Phantasm was made stronger.
struct PhantasmLine{
    bool yellow = false;
    QImage level;               //  only that end, and larger: what stands before it, in any language, confuses the text finder
};
constexpr int LEVEL_PIXELS = 3;     //  of that picture, for each of FGA's units
PhantasmLine phantasm_line(const QImage& line);


//  ---- The small pictures

//  What is looked for. picture_name() has the names of FGA's files, in this order.
enum class Pic{
    //  A battle
    BATTLE, SERVANT, TARGET_DANGER, TARGET_SERVANT, BATTLE_MENU, SKILL_USE, COMMAND_SPELL, CANCEL,
    //  The cards
    BUSTER, ARTS, QUICK, WEAK, RESIST, STUN, IMMOBILIZED, STUN_BUSTER, STUN_ARTS, STUN_QUICK,
    //  The list of supports
    SUPPORT_SCREEN, SUPPORT_EXTRA, SUPPORT_SETUP, SUPPORT_NOT_FOUND, SUPPORT_REFRESH,
    SUPPORT_BAR_TOP, SUPPORT_BAR_MOVED, SUPPORT_BAR_BOTTOM, SUPPORT_NO_CE, GRAND_CE, FRIEND, GUEST, FOLLOW, LIMIT_BROKEN, SKILL_TEN,
    //  Around a battle
    MENU, STAMINA, START_QUEST, SELECTED_PARTY, STORY_SKIP, RETRY, CLOSE, INVENTORY_FULL, WITHDRAW, REPEAT,
    RESULT, BOND, BOND_10, CE_DETAILS, MASTER_EXP, MASTER_LEVEL, DROPS, QUEST_REWARD, RANK_UP,
    //  Summoning and the lottery of an event
    FRIEND_SUMMON, SUMMON_AGAIN, LOTTERY_DONE, LOTTERY_CHANGE, PRESENTS_FULL,

    COUNT_
};
const char* picture_name(Pic pic);

//  One of FGA's files: "En/battle.png", "Support/ce/Kaleidoscope.png".
struct PictureFile{
    const char* path;
    const char* sha256;
};
//  FateGrandOrder_PictureList.cpp.
extern const char* const PICTURE_COMMIT;
const std::vector<PictureFile>& picture_files();
bool is_picture_file(const std::string& path);

//  The supports that FGA has pictures of, by name.
const std::vector<std::string>& support_servants();
const std::vector<std::string>& support_essences();


class Pictures{
public:
    //  Gives the picture of a path of FGA's list, or of "servant/<name>" and "ce/<name>" of
    //  the user's own; none when there is no such picture.
    using Source = std::function<std::vector<cv::Mat>(const std::string& path)>;

    Pictures(Server server, Source source);

    Server server() const{ return m_server; }

    //  The picture of this version of the game, or the English one where they are the same.
    const cv::Mat& get(Pic pic) const{ return m_pictures[(size_t)pic]; }
    //  The Japanese version is often played with an English translation, and then these are in English:
    //  Repeat, Close, Start Quest, "no support" and "summon again". Empty for the rest.
    const cv::Mat& translated(Pic pic) const{ return m_translated[(size_t)pic]; }

    //  Every picture of a support, by FGA's name; "own" is the name of a picture of the user.
    std::vector<cv::Mat> servant(const std::string& name) const;
    std::vector<cv::Mat> essence(const std::string& name) const;
    std::vector<cv::Mat> own_servant(const std::string& name) const;
    std::vector<cv::Mat> own_essence(const std::string& name) const;

private:
    Server m_server;
    Source m_source;
    std::vector<cv::Mat> m_pictures;
    std::vector<cv::Mat> m_translated;
};


//  The pictures on this computer: <user files>/FateGrandOrder/pictures (FGA's, downloaded the
//  first time) and <user files>/FateGrandOrder/own (the user's).
class PictureFolder{
public:
    PictureFolder(Logger& logger, CancellableScope& scope);
    //  For the test: another folder, and what "downloads" a path of the list.
    using Download = std::function<std::string(const std::string& path)>;
    PictureFolder(
        Logger& logger, CancellableScope& scope, QString folder, Download download,
        const std::vector<PictureFile>& files = picture_files()
    );

    static QString default_folder();
    QString own_folder() const{ return m_folder + "/own"; }

    //  For Pictures. An error (OperationFailedException) when a file of the list cannot be had.
    std::vector<cv::Mat> operator()(const std::string& path);

private:
    QByteArray file(const PictureFile& which);

    Logger& m_logger;
    CancellableScope& m_scope;
    const QString m_folder;
    const Download m_download;
    const std::vector<PictureFile> m_files;
    bool m_said = false;
};


}
}
}
#endif

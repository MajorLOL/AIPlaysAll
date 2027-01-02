/*  AIPlaysAll Fate/Grand Order: seeing the game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstring>
#include <set>
#include <opencv2/imgproc.hpp>
#include <QByteArray>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStringList>
#include <QUrl>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Tools/FileDownloader.h"
#include "FateGrandOrder_Vision.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace FateGrandOrder{


const char* server_folder(Server server){
    switch (server){
    case Server::JP:    return "Jp";
    case Server::CN:    return "Cn";
    case Server::TW:    return "Tw";
    case Server::KR:    return "Kr";
    case Server::EN:    break;
    }
    return "En";
}


//  ---- Places

Area Area::within(const Area& other) const{
    const int left = std::max(x, other.x);
    const int top = std::max(y, other.y);
    const int right = std::min(x + width, other.x + other.width);
    const int bottom = std::min(y + height, other.y + other.height);
    return Area{left, top, std::max(0, right - left), std::max(0, bottom - top)};
}


Layout::Layout(int picture_width, int picture_height, int strip_left, int strip_right){
    const int across = std::max(1, picture_width - strip_left - strip_right);
    const int high = std::max(1, picture_height);
    m_scale = std::min(across / 2560.0, high / 1440.0);
    const double shape = (double)across / high;
    m_wide = shape > 18.0 / 9.0;

    //  Wider than 21:9 the game has borders at its sides, and up to 18:9 it is 16:9 with
    //  borders around it. In between it fills the screen.
    int game_width = across;
    int game_height = high;
    if (shape > 21.0 / 9.0){
        game_width = (int)std::lround(3360 * m_scale);
        game_height = (int)std::lround(1440 * m_scale);
    }else if (!m_wide){
        game_width = (int)std::lround(2560 * m_scale);
        game_height = (int)std::lround(1440 * m_scale);
    }
    game_width = std::min(game_width, across);
    game_height = std::min(game_height, high);
    m_game = QRect(
        strip_left + (int)std::lround((across - game_width) / 2.0),
        (int)std::lround((high - game_height) / 2.0),
        game_width, game_height
    );
    m_width = (int)std::lround(game_width / m_scale);
    m_height = (int)std::lround(game_height / m_scale);
}

QPoint Layout::pixel(Place place) const{
    const int x = m_game.x() + (int)std::lround(place.x * m_scale);
    const int y = m_game.y() + (int)std::lround(place.y * m_scale);
    return QPoint(
        std::clamp(x, m_game.x(), m_game.x() + std::max(0, m_game.width() - 1)),
        std::clamp(y, m_game.y(), m_game.y() + std::max(0, m_game.height() - 1))
    );
}


std::optional<std::pair<int, int>> black_strips(const QImage& picture){
    if (picture.width() < 100 || picture.height() < 100){
        return std::nullopt;
    }
    const QImage rgb = picture.convertToFormat(QImage::Format_RGB32);
    const auto black = [&](int x){
        for (int y = 0; y < rgb.height(); y += 4){
            const QRgb pixel = rgb.pixel(x, y);
            if (qRed(pixel) > 10 || qGreen(pixel) > 10 || qBlue(pixel) > 10){
                return false;
            }
        }
        return true;
    };
    const int most = rgb.width() / 10;
    int left = 0;
    while (left <= most && black(left)){
        left++;
    }
    int right = 0;
    while (right <= most && black(rgb.width() - 1 - right)){
        right++;
    }
    if (left > most || right > most){
        return std::nullopt;
    }
    return std::make_pair(left, right);
}


//  ---- The search

cv::Mat gray_of(const QImage& picture){
    if (picture.isNull()){
        return cv::Mat();
    }
    const QImage rgb = picture.convertToFormat(QImage::Format_RGB888);
    const cv::Mat shared(rgb.height(), rgb.width(), CV_8UC3, const_cast<uchar*>(rgb.constBits()), (size_t)rgb.bytesPerLine());
    cv::Mat gray;
    cv::cvtColor(shared, gray, cv::COLOR_RGB2GRAY);
    return gray;
}


Sight::Sight(const QImage& picture, const Layout& layout)
    : m_layout(layout)
    , m_picture(picture)
{
    const QRect game = layout.game().intersected(picture.rect());
    if (game.isEmpty()){
        return;
    }
    const cv::Mat gray = gray_of(picture.copy(game));
    const cv::Size size(std::max(1, layout.width() / 2), std::max(1, layout.height() / 2));
    if (gray.size() == size){
        m_gray = gray;
    }else{
        cv::resize(gray, m_gray, size, 0, 0, gray.cols > size.width ? cv::INTER_AREA : cv::INTER_LINEAR);
    }
}

cv::Rect Sight::box(const Area& area) const{
    const int left = (int)std::lround(area.x / 2.0);
    const int top = (int)std::lround(area.y / 2.0);
    const cv::Rect wanted(left, top, (int)std::lround(area.width / 2.0), (int)std::lround(area.height / 2.0));
    return wanted & cv::Rect(0, 0, m_gray.cols, m_gray.rows);
}

std::optional<Seen> Sight::find(const cv::Mat& mark, const Area& area, double alike) const{
    const cv::Rect where = box(area);
    if (mark.empty() || where.width < mark.cols || where.height < mark.rows){
        return std::nullopt;
    }
    //  The search looks at the shape only and not at how strong it is. Where all is as good as one color there is none.
    double low = 0;
    double high = 0;
    cv::minMaxLoc(m_gray(where), &low, &high);
    if (high - low < 8){
        return std::nullopt;
    }
    cv::Mat scores;
    cv::matchTemplate(m_gray(where), mark, scores, cv::TM_CCOEFF_NORMED);
    double score = 0;
    cv::Point at;
    cv::minMaxLoc(scores, nullptr, &score, nullptr, &at);
    if (!std::isfinite(score) || score < alike){
        return std::nullopt;
    }
    return Seen{Area{(where.x + at.x) * 2, (where.y + at.y) * 2, mark.cols * 2, mark.rows * 2}, score};
}
bool Sight::has(const cv::Mat& mark, const Area& area, double alike) const{
    return find(mark, area, alike).has_value();
}
bool Sight::has_white(const cv::Mat& mark, const Area& area, double alike) const{
    //  A bright sky or a cloud behind the bar at the top is 175 at most, and mostly under 150; the letters are 200 to 255.
    constexpr double FROM = 160;
    constexpr double WHITE = 200;
    const cv::Rect where = box(area);
    if (mark.empty() || where.width < mark.cols || where.height < mark.rows){
        return false;
    }
    const auto white_of = [](const cv::Mat& gray, cv::Mat& white){
        double most = 0;
        cv::minMaxLoc(gray, nullptr, &most);
        cv::subtract(gray, cv::Scalar(FROM), white);
        cv::threshold(white, white, WHITE - FROM, 0, cv::THRESH_TRUNC);
        return most >= WHITE;
    };
    cv::Mat here;
    cv::Mat there;
    if (!white_of(m_gray(where), here) || !white_of(mark, there)){
        return false;
    }
    cv::Mat scores;
    cv::matchTemplate(here, there, scores, cv::TM_CCOEFF_NORMED);
    double score = 0;
    cv::minMaxLoc(scores, nullptr, &score);
    return std::isfinite(score) && score >= alike;
}
double Sight::best(const cv::Mat& mark, const Area& area) const{
    const std::optional<Seen> seen = find(mark, area, -1);
    return seen ? std::max(0.0, seen->alike) : 0;
}

std::vector<Seen> Sight::find_all(const cv::Mat& mark, const Area& area, double alike) const{
    std::vector<Seen> ret;
    const cv::Rect where = box(area);
    if (mark.empty() || where.width < mark.cols || where.height < mark.rows){
        return ret;
    }
    cv::Mat scores;
    cv::matchTemplate(m_gray(where), mark, scores, cv::TM_CCOEFF_NORMED);
    //  Each time the best place, and then everything where the small picture would lie over it is out.
    while (ret.size() < 100){
        double score = 0;
        cv::Point at;
        cv::minMaxLoc(scores, nullptr, &score, nullptr, &at);
        if (!std::isfinite(score) || score < alike){
            break;
        }
        ret.push_back(Seen{Area{(where.x + at.x) * 2, (where.y + at.y) * 2, mark.cols * 2, mark.rows * 2}, score});
        const cv::Rect around(at.x - mark.cols / 2, at.y - mark.rows / 2, mark.cols + 1, mark.rows + 1);
        scores(around & cv::Rect(0, 0, scores.cols, scores.rows)).setTo(cv::Scalar(-1));
    }
    std::sort(ret.begin(), ret.end(), [](const Seen& a, const Seen& b){
        return a.area.y != b.area.y ? a.area.y < b.area.y : a.area.x < b.area.x;
    });
    return ret;
}

cv::Mat Sight::cut(const Area& area) const{
    const cv::Rect where = box(area);
    return where.empty() ? cv::Mat() : m_gray(where).clone();
}
double Sight::brightest(const Area& area) const{
    const cv::Rect where = box(area);
    if (where.empty()){
        return 0;
    }
    double most = 0;
    cv::minMaxLoc(m_gray(where), nullptr, &most);
    return most;
}
std::pair<double, double> Sight::brightness(const Area& area) const{
    const cv::Rect where = box(area);
    if (where.empty()){
        return {0, 0};
    }
    cv::Scalar mean;
    cv::Scalar deviation;
    cv::meanStdDev(m_gray(where), mean, deviation);
    return {mean[0], deviation[0]};
}

QRect Sight::pixels(const Area& area) const{
    return QRect(m_layout.pixel(Place{area.x, area.y}), m_layout.pixel(Place{area.x + area.width - 1, area.y + area.height - 1}))
        .intersected(m_picture.rect());
}
double Sight::colored(const Area& area, const std::function<bool(int red, int green, int blue)>& color) const{
    const QRect where = pixels(area);
    if (where.isEmpty()){
        return 0;
    }
    int with = 0;
    for (int y = where.top(); y <= where.bottom(); y++){
        for (int x = where.left(); x <= where.right(); x++){
            const QRgb pixel = m_picture.pixel(x, y);
            with += color(qRed(pixel), qGreen(pixel), qBlue(pixel)) ? 1 : 0;
        }
    }
    return with / ((double)where.width() * where.height());
}


PhantasmLine phantasm_line(const QImage& line){
    PhantasmLine ret;
    const QImage rgb = line.convertToFormat(QImage::Format_RGB32);
    const int width = rgb.width();
    if (width < 100 || rgb.height() < 20){
        return ret;
    }
    //  FGA's units: the picture is Places::support_phantasm().
    const double unit = rgb.height() / 104.;
    const auto units = [&](double count){ return (int)std::lround(count * unit); };
    const auto white = [&](int x, int y){
        const QRgb pixel = rgb.pixel(x, y);
        return qRed(pixel) > 170 && qGreen(pixel) > 170 && qBlue(pixel) > 170;
    };
    const auto yellow = [&](int x, int y){
        const QRgb pixel = rgb.pixel(x, y);
        return qRed(pixel) > 170 && qGreen(pixel) > 160 && qBlue(pixel) < 140 && std::abs(qRed(pixel) - qGreen(pixel)) < 50;
    };
    const auto orange = [&](int x, int y){
        const QRgb pixel = rgb.pixel(x, y);
        return qRed(pixel) > 200 && qGreen(pixel) > 60 && qGreen(pixel) < 150 && qBlue(pixel) < 110;
    };

    //  Above it is the name of the Servant, and below it, sometimes, the bright edge of what it stands on.
    const int top = units(22);
    int bottom = top;
    for (; bottom < rgb.height(); bottom++){
        int bright = 0;
        for (int x = 0; x < width; x++){
            bright += white(x, bottom) ? 1 : 0;
        }
        if (bright * 2 >= width){
            break;
        }
    }
    const auto in_column = [&](int x, const auto& color){
        int count = 0;
        for (int y = top; y < bottom; y++){
            count += color(x, y) ? 1 : 0;
        }
        return count;
    };
    const auto text = [&](int x){ return in_column(x, white) + in_column(x, yellow); };

    int end = width - 1;
    while (end >= 0 && text(end) + in_column(end, orange) == 0){
        end--;
    }
    int arrow = 0;
    int arrow_from = end;
    for (int x = end; x >= std::max(0, end - units(56)); x--){
        const int count = in_column(x, orange);
        arrow += count;
        arrow_from = count > 0 ? x : arrow_from;
    }
    if (arrow > 80 * unit * unit){
        end = arrow_from - units(6);
        while (end >= 0 && text(end) == 0){
            end--;
        }
    }
    if (end < units(60) || bottom - top < units(30)){
        return ret;
    }

    const int from = std::max(0, end - units(118));
    int whites = 0;
    int yellows = 0;
    for (int x = from; x <= end; x++){
        whites += in_column(x, white);
        yellows += in_column(x, yellow);
    }
    ret.yellow = yellows > whites;
    //  As good as square: the text finder looks at it once then, and not at its halves too.
    const QImage part = rgb.copy(from, top, std::min(width, end + 1 + units(3)) - from, bottom - top);
    const double larger = LEVEL_PIXELS / unit;
    const QImage large = part.scaled(
        std::max(1, (int)std::lround(part.width() * larger)), std::max(1, (int)std::lround(part.height() * larger)),
        Qt::IgnoreAspectRatio, Qt::SmoothTransformation
    );
    ret.level = QImage(large.width() + 40, large.width() + 40, QImage::Format_RGB32);
    ret.level.fill(rgb.pixel(from, top));
    const int down = std::max(0, (ret.level.height() - large.height()) / 2);
    for (int y = 0; y < large.height() && down + y < ret.level.height(); y++){
        for (int x = 0; x < large.width(); x++){
            ret.level.setPixel(20 + x, down + y, large.pixel(x, y));
        }
    }
    return ret;
}


//  ---- The small pictures

const char* picture_name(Pic pic){
    static const char* const NAMES[] = {
        "battle", "servant_exist", "target_danger", "target_servant", "battle_menu", "skill_use", "command_spell", "cancel",
        "buster", "art", "quick", "weak", "resist", "stun", "immobilized", "stun_buster", "stun_arts", "stun_quick",
        "support_screen", "support_extra", "support_region_tool", "support_not_found", "support_refresh",
        "support_scrollbar_top", "support_scrollbar_moved", "support_scrollbar_bottom", "support_blank_ce", "grand_ce_label", "friend", "guest", "follow", "limitbroken", "skill_ten",
        "menu", "stamina", "start_quest", "selected_party", "storyskip", "retry", "close", "inven_full", "withdraw", "repeat",
        "result", "bond", "bond10", "ce_details", "master_exp", "master_lvl_up", "mat_rewards", "questreward", "rank_up",
        "friend_summon", "fp_continue", "lottery", "lottery_transition", "StopGifts",
    };
    static_assert(sizeof(NAMES) / sizeof(NAMES[0]) == (size_t)Pic::COUNT_, "Each Pic has a name.");
    return NAMES[(size_t)pic];
}

namespace{

const std::map<std::string, const PictureFile*>& files_by_path(){
    static const std::map<std::string, const PictureFile*> map = []{
        std::map<std::string, const PictureFile*> ret;
        for (const PictureFile& file : picture_files()){
            ret[file.path] = &file;
        }
        return ret;
    }();
    return map;
}

const std::string SERVANTS = "Support/servant/";
const std::string ESSENCES = "Support/ce/";

//  "Support/servant/Merlin/merlin1.png" -> "Merlin", "Support/ce/Kaleidoscope.png" -> "Kaleidoscope".
std::vector<std::string> names_under(const std::string& folder){
    std::set<std::string> names;
    for (const PictureFile& file : picture_files()){
        const std::string path = file.path;
        if (path.compare(0, folder.size(), folder) == 0){
            const size_t end = path.find_first_of('/', folder.size());
            names.insert(path.substr(folder.size(), (end == std::string::npos ? path.size() - 4 : end) - folder.size()));
        }
    }
    return std::vector<std::string>(names.begin(), names.end());
}

}

bool is_picture_file(const std::string& path){
    return files_by_path().count(path) != 0;
}
const std::vector<std::string>& support_servants(){
    static const std::vector<std::string> names = names_under(SERVANTS);
    return names;
}
const std::vector<std::string>& support_essences(){
    static const std::vector<std::string> names = names_under(ESSENCES);
    return names;
}


Pictures::Pictures(Server server, Source source)
    : m_server(server)
    , m_source(std::move(source))
    , m_pictures((size_t)Pic::COUNT_)
    , m_translated((size_t)Pic::COUNT_)
{
    const auto load = [&](const std::string& path){
        const std::vector<cv::Mat> found = m_source(path);
        if (found.empty() || found[0].empty()){
            throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "No picture of " + path);
        }
        return found[0];
    };
    for (size_t c = 0; c < m_pictures.size(); c++){
        const std::string name = std::string("/") + picture_name((Pic)c) + ".png";
        const std::string path = server_folder(server) + name;
        m_pictures[c] = load(is_picture_file(path) ? path : "En" + name);
    }
    if (server == Server::JP){
        for (Pic pic : {Pic::REPEAT, Pic::CLOSE, Pic::START_QUEST, Pic::SUPPORT_NOT_FOUND, Pic::SUMMON_AGAIN}){
            m_translated[(size_t)pic] = load(std::string("En/") + picture_name(pic) + ".png");
        }
    }
}

std::vector<cv::Mat> Pictures::servant(const std::string& name) const{
    std::vector<cv::Mat> ret;
    const std::string folder = SERVANTS + name + "/";
    for (const PictureFile& file : picture_files()){
        if (std::string(file.path).compare(0, folder.size(), folder) == 0){
            for (cv::Mat& picture : m_source(file.path)){
                ret.emplace_back(std::move(picture));
            }
        }
    }
    return ret;
}
std::vector<cv::Mat> Pictures::essence(const std::string& name) const{
    return m_source(ESSENCES + name + ".png");
}
std::vector<cv::Mat> Pictures::own_servant(const std::string& name) const{
    return m_source("servant/" + name);
}
std::vector<cv::Mat> Pictures::own_essence(const std::string& name) const{
    return m_source("ce/" + name);
}


//  ---- The folder

QString PictureFolder::default_folder(){
    return QString::fromStdString(USER_FILE_PATH()) + "FateGrandOrder";
}

PictureFolder::PictureFolder(Logger& logger, CancellableScope& scope)
    : PictureFolder(logger, scope, default_folder(), [&logger, &scope](const std::string& path){
        //  By way of a file, because that download stops at once when the program is stopped.
        const QByteArray encoded = QUrl::toPercentEncoding(QString::fromStdString(path), "/");
        const QString place = default_folder() + "/download.part";
        FileDownloader::download_file_to_disk(
            scope, logger,
            "https://raw.githubusercontent.com/Fate-Grand-Automata/FGA/" + std::string(PICTURE_COMMIT) +
            "/app/src/main/assets/" + encoded.toStdString(),
            place.toStdString(), 0,
            [](uint64_t, uint64_t){}
        );
        QFile file(place);
        const QByteArray data = file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
        file.remove();
        return data.toStdString();
    })
{}
PictureFolder::PictureFolder(
    Logger& logger, CancellableScope& scope, QString folder, Download download, const std::vector<PictureFile>& files
)
    : m_logger(logger)
    , m_scope(scope)
    , m_folder(std::move(folder))
    , m_download(std::move(download))
    , m_files(files)
{}

namespace{

bool is_the_file(const QByteArray& data, const PictureFile& which){
    return QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex() == which.sha256;
}
QByteArray read_all(const QString& path){
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

}

QByteArray PictureFolder::file(const PictureFile& which){
    const QString path = m_folder + "/pictures/" + which.path;
    QByteArray data = read_all(path);
    if (is_the_file(data, which)){
        return data;
    }
    m_scope.throw_if_cancelled();
    if (!m_said){
        m_said = true;
        m_logger.log("Downloading the pictures of the game's buttons from Fate/Grand Automata (once)...", COLOR_BLUE);
    }
    const std::string got = m_download(which.path);
    data = QByteArray::fromStdString(got);
    if (!is_the_file(data, which)){
        throw OperationFailedException(
            ErrorReportMode::NO_ERROR_REPORT,
            std::string("The picture ") + which.path + " that was downloaded is not the right one (its SHA-256 differs), so it is not "
            "used. A proxy or a virus scanner may have changed it."
        );
    }
    QDir().mkpath(QFileInfo(path).path());
    QSaveFile save(path);
    if (!save.open(QIODevice::WriteOnly) || save.write(data) != data.size() || !save.commit()){
        //  It is there for this run, and downloaded again the next time.
        m_logger.log("Could not keep " + path.toStdString() + ".", COLOR_ORANGE);
    }
    return data;
}

std::vector<cv::Mat> PictureFolder::operator()(const std::string& path){
    std::vector<cv::Mat> ret;
    const auto add = [&](const QByteArray& data){
        const cv::Mat gray = gray_of(QImage::fromData(data));
        if (!gray.empty()){
            ret.emplace_back(gray);
        }
    };

    const auto iter = std::find_if(m_files.begin(), m_files.end(), [&](const PictureFile& file){ return path == file.path; });
    if (iter == m_files.end()){
        //  The user's own support: one file, or a folder with several.
        const QString own = own_folder() + "/" + QString::fromStdString(path);
        add(read_all(own + ".png"));
        const QDir folder(own);
        for (const QString& name : folder.entryList({"*.png"}, QDir::Files, QDir::Name)){
            add(read_all(folder.filePath(name)));
        }
        return ret;
    }

    //  "own/battle.png" is used in place of FGA's for each version of the game.
    const QString name = QFileInfo(QString::fromStdString(path)).fileName();
    if (path.compare(0, 8, "Support/") != 0){
        add(read_all(own_folder() + "/" + name));
        if (!ret.empty()){
            m_logger.log("Your own picture is used for " + name.toStdString() + ".", COLOR_BLUE);
            return ret;
        }
    }
    add(file(*iter));
    if (ret.empty()){
        throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, "The picture " + path + " could not be read.");
    }
    return ret;
}


}
}
}

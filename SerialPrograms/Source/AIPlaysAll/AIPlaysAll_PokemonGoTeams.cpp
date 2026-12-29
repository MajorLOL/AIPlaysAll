/*  AIPlaysAll Pokemon GO Teams (your Pokémon on the phone: the scan of the storage, the leagues, the tags and the moves of the teams)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See AIPlaysAll_PokemonGoTeams.h.  What gamebot.py does is followed line by line, down to the order of the taps, the waits and the log lines.
 *
 */

#include <algorithm>
#include <cmath>
#include <iterator>
#include <map>
#include <set>
#include <stdexcept>
#include <opencv2/imgproc.hpp>
#include <QDateTime>
#include <QRegularExpression>
#include <QSet>
#include "AIPlaysAll_PokemonGoBattle.h"
#include "AIPlaysAll_PokemonGoCatch.h"
#include "AIPlaysAll_PokemonGoFlow.h"
#include "AIPlaysAll_PokemonGoParty.h"
#include "AIPlaysAll_PokemonGoPy.h"
#include "AIPlaysAll_PokemonGoStorage.h"
#include "AIPlaysAll_PokemonGoTeams.h"
#include "AIPlaysAll_PokemonGoVision.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Teams{

namespace{

using Py::py_strip;
using Py::py_title;
using Py::py_repr;

const char* const TYPE_WORDS[] = {
    "NORMAL", "FIRE", "WATER", "GRASS", "ELECTRIC", "ICE", "FIGHTING", "POISON", "GROUND", "FLYING",
    "PSYCHIC", "BUG", "ROCK", "GHOST", "DRAGON", "DARK", "STEEL", "FAIRY",
};

const QRegularExpression::PatternOptions UCP = QRegularExpression::UseUnicodePropertiesOption;

struct Word{
    QString w;
    int x;
    int y;
};
std::vector<Word> words_of(const Nav::Lines& lines){
    std::vector<Word> out;
    for (const Nav::Line& line : lines){
        for (const Nav::Word& w : line.words){
            out.push_back(Word{w.text, w.x, w.y});
        }
    }
    return out;
}

bool like(const QString& word, const QString& target, double th = 0.8){
    return Nav::similarity(word, target) >= th;
}

//  _xy(img, frac)
std::pair<int, int> xy(const cv::Mat& img, double fx, double fy){
    return {(int)(fx * img.cols), (int)(fy * img.rows)};
}
void tap_at(Host& host, const std::pair<int, int>& p){
    host.tap(p.first, p.second);
}

//  What Python prints of a number that may be None, and of a list of numbers.
QString py_opt(const std::optional<int>& x){
    return x.has_value() ? QString::number(*x) : QString("None");
}
QString py_list(const std::optional<std::vector<int>>& x){
    if (!x.has_value()){
        return "None";
    }
    QStringList parts;
    for (int v : *x){
        parts.append(QString::number(v));
    }
    return "[" + parts.join(", ") + "]";
}
QString py_name(const QString& name){
    return name.isEmpty() ? QString("None") : name;
}
//  repr of a level: 21.0, 21.5
QString py_level(double level){
    return level == std::floor(level) ? QString::number(level, 'f', 1) : QString::number(level, 'g', 17);
}

void type_text(Host& host, const QString& text){
    QString t = text;
    t.remove('\'');
    t.replace(" ", "%s");
    host.shell({"shell", "input text '" + t + "'"});
}

//  _party_clear_and_type(): the field that has the focus emptied (end, then 40 x delete) and the text typed.  (The search field of the storage keeps
//  the last search: 7 December, 'shadow' was typed after 'age0-7' and the whole collection of 2002 came up.)
void party_clear_and_type(Host& host, const QString& text){
    QStringList keys{"123"};
    for (int i = 0; i < 40; i++){
        keys.append("67");
    }
    host.shell({"shell", "input keyevent " + keys.join(' ')});
    host.sleep(0.4);
    type_text(host, text);
    host.sleep(0.6);
}

//  _bag_to_map() where Python has it in a finally: also when the phone (or the person) throws.
template <typename Fn>
auto with_way_back(Host& host, Fn fn) -> decltype(fn()){
    try{
        return fn();
    }catch (const std::exception&){
        Bag::bag_to_map(host);
        throw;
    }
}

cv::Mat gray_crop(const cv::Mat& img, const double box[4]){
    //  box: (y0, y1, x0, x1) fractions; numpy cuts the end at the edge
    const int h = img.rows;
    const int w = img.cols;
    const int y0 = std::clamp((int)(box[0] * h), 0, h);
    const int y1 = std::clamp((int)(box[1] * h), y0, h);
    const int x0 = std::clamp((int)(box[2] * w), 0, w);
    const int x1 = std::clamp((int)(box[3] * w), x0, w);
    cv::Mat g;
    if (y1 <= y0 || x1 <= x0){
        return g;
    }
    cv::cvtColor(img(cv::Rect(x0, y0, x1 - x0, y1 - y0)), g, cv::COLOR_BGR2GRAY);
    return g;
}

cv::Mat scaled(const cv::Mat& g, double target){
    const double sc = target / g.rows;
    cv::Mat out;
    cv::resize(g, out, cv::Size(), sc, sc, cv::INTER_CUBIC);
    return out;
}

cv::Mat otsu_dark_text(const cv::Mat& g, int border){
    cv::Mat b;
    cv::threshold(g, b, 0, 255, cv::THRESH_BINARY + cv::THRESH_OTSU);
    if ((double)(b.total() - (size_t)cv::countNonZero(b)) / (double)b.total() > 0.5){
        b = 255 - b;
    }
    cv::Mat out;
    cv::copyMakeBorder(b, out, border, border, border, border, cv::BORDER_CONSTANT, cv::Scalar(255));
    return out;
}

std::optional<int> cp_in(const QString& t, bool plain_number_too){
    static const QRegularExpression with_p("[Pp]\\s*(\\d{2,5})", UCP);
    static const QRegularExpression only("^(\\d{2,5})$", UCP);
    QRegularExpressionMatch m = with_p.match(t);
    if (m.hasMatch()){
        return m.captured(1).toInt();
    }
    if (plain_number_too){
        m = only.match(t);
        if (m.hasMatch()){
            return m.captured(1).toInt();
        }
    }
    return std::nullopt;
}

std::optional<int> read_cp_white(Host& host, const cv::Mat& img){
    const int h = img.rows;
    const int w = img.cols;
    const int y0 = (int)(CP_BOX[0] * h);
    const int y1 = std::min((int)(CP_BOX[1] * h), h);
    const int x0 = (int)(CP_BOX[2] * w);
    const int x1 = std::min((int)(CP_BOX[3] * w), w);
    if (y1 <= y0 || x1 <= x0){
        return std::nullopt;
    }
    cv::Mat hsv;
    cv::cvtColor(img(cv::Rect(x0, y0, x1 - x0, y1 - y0)), hsv, cv::COLOR_BGR2HSV);
    cv::Mat mask(hsv.rows, hsv.cols, CV_8U, cv::Scalar(0));
    for (int r = 0; r < hsv.rows; r++){
        const cv::Vec3b* p = hsv.ptr<cv::Vec3b>(r);
        uchar* m = mask.ptr<uchar>(r);
        for (int c = 0; c < hsv.cols; c++){
            m[c] = (p[c][2] > 200 && p[c][1] < 70) ? 1 : 0;
        }
    }
    cv::Mat lab, st, cen;
    const int n = cv::connectedComponentsWithStats(mask, lab, st, cen, 8);
    const int ch = mask.rows;
    const int cw = mask.cols;
    cv::Mat keep(ch, cw, CV_8U, cv::Scalar(0));
    bool any = false;
    for (int i = 1; i < n; i++){
        const int bw = st.at<int>(i, cv::CC_STAT_WIDTH);
        const int bh = st.at<int>(i, cv::CC_STAT_HEIGHT);
        const int area = st.at<int>(i, cv::CC_STAT_AREA);
        if (0.12 * ch < bh && bh < 0.7 * ch && bw < 0.2 * cw && area > 4){       //  (letters; not the arc, not specks)
            keep.setTo(255, lab == i);
            any = true;
        }
    }
    if (!any){
        return std::nullopt;
    }
    const double sc = 100.0 / ch;
    cv::Mat pic;
    cv::resize(255 - keep, pic, cv::Size(), sc, sc, cv::INTER_CUBIC);
    cv::copyMakeBorder(pic, pic, 20, 20, 20, 20, cv::BORDER_CONSTANT, cv::Scalar(255));
    return cp_in(host.tess_line(pic, CP_CHARS), true);
}

//  _bar_row(): (start, end, filled length) of the longest bar on one row of pixels.
std::optional<std::array<int, 3>> bar_row(const cv::Vec3b* row, int n, double k){
    std::vector<bool> fill((size_t)n);
    std::vector<int> cols;
    for (int c = 0; c < n; c++){
        const int h = row[c][0];
        const int s = row[c][1];
        const int v = row[c][2];
        fill[(size_t)c] = s > 60 && v > 150 && (h <= 25 || h >= 160);
        const bool grey = s < 40 && v > 170 && v < 242;
        if (fill[(size_t)c] || grey){
            cols.push_back(c);
        }
    }
    if (cols.size() < 2){
        return std::nullopt;
    }
    std::vector<std::pair<int, int>> runs;
    int start = cols[0];
    int prev = cols[0];
    for (size_t i = 1; i < cols.size(); i++){
        const int c = cols[i];
        if (c - prev > 24 * k){
            runs.emplace_back(start, prev);
            start = c;
        }
        prev = c;
    }
    runs.emplace_back(start, prev);
    size_t best = 0;
    for (size_t i = 1; i < runs.size(); i++){
        if (runs[i].second - runs[i].first > runs[best].second - runs[best].first){
            best = i;
        }
    }
    const int a = runs[best].first;
    const int b = runs[best].second;
    int filled = 0;
    for (int c = a; c <= b; c++){
        if (fill[(size_t)c]){
            filled = c - a + 1;
        }
    }
    return std::array<int, 3>{a, b, filled};
}

QString reads_of(const Nav::Lines& lines, int n){
    return Nav::reads(lines, n);
}

QString plain_name(const QString& text){
    return Bag::plain_name(text);
}

}


//  ---------------------------------------------------------------------
//  The readers
//  ---------------------------------------------------------------------

std::optional<std::pair<int, int>> green_button(const cv::Mat& img, double y0, double y1){
    const int h = img.rows;
    const int w = img.cols;
    const int r0 = (int)(y0 * h);
    const int r1 = std::min((int)(y1 * h), h);
    if (r1 <= r0){
        return std::nullopt;
    }
    cv::Mat hsv;
    cv::cvtColor(img(cv::Rect(0, r0, w, r1 - r0)), hsv, cv::COLOR_BGR2HSV);
    cv::Mat mask(hsv.rows, hsv.cols, CV_8U, cv::Scalar(0));
    for (int r = 0; r < hsv.rows; r++){
        const cv::Vec3b* p = hsv.ptr<cv::Vec3b>(r);
        uchar* m = mask.ptr<uchar>(r);
        for (int c = 0; c < hsv.cols; c++){
            m[c] = (p[c][0] >= 35 && p[c][0] <= 90 && p[c][1] > 70 && p[c][2] > 140) ? 1 : 0;
        }
    }
    cv::Mat lab, st, cen;
    const int n = cv::connectedComponentsWithStats(mask, lab, st, cen, 8);
    bool found = false;
    int best_area = 0;
    std::pair<int, int> best;
    for (int i = 1; i < n; i++){
        const int bw = st.at<int>(i, cv::CC_STAT_WIDTH);
        const int bh = st.at<int>(i, cv::CC_STAT_HEIGHT);
        const int area = st.at<int>(i, cv::CC_STAT_AREA);
        if (bw > 0.25 * w && 0.03 * h < bh && bh < 0.15 * h && area > 0.5 * bw * bh && (!found || area > best_area)){
            found = true;
            best_area = area;
            best = {(int)cen.at<double>(i, 0), (int)(cen.at<double>(i, 1) + y0 * h)};
        }
    }
    if (!found){
        return std::nullopt;
    }
    return best;
}

std::optional<std::vector<int>> bars(const cv::Mat& img){
    const int H = img.rows;
    const int W = img.cols;
    const double k = H / 2208.0;
    const int x0 = (int)(BARS_BOX[0] * W);
    const int y0 = (int)(BARS_BOX[1] * H);
    const int x1 = std::min((int)(BARS_BOX[2] * W), W);
    const int y1 = std::min((int)(BARS_BOX[3] * H), H);
    if (x1 <= x0 || y1 <= y0){
        return std::nullopt;
    }
    cv::Mat hsv;
    cv::cvtColor(img(cv::Rect(x0, y0, x1 - x0, y1 - y0)), hsv, cv::COLOR_BGR2HSV);
    struct Band{
        std::vector<std::array<int, 3>> rows;
        int last = 0;
        int y = 0;
    };
    std::vector<Band> bands;
    int cur = -1;
    const int step = std::max(1, (int)(3 * k));
    for (int r = 0; r < hsv.rows; r += step){
        const std::optional<std::array<int, 3>> got = bar_row(hsv.ptr<cv::Vec3b>(r), hsv.cols, k);
        if (got.has_value() && (*got)[1] - (*got)[0] >= 0.15 * W){
            if (cur >= 0 && r - bands[(size_t)cur].last <= 12 * k){
                bands[(size_t)cur].rows.push_back(*got);
                bands[(size_t)cur].last = r;
            }else{
                Band b;
                b.rows.push_back(*got);
                b.last = r;
                b.y = r;
                bands.push_back(b);
                cur = (int)bands.size() - 1;
            }
        }
    }
    struct Best{
        int y, a, e, f;
    };
    std::vector<Best> best;
    for (const Band& b : bands){                            //  per band: its longest row (the middle of the bar)
        size_t i = 0;
        for (size_t j = 1; j < b.rows.size(); j++){
            if (b.rows[j][1] - b.rows[j][0] > b.rows[i][1] - b.rows[i][0]){
                i = j;
            }
        }
        best.push_back(Best{b.y, b.rows[i][0], b.rows[i][1], b.rows[i][2]});
    }
    for (int i = 0; i + 2 < (int)best.size(); i++){         //  three bars in a row of (nearly) the same length
        const Best* trio = &best[(size_t)i];
        int lo = trio[0].e - trio[0].a;
        int hi = lo;
        int shift = 0;
        for (int t = 0; t < 3; t++){
            lo = std::min(lo, trio[t].e - trio[t].a);
            hi = std::max(hi, trio[t].e - trio[t].a);
            shift = std::max(shift, std::abs(trio[t].a - trio[0].a));
        }
        if (hi - lo <= 0.08 * hi && shift <= 20 * k){
            std::vector<int> out;
            for (int t = 0; t < 3; t++){
                out.push_back(Collection::bar_value(trio[t].f, trio[t].e - trio[t].a + 1).value_or(0));
            }
            return out;
        }
    }
    return std::nullopt;
}

std::optional<int> read_cp(Host& host, const cv::Mat& img){
    const cv::Mat g0 = gray_crop(img, CP_TEXT);
    if (!g0.empty()){
        const cv::Mat g = scaled(g0, 110);
        cv::Mat th;
        cv::morphologyEx(g, th, cv::MORPH_TOPHAT, cv::getStructuringElement(cv::MORPH_RECT, cv::Size(41, 41)));
        cv::Mat b;
        cv::threshold(th, b, 0, 255, cv::THRESH_BINARY + cv::THRESH_OTSU);
        cv::Mat pic;
        cv::copyMakeBorder(255 - b, pic, 20, 20, 20, 20, cv::BORDER_CONSTANT, cv::Scalar(255));
        const std::optional<int> cp = cp_in(host.tess_line(pic, CP_CHARS), false);
        if (cp.has_value()){
            return cp;
        }
    }
    return read_cp_white(host, img);
}

QString read_name(Host& host, const cv::Mat& img){
    const cv::Mat g = gray_crop(img, NAME_BOX);
    if (g.empty()){
        return QString();
    }
    const QString t = host.tess_line(otsu_dark_text(scaled(g, 90), 15), NAME_CHARS);
    QStringList words = Py::py_split(t);
    auto bit = [](const QString& w){                        //  w.strip(".'-")
        int a = 0;
        int b = (int)w.size();
        static const QString chars = ".'-";
        while (a < b && chars.contains(w[a])){
            a++;
        }
        while (b > a && chars.contains(w[b - 1])){
            b--;
        }
        return b - a;
    };
    while (!words.isEmpty() && bit(words.last()) < 2){      //  (the pencil and the gender sign: 'Eevee .')
        words.removeLast();
    }
    QString out = words.join(' ');
    static const QString strip = " .-";
    int a = 0;
    int b = (int)out.size();
    while (a < b && strip.contains(out[a])){
        a++;
    }
    while (b > a && strip.contains(out[b - 1])){
        b--;
    }
    return out.mid(a, b - a);
}

std::optional<int> read_hp(Host& host, const cv::Mat& img){
    const cv::Mat g = gray_crop(img, HP_BOX);
    if (g.empty()){
        return std::nullopt;
    }
    static const QRegularExpression slash("(\\d{1,4})\\s*/\\s*(\\d{1,4})", UCP);
    const QRegularExpressionMatch m = slash.match(host.tess_line(otsu_dark_text(scaled(g, 70), 15), HP_CHARS));
    if (m.hasMatch()){
        return m.captured(2).toInt();
    }
    return std::nullopt;
}

namespace{

struct MonRead{
    QString name;
    QString sid;
    std::optional<int> cp;
};

//  _read_mon(): (name, species id, CP) of the Pokémon on its page.
MonRead read_mon(Host& host, const cv::Mat& img, const Nav::Lines& lines){
    const double k = img.rows / 2208.0;
    MonRead out;
    static const QRegularExpression cp_re("[CE]{0,2}\\s*P\\s*(\\d{2,5})\\b", UCP);
    for (const Nav::Line& l : lines){
        if (l.y < 700 * k){
            const QRegularExpressionMatch m = cp_re.match(QString(l.text).replace('O', '0'));
            if (m.hasMatch()){
                out.cp = m.captured(1).toInt();
                break;
            }
        }
    }
    static const QRegularExpression skip("\\d|/|HP|WEIGHT|HEIGHT|STARDUST|CANDY|ATTACK|DEFENSE", UCP);
    static const QRegularExpression junk("[^\\w .'\\-:()]+", UCP);
    static const QRegularExpression tail("\\s+[^\\w(]{0,2}$", UCP);
    Nav::Lines sorted = lines;
    std::stable_sort(sorted.begin(), sorted.end(), [](const Nav::Line& a, const Nav::Line& b){ return a.y < b.y; });
    for (const Nav::Line& l : sorted){
        if (l.y < 500 * k || l.y > 1500 * k || skip.match(l.text).hasMatch()){
            continue;
        }
        const QString found = Collection::find_species(py_title(l.text), host.table());
        if (!found.isEmpty()){
            //  (without the bits OCR makes of the pencil and the gender sign: 'Latios ~', 24 November)
            QString first = QString(l.text).replace(junk, " ").split("  ")[0];
            static const QString strip = " .-";
            int a = 0;
            int b = (int)first.size();
            while (a < b && strip.contains(first[a])){
                a++;
            }
            while (b > a && strip.contains(first[b - 1])){
                b--;
            }
            QString name = py_title(first.mid(a, b - a));
            if (name.isEmpty()){
                name = py_title(l.text);
            }
            name.replace(tail, "");
            out.name = py_strip(name);
            out.sid = found;
            break;
        }
    }
    return out;
}

}

Page read_page(Host& host, const cv::Mat& img, const Nav::Lines& lines){
    const double k = img.rows / 2208.0;
    const MonRead mon = read_mon(host, img, lines);
    Page page;
    page.name = mon.name;
    std::optional<int> cp = mon.cp;
    std::optional<int> hp;
    static const QRegularExpression hp_re("(\\d{1,4})\\s*/\\s*(\\d{1,4})\\s*HP", UCP);
    for (const Nav::Line& l : lines){
        const QRegularExpressionMatch m = hp_re.match(QString(l.text).replace('O', '0'));
        if (m.hasMatch() && !hp.has_value()){
            hp = m.captured(2).toInt();
        }
        QStringList found;
        for (const char* w : TYPE_WORDS){
            const QRegularExpression word("\\b" + QString::fromLatin1(w) + "\\b", UCP);
            if (word.match(l.text).hasMatch()){
                found.append(QString::fromLatin1(w));
            }
        }
        const QString stripped = py_strip(l.text);
        bool is_type = false;
        for (const char* w : TYPE_WORDS){
            if (stripped == QString::fromLatin1(w)){
                is_type = true;
            }
        }
        if ((!found.isEmpty() && l.text.contains('/')) || (!found.isEmpty() && found.size() == 1 && is_type)){
            if (700 * k < l.y && l.y < 1700 * k && !page.types.has_value()){
                QStringList t;
                for (int i = 0; i < found.size() && i < 2; i++){
                    t.append(found[i].toLower());
                }
                page.types = t;
            }
        }
    }
    const std::optional<int> cp2 = read_cp(host, img);
    page.cp = (cp2.has_value() && *cp2 != 0) ? cp2 : cp;
    const std::optional<int> hp2 = read_hp(host, img);
    page.hp = (hp2.has_value() && *hp2 != 0) ? hp2 : hp;
    const QString own = read_name(host, img);
    if (!own.isEmpty() && (page.name.isEmpty() || !Collection::find_species(py_title(own), host.table()).isEmpty())){
        page.name = py_title(own);                          //  (the name read on its own is the better one)
    }
    if (page.name.isEmpty()){
        static const QRegularExpression nick("^[A-Z0-9 .'\\-]{2,14}$", UCP);
        Nav::Lines sorted = lines;
        std::stable_sort(sorted.begin(), sorted.end(), [](const Nav::Line& a, const Nav::Line& b){ return a.y < b.y; });
        for (const Nav::Line& l : sorted){                  //  (a nickname: the line above the HP bar)
            const QString t = py_strip(l.text);
            if (600 * k < l.y && l.y < 1300 * k && nick.match(t).hasMatch() && !l.text.contains("HP")){
                page.name = py_title(t);
                break;
            }
        }
    }
    return page;
}


//  ---------------------------------------------------------------------
//  The storage
//  ---------------------------------------------------------------------

std::optional<std::pair<cv::Mat, Nav::Lines>> open_storage(Host& host, const QString& tab){
    host.tap(Bag::MENU_BTN.x, Bag::MENU_BTN.y);
    std::optional<std::vector<std::pair<int, int>>> spots;
    for (int step = 0; step < 8; step++){
        cv::Mat shot = Flow::settled(host, 2.2);
        const Nav::Lines lines = host.ocr_lines(shot, 60, 2150);
        const std::vector<Word> ws = words_of(lines);
        const double k = shot.rows / 2208.0;
        //  {word: place} of the tab names at the top (a word read twice keeps its first place in the order and its last place)
        std::vector<std::pair<QString, std::pair<int, int>>> tabs;
        for (const Word& w : ws){
            if (w.y < 420 * k && (like(w.w, "TAGS") || like(w.w, "POKEMON") || like(w.w, "EGGS"))){
                bool seen = false;
                for (auto& t : tabs){
                    if (t.first == w.w){
                        t.second = {w.x, w.y};
                        seen = true;
                    }
                }
                if (!seen){
                    tabs.emplace_back(w.w, std::make_pair(w.x, w.y));
                }
            }
        }
        bool storage = false;
        for (const auto& t : tabs){
            if (like(t.first, "EGGS") || like(t.first, "TAGS")){
                storage = true;
            }
        }
        if (storage){
            std::optional<std::pair<int, int>> want;
            for (const auto& t : tabs){
                if (like(t.first, tab)){
                    want = t.second;
                    break;
                }
            }
            if (!want.has_value()){
                host.log(QString("storage: the tab %1 is not read (%2)").arg(tab, reads_of(lines, 80)));
                return std::nullopt;
            }
            tap_at(host, *want);
            shot = Flow::settled(host, 1.8);
            return std::make_pair(shot, host.ocr_lines(shot, 60, 2150));
        }
        if (host.on_map(shot)){
            host.tap(Bag::MENU_BTN.x, Bag::MENU_BTN.y);
            continue;
        }
        if (Catch::screen_kind(host, shot, lines) == "menu"){
            if (!spots.has_value()){
                std::vector<std::pair<int, int>> found;
                for (const Word& w : ws){
                    if (like(w.w, "POKEMON", 0.75) && 1250 * k < w.y && w.y < 1700 * k && w.x < shot.cols / 2){
                        found.emplace_back(w.x, w.y);
                    }
                }
                std::stable_sort(found.begin(), found.end(), [](const std::pair<int, int>& a, const std::pair<int, int>& b){ return a.first < b.first; });
                if (found.empty()){
                    break;
                }
                spots = std::vector<std::pair<int, int>>{{found[0].first, found[0].second + (int)(Bag::ITEMS_ICON_DY * k)}, found[0]};
            }
            if (spots->empty()){
                break;
            }
            tap_at(host, spots->front());
            spots->erase(spots->begin());
        }else{
            host.back();
        }
    }
    host.log("storage: the Pokémon storage did not open");
    return std::nullopt;
}

namespace{
StorageLook storage_steps(Host& host, const QString& search){
    StorageLook out;
    host.tap(Bag::MENU_BTN.x, Bag::MENU_BTN.y);
    std::optional<std::vector<std::pair<int, int>>> spots;
    for (int step = 0; step < 7; step++){
        const cv::Mat shot = Flow::settled(host, 2.5);
        const Nav::Lines lines = host.ocr_lines(shot, 100, 2150);
        const std::vector<Word> ws = words_of(lines);
        const double k = shot.rows / 2208.0;
        const std::optional<Storage::Places> places = Storage::places(lines, shot.rows);
        bool top_pokemon = false;
        bool top_items = false;
        for (const Word& w : ws){
            if (like(w.w, "POKEMON") && w.y < 450 * k){
                top_pokemon = true;
            }
            if (like(w.w, "ITEMS") && w.y < 450 * k){
                top_items = true;
            }
        }
        host.log(QString("storage: step %1: %2").arg(step).arg(reads_of(lines, 90)));
        if ((places.has_value() || top_pokemon) && !top_items){
            if (places.has_value()){
                out.used = places->used;
                out.max = places->max;
            }
            host.save_picture("g_storage.png", shot);
            std::optional<std::pair<int, int>> field;
            for (const Word& w : ws){
                if (like(w.w, "SEARCH") && w.y < 700 * k){
                    field = std::make_pair(w.x, w.y);
                    break;
                }
            }
            const std::pair<int, int> at = field.value_or(std::make_pair(shot.cols / 2, (int)(STORAGE_SEARCH_Y * shot.rows)));
            host.log(QString("storage: the Pokémon storage is open (%1) - searching at (%2, %3)")
                .arg(places.has_value() ? QString("%1/%2").arg(places->used).arg(places->max) : QString("count not read")).arg(at.first).arg(at.second));
            tap_at(host, at);
            host.sleep(1.5);
            party_clear_and_type(host, search);
            host.sleep(0.8);
            host.shell({"shell", "input", "keyevent", "66"});
            const cv::Mat res = Flow::settled(host, 2.5);
            host.save_picture("g_storage_result.png", res);
            const Nav::Lines res_lines = host.ocr_lines(res, 100, 2150);
            host.log(QString("storage: searched '%1' - what came up is in debug/g_storage_result.png (%2)")
                .arg(search, reads_of(res_lines, 120)));
            out.ok = true;
            out.shot = res;
            out.lines = res_lines;
            return out;
        }
        if (host.on_map(shot)){
            host.tap(Bag::MENU_BTN.x, Bag::MENU_BTN.y);
            continue;
        }
        if (Catch::screen_kind(host, shot, lines) == "menu"){
            if (!spots.has_value()){
                std::vector<std::pair<int, int>> found;
                for (const Word& w : ws){
                    if (like(w.w, "POKEMON", 0.75) && 1250 * k < w.y && w.y < 1700 * k && w.x < shot.cols / 2){
                        found.emplace_back(w.x, w.y);
                    }
                }
                std::stable_sort(found.begin(), found.end(), [](const std::pair<int, int>& a, const std::pair<int, int>& b){ return a.first < b.first; });
                if (found.empty()){
                    out.why = "POKEMON is not in the main menu";
                    break;
                }
                spots = std::vector<std::pair<int, int>>{{found[0].first, found[0].second + (int)(Bag::ITEMS_ICON_DY * k)}, found[0]};
            }
            if (spots->empty()){
                out.why = "the storage did not open";
                break;
            }
            tap_at(host, spots->front());
            spots->erase(spots->begin());
        }else{
            host.back();
        }
    }
    if (out.why.isEmpty()){
        out.why = "the storage was not reached";
    }
    return out;
}
}

StorageLook storage_look(Host& host, const QString& search){
    //  (_bag_to_map() in a finally, and the count of the places after it.)
    const StorageLook out = with_way_back(host, [&]{ return storage_steps(host, search); });
    Bag::bag_to_map(host);
    if (out.used.has_value()){
        host.log(QString("storage: %1 of %2 places used").arg(*out.used).arg(out.max.value_or(0)));
    }
    return out;
}

std::vector<std::pair<QString, int>> new_shinies(const std::vector<std::pair<QString, int>>& found, QJsonObject& seen, double now, int keep_days){
    QJsonObject kept;
    for (auto it = seen.begin(); it != seen.end(); ++it){
        if (now - it.value().toDouble() < keep_days * 86400.0){
            kept[it.key()] = it.value();
        }
    }
    std::vector<std::pair<QString, int>> fresh;
    for (const std::pair<QString, int>& f : found){
        const QString key = f.first + "|" + QString::number(f.second);
        if (!kept.contains(key)){
            kept[key] = now;
            fresh.push_back(f);
        }
    }
    seen = kept;
    return fresh;
}

std::vector<Collection::League> read_leagues(Host& host){
    const Flow::Info info = Flow::open_menu(host, false, false, true);
    if (info.leagues.empty()){
        host.log("leagues: not read - " + (info.why.isEmpty() ? QString("unknown") : info.why));
        return {};
    }
    const QJsonArray formats = host.formats();
    std::vector<Collection::League> leagues;
    QStringList said;
    for (const std::pair<QString, int>& lg : info.leagues){
        const std::pair<QString, int> f = Collection::match_format(lg.first, lg.second, formats);
        leagues.push_back(Collection::League{lg.first, lg.second, f.first});
        said.append(QString("%1 = PvPoke %2 %3").arg(lg.first, f.first).arg(lg.second));
    }
    QJsonObject c = host.load_collection();
    c["game"] = host.game();
    c["leagues"] = Collection::leagues_json(leagues);
    c["leagues_read"] = host.now_text();
    host.save_collection(c);
    host.log("leagues: " + said.join("; "));
    return leagues;
}

namespace{

//  _all_tag_text(): the text of every tag on the TAGS tab (the cards are scrolled through, up to five times, and back).
QString all_tag_text(Host& host, cv::Mat shot, const Nav::Lines& lines){
    QStringList texts;
    for (const Nav::Line& l : lines){
        texts.append(l.text);
    }
    std::set<QString> seen;
    int i = 0;
    int h = shot.rows;
    int w = shot.cols;
    for (i = 0; i < 5; i++){
        h = shot.rows;
        w = shot.cols;
        host.swipe(w / 2, (int)(h * 0.75), w / 2, (int)(h * 0.35), 350);
        host.sleep(1.0);
        shot = host.screenshot();
        QStringList fresh;
        for (const Nav::Line& l : host.ocr_lines(shot, 60, 2150)){
            fresh.append(l.text);
        }
        bool all_seen = true;
        for (const QString& t : fresh){
            if (!seen.count(t)){
                all_seen = false;
            }
        }
        if (all_seen){
            break;
        }
        for (const QString& t : fresh){
            seen.insert(t);
        }
        texts += fresh;
    }
    if (i == 5){
        i = 4;                                              //  (Python's loop variable stays at its last value)
    }
    for (int j = 0; j < i + 1; j++){
        host.swipe(w / 2, (int)(h * 0.35), w / 2, (int)(h * 0.80), 300);
        host.sleep(0.6);
    }
    return texts.join(" | ");
}

bool any_text(const Nav::Lines& lines, std::initializer_list<const char*> parts){
    for (const Nav::Line& l : lines){
        for (const char* p : parts){
            if (l.text.contains(QString::fromUtf8(p))){
                return true;
            }
        }
    }
    return false;
}

std::optional<std::pair<int, int>> done_spot(const Nav::Lines& lines){
    for (const Nav::Line& l : lines){
        if (QString(l.text).remove(' ').contains("DONE")){
            return std::make_pair(l.x, l.y);
        }
    }
    return std::nullopt;
}

}

QStringList make_league_tags(Host& host, const std::vector<Collection::League>& leagues){
    if (leagues.empty()){
        return {};
    }
    const std::optional<std::pair<cv::Mat, Nav::Lines>> got = open_storage(host, "TAGS");
    if (!got.has_value()){
        Bag::bag_to_map(host);
        return {};
    }
    QStringList made;
    with_way_back(host, [&](){
        cv::Mat shot = got->first;
        const QString have = all_tag_text(host, shot, got->second);
        shot = host.screenshot();
        for (size_t i = 0; i < leagues.size(); i++){
            const Collection::League& lg = leagues[i];
            const QString name = Collection::tag_name(lg.title, 60);
            if (plain_name(have).contains(plain_name(name))){
                host.log("tags: '" + name + "' is there already");
                made.append(name);
                continue;
            }
            const QString names[2] = {name, Collection::tag_name(lg.title, 24)};
            for (int attempt = 0; attempt < 2; attempt++){
                const QString& nm = names[attempt];
                tap_at(host, xy(shot, TAG_PLUS[0], TAG_PLUS[1]));
                cv::Mat form = Flow::settled(host, 1.6);
                Nav::Lines fl = host.ocr_lines(form, 60, 2150);
                if (!any_text(fl, {"CREATE TAG", "TAG NAME"})){
                    host.save_picture("g_tag_create.png", form);
                    host.log(QString("tags: CREATE TAG did not open (%1) - see debug/g_tag_create.png").arg(reads_of(fl, 80)));
                    Bag::bag_to_map(host);
                    return;
                }
                std::pair<int, int> field = xy(form, 0.35, 0.255);
                for (const Nav::Line& l : fl){
                    if (l.text.contains("TAG NAME") || l.text.contains("ENTER")){
                        field = {l.x, l.y};
                        break;
                    }
                }
                host.tap(field.first + 120, field.second);
                host.sleep(0.8);
                type_text(host, nm);
                host.sleep(0.6);
                host.shell({"shell", "input", "keyevent", "66"});
                host.sleep(0.6);
                tap_at(host, xy(form, TAG_COLOURS[i % 4][0], TAG_COLOURS[i % 4][1]));
                host.sleep(0.4);
                form = Flow::settled(host, 1.0);
                fl = host.ocr_lines(form, 60, 2150);
                std::optional<std::pair<int, int>> done = done_spot(fl);
                if (!done.has_value()){
                    done = green_button(form);
                }
                if (!done.has_value()){
                    host.save_picture("g_tag_form.png", form);
                    host.log("tags: DONE is not read (debug/g_tag_form.png)");
                    host.back();
                    Bag::bag_to_map(host);
                    return;
                }
                tap_at(host, *done);
                const cv::Mat after = Flow::settled(host, 1.6);
                const Nav::Lines al = host.ocr_lines(after, 60, 2150);
                if (any_text(al, {"CREATE TAG"})){                 //  not taken (a name too long?)
                    host.save_picture(QString("g_tag_refused%1.png").arg(attempt), after);
                    host.log(QString("tags: the game did not take the name '%1' (%2)").arg(nm, reads_of(al, 80)));
                    host.back();
                    host.sleep(1.2);
                    continue;
                }
                host.log("tags: made the tag '" + nm + "' for " + lg.title);
                made.append(nm);
                shot = after;
                break;
            }
        }
        QJsonObject c = host.load_collection();
        QJsonObject tags;
        for (size_t i = 0; i < leagues.size() && i < (size_t)made.size(); i++){
            tags[leagues[i].title] = made[(qsizetype)i];
        }
        c["tags"] = tags;
        host.save_collection(c);
        Bag::bag_to_map(host);
    });
    return made;
}


//  ---------------------------------------------------------------------
//  The scan
//  ---------------------------------------------------------------------

namespace{

bool appraise_here(Host& host, cv::Mat page){
    if (page.empty()){
        page = host.screenshot();
    }
    tap_at(host, xy(page, MENU_RB[0], MENU_RB[1]));
    const cv::Mat menu = Flow::settled(host, 1.5);
    const Nav::Lines ml = host.ocr_lines(menu, 60, 2150);
    std::optional<std::pair<int, int>> spot;
    for (const Word& w : words_of(ml)){
        if (like(w.w, "APPRAISE")){
            spot = {w.x, w.y};
            break;
        }
    }
    if (!spot.has_value()){
        host.save_picture("g_scan_menu.png", menu);
        host.log(QString("scan: APPRAISE is not in the menu (%1) - see debug/g_scan_menu.png").arg(reads_of(ml, 80)));
        return false;
    }
    tap_at(host, *spot);
    cv::Mat img;
    for (int i = 0; i < 6; i++){                            //  the leader talks first: tap until the bars are there
        host.sleep(1.2);
        img = host.screenshot();
        if (bars(img).has_value()){
            return true;
        }
        tap_at(host, xy(img, 0.5, 0.80));
    }
    host.save_picture("g_scan_appraise.png", img);
    host.log("scan: the appraisal bars did not come (debug/g_scan_appraise.png)");
    return false;
}

void search_for(Host& host, const Nav::Lines& lines, const cv::Mat& shot, const QString& text){
    std::pair<int, int> field = xy(shot, 0.5, 0.275);
    for (const Word& w : words_of(lines)){
        if (like(w.w, "SEARCH")){
            field = {w.x, w.y};
            break;
        }
    }
    tap_at(host, field);
    host.sleep(1.2);
    party_clear_and_type(host, text);
    host.shell({"shell", "input", "keyevent", "66"});
}

bool open_first_and_appraise(Host& host, const QString& search){
    const std::optional<std::pair<cv::Mat, Nav::Lines>> got = open_storage(host, "POKEMON");
    if (!got.has_value()){
        return false;
    }
    cv::Mat shot = got->first;
    Nav::Lines lines = got->second;
    if (!search.isEmpty()){
        search_for(host, lines, shot, search);
        shot = Flow::settled(host, 2.0);
        lines = host.ocr_lines(shot, 60, 2150);
    }
    const double k = shot.rows / 2208.0;
    static const QRegularExpression cp_word("^C?P?\\d{2,5}$", UCP);
    std::vector<std::pair<int, int>> cps;                   //  (y, x)
    for (const Word& w : words_of(lines)){
        if (cp_word.match(w.w).hasMatch() && 400 * k < w.y && w.y < 900 * k){
            cps.emplace_back(w.y, w.x);
        }
    }
    std::sort(cps.begin(), cps.end());
    const std::pair<int, int> spot = cps.empty() ? xy(shot, FIRST_TILE[0], FIRST_TILE[1])
                                                 : std::make_pair(cps[0].second, (int)(cps[0].first + 170 * k));
    tap_at(host, spot);
    const cv::Mat page = Flow::settled(host, 2.0);
    host.save_picture("g_scan_page.png", page);
    return appraise_here(host, page);
}

struct Scanned{
    QString name;
    QString species;
    int cp = 0;
    std::vector<int> ivs;
    double level = 0;
    std::optional<int> hp;
    QString how;
};

std::optional<Scanned> scan_one(Host& host, const cv::Mat& img, const Nav::Lines& lines, QString& why){
    const Page page = read_page(host, img, lines);
    const std::optional<std::vector<int>> ivs = bars(img);
    if (!ivs.has_value() || !page.cp.has_value() || *page.cp == 0){
        why = QString("name %1 CP %2 bars %3").arg(py_name(page.name), py_opt(page.cp), py_list(ivs));
        return std::nullopt;
    }
    const int iv[3] = {(*ivs)[0], (*ivs)[1], (*ivs)[2]};
    const Collection::Identified id = Collection::identify(*page.cp, iv, page.hp, page.types, page.name, host.table());
    if (id.sid.isEmpty()){
        why = QString("%1 CP %2 HP %3 %4: %5").arg(py_name(page.name), QString::number(*page.cp), py_opt(page.hp), py_list(ivs), id.how);
        return std::nullopt;
    }
    Scanned s;
    s.name = page.name.isEmpty() ? host.table().get(id.sid)->name : page.name;
    s.species = id.sid;
    s.cp = *page.cp;
    s.ivs = *ivs;
    s.level = id.level.value_or(0);
    s.hp = page.hp;
    s.how = id.how;
    why.clear();
    return s;
}

QJsonObject scanned_json(const Scanned& s){
    QJsonObject o;
    o["name"] = s.name;
    o["species"] = s.species;
    o["cp"] = s.cp;
    o["ivs"] = QJsonArray{s.ivs[0], s.ivs[1], s.ivs[2]};
    o["level"] = s.level;
    o["hp"] = s.hp.has_value() ? QJsonValue(*s.hp) : QJsonValue();
    o["how"] = s.how;
    return o;
}

//  An ordered dict of the Pokémon by id.
struct Mons{
    std::vector<QString> order;
    QHash<QString, QJsonObject> by;
    void set(const QString& id, const QJsonObject& m){
        if (!by.contains(id)){
            order.push_back(id);
        }
        by.insert(id, m);
    }
    QJsonArray list() const{
        QJsonArray out;
        for (const QString& id : order){
            out.append(by.value(id));
        }
        return out;
    }
};

}

int scan_collection(Host& host, std::optional<int> limit, const QString& search, const Stop& stop, const QString& flag){
    const QString game = host.game();
    QJsonObject c = host.load_collection();
    c["game"] = game;
    Mons old;
    for (const QJsonValue& v : c.value("mons").toArray()){
        const QJsonObject m = v.toObject();
        old.set(m.value("id").toString(), m);
    }
    Mons seen;
    std::map<QString, int> dup;
    std::set<QString> flagged;
    int n = 0;
    int tried = 0;
    int same = 0;
    int reopen = 0;
    std::optional<QString> last;
    const double t0 = host.wall();
    if (!open_first_and_appraise(host, flag.isEmpty() ? search : flag)){
        Bag::bag_to_map(host);
        return 0;
    }
    auto finish = [&](){
        if (!flag.isEmpty()){
            Mons marked;
            for (const QString& id : old.order){
                QJsonObject m = old.by.value(id);
                m[flag] = flagged.count(id) > 0;
                if (flagged.count(id)){
                    m.remove("gone");                       //  (it was read again: it is there)
                }
                marked.set(id, m);
            }
            c["mons"] = marked.list();
            host.log(QString("scan: %1 Pokémon are %2").arg(flagged.size()).arg(flag));
        }else{
            if (limit.has_value() || !search.isEmpty()){
                Mons both = old;
                for (const QString& id : seen.order){
                    both.set(id, seen.by.value(id));
                }
                c["mons"] = both.list();
            }else{
                c["mons"] = seen.order.empty() ? old.list() : seen.list();
            }
            c["scanned"] = host.now_text();
        }
        host.save_collection(c);
        host.log(QString("scan: %1 Pokémon read in %2 min (%3 in the collection of %4)")
            .arg(n).arg(Py::fixed((host.wall() - t0) / 60, 0)).arg(c.value("mons").toArray().size()).arg(game));
        Bag::bag_to_map(host);
    };
    try{
        while ((!limit.has_value() || tried < *limit) && !(stop && stop())){
            tried++;                                        //  (the limit counts the Pokémon looked at, read or not)
            cv::Mat img = host.quick_screenshot();
            Nav::Lines lines = host.ocr_lines(img, 60, 2150);
            QString why;
            std::optional<Scanned> mon = scan_one(host, img, lines, why);
            if (!mon.has_value() || mon->how != "name"){
                const cv::Mat sharp = host.screenshot();    //  (once more on a sharp screenshot)
                const Nav::Lines sl = host.ocr_lines(sharp, 60, 2150);
                QString why2;
                const std::optional<Scanned> mon2 = scan_one(host, sharp, sl, why2);
                if (mon2.has_value() && (!mon.has_value() || mon2->how == "name")){
                    mon = mon2;
                    why = why2;
                    img = sharp;
                }else if (!mon.has_value() && !bars(sharp).has_value()){
                    //  the appraisal closed: open it again, then this Pokémon once more
                    reopen++;
                    if (reopen > 3){
                        host.save_picture("g_scan_lost.png", sharp);
                        host.log("scan: the appraisal does not open again - stopped (debug/g_scan_lost.png)");
                        break;
                    }
                    host.log("scan: the appraisal closed - opening it again");
                    if (!appraise_here(host, sharp)){
                        host.log("scan: the appraisal did not open again - stopped");
                        break;
                    }
                    tried--;
                    continue;
                }
            }
            reopen = 0;
            if (!mon.has_value() && why.contains("CP None")){
                host.save_picture("g_scan_nocp.png", img);      //  (to see why the CP was not read)
            }
            const QString key = mon.has_value()
                ? QString("%1|%2|%3,%4,%5").arg(mon->species).arg(mon->cp).arg(mon->ivs[0]).arg(mon->ivs[1]).arg(mon->ivs[2])
                : "?|" + why;
            if (last.has_value() && key == *last && !mon.has_value()){     //  (a Pokémon not read ends the list only after many)
                same++;
                if (same >= 8){
                    host.log(QString("scan: the same unread page after %1 swipes - stopped").arg(same));
                    break;
                }
            }else if (last.has_value() && key == *last){
                same++;
                if (same >= SCAN_SAME){
                    host.log(QString("scan: the same Pokémon after %1 swipes - the end of the list").arg(same));
                    break;
                }
            }else{
                same = 0;
                last = key;
                if (mon.has_value()){
                    const QString base_id = QString("%1-%2-%3-%4-%5").arg(mon->species).arg(mon->cp).arg(mon->ivs[0]).arg(mon->ivs[1]).arg(mon->ivs[2]);
                    const int count = ++dup[base_id];
                    const QString mid = base_id + (count > 1 ? QString("#%1").arg(count) : QString());     //  (two that are the same)
                    if (!flag.isEmpty()){
                        flagged.insert(mid);
                    }else{
                        const QJsonObject prev = old.by.value(mid);
                        QJsonObject entry;
                        for (const char* kept : {"shadow", "lucky", "purified", "moves", "candy", "xl"}){
                            if (prev.contains(kept)){
                                entry[kept] = prev.value(kept);
                            }
                        }
                        entry["id"] = mid;
                        const QJsonObject read = scanned_json(*mon);
                        for (auto it = read.begin(); it != read.end(); ++it){
                            entry[it.key()] = it.value();
                        }
                        entry["scanned"] = host.now_text();
                        seen.set(mid, entry);
                    }
                    n++;
                    if (n <= 3 || n % 25 == 0){
                        host.log(QString("scan: %1: %2 CP %3 IVs %4/%5/%6 level %7 (%8)").arg(n).arg(mon->species).arg(mon->cp)
                            .arg(mon->ivs[0]).arg(mon->ivs[1]).arg(mon->ivs[2]).arg(py_level(mon->level), mon->how));
                    }
                }else{
                    host.save_picture(QString("g_scan_unread%1.png").arg(tried % 5), img);
                    host.log(QString("scan: not read (%1; debug/g_scan_unread%2.png)").arg(why).arg(tried % 5));
                }
                if (n != 0 && n % SCAN_EVERY_SAVE == 0 && flag.isEmpty()){
                    Mons both = old;
                    for (const QString& id : seen.order){
                        both.set(id, seen.by.value(id));
                    }
                    c["mons"] = both.list();
                    host.save_collection(c);
                }
            }
            if (limit.has_value() && tried >= *limit){
                break;                                      //  (no swipe past the last one)
            }
            const std::pair<int, int> a = xy(img, SCAN_SWIPE[0], SCAN_SWIPE[1]);
            const std::pair<int, int> b = xy(img, SCAN_SWIPE[2], SCAN_SWIPE[3]);
            host.swipe(a.first, a.second, b.first, b.second, 220);
            host.sleep(0.9);
        }
    }catch (const std::exception&){
        finish();
        throw;
    }
    finish();
    return n;
}


//  ---------------------------------------------------------------------
//  The teams on the phone
//  ---------------------------------------------------------------------

std::optional<long long> number_above(const Nav::Lines& lines, const QString& word, double k, const QString& exclude){
    static const QRegularExpression number("^\\d[\\d.,]*$", UCP);
    static const QRegularExpression marks("[.,]");
    for (const Nav::Line& l : lines){
        for (size_t i = 0; i < l.words.size(); i++){
            const Nav::Word& label = l.words[i];
            if (!label.text.contains(word)){
                continue;
            }
            if (!exclude.isEmpty() && (label.text.contains(exclude) || (i + 1 < l.words.size() && l.words[i + 1].text.contains(exclude)
                && l.words[i + 1].x - label.x < 200 * k))){
                continue;                                   //  (CANDY of CANDY XL)
            }
            std::optional<std::pair<int, QString>> best;
            for (const Word& w : words_of(lines)){
                const int dx = std::abs(w.x - label.x);
                if (0 < label.y - w.y && label.y - w.y < 130 * k && dx < 260 * k && number.match(w.w).hasMatch()
                    && (!best.has_value() || dx < best->first)){
                    best = {dx, w.w};
                }
            }
            if (best.has_value()){
                return best->second.remove(marks).toLongLong();
            }
        }
    }
    return std::nullopt;
}

PageNumbers page_numbers(const Nav::Lines& lines, int w, double k){
    static const QRegularExpression number("^\\D?(\\d[\\d.,]*)$", UCP);            //  (the sign in front of a number can be read as a letter: "S50")
    static const QRegularExpression marks("[.,]");
    const std::vector<Word> words = words_of(lines);
    //  (the picture in front of a number can be read as a digit, "1 123.456": the longest one, of two as long the one on the right)
    const auto at = [&](double x0, double x1, int y) -> std::optional<long long>{
        QString best;
        int best_x = 0;
        for (const Word& word : words){
            const QRegularExpressionMatch m = number.match(word.w);
            if (m.hasMatch() && word.x >= x0 * w && word.x <= x1 * w && std::abs(word.y - y) < 30 * k){
                const QString digits = QString(m.captured(1)).remove(marks);
                if (digits.size() > best.size() || (digits.size() == best.size() && word.x > best_x)){
                    best = digits;
                    best_x = word.x;
                }
            }
        }
        return best.isEmpty() ? std::nullopt : std::optional<long long>(best.toLongLong());
    };
    for (const Word& middle : words){
        //  (the row of POWER UP has its numbers at 0.58 and 0.72, and the one of the weight and the height has none in the middle)
        const std::optional<long long> candy = at(0.45, 0.57, middle.y);
        const std::optional<long long> stardust = at(0.18, 0.42, middle.y);
        const std::optional<long long> xl = at(0.62, 0.82, middle.y);
        if (candy.has_value() && stardust.has_value() && xl.has_value()){
            return PageNumbers{stardust, candy, xl};
        }
    }
    //  Not the whole row: what stands over a label.  A CANDY on the right is that of CANDY XL, also when its XL was not read.
    const auto candy_labels = [&](bool right){
        Nav::Lines out = lines;
        for (Nav::Line& line : out){
            std::erase_if(line.words, [&](const Nav::Word& word){ return word.text.contains("CANDY") && (word.x > 0.60 * w) != right; });
        }
        return out;
    };
    const std::optional<long long> xl = number_above(lines, "XL", k);
    return PageNumbers{number_above(lines, "STARDUST", k), number_above(candy_labels(false), "CANDY", k, "XL"),
        xl.has_value() ? xl : number_above(candy_labels(true), "CANDY", k)};
}

QString move_of_line(const QString& text, const Collection::Species* row){
    static const QRegularExpression not_letter("[^\\p{L}]");
    if (text.contains("BONUS")){
        return QString();
    }
    const auto known = [&](const QString& move){
        return !move.isEmpty() && (move == "FRUSTRATION" || move == "RETURN" || (row != nullptr && (row->fast.contains(move) || row->charged.contains(move))));
    };
    const QString whole = Battle::find_move(text);
    if (known(whole)){
        return whole;
    }
    QStringList words;
    for (const QString& w : text.split(' ', Qt::SkipEmptyParts)){
        if (QString(w).remove(not_letter).size() >= 3){
            words << w;
        }
    }
    const QString move = Battle::find_move(words.join(' '));
    return known(move) ? move : QString();
}


namespace{

cv::Mat search_and_open(Host& host, const Nav::Lines& lines, const cv::Mat& shot, const QString& text){
    search_for(host, lines, shot, text);
    const cv::Mat res = Flow::settled(host, 2.0);
    tap_at(host, xy(res, FIRST_TILE[0], FIRST_TILE[1]));
    return Flow::settled(host, 2.0);
}

QJsonValue opt_number(const std::optional<long long>& x){
    return x.has_value() ? QJsonValue((double)*x) : QJsonValue();
}
QString py_value(const QJsonValue& v){
    if (v.isNull() || v.isUndefined()){
        return "None";
    }
    return QString::number((long long)v.toDouble());
}

//  The members and reserves of every team, in the order of the teams file: (league title, the id of the Pokémon, its entry).
std::vector<std::pair<QString, QJsonObject>> members_of(const QJsonObject& teams){
    std::vector<std::pair<QString, QJsonObject>> out;
    const QJsonObject all = teams.value("teams").toObject();
    const QStringList titles = team_titles(teams);
    for (const QString& title : titles){
        const QJsonObject tm = all.value(title).toObject();
        for (const char* part : {"team", "reserves"}){
            for (const QJsonValue& e : tm.value(part).toArray()){
                out.emplace_back(title, e.toObject());
            }
        }
    }
    return out;
}

//  members_of() and, after them, those of the teams that can fight now ("ready") that are not in it.
std::vector<std::pair<QString, QJsonObject>> members_to_read(const QJsonObject& teams){
    std::vector<std::pair<QString, QJsonObject>> out = members_of(teams);
    QStringList ids;
    for (const std::pair<QString, QJsonObject>& e : out){
        ids << e.second.value("mon").toObject().value("id").toString();
    }
    const QJsonObject ready = teams.value("ready").toObject();
    for (const QString& title : team_titles(teams)){
        for (const QJsonValue& e : ready.value(title).toObject().value("team").toArray()){
            const QString id = e.toObject().value("mon").toObject().value("id").toString();
            if (!ids.contains(id)){
                ids << id;
                out.emplace_back(title, e.toObject());
            }
        }
    }
    return out;
}

}

int check_team(Host& host, const Stop& stop){
    QJsonObject c = host.load_collection();
    const QJsonObject t = host.load_teams();
    QJsonArray mons = c.value("mons").toArray();
    QHash<QString, int> by_id;
    for (int i = 0; i < mons.size(); i++){
        by_id.insert(mons[i].toObject().value("id").toString(), i);
    }
    const Collection::Table& table = host.table();
    int done = 0;
    for (const std::pair<QString, QJsonObject>& e : members_to_read(t)){
        if (stop && stop()){
            break;                                          //  (Python stops the members of this league; the next league asks again)
        }
        const QString id = e.second.value("mon").toObject().value("id").toString();
        const auto found = by_id.constFind(id);
        if (found == by_id.constEnd()){
            continue;
        }
        QJsonObject m = mons[found.value()].toObject();
        const std::optional<std::pair<cv::Mat, Nav::Lines>> got = open_storage(host, "POKEMON");
        if (!got.has_value()){
            return done;
        }
        with_way_back(host, [&](){
            const Collection::Species* row = table.get(m.value("species").toString());
            const QString name = row != nullptr ? row->name : m.value("name").toString();
            const cv::Mat page = search_and_open(host, got->second, got->first, QString("%1&cp%2").arg(name).arg(m.value("cp").toInt()));
            const Nav::Lines pl = host.ocr_lines(page, 60, 2150);
            const double k = page.rows / 2208.0;
            const PageNumbers has = page_numbers(pl, page.cols, k);
            m["candy"] = opt_number(has.candy);
            m["xl"] = opt_number(has.xl);
            m["stardust"] = opt_number(has.stardust);
            const int h = page.rows;
            const int w = page.cols;
            host.swipe(w / 2, (int)(h * 0.80), w / 2, (int)(h * 0.35), 400);     //  down to the moves
            host.sleep(1.2);
            const cv::Mat low = host.screenshot();
            const Nav::Lines ll = host.ocr_lines(low, 60, 2150);
            QString fast;
            QStringList charged;
            for (const Nav::Line& l : ll){
                const QString mv = move_of_line(l.text, row);
                if (mv.isEmpty()){
                    continue;
                }
                if (row != nullptr && row->fast.contains(mv)){
                    fast = fast.isEmpty() ? mv : fast;
                }else if (!charged.contains(mv)){
                    charged.append(mv);
                }
            }
            if (!fast.isEmpty() || !charged.isEmpty()){
                m["moves"] = QJsonObject{{"fast", fast.isEmpty() ? QJsonValue() : QJsonValue(fast)}, {"charged", QJsonArray::fromStringList(charged)}};
            }
            done++;
            host.log(QString("teams: %1 CP %2: moves %3 / %4, candy %5, XL %6").arg(m.value("species").toString()).arg(m.value("cp").toInt())
                .arg(fast.isEmpty() ? QString("None") : fast, charged.isEmpty() ? QString("?") : charged.join(", "),
                     py_value(m.value("candy")), py_value(m.value("xl"))));
            if (fast.isEmpty() && charged.isEmpty()){
                host.save_picture("g_moves.png", low);
            }
            mons[found.value()] = m;
            Bag::bag_to_map(host);
        });
    }
    c["mons"] = mons;
    host.save_collection(c);
    if (done != 0){
        host.make_teams(c);
    }
    return done;
}

int tag_team_members(Host& host, const QJsonObject& teams){
    const QJsonObject names = host.load_collection().value("tags").toObject();
    int done = 0;
    static const QRegularExpression form(" [(].*", UCP);
    for (const std::pair<QString, QJsonObject>& e : members_of(teams)){
        const QString title = e.first;
        const QString tag = names.value(title).toString().isEmpty() ? Collection::tag_name(title, 60) : names.value(title).toString();
        const QJsonObject m = e.second.value("mon").toObject();
        const std::optional<std::pair<cv::Mat, Nav::Lines>> got = open_storage(host, "POKEMON");
        if (!got.has_value()){
            return done;
        }
        const bool go_on = with_way_back(host, [&]() -> bool{
            const Collection::Species* row = host.table().get(m.value("species").toString());
            QString sp_name = row != nullptr ? row->name : m.value("name").toString();
            sp_name.replace(form, "");
            cv::Mat page = search_and_open(host, got->second, got->first, QString("%1&cp%2").arg(sp_name).arg(m.value("cp").toInt()));
            Nav::Lines pl = host.ocr_lines(page, 60, 2150);
            auto tag_button = [](const Nav::Lines& lines) -> std::optional<std::pair<int, int>>{
                for (const Word& w : words_of(lines)){
                    if (like(w.w, "TAG", 0.9) || like(w.w, "TAGS", 0.9)){
                        return std::make_pair(w.x, w.y);
                    }
                }
                return std::nullopt;
            };
            std::optional<std::pair<int, int>> spot = tag_button(pl);
            if (!spot.has_value()){
                tap_at(host, xy(page, MENU_RB[0], MENU_RB[1]));
                const cv::Mat menu = Flow::settled(host, 1.5);
                pl = host.ocr_lines(menu, 60, 2150);
                spot = tag_button(pl);
                page = menu;
            }
            if (!spot.has_value()){
                host.save_picture("g_tag_page.png", page);
                host.log(QString("tags: no tag button for %1 CP %2 (%3) - see debug/g_tag_page.png; send this picture so the tag screens can be added")
                    .arg(m.value("name").toString()).arg(m.value("cp").toInt()).arg(reads_of(pl, 80)));
                Bag::bag_to_map(host);
                return false;
            }
            tap_at(host, *spot);
            const cv::Mat pick = Flow::settled(host, 1.6);
            const Nav::Lines pk = host.ocr_lines(pick, 60, 2150);
            const QString want = plain_name(tag);
            std::optional<std::pair<int, int>> row_spot;
            for (const Nav::Line& l : pk){
                if (like(plain_name(l.text), want, 0.8)){
                    row_spot = {l.x, l.y};
                    break;
                }
            }
            if (!row_spot.has_value()){
                host.save_picture("g_tag_pick.png", pick);
                host.log(QString("tags: the tag '%1' is not in the list (%2) - see debug/g_tag_pick.png").arg(tag, reads_of(pk, 80)));
                Bag::bag_to_map(host);
                return false;
            }
            tap_at(host, *row_spot);
            host.sleep(0.8);
            const cv::Mat after = Flow::settled(host, 1.0);
            const Nav::Lines al = host.ocr_lines(after, 60, 2150);
            std::optional<std::pair<int, int>> ok = done_spot(al);
            if (!ok.has_value()){
                for (const Word& w : words_of(al)){
                    if (w.w == "OK" || w.w == "SAVE"){
                        ok = {w.x, w.y};
                        break;
                    }
                }
            }
            if (!ok.has_value()){
                ok = green_button(after);
            }
            if (!ok.has_value()){
                host.save_picture("g_tag_done.png", after);
                host.log("tags: DONE is not read (debug/g_tag_done.png)");
                Bag::bag_to_map(host);
                return false;
            }
            tap_at(host, *ok);
            done++;
            host.log(QString("tags: %1 CP %2 has the tag '%3'").arg(m.value("name").toString()).arg(m.value("cp").toInt()).arg(tag));
            Bag::bag_to_map(host);
            return true;
        });
        if (!go_on){
            return done;
        }
    }
    return done;
}




//  ---------------------------------------------------------------------
//  the battle parties
//  ---------------------------------------------------------------------

namespace{

typedef std::function<void()> Beat;

QString py_spot(const std::pair<int, int>& p){
    return QString("(%1, %2)").arg(p.first).arg(p.second);
}
QString py_ints(const std::vector<int>& v){
    QStringList parts;
    for (int x : v){
        parts.append(QString::number(x));
    }
    return "[" + parts.join(", ") + "]";
}
std::pair<int, int> xy_of(const cv::Mat& img, const double frac[2]){
    return xy(img, frac[0], frac[1]);
}

std::optional<std::pair<cv::Mat, Nav::Lines>> party_tab(Host& host, const Beat& beat){
    host.tap(Bag::MENU_BTN.x, Bag::MENU_BTN.y);
    std::optional<std::vector<Nav::Spot>> menu_spots;
    for (int step = 0; step < 10; step++){
        const cv::Mat shot = Flow::settled(host, 2.0);
        const Nav::Lines lines = host.ocr_lines(shot, 0, std::nullopt);
        const int h = shot.rows;
        const int w = shot.cols;
        const QString kind = Nav::party_screen(lines, h);
        if (beat){
            beat();
        }
        if (kind == "tab"){
            return std::make_pair(shot, lines);
        }
        if (!kind.isEmpty()){
            host.back();
            continue;
        }
        const double k = h / 2208.0;
        const QString bk = Nav::screen_kind(lines, host.on_map(shot), QString(), k);
        if (bk == "map"){
            host.tap(Bag::MENU_BTN.x, Bag::MENU_BTN.y);
        }else if (bk == "menu"){
            if (!menu_spots.has_value()){
                menu_spots = Nav::menu_battle_spots(lines, k);
            }
            if (menu_spots->empty()){
                host.save_picture("g_party_menu.png", shot);
                host.log("party: the BATTLE tile is not found in the main menu (see debug/g_party_menu.png)");
                return std::nullopt;
            }
            tap_at(host, menu_spots->front());
            menu_spots->erase(menu_spots->begin());
        }else if (bk == "home" || Nav::battle_tabs(lines)){
            const Nav::Spot p = Nav::party_tab_spot(lines, w, h);
            host.log(QString("party: tapping the tab PARTY at (%1, %2)").arg(p.first).arg(p.second));
            tap_at(host, p);
        }else if (bk == "exit"){
            Bag::cancel_exit(host, lines);
        }else{
            host.back();
        }
    }
    host.log("party: the PARTY tab of the Battle screen did not open");
    return std::nullopt;
}

//  Is the PARTY tab on the screen?  Scrolled to the middle of a section only the names of the two tabs say so.
bool on_party_tab(const Nav::Lines& lines, int h){
    const QString kind = Nav::party_screen(lines, h);
    return kind == "tab" || (kind.isEmpty() && Nav::battle_tabs(lines));
}

const int SECTION_SWIPES = 12;          //  a section of the PARTY tab is looked for with this many swipes at most

const int CARD_SWIPES = 12;             //  ... and a card of it with this many (a swipe goes on by one card, or a little less)

struct SectionView{
    int top = 0;
    int bottom = 0;
    bool ends = false;                  //  the next section is on the screen too
};

//  Scrolls the PARTY tab to a section.  `shot` and `lines`: what is on the screen, also when the section is not found: the next section is looked for
//  from there (23 December: the picture from before the scrolling was used, and the + of GYMS & RAIDS was tapped for the Great League).  `from`: the
//  section whose cards are on the screen, as far as is known ("": not known): deep in a long one no name says so, and the way was down first, past all of
//  its cards (with the seven empty parties of ours that there are on 27 December that left too few swipes for the way back up).
std::optional<SectionView> party_section(Host& host, const QString& name, const QString& from, cv::Mat& shot, Nav::Lines& lines, const Beat& beat){
    QStringList order;
    for (const auto& s : Nav::party_section_names()){
        order.append(s.first);
    }
    double reach = 1.0;                 //  halved at every turn: a swipe rolls on, and the section was jumped over in both directions
    int way = 0;                        //  the last swipe: 1 = further down the page, -1 = back up
    const bool above = !from.isEmpty() && order.indexOf(name) <= order.indexOf(from);
    for (int i = 0; i < SECTION_SWIPES; i++){
        const int h = shot.rows;
        const int w = shot.cols;
        const std::vector<Nav::PartySection> secs = Nav::party_sections(lines);
        const Nav::PartySection* here = nullptr;
        for (const Nav::PartySection& s : secs){
            if (s.name == name){
                here = &s;
                break;
            }
        }
        bool below = false;
        std::optional<int> lower;
        if (here != nullptr){
            for (const Nav::PartySection& s : secs){
                if (s.y > here->y){
                    below = true;
                    lower = lower.has_value() ? std::min(*lower, s.y) : s.y;
                }
            }
        }
        if (here != nullptr && (here->y + 0.42 * h < h * 0.95 || below)){
            return SectionView{here->y, lower.has_value() ? *lower : (int)(0.95 * h), lower.has_value()};
        }
        bool all_later = !secs.empty();
        for (const Nav::PartySection& s : secs){
            if (order.indexOf(s.name) <= order.indexOf(name)){
                all_later = false;
            }
        }
        const int next = here == nullptr && (all_later || (secs.empty() && (way < 0 || (way == 0 && above)))) ? -1 : 1;    //  (between two sections: on as before)
        if (way != 0 && next != way){
            reach = std::max(0.5 * reach, 0.25);
        }
        way = next;
        if (here != nullptr){
            host.swipe(w / 2, here->y, w / 2, here->y - (int)(reach * (here->y - (int)(0.2 * h))), 600);
        }else if (next < 0){
            host.swipe(w / 2, (int)(0.3 * h), w / 2, (int)((0.3 + 0.5 * reach) * h), 600);
        }else{
            host.swipe(w / 2, (int)(0.8 * h), w / 2, (int)((0.8 - 0.45 * reach) * h), 600);
        }
        shot = Flow::settled(host, 1.2);
        lines = host.ocr_lines(shot, 0, std::nullopt);
        if (beat){
            beat();
        }
    }
    host.log(QString("party: the section %1 is not found on the PARTY tab (%2)").arg(name, reads_of(lines, 80)));
    return std::nullopt;
}

//  The slots of a card are on the screen too, not only its name.
bool whole_card(const Nav::PartyCard& card, int w, int h){
    return Nav::slot_spots(card.y, w, h)[0].second < 0.95 * h;
}

//  The first card of the section that `is_it` takes: scrolls on through the section until the next one comes.  `shot`, `lines` and `view` go along
//  (view.ends: the section was seen to its end); `moved`: the name of the section and its + can be off the screen now.
std::optional<Nav::PartyCard> party_card(
    Host& host, const QString& section, cv::Mat& shot, Nav::Lines& lines, SectionView& view, bool& moved,
    const std::function<bool(const Nav::PartyCard&)>& is_it, const Beat& beat
){
    const auto& order = Nav::party_section_names();
    const auto place = [&](const QString& name){
        return std::find_if(order.begin(), order.end(), [&](const auto& s){ return s.first == name; }) - order.begin();
    };
    for (int i = 0;; i++){
        const int h = shot.rows;
        for (const Nav::PartyCard& card : Nav::party_cards(lines, view.top, view.bottom, h, shot.cols)){
            if (is_it(card) && whole_card(card, shot.cols, h)){
                return card;
            }
        }
        if (view.ends || i >= CARD_SWIPES){
            return std::nullopt;
        }
        host.swipe(shot.cols / 2, (int)(0.7 * h), shot.cols / 2, (int)(0.45 * h), 600);
        moved = true;
        shot = Flow::settled(host, 1.2);
        lines = host.ocr_lines(shot, 0, std::nullopt);
        if (beat){
            beat();
        }
        view = SectionView{(int)(0.1 * h), (int)(0.95 * h), false};
        for (const Nav::PartySection& s : Nav::party_sections(lines)){         //  (from the top of the screen to its bottom)
            if (s.name == section){
                view.top = s.y;
            }else if (place(s.name) > place(section)){
                view.bottom = s.y;
                view.ends = true;
                break;
            }
        }
    }
}

//  An empty card says 'Select your Pokémon!' over its slots.  One that only has no CPs can be a party of the player whose CPs were not read, and that is not
//  to be filled.
bool asks_for_pokemon(const Nav::Line& line){
    return like(Nav::plain(line.text), "SELECTYOURPOKEMON");
}
bool asks_for_pokemon(const Nav::Lines& lines, const Nav::PartyCard& card, int h){
    return std::any_of(lines.begin(), lines.end(), [&](const Nav::Line& line){
        const int below = line.y - card.y;
        return below >= Nav::PARTY_CP_BELOW[0] * h && below <= Nav::PARTY_CP_BELOW[1] * h && asks_for_pokemon(line);
    });
}

//  The tile of this CP in the list of the Pokémon.  `any`: a tile alone can have another number (the search was for the name and the CP: it is misread).
std::optional<Nav::Spot> tile_of(const Nav::Lines& lines, int cp, int w, int h, int search_y, bool any){
    const std::vector<Party::Tile> tiles = Party::picker_tiles(lines, w, h, search_y);
    for (const Party::Tile& tile : tiles){
        if (tile.cp == cp){
            return tile.at;
        }
    }
    return any && tiles.size() == 1 ? std::optional<Nav::Spot>(tiles[0].at) : std::nullopt;
}

//  What is typed of a name to search for it: up to the first sign that the phone does not type.  The list shows no Farfetchd (type_text() leaves the ' of
//  Farfetch'd out), and one that is there would be taken for one that is gone; the start of the name is enough.
QString typed_name(const QString& name){
    static const QRegularExpression rest("[^A-Za-z0-9 .:-].*$");
    const QString start = QString(name).remove(rest).trimmed();
    return start.isEmpty() ? name : start;
}

const int SEARCHES = 2;                 //  a search that shows no Pokémon and is not sure (Party::not_sure()) is done once more
const double PALE_AGAIN = 1.0;          //  s: a Pokémon that is pale in the list has to be so on a second picture too

//  What came of a party: FILLED, one of its Pokémon (`gone`) is not there any more or is there and cannot fight now (PALE), or it did not work out.
enum class Fill{FILLED, GONE, PALE, FAILED};

//  Without a Pokémon it is CANCEL: the game leaves the party as it was then, and the next time every slot is chosen again from the first one on.
Fill party_fill(Host& host, const std::vector<std::pair<QString, int>>& members, std::pair<QString, int>& gone, const Beat& beat){
    std::optional<std::pair<int, int>> field;           //  the search field: after the first search the word Search is not in it any more
    for (size_t i = 0; i < members.size(); i++){
        const QString& name = members[i].first;
        const QString typed = typed_name(name);
        const int cp = members[i].second;
        const cv::Mat shot = host.screenshot();
        const Nav::Lines lines = host.ocr_lines(shot, 0, std::nullopt);
        const int h = shot.rows;
        const int w = shot.cols;
        if (const Nav::Word* word = Party::search_word(lines)){
            field = {word->x, word->y};
        }else if (!field.has_value()){
            field = xy(shot, Nav::PICKER_SEARCH[0], h < 1.5 * w ? Nav::PICKER_SEARCH_WIDE : Nav::PICKER_SEARCH[1]);
        }
        //  The list closed by itself: no tap here, a slot of a party of the player can be where the search field or the tile was.
        const auto closed = [&](const cv::Mat& screen, const Nav::Lines& on_it){
            if (!on_party_tab(on_it, h)){
                return false;
            }
            host.save_picture("g_party_search.png", screen);
            host.log(QString("party: the list of the Pokémon closed before %1 CP %2 was chosen - see debug/g_party_search.png").arg(name).arg(cp));
            return true;
        };
        if (closed(shot, lines)){
            return Fill::FAILED;
        }
        cv::Mat res;
        Nav::Lines rl;
        std::optional<Nav::Spot> spot;
        QString unsure = "?";                           //  why it is not sure that it is not there ("": it is)
        bool pale = false;                              //  it is there, and cannot fight now
        for (int search = 1; search <= SEARCHES && !spot.has_value() && !unsure.isEmpty() && !pale; search++){
            if (search > 1){
                host.log(QString("party: %1 CP %2 is not seen in the list, but %3 - searching once more").arg(name).arg(cp).arg(unsure));
            }
            tap_at(host, *field);
            host.sleep(1.2);
            party_clear_and_type(host, QString("%1&cp%2").arg(typed).arg(cp));
            host.shell({"shell", "input", "keyevent", "66"});
            res = Flow::settled(host, 2.0);
            rl = host.ocr_lines(res, 0, std::nullopt);
            if (closed(res, rl)){
                return Fill::FAILED;
            }
            spot = tile_of(rl, cp, w, h, field->second, false);
            std::vector<Nav::Lines> looks{rl};
            if (!spot.has_value()){
                looks.push_back(host.ocr_lines(Party::letters_only(res), 0, std::nullopt));
                spot = tile_of(looks[1], cp, w, h, field->second, true);
                unsure = spot.has_value() ? QString() : Party::not_sure(res, looks, typed, cp, field->second);
            }
            const auto is_pale = [&](const cv::Mat& screen){
                return spot.has_value() ? Party::is_pale(screen, *spot) : Party::pale_alone(screen, looks, typed, cp, field->second);
            };
            if (is_pale(res)){                          //  (a list that is still coming in is pale too)
                host.sleep(PALE_AGAIN);
                const cv::Mat again = host.screenshot();
                if (closed(again, host.ocr_lines(again, 0, std::nullopt))){     //  (the next tap would land on a party of yours)
                    return Fill::FAILED;
                }
                pale = is_pale(again);
            }
            if (beat){
                beat();
            }
        }
        if (!spot.has_value() || pale){
            host.save_picture("g_party_search.png", res);
            if (pale){
                host.log(QString("party: %1 CP %2 is pale in the list, so it cannot fight now (it has no HP left and needs a Revive, or it is away) - see debug/g_party_search.png").arg(name).arg(cp));
            }else{
                host.log(QString(unsure.isEmpty() ? "party: the list has no %1 CP %2 (%3)" : "party: %1 CP %2 is not in the list (%3) - see debug/g_party_search.png")
                    .arg(name).arg(cp).arg(reads_of(rl, 80)));
            }
            std::pair<int, int> cancel = xy(res, 0.28, Nav::PICKER_DONE[1]);
            for (const Word& word : words_of(rl)){
                if (like(Nav::plain(word.w), "CANCEL", 0.8) && word.y > 0.85 * h){
                    cancel = {word.x, word.y};
                    break;
                }
            }
            tap_at(host, cancel);
            host.sleep(1.5);
            gone = members[i];
            return pale ? Fill::PALE : unsure.isEmpty() ? Fill::GONE : Fill::FAILED;
        }
        host.log(QString("party: slot %1: %2 CP %3 at %4").arg(i + 1).arg(name).arg(cp).arg(py_spot(*spot)));
        tap_at(host, *spot);
        host.sleep(1.2);
    }
    const cv::Mat shot = host.screenshot();
    const std::pair<int, int> done = Party::green_at(shot, 0.8, xy_of(shot, Nav::PICKER_DONE));
    host.log(QString("party: DONE at %1").arg(py_spot(done)));
    tap_at(host, done);
    return Fill::FILLED;
}

//  The keyboard of the phone is open: many keys of one letter in the lower part of the screen.
bool keyboard_open(const Nav::Lines& lines, int h){
    int keys = 0;
    for (const Word& word : words_of(lines)){
        keys += word.y > 0.6 * h && word.w.size() == 1 && word.w[0].isLetter() ? 1 : 0;
    }
    return keys >= 8;
}

//  Types our name in 'Set battle party name' and closes it.  `shot` and `lines`: that dialog, and then the screen after it; `how`: what closed it.
//  false: OK did not close it.  CANCEL did then, so the next party starts on the PARTY tab.  `section`: whose party it is, for the log.
bool party_type_name(Host& host, const QString& section, cv::Mat& shot, Nav::Lines& lines, QString& how){
    const int h = shot.rows;
    if (!keyboard_open(lines, h)){                      //  (with the keyboard open the field has the focus already)
        tap_at(host, Party::name_dialog(shot, lines).field);
        host.sleep(1.2);
    }
    party_clear_and_type(host, Nav::PARTY_NAME);
    host.shell({"shell", "input", "keyevent", "66"});
    shot = Flow::settled(host, 1.5);
    lines = host.ocr_lines(shot, 0, std::nullopt);
    how = "ENTER";
    QStringList tapped;
    cv::Mat before;
    for (int i = 0, green = 0; i < 3 && green < 2; i++){
        if (Nav::party_screen(lines, h) == "name"){     //  (ENTER only closed the keyboard: OK)
            std::pair<int, int> ok = Party::name_dialog(shot, lines).ok;
            const bool keys = keyboard_open(lines, h);
            green += keys ? 0 : 1;
            if (keys){                                  //  (the keyboard is over the green button: the OK next to what is typed)
                for (const Word& word : words_of(lines)){
                    if (word.w == "OK" && word.x > 0.8 * shot.cols && word.y > 0.4 * h && word.y < 0.7 * h){
                        ok = {word.x, word.y};
                        break;
                    }
                }
            }
            const cv::Vec3b under = shot.at<cv::Vec3b>(std::clamp(ok.second, 0, h - 1), std::clamp(ok.first, 0, shot.cols - 1));
            tapped << QString("%1 with the keyboard %2, on the colour %3 %4 %5").arg(py_spot(ok), keys ? "open" : "closed").arg((int)under[2]).arg((int)under[1]).arg((int)under[0]);
            how = "OK at " + tapped.last();
            before = shot;
            tap_at(host, ok);
            host.sleep(1.5);
        }
        shot = Flow::settled(host, 1.0);
        lines = host.ocr_lines(shot, 0, std::nullopt);
        if (Nav::party_screen(lines, h) != "name"){
            return true;
        }
    }
    host.save_picture("g_party_name_ok.png", before);
    host.save_picture("g_party_name_after.png", shot);
    //  (two lines: the second is told as the reason of the failure, so it is the same one every time)
    host.log(QString("party: %1: tapped OK at %2; the screen now: %3").arg(section, tapped.join(", then "), reads_of(lines, 80)));
    host.log(QString("party: %1: OK does not close 'Set battle party name' - CANCEL; see debug/g_party_name_ok.png and g_party_name_after.png").arg(section));
    const std::optional<Nav::Spot> cancel = Party::name_dialog(shot, lines).cancel;
    if (cancel.has_value()){
        tap_at(host, *cancel);
    }else{
        host.back();
    }
    shot = Flow::settled(host, 1.0);
    lines = host.ocr_lines(shot, 0, std::nullopt);
    return false;
}

//  Gives a card our name.  `shot` and `lines`: the screen after it.
bool party_rename(Host& host, const QString& section, int card_y, cv::Mat& shot, Nav::Lines& lines){
    shot = host.screenshot();
    const int h = shot.rows;
    const int w = shot.cols;
    const std::optional<Nav::Spot> pencil = Party::pencil_spot(shot, card_y);
    host.tap(pencil.has_value() ? pencil->first : (int)(Nav::PARTY_PENCIL_X * w), card_y);
    shot = Flow::settled(host, 1.5);
    lines = host.ocr_lines(shot, 0, std::nullopt);
    if (Nav::party_screen(lines, h) != "name"){
        host.save_picture("g_party_name.png", shot);
        host.log(QString("party: the pencil did not open 'Set battle party name' (%1) - see debug/g_party_name.png").arg(reads_of(lines, 80)));
        return false;
    }
    QString how;
    if (!party_type_name(host, section, shot, lines, how)){
        return false;
    }
    QStringList close_by;
    bool own = false;
    for (const Nav::Line& line : lines){
        if (std::abs(line.y - card_y) < 0.03 * h){
            close_by.append(line.text);
            own = own || Nav::is_own_party(Nav::card_name(line, w, h));
        }
    }
    if (!own){
        host.save_picture("g_party_name.png", shot);
        host.log(QString("party: the card did not take the name %1 (%2) - see debug/g_party_name.png")
            .arg(Nav::PARTY_NAME, close_by.isEmpty() ? QString("nothing read") : close_by.join(", ")));
        return false;
    }
    host.log(QString("party: the card is named %1").arg(Nav::PARTY_NAME));
    return true;
}

QJsonArray cps_json(const std::vector<std::pair<QString, int>>& members){
    QJsonArray out;
    for (const auto& m : members){
        out.append(m.second);
    }
    return out;
}

QString members_text(const std::vector<std::pair<QString, int>>& members){
    QStringList parts;
    for (const auto& m : members){
        parts.append(QString("%1 CP %2").arg(m.first).arg(m.second));
    }
    return parts.join(", ");
}

//  What a Pokémon of the collection is searched by in the list, next to its CP: the name of its species without the form.
QString search_name(const QJsonObject& mon, const Collection::Table& table){
    static const QRegularExpression form(" [(].*", UCP);
    const Collection::Species* row = table.get(mon.value("species").toString());
    return QString(row != nullptr ? row->name : mon.value("name").toString()).remove(form);
}

//  A Pokémon that the list does not have was sent away, evolved or powered up since the scan: the collection remembers that it is gone, and the teams
//  are made again without it.  (28 December 2026: the party of the Master League failed 14 times in a row, on the same Pokémon every time.)  `pale`: it is
//  there and cannot fight now, which the collection remembers as away.  The leagues with their teams of now, or nothing when these could not be made.
std::optional<std::vector<PartyWant>> teams_without(Host& host, const std::pair<QString, int>& gone, bool pale){
    QJsonObject c = host.load_collection();
    QJsonArray mons = c.value("mons").toArray();
    const Collection::Table& table = host.table();
    for (qsizetype i = 0; i < mons.size(); i++){
        QJsonObject m = mons[i].toObject();
        if (m.value("cp").toInt() == gone.second && search_name(m, table) == gone.first && !Collection::is_gone(m)){
            m[pale ? "away" : "gone"] = host.now_text();
            mons[i] = m;
        }
    }
    c["mons"] = mons;
    host.save_collection(c);
    try{
        host.make_teams(c);
        const QJsonObject teams = host.load_teams();
        host.write_battle_team(teams);
        return party_wanted(teams, table);
    }catch (const Flow::Interrupted&){
        throw;
    }catch (const std::exception& e){
        host.log(QString("party: the teams could not be made again without %1 CP %2 (%3)").arg(gone.first).arg(gone.second).arg(QString::fromUtf8(e.what())));
        return std::nullopt;
    }
}

}   //  namespace

QString away_again(QJsonObject& collection, const QString& now){
    const auto age_of = [&](const QJsonValue& since){       //  s; a time that says nothing or is still to come is the oldest
        const auto time_of = [](const QString& text){ return QDateTime::fromString(text, "yyyy-MM-dd HH:mm"); };
        const QDateTime then = time_of(since.toString());
        const double age = then.isValid() ? (double)then.secsTo(time_of(now)) : -1;
        return age < 0 ? 1e18 : age;
    };
    if (age_of(collection.value("away_again")) < AWAY_FOR){
        return QString();
    }
    QJsonArray mons = collection.value("mons").toArray();
    std::vector<std::pair<double, qsizetype>> old;
    for (qsizetype i = 0; i < mons.size(); i++){
        const QJsonObject m = mons[i].toObject();
        const double age = Collection::is_away(m) ? age_of(m.value("away")) : 0;
        if (age >= AWAY_FOR){
            old.emplace_back(age, i);
        }
    }
    std::stable_sort(old.begin(), old.end(), [](const auto& a, const auto& b){ return a.first > b.first; });
    QStringList back;
    for (size_t i = 0; i < old.size() && i < AWAY_AGAIN; i++){
        QJsonObject m = mons[old[i].second].toObject();
        m.remove("away");
        mons[old[i].second] = m;
        back << QString("%1 CP %2").arg(m.value("name").toString()).arg(m.value("cp").toInt());
    }
    if (!back.isEmpty()){
        collection["mons"] = mons;
        collection["away_again"] = now;
    }
    return back.join(", ");
}

QString teams_outdated(const QJsonObject& teams, const QJsonObject& collection){
    if (teams.isEmpty() || collection.value("mons").toArray().isEmpty() || collection.value("leagues").toArray().isEmpty()){
        return QString();                               //  (there is nothing to make them of)
    }
    if (!teams.contains("ready")){
        return "they do not say who can fight now";     //  (made by a build that did not know the teams to play with now)
    }
    QSet<QString> gone;
    for (const QJsonValue& v : collection.value("mons").toArray()){
        const QJsonObject m = v.toObject();
        if (Collection::is_gone(m)){
            gone.insert(m.value("id").toString());
        }
    }
    for (const char* kind : {"ready", "teams"}){
        const QJsonObject all = teams.value(kind).toObject();
        for (const QJsonValue& team : all){
            for (const char* part : {"team", "reserves"}){
                for (const QJsonValue& v : team.toObject().value(part).toArray()){
                    const QJsonObject m = v.toObject().value("mon").toObject();
                    const bool well = Collection::well_read(m);
                    if (!well || gone.contains(m.value("id").toString())){
                        return QString("%1 CP %2 in them %3").arg(m.value("name").toString()).arg(m.value("cp").toInt())
                            .arg(well ? "is not there any more" : "was not read well");
                    }
                }
            }
        }
    }
    return QString();
}

bool renew_teams(Host& host){
    QJsonObject collection = host.load_collection();
    const QJsonObject teams = host.load_teams();
    const QString back = teams.isEmpty() ? QString() : away_again(collection, host.now_text());
    const QString outdated = teams_outdated(teams, collection);
    if (outdated.isEmpty() && back.isEmpty()){
        return false;
    }
    host.log(QString("teams: the teams are made again from the last scan: %1").arg(outdated.isEmpty() ? back + " could not fight, and is tried again" : outdated));
    host.make_teams(collection);
    host.write_battle_team(host.load_teams());
    if (!back.isEmpty()){
        host.save_collection(collection);               //  (after the teams: when these cannot be made it is tried again)
    }
    return true;
}

QJsonArray team_to_play(const QJsonObject& teams, const QString& title){
    for (const char* kind : {"ready", "teams"}){
        const QJsonArray team = teams.value(kind).toObject().value(title).toObject().value("team").toArray();
        if (team.size() >= 3){
            return team;
        }
    }
    return QJsonArray();
}

std::vector<std::pair<QString, int>> fighters(const QJsonObject& teams, const Nav::Lines& party_screen){
    static const QRegularExpression form(" [(].*", UCP);
    QStringList text;
    for (const Nav::Line& line : party_screen){
        text << line.text;
    }
    const QStringList read = Nav::league_words(text.join(' '));
    const QJsonObject ready = teams.value("ready").toObject();
    QString title;
    qsizetype most = 0;
    for (auto it = ready.begin(); it != ready.end(); ++it){             //  (the longest name that is there: "Great League" is in that of the cup too)
        const QStringList words = Nav::league_words(it.key());
        const bool all = std::all_of(words.begin(), words.end(), [&](const QString& word){
            return std::any_of(read.begin(), read.end(), [&](const QString& r){ return like(r, word); });
        });
        if (all && words.size() > most && (words.contains("CUP") || !read.contains("CUP"))){
            title = it.key();
            most = words.size();
        }
    }
    std::vector<std::pair<double, std::pair<QString, int>>> found;
    for (const char* part : {"team", "reserves"}){
        for (const QJsonValue& v : ready.value(title).toObject().value(part).toArray()){
            const QJsonObject eval = v.toObject().value("eval").toObject();
            const QJsonObject mon = v.toObject().value("mon").toObject();
            const QString name = eval.value("form_name").toString().replace(form, "");
            const int cp = mon.value("cp").toInt();
            if (!name.isEmpty() && cp > 0 && Collection::well_read(mon)){       //  (a file of an earlier build has them too)
                found.push_back({eval.value("value").toDouble(), {name, cp}});
            }
        }
    }
    std::stable_sort(found.begin(), found.end(), [](const auto& a, const auto& b){ return a.first > b.first; });
    std::vector<std::pair<QString, int>> out;
    for (const auto& one : found){
        out.push_back(one.second);
    }
    return out;
}

std::vector<PartyWant> party_wanted(const QJsonObject& teams, const Collection::Table& table, QStringList* not_ready, QStringList* too_few){
    std::vector<PartyWant> out;
    for (const QString& title : team_titles(teams)){
        const int cap = Nav::section_cap(title);
        QString name;
        for (const auto& s : Nav::party_section_names()){
            if (s.second != 0 && s.second == cap){
                name = s.first;
                break;
            }
        }
        const QJsonArray team = team_to_play(teams, title);
        bool seen = false;
        for (const PartyWant& p : out){
            seen = seen || p.section == name;
        }
        if (name.isEmpty() || seen || team.size() < 3){
            continue;
        }
        if (std::any_of(team.begin(), team.begin() + 3, [](const QJsonValue& v){ return Collection::is_away(v.toObject().value("mon").toObject()); })){
            if (too_few != nullptr){                    //  (a team to build up, for want of three that can fight now)
                too_few->append(name);
            }
            continue;
        }
        PartyWant want{name, title, {}};
        QStringList weak;
        for (qsizetype i = 0; i < 3; i++){
            const QJsonObject m = team.at(i).toObject().value("mon").toObject();
            const QJsonObject becomes = team.at(i).toObject().value("eval").toObject();
            const QString search = search_name(m, table);
            want.members.emplace_back(search, m.value("cp").toInt());
            if (becomes.value("evolve").toBool() || m.value("cp").toInt() < PARTY_READY * becomes.value("cp").toInt()){
                weak << QString("%1 CP %2 of %3").arg(search).arg(m.value("cp").toInt()).arg(becomes.value("cp").toInt());
            }
        }
        if (!weak.isEmpty()){
            if (not_ready != nullptr){
                not_ready->append(name + ": " + weak.join(", "));
            }
            continue;
        }
        out.push_back(want);
    }
    return out;
}

bool parties_due(Host& host){
    //  (each by itself: a party of a league that has no team any more stays in the file, and made them due on every run)
    const std::vector<PartyWant> want = party_wanted(host.load_teams(), host.table());
    const QJsonObject made = host.load_collection().value("parties").toObject();
    return std::any_of(want.begin(), want.end(), [&](const PartyWant& p){ return made.value(p.section) != QJsonValue(cps_json(p.members)); });
}

int make_battle_parties(Host& host, const QJsonObject& teams, const std::function<void()>& beat, const Stop& stop){
    QStringList not_ready;
    QStringList too_few;
    std::vector<PartyWant> want = party_wanted(teams, host.table(), &not_ready, &too_few);
    for (const QString& where : too_few){
        host.log(QString("party: %1: fewer than three Pokémon can fight there now (the others have no HP left and need a Revive, or are away) - no party").arg(where));
    }
    for (const QString& who : not_ready){
        host.log(QString("party: no party for %1 - first evolve and power them up (until then the battles are fought with the party of the game)").arg(who));
    }
    if (want.empty()){
        return 0;
    }
    const std::optional<std::pair<cv::Mat, Nav::Lines>> got = party_tab(host, beat);
    if (!got.has_value()){
        Bag::bag_to_map(host);
        return 0;
    }
    cv::Mat shot = got->first;
    Nav::Lines lines = got->second;
    QJsonObject made;
    QString in;                                             //  the section that the page was scrolled to last
    bool lost = false;                                      //  the last party was given up: what is on the screen is not known
    QSet<QString> unnamed;                                  //  the leagues in which the + made an empty party without a name for this team
    QHash<QString, int> replaced;                           //  how often a league got another team
    //  The team of this league without `gone` comes next, and the leagues after it get their teams of now.
    const auto replace = [&](size_t at, const std::pair<QString, int>& gone, bool pale){
        const PartyWant old = want[at];
        host.log(QString(pale ? "party: %1: %2 CP %3 cannot fight now - the teams are made again without it" : "party: %1: %2 CP %3 is not there any more - the teams are made again without it")
            .arg(old.section, gone.first).arg(gone.second));
        const std::optional<std::vector<PartyWant>> all = teams_without(host, gone, pale);
        if (beat){
            beat();
        }
        if (!all.has_value()){
            return;
        }
        want.resize(at + 1);
        const PartyWant* next = nullptr;
        for (const PartyWant& p : *all){
            if (p.section == old.section){
                next = &p;
            }else if (std::none_of(want.begin(), want.end(), [&](const PartyWant& one){ return one.section == p.section; })){
                want.push_back(p);
            }
        }
        if (next == nullptr){
            host.log(QString("party: %1: there are not three Pokémon left that can fight there now - no party").arg(old.section));
            return;
        }
        const auto without = [](const std::vector<std::pair<QString, int>>& these, const std::vector<std::pair<QString, int>>& those){
            std::vector<std::pair<QString, int>> out;
            std::copy_if(these.begin(), these.end(), std::back_inserter(out), [&](const auto& one){ return std::find(those.begin(), those.end(), one) == those.end(); });
            return members_text(out);
        };
        host.log(QString("party: %1: %2 is replaced by %3, the team is now %4").arg(old.section, without(old.members, next->members),
            without(next->members, old.members), members_text(next->members)));
        if (std::find(next->members.begin(), next->members.end(), gone) != next->members.end()){
            host.log(QString("party: %1: the team is the same as before - no party").arg(old.section));     //  (the scan does not know this one)
        }else if (++replaced[old.section] > PARTY_REPLACED){
            host.log(QString("party: %1: %2 of its Pokémon were replaced and one more is needed - the rest on the next run").arg(old.section).arg(PARTY_REPLACED));
        }else{
            want.insert(want.begin() + (std::ptrdiff_t)at + 1, *next);
        }
    };
    with_way_back(host, [&]{
        for (size_t at = 0; at < want.size(); at++){
            const PartyWant p = want[at];                   //  (replace() changes the others)
            if (stop && stop()){
                break;
            }
            if (lost){
                lost = false;
                shot = Flow::settled(host, 1.0);
                lines = host.ocr_lines(shot, 0, std::nullopt);
                if (!on_party_tab(lines, shot.rows)){
                    Bag::bag_to_map(host);
                    std::optional<std::pair<cv::Mat, Nav::Lines>> again = party_tab(host, beat);
                    if (!again.has_value()){
                        break;
                    }
                    shot = again->first;
                    lines = again->second;
                }
            }
            std::vector<int> cps;
            for (const auto& m : p.members){
                cps.push_back(m.second);
            }
            std::sort(cps.begin(), cps.end());
            bool ours = false;                              //  the card that is filled has our name already
            for (int attempt = 0; attempt < 2; attempt++){
                std::optional<SectionView> sec = party_section(host, p.section, in, shot, lines, beat);
                in = sec.has_value() ? p.section : QString();
                if (!sec.has_value()){
                    lost = !on_party_tab(lines, shot.rows);
                    break;
                }
                const int h = shot.rows;
                const int w = shot.cols;
                const auto holds = [&](const Nav::PartyCard& c){
                    std::vector<int> have = c.cps;
                    std::sort(have.begin(), have.end());
                    return have == cps;
                };
                //  Our card; after DONE the card with the team, which can still have the name of the game (the last one: the new card comes last).
                bool moved = false;
                bool theirs = false;                        //  an empty party that is not ours
                std::optional<Nav::PartyCard> card = party_card(host, p.section, shot, lines, *sec, moved, [&](const Nav::PartyCard& c){
                    theirs = theirs || (c.cps.empty() && !Nav::is_own_party(c.name));
                    //  (without a name an empty one is that of the last try: there was no other one, else it was not filled)
                    return attempt == 0 ? Nav::is_own_party(c.name) || (unnamed.contains(p.section) && c.cps.empty() && asks_for_pokemon(lines, c, h))
                        : holds(c) && (!ours || Nav::is_own_party(c.name));
                }, beat);
                if (card.has_value() && attempt > 0){
                    for (const Nav::PartyCard& c : Nav::party_cards(lines, sec->top, sec->bottom, h, w)){
                        if (holds(c) && !Nav::is_own_party(card->name)){
                            card = c;
                        }
                    }
                }
                if (card.has_value() && Nav::is_own_party(card->name) && holds(*card)){
                    host.log(QString("party: %1: the party %2 holds the team of %3 already").arg(p.section, Nav::PARTY_NAME, p.title));
                    made[p.section] = cps_json(p.members);
                    break;
                }
                if (card.has_value() && attempt > 0){   //  (just filled: the new card still has the game's name)
                    if (party_rename(host, p.section, card->y, shot, lines)){
                        made[p.section] = cps_json(p.members);
                    }else{
                        lost = !on_party_tab(lines, h);
                    }
                    break;
                }
                if (attempt > 0){
                    host.save_picture("g_party_tab.png", shot);
                    host.log(QString("party: %1: after DONE no card holds CP %2 (%3) - see debug/g_party_tab.png")
                        .arg(p.section, py_ints(cps), reads_of(lines, 100)));
                    break;
                }
                Nav::Spot slot{0, 0};                       //  (0: the + opened the list itself)
                if (card.has_value()){
                    ours = Nav::is_own_party(card->name);
                    host.log(QString("party: %1: filling the party %2 with %3").arg(p.section, ours ? Nav::PARTY_NAME : "that is empty", members_text(p.members)));
                    slot = Nav::slot_spots(card->y, w, h)[0];
                    tap_at(host, slot);
                }else{
                    if (unnamed.contains(p.section)){   //  (no second one)
                        host.save_picture("g_party_tab.png", shot);
                        host.log(QString("party: %1: the empty party of the last try is not found (%2) - see debug/g_party_tab.png").arg(p.section, reads_of(lines, 100)));
                        lost = !on_party_tab(lines, h);
                        break;
                    }
                    if (!sec->ends){                    //  (27 December: seven empty parties of ours, one more on every run)
                        host.save_picture("g_party_tab.png", shot);
                        host.log(QString("party: %1: the end of the section is not found, so no new party (%2) - see debug/g_party_tab.png").arg(p.section, reads_of(lines, 100)));
                        lost = !on_party_tab(lines, h);
                        break;
                    }
                    if (moved){                         //  (back to the + of the section)
                        sec = party_section(host, p.section, in, shot, lines, beat);
                        if (!sec.has_value()){
                            lost = !on_party_tab(lines, h);
                            break;
                        }
                    }
                    const int top = sec->top;
                    host.log(QString("party: %1: a new party (the + of the section) for %2").arg(p.section, members_text(p.members)));
                    const std::optional<Nav::Spot> plus = Party::plus_spot(shot, top);
                    if (plus.has_value()){
                        tap_at(host, *plus);
                    }else{
                        host.tap((int)(Nav::PARTY_PLUS_X * w), top);
                    }
                    cv::Mat nxt = Flow::settled(host, 1.8);
                    Nav::Lines nl = host.ocr_lines(nxt, 0, std::nullopt);
                    if (Nav::party_screen(nl, h) == "name"){    //  (23 December: the + asks for the name first)
                        host.log(QString("party: %1: the + asks for the name of the new party - %2").arg(p.section, Nav::PARTY_NAME));
                        QString how;
                        if (!party_type_name(host, p.section, nxt, nl, how)){
                            shot = nxt;
                            lines = nl;
                            lost = !on_party_tab(nl, h);
                            break;
                        }
                        host.log(QString("party: %1: the new party has its name (%2)").arg(p.section, how));
                        ours = true;
                    }else if (theirs && on_party_tab(nl, h)){
                        shot = nxt;
                        lines = nl;
                        host.log(QString("party: %1: the + asked for no name and there is an empty party that can be yours - not filled").arg(p.section));
                        break;
                    }
                    if (on_party_tab(nl, h)){               //  (the + made an empty card: its first slot)
                        SectionView view{(int)(top - 0.02 * h), (int)(0.95 * h), false};
                        for (const Nav::PartySection& s : Nav::party_sections(nl)){
                            if (s.name == p.section){           //  (the page can have moved)
                                view.top = s.y;
                            }else if (s.y > view.top){
                                view.bottom = s.y;
                                view.ends = true;
                                break;
                            }
                        }
                        const std::optional<Nav::PartyCard> empty = party_card(host, p.section, nxt, nl, view, moved, [&](const Nav::PartyCard& c){
                            const bool sure = ours || asks_for_pokemon(nl, c, h) || std::none_of(nl.begin(), nl.end(), [](const Nav::Line& line){ return asks_for_pokemon(line); });
                            return c.cps.empty() && ours == Nav::is_own_party(c.name) && sure;
                        }, beat);
                        if (!empty.has_value()){
                            host.save_picture("g_party_plus.png", nxt);
                            host.log(QString("party: %1: the + made no empty card (%2) - see debug/g_party_plus.png").arg(p.section, reads_of(nl, 100)));
                            shot = nxt;
                            lines = nl;
                            break;
                        }
                        slot = Nav::slot_spots(empty->y, w, h)[0];
                        tap_at(host, slot);
                        if (!ours){
                            unnamed.insert(p.section);
                        }
                    }
                }
                const cv::Mat pick = Flow::settled(host, 1.8);
                const Nav::Lines pl = host.ocr_lines(pick, 0, std::nullopt);
                if (Nav::party_screen(pl, h) != "picker" && Party::cancel_word(pl, h) == nullptr){
                    host.save_picture("g_party_picker.png", pick);
                    if (slot.second > 0){
                        host.log(QString("party: %1: tapped the first slot at %2").arg(p.section, py_spot(slot)));
                    }
                    host.log(QString("party: %1: the list of the Pokémon did not open (%2) - see debug/g_party_picker.png").arg(p.section, reads_of(pl, 100)));
                    lost = true;
                    break;
                }
                std::pair<QString, int> gone;
                const Fill fill = party_fill(host, p.members, gone, beat);
                if (fill != Fill::FILLED){
                    lost = true;
                    if (fill == Fill::GONE || fill == Fill::PALE){
                        replace(at, gone, fill == Fill::PALE);
                    }
                    break;
                }
                shot = Flow::settled(host, 1.8);
                lines = host.ocr_lines(shot, 0, std::nullopt);
                if (!on_party_tab(lines, h)){               //  (DONE was not taken, or something is asked: no swipes on that)
                    host.save_picture("g_party_tab.png", shot);
                    host.log(QString("party: %1: the PARTY tab is not there after DONE (%2) - see debug/g_party_tab.png").arg(p.section, reads_of(lines, 100)));
                    lost = true;
                    break;
                }
            }
        }
    });
    Bag::bag_to_map(host);
    if (!made.isEmpty()){
        QJsonObject c = host.load_collection();
        QJsonObject parties = c.value("parties").toObject();
        for (auto it = made.begin(); it != made.end(); ++it){
            parties[it.key()] = it.value();
        }
        c["parties"] = parties;
        host.save_collection(c);
    }
    return (int)made.size();
}


QStringList team_titles(const QJsonObject& teams){
    const QJsonObject all = teams.value("teams").toObject();
    //  (the teams file keeps the leagues in their order: its "leagues" list says it, the object of Qt sorts its keys)
    QStringList titles;
    for (const QJsonValue& v : teams.value("leagues").toArray()){
        const QString t = v.toObject().value("title").toString();
        if (all.contains(t) && !titles.contains(t)){
            titles.append(t);
        }
    }
    for (auto it = all.begin(); it != all.end(); ++it){
        if (!titles.contains(it.key())){
            titles.append(it.key());
        }
    }
    return titles;
}

QJsonArray battle_team_from_file(const QJsonObject& teams, const QString& league){
    const QStringList list = Collection::norm(league).split(' ', Qt::SkipEmptyParts);
    const QSet<QString> words(list.begin(), list.end());
    QJsonArray out;
    if (words.isEmpty()){
        return out;
    }
    QString title;
    for (const QString& t : team_titles(teams)){
        const QStringList tl = Collection::norm(t).split(' ', Qt::SkipEmptyParts);
        if (QSet<QString>(tl.begin(), tl.end()).contains(words)){
            title = t;
            break;
        }
    }
    const QJsonArray team = team_to_play(teams, title);
    if (title.isEmpty() || team.size() < 3){
        return out;
    }
    for (const QJsonValue& v : team){
        const QJsonObject ev = v.toObject().value("eval").toObject();
        const QJsonObject m = v.toObject().value("mon").toObject();
        const QJsonArray mv = ev.value("moveset").toArray();
        QJsonObject o;
        o["species"] = ev.value("form");
        o["shadow"] = m.value("shadow").toBool();
        o["level"] = ev.value("level");
        o["ivs"] = m.value("ivs");
        o["fast"] = mv.isEmpty() ? QJsonValue() : mv.at(0);
        QJsonArray charged;
        for (qsizetype i = 1; i < mv.size(); i++){
            charged.append(mv.at(i));
        }
        o["charged"] = charged.isEmpty() ? QJsonValue() : QJsonValue(charged);
        out.append(o);
    }
    return out;
}

bool teams_due(const QJsonObject& collection, double now){
    QDateTime last = QDateTime::fromString(collection.value("refreshed").toString("2000-01-01 00:00"), "yyyy-MM-dd HH:mm");
    const double then = last.isValid() ? (double)last.toSecsSinceEpoch() : 0.0;
    return now - then > TEAMS_EVERY;
}

bool teams_refresh(Host& host, const Stop& stop){
    const auto stopped = [&]{ return stop && stop(); };
    QJsonObject c = host.load_collection();
    QStringList before;
    for (const QJsonValue& v : c.value("leagues").toArray()){
        before.append(v.toObject().value("title").toString());
    }
    const std::vector<Collection::League> leagues = read_leagues(host);
    if (leagues.empty()){
        return false;
    }
    QStringList titles;
    for (const Collection::League& lg : leagues){
        titles.append(lg.title);
    }
    const bool changed = titles != before;
    host.log(QString("teams: weekly round for %1 - the leagues %2").arg(host.game(), changed ? "changed" : "are the same"));
    if (changed){
        make_league_tags(host, leagues);
    }
    const bool first = c.value("mons").toArray().isEmpty();
    if (!stopped()){
        scan_collection(host, std::nullopt, first ? QString() : QString("age0-7"), stop);
    }
    for (const char* flag : {"shadow", "lucky", "purified"}){
        if (stopped()){
            break;
        }
        scan_collection(host, std::nullopt, QString(), stop, QString::fromLatin1(flag));
    }
    c = host.load_collection();
    const QString back = away_again(c, host.now_text());
    if (!back.isEmpty()){
        host.log(QString("teams: %1 could not fight, and is tried again").arg(back));
    }
    host.make_teams(c);
    if (!back.isEmpty()){
        host.save_collection(c);                        //  (after the teams, as in renew_teams(): else a Stop in between leaves it out of them)
    }
    QJsonObject t = host.load_teams();
    if (!stopped()){
        check_team(host, stop);
        t = host.load_teams();
    }
    if (changed && !stopped()){
        tag_team_members(host, t);
    }
    host.write_battle_team(t);
    if (!stopped()){
        make_battle_parties(host, t, {}, stop);
    }
    c = host.load_collection();
    c["refreshed"] = host.now_text();
    host.save_collection(c);
    QStringList lines;
    const QJsonObject all = t.value("teams").toObject();
    for (const QString& title : team_titles(t)){
        QStringList members;
        for (const QJsonValue& e : all.value(title).toObject().value("team").toArray()){
            const QJsonObject o = e.toObject();
            members.append(o.value("role").toString() + " " + o.value("eval").toObject().value("form_name").toString());
        }
        lines.append(title + ": " + members.join(", "));
    }
    host.log("teams: " + lines.join(" | "));
    return true;
}

}
}
}
}

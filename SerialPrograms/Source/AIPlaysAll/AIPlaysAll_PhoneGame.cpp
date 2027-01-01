/*  AIPlaysAll Phone Game (what a program for one game on the phone is made of)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iterator>
#include <limits>
#include <QDateTime>
#include <QDir>
#include <QRegularExpression>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "CommonFramework/Tools/ProgramEnvironment.h"
#include "CommonTools/OCR/OCR_PaddleOCR.h"
#include "ML/Inference/ML_PaddleOCRPipeline.h"
#include "AIPlaysAll_Firmware.h"
#include "AIPlaysAll_Mobile.h"
#include "AIPlaysAll_PhoneUsb.h"
#include "AIPlaysAll_Usage.h"
#include "AIPlaysAll_PhoneGame.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PhoneGame{


const QStringList& own_lists(){
    static const QStringList names{"Arknights", "Arknights: Endfield", "Azur Lane", "Fate/Grand Order"};
    return names;
}


//  ---- The words

namespace{

//  A letter or digit as plain() has it; 0: anything else.
char16_t plain_char(QChar c){
    if (!c.isLetterOrNumber() && c != '|'){
        return 0;
    }
    const char16_t low = c.toLower().unicode();
    switch (low){
    case u'0':
        return u'o';
    case u'1':
    case u'i':
    case u'|':
        return u'l';
    default:
        return low;
    }
}

struct PlainText{
    std::u16string text;
    std::vector<int> at;        //  where each of its letters is in the line
};

PlainText plain_text(const QString& line){
    PlainText ret;
    for (qsizetype i = 0; i < line.size(); i++){
        const char16_t c = plain_char(line[i]);
        if (c != 0){
            ret.text += c;
            ret.at.push_back((int)i);
        }
    }
    return ret;
}

struct Hit{
    int mistakes = std::numeric_limits<int>::max();
    int start = 0;              //  the letters of the line that are the words
    int end = 0;                //  (one after the last)
};

//  The words against the text (the edit distance): all of it, or the part of it that fits best.
Hit compare(const std::u16string& words, const std::u16string& text, bool part){
    const size_t n = text.size();
    std::vector<int> row(n + 1);
    std::vector<int> start(n + 1);
    for (size_t j = 0; j <= n; j++){
        row[j] = part ? 0 : (int)j;
        start[j] = part ? (int)j : 0;
    }
    for (size_t i = 1; i <= words.size(); i++){
        int diagonal = row[0];
        int diagonal_start = start[0];
        row[0] = (int)i;
        for (size_t j = 1; j <= n; j++){
            const int above = row[j];
            const int above_start = start[j];
            int best = diagonal + (words[i - 1] == text[j - 1] ? 0 : 1);
            int from = diagonal_start;
            if (above + 1 < best){
                best = above + 1;
                from = above_start;
            }
            if (row[j - 1] + 1 < best){
                best = row[j - 1] + 1;
                from = start[j - 1];
            }
            row[j] = best;
            start[j] = from;
            diagonal = above;
            diagonal_start = above_start;
        }
    }
    Hit hit;
    if (!part){
        hit.mistakes = row[n];
        hit.start = 0;
        hit.end = (int)n;
        return hit;
    }
    for (size_t j = 0; j <= n; j++){
        if (row[j] < hit.mistakes){
            hit.mistakes = row[j];
            hit.start = start[j];
            hit.end = (int)j;
        }
    }
    return hit;
}

//  Words of three letters are in many others ("go" in "good"): as a part of a line they must be words of their own.
bool own_word(const QString& line, int first, int last){
    const auto letter = [&](int i){
        return i >= 0 && i < line.size() && line[i].isLetterOrNumber();
    };
    return !letter(first - 1) && !letter(last + 1);
}

}


QString plain(const QString& text){
    return QString::fromStdU16String(plain_text(text).text);
}

int mistakes_allowed(int length){
    return length <= 4 ? 0 : length <= 8 ? 1 : length <= 14 ? 2 : 3;
}

namespace{

//  A letter without its accent.
QString without_accents(const QString& text){
    QString ret;
    for (const QChar c : text.normalized(QString::NormalizationForm_KD)){
        if (c == QChar(0x0142) || c == QChar(0x0141)){
            ret += c == QChar(0x0142) ? 'l' : 'L';
        }else if (c.category() != QChar::Mark_NonSpacing){
            ret += c;
        }
    }
    return ret;
}

std::u16string plain_name(const QString& text){
    return plain_text(without_accents(text)).text;
}

//  Is the second line the next one of the same text?
bool runs_on(const QRect& first, const QRect& second){
    const int height = std::min(first.height(), second.height());
    const int gap = second.top() - first.bottom();
    const int both = std::min(first.right(), second.right()) - std::max(first.left(), second.left());
    return std::max(first.height(), second.height()) * 10 <= height * 17
        && gap * 10 >= -4 * height && gap * 10 <= 8 * height
        && both * 2 >= std::min(first.width(), second.width());
}

}

std::optional<size_t> closest_name(const QString& text, const std::vector<QString>& names){
    const std::u16string read = plain_name(text);
    std::optional<size_t> best;
    int fewest = std::numeric_limits<int>::max();
    bool twice = false;
    for (size_t i = 0; i < names.size(); i++){
        const std::u16string name = plain_name(names[i]);
        //  (A number that was read otherwise is another number.)
        const bool numbers = std::any_of(names[i].begin(), names[i].end(), [](QChar c){ return c.isDigit(); });
        const int allowed = numbers ? 0 : mistakes_allowed((int)name.size());
        if (name.empty() || std::abs((int)name.size() - (int)read.size()) > allowed){
            continue;
        }
        const int mistakes = compare(name, read, false).mistakes;
        if (mistakes > allowed || mistakes > fewest){
            continue;
        }
        twice = mistakes == fewest;
        fewest = mistakes;
        best = i;
    }
    return twice ? std::nullopt : best;
}


Screen::Screen(QImage picture, std::vector<TextLine> lines)
    : m_picture(std::move(picture))
    , m_lines(std::move(lines))
{
    std::stable_sort(m_lines.begin(), m_lines.end(), [](const TextLine& a, const TextLine& b){
        const QPoint ma = a.box.center();
        const QPoint mb = b.box.center();
        return ma.y() != mb.y() ? ma.y() < mb.y() : ma.x() < mb.x();
    });
}

bool Screen::inside(const QRect& box, const Area& area) const{
    const QPoint middle = box.center();
    return middle.x() >= area.left * width() && middle.x() <= area.right * width()
        && middle.y() >= area.top * height() && middle.y() <= area.bottom * height();
}

std::vector<Found> Screen::find_all(const QString& words, const Area& area, Match match) const{
    std::vector<Found> ret;
    const std::u16string wanted = plain_text(words).text;
    if (wanted.empty()){
        return ret;
    }
    //  A number that was read otherwise is another number ("1-7" is not "1-1").
    const bool numbers = std::any_of(words.begin(), words.end(), [](QChar c){ return c.isDigit(); });
    const int allowed = numbers ? 0 : mistakes_allowed((int)wanted.size());
    for (const TextLine& line : m_lines){
        if (!inside(line.box, area)){
            continue;
        }
        const PlainText text = plain_text(line.text);
        if (text.text.empty()){
            continue;
        }
        const Hit hit = compare(wanted, text.text, match == Match::PART);
        if (hit.mistakes > allowed || hit.end <= hit.start){
            continue;
        }
        Found found;
        found.text = line.text;
        found.box = line.box;
        found.mistakes = hit.mistakes;
        if (match == Match::PART){
            const int first = text.at[(size_t)hit.start];
            const int last = text.at[(size_t)hit.end - 1];
            if (wanted.size() <= 3 && !own_word(line.text, first, last)){
                continue;
            }
            const double letters = (double)line.text.size();
            const int left = line.box.left() + (int)std::lround(line.box.width() * first / letters);
            const int right = line.box.left() + (int)std::lround(line.box.width() * (last + 1) / letters);
            found.box = QRect(QPoint(left, line.box.top()), QPoint(std::max(left, right - 1), line.box.bottom()));
        }
        ret.push_back(std::move(found));
    }
    return ret;
}

std::optional<Found> Screen::find(const QString& words, const Area& area, Match match) const{
    std::optional<Found> best;
    for (Found& found : find_all(words, area, match)){
        if (!best || found.mistakes < best->mistakes){
            best = std::move(found);
        }
    }
    return best;
}

bool Screen::has(const QString& words, const Area& area, Match match) const{
    return find(words, area, match).has_value();
}

std::optional<Found> Screen::find_any(const QStringList& words, const Area& area, Match match) const{
    for (const QString& one : words){
        if (std::optional<Found> found = find(one, area, match)){
            return found;
        }
    }
    return std::nullopt;
}

bool Screen::says(const QString& words, const Area& area) const{
    const std::u16string wanted = plain_text(words).text;
    if (wanted.empty()){
        return false;
    }
    std::u16string text;
    for (const TextLine& line : m_lines){
        if (inside(line.box, area)){
            text += plain_text(line.text).text;
        }
    }
    const bool numbers = std::any_of(words.begin(), words.end(), [](QChar c){ return c.isDigit(); });
    return compare(wanted, text, true).mistakes <= (numbers ? 0 : mistakes_allowed((int)wanted.size()));
}

std::vector<TextLine> Screen::lines_in(const Area& area) const{
    std::vector<TextLine> ret;
    for (const TextLine& line : m_lines){
        if (inside(line.box, area)){
            ret.push_back(line);
        }
    }
    return ret;
}

QString Screen::text_in(const Area& area) const{
    QStringList ret;
    for (const TextLine& line : lines_in(area)){
        ret << line.text;
    }
    return ret.join(" | ");
}

std::optional<std::pair<int, int>> Screen::fraction_in(const Area& area) const{
    for (const TextLine& line : lines_in(area)){
        if (std::optional<std::pair<int, int>> ret = read_fraction(line.text)){
            return ret;
        }
    }
    return std::nullopt;
}

QPoint Screen::at(double x, double y) const{
    return QPoint(
        std::clamp((int)std::lround(x * width()), 0, std::max(0, width() - 1)),
        std::clamp((int)std::lround(y * height()), 0, std::max(0, height() - 1))
    );
}


std::vector<NameOnScreen> names_on_screen(const Screen& screen, const std::vector<QString>& names, const Area& area){
    const std::vector<TextLine> lines = screen.lines_in(area);
    std::vector<bool> used(lines.size(), false);
    std::vector<NameOnScreen> ret;
    //  Two lines first: one of them can be a shorter name by itself.
    for (size_t i = 0; i < lines.size(); i++){
        for (size_t j = i + 1; j < lines.size() && !used[i]; j++){
            if (used[j] || !runs_on(lines[i].box, lines[j].box)){
                continue;
            }
            if (const std::optional<size_t> index = closest_name(lines[i].text + " " + lines[j].text, names)){
                used[i] = true;
                used[j] = true;
                ret.push_back(NameOnScreen{*index, lines[i].box.united(lines[j].box), lines[i].box, true});
            }
        }
    }
    for (size_t i = 0; i < lines.size(); i++){
        if (used[i]){
            continue;
        }
        const std::optional<size_t> index = closest_name(lines[i].text, names);
        if (!index){
            continue;
        }
        NameOnScreen found{*index, lines[i].box, lines[i].box, true};
        const std::u16string alone = plain_name(names[*index]);
        for (size_t j = 0; j < lines.size() && found.sure; j++){
            const bool above = !used[j] && j < i && runs_on(lines[j].box, lines[i].box);
            const bool below = !used[j] && j > i && runs_on(lines[i].box, lines[j].box);
            if (!above && !below){
                continue;
            }
            const std::u16string both = plain_name(above ? lines[j].text + lines[i].text : lines[i].text + lines[j].text);
            found.sure = std::none_of(names.begin(), names.end(), [&](const QString& name){
                const std::u16string longer = plain_name(name);
                return longer.size() > alone.size() && (above ? longer.ends_with(alone) : longer.starts_with(alone))
                    && compare(longer, both, false).mistakes * 3 <= (int)longer.size();
            });
        }
        ret.push_back(found);
    }
    std::stable_sort(ret.begin(), ret.end(), [](const NameOnScreen& a, const NameOnScreen& b){ return a.box.top() < b.box.top(); });
    return ret;
}

std::vector<TextLine> read_in_parts(const QImage& picture, const std::function<std::vector<TextLine>(const QImage&)>& read){
    std::vector<TextLine> whole = read(picture);
    const bool wide = picture.width() >= picture.height();
    const int side = std::max(picture.width(), picture.height());
    //  Each half is six tenths of the long side: about what is lost in the whole is seen twice as large.
    const int part = side * 6 / 10;
    if (part < 100 || side * 10 < std::min(picture.width(), picture.height()) * 12){
        return whole;
    }
    const auto area = [](const QRect& box){ return (double)box.width() * box.height(); };
    std::vector<TextLine> ret;
    std::vector<QRect> cut;
    for (const int start : {0, side - part}){
        const QRect piece = wide ? QRect(start, 0, part, picture.height()) : QRect(0, start, picture.width(), part);
        //  Text at the cut may be half a line.
        const int edge = side / 100 + 1;
        const QRect sure = wide
            ? piece.adjusted(start > 0 ? edge : 0, 0, start > 0 ? 0 : -edge, 0)
            : piece.adjusted(0, start > 0 ? edge : 0, 0, start > 0 ? 0 : -edge);
        for (TextLine& line : read(picture.copy(piece))){
            line.box.translate(piece.topLeft());
            if (!sure.contains(line.box)){
                cut.push_back(line.box);
                continue;
            }
            //  What lies in both halves: the one that has more of it.
            const auto twin = std::find_if(ret.begin(), ret.end(), [&](const TextLine& other){
                return area(other.box.intersected(line.box)) > 0.5 * std::min(area(other.box), area(line.box));
            });
            if (twin == ret.end()){
                ret.push_back(std::move(line));
            }else if (area(line.box) > area(twin->box)){
                *twin = std::move(line);
            }
        }
    }
    //  The rest comes from the whole: lines that the halves do not have, and those of which a piece was lost at the cut.
    std::vector<TextLine> rest;
    for (TextLine& line : whole){
        const auto seen_of = [&](const QRect& box){
            double seen = 0;
            for (const TextLine& one : ret){
                seen += area(one.box.intersected(box));
            }
            return seen / std::max(1., area(box));
        };
        const bool lost = std::any_of(cut.begin(), cut.end(), [&](const QRect& box){
            return area(box.intersected(line.box)) > 0.5 * area(box) && seen_of(box) < 0.7;
        });
        if (lost){
            std::erase_if(ret, [&](const TextLine& one){ return area(one.box.intersected(line.box)) > 0.6 * area(one.box); });
        }
        if (lost || seen_of(line.box) <= 0.4){
            rest.push_back(std::move(line));
        }
    }
    ret.insert(ret.end(), std::make_move_iterator(rest.begin()), std::make_move_iterator(rest.end()));
    return ret;
}

namespace{

std::vector<TextLine> read_part(const QImage& picture, Language language){
    std::vector<TextLine> ret;
    if (picture.isNull()){
        return ret;
    }
    const ImageRGB32 image = QImage_to_ImageRGB32(picture.convertToFormat(QImage::Format_ARGB32));
    ML::PaddleOCRPipeline& reader = OCR::ensure_paddle_ocr_instance(language);
    const UsageScope usage(UsagePart::TEXT);
    for (const ML::PaddleOCRTextResult& result : reader.detect_and_recognize(language, image)){
        const ImagePixelBox box = result.box.pixel_box(image.width(), image.height());
        TextLine line;
        line.text = QString::fromStdString(result.text).trimmed();
        line.confidence = result.confidence;
        line.box = QRect(
            QPoint((int)box.min_x, (int)box.min_y),
            QPoint((int)std::max(box.min_x + 1, box.max_x) - 1, (int)std::max(box.min_y + 1, box.max_y) - 1)
        );
        if (!line.text.isEmpty()){
            ret.push_back(std::move(line));
        }
    }
    return ret;
}

}

std::vector<TextLine> read_text(const QImage& picture, Language language){
    return read_in_parts(picture, [language](const QImage& part){ return read_part(part, language); });
}

KeptPicture save_picture(const QImage& picture, const QString& game, const QString& what){
    static const QRegularExpression other("[^A-Za-z0-9]+");
    const QString folder = QString::fromStdString(ERROR_PATH());
    QDir().mkpath(folder);
    const QString name = QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss-zzz") + "-" + QString(game).remove(other) + "-" + QString(what).remove(other) + ".png";
    const QString file = QDir(folder).filePath(name);
    return {picture.save(file), QDir::toNativeSeparators(file)};
}

std::optional<std::pair<int, int>> read_fraction(const QString& text){
    static const QRegularExpression re("([0-9OoIl|]{1,6})\\s*/\\s*([0-9OoIl|]{1,6})");
    const auto number = [](QString part) -> std::optional<int>{
        if (!std::any_of(part.begin(), part.end(), [](QChar c){ return c.isDigit(); })){
            return std::nullopt;
        }
        for (QChar& c : part){
            if (c == 'O' || c == 'o'){
                c = '0';
            }else if (!c.isDigit()){
                c = '1';
            }
        }
        return part.toInt();
    };
    QRegularExpressionMatchIterator it = re.globalMatch(text);
    while (it.hasNext()){
        const QRegularExpressionMatch m = it.next();
        const std::optional<int> first = number(m.captured(1));
        const std::optional<int> second = number(m.captured(2));
        if (first && second){
            return std::make_pair(*first, *second);
        }
    }
    return std::nullopt;
}


//  ---- The host

Screen Host::look(){
    const QImage now_shown = picture();
    return Screen(now_shown, read(now_shown));
}

void Host::tap(const Found& found, int msec){
    const QPoint middle = found.middle();
    tap(middle.x(), middle.y(), msec);
}

void Host::tap(const QPoint& point, int msec){
    tap(point.x(), point.y(), msec);
}

std::optional<Screen> wait_for(Host& host, double seconds, const std::function<bool(const Screen&)>& seen, int every_msec){
    const double end = host.now() + seconds;
    for (;;){
        Screen screen = host.look();
        if (seen(screen)){
            return screen;
        }
        if (host.now() >= end){
            return std::nullopt;
        }
        host.wait(every_msec);
    }
}


//  ---- The phone

AgentPhone::~AgentPhone() = default;

AgentPhone::AgentPhone(ProgramEnvironment& env, CancellableScope& scope, const PhoneOptions& options)
    : m_env(env)
    , m_scope(scope)
    , m_options(options)
    , m_contact(std::make_shared<MobileContact>())
{
    GlobalSettings& global = GlobalSettings::instance();
    QString address = QString::fromStdString(std::string(global.MOBILE_HOST)).trimmed();
    if (address.isEmpty()){
        log("No phone in the setup yet: the phone on this computer's USB is used.");
        address = "usb";
    }
    //  (This computer makes a token for the phone on its own USB when the setup kept none.)
    m_agent = std::make_unique<MobileAgent>(
        address, (int)global.MOBILE_PORT.current_value(),
        PhoneUsb::is_usb(address) ? PhoneUsb::agent_token() : mobile_token()
    );
    m_agent->watch(m_contact);

    const auto no_phone = [&](const QString& error) -> std::string{
        //  The phone did not let this computer in: that is for the person, and adb's own words are for the log.
        const QString ask = PhoneUsb::is_usb(address) ? phone_permission_text(error, phone_plugged_in()) : QString();
        if (!ask.isEmpty()){
            log("The phone on this computer's USB: " + error);
            return ask.toStdString();
        }
        const QString advice = mobile_advice(error);
        return ("No phone to play on: " + mobile_problem(error) + "." + (advice.isEmpty() ? QString() : "\n" + advice)).toStdString();
    };
    QString error;
    MobileInfo info;
    if (!m_agent->ping(&error) || !m_agent->info(info, &error)){
        throw UserSetupError(env.logger(), no_phone(error));
    }
    log("The phone: " + info.model + ", Android " + info.android + ".", COLOR_BLUE);

    //  A phone that sleeps is woken. A lock screen without a PIN goes away; with one only its owner can.
    bool awake = true;
    if (m_agent->power_awake(awake) && !awake){
        log("The phone sleeps: it is woken.");
        if (!m_agent->wake(&error)){
            throw UserSetupError(env.logger(), no_phone(error));
        }
        wait(1500);
    }
    bool locked = false;
    if (m_agent->power_locked(locked) && locked){
        log("The phone shows its lock screen: it is taken away.");
        (void)m_agent->unlock();
        wait(1500);
        if (m_agent->power_locked(locked) && locked){
            throw UserSetupError(
                env.logger(),
                "The phone is locked. Unlock it (the program cannot type a PIN, a pattern or a fingerprint) and press Start again."
            );
        }
    }
}

double AgentPhone::now(){
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

void AgentPhone::wait(int msec){
    m_scope.wait_for(std::chrono::milliseconds(std::max(msec, 0)));
}

void AgentPhone::log(const QString& text, Color color){
    m_env.log(text.toStdString(), color);
}

void AgentPhone::failed(const QString& what, const QString& error){
    m_scope.throw_if_cancelled();
    const QString problem = mobile_problem(error);
    const QString advice = mobile_advice(error);
    const std::string explained = (problem + "." + (advice.isEmpty() ? QString() : "\n" + advice)).toStdString();
    if (m_contact->refusals() >= 3){
        throw UserSetupError(m_env.logger(), "The phone was touched three times and took none of it: " + explained);
    }
    const std::optional<double> gone = m_contact->gone_for();
    if (gone && *gone >= m_options.give_up_seconds){
        throw OperationFailedException(
            ErrorReportMode::NO_ERROR_REPORT,
            "The phone has not answered for " + std::to_string((int)std::lround(*gone)) + " seconds: " + explained
        );
    }
    if (problem != m_last_failure){
        m_last_failure = problem;
        log(what + ": " + problem + ". The program waits for the phone.", COLOR_ORANGE);
    }
    wait(2000);
}

QImage AgentPhone::picture(){
    for (;;){
        m_scope.throw_if_cancelled();
        QImage ret;
        QString error;
        if (m_agent->screen(ret, &error) && !ret.isNull()){
            if (!m_last_failure.isEmpty()){
                m_last_failure.clear();
                log("The phone is there again.");
            }
            return ret;
        }
        failed("No picture of the phone", error);
    }
}

std::vector<TextLine> AgentPhone::read(const QImage& picture){
    std::vector<TextLine> ret = read_text(picture, m_options.language);
    m_scope.throw_if_cancelled();
    return ret;
}

void AgentPhone::tap(int x, int y, int msec){
    QString error;
    if (!m_agent->tap(x, y, msec, &error)){
        failed("A touch did not reach the phone", error);
    }
}

void AgentPhone::swipe(int x1, int y1, int x2, int y2, int msec){
    QString error;
    if (!m_agent->swipe(x1, y1, x2, y2, msec, &error)){
        failed("A swipe did not reach the phone", error);
        return;
    }
}

void AgentPhone::back(){
    QString error;
    if (!m_agent->key("BACK", &error)){
        failed("The back key did not reach the phone", error);
    }
}

bool AgentPhone::installed(const QString& package){
    QStringList games;
    return !m_agent->app_games(games) || games.contains(package);
}

void AgentPhone::start_app(const QString& package){
    QString error;
    if (!installed(package)){
        throw UserSetupError(
            m_env.logger(),
            (m_options.game + " (" + package + ") is not on the phone. Install it from the Play Store, sign in to it once yourself, and press Start again.").toStdString()
        );
    }
    bool started = false;
    for (int i = 0; i < 5 && !started; i++){
        started = m_agent->app_start(package, &error);
        if (!started){
            failed(m_options.game + " could not be started", error);
        }
    }
    if (!started){
        throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, (m_options.game + " could not be started: " + error).toStdString());
    }
    //  The command that starts it does not come back while the game starts.
    const double end = now() + 40;
    while (now() < end){
        MobileLaunch launch;
        if (m_agent->app_state(package, launch) && !launch.running){
            if (launch.code != 0){
                throw OperationFailedException(
                    ErrorReportMode::NO_ERROR_REPORT, (m_options.game + " could not be started: " + launch.error).toStdString()
                );
            }
            return;
        }
        wait(500);
    }
    (void)m_agent->app_end(package);
}

void AgentPhone::stop_app(const QString& package){
    QString error;
    if (!m_agent->app_stop(package, &error)){
        log(m_options.game + " could not be closed: " + mobile_problem(error) + ".", COLOR_ORANGE);
    }
}

void AgentPhone::keep_picture(const QImage& picture, const QString& what){
    if (picture.isNull()){
        return;
    }
    const KeptPicture kept = save_picture(picture, m_options.game, what);
    if (kept.saved){
        log("A picture of what the phone showed: " + kept.file);
    }else{
        log("A picture of what the phone showed could not be saved: " + kept.file, COLOR_ORANGE);
    }
}


//  ---- The test

namespace{

TextLine made_up(const QString& text, int x, int y, int w, int h){
    TextLine line;
    line.text = text;
    line.box = QRect(x, y, w, h);
    return line;
}

//  A phone that shows "Loading" until its clock is at five seconds.
class PretendPhone : public Host{
public:
    double clock = 0;
    std::vector<QPoint> taps;

    virtual double now() override{ return clock; }
    virtual void wait(int msec) override{ clock += msec / 1000.; }
    virtual void log(const QString&, Color) override{}
    virtual QImage picture() override{ return QImage(1000, 500, QImage::Format_RGB32); }
    virtual std::vector<TextLine> read(const QImage&) override{
        return {made_up(clock < 5 ? "Loading" : "START", 800, 400, 100, 40)};
    }
    using Host::tap;
    virtual void tap(int x, int y, int) override{ taps.emplace_back(x, y); }
    virtual void swipe(int, int, int, int, int) override{}
    virtual void back() override{}
    virtual void start_app(const QString&) override{}
    virtual void stop_app(const QString&) override{}
    virtual void keep_picture(const QImage&, const QString&) override{}
};

//  A reader that knows its lines: it gives those that are on the part, as wide as the part shows them.
std::vector<TextLine> read_made_up(const QImage& part, const std::vector<TextLine>& all, bool small_text){
    //  (The place of the part in the whole picture is in its first pixel.)
    const int left = qRed(part.pixel(0, 0)) * 256 + qGreen(part.pixel(0, 0));
    std::vector<TextLine> ret;
    for (const TextLine& line : all){
        const QRect seen = line.box.translated(-left, 0).intersected(part.rect());
        if (seen.width() < 8 || (!small_text && line.box.height() < 20)){
            continue;
        }
        TextLine one;
        one.text = line.text.mid((seen.left() + left - line.box.left()) * line.text.size() / line.box.width(), seen.width() * line.text.size() / line.box.width());
        one.box = seen;
        ret.push_back(one);
    }
    return ret;
}

class Test_PhoneGame : public UnitTest{
public:
    Test_PhoneGame()
        : UnitTest("AIPlaysAll::PhoneGame - words are found on the phone's screen")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        const auto check = [&](bool ok, const char* what){
            if (!ok){
                failures += std::string(what) + "\n";
            }
        };
        const Screen screen(QImage(1000, 500, QImage::Format_RGB32), {
            made_up("MISSI0N RESULTS", 100, 50, 300, 40),
            made_up("Good evening", 100, 120, 200, 30),
            made_up("Terminal  Base", 600, 200, 140, 30),
            made_up("1-7", 300, 300, 40, 20),
            made_up("1-1", 200, 300, 40, 20),
            made_up("Recrult", 700, 420, 100, 30),
            made_up("118/135", 880, 20, 80, 20),
            made_up("GO", 900, 450, 40, 30),
        });
        check(screen.has("Mission Results") && screen.has("mission results", Area{0, 0, 0.5, 0.5}), "a line, whatever its capitals and an 0 for an O");
        check(!screen.has("Mission Results", Area{0.5, 0, 1, 1}), "not in another part of the screen");
        check(screen.find("Recruit").has_value() && screen.find("Recruit")->mistakes == 0, "an l for an i is no mistake");
        check(!screen.has("Base") && screen.has("Base", Area(), Match::PART), "a part of a line only when asked for");
        const std::optional<Found> base = screen.find("Base", Area(), Match::PART);
        check(base && base->middle().x() > 700 && base->middle().x() < 740, "and its place is where that part is");
        check(screen.find("1-7")->box.left() == 300 && screen.find("1-1")->box.left() == 200, "numbers are not taken for each other");
        check(!screen.has("1-2") && !screen.has("11-7"), "nor for one that is not there");
        check(screen.find_all("GO", Area(), Match::PART).size() == 1, "\"go\" is not the start of \"good\"");
        check(!screen.has("Terminals and more") && !screen.has(""), "words that are not there are not found");
        check(screen.find_any({"Store", "Recruit"})->text == "Recrult", "the first of some words");
        check(screen.fraction_in(Area{0.8, 0, 1, 0.1}) == std::make_pair(118, 135) && !screen.fraction_in(Area{0, 0, 0.5, 0.1}), "how much of how much");
        check(read_fraction("Sanity: 1O / l35") == std::make_pair(10, 135) && !read_fraction("I/O") && !read_fraction("24 h"), "also read with a letter in it");
        check(screen.text_in(Area{0, 0.5, 0.5, 0.7}) == "1-1 | 1-7", "the text of a part, from left to right");
        check(screen.says("evening Terminal") && !screen.says("evening Terminal", Area{0, 0, 0.5, 1}), "what runs on over two lines");
        check(screen.at(1, 1) == QPoint(999, 499) && screen.at(0.5, 0.5) == QPoint(500, 250), "a place on the screen");

        {
            //  A wide picture: small text comes from the halves, a wide line from the whole, and nothing twice.
            QImage wide(1000, 400, QImage::Format_RGB32);
            for (int x = 0; x < wide.width(); x++){
                wide.setPixel(x, 0, qRgb(x / 256, x % 256, 0));
            }
            const std::vector<TextLine> all{
                made_up("Terminal", 100, 50, 160, 30),
                made_up("small", 50, 200, 60, 12),
                made_up("in the middle", 440, 150, 110, 30),
                made_up("a line over the whole width", 200, 300, 600, 30),
                made_up("GO", 930, 350, 40, 30),
            };
            int parts = 0;
            const std::vector<TextLine> read = read_in_parts(wide, [&](const QImage& part){
                parts++;
                return read_made_up(part, all, part.width() < 1000);
            });
            const Screen joined(wide, read);
            check(parts == 3 && read.size() == all.size(), "a picture read in parts: every line, and none twice");
            for (const TextLine& line : all){
                const std::optional<Found> found = joined.find(line.text);
                check(found && found->box == line.box, "each whole, and in its own place");
            }
        }
        {
            //  A line with a gap just before the cut of the left half: that half has only its first piece, and the right one
            //  starts in the middle of it.
            const QImage wide(2400, 1080, QImage::Format_RGB32);
            int parts = 0;
            const std::vector<TextLine> read = read_in_parts(wide, [&](const QImage&) -> std::vector<TextLine>{
                switch (parts++){
                case 0:     return {made_up("Are you sure you want to spend 600 Gems on this?", 700, 500, 1100, 40), made_up("Cancel", 700, 800, 120, 40)};
                case 1:     return {made_up("Are you sure you want to spend", 700, 500, 700, 40), made_up("Cancel", 700, 800, 120, 40)};
                default:    return {made_up("sure you want to spend 600 Gems on this?", 0, 500, 840, 40)};
                }
            });
            const Screen joined(wide, read);
            check(read.size() == 2 && joined.has("Gems", Area(), Match::PART) && joined.has("Cancel"), "a piece that is lost at the cut comes from the whole");
        }

        PretendPhone phone;
        const std::optional<Screen> came = wait_for(phone, 20, [](const Screen& s){ return s.has("Start"); });
        check(came.has_value() && phone.clock >= 5 && phone.clock < 6, "a screen that comes is waited for");
        if (came){
            phone.tap(*came->find("Start"));
        }
        check(phone.taps.size() == 1 && std::abs(phone.taps[0].x() - 850) <= 1 && std::abs(phone.taps[0].y() - 420) <= 1, "the words are touched in the middle");
        check(!wait_for(phone, 3, [](const Screen& s){ return s.has("Never"); }), "one that does not come is given up on");
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_PhoneGame(UnitTestDatabase& database){
    database.add<Test_PhoneGame>();
}


}
}
}

/*  AIPlaysAll Video Messages
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <utility>
#include <QObject>
#include <QRegularExpression>
#include <QString>
#include "Common/Cpp/Concurrency/SpinLock.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/Logging/GlobalLogger.h"
#include "Common/Cpp/Logging/MultiOutputLogger.h"
#include "Common/Qt/CheckboxDropdown.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "AIPlaysAll_Scrub.h"
#include "AIPlaysAll_VideoMessages.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


EnumDropdownOption<VideoMessageLevel>& VIDEO_MESSAGES(){
    static EnumDropdownOption<VideoMessageLevel> option(
        "<b>Messages on the video (experimental):</b><br>"
        "Show the messages of a running program in the log on the video. "
        "Errors only: what goes wrong. "
        "Important: also warnings, the program's main messages and its counts. "
        "Everything: also its other messages, but not the button presses and measurements. "
        "Important and Everything turn on \"Log\" in the menu \"Overlays\" above the video, unless you turned it off there; with Errors only you turn it on yourself. "
        "That menu has these levels too. "
        "Keys, passwords and the name of your Windows account in a path are left out. "
        "A stream of this window shows the messages, AIPlaysAll's own stream does not.",
        {
            {VideoMessageLevel::Off,        "off",          "Off"},
            {VideoMessageLevel::Errors,     "errors",       "Errors only"},
            {VideoMessageLevel::Important,  "important",    "Important"},
            {VideoMessageLevel::Everything, "everything",   "Everything"},
        },
        LockMode::UNLOCK_WHILE_RUNNING,
        VideoMessageLevel::Errors
    );
    return option;
}


namespace VideoMessages{

using std::chrono::milliseconds;
using std::chrono::seconds;


//
//  What a line is
//

TaggedLine read_tags(std::string_view line){
    TaggedLine ret;
    //  "I2026-12-27 10:30:45.123456 - " in front of the tags.
    const size_t start = line.substr(0, 48).find(" - [");
    if (start == std::string_view::npos){
        return ret;
    }
    //  "[Console 0]", or "[Console 0][1]" for one of its controllers.
    size_t at = start + 3;
    std::string_view first;
    while (at < line.size() && line[at] == '['){
        const size_t end = line.find(']', at);
        if (end == std::string_view::npos){
            return ret;
        }
        if (first.empty()){
            first = line.substr(at + 1, end - at - 1);
        }
        at = end + 1;
    }
    if (line.substr(at, 2) != ": "){
        return ret;
    }

    constexpr std::string_view CONSOLE = "Console ";
    if (first == "Program"){
        ret.from = TaggedLine::From::Program;
    }else if (first.substr(0, CONSOLE.size()) == CONSOLE){
        const std::string_view number = first.substr(CONSOLE.size());
        if (number.empty() || number.size() > 4){
            return ret;
        }
        for (char ch : number){
            if (ch < '0' || ch > '9'){
                return ret;
            }
            ret.console = ret.console * 10 + (size_t)(ch - '0');
        }
        ret.from = TaggedLine::From::Console;
    }else{
        return ret;
    }
    ret.text = line.substr(at + 2);
    return ret;
}

static bool starts_with(std::string_view text, std::string_view start){
    return text.substr(0, start.size()) == start;
}

static constexpr std::string_view STATS = "Current Stats: ";

Kind kind_of(std::string_view text, Color color, LogLevel level){
    switch (level){
    case LogLevel::Verbose:
    case LogLevel::Debug:
        return Kind::Never;
    case LogLevel::Info:
        break;
    case LogLevel::Warning:
        return color == COLOR_RED ? Kind::Error : Kind::Warning;
    case LogLevel::Error:
    case LogLevel::Critical:
        return Kind::Error;
    }

    //  "- Program Error -" is on the video already, and program_error() says why.
    if (text == "Program stopped with an exception!"){
        return Kind::Never;
    }

    //  Most lines are written with a color and no level.
    if (color == COLOR_RED){
        return Kind::Error;
    }
    if (color == COLOR_ORANGE){
        return Kind::Warning;
    }

    //  Every press of a button ("issue_buttons(): A, delay = ...", dark green),
    //  twice a second for as long as the program runs.
    if (color == COLOR_DARKGREEN || starts_with(text, "issue_")){
        return Kind::Never;
    }
    //  "BlackScreenWatcher: Count = 123, Mean = 10.7 ms, Stddev = ..."
    if (text.find(": Count = ") != std::string_view::npos && text.find(", Mean = ") != std::string_view::npos){
        return Kind::Never;
    }
    //  Whether a message went to Discord is not about the game.
    if (starts_with(text, "EventNotification(")){
        return Kind::Never;
    }

    if (starts_with(text, STATS)){
        return Kind::Stats;
    }
    //  How fast the computer is, at each start: blue, but nothing to look at.
    if (starts_with(text, "Wait times")){
        return Kind::Detail;
    }
    for (Color main : {
        COLOR_BLUE, COLOR_DARK_BLUE, COLOR_GREEN, COLOR_GREEN2, COLOR_CYAN, COLOR_DARKCYAN,
        COLOR_YELLOW, COLOR_MAGENTA,
    }){
        if (color == main){
            return Kind::Main;
        }
    }
    return Kind::Detail;
}

bool is_shown(VideoMessageLevel level, Kind kind){
    switch (level){
    case VideoMessageLevel::Off:
        return false;
    case VideoMessageLevel::Errors:
        return kind == Kind::Error;
    case VideoMessageLevel::Important:
        return kind == Kind::Error || kind == Kind::Warning || kind == Kind::Main || kind == Kind::Stats;
    case VideoMessageLevel::Everything:
        return kind != Kind::Never;
    }
    return false;
}


//
//  The text
//

std::string clean_text(const std::string& text, Kind kind){
    //  Longer than any line that a person can read; a cut here could go
    //  through a key, and leave a part that nobody knows as one.
    if (text.size() > 20000){
        return "";
    }

    static const QRegularExpression NEW_LINE("<br\\s*/?>", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression TAG("</?(?:b|i|u|a|p|h\\d|font|span)(?:\\s[^<>]*)?>", QRegularExpression::CaseInsensitiveOption);
    QString all = QString::fromStdString(text);
    if (all.contains('<')){
        all.replace(NEW_LINE, "\n");
        all.remove(TAG);
    }

    //  The first line that has something in it. (A list has its title there,
    //  and an exception what went wrong; the rest is in the log.)
    QString line;
    for (const QString& part : all.split('\n')){
        line = part.simplified();
        if (!line.isEmpty()){
            break;
        }
    }
    line = scrub_private_text(line);

    if (kind == Kind::Stats){
        line = line.mid((qsizetype)STATS.size()).trimmed();
    }

    //  "OperationFailedException: Unable to..." has no room for its first word.
    static const QRegularExpression CLASS_NAME("^[A-Z]\\w*(?:Exception|ExceptionWithScreenshot|Error): (?=\\S)");
    line.remove(CLASS_NAME);
    return line.toStdString();
}

//  How wide a letter is in the font of the program (Segoe UI on Windows), in
//  hundredths of the size of the font.
static int letter_width(char32_t ch){
    if (ch >= 0x1100){
        return 100;     //  Japanese, Chinese, Korean, pictures
    }
    if (ch >= 0x80){
        return 58;
    }
    constexpr std::string_view NARROW_LETTERS = " ijl.,:;'|!I()[]";
    constexpr std::string_view SMALL_LETTERS = "ftr-/\\\"`*";
    constexpr std::string_view WIDE_LETTERS = "mwMWOQGNDHU@%&#+=<>~";
    const char letter = (char)ch;
    if (NARROW_LETTERS.find(letter) != std::string_view::npos){
        return 27;
    }
    if (SMALL_LETTERS.find(letter) != std::string_view::npos){
        return 37;
    }
    if (WIDE_LETTERS.find(letter) != std::string_view::npos){
        return 75;
    }
    if (letter >= 'A' && letter <= 'Z'){
        return 60;
    }
    return 54;
}
static int text_width(const std::u32string& text){
    int width = 0;
    for (char32_t ch : text){
        width += letter_width(ch);
    }
    return width;
}

std::vector<std::string> make_rows(const std::string& text, size_t max_rows){
    //  The box is 35% of the width of the video and its letters are 4% of its
    //  height (VideoOverlayDrawer.cpp): on a picture of 16:9 that is room for 11
    //  times the size of the font.
    constexpr int ROOM = 1080;
    const std::u32string MORE = U"...";
    const std::u32string NEXT_ROW = U"  ";

    std::vector<std::u32string> rows;
    std::u32string row;
    const auto add_word = [&](const std::u32string& word){
        const bool empty = row.empty() || (!rows.empty() && row == NEXT_ROW);
        const std::u32string longer = empty ? row + word : row + U" " + word;
        if (text_width(longer) <= ROOM){
            row = longer;
            return;
        }
        if (!empty){
            rows.emplace_back(std::move(row));
            row = NEXT_ROW;
        }
        //  A word that is longer than a row (a path) goes on in the next one.
        for (char32_t ch : word){
            if (text_width(row) + letter_width(ch) > ROOM){
                rows.emplace_back(std::move(row));
                row = NEXT_ROW;
            }
            row += ch;
        }
    };

    std::u32string word;
    for (char32_t ch : QString::fromStdString(text).toStdU32String()){
        if (ch != U' '){
            word += ch;
            continue;
        }
        if (!word.empty()){
            add_word(word);
            word.clear();
        }
        if (rows.size() > max_rows){
            break;
        }
    }
    if (!word.empty()){
        add_word(word);
    }
    if (!row.empty() && row != NEXT_ROW){
        rows.emplace_back(std::move(row));
    }

    if (max_rows > 0 && rows.size() > max_rows){
        rows.resize(max_rows);
        std::u32string& end = rows.back();
        while (end.size() > NEXT_ROW.size() && text_width(end + MORE) > ROOM){
            end.pop_back();
        }
        while (!end.empty() && end.back() == U' '){
            end.pop_back();
        }
        end += MORE;
    }

    std::vector<std::string> ret;
    for (const std::u32string& line : rows){
        ret.emplace_back(QString::fromStdU32String(line).toStdString());
    }
    return ret;
}

static size_t max_rows(Kind kind){
    switch (kind){
    case Kind::Error:
        return 4;
    case Kind::Never:
    case Kind::Detail:
        return 2;
    default:
        return 3;
    }
}

//  The colors of the log are for a window; these can be read on the dark box
//  over a game.
static Color color_on_video(Kind kind, Color color){
    switch (kind){
    case Kind::Error:
        return Color(0xffff6060);
    case Kind::Warning:
        return COLOR_ORANGE;
    case Kind::Main:
        if (color == COLOR_BLUE || color == COLOR_DARK_BLUE){
            return Color(0xff66b3ff);
        }
        if (color == COLOR_GREEN2){
            return COLOR_GREEN;
        }
        if (color == COLOR_DARKCYAN){
            return COLOR_CYAN;
        }
        return color;
    case Kind::Stats:
        return COLOR_WHITE;
    case Kind::Never:
    case Kind::Detail:
        break;
    }
    return Color(0xffc0c0c0);
}


//
//  Which lines, and when
//

//  How long after its own line on the video a line of the log is still the same
//  news.
static constexpr WallDuration OWN_LINE_TIME = seconds(3);
static constexpr WallDuration STATS_PAUSE = seconds(30);
static constexpr WallDuration AGAIN_PAUSE = seconds(15);
static constexpr WallDuration AGAIN_PAUSE_MOST = seconds(120);
static constexpr WallDuration FORGET_AFTER = seconds(60);
static constexpr WallDuration HELD_BACK_PAUSE = seconds(5);

//  The words that say something, in lower case.
static std::vector<std::string> words_of(const std::string& text){
    static const std::vector<std::string> SMALL_WORDS{
        "the", "and", "for", "was", "are", "has", "had", "its", "from", "with", "this", "that", "will", "been",
    };
    std::vector<std::string> ret;
    std::string word;
    const auto end_word = [&]{
        const bool number = !word.empty() && word[0] >= '0' && word[0] <= '9';
        if ((number || word.size() >= 3) &&
            std::find(SMALL_WORDS.begin(), SMALL_WORDS.end(), word) == SMALL_WORDS.end() &&
            std::find(ret.begin(), ret.end(), word) == ret.end()
        ){
            ret.emplace_back(word);
        }
        word.clear();
    };
    for (char ch : text){
        if (ch >= 'A' && ch <= 'Z'){
            ch = (char)(ch - 'A' + 'a');
        }
        //  (Letters outside of ASCII are bytes of 0x80 and up.)
        if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || (unsigned char)ch >= 0x80){
            word += ch;
        }else{
            end_word();
        }
    }
    end_word();
    return ret;
}

//  The programs say the same thing in other words: "Got pidgey" on the video,
//  "Got for the POKeDEX: pidgey (caught)." in the log. A line of the log is the
//  same news when most words of the shorter of the two are in the other one. An
//  error may only go when nearly all of it is on the video.
static bool is_same_news(Kind kind, const std::string& line, const std::string& own_line){
    const std::vector<std::string> words = words_of(line);
    const std::vector<std::string> own_words = words_of(own_line);
    if (words.empty() || own_words.empty()){
        return line == own_line;
    }
    size_t common = 0;
    for (const std::string& word : words){
        common += std::find(own_words.begin(), own_words.end(), word) != own_words.end();
    }
    if (kind == Kind::Error || kind == Kind::Warning){
        return common * 4 >= words.size() * 3;
    }
    return common * 5 >= std::min(words.size(), own_words.size()) * 3;
}

bool MessageFilter::Budget::take(WallClock now){
    if (time.has_value() && now > *time){
        room = std::min(most, room + std::chrono::duration<double>(now - *time).count() * a_second);
    }
    time = now;
    if (room < 1){
        return false;
    }
    room -= 1;
    return true;
}

void MessageFilter::show(std::vector<OverlayLogLine>& rows, Kind kind, Color color, const std::string& text){
    for (std::string& row : make_rows(text, max_rows(kind))){
        rows.emplace_back(color_on_video(kind, color), std::move(row));
    }
}

bool MessageFilter::said_by_program(Kind kind, const std::string& text, WallClock now) const{
    for (const OwnLine& line : m_own){
        const WallDuration apart = now > line.time ? now - line.time : line.time - now;
        if (apart <= OWN_LINE_TIME && is_same_news(kind, text, line.text)){
            return true;
        }
    }
    return false;
}

void MessageFilter::own_line(const std::string& text, WallClock now){
    m_own.push_back({text, now});
    while (!m_own.empty() && (m_own.size() > 50 || m_own.front().time + OWN_LINE_TIME < now)){
        m_own.pop_front();
    }
}

void MessageFilter::held_back(size_t lines, WallClock now){
    if (lines == 0){
        return;
    }
    if (m_held_back == 0){
        m_held_back_time = now;
    }
    m_held_back += lines;
}

std::vector<OverlayLogLine> MessageFilter::add(Kind kind, Color color, const std::string& text, WallClock now){
    std::vector<OverlayLogLine> rows;
    if (kind == Kind::Never || text.empty()){
        return rows;
    }

    //  The newest counts are enough: poll() shows them.
    if (kind == Kind::Stats){
        m_stats = text == m_stats_shown ? "" : text;
        return rows;
    }

    if (said_by_program(kind, text, now)){
        return rows;
    }

    for (Seen& seen : m_seen){
        if (seen.text == text){
            seen.times++;
            seen.last = now;
            seen.again = true;
            return rows;
        }
    }

    Budget& budget = kind == Kind::Error ? m_errors : kind == Kind::Detail ? m_details : m_messages;
    if (!budget.take(now)){
        held_back(1, now);
        return rows;
    }

    if (m_seen.size() >= 40){
        m_seen.erase(std::min_element(m_seen.begin(), m_seen.end(), [](const Seen& a, const Seen& b){
            return a.last < b.last;
        }));
    }
    m_seen.push_back({kind, color, text, now, now, AGAIN_PAUSE, 1, false});
    show(rows, kind, color, text);
    return rows;
}

std::vector<OverlayLogLine> MessageFilter::poll(WallClock now, bool last){
    std::vector<OverlayLogLine> rows;
    if (!m_stats.empty() && (last || !m_stats_time.has_value() || now - *m_stats_time >= STATS_PAUSE)){
        show(rows, Kind::Stats, COLOR_WHITE, m_stats);
        m_stats_time = now;
        m_stats_shown = std::move(m_stats);
        m_stats.clear();
    }
    //  At the end only what the program had to say, not our own counts.
    if (last){
        return rows;
    }

    for (Seen& seen : m_seen){
        if (seen.again && now - seen.shown >= seen.pause){
            //  In front: the end of a long line is cut.
            show(rows, seen.kind, seen.color, "(x" + std::to_string(seen.times) + ") " + seen.text);
            seen.shown = now;
            seen.again = false;
            //  Less and less often, for a line that keeps coming.
            seen.pause = std::min(seen.pause * 2, AGAIN_PAUSE_MOST);
        }
    }
    std::erase_if(m_seen, [&](const Seen& seen){
        return !seen.again && now - seen.last >= FORGET_AFTER;
    });

    if (m_held_back > 0 && now - m_held_back_time.value_or(now) >= HELD_BACK_PAUSE){
        show(rows, Kind::Detail, Color(), "... " + std::to_string(m_held_back) + " more in the log");
        m_held_back = 0;
    }
    return rows;
}

bool MessageFilter::waiting() const{
    if (!m_stats.empty() || m_held_back > 0){
        return true;
    }
    return std::any_of(m_seen.begin(), m_seen.end(), [](const Seen& seen){ return seen.again; });
}


//
//  The lines of the global logger
//

//  Made once and never taken away: the logger may still be used while the
//  program closes.
class LogListener final : public Logger{
public:
    using Logger::log;

    static LogListener& instance(){
        static LogListener& listener = []() -> LogListener&{
            LogListener* ret = new LogListener();
            global_multi_logger().add_listener(*ret);
            return *ret;
        }();
        return listener;
    }

    void add(ConsoleMessages& console){
        WriteSpinLock lg(m_lock, nullptr);
        m_consoles.emplace_back(&console);
        m_count.store(m_consoles.size(), std::memory_order_release);
    }
    //  After this no thread is in console.push() any more.
    void remove(ConsoleMessages& console){
        WriteSpinLock lg(m_lock, nullptr);
        std::erase(m_consoles, &console);
        m_count.store(m_consoles.size(), std::memory_order_release);
    }

    void program_error(const std::string& message){
        if (!is_shown(VIDEO_MESSAGES(), Kind::Error)){
            return;
        }
        ReadSpinLock lg(m_lock, nullptr);
        for (ConsoleMessages* console : m_consoles){
            console->push(Kind::Error, COLOR_RED, message);
        }
    }

    //  On the thread that writes the line. Nothing here writes in the log.
    virtual void log(const std::string& msg, Color color, LogLevel log_level) override{
        if (m_count.load(std::memory_order_acquire) == 0){
            return;
        }
        const VideoMessageLevel level = VIDEO_MESSAGES();
        if (level == VideoMessageLevel::Off){
            return;
        }
        const TaggedLine line = read_tags(msg);
        if (line.from == TaggedLine::From::Other){
            return;
        }
        const Kind kind = kind_of(line.text, color, log_level);
        if (!is_shown(level, kind)){
            return;
        }
        ReadSpinLock lg(m_lock, nullptr);
        for (ConsoleMessages* console : m_consoles){
            if (line.from == TaggedLine::From::Program || line.console == console->console_number()){
                console->push(kind, color, line.text);
            }
        }
    }

private:
    std::atomic<size_t> m_count = 0;
    SpinLock m_lock;
    std::vector<ConsoleMessages*> m_consoles;
};


void program_error(const std::string& message){
    //  (Most reasons were in the log just before: the same line again is not
    //  shown again, see MessageFilter.)
    LogListener::instance().program_error(message);
}


//
//  One console
//

//  Long enough for the program's own line on the video about the same thing,
//  which it often writes just after the one in the log.
static constexpr milliseconds GATHER = milliseconds(250);
static constexpr size_t QUEUE_SIZE = 300;

ConsoleMessages::~ConsoleMessages(){
    stop();
}
ConsoleMessages::ConsoleMessages(size_t console_number, VideoOverlaySession& overlay)
    : m_console_number(console_number)
    , m_overlay(overlay)
    , m_thread(GlobalThreadPools::unlimited_normal().dispatch_now_blocking([this]{ run(); }))
{
    try{
        turn_log_on();
        m_overlay.add_content_listener(*this);
        VIDEO_MESSAGES().add_listener(*this);
        LogListener::instance().add(*this);
    }catch (...){
        stop();
        throw;
    }
}
void ConsoleMessages::stop(){
    LogListener::instance().remove(*this);
    VIDEO_MESSAGES().remove_listener(*this);
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_stopping = true;
    }
    m_cv.notify_all();
    //  It puts the last lines on the video first.
    m_thread.wait_and_ignore_exceptions();
    m_overlay.remove_content_listener(*this);
}

//  A level above the first one was picked by the player, who then wants to see
//  it. "Log" is off in a new program, so off alone does not say that the player
//  turned it off.
void ConsoleMessages::turn_log_on(){
    const VideoMessageLevel level = VIDEO_MESSAGES();
    if (
        (level == VideoMessageLevel::Important || level == VideoMessageLevel::Everything) &&
        !m_overlay.enabled_log() && !m_overlay.log_turned_off()
    ){
        m_overlay.set_enabled_log(true);
    }
}
void ConsoleMessages::on_config_value_changed(void* object){
    turn_log_on();
}

void ConsoleMessages::on_overlay_update_log(const std::shared_ptr<const std::vector<OverlayLogLine>>& lines){
    if (lines == nullptr || lines->empty() || VIDEO_MESSAGES() == VideoMessageLevel::Off){
        return;
    }
    std::lock_guard<Mutex> lg(m_lock);
    if (m_delivering == std::this_thread::get_id()){
        return;
    }
    if (m_own_lines.size() >= 50){
        m_own_lines.pop_front();
    }
    m_own_lines.push_back({lines->front().message, current_time()});
}

void ConsoleMessages::push(Kind kind, Color color, std::string_view text){
    {
        std::lock_guard<Mutex> lg(m_lock);
        if (m_queue.size() >= QUEUE_SIZE){
            m_lost++;
            return;
        }
        m_queue.push_back({kind, color, std::string(text)});
    }
    m_cv.notify_all();
}

void ConsoleMessages::run() noexcept{
    try{
        std::unique_lock<Mutex> lg(m_lock);
        while (!m_stopping){
            const auto work = [this]{ return m_stopping || !m_queue.empty(); };
            if (m_filter.waiting()){
                m_cv.wait_for(lg, seconds(1), work);
            }else{
                m_cv.wait(lg, work);
            }
            if (!m_queue.empty()){
                m_cv.wait_for(lg, GATHER, [this]{ return m_stopping; });
            }
            deliver(lg, false);
        }
        deliver(lg, true);
    }catch (...){
        //  No memory: the program goes on without messages on the video.
    }
}

void ConsoleMessages::deliver(std::unique_lock<Mutex>& lock, bool last){
    std::deque<Line> lines;
    lines.swap(m_queue);
    std::deque<OwnLine> own_lines;
    own_lines.swap(m_own_lines);
    const size_t lost = m_lost;
    m_lost = 0;
    m_delivering = std::this_thread::get_id();
    lock.unlock();

    const VideoMessageLevel level = VIDEO_MESSAGES();
    const WallClock now = current_time();
    std::vector<OverlayLogLine> rows;
    for (const OwnLine& line : own_lines){
        m_filter.own_line(line.text, line.time);
    }
    const auto put = [&](std::vector<OverlayLogLine> more){
        rows.insert(rows.end(), std::make_move_iterator(more.begin()), std::make_move_iterator(more.end()));
    };
    for (const Line& line : lines){
        //  The player may have turned it down since.
        if (is_shown(level, line.kind)){
            put(m_filter.add(line.kind, line.color, clean_text(line.text, line.kind), now));
        }
    }
    if (level == VideoMessageLevel::Off){
        m_filter = MessageFilter();
    }else{
        m_filter.held_back(lost, now);
        put(m_filter.poll(now, last));
    }
    for (OverlayLogLine& row : rows){
        m_overlay.add_log(std::move(row.message), row.color);
    }

    lock.lock();
    m_delivering = std::thread::id();
}


//
//  The menu
//

namespace{

class LevelItems final : public QObject, private ConfigOption::Listener{
public:
    LevelItems(CheckboxDropdown& menu, VideoOverlaySession& overlay)
        : QObject(&menu)
    {
        //  (The values of a list stay English, as the rest of this menu does.)
        for (const auto& [level, text] : {
            std::pair<VideoMessageLevel, const char*>{VideoMessageLevel::Errors, "Log: Errors only"},
            std::pair<VideoMessageLevel, const char*>{VideoMessageLevel::Important, "Log: Important"},
            std::pair<VideoMessageLevel, const char*>{VideoMessageLevel::Everything, "Log: Everything"},
        }){
            CheckboxDropdownItem* item = menu.addItem(text);
            m_items.emplace_back(level, item);
            connect(
                item, &CheckboxDropdownItem::checkStateChanged,
                this, [this, &overlay, wanted = level](Qt::CheckState state){
                    if (state != Qt::Checked){
                        VIDEO_MESSAGES().set(VideoMessageLevel::Off);
                    }else{
                        VIDEO_MESSAGES().set(wanted);
                        overlay.set_enabled_log(true);
                    }
                    show_level();
                }
            );
        }
        show_level();
        //  The list is as wide as its button, which is made for shorter names.
        menu.view()->setMinimumWidth(menu.view()->sizeHintForColumn(0) + 24);
        VIDEO_MESSAGES().add_listener(*this);
    }
    ~LevelItems(){
        VIDEO_MESSAGES().remove_listener(*this);
    }

private:
    virtual void on_config_value_changed(void* object) override{
        QMetaObject::invokeMethod(this, [this]{ show_level(); }, Qt::QueuedConnection);
    }
    void show_level(){
        const VideoMessageLevel level = VIDEO_MESSAGES();
        for (const auto& [wanted, item] : m_items){
            item->setChecked(wanted == level);
        }
    }

    std::vector<std::pair<VideoMessageLevel, CheckboxDropdownItem*>> m_items;
};

}

void add_levels(CheckboxDropdown& menu, VideoOverlaySession& overlay){
    //  The menu owns it.
    new LevelItems(menu, overlay);
}



}
}
}

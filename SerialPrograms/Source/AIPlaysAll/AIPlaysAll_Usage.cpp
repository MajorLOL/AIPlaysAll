/*  AIPlaysAll Usage: where the processor goes
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <mutex>
#include <set>
#include <thread>
#include <QDateTime>
#include <QFile>
#include <QJsonArray>
#include <QWidget>
#include "Common/Cpp/Concurrency/Thread.h"
#include "AIPlaysAll_DirectStream.h"
#include "AIPlaysAll_InstancePaths.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_SteadyFile.h"
#include "AIPlaysAll_Usage.h"

#if defined(_WIN32)
#include <Windows.h>
#include <TlHelp32.h>
#else
#include <pthread.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif
#if defined(__linux__)
#include <filesystem>
#include <fstream>
#include <sstream>
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

constexpr size_t PARTS = (size_t)UsagePart::COUNT;
constexpr size_t MINUTE_SAMPLES = 6;        //  a sample every 10 s
constexpr size_t RECENT_SAMPLES = 60;       //  10 minutes
constexpr const char* NO_NAME = "Threads without a name (Qt and Windows: the video, the sound, the graphics card)";

struct PartText{
    const char* code;
    const char* name;
    const char* short_name;
};
const PartText PART_TEXTS[PARTS] = {
    {"window",          "Drawing the window",                       "drawing"},
    {"page_picture",    "The picture on the page of a game",        "page picture"},
    {"program_picture", "Card frames made ready for the program",   "frames for the program"},
    {"checks",          "The program's checks on the picture",      "picture checks"},
    {"text",            "Reading text (OCR)",                       "reading text"},
    {"text_phone",      "Reading text of the phone (tesseract, a process of its own)", "reading phone text"},
    {"history",         "Video kept for error reports and shiny clips", "error video"},
    {"phone_pictures",  "Phone pictures unpacked",                  "phone pictures"},
    {"card_feed",       "The card's picture for another installation", "card picture shared"},
    {"status",          "Status and miniature for the installations", "status"},
    {"watch",           "Run health and this meter",                "run health"},
    {"stream_picture",  "Direct stream: the game's picture scaled", "stream picture"},
    {"stream_scene",    "Direct stream: overlay and chat drawn",    "stream overlay"},
    {"stream_encode",   "Direct stream: H.264 and AAC encoded (waiting for the graphics chip included)", "stream encoding"},
    {"stream_send",     "Direct stream: sent to Twitch (FLV/RTMPS, waiting for the network included)", "stream sending"},
};

std::atomic<int64_t> g_busy_ns[PARTS];
std::atomic<uint64_t> g_calls[PARTS];

int64_t steady_ns(){
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

uint64_t current_thread_id(){
#if defined(_WIN32)
    return (uint64_t)GetCurrentThreadId();
#elif defined(__linux__)
    return (uint64_t)syscall(SYS_gettid);
#else
    return 0;
#endif
}

//  The names that the program gave its threads.
std::mutex& names_lock(){
    static std::mutex lock;
    return lock;
}
std::map<uint64_t, std::string>& names(){
    static std::map<uint64_t, std::string>* map = new std::map<uint64_t, std::string>();
    return *map;
}

#if defined(_WIN32)
//  SetThreadDescription / GetThreadDescription: Windows 10 1607 and newer.
//  Looked up, not linked: an older Windows still starts the program.
using SetDescription = HRESULT (WINAPI*)(HANDLE, PCWSTR);
using GetDescription = HRESULT (WINAPI*)(HANDLE, PWSTR*);
SetDescription set_description(){
    static SetDescription function = (SetDescription)(void*)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "SetThreadDescription");
    return function;
}
GetDescription get_description(){
    static GetDescription function = (GetDescription)(void*)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetThreadDescription");
    return function;
}
double filetime_seconds(const FILETIME& time){
    return (double)(((uint64_t)time.dwHighDateTime << 32) | time.dwLowDateTime) / 1e7;
}

//  NtGetNextThread: from one thread of a process to the next (Windows Vista and
//  newer; not in Windows' headers).
using NextThread = LONG (WINAPI*)(HANDLE process, HANDLE thread, ACCESS_MASK access, ULONG attributes, ULONG flags, HANDLE* next);
NextThread next_thread(){
    static NextThread function = (NextThread)(void*)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtGetNextThread");
    return function;
}

using LookAtThread = std::function<void(HANDLE thread, DWORD id)>;

//  Every thread of this program that runs. False: this way does not work here.
bool each_thread_by_next(const LookAtThread& look){
    const NextThread next = next_thread();
    if (next == nullptr){
        return false;
    }
    bool any = false;
    HANDLE thread = nullptr;
    for (;;){
        HANDLE after = nullptr;
        const LONG status = next(GetCurrentProcess(), thread, THREAD_QUERY_LIMITED_INFORMATION, 0, 0, &after);
        if (thread != nullptr){
            CloseHandle(thread);
        }
        if (status < 0 || after == nullptr){
            return any;
        }
        thread = after;
        //  (One that has ended stays in the list as long as somebody holds it.)
        DWORD code = 0;
        if (GetExitCodeThread(thread, &code) && code != STILL_ACTIVE){
            continue;
        }
        any = true;
        look(thread, GetThreadId(thread));
    }
}
//  The same from the list of all threads of the PC. That is a few thousand, each
//  copied by a call of its own: 60 ms of processor time (i5-9500T), and every
//  ten seconds that was more than all the rest of this meter.
void each_thread_by_list(const LookAtThread& look){
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snapshot == INVALID_HANDLE_VALUE){
        return;
    }
    const DWORD self = GetCurrentProcessId();
    THREADENTRY32 entry;
    entry.dwSize = (DWORD)sizeof(entry);
    if (Thread32First(snapshot, &entry)){
        do{
            if (entry.th32OwnerProcessID == self){
                HANDLE thread = OpenThread(THREAD_QUERY_LIMITED_INFORMATION, FALSE, entry.th32ThreadID);
                if (thread != nullptr){
                    look(thread, entry.th32ThreadID);
                    CloseHandle(thread);
                }
            }
            entry.dwSize = (DWORD)sizeof(entry);
        }while (Thread32Next(snapshot, &entry));
    }
    CloseHandle(snapshot);
}
void each_thread(const LookAtThread& look){
    if (!each_thread_by_next(look)){
        each_thread_by_list(look);
    }
}
#endif

//  Every thread of this program, with its processor time and its name.
std::vector<UsageThread> program_threads(){
    std::vector<UsageThread> out;
    std::map<uint64_t, std::string> given;
    {
        std::lock_guard<std::mutex> lg(names_lock());
        given = names();
    }
#if defined(_WIN32)
    each_thread([&](HANDLE thread, DWORD id){
        FILETIME created, exited, kernel, user;
        if (!GetThreadTimes(thread, &created, &exited, &kernel, &user)){
            return;
        }
        UsageThread item;
        item.id = (uint64_t)id;
        item.cpu = filetime_seconds(kernel) + filetime_seconds(user);
        auto iter = given.find(item.id);
        if (iter != given.end()){
            item.name = iter->second;
        }else if (GetDescription get = get_description()){
            PWSTR text = nullptr;
            if (SUCCEEDED(get(thread, &text)) && text != nullptr){
                item.name = QString::fromWCharArray(text).trimmed().toStdString();
                LocalFree(text);
            }
        }
        out.push_back(std::move(item));
    });
#elif defined(__linux__)
    const double ticks = (double)sysconf(_SC_CLK_TCK);
    std::error_code error;
    for (std::filesystem::directory_iterator it("/proc/self/task", error), end; !error && it != end; it.increment(error)){
        const std::string folder = it->path().string();
        std::ifstream stat(folder + "/stat");
        std::string text((std::istreambuf_iterator<char>(stat)), std::istreambuf_iterator<char>());
        const size_t close = text.rfind(')');
        if (close == std::string::npos){
            continue;
        }
        std::istringstream fields(text.substr(close + 2));
        std::string field;
        double user = 0, system = 0;
        for (int c = 3; c <= 15 && (fields >> field); c++){
            if (c == 14){
                user = std::atof(field.c_str());
            }else if (c == 15){
                system = std::atof(field.c_str());
            }
        }
        UsageThread item;
        item.id = (uint64_t)std::atoll(it->path().filename().string().c_str());
        item.cpu = (user + system) / ticks;
        auto iter = given.find(item.id);
        if (iter != given.end()){
            item.name = iter->second;
        }else{
            std::ifstream comm(folder + "/comm");
            std::getline(comm, item.name);
        }
        out.push_back(std::move(item));
    }
#endif
    return out;
}

std::string fixed1(double value){
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.1f", value);
    return buffer;
}
//  "40 s", "10 min".
QString span_text(double seconds){
    return seconds < 120
        ? QString::number((int)std::lround(seconds)) + " s"
        : QString::number((int)std::lround(seconds / 60.0)) + " min";
}
QString pct_text(double value){
    return QString::fromStdString(fixed1(value)) + "%";
}

//  The book of this program, and the time of its last sample.
struct Meter{
    std::mutex lock;
    UsageBook book;
};
Meter& meter(){
    static Meter* instance = new Meter();
    return *instance;
}

}


const char* const STREAM_THREAD_NAME = "Stream without OBS";


const char* usage_part_name(UsagePart part){
    const size_t index = (size_t)part;
    return index < PARTS ? PART_TEXTS[index].name : "?";
}
const char* usage_part_code(UsagePart part){
    const size_t index = (size_t)part;
    return index < PARTS ? PART_TEXTS[index].code : "?";
}
const char* usage_part_short(UsagePart part){
    const size_t index = (size_t)part;
    return index < PARTS ? PART_TEXTS[index].short_name : "?";
}


UsageScope::UsageScope(UsagePart part) noexcept
    : m_part(part)
    , m_start(steady_ns())
{}
UsageScope::~UsageScope(){
    const size_t index = (size_t)m_part;
    if (index >= PARTS){
        return;
    }
    g_busy_ns[index].fetch_add(std::max<int64_t>(0, steady_ns() - m_start), std::memory_order_relaxed);
    g_calls[index].fetch_add(1, std::memory_order_relaxed);
}

void usage_add(UsagePart part, double seconds, uint64_t calls) noexcept{
    const size_t index = (size_t)part;
    if (index >= PARTS || !(seconds >= 0)){
        return;
    }
    g_busy_ns[index].fetch_add((int64_t)(seconds * 1e9), std::memory_order_relaxed);
    g_calls[index].fetch_add(calls, std::memory_order_relaxed);
}

void usage_name_thread(const char* name) noexcept{
    if (name == nullptr){
        return;
    }
    try{
        const uint64_t id = current_thread_id();
        {
            std::lock_guard<std::mutex> lg(names_lock());
            names()[id] = name;
        }
#if defined(_WIN32)
        if (SetDescription set = set_description()){
            const std::wstring wide = QString::fromUtf8(name).toStdWString();
            (void)set(GetCurrentThread(), wide.c_str());
        }
#elif defined(__linux__)
        //  Linux keeps 15 characters.
        const std::string short_name = std::string(name).substr(0, 15);
        (void)pthread_setname_np(pthread_self(), short_name.c_str());
#endif
    }catch (...){}
}

UsageProcess::UsageProcess(int64_t pid) noexcept{
#if defined(_WIN32)
    if (pid > 0){
        m_handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD)pid);
    }
#else
    (void)pid;
#endif
}
UsageProcess::~UsageProcess(){
#if defined(_WIN32)
    if (m_handle != nullptr){
        CloseHandle((HANDLE)m_handle);
    }
#endif
}
double UsageProcess::seconds() const noexcept{
#if defined(_WIN32)
    FILETIME created, exited, kernel, user;
    if (m_handle != nullptr && GetProcessTimes((HANDLE)m_handle, &created, &exited, &kernel, &user)){
        return filetime_seconds(kernel) + filetime_seconds(user);
    }
#endif
    return -1;
}

int64_t usage_thread_count(){
#if defined(_WIN32)
    int64_t count = 0;
    each_thread([&](HANDLE, DWORD){
        count++;
    });
    return count > 0 ? count : -1;
#elif defined(__linux__)
    std::ifstream status("/proc/self/status");
    std::string line;
    while (std::getline(status, line)){
        if (line.rfind("Threads:", 0) == 0){
            return std::atoll(line.c_str() + 8);
        }
    }
    return -1;
#else
    return -1;
#endif
}

bool window_on_screen(QWidget* widget){
    if (widget == nullptr || !widget->isVisible()){
        return false;
    }
    QWidget* window = widget->window();
    if (window == nullptr || window->isMinimized()){
        return false;
    }
#if defined(_WIN32)
    //  Visible only when its parents are (a window put in the main window is
    //  a child of a window of that process: AIPlaysAll_Embed.h).
    HWND handle = (HWND)window->winId();
    if (handle == nullptr || !IsWindowVisible(handle)){
        return false;
    }
    HWND root = GetAncestor(handle, GA_ROOT);
    if (root != nullptr && IsIconic(root)){
        return false;
    }
#endif
    return true;
}


//  ---- the book

std::string UsageBook::group_of(const UsageThread& thread){
    if (thread.name.empty()){
        return NO_NAME;
    }
    return thread.name;
}
double UsageBook::pct(double seconds, double elapsed, size_t cores) const{
    if (elapsed <= 0 || cores == 0){
        return 0;
    }
    return seconds * 100.0 / (elapsed * (double)cores);
}

void UsageBook::add(
    double elapsed, size_t cores, double program_cpu, double pc_cpu,
    const UsageCounters& counters, const std::vector<UsageThread>& threads
){
    cores = std::max<size_t>(1, cores);
    //  The first call only sets where the counting starts: what came before
    //  (the start of the program) is not a part of 10 seconds.
    if (!m_have_counters){
        m_have_counters = true;
        m_last_counters = counters;
        m_last_threads.clear();
        for (const UsageThread& thread : threads){
            m_last_threads[thread.id] = thread.cpu;
        }
        return;
    }
    Sample sample;
    sample.elapsed = std::max(0.001, elapsed);
    sample.cores = cores;
    sample.program_cpu = program_cpu;
    sample.pc_cpu = pc_cpu;
    for (size_t c = 0; c < PARTS; c++){
        sample.busy[c] = std::max(0.0, counters.busy[c] - m_last_counters.busy[c]);
        sample.calls[c] = counters.calls[c] >= m_last_counters.calls[c] ? counters.calls[c] - m_last_counters.calls[c] : 0;
    }
    m_last_counters = counters;

    std::map<uint64_t, double> now;
    for (const UsageThread& thread : threads){
        now[thread.id] = thread.cpu;
        auto iter = m_last_threads.find(thread.id);
        //  A thread that is new started in these 10 seconds: all its time is of them.
        const double before = iter == m_last_threads.end() ? 0 : iter->second;
        const double used = std::max(0.0, thread.cpu - before);
        sample.threads[group_of(thread)] += used;
    }
    m_last_threads = std::move(now);

    m_count++;
    m_recent.push_back(sample);
    while (m_recent.size() > RECENT_SAMPLES){
        m_recent.pop_front();
    }
    m_all.elapsed += sample.elapsed;
    m_all.cores = cores;
    for (size_t c = 0; c < PARTS; c++){
        m_all.busy[c] += sample.busy[c];
        m_all.calls[c] += sample.calls[c];
    }
    for (const auto& item : sample.threads){
        m_all.threads[item.first] += item.second;
    }
    if (program_cpu >= 0){
        m_program_all += program_cpu * sample.elapsed;
        m_program_seconds += sample.elapsed;
    }
    if (pc_cpu >= 0){
        m_pc_all += pc_cpu * sample.elapsed;
        m_pc_seconds += sample.elapsed;
    }
}

namespace{

//  The sum of the last "count" samples (all of the recent ones: SIZE_MAX).
template <typename Samples, typename Value>
double sum_last(const Samples& samples, size_t count, Value value){
    double sum = 0;
    size_t taken = 0;
    for (auto it = samples.rbegin(); it != samples.rend() && taken < count; ++it, taken++){
        sum += value(*it);
    }
    return sum;
}

}

std::vector<UsageBook::Row> UsageBook::part_rows() const{
    std::vector<Row> rows;
    if (m_recent.empty()){
        return rows;
    }
    const Sample& last = m_recent.back();
    const double recent_elapsed = sum_last(m_recent, SIZE_MAX, [](const Sample& s){ return s.elapsed; });
    for (size_t c = 0; c < PARTS; c++){
        if (m_all.busy[c] <= 0 && m_all.calls[c] == 0){
            continue;
        }
        Row row;
        row.name = usage_part_name((UsagePart)c);
        row.last = pct(last.busy[c], last.elapsed, last.cores);
        const double busy = sum_last(m_recent, SIZE_MAX, [c](const Sample& s){ return s.busy[c]; });
        const double calls = sum_last(m_recent, SIZE_MAX, [c](const Sample& s){ return (double)s.calls[c]; });
        row.recent = pct(busy, recent_elapsed, last.cores);
        row.all = pct(m_all.busy[c], m_all.elapsed, m_all.cores);
        row.calls = recent_elapsed > 0 ? calls / recent_elapsed : 0;
        row.ms_each = calls > 0 ? busy * 1000.0 / calls : 0;
        rows.push_back(row);
    }
    std::stable_sort(rows.begin(), rows.end(), [](const Row& a, const Row& b){ return a.recent > b.recent; });
    return rows;
}

std::vector<UsageBook::Row> UsageBook::thread_rows() const{
    std::vector<Row> rows;
    if (m_recent.empty()){
        return rows;
    }
    const Sample& last = m_recent.back();
    const double recent_elapsed = sum_last(m_recent, SIZE_MAX, [](const Sample& s){ return s.elapsed; });
    for (const auto& item : m_all.threads){
        const std::string& group = item.first;
        Row row;
        row.name = QString::fromStdString(group);
        auto in_last = last.threads.find(group);
        row.last = in_last == last.threads.end() ? 0 : pct(in_last->second, last.elapsed, last.cores);
        const double recent = sum_last(m_recent, SIZE_MAX, [&group](const Sample& s){
            auto iter = s.threads.find(group);
            return iter == s.threads.end() ? 0.0 : iter->second;
        });
        row.recent = pct(recent, recent_elapsed, last.cores);
        row.all = pct(item.second, m_all.elapsed, m_all.cores);
        rows.push_back(row);
    }
    std::stable_sort(rows.begin(), rows.end(), [](const Row& a, const Row& b){ return a.recent > b.recent; });
    return rows;
}

QStringList UsageBook::report_lines() const{
    QStringList out;
    if (m_recent.empty()){
        return out;
    }
    const Sample& last = m_recent.back();
    const double recent_elapsed = sum_last(m_recent, SIZE_MAX, [](const Sample& s){ return s.elapsed; });
    const auto three = [](double a, double b, double c){
        return pct_text(a) + " / " + pct_text(b) + " / " + pct_text(c);
    };
    const auto span = [](double seconds){
        return seconds < 120
            ? QString::number((int)std::lround(seconds)) + " s"
            : QString::number((int)std::lround(seconds / 60.0)) + " min";
    };
    out << "Every number is a part of the whole PC (" + QString::number((qulonglong)last.cores) +
        " logical cores = 100%): the last 10 s / the last " + span(recent_elapsed) +
        " / since the start (" + span(m_all.elapsed) + ").";
    //  The program and the PC: the weighted average of the samples that had a number.
    const auto average = [](const std::deque<Sample>& samples, bool program){
        double sum = 0, seconds = 0;
        for (const Sample& s : samples){
            const double value = program ? s.program_cpu : s.pc_cpu;
            if (value >= 0){
                sum += value * s.elapsed;
                seconds += s.elapsed;
            }
        }
        return seconds > 0 ? sum / seconds : -1.0;
    };
    const double program_recent = average(m_recent, true);
    if (program_recent >= 0 && last.program_cpu >= 0){
        out << "- This program: " + three(last.program_cpu, program_recent, m_program_seconds > 0 ? m_program_all / m_program_seconds : 0);
    }
    const double pc_recent = average(m_recent, false);
    if (pc_recent >= 0 && last.pc_cpu >= 0){
        out << "- The whole PC: " + three(last.pc_cpu, pc_recent, m_pc_seconds > 0 ? m_pc_all / m_pc_seconds : 0);
    }
    const QString room_text = room_line();
    if (!room_text.isEmpty()){
        out << "- " + room_text;
    }
    out << stream_lines();

    out << "By part (the time of the work itself; reading text during a check counts in both):";
    const std::vector<Row> parts = part_rows();
    if (parts.empty()){
        out << "- (nothing measured yet)";
    }
    for (const Row& row : parts){
        QString line = "- " + row.name + ": " + three(row.last, row.recent, row.all);
        if (row.calls > 0){
            line += " (" + QString::fromStdString(fixed1(row.calls)) + " a second, " +
                QString::fromStdString(fixed1(row.ms_each)) + " ms each)";
        }
        out << line;
    }

    out << "By thread (the processor time of each thread; threads with the same name added up):";
    const std::vector<Row> threads = thread_rows();
    size_t shown = 0;
    double rest_last = 0, rest_recent = 0, rest_all = 0;
    for (const Row& row : threads){
        if (shown < 12 && (row.recent >= 0.05 || row.all >= 0.05)){
            out << "- " + row.name + ": " + three(row.last, row.recent, row.all);
            shown++;
        }else{
            rest_last += row.last;
            rest_recent += row.recent;
            rest_all += row.all;
        }
    }
    if (rest_recent > 0 || rest_all > 0){
        out << "- All other threads: " + three(rest_last, rest_recent, rest_all);
    }
    return out;
}

void UsageBook::add_stream(const UsageStream& stream){
    if (m_recent.empty()){
        m_last_stream = stream;
        return;
    }
    Sample& sample = m_recent.back();
    sample.stream = stream;
    //  A new stream starts its counts at 0 again.
    const bool same = m_last_stream.on && stream.frames >= m_last_stream.frames && stream.late >= m_last_stream.late;
    sample.stream_frames = stream.on ? (same ? stream.frames - m_last_stream.frames : stream.frames) : 0;
    sample.stream_late = stream.on ? (same ? stream.late - m_last_stream.late : stream.late) : 0;
    m_last_stream = stream;
}

QStringList UsageBook::stream_lines() const{
    QStringList out;
    bool ran = false;
    for (const Sample& s : m_recent){
        ran = ran || s.stream.on;
    }
    if (!ran){
        return out;
    }
    const Sample& last = m_recent.back();
    const UsageStream& now = last.stream;
    const double recent_elapsed = sum_last(m_recent, SIZE_MAX, [](const Sample& s){ return s.elapsed; });
    const auto three = [](double a, double b, double c){
        return pct_text(a) + " / " + pct_text(b) + " / " + pct_text(c);
    };
    QString title = "Direct stream";
    if (now.on){
        const int64_t minutes = now.live_ms / 60000;
        title += QString(now.live ? " (live " : " (reconnecting, ") +
            (minutes >= 60 ? QString::number(minutes / 60) + " h " : QString()) +
            QString::number(minutes % 60) + " min";
        if (!now.encoder.isEmpty()){
            title += ", H.264 on " + now.encoder;
        }
        title += ")";
    }else{
        title += " (stopped in the last 10 minutes)";
    }
    out << title + ":";

    //  The thread's own processor time: the truth of what it costs.
    for (const Row& row : thread_rows()){
        if (row.name == STREAM_THREAD_NAME){
            out << "- Its thread \"" + row.name + "\": " + three(row.last, row.recent, row.all) +
                " of the PC (Windows' encoder may add a little in threads without a name).";
            break;
        }
    }

    //  The steps of one picture, in that thread.
    const double frames = sum_last(m_recent, SIZE_MAX, [](const Sample& s){ return (double)s.stream_frames; });
    if (frames > 0){
        const UsagePart steps[] = {UsagePart::STREAM_PICTURE, UsagePart::STREAM_SCENE, UsagePart::STREAM_ENCODE, UsagePart::STREAM_SEND};
        const char* step_names[] = {"picture scaled", "overlay and chat", "H.264 and AAC", "sent"};
        QString line = "- Each picture in its thread (the last 10 min): ";
        double total = 0;
        for (size_t c = 0; c < 4; c++){
            const size_t index = (size_t)steps[c];
            const double ms = sum_last(m_recent, SIZE_MAX, [index](const Sample& s){ return s.busy[index]; }) * 1000.0 / frames;
            total += ms;
            line += QString(c == 0 ? "" : ", ") + step_names[c] + " " + QString::fromStdString(fixed1(ms)) + " ms";
        }
        line += " = " + QString::fromStdString(fixed1(total)) + " ms";
        const int target = now.target_fps > 0 ? now.target_fps : 0;
        if (target > 0){
            const double budget = 1000.0 / target;
            line += " of the " + QString::fromStdString(fixed1(budget)) + " ms a picture may take (" +
                QString::number((int)std::lround(total * 100.0 / budget)) + "%)";
        }
        out << line + ".";
    }

    if (now.on){
        QString line = "- To the server now: " + QString::fromStdString(fixed1(now.fps));
        if (now.target_fps > 0){
            line += " of " + QString::number(now.target_fps);
        }
        line += " fps, " + QString::number((int)std::lround(now.kbps));
        if (now.target_kbps > 0){
            line += " of " + QString::number(now.target_kbps);
        }
        out << line + " kbps (video; the last few seconds).";
    }

    const double late = sum_last(m_recent, SIZE_MAX, [](const Sample& s){ return (double)s.stream_late; });
    QString line = "- Pictures left out (encoder or network too slow): " + QString::number((qulonglong)late) +
        " in the last " + span_text(recent_elapsed);
    if (frames + late > 0){
        line += " (" + QString::fromStdString(fixed1(late * 100.0 / (frames + late))) + "%)";
    }
    if (now.on){
        line += ", " + QString::number((qulonglong)now.late) + " of " +
            QString::number((qulonglong)(now.frames + now.late)) + " since this stream started";
    }
    out << line + ".";
    return out;
}

QString UsageBook::room_line() const{
    if (m_recent.empty()){
        return QString();
    }
    double sum = 0, seconds = 0, peak = -1;
    for (const Sample& s : m_recent){
        if (s.pc_cpu >= 0){
            sum += s.pc_cpu * s.elapsed;
            seconds += s.elapsed;
            peak = std::max(peak, s.pc_cpu);
        }
    }
    if (seconds <= 0){
        return QString();
    }
    const double average = sum / seconds;
    const double spare = std::max(0.0, 100.0 - average);
    const size_t cores = m_recent.back().cores;
    QString line = "Room left: about " + QString::number((int)std::lround(spare)) + "% of the PC (" +
        QString::fromStdString(fixed1(spare * (double)cores / 100.0)) + " of " + QString::number((qulonglong)cores) +
        " logical cores) on average the last " + span_text(seconds) +
        "; the busiest 10 s left " + QString::number((int)std::lround(std::max(0.0, 100.0 - peak))) + "%. ";

    bool streamed = false;
    double frames = 0, late = 0;
    for (const Sample& s : m_recent){
        streamed = streamed || s.stream.on;
        frames += (double)s.stream_frames;
        late += (double)s.stream_late;
    }
    const bool dropping = streamed && late > 0 && late * 100.0 / std::max(1.0, frames + late) >= 0.5;
    if (dropping && peak >= 95){
        line += "No room: the PC was full and the stream left out pictures (choose 720p30, or close an installation).";
    }else if (dropping){
        line += "The stream left out pictures while the PC had room: the network or the encoder is the bottleneck, not the processor.";
    }else if (average >= 85 || peak >= 95){
        line += streamed
            ? "Tight: the stream keeps up, but a heavy moment can make it leave out pictures."
            : "Tight: little room for a stream or another installation.";
    }else{
        line += streamed
            ? "Enough: the stream keeps up with room to spare."
            : "Enough room for the stream (720p30 takes the least).";
    }
    return line;
}

std::string UsageBook::log_line() const{
    if (m_recent.empty()){
        return std::string();
    }
    std::string line = "Where the processor goes (the last 10 minutes, of the whole PC):";
    const std::vector<Row> parts = part_rows();
    size_t c = 0;
    for (const Row& row : parts){
        if (c >= 5 || row.recent < 0.1){
            break;
        }
        line += (c == 0 ? " " : ", ") + row.name.toStdString() + " " + fixed1(row.recent) + "%";
        c++;
    }
    if (c == 0){
        line += " no part above 0.1%";
    }
    line += ". Threads:";
    const std::vector<Row> threads = thread_rows();
    c = 0;
    for (const Row& row : threads){
        if (c >= 4 || row.recent < 0.1){
            break;
        }
        line += (c == 0 ? " " : ", ") + row.name.toStdString() + " " + fixed1(row.recent) + "%";
        c++;
    }
    return line + ".";
}

QString UsageBook::largest_part() const{
    UsagePart part = UsagePart::WINDOW;
    double percent = 0;
    if (!largest(part, percent)){
        return QString();
    }
    return QString(usage_part_name(part)) + " " + QString::number((int)std::lround(percent)) + "%";
}
bool UsageBook::largest(UsagePart& part, double& percent) const{
    if (m_recent.empty()){
        return false;
    }
    const double elapsed = sum_last(m_recent, MINUTE_SAMPLES, [](const Sample& s){ return s.elapsed; });
    const size_t cores = m_recent.back().cores;
    double best = 0;
    size_t best_part = PARTS;
    for (size_t c = 0; c < PARTS; c++){
        const double value = pct(sum_last(m_recent, MINUTE_SAMPLES, [c](const Sample& s){ return s.busy[c]; }), elapsed, cores);
        if (value > best){
            best = value;
            best_part = c;
        }
    }
    if (best_part == PARTS || best < 1.0){
        return false;
    }
    part = (UsagePart)best_part;
    percent = best;
    return true;
}

QJsonObject UsageBook::to_json() const{
    QJsonObject out;
    out["updated"] = (double)QDateTime::currentMSecsSinceEpoch();
    if (m_recent.empty()){
        return out;
    }
    //  The last minute: what the others show of this one.
    const double elapsed = sum_last(m_recent, MINUTE_SAMPLES, [](const Sample& s){ return s.elapsed; });
    const size_t cores = m_recent.back().cores;
    double program = 0, seconds = 0;
    sum_last(m_recent, MINUTE_SAMPLES, [&](const Sample& s){
        if (s.program_cpu >= 0){
            program += s.program_cpu * s.elapsed;
            seconds += s.elapsed;
        }
        return 0.0;
    });
    if (seconds > 0){
        out["program"] = program / seconds;
    }
    std::vector<std::pair<double, QString>> parts;
    for (size_t c = 0; c < PARTS; c++){
        const double value = pct(sum_last(m_recent, MINUTE_SAMPLES, [c](const Sample& s){ return s.busy[c]; }), elapsed, cores);
        if (value >= 0.1){
            parts.emplace_back(value, usage_part_name((UsagePart)c));
        }
    }
    std::stable_sort(parts.begin(), parts.end(), [](const auto& a, const auto& b){ return a.first > b.first; });
    QJsonArray list;
    for (size_t c = 0; c < parts.size() && c < 5; c++){
        QJsonObject item;
        item["name"] = parts[c].second;
        item["pct"] = parts[c].first;
        list.append(item);
    }
    out["parts"] = list;
    std::map<std::string, double> groups;
    sum_last(m_recent, MINUTE_SAMPLES, [&](const Sample& s){
        for (const auto& item : s.threads){
            groups[item.first] += item.second;
        }
        return 0.0;
    });
    std::vector<std::pair<double, QString>> threads;
    for (const auto& item : groups){
        const double value = pct(item.second, elapsed, cores);
        if (value >= 0.1){
            threads.emplace_back(value, QString::fromStdString(item.first));
        }
    }
    std::stable_sort(threads.begin(), threads.end(), [](const auto& a, const auto& b){ return a.first > b.first; });
    QJsonArray thread_list;
    for (size_t c = 0; c < threads.size() && c < 3; c++){
        QJsonObject item;
        item["name"] = threads[c].second;
        item["pct"] = threads[c].first;
        thread_list.append(item);
    }
    out["threads"] = thread_list;
    return out;
}

QString UsageBook::other_line(const QString& name, const QJsonObject& usage){
    QString line = "- " + name + ": ";
    if (usage.contains("program")){
        line += "the program " + pct_text(usage.value("program").toDouble());
    }else{
        line += "no numbers yet";
    }
    const auto list = [](const QJsonArray& items){
        QStringList parts;
        for (const QJsonValue& value : items){
            const QJsonObject item = value.toObject();
            parts << item.value("name").toString() + " " + pct_text(item.value("pct").toDouble());
        }
        return parts.join(", ");
    };
    const QString parts = list(usage.value("parts").toArray());
    if (!parts.isEmpty()){
        line += "; by part: " + parts;
    }
    const QString threads = list(usage.value("threads").toArray());
    if (!threads.isEmpty()){
        line += "; by thread: " + threads;
    }
    return line + ".";
}


//  ---- the meter of this program

namespace{

QString usage_file(const std::string& id){
    return QString::fromStdString(instance_meta_path(shared_base_path(), id)) + "usage.json";
}

}

void usage_sample(
    double elapsed, size_t cores, double program_cpu, double pc_cpu,
    uint64_t program_memory, uint64_t pc_used, uint64_t pc_total
){
    UsageCounters counters;
    for (size_t c = 0; c < PARTS; c++){
        counters.busy[c] = (double)g_busy_ns[c].load(std::memory_order_relaxed) / 1e9;
        counters.calls[c] = g_calls[c].load(std::memory_order_relaxed);
    }
    const std::vector<UsageThread> threads = program_threads();
    UsageStream stream;
    {
        const DirectStream::Status status = DirectStream::status();
        stream.on = status.state == DirectStream::State::LIVE || status.state == DirectStream::State::RECONNECTING;
        stream.live = status.state == DirectStream::State::LIVE;
        stream.fps = status.fps;
        stream.target_fps = status.target_fps;
        stream.kbps = status.kbps;
        stream.target_kbps = status.target_kbps;
        stream.frames = status.frames;
        stream.late = status.late;
        stream.live_ms = status.live_ms;
        stream.encoder = status.encoder;
    }
    Meter& m = meter();
    QJsonObject json;
    {
        std::lock_guard<std::mutex> lg(m.lock);
        m.book.add(elapsed, cores, program_cpu, pc_cpu, counters, threads);
        m.book.add_stream(stream);
        if (m.book.samples() == 0){
            return;
        }
        json = m.book.to_json();
    }
    //  The last 10 s and the memory: the overview of the installations shows
    //  them on the miniature of each, and their total.
    if (program_cpu >= 0){
        json["cpu_now"] = program_cpu;
    }
    if (pc_cpu >= 0){
        json["pc_cpu"] = pc_cpu;
    }
    if (program_memory > 0){
        json["memory"] = (double)program_memory;
    }
    if (pc_total > 0){
        json["pc_used"] = (double)pc_used;
        json["pc_total"] = (double)pc_total;
    }
    //  For the reports of the other installations (next to status.json).
    if (!is_test_run()){
        static SteadyFile& file = *new SteadyFile();
        file.write_json(usage_file(current_instance()), json);
    }
}

QStringList usage_report_lines(){
    QStringList out;
    {
        Meter& m = meter();
        std::lock_guard<std::mutex> lg(m.lock);
        if (m.book.samples() == 0){
            return out;
        }
        out << "## Where the processor goes";
        out << "Installation " + QString::fromStdString(current_instance()) + " (this one):";
        out << m.book.report_lines();
    }
    //  The other installations that run, from their usage.json.
    try{
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const InstanceRegistry registry(shared_base_path());
        QStringList others;
        for (const InstanceInfo& info : registry.list(now, false)){
            if (!info.running || info.id.toStdString() == current_instance()){
                continue;
            }
            QString name = "Installation " + info.id;
            if (!info.name.isEmpty()){
                name += " \"" + info.name + "\"";
            }
            if (!info.title.isEmpty()){
                name += " (" + info.title + ")";
            }
            const QJsonObject usage = read_steady_json(usage_file(info.id.toStdString()));
            const qint64 updated = (qint64)usage.value("updated").toDouble();
            if (usage.isEmpty() || now - updated > 60 * 1000){
                others << "- " + name + ": runs, no numbers of the last minute (a build without this meter?).";
            }else{
                others << UsageBook::other_line(name, usage);
            }
        }
        if (!others.isEmpty()){
            out << "Other installations that run (their last minute, of the whole PC):";
            out << others;
        }
    }catch (...){}
    return out;
}

std::string usage_log_line(){
    Meter& m = meter();
    std::lock_guard<std::mutex> lg(m.lock);
    return m.book.log_line();
}

bool usage_largest_part(UsagePart& part, double& percent){
    Meter& m = meter();
    std::lock_guard<std::mutex> lg(m.lock);
    return m.book.largest(part, percent);
}


//  ---- the tests

int usage_tests(QStringList& report){
    int failures = 0;
    auto check = [&](bool ok, const QString& what){
        if (!ok){
            failures++;
            report += "FAILED: usage: " + what;
        }
    };
    auto close_to = [](double a, double b){
        return std::fabs(a - b) < 0.01;
    };

    //  The scope counts.
    {
        const int64_t before = g_busy_ns[(size_t)UsagePart::WATCH].load();
        const uint64_t calls = g_calls[(size_t)UsagePart::WATCH].load();
        {
            UsageScope scope(UsagePart::WATCH);
            volatile double sink = 0;
            for (int c = 0; c < 1000; c++){
                sink = sink + std::sqrt((double)c);
            }
        }
        check(g_calls[(size_t)UsagePart::WATCH].load() == calls + 1, "a scope counts one call");
        check(g_busy_ns[(size_t)UsagePart::WATCH].load() >= before, "a scope adds its time");
    }
    //  Each part has a name and a code.
    {
        std::set<std::string> codes;
        for (size_t c = 0; c < PARTS; c++){
            codes.insert(usage_part_code((UsagePart)c));
            check(std::string(usage_part_name((UsagePart)c)) != "?", "part " + QString::number((qulonglong)c) + " has a name");
        }
        check(codes.size() == PARTS, "the codes of the parts differ");
    }
    //  The threads of this program can be read (Windows and Linux).
#if defined(_WIN32) || defined(__linux__)
    {
        //  On a thread of its own: the self-test runs on the window's thread,
        //  which keeps its own name. Not a PoolThread: this one has to end.
        //  (On Windows the join() of a Thread does not wait, see Thread_Qt.tpp:
        //  the thread says itself that it is done, and what it writes in stays
        //  there as long as it does.)
        struct Seen{
            bool read = false;
            bool named = false;
            bool worked = false;
            uint64_t id = 0;
            std::atomic<bool> done{false};
        };
        const std::shared_ptr<Seen> seen = std::make_shared<Seen>();
        Thread thread([seen]{
            bool& read = seen->read;
            bool& named = seen->named;
            bool& worked = seen->worked;
            usage_name_thread("Usage test");
            const uint64_t self = current_thread_id();
            seen->id = self;
            //  (Windows counts a thread's time in steps of 15.6 ms, and a busy
            //  PC may not give it one right away.)
            for (int c = 0; c < 40 && !worked; c++){
                const auto start = std::chrono::steady_clock::now();
                while (std::chrono::steady_clock::now() - start < std::chrono::milliseconds(50)){}
                const std::vector<UsageThread> threads = program_threads();
                read = threads.size() >= 2 && usage_thread_count() >= 2;
                for (const UsageThread& item : threads){
                    named = named || (item.id == self && item.name == "Usage test");
                    worked = worked || (item.id == self && item.cpu > 0 && item.cpu < 10);
                }
            }
            {
                std::lock_guard<std::mutex> lg(names_lock());
                names().erase(self);
            }
            seen->done.store(true);
        });
        while (!seen->done.load()){
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        thread.join();
        check(seen->read, "the threads of the program are read");
        check(seen->named, "a thread that was named has its name");
        check(seen->worked, "and the time that it worked");
        //  (It may need a moment for its last steps.)
        bool there = true;
        for (int c = 0; c < 500 && there; c++){
            if (c > 0){
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
            there = false;
            for (const UsageThread& item : program_threads()){
                there = there || item.id == seen->id;
            }
        }
        check(!there, "a thread that has ended is not one of them");
    }
#endif
#if defined(_WIN32)
    //  Both ways to go along the threads see the same ones. (Another thread may
    //  start or end in between: then once more.)
    {
        std::set<DWORD> next;
        std::set<DWORD> list;
        for (int c = 0; c < 20 && (next.empty() || next != list); c++){
            next.clear();
            list.clear();
            each_thread_by_next([&](HANDLE, DWORD id){ next.insert(id); });
            each_thread_by_list([&](HANDLE, DWORD id){ list.insert(id); });
        }
        check(!next.empty() && next == list, QString::number(next.size()) + " threads one after the other, " + QString::number(list.size()) + " in Windows' list");
    }
#endif

    //  The book: 4 cores, 10 s a sample.
    {
        UsageBook book;
        UsageCounters counters;
        std::vector<UsageThread> threads = {{1, "Window (GUI thread)", 100}, {2, "", 50}, {3, "", 20}};
        book.add(10, 4, -1, -1, counters, threads);
        check(book.samples() == 0, "the first call only starts the count");

        //  The window: 2 s of 40 (5%), 20 calls; GUI thread 4 s (10%), the
        //  two threads without a name 1 s + 1 s (5%), a new thread 2 s.
        counters.busy[(size_t)UsagePart::WINDOW] = 2;
        counters.calls[(size_t)UsagePart::WINDOW] = 20;
        threads = {{1, "Window (GUI thread)", 104}, {2, "", 51}, {3, "", 21}, {4, "Log file", 2}};
        book.add(10, 4, 25, 50, counters, threads);
        check(book.samples() == 1, "one sample");
        const std::vector<UsageBook::Row> parts = book.part_rows();
        check(parts.size() == 1 && parts[0].name == usage_part_name(UsagePart::WINDOW), "one part measured");
        if (!parts.empty()){
            check(close_to(parts[0].last, 5), "the window took 5% (" + QString::number(parts[0].last) + ")");
            check(close_to(parts[0].calls, 2), "2 calls a second");
            check(close_to(parts[0].ms_each, 100), "100 ms each");
        }
        const std::vector<UsageBook::Row> rows = book.thread_rows();
        double gui = -1, unnamed = -1, log = -1;
        for (const UsageBook::Row& row : rows){
            if (row.name == "Window (GUI thread)") gui = row.last;
            if (row.name == NO_NAME) unnamed = row.last;
            if (row.name == "Log file") log = row.last;
        }
        check(close_to(gui, 10), "the GUI thread took 10%");
        check(close_to(unnamed, 5), "threads without a name are added up (5%)");
        check(close_to(log, 5), "a new thread counts all its time (5%)");

        //  A second sample: the window 1 s more; thread 3 ended.
        counters.busy[(size_t)UsagePart::WINDOW] = 3;
        counters.calls[(size_t)UsagePart::WINDOW] = 30;
        threads = {{1, "Window (GUI thread)", 106}, {2, "", 51}, {4, "Log file", 2}};
        book.add(10, 4, 15, 40, counters, threads);
        const std::vector<UsageBook::Row> later = book.part_rows();
        if (!later.empty()){
            check(close_to(later[0].last, 2.5), "the last sample: 2.5%");
            check(close_to(later[0].recent, 3.75), "the recent ones: 3.75%");
        }
        check(book.largest_part() == QString(usage_part_name(UsagePart::WINDOW)) + " 4%", "the largest part: " + book.largest_part());

        const QStringList lines = book.report_lines();
        check(lines.join("\n").contains("- This program: 15.0% / 20.0% / 20.0%"), "the program's line: " + lines.value(1));
        check(lines.join("\n").contains("- Drawing the window: 2.5% / 3.8% / 3.8% (1.5 a second, 100.0 ms each)"), "the window's line");
        const std::string log_line = book.log_line();
        check(log_line.find("Drawing the window 3.8%") != std::string::npos, "the log line: " + QString::fromStdString(log_line));

        //  What another installation reads.
        const QJsonObject json = book.to_json();
        check(close_to(json.value("program").toDouble(), 20), "usage.json has the program");
        const QString other = UsageBook::other_line("Installation 2", json);
        check(other.startsWith("- Installation 2: the program 20.0%; by part: Drawing the window 3.8%"), "the line of another installation: " + other);
        check(book.stream_lines().isEmpty(), "no stream: no block of it");
        check(book.room_line().startsWith("Room left: about 55% of the PC (2.2 of 4 logical cores)"), "the room without a stream: " + book.room_line());
        check(book.room_line().endsWith("Enough room for the stream (720p30 takes the least)."), "enough room: " + book.room_line());
    }

    //  The stream: 6 cores, 30 fps for 10 s.
    {
        UsageBook book;
        UsageCounters counters;
        std::vector<UsageThread> threads = {{7, STREAM_THREAD_NAME, 0}};
        book.add(10, 6, -1, -1, counters, threads);
        UsageStream stream;
        book.add_stream(stream);

        //  300 pictures: scaled 0.3 s, scene 0.6 s, encoded 1.5 s, sent 0.3 s;
        //  the thread 3 s of 60 (5%).
        counters.busy[(size_t)UsagePart::STREAM_PICTURE] = 0.3;
        counters.busy[(size_t)UsagePart::STREAM_SCENE] = 0.6;
        counters.busy[(size_t)UsagePart::STREAM_ENCODE] = 1.5;
        counters.busy[(size_t)UsagePart::STREAM_SEND] = 0.3;
        threads = {{7, STREAM_THREAD_NAME, 3}};
        book.add(10, 6, 40, 70, counters, threads);
        stream.on = true;
        stream.live = true;
        stream.fps = 30;
        stream.target_fps = 30;
        stream.kbps = 2950;
        stream.target_kbps = 3000;
        stream.frames = 300;
        stream.live_ms = 65 * 60 * 1000;
        stream.encoder = "the graphics chip";
        book.add_stream(stream);
        QString text = book.stream_lines().join("\n");
        check(text.contains("Direct stream (live 1 h 5 min, H.264 on the graphics chip):"), "the stream's title: " + text);
        check(text.contains("- Its thread \"Stream without OBS\": 5.0% / 5.0% / 5.0% of the PC"), "the stream's thread: " + text);
        check(text.contains("picture scaled 1.0 ms, overlay and chat 2.0 ms, H.264 and AAC 5.0 ms, sent 1.0 ms = 9.0 ms of the 33.3 ms a picture may take (27%)."), "each picture: " + text);
        check(text.contains("- To the server now: 30.0 of 30 fps, 2950 of 3000 kbps"), "to the server: " + text);
        check(text.contains("- Pictures left out (encoder or network too slow): 0 in the last 10 s (0.0%), 0 of 300 since this stream started."), "nothing left out: " + text);
        check(book.room_line().endsWith("Enough: the stream keeps up with room to spare."), "room while streaming: " + book.room_line());

        //  A full PC: 30 left out of the next 300.
        threads = {{7, STREAM_THREAD_NAME, 6}};
        book.add(10, 6, 60, 97, counters, threads);
        stream.frames = 600;
        stream.late = 30;
        book.add_stream(stream);
        text = book.stream_lines().join("\n");
        check(text.contains("30 in the last 20 s (4.8%), 30 of 630 since this stream started."), "left out: " + text);
        check(book.room_line().endsWith("No room: the PC was full and the stream left out pictures (choose 720p30, or close an installation)."), "no room: " + book.room_line());
        check(book.report_lines().join("\n").contains("Direct stream (live"), "the report has the stream's block");

        //  A new stream counts from 0 again.
        stream.frames = 100;
        stream.late = 0;
        book.add(10, 6, 60, 50, counters, threads);
        book.add_stream(stream);
        text = book.stream_lines().join("\n");
        check(text.contains("30 in the last 30 s (4.1%)"), "a new stream: " + text);
    }
    return failures;
}


}
}

/*  AIPlaysAll: says a sentence aloud on this computer
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <cctype>
#include <memory>
#include <vector>
#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_Speaker.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <objbase.h>
#pragma warning(push, 0)
#include <sapi.h>
#pragma warning(pop)
#pragma comment(lib, "ole32.lib")
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{

using std::chrono::milliseconds;
using Clock = std::chrono::steady_clock;


namespace{

//  A voice needs about 70 ms for a letter. A text that takes far longer than
//  that hangs (a sound device that is gone, say), and is given up.
milliseconds longest_for(const std::string& text){
    return milliseconds(15000 + 200 * (int64_t)text.size());
}
//  How often a sentence that is being said is looked at: this is how long the
//  voice goes on after Stop.
constexpr milliseconds LOOK_EVERY(40);

bool starts_with(const std::string& text, size_t at, const char* what){
    return text.compare(at, std::char_traits<char>::length(what), what) == 0;
}

}   //  namespace


std::string speakable(const std::string& text){
    std::string out;
    auto space = [&out]{
        if (!out.empty() && out.back() != ' '){
            out += ' ';
        }
    };
    for (size_t at = 0; at < text.size(); at++){
        const char ch = text[at];
        if (starts_with(text, at, "http://") || starts_with(text, at, "https://")){
            while (at + 1 < text.size() && !std::isspace((unsigned char)text[at + 1])){
                at++;
            }
            space();
        }else if (ch == '\n' || ch == '\r'){
            //  A line is a sentence, also without a full stop.
            while (!out.empty() && out.back() == ' '){
                out.pop_back();
            }
            if (!out.empty() && std::isalnum((unsigned char)out.back())){
                out += '.';
            }
            space();
        }else if ((unsigned char)ch < 0x20 || ch == 0x7f || ch == '*' || ch == '`' || ch == '#' || ch == '|' || ch == '_' || ch == '~'){
            if (ch != '*' && ch != '`'){
                space();
            }
        }else if (ch == ' '){
            space();
        }else{
            out += ch;
        }
    }
    while (!out.empty() && out.back() == ' '){
        out.pop_back();
    }
    //  The dash of a list. (And nothing that a program could take for one of its
    //  options.)
    size_t first = 0;
    while (first < out.size() && (out[first] == '-' || out[first] == ' ')){
        first++;
    }
    return out.substr(first);
}

std::string first_sentences(const std::string& text, size_t limit){
    const std::string whole = speakable(text);
    if (whole.size() <= limit){
        return whole;
    }
    size_t end = 0;
    size_t word = 0;
    for (size_t at = 0; at < limit; at++){
        const char ch = whole[at];
        const bool before_space = at + 1 >= whole.size() || whole[at + 1] == ' ';
        if ((ch == '.' || ch == '!' || ch == '?') && before_space){
            end = at + 1;
        }else if ((unsigned char)ch == 0xe3 && (starts_with(whole, at, "\xe3\x80\x82")) && at + 3 <= limit){
            //  The full stop of Japanese and Chinese.
            end = at + 3;
        }
        if (ch == ' '){
            word = at;
        }
    }
    if (end > 0){
        return whole.substr(0, end);
    }
    if (word > 0){
        return whole.substr(0, word);
    }
    size_t cut = limit;
    while (cut > 0 && ((unsigned char)whole[cut] & 0xc0) == 0x80){
        cut--;
    }
    return whole.substr(0, cut);
}


void SpeechQueue::add(const std::string& text, bool important){
    if (text.empty()){
        return;
    }
    //  Whatever is new, a remark from before it is old.
    m_waiting.erase(
        std::remove_if(m_waiting.begin(), m_waiting.end(), [&](const Item& item){
            return !item.important || item.text == text;
        }),
        m_waiting.end()
    );
    m_waiting.push_back(Item{text, important});
    while (m_waiting.size() > MOST_WAITING){
        m_waiting.pop_front();
    }
}
bool SpeechQueue::take(std::string& text){
    if (m_waiting.empty()){
        return false;
    }
    text = std::move(m_waiting.front().text);
    m_waiting.pop_front();
    return true;
}



namespace{

//  A voice of this computer. Made, used and ended on the thread of a Speaker.
class Talker{
public:
    virtual ~Talker() = default;
    //  Begins to say it. False: this computer cannot.
    virtual bool start(const std::string& text) = 0;
    //  False: it is said ("failed": it was not, and another voice is worth a try).
    virtual bool talking(bool& failed) = 0;
    virtual void stop() = 0;
};

//  Found out while speaking: this computer has no voice after all.
std::atomic<bool> g_no_voice{false};


#ifdef _WIN32

class SapiTalker final : public Talker{
public:
    SapiTalker()
        : m_uninit(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)))
    {}
    virtual ~SapiTalker(){
        SapiTalker::stop();
        if (m_voice != nullptr){
            m_voice->Release();
        }
        if (m_uninit){
            CoUninitialize();
        }
    }
    virtual bool start(const std::string& text) override{
        if (m_voice == nullptr &&
            FAILED(CoCreateInstance(__uuidof(SpVoice), nullptr, CLSCTX_ALL, __uuidof(ISpVoice), (void**)&m_voice))
        ){
            m_voice = nullptr;
            return false;
        }
        const std::wstring wide = QString::fromStdString(text).toStdWString();
        return SUCCEEDED(m_voice->Speak(wide.c_str(), SPF_ASYNC | SPF_IS_NOT_XML | SPF_PURGEBEFORESPEAK, nullptr));
    }
    virtual bool talking(bool& failed) override{
        failed = false;
        return m_voice != nullptr && m_voice->WaitUntilDone(0) == S_FALSE;
    }
    virtual void stop() override{
        if (m_voice != nullptr){
            m_voice->Speak(nullptr, SPF_PURGEBEFORESPEAK, nullptr);
        }
    }

private:
    const bool m_uninit;
    ISpVoice* m_voice = nullptr;
};

std::unique_ptr<Talker> make_talker(){
    return std::make_unique<SapiTalker>();
}
bool has_voice(){
    return !g_no_voice.load(std::memory_order_relaxed);
}

#else

//  A program that speaks what it is given.
struct SpeechProgram{
    const char* name;
    std::vector<const char*> arguments;
    //  The text is the last argument (after "--": it is never an option). Not:
    //  it comes in by the standard input.
    bool text_is_argument;
    //  What makes it quiet, when ending the program is not enough (it passes
    //  the text on to a service).
    const char* quiet;
};
const std::vector<SpeechProgram>& speech_programs(){
    static const std::vector<SpeechProgram> list{
#ifdef __APPLE__
        {"say",         {},                     false,  nullptr},
#else
        {"spd-say",     {"--wait", "--"},       true,   "--cancel"},
        {"espeak-ng",   {"--stdin"},            false,  nullptr},
        {"espeak",      {"--stdin"},            false,  nullptr},
#endif
    };
    return list;
}

//  Where they are: where the system looks for programs, or (a test) a folder.
std::atomic<const QStringList*> g_look_in{nullptr};

QString path_of(const SpeechProgram& program){
    const QStringList* const folders = g_look_in.load(std::memory_order_acquire);
    return QStandardPaths::findExecutable(
        QString::fromLatin1(program.name), folders == nullptr ? QStringList() : *folders
    );
}

class ProgramTalker final : public Talker{
public:
    virtual ~ProgramTalker(){
        ProgramTalker::stop();
    }
    virtual bool start(const std::string& text) override{
        const std::vector<SpeechProgram>& list = speech_programs();
        for (; m_index < list.size(); m_index++){
            const SpeechProgram& program = list[m_index];
            const QString path = path_of(program);
            if (path.isEmpty()){
                continue;
            }
            QStringList arguments;
            for (const char* argument : program.arguments){
                arguments << QString::fromLatin1(argument);
            }
            if (program.text_is_argument){
                arguments << QString::fromStdString(text);
            }
            m_process.reset(new QProcess());
            m_process->setStandardOutputFile(QProcess::nullDevice());
            m_process->setStandardErrorFile(QProcess::nullDevice());
            m_process->start(path, arguments);
            if (!m_process->waitForStarted(5000)){
                continue;
            }
            if (!program.text_is_argument){
                m_process->write(QByteArray(text.data(), (qsizetype)text.size()));
                m_process->write("\n");
            }
            m_process->closeWriteChannel();
            return true;
        }
        m_process.reset();
        return false;
    }
    virtual bool talking(bool& failed) override{
        failed = false;
        if (!m_process){
            return false;
        }
        if (m_process->state() != QProcess::NotRunning && !m_process->waitForFinished(1)){
            return true;
        }
        failed = m_process->exitStatus() != QProcess::NormalExit || m_process->exitCode() != 0;
        m_process.reset();
        if (failed){
            //  (spd-say without its service, say.) Not again.
            m_index++;
        }
        return false;
    }
    virtual void stop() override{
        if (!m_process){
            return;
        }
        const QString path = m_process->program();
        m_process->kill();
        m_process->waitForFinished(2000);
        m_process.reset();
        const char* const quiet = m_index < speech_programs().size() ? speech_programs()[m_index].quiet : nullptr;
        if (quiet != nullptr){
            QProcess process;
            process.setStandardOutputFile(QProcess::nullDevice());
            process.setStandardErrorFile(QProcess::nullDevice());
            process.start(path, QStringList{QString::fromLatin1(quiet)});
            process.waitForFinished(1000);
        }
    }

private:
    size_t m_index = 0;
    std::unique_ptr<QProcess> m_process;
};

std::unique_ptr<Talker> make_talker(){
    return std::make_unique<ProgramTalker>();
}
bool has_voice(){
    if (g_no_voice.load(std::memory_order_relaxed)){
        return false;
    }
    for (const SpeechProgram& program : speech_programs()){
        if (!path_of(program).isEmpty()){
            return true;
        }
    }
    return false;
}

#endif

}   //  namespace


std::string Speaker::why_silent(){
    if (has_voice()){
        return std::string();
    }
#ifdef _WIN32
    return tr_ui("Nothing can be said aloud: Windows has no voice, or nothing to play it on. Look in the settings of Windows, under Sound and under Speech.").toStdString();
#elif defined(__APPLE__)
    return tr_ui("Nothing can be said aloud: this Mac has no voice.").toStdString();
#else
    return tr_ui("Nothing can be said aloud: this computer has no voice. Install speech-dispatcher or espeak-ng.").toStdString();
#endif
}


Speaker::Speaker(std::function<void(const std::string& text, bool problem)> log)
    : m_log(std::move(log))
{
    g_no_voice.store(false, std::memory_order_relaxed);
    m_thread = std::thread([this]{ run(); });
}
Speaker::~Speaker(){
    {
        std::lock_guard<std::mutex> lg(m_lock);
        m_stopping = true;
        m_queue.clear();
    }
    m_cv.notify_all();
    m_thread.join();
}

void Speaker::say(const std::string& text, bool important){
    {
        std::lock_guard<std::mutex> lg(m_lock);
        if (m_stopping){
            return;
        }
        m_queue.add(speakable(text), important);
    }
    m_cv.notify_all();
}

void Speaker::wait_until_said(CancellableScope& scope, milliseconds longest){
    const Clock::time_point end = Clock::now() + longest;
    while (Clock::now() < end){
        {
            std::lock_guard<std::mutex> lg(m_lock);
            if (!m_speaking && m_queue.size() == 0){
                break;
            }
        }
        scope.wait_for(LOOK_EVERY);
    }
}

void Speaker::run(){
    //  Its own thread throughout: SAPI and QProcess belong to one.
    std::unique_ptr<Talker> talker = make_talker();
    bool silent = false;
    std::unique_lock<std::mutex> lg(m_lock);
    while (true){
        m_cv.wait(lg, [this]{ return m_stopping || m_queue.size() > 0; });
        if (m_stopping){
            break;
        }
        std::string text;
        m_queue.take(text);
        if (silent){
            continue;
        }
        m_speaking = true;
        bool again = true;
        while (again && !silent && !m_stopping){
            again = false;
            lg.unlock();
            if (!talker->start(text)){
                silent = true;
                g_no_voice.store(true, std::memory_order_relaxed);
                m_log(why_silent(), true);
                lg.lock();
                break;
            }
            const Clock::time_point end = Clock::now() + longest_for(text);
            bool failed = false;
            lg.lock();
            while (true){
                lg.unlock();
                const bool goes_on = talker->talking(failed);
                const bool hangs = goes_on && Clock::now() >= end;
                if (hangs){
                    talker->stop();
                }
                lg.lock();
                if (!goes_on || hangs || m_stopping){
                    break;
                }
                m_cv.wait_for(lg, LOOK_EVERY, [this]{ return m_stopping; });
            }
            //  Another program of this computer may be able to.
            again = failed;
        }
        m_speaking = false;
    }
    lg.unlock();
    talker.reset();
}



namespace{

class Test_Speaker : public UnitTest{
public:
    Test_Speaker() : UnitTest("AIPlaysAll::Speaker"){}
    virtual UnitTestResult run(Logger&, CancellableScope& scope) const override{
        auto same = [](const std::string& what, const std::string& got, const std::string& wanted){
            return got == wanted ? std::string() : what + ": \"" + got + "\", not \"" + wanted + "\"";
        };
        for (const std::string& wrong : {
            same("marks", speakable("**You** are in `Pallet Town`.\n- a house\n- a lab"), "You are in Pallet Town. - a house. - a lab"),
            same("a dash", speakable("--help me"), "help me"),
            same("a link", speakable("See https://example.com/a?b=c now"), "See now"),
            same("one sentence", first_sentences("A door. It is to the left of the shop.", 20), "A door."),
            same("all", first_sentences("A door. A shop.", 20), "A door. A shop."),
            same("words", first_sentences("one two three four", 10), "one two"),
            same("a letter of three bytes", first_sentences("\xe3\x81\x82\xe3\x81\x84\xe3\x81\x86", 5), "\xe3\x81\x82"),
            same("a Japanese full stop", first_sentences("\xe3\x81\x82\xe3\x80\x82\xe3\x81\x84\xe3\x81\x86", 8), "\xe3\x81\x82\xe3\x80\x82"),
        }){
            if (!wrong.empty()){
                return UnitTestResult(wrong);
            }
        }

        SpeechQueue queue;
        auto all = [&queue]{
            std::string text;
            std::string list;
            while (queue.take(text)){
                list += (list.empty() ? "" : "|") + text;
            }
            return list;
        };
        queue.add("a", false);
        queue.add("b", false);
        queue.add("", false);
        std::string wrong = same("a newer remark", all(), "b");
        queue.add("a", false);
        queue.add("question", true);
        queue.add("c", false);
        queue.add("d", false);
        wrong += same("what matters waits its turn", all(), "question|d");
        for (int index = 0; index < 9; index++){
            queue.add(std::to_string(index), true);
        }
        wrong += same("the last ones", all(), "5|6|7|8");
        if (!wrong.empty()){
            return UnitTestResult(wrong);
        }

#if !defined(_WIN32) && !defined(__APPLE__)
        const std::string spoken = with_stand_ins(scope);
        if (!spoken.empty()){
            return UnitTestResult(spoken);
        }
#endif
        return true;
    }

private:
#if !defined(_WIN32) && !defined(__APPLE__)
    //  Programs of the test in place of the voice: they write down what they were
    //  given, and take their time.
    static bool put(const QString& path, const QByteArray& script){
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly)){
            return false;
        }
        file.write(script);
        file.close();
        return file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    }
    static std::string content(const QString& path){
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll().toStdString() : std::string();
    }
    static std::string with_stand_ins(CancellableScope& scope){
        QTemporaryDir folder;
        if (!folder.isValid()){
            return "no folder for the test";
        }
        const QString log = folder.filePath(QStringLiteral("said"));
        const QByteArray to_log = " >> '" + QFile::encodeName(log) + "'\n";
        const QStringList folders{folder.path()};
        struct LookBack{
            ~LookBack(){ g_look_in.store(nullptr, std::memory_order_release); }
        } look_back;
        g_look_in.store(&folders, std::memory_order_release);

        std::vector<std::string> problems;
        std::mutex lock;
        auto log_to = [&](const std::string& text, bool){
            std::lock_guard<std::mutex> lg(lock);
            problems.push_back(text);
        };
        //  Nothing there: said once.
        {
            Speaker speaker(log_to);
            speaker.say("one", true);
            speaker.say("two", true);
            speaker.wait_until_said(scope, milliseconds(5000));
        }
        if (problems.size() != 1 || problems[0].empty() || Speaker::why_silent().empty()){
            return "without a voice: " + std::to_string(problems.size()) + " lines in the log, not one";
        }

        //  The first cannot (its service does not run); the second says it.
        if (!put(folder.filePath(QStringLiteral("spd-say")), "#!/bin/sh\nexit 1\n") ||
            !put(
                folder.filePath(QStringLiteral("espeak-ng")),
                "#!/bin/sh\nread -r line\necho \"$*:$line\"" + to_log
            )
        ){
            return "the test cannot write its programs";
        }
        const std::string nasty = "\"$(touch gone)\"; echo 'x' > y & rm -r *";
        {
            Speaker speaker(log_to);
            speaker.say("hello", true);
            speaker.say(nasty, true);
            speaker.wait_until_said(scope, milliseconds(10000));
        }
        const std::string wanted = "--stdin:hello\n--stdin:\"$(touch gone)\"; echo 'x' > y & rm -r\n";
        if (content(log) != wanted){
            return "by the standard input: " + content(log);
        }

        //  As an argument, and quiet at once.
        QFile::remove(log);
        put(
            folder.filePath(QStringLiteral("spd-say")),
            "#!/bin/sh\nfor word; do last=$word; done\necho \"$1 $2 $#:$last\"" + to_log +
            "[ \"$1\" = --cancel ] && exit 0\nexec sleep 20\n"
        );
        const Clock::time_point start = Clock::now();
        {
            Speaker speaker(log_to);
            speaker.say(nasty, false);
            while (content(log).empty() && Clock::now() - start < milliseconds(5000)){
                scope.wait_for(milliseconds(20));
            }
            speaker.say("never", false);
        }
        const auto took = std::chrono::duration_cast<milliseconds>(Clock::now() - start).count();
        if (content(log) != "--wait -- 3:\"$(touch gone)\"; echo 'x' > y & rm -r\n--cancel  1:--cancel\n"){
            return "as an argument: " + content(log);
        }
        if (took > 6000){
            return "the voice went on for " + std::to_string(took) + " ms after the end";
        }
        return std::string();
    }
#endif
};

}   //  namespace

void add_tests_Speaker(UnitTestDatabase& database){
    database.add<Test_Speaker>();
}


}
}

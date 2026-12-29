/*  AIPlaysAll Card Claim: which installation has a capture card open
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <string.h>
#include <chrono>
#include <map>
#include <mutex>
#include <thread>
#include <vector>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QStandardPaths>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include "AIPlaysAll_CardClaim.h"
#include "AIPlaysAll_InstancePaths.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_Language.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#else
#include <errno.h>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace CardClaim{


const char* const RELEASE_CARD_COMMAND = "release-card";

namespace{

std::mutex g_refused_lock;
QString g_refused;
qint64 g_refused_ms = 0;

std::mutex g_let_go_lock;
std::map<uint64_t, LetGo> g_let_go;
uint64_t g_let_go_next = 1;

//  A command on the connection of an installation, without an event loop (a
//  program opens its card on the main thread, inside a call that waits).
bool send_blocking(const QString& link, const QString& command, int timeout_msec){
    QLocalSocket socket;
    socket.connectToServer(link);
    if (!socket.waitForConnected(timeout_msec)){
        return false;
    }
    socket.write((command + "\n").toUtf8());
    socket.flush();
    if (!socket.waitForBytesWritten(timeout_msec)){
        return false;
    }
    QByteArray answer;
    while (!answer.contains('\n') && socket.waitForReadyRead(timeout_msec)){
        answer += socket.readAll();
    }
    socket.abort();
    return answer.startsWith("ok");
}


//  Who this process is, for the block.
Holder me(bool program){
    Holder holder;
    holder.held = true;
    holder.program = program;
    holder.installation = QString::fromStdString(current_instance());
    holder.pid = QCoreApplication::applicationPid();
    if (!holder.installation.isEmpty() && !is_test_run()){
        const std::string scratch = shared_base_path();
        holder.name = InstanceRegistry(scratch).read(holder.installation, QDateTime::currentMSecsSinceEpoch(), false).name;
        holder.link = instance_link_name(scratch, "i" + holder.installation);
    }
    return holder;
}

//  Of the card itself, not of the folder: two folders of AIPlaysAll (and
//  their installations) share the same card.
QString card_hash(const QByteArray& card){
    return QString::fromLatin1(QCryptographicHash::hash(card, QCryptographicHash::Sha1).toHex().left(24));
}

std::mutex g_lock;

#ifdef _WIN32

constexpr DWORD BLOCK_SIZE = 1024;

struct Entry{
    HANDLE mapping = nullptr;
    int pages = 0;
    int programs = 0;
};
std::map<QByteArray, Entry> g_claims;

std::wstring object_name(const QByteArray& card){
    return L"Local\\AIPlaysAll-card-" + card_hash(card).toStdWString();
}

void write_block(const Entry& entry){
    void* view = MapViewOfFile(entry.mapping, FILE_MAP_WRITE, 0, 0, BLOCK_SIZE);
    if (view == nullptr){
        return;
    }
    QByteArray data = encode_holder(me(entry.programs > 0));
    if (data.size() > (qsizetype)BLOCK_SIZE - 1){
        data.truncate(BLOCK_SIZE - 1);
    }
    memset(view, 0, BLOCK_SIZE);
    memcpy(view, data.constData(), (size_t)data.size());
    UnmapViewOfFile(view);
}

#else

//  Linux and macOS: a small file per card in the folder of this user's
//  running programs (XDG_RUNTIME_DIR), locked with flock() while the card is
//  open. The system drops the lock when the process ends, also when it
//  crashes, as Windows drops its block. A V4L2 capture card, too, streams to
//  one program at a time (EBUSY for the second).
struct Entry{
    int fd = -1;
    int pages = 0;
    int programs = 0;
};
std::map<QByteArray, Entry> g_claims;

QString lock_path(const QByteArray& card){
    QString folder = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (folder.isEmpty()){
        folder = QDir::tempPath();
    }
    return QDir(folder).filePath("AIPlaysAll-card-" + card_hash(card) + ".lock");
}

void write_block(const Entry& entry){
    const QByteArray data = encode_holder(me(entry.programs > 0));
    if (ftruncate(entry.fd, 0) != 0){
        return;
    }
    const ssize_t written = pwrite(entry.fd, data.constData(), (size_t)data.size(), 0);
    (void)written;
}

#endif

}


QByteArray encode_holder(const Holder& holder){
    QJsonObject object;
    object["installation"] = holder.installation;
    object["name"] = holder.name;
    object["link"] = holder.link;
    object["pid"] = (double)holder.pid;
    object["program"] = holder.program;
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

Holder decode_holder(const QByteArray& data){
    Holder holder;
    holder.held = true;
    const QJsonObject object = QJsonDocument::fromJson(data).object();
    holder.installation = object.value("installation").toString();
    if (!valid_instance_id(holder.installation)){
        holder.installation.clear();
    }
    holder.name = clean_instance_name(object.value("name").toString());
    holder.link = object.value("link").toString();
    holder.pid = (qint64)object.value("pid").toDouble();
    holder.program = object.value("program").toBool();
    return holder;
}


Holder other_holder(const QByteArray& card){
#ifdef _WIN32
    if (card.isEmpty()){
        return Holder();
    }
    std::lock_guard<std::mutex> lg(g_lock);
    if (g_claims.find(card) != g_claims.end()){
        return Holder();
    }
    HANDLE mapping = OpenFileMappingW(FILE_MAP_READ, FALSE, object_name(card).c_str());
    if (mapping == nullptr){
        return Holder();
    }
    Holder holder;
    holder.held = true;
    const void* view = MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, BLOCK_SIZE);
    if (view != nullptr){
        const char* text = static_cast<const char*>(view);
        holder = decode_holder(QByteArray(text, (qsizetype)strnlen(text, BLOCK_SIZE)));
        UnmapViewOfFile(view);
    }
    CloseHandle(mapping);
    if (holder.pid != 0 && holder.pid == (qint64)GetCurrentProcessId()){
        return Holder();
    }
    return holder;
#else
    if (card.isEmpty()){
        return Holder();
    }
    std::lock_guard<std::mutex> lg(g_lock);
    if (g_claims.find(card) != g_claims.end()){
        return Holder();
    }
    const int fd = ::open(lock_path(card).toLocal8Bit().constData(), O_RDONLY | O_CLOEXEC);
    if (fd < 0){
        return Holder();
    }
    //  A shared lock that cannot be had: another process has the card.
    if (flock(fd, LOCK_SH | LOCK_NB) == 0){
        flock(fd, LOCK_UN);
        ::close(fd);
        return Holder();
    }
    QByteArray data;
    char buffer[1024];
    const ssize_t got = pread(fd, buffer, sizeof(buffer), 0);
    if (got > 0){
        data = QByteArray(buffer, (qsizetype)got);
    }
    ::close(fd);
    Holder holder = data.isEmpty() ? Holder() : decode_holder(data);
    holder.held = true;
    if (holder.pid != 0 && holder.pid == QCoreApplication::applicationPid()){
        return Holder();
    }
    return holder;
#endif
}

bool claim(const QByteArray& card, bool program){
#ifdef _WIN32
    if (card.isEmpty()){
        return true;
    }
    std::lock_guard<std::mutex> lg(g_lock);
    auto it = g_claims.find(card);
    if (it != g_claims.end()){
        (program ? it->second.programs : it->second.pages)++;
        write_block(it->second);
        return true;
    }
    HANDLE mapping = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, BLOCK_SIZE, object_name(card).c_str());
    const DWORD error = GetLastError();
    if (mapping == nullptr){
        //  No block: the card is opened as before, without a word.
        return true;
    }
    if (error == ERROR_ALREADY_EXISTS){
        CloseHandle(mapping);
        return false;
    }
    Entry entry;
    entry.mapping = mapping;
    (program ? entry.programs : entry.pages) = 1;
    write_block(entry);
    g_claims[card] = entry;
    return true;
#else
    if (card.isEmpty()){
        return true;
    }
    std::lock_guard<std::mutex> lg(g_lock);
    auto it = g_claims.find(card);
    if (it != g_claims.end()){
        (program ? it->second.programs : it->second.pages)++;
        write_block(it->second);
        return true;
    }
    const int fd = ::open(lock_path(card).toLocal8Bit().constData(), O_RDWR | O_CREAT | O_CLOEXEC, 0600);
    if (fd < 0){
        //  No file: the card is opened as before, without a word.
        return true;
    }
    //  Another process that only looks (other_holder) holds a shared lock
    //  for a moment: try a few times before it counts as taken.
    bool locked = false;
    for (int attempt = 0; attempt < 5 && !locked; attempt++){
        if (flock(fd, LOCK_EX | LOCK_NB) == 0){
            locked = true;
        }else if (errno == EWOULDBLOCK){
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }else{
            ::close(fd);
            return true;
        }
    }
    if (!locked){
        ::close(fd);
        return false;
    }
    Entry entry;
    entry.fd = fd;
    (program ? entry.programs : entry.pages) = 1;
    write_block(entry);
    g_claims[card] = entry;
    return true;
#endif
}

void release(const QByteArray& card, bool program){
#ifdef _WIN32
    std::lock_guard<std::mutex> lg(g_lock);
    auto it = g_claims.find(card);
    if (it == g_claims.end()){
        return;
    }
    int& count = program ? it->second.programs : it->second.pages;
    if (count > 0){
        count--;
    }
    if (it->second.programs + it->second.pages > 0){
        write_block(it->second);
        return;
    }
    CloseHandle(it->second.mapping);
    g_claims.erase(it);
#else
    std::lock_guard<std::mutex> lg(g_lock);
    auto it = g_claims.find(card);
    if (it == g_claims.end()){
        return;
    }
    int& count = program ? it->second.programs : it->second.pages;
    if (count > 0){
        count--;
    }
    if (it->second.programs + it->second.pages > 0){
        write_block(it->second);
        return;
    }
    //  The file stays (unlinking it could race with a process that just
    //  opened it); the lock goes with close().
    if (ftruncate(it->second.fd, 0) != 0){}
    ::close(it->second.fd);
    g_claims.erase(it);
#endif
}


bool used_by_program_here(const QByteArray& card){
    std::lock_guard<std::mutex> lg(g_lock);
    const auto it = g_claims.find(card);
    return it != g_claims.end() && it->second.programs > 0;
}

bool any_card(const QList<QByteArray>& claimed){
    for (const QByteArray& key : claimed){
        if (!key.isEmpty() && !key.startsWith("board-port:")){
            return true;
        }
    }
    return false;
}
bool holds_a_card(){
    QList<QByteArray> claimed;
    {
        std::lock_guard<std::mutex> lg(g_lock);
        for (const auto& item : g_claims){
            claimed << item.first;
        }
    }
    return any_card(claimed);
}
QList<QByteArray> cards(const QList<QByteArray>& claimed){
    QList<QByteArray> found;
    for (const QByteArray& key : claimed){
        if (!key.isEmpty() && !key.startsWith("board-port:")){
            found << key;
        }
    }
    return found;
}
QList<QByteArray> held_cards(){
    QList<QByteArray> claimed;
    {
        std::lock_guard<std::mutex> lg(g_lock);
        for (const auto& item : g_claims){
            claimed << item.first;
        }
    }
    return cards(claimed);
}
QStringList board_ports(const QList<QByteArray>& claimed){
    QStringList ports;
    for (const QByteArray& key : claimed){
        if (key.startsWith("board-port:")){
            const QString port = QString::fromUtf8(key.mid((qsizetype)strlen("board-port:")));
            if (!port.isEmpty() && !ports.contains(port)){
                ports << port;
            }
        }
    }
    ports.sort();
    return ports;
}
QStringList held_board_ports(){
    QList<QByteArray> claimed;
    {
        std::lock_guard<std::mutex> lg(g_lock);
        for (const auto& item : g_claims){
            claimed << item.first;
        }
    }
    return board_ports(claimed);
}


QString installation_text(const Holder& holder){
    if (holder.installation.isEmpty()){
        return tr_ui("another AIPlaysAll window");
    }
    if (holder.name.isEmpty()){
        return tr_ui("installation %1").arg(holder.installation);
    }
    return tr_ui("installation %1 (%2)").arg(holder.installation, holder.name);
}

QString in_use_text(const Holder& holder, bool for_program){
    const QString where = installation_text(holder);
    if (for_program){
        return holder.program
            ? tr_ui("The capture card is in use by a program in %1. Windows gives a capture card to one program at a time: stop the program there, or choose another capture card for this installation.").arg(where)
            : tr_ui("The capture card is in use in %1, which did not let go of it. Close that installation, or choose another capture card for this installation.").arg(where);
    }
    return holder.program
        ? tr_ui("The capture card is in use by a program in %1: its picture is shown here from there. A program here needs the card itself: stop the program there first.").arg(where)
        : tr_ui("The capture card is in use in %1: its picture is shown here from there. Start a program here and the card comes here.").arg(where);
}

void note_refused(const QString& text){
    std::lock_guard<std::mutex> lg(g_refused_lock);
    g_refused = text;
    g_refused_ms = QDateTime::currentMSecsSinceEpoch();
}
QString recently_refused(){
    std::lock_guard<std::mutex> lg(g_refused_lock);
    if (g_refused.isEmpty() || QDateTime::currentMSecsSinceEpoch() - g_refused_ms > 60000){
        return QString();
    }
    return g_refused;
}


bool ask_to_let_go(const QByteArray& card, const Holder& holder, int wait_msec){
    if (!holder.held){
        return true;
    }
    if (holder.program || holder.link.isEmpty()){
        return false;
    }
    if (!send_blocking(holder.link, RELEASE_CARD_COMMAND, 1000)){
        return false;
    }
    const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(wait_msec);
    while (std::chrono::steady_clock::now() < until){
        if (!other_holder(card).held){
            //  The card's driver needs a moment after it was closed.
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    return !other_holder(card).held;
}


uint64_t add_let_go(LetGo let_go){
    std::lock_guard<std::mutex> lg(g_let_go_lock);
    const uint64_t id = g_let_go_next++;
    g_let_go[id] = std::move(let_go);
    return id;
}
void remove_let_go(uint64_t id){
    std::lock_guard<std::mutex> lg(g_let_go_lock);
    g_let_go.erase(id);
}
void handle_release_request(){
    std::vector<LetGo> calls;
    {
        std::lock_guard<std::mutex> lg(g_let_go_lock);
        for (const auto& item : g_let_go){
            calls.push_back(item.second);
        }
    }
    for (const LetGo& call : calls){
        if (call){
            call();
        }
    }
}


int run_card_claim_self_check(QString& log){
    int failed = 0;
    const auto check = [&](bool ok, const QString& what){
        log += (ok ? "  OK      " : "  FAILED  ") + what + "\n";
        if (!ok){
            failed++;
        }
    };
    check(!any_card({}) && !any_card({"board-port:COM4"}), "close-if-idle: no card open, or only a board");
    check(any_card({"board-port:COM4", "\\\\?\\usb#vid_345f&pid_2130#a"}), "close-if-idle: a card of its own (another console) keeps it open");
    check(board_ports({"board-port:COM8", "\\\\?\\usb#vid_345f&pid_2130#a", "board-port:COM4"}) == QStringList({"COM4", "COM8"}), "the boards of what is claimed: their ports, not the card");
    Holder holder;
    holder.installation = "2";
    holder.name = "Shiny hunt";
    holder.link = "AIPlaysAll-0123456789ab-i2";
    holder.pid = 4242;
    holder.program = true;
    const Holder back = decode_holder(encode_holder(holder));
    check(back.held && back.installation == "2" && back.name == "Shiny hunt" && back.link == holder.link &&
          back.pid == 4242 && back.program, "card claim: the holder is written and read back");
    const Holder bad = decode_holder("{\"installation\":\"../x\"}");
    check(bad.held && bad.installation.isEmpty(), "card claim: an id that is no installation is left out");
    check(installation_text(Holder()) == tr_ui("another AIPlaysAll window"), "card claim: a holder without an id");
    check(in_use_text(holder, true).contains("2"), "card claim: the text names the installation");

    //  This process: a card it claims is not "held by another" for itself,
    //  and is free again after the last release.
    const QByteArray card = "aiplaysall-self-check-card-" + QByteArray::number(QDateTime::currentMSecsSinceEpoch());
    check(!other_holder(card).held, "card claim: a card nobody has is free");
    check(claim(card, false) && !used_by_program_here(card), "card claim: a page has the card, no program");
    check(claim(card, true) && used_by_program_here(card), "card claim: this process claims a card twice (page and program)");
    check(!other_holder(card).held, "card claim: what this process has is not held by another");
    release(card, true);
    check(!used_by_program_here(card), "card claim: the program is closed, the page still has the card");
    release(card, false);
    check(!other_holder(card).held, "card claim: free again after the last release");

    //  A release request reaches what registered.
    int called = 0;
    const uint64_t id = add_let_go([&]{ called++; });
    handle_release_request();
    remove_let_go(id);
    handle_release_request();
    check(called == 1, "card claim: a release request reaches the pages that show a card");
    return failed;
}


}
}
}

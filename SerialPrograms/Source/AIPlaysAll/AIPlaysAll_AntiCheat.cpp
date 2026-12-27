/*  AIPlaysAll Anti-Cheat
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <map>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll_AntiCheat.h"

#ifdef _WIN32

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <tlhelp32.h>
#ifdef _MSC_VER
#pragma comment(lib, "advapi32.lib")
#endif

#endif

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

//  Names in lower case. A * at the end: whatever comes after it.
struct KnownAntiCheat{
    const char* name;
    //  Files and folders that a game has with it.
    std::vector<const char*> files;
    //  Processes, services and drivers.
    std::vector<const char*> running;
};
const std::vector<KnownAntiCheat>& known_anti_cheats(){
    static const std::vector<KnownAntiCheat> list{
        {
            "Anti-Cheat Expert",
            {"anticheatexpert*", "ace-base*", "ace-boot*", "ace-core*", "ace-csi*", "ace-drv*", "ace-game*", "ace-guard*", "ace-tray*", "sguard*", "tersafe*", "tensafe*", "tenprotect*"},
            {"anticheatexpert*", "ace-*", "sguard*", "tensafe*", "tessafe*"},
        },
        {
            "Easy Anti-Cheat",
            {"easyanticheat*", "start_protected_game.exe"},
            {"easyanticheat*"},
        },
        {
            "BattlEye",
            {"battleye*", "beservice*", "beclient*", "bedaisy*"},
            {"battleye*", "beservice*", "bedaisy*"},
        },
        {
            "nProtect GameGuard",
            {"gameguard*", "gamemon.des", "gamemon64.des", "npggnt*", "npsc.des"},
            {"gameguard*", "gamemon.des*", "gamemon64.des*", "npgg*", "npptnt2*"},
        },
        {
            "XIGNCODE3",
            {"xigncode*", "x3.xem", "xhunter*"},
            {"xigncode*", "xhunter*", "x3.xem*"},
        },
        {
            "Riot Vanguard",
            {"vgk.sys", "vgc.exe", "vgtray.exe", "riot vanguard*"},
            {"vgk", "vgk.sys", "vgc", "vgc.exe", "vgtray.exe"},
        },
        {
            "HoYoKProtect",
            {"hoyokprotect*", "mhyprot*"},
            {"hoyokprotect*", "mhyprot*"},
        },
        {
            "NetEase Anti-Cheat Expert",
            {"neacsafe*", "neacclient*", "neacinterface*"},
            {"neacsafe*", "neacclient*"},
        },
        {
            "Nexon Game Security",
            {"blackcipher*", "blackxchg*"},
            {"blackcipher*", "blackxchg*"},
        },
        {
            "Denuvo Anti-Cheat",
            {"denuvo anti-cheat*", "denuvo-anti-cheat*"},
            {"denuvo anti-cheat*", "denuvo-anti-cheat*"},
        },
        {
            "EA Javelin Anticheat",
            {"eaanticheat*"},
            {"eaanticheat*"},
        },
        {
            "FACEIT Anti-Cheat",
            {"faceit.sys", "faceitservice*"},
            {"faceit", "faceit.sys", "faceitservice*"},
        },
        {
            "Ricochet",
            {"randgrid*"},
            {"randgrid*", "atvi-randgrid*"},
        },
        {
            "PunkBuster",
            {"pnkbstr*", "pbsvc*"},
            {"pnkbstr*"},
        },
        {
            "HackShield",
            {"hshield*", "ehsvc.dll"},
            {"hshield*", "ehdrv*"},
        },
        {
            "EQU8",
            {"equ8*"},
            {"equ8*"},
        },
    };
    return list;
}

bool fits(const QString& name, const char* pattern){
    const QString wanted(pattern);
    return wanted.endsWith('*') ? name.startsWith(wanted.chopped(1)) : name == wanted;
}

std::optional<QString> anti_cheat_of(const QString& name, bool running){
    const QString low = name.trimmed().toLower();
    if (low.isEmpty()){
        return std::nullopt;
    }
    for (const KnownAntiCheat& one : known_anti_cheats()){
        for (const char* pattern : running ? one.running : one.files){
            if (fits(low, pattern)){
                return QString(one.name);
            }
        }
    }
    //  One that is not in the list, but says what it is.
    QString letters;
    for (const QChar c : low){
        if (c.isLetterOrNumber()){
            letters += c;
        }
    }
    if (letters.contains("anticheat") || letters.contains(QString::fromUtf8("\xe5\x8f\x8d\xe4\xbd\x9c\xe5\xbc\x8a"))){
        return QString("an anti-cheat");
    }
    return std::nullopt;
}

AntiCheatAnswer no(const QString& why){
    return {false, why + "\nThe program does not play a game that is guarded by an anti-cheat. Play it on the phone instead."};
}
AntiCheatAnswer not_looked_at(const QString& what){
    return no("The game is not played in its window: whether an anti-cheat guards it could not be checked (" + what + ").");
}

QStringList parts_of(const QString& path){
    return QString(path).replace('\\', '/').split('/', Qt::SkipEmptyParts);
}

//  A folder with the programs of many makers: what stands there is not of this game.
bool is_shared(const QString& folder){
    const QString low = folder.toLower();
    return low.startsWith("program files") || low == "programdata" || low == "users" || low == "appdata" || low == "local" || low == "roaming"
        || low == "locallow" || low == "programs" || low == "common" || low == "steamapps" || low == "windowsapps" || low == "desktop"
        || low == "downloads" || low == "documents" || low == "games";
}

}


std::optional<QStringList> names_around(const QString& program, const ReadFolder& read){
    //  (More than a game has. A folder that leads back to itself would go on for ever.)
    constexpr qsizetype MOST_NAMES = 1000000;
    constexpr int DEEPEST = 60;
    constexpr int HIGHER = 3;

    const QString path = QString(program).replace('\\', '/');
    const qsizetype end = path.lastIndexOf('/');
    if (end <= 0){
        return std::nullopt;
    }
    QStringList ret;
    std::vector<std::pair<QString, int>> todo{{path.left(end), 0}};
    while (!todo.empty()){
        const auto [folder, depth] = todo.back();
        todo.pop_back();
        const std::optional<std::vector<FolderEntry>> entries = read(folder);
        if (!entries || depth > DEEPEST){
            return std::nullopt;
        }
        for (const FolderEntry& entry : *entries){
            ret << entry.name;
            if (entry.folder){
                todo.emplace_back(folder + "/" + entry.name, depth + 1);
            }
        }
        if (ret.size() > MOST_NAMES){
            return std::nullopt;
        }
    }

    QString folder = path.left(end);
    for (int c = 0; c < HIGHER; c++){
        const qsizetype up = folder.lastIndexOf('/');
        //  (Not the drive itself.)
        if (up <= 0 || folder.left(up).endsWith(':')){
            break;
        }
        folder = folder.left(up);
        if (is_shared(folder.section('/', -1))){
            break;
        }
        const std::optional<std::vector<FolderEntry>> entries = read(folder);
        if (!entries){
            return std::nullopt;
        }
        for (const FolderEntry& entry : *entries){
            ret << entry.name;
        }
    }
    return ret;
}


std::optional<QString> anti_cheat_of_file(const QString& name){
    return anti_cheat_of(name, false);
}
std::optional<QString> anti_cheat_that_runs(const QString& name){
    return anti_cheat_of(name, true);
}

AntiCheatAnswer may_be_played(const AroundGame& around){
    //  (Not the whole path in these texts: they can go to Discord, and it can have the name of the Windows account in it.)
    const QStringList path = around.program ? parts_of(*around.program) : QStringList();
    //  A window of Windows itself: of the Explorer with the folder of the game open, or around an app of the Store. What
    //  stands around that program says nothing about the game.
    if (path.value(1).compare("Windows", Qt::CaseInsensitive) == 0){
        return no("The window is one of Windows itself (" + path.back() + "), not of the game. Close it, or choose the window of the game in the options.");
    }
    //  What was found comes first: it says more than what is missing.
    for (const QString& part : path){
        if (const std::optional<QString> found = anti_cheat_of_file(part)){
            return no("The game is not played in its window: its program is a part of " + *found + " (" + part + ").");
        }
    }
    if (around.files){
        for (const QString& name : *around.files){
            if (const std::optional<QString> found = anti_cheat_of_file(name)){
                return no("The game is not played in its window: it comes with " + *found + " (\"" + name + "\" in its folder).");
            }
        }
    }
    const auto runs = [](const std::optional<QStringList>& names, const QString& what) -> std::optional<AntiCheatAnswer>{
        if (names){
            for (const QString& name : *names){
                if (const std::optional<QString> found = anti_cheat_that_runs(name)){
                    return no(
                        "The game is not played in its window: " + *found + " runs on this computer (the " + what + " \"" + name +
                        "\"). When it belongs to another game, close that game first."
                    );
                }
            }
        }
        return std::nullopt;
    };
    if (const std::optional<AntiCheatAnswer> answer = runs(around.processes, "process")){
        return *answer;
    }
    if (const std::optional<AntiCheatAnswer> answer = runs(around.services, "service or driver")){
        return *answer;
    }

    if (path.isEmpty()){
        return not_looked_at("Windows does not say which program the window belongs to");
    }
    //  (The program itself is in its folder: a list without it is no list.)
    if (!around.files || !around.files->contains(path.back(), Qt::CaseInsensitive)){
        return not_looked_at("the folder of the game cannot be read");
    }
    if (!around.processes || around.processes->isEmpty()){
        return not_looked_at("Windows does not say which programs run");
    }
    if (!around.services || around.services->isEmpty()){
        return not_looked_at("Windows does not say which services and drivers run");
    }
    return {true, QString()};
}


//  ---- What Windows says

#ifdef _WIN32

namespace{

std::optional<QString> program_of(WindowHandle window){
    DWORD id = 0;
    GetWindowThreadProcessId(static_cast<HWND>(window), &id);
    //  (The right to ask for its name, and nothing else.)
    const HANDLE process = id == 0 ? nullptr : OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, id);
    if (process == nullptr){
        return std::nullopt;
    }
    std::vector<wchar_t> path(32768);
    DWORD length = (DWORD)path.size();
    const bool known = QueryFullProcessImageNameW(process, 0, path.data(), &length) != FALSE;
    CloseHandle(process);
    if (!known){
        return std::nullopt;
    }
    return QString::fromWCharArray(path.data(), (qsizetype)length);
}

std::optional<std::vector<FolderEntry>> read_folder(const QString& folder){
    //  (So also a path of more than 260 characters.)
    const QString path = QString(folder).replace('/', '\\');
    const std::wstring all = ((path.startsWith("\\\\") ? path : "\\\\?\\" + path) + "\\*").toStdWString();
    WIN32_FIND_DATAW entry = {};
    const HANDLE search = FindFirstFileW(all.c_str(), &entry);
    if (search == INVALID_HANDLE_VALUE){
        const DWORD error = GetLastError();
        //  A folder that the game deleted in the meantime has nothing in it.
        if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND){
            return std::vector<FolderEntry>();
        }
        return std::nullopt;
    }
    std::vector<FolderEntry> entries;
    do{
        const QString name = QString::fromWCharArray(entry.cFileName);
        if (name != "." && name != ".."){
            entries.push_back(FolderEntry{name, (entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0});
        }
    }while (FindNextFileW(search, &entry));
    const bool complete = GetLastError() == ERROR_NO_MORE_FILES;
    FindClose(search);
    if (!complete){
        return std::nullopt;
    }
    return entries;
}

std::optional<QStringList> running_processes(){
    const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE){
        return std::nullopt;
    }
    QStringList names;
    PROCESSENTRY32W entry = {};
    entry.dwSize = sizeof(entry);
    for (BOOL more = Process32FirstW(snapshot, &entry); more; more = Process32NextW(snapshot, &entry)){
        names << QString::fromWCharArray(entry.szExeFile);
    }
    const bool complete = GetLastError() == ERROR_NO_MORE_FILES;
    CloseHandle(snapshot);
    if (!complete){
        return std::nullopt;
    }
    return names;
}

std::optional<QStringList> running_services(){
    const SC_HANDLE manager = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_ENUMERATE_SERVICE);
    if (manager == nullptr){
        return std::nullopt;
    }
    QStringList names;
    //  (A quarter of a megabyte is the most that Windows gives at once.)
    std::vector<BYTE> memory(256 * 1024);
    DWORD resume = 0;
    bool complete = false;
    for (int turn = 0; turn < 100 && !complete; turn++){
        DWORD needed = 0;
        DWORD count = 0;
        const BOOL ok = EnumServicesStatusExW(
            manager, SC_ENUM_PROCESS_INFO, SERVICE_WIN32 | SERVICE_DRIVER, SERVICE_ACTIVE,
            memory.data(), (DWORD)memory.size(), &needed, &count, &resume, nullptr
        );
        if (!ok && GetLastError() != ERROR_MORE_DATA){
            break;
        }
        const ENUM_SERVICE_STATUS_PROCESSW* services = reinterpret_cast<const ENUM_SERVICE_STATUS_PROCESSW*>(memory.data());
        for (DWORD c = 0; c < count; c++){
            names << QString::fromWCharArray(services[c].lpServiceName);
            names << QString::fromWCharArray(services[c].lpDisplayName);
        }
        complete = ok != FALSE;
    }
    CloseServiceHandle(manager);
    if (!complete){
        return std::nullopt;
    }
    return names;
}

}

AroundGame look_around(WindowHandle window, bool with_files, const std::function<void()>& busy){
    AroundGame around;
    around.program = program_of(window);
    around.processes = running_processes();
    around.services = running_services();
    if (with_files && around.program){
        around.files = names_around(*around.program, [&](const QString& folder){
            if (busy){
                busy();
            }
            return read_folder(folder);
        });
    }
    return around;
}

#else

AroundGame look_around(WindowHandle, bool, const std::function<void()>&){
    return AroundGame();
}

#endif



//  ---------------------------------------------------------------------
//  Tests
//  ---------------------------------------------------------------------

namespace{

class Test_AntiCheat : public UnitTest{
public:
    Test_AntiCheat()
        : UnitTest("AIPlaysAll::AntiCheat - a game with an anti-cheat is not played")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        const auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        AroundGame clean;
        clean.program = "C:\\YostarGames\\Arknights_EN\\Arknights.exe";
        clean.files = QStringList{"Arknights.exe", "UnityPlayer.dll", "Arknights_Data", "GameAssembly.dll", "ace-editor.js", "level0", "vgc.ab"};
        clean.processes = QStringList{"System", "explorer.exe", "Arknights.exe", "Arknights_EN_Gamelauncher.exe", "AIPlaysAll.exe", "FACEIT.exe"};
        clean.services = QStringList{"Dhcp", "DHCP Client", "Tcpip", "nvlddmkm", "WinDefend", "BFE", "Base Filtering Engine"};
        check(may_be_played(clean).play && may_be_played(clean).why.isEmpty(), "a game without one is played: " + may_be_played(clean).why.toStdString());

        const auto refuses = [&](const AroundGame& around, const QString& says, const std::string& what){
            const AntiCheatAnswer answer = may_be_played(around);
            check(!answer.play && answer.why.contains(says), what + ": " + (answer.play ? "it plays" : answer.why.toStdString()));
        };

        //  In the folder of the game.
        for (const auto& [name, says] : std::vector<std::pair<QString, QString>>{
            {"AntiCheatExpert", "Anti-Cheat Expert"},
            {"ACE-BASE.sys", "Anti-Cheat Expert"},
            {"ACE-Base64.dll", "Anti-Cheat Expert"},
            {"SGuard64.exe", "Anti-Cheat Expert"},
            {"EasyAntiCheat_EOS_Setup.exe", "Easy Anti-Cheat"},
            {"BattlEye", "BattlEye"},
            {"BEClient_x64.dll", "BattlEye"},
            {"GameGuard", "nProtect GameGuard"},
            {"GameMon.des", "nProtect GameGuard"},
            {"XIGNCODE", "XIGNCODE3"},
            {"HoYoKProtect.sys", "HoYoKProtect"},
            {"mhyprot3.sys", "HoYoKProtect"},
            {"HGAntiCheat.dll", "an anti-cheat"},
            {"new_anti-cheat_x64.dll", "an anti-cheat"},
        }){
            AroundGame around = clean;
            around.files->append(name);
            refuses(around, says, "the file " + name.toStdString());
            refuses(around, name, "and it says which");
        }
        //  Processes.
        for (const auto& [name, says] : std::vector<std::pair<QString, QString>>{
            {"SGuard64.exe", "Anti-Cheat Expert"},
            {"SGuardSvc64.exe", "Anti-Cheat Expert"},
            {"ACE-Tray.exe", "Anti-Cheat Expert"},
            {"EasyAntiCheat_EOS.exe", "Easy Anti-Cheat"},
            {"BEService_x64.exe", "BattlEye"},
            {"GameMon64.des", "nProtect GameGuard"},
            {"vgtray.exe", "Riot Vanguard"},
            {"xhunter1.sys", "XIGNCODE3"},
        }){
            AroundGame around = clean;
            around.processes->append(name);
            refuses(around, says, "the process " + name.toStdString());
        }
        //  Services and drivers: their names, or what they are called.
        for (const auto& [name, says] : std::vector<std::pair<QString, QString>>{
            {"ACE-BASE", "Anti-Cheat Expert"},
            {"ACE-GAME", "Anti-Cheat Expert"},
            {"AntiCheatExpert Service", "Anti-Cheat Expert"},
            {"EasyAntiCheat", "Easy Anti-Cheat"},
            {"BEDaisy", "BattlEye"},
            {"vgk", "Riot Vanguard"},
            {"HoYoKProtect", "HoYoKProtect"},
            {"xhunter1", "XIGNCODE3"},
            {"FACEIT", "FACEIT Anti-Cheat"},
        }){
            AroundGame around = clean;
            around.services->append(name);
            refuses(around, says, "the service " + name.toStdString());
            refuses(around, "another game", "and that it may be another game's");
        }
        {
            AroundGame around = clean;
            around.program = "C:\\Games\\AntiCheatExpert\\Arknights.exe";
            refuses(around, "Anti-Cheat Expert", "a folder above the game");
        }

        //  A window of Windows itself is not the game.
        for (const char* program : {"C:\\Windows\\explorer.exe", "C:\\WINDOWS\\System32\\ApplicationFrameHost.exe"}){
            AroundGame around = clean;
            around.program = program;
            around.files->append(parts_of(program).back());
            refuses(around, "one of Windows itself", program);
        }
        //  The path has the name of the account in it, and what is said here can go to Discord.
        {
            AroundGame around = clean;
            around.program = "C:\\Users\\Jane Doe\\AntiCheatExpert\\Arknights.exe";
            check(!may_be_played(around).why.contains("Jane"), "the name of the account is said");
        }

        //  The folders around the game.
        std::map<QString, std::vector<FolderEntry>> disk{
            {"D:/Games", {{"EasyAntiCheat", true}, {"Ark", true}}},
            {"D:/Games/Ark", {{"Binaries", true}, {"readme.txt", false}}},
            {"D:/Games/Ark/Binaries", {{"Win64", true}, {"beside.txt", false}}},
            {"D:/Games/Ark/Binaries/Win64", {{"Ark.exe", false}, {"Data", true}}},
            {"D:/Games/Ark/Binaries/Win64/Data", {{"deep", true}, {"level0", false}}},
            {"D:/Games/Ark/Binaries/Win64/Data/deep", {{"SGuard64.exe", false}}},
        };
        QStringList looked;
        QString locked;
        const ReadFolder read = [&](const QString& folder) -> std::optional<std::vector<FolderEntry>>{
            looked << folder;
            const auto iter = disk.find(folder);
            if (iter == disk.end() || folder == locked){
                return std::nullopt;
            }
            return iter->second;
        };
        const QString game = "D:\\Games\\Ark\\Binaries\\Win64\\Ark.exe";
        const std::optional<QStringList> names = names_around(game, read);
        check(names && names->contains("SGuard64.exe") && names->contains("beside.txt") && names->contains("readme.txt"), "the names below and beside the game");
        check(names && !names->contains("EasyAntiCheat") && !looked.contains("D:/Games"), "not of a folder with other games");
        for (const char* one : {"D:/Games/Ark", "D:/Games/Ark/Binaries/Win64", "D:/Games/Ark/Binaries/Win64/Data/deep"}){
            locked = one;
            check(!names_around(game, read), std::string("half a list is none: ") + one);
        }
        locked.clear();
        disk["D:/Games/Ark/Binaries/Win64/Data/deep"] = {{"deep", true}};
        const ReadFolder round = [&](const QString& folder) -> std::optional<std::vector<FolderEntry>>{
            return folder.endsWith("/deep") ? std::vector<FolderEntry>{{"deep", true}} : disk[folder];
        };
        check(!names_around(game, round), "a folder that leads back to itself");
        check(!names_around("Ark.exe", read) && !names_around("", read), "a program without a folder");

        //  What cannot be looked at is a no.
        {
            AroundGame around = clean;
            around.program.reset();
            refuses(around, "could not be checked", "without the program of the window");
            around = clean;
            around.files.reset();
            refuses(around, "could not be checked", "without the files");
            around.files = QStringList{"UnityPlayer.dll"};
            refuses(around, "could not be checked", "a list of files without the game itself");
            around = clean;
            around.processes = QStringList();
            refuses(around, "could not be checked", "without the processes");
            around = clean;
            around.services.reset();
            refuses(around, "could not be checked", "without the services");
            refuses(AroundGame(), "could not be checked", "without anything");
            //  And what was found is said, whatever else is missing.
            around.processes->append("SGuard64.exe");
            refuses(around, "Anti-Cheat Expert", "one that was found, with the services missing");
        }
#ifndef _WIN32
        refuses(look_around(nullptr, true), "could not be checked", "a computer that is no Windows");
#endif
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_AntiCheat(UnitTestDatabase& database){
    database.add<Test_AntiCheat>();
}


}
}

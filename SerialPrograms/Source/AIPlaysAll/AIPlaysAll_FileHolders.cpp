/*  AIPlaysAll File Holders
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <string>
#include <QDir>
#include <QFileInfo>
#include "AIPlaysAll_FileHolders.h"
#include "AIPlaysAll_Language.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <RestartManager.h>
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{


#ifdef _WIN32
namespace{

//  Loaded when it is asked for: nearly no start of the program needs it.
class RestartManager{
public:
    RestartManager()
        : m_library(LoadLibraryExW(L"rstrtmgr.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32))
    {
        if (m_library == nullptr){
            return;
        }
        load(start_session, "RmStartSession");
        load(register_resources, "RmRegisterResources");
        load(get_list, "RmGetList");
        load(end_session, "RmEndSession");
    }
    ~RestartManager(){
        if (m_library != nullptr){
            FreeLibrary(m_library);
        }
    }
    RestartManager(const RestartManager&) = delete;
    void operator=(const RestartManager&) = delete;

    bool ready() const{
        return start_session != nullptr && register_resources != nullptr && get_list != nullptr && end_session != nullptr;
    }

    decltype(&RmStartSession) start_session = nullptr;
    decltype(&RmRegisterResources) register_resources = nullptr;
    decltype(&RmGetList) get_list = nullptr;
    decltype(&RmEndSession) end_session = nullptr;

private:
    template <typename Function>
    void load(Function& function, const char* name){
        function = reinterpret_cast<Function>(reinterpret_cast<void*>(GetProcAddress(m_library, name)));
    }
    HMODULE m_library;
};

//  The file of a process, without the folder. Empty: it ended, or is not ours
//  to look at. "started": the process that is meant; Windows gives the number of
//  one that ended to another.
QString program_of(DWORD process_id, const FILETIME& started){
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, process_id);
    if (process == nullptr){
        return QString();
    }
    QString name;
    FILETIME created, ended, kernel, user;
    if (GetProcessTimes(process, &created, &ended, &kernel, &user) != 0 && CompareFileTime(&created, &started) == 0){
        std::vector<wchar_t> path(32768);
        DWORD length = (DWORD)path.size();
        if (QueryFullProcessImageNameW(process, 0, path.data(), &length) != 0){
            name = QFileInfo(QDir::fromNativeSeparators(QString::fromWCharArray(path.data(), (qsizetype)length))).fileName();
        }
    }
    CloseHandle(process);
    return name;
}

std::vector<RM_PROCESS_INFO> ask_restart_manager(const RestartManager& manager, const QStringList& files){
    DWORD session = 0;
    WCHAR key[CCH_RM_SESSION_KEY + 1] = {};
    if (manager.start_session(&session, 0, key) != ERROR_SUCCESS){
        return {};
    }
    std::vector<std::wstring> paths;
    std::vector<const wchar_t*> pointers;
    for (const QString& file : files){
        paths.push_back(QDir::toNativeSeparators(QFileInfo(file).absoluteFilePath()).toStdWString());
    }
    for (const std::wstring& path : paths){
        pointers.push_back(path.c_str());
    }
    std::vector<RM_PROCESS_INFO> list;
    if (manager.register_resources(session, (UINT)pointers.size(), pointers.data(), 0, nullptr, 0, nullptr) == ERROR_SUCCESS){
        //  The list can grow between the two questions.
        UINT needed = 0;
        for (int attempt = 0; attempt < 4; attempt++){
            UINT count = (UINT)list.size();
            DWORD reasons = 0;
            const DWORD result = manager.get_list(session, &needed, &count, list.empty() ? nullptr : list.data(), &reasons);
            if (result == ERROR_MORE_DATA){
                list.assign((size_t)needed + 4, RM_PROCESS_INFO{});
                continue;
            }
            list.resize(result == ERROR_SUCCESS ? count : 0);
            break;
        }
        //  (Still growing after the last attempt: nothing was filled in.)
        list.erase(std::remove_if(list.begin(), list.end(), [](const RM_PROCESS_INFO& info){
            return info.Process.dwProcessId == 0;
        }), list.end());
    }
    manager.end_session(session);
    return list;
}

}
#endif


std::vector<FileHolder> programs_using(const QStringList& files, bool with_this_one){
    std::vector<FileHolder> holders;
#ifdef _WIN32
    //  (It refuses the whole question when a folder is among the files.)
    QStringList there;
    for (const QString& file : files){
        if (QFileInfo(file).isFile()){
            there.push_back(file);
        }
    }
    if (there.isEmpty()){
        return holders;
    }
    const RestartManager manager;
    if (!manager.ready()){
        return holders;
    }
    for (const RM_PROCESS_INFO& info : ask_restart_manager(manager, there)){
        if (!with_this_one && info.Process.dwProcessId == GetCurrentProcessId()){
            continue;
        }
        FileHolder holder;
        holder.process = info.Process.dwProcessId;
        holder.name = QString::fromWCharArray(info.strAppName).trimmed();
        holder.program = program_of(info.Process.dwProcessId, info.Process.ProcessStartTime);
        holder.service = info.ApplicationType == RmService || info.ApplicationType == RmCritical;
        if (holder.name.isEmpty()){
            holder.name = holder.program;
        }
        if (!holder.name.isEmpty()){
            holders.push_back(holder);
        }
    }
    //  What the user can close first.
    std::stable_sort(holders.begin(), holders.end(), [](const FileHolder& a, const FileHolder& b){
        return !a.service && b.service;
    });
#else
    (void)files;
    (void)with_this_one;
#endif
    return holders;
}


namespace{

QString holder_name(const FileHolder& holder){
    return holder.program.isEmpty() || holder.program.compare(holder.name, Qt::CaseInsensitive) == 0
        ? holder.name
        : holder.name + " (" + holder.program + ")";
}

}

QString holder_names(const std::vector<FileHolder>& holders){
    //  Several processes of one program (a browser has dozens) are one name.
    QStringList names;
    for (const FileHolder& holder : holders){
        const QString name = holder_name(holder);
        if (!names.contains(name)){
            names.push_back(name);
        }
    }
    constexpr qsizetype MOST = 3;
    if (names.size() > MOST){
        names = names.mid(0, MOST);
        names.back() += ", ...";
    }
    return names.join(", ");
}

QString holder_log_text(const std::vector<FileHolder>& holders){
    QStringList names;
    for (const FileHolder& holder : holders){
        names.push_back(holder_name(holder) + ", process " + QString::number(holder.process));
    }
    return names.join("; ");
}

QString in_use_text(const QString& file, const std::vector<FileHolder>& holders){
    if (holders.empty()){
        return QString();
    }
    const bool only_services = std::all_of(holders.begin(), holders.end(), [](const FileHolder& holder){
        return holder.service;
    });
    const QString text = only_services
        ? tr_ui("%1 is in use by %2. Wait a few minutes, then update again.")
        : tr_ui("%1 is in use by %2. Close that first, then update again.");
    return text.arg(QDir::toNativeSeparators(file), holder_names(holders));
}


}
}

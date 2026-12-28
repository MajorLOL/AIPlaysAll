/*  AIPlaysAll Qt Faults
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <QList>
#include <QNetworkProxy>
#include "AIPlaysAll_QtFaults.h"

#if defined(__linux__)
#include <QByteArray>
#endif

#if defined(_WIN32)
#include <atomic>
#include <chrono>
#include <cwchar>
#include <utility>
#include <QMediaPlayer>
#include <Windows.h>
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

//  The answers of the system, but "no proxy" for a question without a name.
class NamelessWithoutProxy final : public QNetworkProxyFactory{
public:
    virtual QList<QNetworkProxy> queryProxy(const QNetworkProxyQuery& query) override{
        const QNetworkProxyQuery::QueryType type = query.queryType();
        if (query.peerHostName().isEmpty() &&
            (type == QNetworkProxyQuery::TcpSocket || type == QNetworkProxyQuery::UdpSocket)
        ){
            return QList<QNetworkProxy>{QNetworkProxy(QNetworkProxy::NoProxy)};
        }
        return systemProxyForQuery(query);
    }
};

}


void work_around_qt_faults(){
    if (QNetworkProxyFactory::usesSystemConfiguration()){
        //  Qt deletes it.
        QNetworkProxyFactory::setApplicationProxyFactory(new NamelessWithoutProxy());
    }

#if defined(__linux__)
    if (qgetenv("XDG_CURRENT_DESKTOP").split(':').contains("GNOME")){
        const char* const NAME = "QT_WAYLAND_DISABLED_INTERFACES";
        const QByteArray SESSION_MANAGER = "xdg_session_manager_v1";
        QByteArray off = qgetenv(NAME);
        if (!off.split(',').contains(SESSION_MANAGER)){
            off += off.isEmpty() ? SESSION_MANAGER : "," + SESSION_MANAGER;
            qputenv(NAME, off);
        }
    }
#endif
}


#if defined(_WIN32)

namespace{

//  How far steady_clock, the clock of Qt's player, is ahead of the one that
//  stands still while the computer sleeps. Only a change of it says something.
std::chrono::milliseconds time_asleep(){
    ULONGLONG awake = 0;    //  In 100 ns.
    QueryUnbiasedInterruptTime(&awake);
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()
    ) - std::chrono::milliseconds(awake / 10000);
}

}

void keep_film_in_time(QMediaPlayer& player){
    //  The player says every 50 ms where it is, and only while it plays.
    QObject::connect(
        &player, &QMediaPlayer::positionChanged, &player,
        [&player, asleep = time_asleep(), position = qint64(0)](qint64 now) mutable{
            const std::chrono::milliseconds asleep_before = std::exchange(asleep, time_asleep());
            const qint64 position_before = std::exchange(position, now);
            if (asleep - asleep_before > std::chrono::seconds(1)){
                //  (Pause and play would not do: Qt keeps the time that it is ahead.)
                player.setPosition(position_before);
            }
        }
    );
}

#else

void keep_film_in_time(QMediaPlayer&){}

#endif


#if defined(_WIN32)

namespace{

//  The name that Qt gives the threads that ask (qwindowsaudiodevice.cpp).
const wchar_t* const QUESTION_THREAD = L"WasapiProbeThreadpool";

//  Set by the crash test: its questions come from this program, not from Qt.
std::atomic<bool> g_test(false);


HMODULE module_of(DWORD64 address){
    HMODULE ret = nullptr;
    GetModuleHandleExW(
        GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(address), &ret
    );
    return ret;
}

//  (Not in every version of Windows that the program runs on, so not linked.)
using GetDescription = HRESULT (WINAPI*)(HANDLE, PWSTR*);
using SetDescription = HRESULT (WINAPI*)(HANDLE, PCWSTR);

template <typename Function>
Function kernel_function(const char* name){
    const HMODULE kernel = GetModuleHandleW(L"KernelBase.dll");
    if (kernel == nullptr){
        return nullptr;
    }
    return reinterpret_cast<Function>(reinterpret_cast<void*>(GetProcAddress(kernel, name)));
}

bool is_question_thread(){
    const GetDescription get_description = kernel_function<GetDescription>("GetThreadDescription");
    PWSTR name = nullptr;
    if (get_description == nullptr || FAILED(get_description(GetCurrentThread(), &name)) || name == nullptr){
        return false;
    }
    const bool ret = std::wcscmp(name, QUESTION_THREAD) == 0;
    LocalFree(name);
    return ret;
}

}


bool skip_crashed_sound_question(EXCEPTION_POINTERS* crash){
#if defined(_M_X64) || defined(__x86_64__)
    if (crash == nullptr || crash->ExceptionRecord == nullptr || crash->ContextRecord == nullptr ||
        crash->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION ||
        !is_question_thread()
    ){
        return false;
    }
    const HMODULE asker = GetModuleHandleW(g_test ? nullptr : L"Qt6Multimedia.dll");
    if (asker == nullptr){
        return false;
    }

    //  Leave one function after the other, as a return would, until we are back
    //  in the one that asked.
    CONTEXT context = *crash->ContextRecord;
    for (int c = 0; c < 64 && context.Rip != 0; c++){
        if (module_of(context.Rip) == asker){
            if (c == 0){
                //  It crashed by itself.
                return false;
            }
            context.Rax = static_cast<DWORD64>(static_cast<LONG64>(E_FAIL));
            *crash->ContextRecord = context;
            return true;
        }
        DWORD64 base = 0;
        RUNTIME_FUNCTION* function = RtlLookupFunctionEntry(context.Rip, &base, nullptr);
        if (function == nullptr){
            //  One that uses no stack of its own.
            context.Rip = *reinterpret_cast<const DWORD64*>(context.Rsp);
            context.Rsp += sizeof(DWORD64);
            continue;
        }
        void* handler_data = nullptr;
        DWORD64 frame = 0;
        RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, context.Rip, function, &context, &handler_data, &frame, nullptr);
    }
#else
    (void)crash;
#endif
    return false;
}


namespace{

//  Functions of Windows, called with a place that cannot be written: they
//  crash in their own module, as the sound software does.
using Move = HRESULT (WINAPI*)(void*, const void*, size_t);

DWORD WINAPI ask_and_crash(void* result){
    const SetDescription set_description = kernel_function<SetDescription>("SetThreadDescription");
    const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (set_description == nullptr || ntdll == nullptr){
        return 0;
    }
    set_description(GetCurrentThread(), QUESTION_THREAD);
    const Move move = reinterpret_cast<Move>(reinterpret_cast<void*>(GetProcAddress(ntdll, "RtlMoveMemory")));
    if (move == nullptr){
        return 0;
    }
    const char from[256] = {};
    //  Twice: Qt asks more than one question.
    const HRESULT first = move(reinterpret_cast<void*>(static_cast<uintptr_t>(16)), from, sizeof(from));
    const HRESULT second = move(reinterpret_cast<void*>(static_cast<uintptr_t>(16)), from, sizeof(from));
    *static_cast<bool*>(result) = first == E_FAIL && second == E_FAIL;
    return 0;
}

}

bool survives_crashed_sound_question(){
    g_test = true;
    bool survived = false;
    const HANDLE thread = CreateThread(nullptr, 0, ask_and_crash, &survived, 0, nullptr);
    if (thread != nullptr){
        WaitForSingleObject(thread, INFINITE);
        CloseHandle(thread);
    }
    g_test = false;
    return survived;
}

#endif


}
}

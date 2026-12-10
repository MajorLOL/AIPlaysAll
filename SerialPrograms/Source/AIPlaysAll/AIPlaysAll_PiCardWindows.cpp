/*  AIPlaysAll Pi Card on Windows: the drives, the rights of an administrator, Imager's console and the eject, in C++
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See AIPlaysAll_PiCard.h.  This was PowerShell before (Get-Disk, Start-Process -Verb RunAs, a script in a hidden conhost that
 *  read its console, Add-PartitionAccessPath, Shell.Application's Eject): now it is Windows' own functions.
 *
 */

#include <stdio.h>
#include <string.h>
#include <atomic>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStringList>
#include "AIPlaysAll_PiCard.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <winioctl.h>
#include <shellapi.h>
#pragma comment(lib, "shell32.lib")
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PiCard{


const char* const IMAGER_HELPER_OPTION = "--pi-card-imager";
const char* const FAKE_IMAGER_OPTION = "--pi-card-fake-imager";


QString windows_argument(const QString& text){
    //  The rules of CommandLineToArgvW: backslashes are only special in front of a quote.
    if (!text.isEmpty() && !text.contains(' ') && !text.contains('\t') && !text.contains('"')){
        return text;
    }
    QString out = "\"";
    int slashes = 0;
    for (const QChar c : text){
        if (c == '\\'){
            slashes++;
            continue;
        }
        if (c == '"'){
            out += QString(slashes * 2 + 1, '\\') + '"';
        }else{
            out += QString(slashes, '\\') + c;
        }
        slashes = 0;
    }
    out += QString(slashes * 2, '\\') + '"';
    return out;
}

QString console_text(const QByteArray& bytes){
    //  What a pseudo console sends is what its screen shows, drawn with VT sequences: a move of the cursor is a new piece
    //  (a line that is drawn again, like the bar of Imager), the colors and the rest go.
    const QString text = QString::fromUtf8(bytes);
    QString out;
    out.reserve(text.size());
    for (qsizetype i = 0; i < text.size(); i++){
        const QChar c = text[i];
        if (c != QChar(0x1b)){
            if (c == '\r' || c == '\n' || c == '\t' || c.unicode() >= 0x20){
                out += c;
            }
            continue;
        }
        if (i + 1 >= text.size()){
            break;
        }
        const QChar kind = text[i + 1];
        if (kind == '['){
            qsizetype end = i + 2;
            while (end < text.size() && (text[end].unicode() < 0x40 || text[end].unicode() > 0x7e)){
                end++;
            }
            if (end >= text.size()){
                break;
            }
            if (QString("HfABCDEFGd").contains(text[end])){
                out += '\n';
            }
            i = end;
        }else if (kind == ']'){
            //  A title: up to BEL or ESC backslash.
            qsizetype end = i + 2;
            while (end < text.size() && text[end] != QChar(0x07) && !(text[end] == QChar(0x1b) && end + 1 < text.size() && text[end + 1] == '\\')){
                end++;
            }
            i = end < text.size() && text[end] == QChar(0x1b) ? end + 1 : end;
        }else{
            i++;
        }
    }
    return out;
}


#ifndef _WIN32

bool is_card_helper(int, char*[]){
    return false;
}
int run_card_helper(){
    return 1;
}

#else

namespace{

QString last_error(DWORD code = GetLastError()){
    wchar_t* text = nullptr;
    const DWORD size = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, code, 0, reinterpret_cast<wchar_t*>(&text), 0, nullptr
    );
    QString out = size > 0 && text != nullptr ? QString::fromWCharArray(text, (qsizetype)size).trimmed() : QString();
    if (text != nullptr){
        LocalFree(text);
    }
    return (out.isEmpty() ? QString("error") : out) + " (" + QString::number(code) + ")";
}

class Handle{
public:
    explicit Handle(HANDLE handle = INVALID_HANDLE_VALUE) : m_handle(handle) {}
    ~Handle(){ reset(); }
    Handle(const Handle&) = delete;
    void operator=(const Handle&) = delete;
    void reset(HANDLE handle = INVALID_HANDLE_VALUE){
        if (valid()){
            CloseHandle(m_handle);
        }
        m_handle = handle;
    }
    bool valid() const{ return m_handle != INVALID_HANDLE_VALUE && m_handle != nullptr; }
    HANDLE get() const{ return m_handle; }
    HANDLE* out(){ reset(); return &m_handle; }
private:
    HANDLE m_handle;
};

HANDLE open_device(const std::wstring& path, DWORD access){
    return CreateFileW(path.c_str(), access, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
}

//  The disk numbers of the volume that Windows lives on (C:): never offered, never touched.
std::set<DWORD> windows_disks(){
    std::set<DWORD> out;
    wchar_t folder[MAX_PATH] = {};
    if (GetWindowsDirectoryW(folder, MAX_PATH) < 2 || folder[1] != L':'){
        return out;
    }
    const std::wstring volume = std::wstring(L"\\\\.\\") + folder[0] + L":";
    Handle handle(open_device(volume, 0));
    if (!handle.valid()){
        return out;
    }
    std::vector<char> buffer(sizeof(VOLUME_DISK_EXTENTS) + 16 * sizeof(DISK_EXTENT));
    DWORD got = 0;
    if (DeviceIoControl(handle.get(), IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS, nullptr, 0, buffer.data(), (DWORD)buffer.size(), &got, nullptr)){
        const VOLUME_DISK_EXTENTS* extents = reinterpret_cast<const VOLUME_DISK_EXTENTS*>(buffer.data());
        for (DWORD c = 0; c < extents->NumberOfDiskExtents && c < 17; c++){
            out.insert(extents->Extents[c].DiskNumber);
        }
    }
    return out;
}

QString descriptor_text(const std::vector<char>& buffer, DWORD offset){
    if (offset == 0 || offset >= buffer.size()){
        return QString();
    }
    const char* text = buffer.data() + offset;
    return QString::fromLatin1(text, (qsizetype)strnlen(text, buffer.size() - offset)).simplified();
}

}


std::vector<Disk> windows_removable_disks(QString* error){
    std::vector<Disk> out;
    const std::set<DWORD> windows = windows_disks();
    if (windows.empty()){
        if (error != nullptr){
            *error = "The disk that Windows is on could not be found: no disk is offered.";
        }
        return out;
    }
    for (DWORD number = 0; number < 64; number++){
        if (windows.count(number) != 0){
            continue;
        }
        const std::wstring path = L"\\\\.\\PhysicalDrive" + std::to_wstring(number);
        //  No rights asked for: what it is and how big it is can be read without those of an administrator.
        Handle disk(open_device(path, 0));
        if (!disk.valid()){
            continue;
        }
        STORAGE_PROPERTY_QUERY query{};
        query.PropertyId = StorageDeviceProperty;
        query.QueryType = PropertyStandardQuery;
        std::vector<char> buffer(1024);
        DWORD got = 0;
        if (!DeviceIoControl(disk.get(), IOCTL_STORAGE_QUERY_PROPERTY, &query, sizeof(query), buffer.data(), (DWORD)buffer.size(), &got, nullptr)
            || got < sizeof(STORAGE_DEVICE_DESCRIPTOR)
        ){
            continue;
        }
        const STORAGE_DEVICE_DESCRIPTOR* device = reinterpret_cast<const STORAGE_DEVICE_DESCRIPTOR*>(buffer.data());
        //  USB, SD and MMC disks only.
        if (device->BusType != BusTypeUsb && device->BusType != BusTypeSd && device->BusType != BusTypeMmc){
            continue;
        }
        //  A reader without a card has no size: nothing to write to.
        DISK_GEOMETRY_EX geometry{};
        if (!DeviceIoControl(disk.get(), IOCTL_DISK_GET_DRIVE_GEOMETRY_EX, nullptr, 0, &geometry, sizeof(geometry), &got, nullptr)
            || geometry.DiskSize.QuadPart <= 0
        ){
            continue;
        }
        QString name = (descriptor_text(buffer, device->VendorIdOffset) + " " + descriptor_text(buffer, device->ProductIdOffset)).simplified();
        out.push_back(Disk{"\\\\.\\PhysicalDrive" + QString::number(number), name, (double)geometry.DiskSize.QuadPart / 1e9});
    }
    return out;
}


bool start_elevated(const QString& program, const QStringList& arguments, quintptr window, void*& process, QString& error){
    process = nullptr;
    QStringList quoted;
    for (const QString& argument : arguments){
        quoted << windows_argument(argument);
    }
    const std::wstring file = QDir::toNativeSeparators(program).toStdWString();
    const std::wstring parameters = quoted.join(' ').toStdWString();
    const std::wstring folder = QDir::toNativeSeparators(QFileInfo(program).absolutePath()).toStdWString();
    SHELLEXECUTEINFOW info{};
    info.cbSize = sizeof(info);
    info.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
    info.hwnd = reinterpret_cast<HWND>(window);
    info.lpVerb = L"runas";
    info.lpFile = file.c_str();
    info.lpParameters = parameters.c_str();
    info.lpDirectory = folder.c_str();
    info.nShow = SW_HIDE;
    if (!ShellExecuteExW(&info)){
        const DWORD code = GetLastError();
        error = code == ERROR_CANCELLED
            ? QString("Windows did not get permission (the question of Windows was answered with No).")
            : last_error(code);
        return false;
    }
    if (info.hProcess == nullptr){
        error = "Windows started it, but gave no way to wait for it.";
        return false;
    }
    process = info.hProcess;
    return true;
}

bool elevated_finished(void*& process, int& code){
    if (process == nullptr){
        return true;
    }
    if (WaitForSingleObject(process, 0) == WAIT_TIMEOUT){
        return false;
    }
    DWORD exit = 1;
    if (!GetExitCodeProcess(process, &exit)){
        exit = 1;
    }
    CloseHandle(process);
    process = nullptr;
    code = (int)exit;
    return true;
}

void elevated_forget(void*& process){
    if (process != nullptr){
        CloseHandle(process);
        process = nullptr;
    }
}


void eject_drive(const QString& root){
    const QString drive = QDir::toNativeSeparators(root).left(2);
    if (drive.size() != 2 || drive[1] != ':'){
        return;
    }
    //  As Explorer's "Eject" does: the volume is locked (nothing has a file open on it), taken off, and the card let go.
    const std::wstring path = L"\\\\.\\" + drive.toStdWString();
    Handle volume(open_device(path, GENERIC_READ | GENERIC_WRITE));
    if (!volume.valid()){
        volume.reset(open_device(path, GENERIC_READ));
    }
    if (!volume.valid()){
        return;
    }
    DWORD got = 0;
    bool locked = false;
    for (int attempt = 0; attempt < 10 && !locked; attempt++){
        locked = DeviceIoControl(volume.get(), FSCTL_LOCK_VOLUME, nullptr, 0, nullptr, 0, &got, nullptr) != 0;
        if (!locked){
            Sleep(300);
        }
    }
    if (!locked){
        return;
    }
    (void)DeviceIoControl(volume.get(), FSCTL_DISMOUNT_VOLUME, nullptr, 0, nullptr, 0, &got, nullptr);
    PREVENT_MEDIA_REMOVAL allow{};
    allow.PreventMediaRemoval = FALSE;
    (void)DeviceIoControl(volume.get(), IOCTL_STORAGE_MEDIA_REMOVAL, &allow, sizeof(allow), nullptr, 0, &got, nullptr);
    (void)DeviceIoControl(volume.get(), IOCTL_STORAGE_EJECT_MEDIA, nullptr, 0, nullptr, 0, &got, nullptr);
}


namespace{

//  The pseudo console of Windows 10 1809 and later (kernel32), looked up by name: the headers only have it for new versions.
typedef void* PseudoConsole;
typedef HRESULT (WINAPI* CreatePseudoConsoleFunction)(COORD, HANDLE, HANDLE, DWORD, PseudoConsole*);
typedef void (WINAPI* ClosePseudoConsoleFunction)(PseudoConsole);
const DWORD_PTR ATTRIBUTE_PARENT_PROCESS = 0x00020000;     //  PROC_THREAD_ATTRIBUTE_PARENT_PROCESS
const DWORD_PTR ATTRIBUTE_PSEUDOCONSOLE = 0x00020016;      //  PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE

//  A STARTUPINFOEX with one attribute.
class StartupWith{
public:
    StartupWith(DWORD_PTR attribute, void* value, size_t size){
        SIZE_T bytes = 0;
        InitializeProcThreadAttributeList(nullptr, 1, 0, &bytes);
        m_list.resize(bytes);
        m_info.StartupInfo.cb = sizeof(m_info);
        m_info.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(m_list.data());
        m_ok = InitializeProcThreadAttributeList(m_info.lpAttributeList, 1, 0, &bytes)
            && UpdateProcThreadAttribute(m_info.lpAttributeList, 0, attribute, value, size, nullptr, nullptr);
    }
    ~StartupWith(){
        if (m_ok){
            DeleteProcThreadAttributeList(m_info.lpAttributeList);
        }
    }
    StartupWith(const StartupWith&) = delete;
    void operator=(const StartupWith&) = delete;
    bool ok() const{ return m_ok; }
    STARTUPINFOW* info(){ return &m_info.StartupInfo; }
private:
    std::vector<char> m_list;
    STARTUPINFOEXW m_info{};
    bool m_ok = false;
};

bool write_log(const QString& log, const QString& text){
    QFile file(log);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)){
        return false;
    }
    const QByteArray bytes = text.right(16384).toUtf8();
    return file.write(bytes) == bytes.size();
}

}


int run_in_console(const QString& program, const QStringList& arguments, const QString& log, QString& error){
    //  Imager's command line writes to the console of the program that started it (AttachConsole), or to a new one of its own,
    //  which Windows 11 shows in Windows Terminal even when it is asked to hide it.  So it gets one that has no window at all:
    //  a pseudo console, with an empty Command Prompt in it (which runs nothing) that is made Imager's parent.  What that
    //  console shows comes here, and goes to `log`.
    HMODULE kernel = GetModuleHandleW(L"kernel32.dll");
    const CreatePseudoConsoleFunction create_console = kernel == nullptr ? nullptr
        : reinterpret_cast<CreatePseudoConsoleFunction>(reinterpret_cast<void*>(GetProcAddress(kernel, "CreatePseudoConsole")));
    const ClosePseudoConsoleFunction close_console = kernel == nullptr ? nullptr
        : reinterpret_cast<ClosePseudoConsoleFunction>(reinterpret_cast<void*>(GetProcAddress(kernel, "ClosePseudoConsole")));
    if (create_console == nullptr || close_console == nullptr){
        error = "This Windows has no pseudo console (Windows 10 1809 or later is needed).";
        return -1;
    }

    Handle input_read, input_write, output_read, output_write;
    if (!CreatePipe(input_read.out(), input_write.out(), nullptr, 0) || !CreatePipe(output_read.out(), output_write.out(), nullptr, 0)){
        error = "No pipe: " + last_error();
        return -1;
    }
    PseudoConsole console = nullptr;
    const HRESULT made = create_console(COORD{200, 50}, input_read.get(), output_write.get(), 0, &console);
    if (FAILED(made)){
        error = "No pseudo console: " + last_error((DWORD)made);
        return -1;
    }
    //  The console has its own copies of these.
    input_read.reset();
    output_write.reset();

    //  Everything the console sends is read at once (a full pipe would stop it).
    std::mutex lock;
    QByteArray received;
    std::thread reader([&]{
        char buffer[4096];
        DWORD got = 0;
        while (ReadFile(output_read.get(), buffer, sizeof(buffer), &got, nullptr) && got > 0){
            std::lock_guard<std::mutex> guard(lock);
            received.append(buffer, (qsizetype)got);
            if (received.size() > (1 << 20)){
                received = received.right(1 << 18);
            }
        }
    });
    auto shown = [&]{
        std::lock_guard<std::mutex> guard(lock);
        return console_text(received);
    };

    int code = -1;
    PROCESS_INFORMATION host{};
    {
        wchar_t system[MAX_PATH] = {};
        GetSystemDirectoryW(system, MAX_PATH);
        std::wstring line = L"\"" + std::wstring(system) + L"\\cmd.exe\" /d /q /k";
        StartupWith startup(ATTRIBUTE_PSEUDOCONSOLE, console, sizeof(console));
        if (!startup.ok() || !CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, EXTENDED_STARTUPINFO_PRESENT, nullptr, nullptr, startup.info(), &host)){
            error = "No console for Imager: " + last_error();
        }
    }
    if (host.hProcess != nullptr){
        //  Its prompt is the sign that it is in its console.
        for (int waited = 0; waited < 100 && !shown().contains('>'); waited++){
            Sleep(50);
        }
        QStringList quoted{windows_argument(QDir::toNativeSeparators(program))};
        for (const QString& argument : arguments){
            quoted << windows_argument(argument);
        }
        std::wstring line = quoted.join(' ').toStdWString();
        const std::wstring file = QDir::toNativeSeparators(program).toStdWString();
        HANDLE parent = host.hProcess;
        StartupWith startup(ATTRIBUTE_PARENT_PROCESS, &parent, sizeof(parent));
        PROCESS_INFORMATION child{};
        if (!startup.ok() || !CreateProcessW(file.c_str(), line.data(), nullptr, nullptr, FALSE, EXTENDED_STARTUPINFO_PRESENT, nullptr, nullptr, startup.info(), &child)){
            error = QDir::toNativeSeparators(program) + ": " + last_error();
        }else{
            CloseHandle(child.hThread);
            while (WaitForSingleObject(child.hProcess, 800) == WAIT_TIMEOUT){
                (void)write_log(log, shown());
            }
            DWORD exit = 1;
            code = GetExitCodeProcess(child.hProcess, &exit) ? (int)exit : 1;
            CloseHandle(child.hProcess);
        }
        TerminateProcess(host.hProcess, 0);
        WaitForSingleObject(host.hProcess, 5000);
        CloseHandle(host.hThread);
        CloseHandle(host.hProcess);
    }
    //  Closing the console ends the pipe, and so the reader.
    close_console(console);
    reader.join();
    QString text = shown().trimmed();
    if (!error.isEmpty()){
        text += (text.isEmpty() ? "" : "\n") + error;
    }
    (void)write_log(log, text);
    return code;
}


namespace{

//  Whether a disk is offline, and putting it online: in winioctl.h only for newer versions of Windows (and not in every SDK).
struct DiskAttributesGet{
    DWORD Version;
    DWORD Reserved1;
    DWORDLONG Attributes;
};
struct DiskAttributesSet{
    DWORD Version;
    BOOLEAN Persist;
    BYTE Reserved1[3];
    DWORDLONG Attributes;
    DWORDLONG AttributesMask;
    DWORD Reserved2[4];
};
const DWORD DISK_GET_ATTRIBUTES = CTL_CODE(IOCTL_DISK_BASE, 0x003c, METHOD_BUFFERED, FILE_ANY_ACCESS);
const DWORD DISK_SET_ATTRIBUTES = CTL_CODE(IOCTL_DISK_BASE, 0x003d, METHOD_BUFFERED, FILE_READ_ACCESS | FILE_WRITE_ACCESS);
const DWORDLONG DISK_OFFLINE = 0x0000000000000001;

//  After Imager: the boot partition (the first) of disk `number` gets a drive letter when it has none, and the Linux partition
//  loses its letter (Windows cannot read it and would offer to format it).  AIPlaysAll then writes its settings to the first.
void give_boot_partition_a_letter(DWORD number){
    const std::wstring path = L"\\\\.\\PhysicalDrive" + std::to_wstring(number);
    {
        Handle disk(open_device(path, GENERIC_READ | GENERIC_WRITE));
        if (disk.valid()){
            DWORD got = 0;
            //  Windows reads the new partitions, and a disk that it put offline comes back.
            (void)DeviceIoControl(disk.get(), IOCTL_DISK_UPDATE_PROPERTIES, nullptr, 0, nullptr, 0, &got, nullptr);
            DiskAttributesGet attributes{};
            if (DeviceIoControl(disk.get(), DISK_GET_ATTRIBUTES, nullptr, 0, &attributes, sizeof(attributes), &got, nullptr)
                && (attributes.Attributes & DISK_OFFLINE) != 0
            ){
                DiskAttributesSet online{};
                online.Version = sizeof(online);
                online.AttributesMask = DISK_OFFLINE;
                online.Attributes = 0;
                (void)DeviceIoControl(disk.get(), DISK_SET_ATTRIBUTES, &online, sizeof(online), nullptr, 0, &got, nullptr);
            }
        }
    }
    for (int attempt = 0; attempt < 15; attempt++){
        bool first_found = false;
        wchar_t name[MAX_PATH] = {};
        HANDLE search = FindFirstVolumeW(name, MAX_PATH);
        if (search != INVALID_HANDLE_VALUE){
            do{
                //  \\?\Volume{...}\ : without the last backslash it can be opened.
                std::wstring volume = name;
                if (!volume.empty() && volume.back() == L'\\'){
                    volume.pop_back();
                }
                Handle handle(open_device(volume, 0));
                STORAGE_DEVICE_NUMBER where{};
                DWORD got = 0;
                if (!handle.valid()
                    || !DeviceIoControl(handle.get(), IOCTL_STORAGE_GET_DEVICE_NUMBER, nullptr, 0, &where, sizeof(where), &got, nullptr)
                    || where.DeviceType != FILE_DEVICE_DISK || where.DeviceNumber != number
                ){
                    continue;
                }
                wchar_t paths[1024] = {};
                DWORD length = 0;
                std::vector<std::wstring> letters;
                if (GetVolumePathNamesForVolumeNameW(name, paths, 1024, &length)){
                    for (const wchar_t* p = paths; *p != 0; p += wcslen(p) + 1){
                        if (wcslen(p) == 3 && p[1] == L':'){
                            letters.push_back(p);
                        }
                    }
                }
                if (where.PartitionNumber != 1){
                    for (const std::wstring& letter : letters){
                        (void)DeleteVolumeMountPointW(letter.c_str());
                    }
                    continue;
                }
                first_found = true;
                if (!letters.empty()){
                    continue;
                }
                const DWORD used = GetLogicalDrives();
                for (wchar_t letter = L'D'; letter <= L'Z'; letter++){
                    if ((used & (1u << (letter - L'A'))) != 0){
                        continue;
                    }
                    const std::wstring point = std::wstring(1, letter) + L":\\";
                    if (SetVolumeMountPointW(point.c_str(), name)){
                        break;
                    }
                }
            }while (FindNextVolumeW(search, name, MAX_PATH));
            FindVolumeClose(search);
        }
        if (first_found){
            return;
        }
        Sleep(2000);
    }
}

std::vector<QString> wide_arguments(){
    std::vector<QString> out;
    int count = 0;
    wchar_t** list = CommandLineToArgvW(GetCommandLineW(), &count);
    if (list == nullptr){
        return out;
    }
    for (int c = 0; c < count; c++){
        out.push_back(QString::fromWCharArray(list[c]));
    }
    LocalFree(list);
    return out;
}

}


bool is_card_helper(int argc, char* argv[]){
    return argc >= 2 && (strcmp(argv[1], IMAGER_HELPER_OPTION) == 0 || strcmp(argv[1], FAKE_IMAGER_OPTION) == 0);
}

int run_card_helper(){
    //  The arguments as Windows has them (a folder with an accent in its name stays whole).
    const std::vector<QString> arguments = wide_arguments();
    if (arguments.size() >= 2 && arguments[1] == FAKE_IMAGER_OPTION){
        //  For the check (run_checks): writes to a console as Imager does, and ends with 3.
        if (AttachConsole(ATTACH_PARENT_PROCESS) || AllocConsole()){
            FILE* stream = nullptr;
            if (freopen_s(&stream, "CONOUT$", "w", stdout) == 0 && stream != nullptr){
                printf("Downloading: [==>      ] 12 %%\r");
                printf("Writing: [====>    ] 45 %%\r");
                printf("Verifying: [========>] 99 %%\n");
                printf("aiplaysall-fake-imager-done\n");
                fflush(stdout);
            }
        }
        return 3;
    }
    //  --pi-card-imager <rpi-imager.exe> <image> <\\.\PhysicalDriveN> <log>, with the rights of an administrator.
    if (arguments.size() < 6){
        return 2;
    }
    const QString imager = arguments[2];
    const QString image = arguments[3];
    const QString device = arguments[4];
    const QString log = arguments[5];
    QString error;
    const int code = run_in_console(imager, {"--cli", "--disable-eject", image, device}, log, error);
    if (code == 0){
        static const QRegularExpression NUMBER("PhysicalDrive(\\d+)$");
        const QRegularExpressionMatch match = NUMBER.match(device);
        if (match.hasMatch()){
            give_boot_partition_a_letter((DWORD)match.captured(1).toUInt());
        }
    }
    return code < 0 ? 1 : code;
}

#endif


}
}
}

/*  AIPlaysAll Pi Card (an SD card for the Raspberry Pi of a phone: Raspberry Pi OS, and the agent installs itself)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The window "Prepare an SD card" of the page of the Raspberry Pi in the setup: the name of the Pi, its user and password, the
 *  Wi-Fi, and the SD card.  "Run":
 *
 *  1. asks once more, with the name and size of the card, before anything is erased (only removable drives are offered: USB, SD and
 *     MMC, never the drive Windows starts from);
 *  2. writes Raspberry Pi OS Lite (64-bit) to it with Raspberry Pi Imager (its command line, "rpi-imager --cli"; Windows asks for the
 *     rights of an administrator).  An Imager that is not on the computer is downloaded and installed silently first (imager_latest.exe
 *     of raspberrypi.com, "/S");
 *  3. puts on the boot partition (the drive with cmdline.txt and config.txt, "bootfs"):
 *     - user-data: the cloud-init file that Raspberry Pi OS 13 (Trixie) reads at its first start, with the name of the Pi and the user
 *       (no password in it), and one command: aiplaysall/firstboot.sh;
 *     - aiplaysall/settings: the password, the Wi-Fi and the token of the agent, one per line.  firstboot.sh reads it and removes it;
 *     - aiplaysall/firstboot.sh: sets the password, the Wi-Fi and SSH, waits for the network, clones AIPlaysAll and runs
 *       Mobile/agent/install-agent.sh as the user, with the token that AIPlaysAll made or already had (so the connection that was
 *       set up keeps working).  What it says is written to aiplaysall/install.log on the card;
 *  4. fills in "<name>.local" and the token on the page.
 *
 *  "By hand" at the top of the window shows the same setup as commands to run on the Pi over SSH, one by one with a button that
 *  copies each (manual_steps), after Raspberry Pi Imager has written the card; "The Pi is set up" then fills in the address and token.
 *
 *  The Claude API key of AIPlaysAll goes on the card only when it is ticked (one can be typed there when AIPlaysAll has none, and is then
 *  kept in AIPlaysAll too): the first start puts it in ~/.config/gamebot/anthropic_api_key for the chat with Claude of the bot.
 *
 *  Experimental: not tried on a real Raspberry Pi or SD card yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PiCard_H
#define PokemonAutomation_AIPlaysAll_PiCard_H

#include <functional>
#include <vector>
#include <QByteArray>
#include <QString>
#include <QStringList>

class QWidget;

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PiCard{


struct Settings{
    QString hostname = "aiplaysall";
    QString user = "aiplaysall";
    QString password;
    QString wifi_name;          //  empty: a network cable
    QString wifi_password;
    QString country = "NL";     //  of the Wi-Fi (two letters)
    QString token;              //  of the agent (at least 16 characters)
    QString claude_key;         //  the Claude API key of AIPlaysAll for the bot on the Pi (empty: none is put on the card)
};

//  What is wrong with the settings, in English (empty: nothing).
QString problem(const Settings& settings);

//  The files of the boot partition.
QString user_data(const Settings& settings);
QString settings_file(const Settings& settings);
//  `commit`: the commit the Pi downloads (40 hex digits; empty: the newest main). By default the one this build was made from.
QString firstboot_script(const QString& commit);
QString firstboot_script();

//  A new token for the agent (32 hex digits, as the agent makes them).
QString new_token();

//  The roots of the mounted drives that are the boot partition of a Raspberry Pi (cmdline.txt and config.txt there).
QStringList find_boot_partitions();
//  Writes the files to the boot partition at `root`.  False and `error` when a file could not be written.
bool write_boot_partition(const QString& root, const Settings& settings, QString& error);

//  A drive that can be erased: only removable ones.
struct Disk{
    QString device;             //  \\.\PhysicalDrive2, /dev/sdb
    QString name;               //  as the system names it
    double gigabytes = 0;
};
std::vector<Disk> removable_disks(QString* error = nullptr);
//  Raspberry Pi Imager on this computer: the one the person picked, its folders, the list of installed programs of Windows, PATH (empty: none).
QString imager_path();

//  Windows, in C++ (AIPlaysAll_PiCardWindows.cpp; PowerShell before).
//  AIPlaysAll.exe <IMAGER_HELPER_OPTION> <rpi-imager.exe> <image> <\\.\PhysicalDriveN> <log>: the helper that the card's page
//  starts with the rights of an administrator (Windows asks).  It runs Imager's command line in a console without a window,
//  writes what that console shows to `log` every second, and ends with Imager's exit code; after a good write the boot
//  partition gets a drive letter.  <FAKE_IMAGER_OPTION>: writes to its console as Imager does and ends with 3 (run_checks).
extern const char* const IMAGER_HELPER_OPTION;
extern const char* const FAKE_IMAGER_OPTION;
bool is_card_helper(int argc, char* argv[]);
int run_card_helper();
//  One argument of a Windows command line, quoted as CommandLineToArgvW reads it back.
QString windows_argument(const QString& text);
//  What a pseudo console sent, without its VT sequences: a move of the cursor starts a new line.
QString console_text(const QByteArray& bytes);
#ifdef _WIN32
//  The USB, SD and MMC disks with a card in them, never the disk of Windows (no rights of an administrator needed).
std::vector<Disk> windows_removable_disks(QString* error);
//  Starts `program` with the rights of an administrator (Windows asks, over `window`), without a window.  `process` is then
//  waited for with elevated_finished (true and its exit code when it has ended).
bool start_elevated(const QString& program, const QStringList& arguments, quintptr window, void*& process, QString& error);
bool elevated_finished(void*& process, int& code);
void elevated_forget(void*& process);
//  Ejects the drive at `root` (E:\), as Explorer's "Eject" does.
void eject_drive(const QString& root);
//  Runs `program` in a console without a window and writes what it shows to `log`: its exit code (-1 and `error`: not started).
int run_in_console(const QString& program, const QStringList& arguments, const QString& log, QString& error);
#endif

//  The Claude API key of Claude's panel (empty: none is set, or it cannot be read here).
QString claude_key();
//  A key is saved, but cannot be read here (another Windows account or computer).
bool claude_key_unreadable();
//  Keeps a key in AIPlaysAll, as its Claude panel does.  False and `error` when it could not be written.
bool save_claude_key(const QString& key, QString& error);

//  What Raspberry Pi Imager's command line says of itself, read from what it wrote last ("Writing: [====>   ] 45 %"): the step
//  ("download", "write", "verify" or empty) and the percent of it.  False when no percent is in it.
bool imager_progress(const QString& output, QString& step, int& percent);
//  "about 3 min left", from the percent and how long the step has taken (empty: too early to say).
QString time_left(int percent, double seconds);

//  The Pi set up by hand, without a card that AIPlaysAll writes: the steps in order, in English (the page translates them; %1 is
//  the name of the Pi, %2 the user), each with the command to run, if it has one (empty: a step without a command).
struct ManualStep{
    QString text;
    QString command;
};
std::vector<ManualStep> manual_steps(const QString& hostname, const QString& user, const QString& token);

//  The fields, the drive and Run, as a widget for a page of the setup.  `token`: the token of the agent that is filled in already
//  (empty: a new one is made).  `done` is called with the address and the token when the card is ready.
QWidget* make_panel(QWidget* parent, const QString& token, const std::function<void(const QString& host, const QString& token)>& done);
//  A card is being written (or the download, or the wait for the card): the page must not be left.
bool panel_busy(const QWidget* panel);
//  The panel shows the steps by hand (the choice "By hand" at its top), not the card.
bool panel_manual(const QWidget* panel);

//  The check of the files (no drive is touched): the lines of what went wrong; the number of them is returned.
int run_checks(QStringList& report);


}
}
}
#endif

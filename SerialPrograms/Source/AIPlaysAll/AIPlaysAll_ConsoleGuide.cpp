/*  AIPlaysAll Console Guide
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Every text here goes through tr_ui, one sentence or one item of a list at
 *  a time, without tags: the tags are put around it here. A text that is
 *  added must be added to every language (Resources/lang): the language
 *  test checks that each of them has every text of the guide.
 *
 */

#include <algorithm>
#include <vector>
#include <QHBoxLayout>
#include <QIcon>
#include <QPainter>
#include <QPixmap>
#include <QListWidget>
#include <QPushButton>
#include <QTextBrowser>
#include <QVBoxLayout>
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/ColoredText.h"
#include "CommonFramework/Logging/Logger.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_Theme.h"
#include "AIPlaysAll_ConsoleGuide.h"
#include "ClaudePlays/ClaudePlays_Consoles.h"
#include "ClaudePlays/ClaudePlays_Games.h"
#include "ClaudePlays/ClaudePlays_KnownGames.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{


enum class Status{
    SUPPORTED,      //  Pokemon Automation's own way, used by many
    EXPERIMENTAL,   //  written for it, not tried on the console yet
    COMING,         //  not in the setup yet
};

enum class Speed{
    FASTEST,
    FAST,
    SLOWER,
    SLOW,
    UNKNOWN,
};

//  A line of the picture of the connection: the parts, with what joins them
//  in between ("Computer", "USB", "ESP32-S3", "USB", "PlayStation 3").
using Chain = std::vector<const char*>;

struct Guide{
    const char* code;
    const char* name;
    Status status;
    Speed speed;
    //  For the page that compares them.
    const char* board;
    const char* video;
    //  One or two sentences: how it works.
    const char* summary;
    std::vector<const char*> need;
    std::vector<Chain> chains;
    std::vector<const char*> steps;
    const char* speed_note;
    std::vector<const char*> games;
    std::vector<const char*> limits;
    std::vector<const char*> trouble;
};


//  Texts that several consoles share.
const char* const NEED_CAPTURE = "A capture card with an HDMI input (for example an Elgato HD60 X or a cheap USB 3 one), and an HDMI cable.";
const char* const NEED_ESP32S3 = "An ESP32-S3 board with two USB ports (one labeled COM or UART, one labeled USB or OTG), and two USB cables that carry data.";
const char* const NEED_PICO_OGX = "A Raspberry Pi Pico with a USB port for a controller, and the OGX-Mini firmware (free, MIT license).";
const char* const NEED_COMPUTER = "A Windows computer with AIPlaysAll.";

const char* const STEP_FLASH = "In the setup, pick the console and the board: the program flashes the firmware onto the board for you.";
const char* const STEP_PORTS = "In the program, pick Serial: PABotBase2 as the controller, the board as the serial port and the type the setup names.";
const char* const STEP_VIDEO = "Pick the capture card as the video and check the picture and the sound.";
const char* const STEP_TEST = "Click the video and press the arrow keys: the menu of the console should move.";
const char* const STEP_OGX = "Copy the Pi Pico file of OGX-Mini onto the Pico (hold Bootsel while plugging it in).";

const char* const TROUBLE_PORT = "The board is not listed as a port: try another USB cable (some only charge), another USB port, and install the CP210x or CH340 driver from the setup.";
const char* const TROUBLE_SOLDER = "A Pico on a USB-to-serial adapter does not answer, although its firmware is right: solder its pins. Pins that are only pushed through the holes make no good contact. Then check the wires: GP4 to RXD, GP5 to TXD and GND to GND. VCC stays loose.";
const char* const TROUBLE_WRONG_PORT = "Nothing happens with the ESP32-S3: the two ports are not interchangeable. COM or UART goes to the computer, USB or OTG to the console or the Pico.";
//  For the two Switches: what beginners got stuck on most in the help channel of
//  NX Macro Controller, a program like this one (2023 to 2026), and what the pages
//  of Pokemon Automation (pairing, wired controllers) and of Nintendo (changed
//  buttons, Bluetooth headphones) say. Not tried on a console here.
const char* const TROUBLE_PAIR = "Wireless, and no controller shows up: open Controllers, then Change Grip/Order on the console, and wait. The board forgets its pairing when it loses power, so it needs this again each time it was unplugged. Still nothing: hold Shift and click Reset Ctrl in the program.";
const char* const TROUBLE_PLAYER_1 = "The buttons work on the HOME menu but not in the game: another controller is probably player 1. Take the Joy-Cons off the console, turn off the other controllers, and press a button again.";
const char* const TROUBLE_PRESS_FIRST = "Wired (ESP32-S3), and no controller shows up: the Switch may show it only once a button is pressed. Click the video, keep pressing Enter, and meanwhile pull the board's USB cable out of the dock and plug it in again, or into another port of the dock. Still nothing: turn the console fully off and on again. A Switch sometimes refuses every wired controller until then.";
const char* const TROUBLE_REMAP = "Every program presses the wrong buttons: the console may keep changed buttons for this controller (a wrench at the bottom left of its screen shows that). Reset them under Change Button Mapping in System Settings: on the Switch in Controllers and Sensors, on the Switch 2 in Accessibility.";
const char* const TROUBLE_DOCK = "A dock of another brand still charges but gives no picture: system version 21.0.0 of the Switch 2 (November 2025) did that to some of them. Install the update of the dock's maker, or use Nintendo's own dock.";
const char* const TROUBLE_RESET = "The controller does not come up after flashing: press EN or RESET on the board, then Reset Ctrl in the program.";
const char* const TROUBLE_BLACK = "The video stays black: check the HDMI cable and the input of the capture card, and close other programs that use the capture card (OBS, Discord, the Camera app).";
const char* const TROUBLE_TYPE = "The console does not react: check the type. Consoles other than the Switch need NS1: Wired Controller, not NS1: Wired Pro Controller.";
const char* const TROUBLE_OGX_MODE = "The Pico is in the wrong mode: plug any USB controller into it and hold the button combination of the mode again for 3 seconds.";

const char* const LIMIT_UNTESTED = "Not tried on this console yet: please tell us how it goes, so the steps can be made right.";
const char* const LIMIT_NEAR = "Keep a wireless board within 1 m (3 ft) of the console, and away from USB 3 cables, the capture card and a Wi-Fi router: those can disturb Bluetooth. If the controller keeps dropping out, use the wired ESP32-S3.";
const char* const LIMIT_HEADPHONES = "With Bluetooth headphones connected, the console takes only two wireless controllers, and a pair of Joy-Cons counts as two. A wireless board that comes on top of those cannot connect: disconnect the headphones, or use the wired ESP32-S3.";
const char* const LIMIT_POSITION = "The board sends the buttons of a Switch pad. The console reads them by position: B is the lowest face button (CROSS on a PlayStation, A on an Xbox), A the right one.";

const char* const GAMES_CLAUDE_PLAYS = "AI Plays plays any game on the screen: it looks at the video and presses the buttons of this console.";
const char* const GAMES_MACRO = "Macro: record what you press on the keyboard or a controller, and play it back as often and as fast as you want.";


//  The five consoles of a BlueRetro adapter: the same page, with the name of
//  the console. The GameCube has a few words more.
Guide blueretro_guide(const char* code, const char* name){
    Guide guide{
        code, name, Status::EXPERIMENTAL, Speed::FAST,
        "Pico W, Pico 2 W or ESP32, and BlueRetro", "Capture card (through an upscaler)",
        "A wireless board plays a Pro Controller over Bluetooth to a BlueRetro adapter in the controller port. BlueRetro plays the pad of the console itself.",
        {
            NEED_COMPUTER,
            "A wireless board: a Raspberry Pi Pico W or Pico 2 W, or an ESP32. The ESP32-S3 has no Bluetooth for a pad.",
            "A BlueRetro adapter for your console: ready-made, or a second ESP32 (not an S3) with the BlueRetro firmware.",
            "An upscaler or converter to HDMI (these consoles have analog video, the Dreamcast VGA), and a capture card.",
        },
        {
            {"Computer", "USB", "Pico W or ESP32", "Bluetooth", "BlueRetro", "Controller port", "Console"},
            {"Console", "Analog video", "Upscaler", "HDMI", "Capture card", "USB", "Computer"},
        },
        {
            "Flash BlueRetro with its web installer, the build for your console, and plug it into the first controller port.",
            STEP_FLASH,
            STEP_PORTS,
            "Turn on the console: BlueRetro looks for the pad by itself. Wait until its light stays on.",
            STEP_TEST,
        },
        "Bluetooth to the adapter, then wired to the console: quick, but a little slower than wired all the way. A cheap converter can add delay to the picture; a good upscaler adds almost none.",
        {
            GAMES_CLAUDE_PLAYS,
            GAMES_MACRO,
        },
        {
            LIMIT_UNTESTED,
            "BlueRetro maps the buttons by position.",
            "BlueRetro is no longer updated (archived in December 2025). Whether it pairs with this board is not known yet: try one console first.",
        },
        {
            "BlueRetro does not pair: start the board first, then turn on the console; keep them within 1 m (3 ft) of each other.",
            TROUBLE_PORT,
            TROUBLE_BLACK,
        },
    };
    if (QLatin1String(code) == QLatin1String("gamecube")){
        guide.games.insert(guide.games.begin(), "Pokémon XD and Pokémon Colosseum, with programs of their own, and the shiny Jirachi under Pokémon Ruby, Sapphire, and Emerald.");
        guide.limits.push_back("On the GameCube, the digital click of L and R needs the web settings of BlueRetro.");
        guide.limits.push_back("Shiny Jirachi and Celebi (GameCube) also need a bonus disc, a link cable and a Game Boy Advance: the page of each program lists what exactly.");
    }
    return guide;
}

const std::vector<Guide>& guides(){
    static const std::vector<Guide> GUIDES{
        {
            "switch", "Nintendo Switch", Status::SUPPORTED, Speed::FASTEST,
            "Pico W, Pico 2 W, ESP32 or ESP32-S3", "Capture card (HDMI from the dock)",
            "The board plays a Pro Controller: wireless over Bluetooth (Pico W, Pico 2 W, ESP32), or wired in the dock (ESP32-S3). The picture comes from the dock through a capture card.",
            {
                NEED_COMPUTER,
                "A Switch with a dock. The Switch Lite has no picture for the TV, so it cannot be used.",
                "One board: a Raspberry Pi Pico W or Pico 2 W, an ESP32, or an ESP32-S3 (wired, the most reliable).",
                NEED_CAPTURE,
                "A USB cable that carries data for the board.",
            },
            {
                {"Computer", "USB", "Board", "Bluetooth or USB", "Switch"},
                {"Switch dock", "HDMI", "Capture card", "USB", "Computer"},
            },
            {
                STEP_FLASH,
                "Wireless boards: open Controllers, then Change Grip/Order on the Switch, and wait until the controller shows up.",
                "ESP32-S3: turn on Pro Controller Wired Communication in the settings of the Switch.",
                STEP_PORTS,
                STEP_VIDEO,
            },
            "Wired (ESP32-S3) is the steadiest: no radio in between. Bluetooth varies by a few milliseconds more and can drop out when other wireless devices are near. Which of the two reacts sooner was not measured yet.",
            {
                "The programs of Pokemon Automation for the Pokemon games (Sword and Shield, Scarlet and Violet, Legends, Let's Go, Home and more).",
                GAMES_CLAUDE_PLAYS,
                "Macro, in the list Other Games: record what you press and play it back.",
            },
            {
                LIMIT_NEAR,
                "Only one wireless controller can pair at a time through the Grip menu.",
                LIMIT_HEADPHONES,
            },
            {
                TROUBLE_PAIR,
                TROUBLE_PORT,
                TROUBLE_SOLDER,
                TROUBLE_WRONG_PORT,
                TROUBLE_PRESS_FIRST,
                TROUBLE_RESET,
                TROUBLE_PLAYER_1,
                TROUBLE_BLACK,
                TROUBLE_REMAP,
            },
        },
        {
            "switch2", "Nintendo Switch 2", Status::SUPPORTED, Speed::FASTEST,
            "Pico W, Pico 2 W, ESP32 or ESP32-S3", "Capture card (HDMI from the dock)",
            "The same as the first Switch: the Switch 2 takes the Pro Controller of the Switch. The picture comes from its dock through a capture card.",
            {
                NEED_COMPUTER,
                "A Switch 2 with its dock.",
                "One board: a Raspberry Pi Pico W or Pico 2 W, an ESP32, or an ESP32-S3 (wired, the most reliable).",
                NEED_CAPTURE,
            },
            {
                {"Computer", "USB", "Board", "Bluetooth or USB", "Switch 2"},
                {"Switch 2 dock", "HDMI", "Capture card", "USB", "Computer"},
            },
            {
                STEP_FLASH,
                "Wireless boards: open the controller settings of the Switch 2 and pair a new controller.",
                "ESP32-S3: turn on Pro Controller Wired Communication in the settings of the Switch 2.",
                STEP_PORTS,
                "Set the TV output of the Switch 2 to 1080p, so a capture card that takes 1080p gets a picture.",
                STEP_VIDEO,
            },
            "Wired (ESP32-S3) is the steadiest: no radio in between. Bluetooth varies by a few milliseconds more and can drop out when other wireless devices are near. Which of the two reacts sooner was not measured yet.",
            {
                "The programs of Pokemon Automation, for the Switch games that run on the Switch 2 and for its own games where they say so.",
                GAMES_CLAUDE_PLAYS,
            },
            {
                "NS2: Wired Controller plays a Switch 2 controller, with the buttons GL, GR and C but without motion controls. A game that does not need those buttons works with the NS1 types too. For motion controls, pick NS1: Wired Pro Controller.",
                "A capture card that only takes 1080p gets no picture from 4K: lower the TV output.",
                LIMIT_NEAR,
                LIMIT_HEADPHONES,
            },
            {
                TROUBLE_PAIR,
                TROUBLE_PORT,
                TROUBLE_SOLDER,
                TROUBLE_WRONG_PORT,
                TROUBLE_PRESS_FIRST,
                TROUBLE_RESET,
                TROUBLE_PLAYER_1,
                TROUBLE_BLACK,
                TROUBLE_DOCK,
                TROUBLE_REMAP,
            },
        },
        {
            "mobile", "Android phone", Status::EXPERIMENTAL, Speed::SLOWER,
            "No board (USB on the computer)", "The phone sends its screen over USB",
            "The phone is plugged straight into the computer over USB. AIPlaysAll sees its screen and taps it itself, with adb and scrcpy's server. There is no board, no capture card and no Raspberry Pi.",
            {
                NEED_COMPUTER,
                "An Android phone with USB debugging turned on, and a USB cable that carries data.",
                "For Pokemon GO: Tesseract on the computer (the installer of UB Mannheim).",
            },
            {
                {"Computer", "USB (ADB)", "Phone"},
            },
            {
                "Turn on the Developer options: in Settings > About phone > Software information, tap Build number seven times.",
                "In Settings > Developer options, turn on USB debugging.",
                "Plug the phone into this computer with a USB cable that carries data. Does the phone ask what the USB connection is for? Pick 'Transferring files'.",
                "Unlock the phone: it asks 'Allow USB debugging?'. Tick 'Always allow from this computer' and tap Allow.",
                "In the setup, pick Android phone and press Test the connection: the screen of the phone should appear.",
            },
            "Slower than a board: every tap goes through the phone's own input, and the picture comes as video over USB. Fine for Pokemon GO, not for games where a fraction of a second counts.",
            {
                "Pokemon GO: Auto play (spinning, catching, gifts, Team GO Rocket, the GO Pass and GO Battle League, each one to choose; every Pokemon GO app of the phone one after the other, from a start time and for at most the minutes you give), and more.",
            },
            {
                "Not tried with a real phone yet.",
                "An iPhone does not work this way; it has its own page.",
            },
            {
                "Plug the phone into this computer with a USB cable that carries data (not a charging-only cable).",
                "Unplug the other phones and tablets, and close Android emulators.",
                "Still not found on Windows? Install the USB driver of the phone's maker (for a Samsung: the Samsung Android USB Driver), then plug the phone in again.",
            },
        },
        {
            "ps3", "PlayStation 3", Status::EXPERIMENTAL, Speed::FASTEST,
            "ESP32-S3", "Capture card (component, or HDMI without HDCP)",
            "The ESP32-S3 plays a plain USB gamepad (a HORIPAD), which the PlayStation 3 takes in any USB port.",
            {
                NEED_COMPUTER,
                NEED_ESP32S3,
                "A capture card. The PlayStation 3 always puts HDCP on its HDMI, so use component cables with a converter, or an HDMI splitter that removes HDCP.",
            },
            {
                {"Computer", "USB (COM)", "ESP32-S3", "USB (OTG)", "PlayStation 3"},
                {"PlayStation 3", "Component or HDMI", "Converter or splitter", "HDMI", "Capture card", "USB", "Computer"},
            },
            {
                "Plug the port COM or UART into the computer and the port USB or OTG into the PlayStation 3.",
                STEP_FLASH,
                STEP_PORTS,
                STEP_VIDEO,
                STEP_TEST,
            },
            "Direct USB to the console: as quick as a board gets.",
            {
                "The list PlayStation 3 of AI Plays.",
                GAMES_CLAUDE_PLAYS,
                GAMES_MACRO,
            },
            {
                LIMIT_UNTESTED,
                LIMIT_POSITION,
                "A gamepad of this kind has no PS button: the PlayStation 3 has to be turned on by hand.",
            },
            {
                "The video is black over HDMI: that is the HDCP of the PlayStation 3. Use component cables or a splitter that removes it.",
                TROUBLE_WRONG_PORT,
                TROUBLE_TYPE,
                TROUBLE_PORT,
            },
        },
        {
            "xbox", "Original Xbox", Status::EXPERIMENTAL, Speed::FAST,
            "ESP32-S3 and a Pico with OGX-Mini", "Capture card (through an HDMI converter)",
            "The ESP32-S3 plays a Switch pad into a Raspberry Pi Pico with OGX-Mini, which plays an original Xbox controller to the console.",
            {
                NEED_COMPUTER,
                NEED_ESP32S3,
                NEED_PICO_OGX,
                "An Xbox-to-USB adapter cable for the controller port.",
                "A converter from composite or component to HDMI (the Xbox has no HDMI), and a capture card.",
            },
            {
                {"Computer", "USB (COM)", "ESP32-S3", "USB (OTG)", "Pico with OGX-Mini", "Adapter cable", "Xbox"},
                {"Xbox", "Composite or component", "HDMI converter", "HDMI", "Capture card", "USB", "Computer"},
            },
            {
                STEP_FLASH,
                STEP_OGX,
                "Plug the port USB or OTG of the ESP32-S3 into the Pico, and the Pico into the Xbox with the adapter cable.",
                STEP_PORTS,
                STEP_TEST,
            },
            "The Pico adds one short step in between; that is hardly noticeable.",
            {
                "The list Original Xbox of AI Plays.",
                GAMES_CLAUDE_PLAYS,
                GAMES_MACRO,
            },
            {
                LIMIT_UNTESTED,
                LIMIT_POSITION,
            },
            {
                TROUBLE_WRONG_PORT,
                TROUBLE_TYPE,
                "The Xbox does not see the Pico: check the adapter cable and that the Pico has the OGX-Mini file for the Pi Pico.",
                TROUBLE_BLACK,
            },
        },
        blueretro_guide("ps1", "PlayStation"),
        blueretro_guide("ps2", "PlayStation 2"),
        blueretro_guide("gamecube", "Nintendo GameCube"),
        blueretro_guide("n64", "Nintendo 64"),
        blueretro_guide("dreamcast", "Dreamcast"),
        {
            "xbox360", "Xbox 360", Status::EXPERIMENTAL, Speed::FAST,
            "ESP32-S3 and a Pico with OGX-Mini-2026", "Capture card (HDMI)",
            "As the original Xbox: the ESP32-S3 goes into a Pico with OGX-Mini-2026, here in its Xbox 360 mode. That version answers the check of the Xbox 360, so the console needs no modification.",
            {
                NEED_COMPUTER,
                NEED_ESP32S3,
                "A Raspberry Pi Pico with a USB port for a controller, and OGX-Mini-2026 (its Multi file, free).",
                "An Xbox 360.",
                NEED_CAPTURE,
            },
            {
                {"Computer", "USB (COM)", "ESP32-S3", "USB (OTG)", "Pico with OGX-Mini-2026", "USB", "Xbox 360"},
                {"Xbox 360", "HDMI", "Capture card", "USB", "Computer"},
            },
            {
                STEP_FLASH,
                "Copy the Multi file of OGX-Mini-2026 onto the Pico (hold Bootsel while plugging it in).",
                "Put the Pico in its Xbox 360 mode once: plug any USB controller into it and hold START and UP for 3 seconds.",
                "Plug the ESP32-S3 into the Pico and the Pico into the Xbox 360.",
                STEP_PORTS,
                STEP_TEST,
            },
            "The Pico adds one short step in between; that is hardly noticeable.",
            {
                "The list Xbox 360 of AI Plays.",
                GAMES_CLAUDE_PLAYS,
                GAMES_MACRO,
            },
            {
                LIMIT_UNTESTED,
                "With the older OGX-Mini, only an Xbox 360 with UsbdSecPatch (a modified console) takes it. That OGX-Mini-2026 works on an unmodified one is what its makers say; it is not confirmed here.",
                LIMIT_POSITION,
            },
            {
                TROUBLE_OGX_MODE,
                TROUBLE_WRONG_PORT,
                TROUBLE_TYPE,
            },
        },
        {
            "psremote", "PS4 and PS5", Status::EXPERIMENTAL, Speed::SLOW,
            "ESP32-S3", "A window on this computer (the stream)",
            "The console streams to the computer with Remote Play (chiaki-ng). The ESP32-S3 is a USB gamepad of the computer, which chiaki-ng passes on. AIPlaysAll takes its picture straight from the window of the stream.",
            {
                NEED_COMPUTER,
                NEED_ESP32S3,
                "chiaki-ng (free) on the computer, and a PlayStation account to register the console.",
                "A good home network; a cable for the console and the computer is best.",
            },
            {
                {"Computer", "USB (COM)", "ESP32-S3", "USB (OTG)", "Same computer", "chiaki-ng", "PS4 or PS5"},
                {"PS4 or PS5", "Network", "chiaki-ng", "Its window", "AIPlaysAll"},
            },
            {
                "Plug both ports of the ESP32-S3 into the computer.",
                STEP_FLASH,
                "Turn on Remote Play on the console, register it in chiaki-ng and start the stream.",
                "In the program, pick \"A window on this computer\" under Video Input, then the window of chiaki-ng. It may be behind other windows, but not minimized.",
                STEP_PORTS,
                STEP_TEST,
            },
            "The slowest way: the stream adds delay, often 50 to 100 ms or more, and it changes with the network. Use a cable, 720p and 60 frames per second in chiaki-ng for the least delay.",
            {
                "The list PS4 and PS5 Remote Play of AI Plays.",
                GAMES_CLAUDE_PLAYS,
                GAMES_MACRO,
            },
            {
                LIMIT_UNTESTED,
                "Games that need quick reactions will feel the delay of the stream.",
                LIMIT_POSITION,
            },
            {
                "chiaki-ng does not see the pad: open its settings, look for the gamepad, and start the stream after the board is plugged in.",
                "There is no picture: the window of chiaki-ng must be open, not minimized, and picked under Video Input.",
                TROUBLE_TYPE,
            },
        },
        {
            "xboxremote", "Xbox One and Series", Status::EXPERIMENTAL, Speed::SLOW,
            "ESP32-S3 and a Pico with OGX-Mini", "A window on this computer (the stream)",
            "The Xbox streams to a browser (xbox.com/remoteplay). It takes only controllers it knows, so the ESP32-S3 goes through a Pico with OGX-Mini, which Windows sees as an Xbox 360 controller.",
            {
                NEED_COMPUTER,
                NEED_ESP32S3,
                NEED_PICO_OGX,
                "Edge or Chrome, and the Microsoft account of the Xbox.",
            },
            {
                {"Computer", "USB (COM)", "ESP32-S3", "USB (OTG)", "Pico with OGX-Mini", "USB", "Same computer"},
                {"Xbox", "Network", "Browser", "Its window", "AIPlaysAll"},
            },
            {
                STEP_FLASH,
                STEP_OGX,
                "Put the Pico in its Xbox 360 mode once: plug any USB controller into it and hold START and UP for 3 seconds.",
                "Turn on remote features on the Xbox, open xbox.com/remoteplay in Edge or Chrome and start Remote Play.",
                "In the program, pick \"A window on this computer\" under Video Input, then the window of the browser. Press F11 in the browser, so that only the game is in the picture.",
                STEP_PORTS,
            },
            "The slowest way: the stream adds delay, often 50 to 100 ms or more, and it changes with the network. A cable for the Xbox and the computer helps most.",
            {
                "The list Xbox One and Series Remote Play of AI Plays.",
                GAMES_CLAUDE_PLAYS,
                GAMES_MACRO,
            },
            {
                LIMIT_UNTESTED,
                "Keep the browser window in front while the AI plays: the browser may read the pad only then.",
            },
            {
                "The browser does not react: click once in the Remote Play window, and keep it in front.",
                TROUBLE_OGX_MODE,
                TROUBLE_TYPE,
            },
        },
        {
            "iphone", "iPhone", Status::EXPERIMENTAL, Speed::FAST,
            "ESP32-S3 (as a keyboard)", "Capture card (HDMI adapter)",
            "The ESP32-S3 is a USB keyboard for the iPhone. With Full Keyboard Access, the keys move a frame over the screen and Space taps what is in it.",
            {
                NEED_COMPUTER,
                NEED_ESP32S3,
                "An HDMI adapter for the iPhone (USB-C, or Lightning), or a USB-C hub with HDMI and a USB port for the board too.",
                NEED_CAPTURE,
            },
            {
                {"Computer", "USB (COM)", "ESP32-S3", "USB (OTG)", "iPhone"},
                {"iPhone", "HDMI adapter", "Capture card", "USB", "Computer"},
            },
            {
                STEP_FLASH,
                "On the iPhone: Settings, Accessibility, Keyboards, turn on Full Keyboard Access. Under Commands, set Home to Command-H.",
                "Pick HID: Keyboard as the type.",
                "Click the video and press Tab: a frame should move over the screen.",
            },
            "Each key is quick, but reaching a button can take many presses of Tab. Good for menus and slow games, not for action games.",
            {
                "The list iPhone of AI Plays.",
                GAMES_MACRO,
            },
            {
                LIMIT_UNTESTED,
                "Some apps and games draw their own buttons, which Full Keyboard Access cannot reach.",
                "Leave AssistiveTouch off and plug in no mouse: with a mouse as well, some keys go to the home screen.",
            },
            {
                "Home does nothing: set Home to Command-H under Commands of Full Keyboard Access.",
                "No frame on the screen: turn Full Keyboard Access off and on again, and check that the type is HID: Keyboard.",
                TROUBLE_WRONG_PORT,
            },
        },
        {
            "psclassic", "PlayStation Classic", Status::EXPERIMENTAL, Speed::FAST,
            "ESP32-S3 and a Pico with OGX-Mini", "Capture card (HDMI)",
            "As the original Xbox: the ESP32-S3 goes into a Pico with OGX-Mini, here in its PlayStation Classic mode. The console takes it as its own pad.",
            {
                NEED_COMPUTER,
                NEED_ESP32S3,
                NEED_PICO_OGX,
                NEED_CAPTURE,
            },
            {
                {"Computer", "USB (COM)", "ESP32-S3", "USB (OTG)", "Pico with OGX-Mini", "USB", "PlayStation Classic"},
                {"PlayStation Classic", "HDMI", "Capture card", "USB", "Computer"},
            },
            {
                STEP_FLASH,
                STEP_OGX,
                "Put the Pico in its PlayStation Classic mode once: plug any USB controller into it and hold START and the lowest face button for 3 seconds.",
                "Plug the ESP32-S3 into the Pico and the Pico into the first controller port.",
                STEP_PORTS,
                STEP_TEST,
            },
            "The Pico adds one short step in between; that is hardly noticeable.",
            {
                "The list PlayStation Classic of AI Plays (its twenty games).",
                GAMES_MACRO,
            },
            {
                LIMIT_UNTESTED,
                "The pad of the PlayStation Classic has no sticks: games that need them do not run on it anyway.",
            },
            {
                TROUBLE_OGX_MODE,
                TROUBLE_WRONG_PORT,
                TROUBLE_TYPE,
            },
        },
        {
            "wiiu", "Nintendo Wii U", Status::EXPERIMENTAL, Speed::SLOWER,
            "Raspberry Pi as the GamePad (no board)", "The picture of the GamePad, from the Pi",
            "A Raspberry Pi with a 5 GHz Wi-Fi adapter is the Wii U GamePad (with Vanilla). It sends the screen of the GamePad to AIPlaysAll and presses its buttons, sticks and touch screen. There is no board, and the console needs no modification.",
            {
                NEED_COMPUTER,
                "A Raspberry Pi 4 or 5 with Raspberry Pi OS (64-bit), or another Linux computer.",
                "A 5 GHz USB Wi-Fi adapter that is on the list of Vanilla. The Wi-Fi built into the Pi does not work.",
                "Optional: a capture card for the TV picture, over HDMI.",
            },
            {
                {"Computer", "Network", "Raspberry Pi with Vanilla", "5 GHz Wi-Fi", "Wii U"},
                {"Wii U", "HDMI", "Capture card", "USB", "Computer"},
            },
            {
                "On the Pi, install vanilla-pipe and the bridge from the folder WiiU of AIPlaysAll, and start both.",
                "In the setup, pick Nintendo Wii U and type the address of the Raspberry Pi.",
                "Press SYNC on the Wii U and give the program Connect the GamePad the four symbols on the TV. This is needed once.",
                "Run Connect the GamePad: the screen of the GamePad should appear.",
            },
            "Every press goes over the network to the Pi and then over Wi-Fi to the Wii U, and the picture of the GamePad comes back as a stream of pictures, not through a capture card. Fine for menus and turn-based games; how quick it is in action games is not known yet.",
            {
                "The list Nintendo Wii U: Connect the GamePad, and AI Plays with the touch screen.",
            },
            {
                LIMIT_UNTESTED,
                "The Wii U pairs one GamePad at a time: after the Pi, the real GamePad needs to be synced again.",
                "Vanilla is still alpha, so a Wii U update or another adapter can break it.",
            },
            {
                "The Pi does not connect: check that the adapter is on the list of Vanilla, that vanilla-pipe runs on that adapter (often wlan1), and keep the Pi close to the Wii U.",
                "The Wii U refuses the GamePad: start the bridge with the region of the console (EUR, USA or JPN).",
                "No picture: check the address of the Pi and that a firewall does not block ports 51200 to 51202.",
            },
        },
        {
            "psdirect", "PS4 and PS5, direct", Status::EXPERIMENTAL, Speed::FAST,
            "ESP32-S3 and a Brook Wingman XE or P5", "Capture card (HDMI)",
            "The ESP32-S3 plays a Switch pad into a bought Brook Wingman XE or P5, which plays a PlayStation controller and answers the console's check of a pad. No network and no stream: quicker than Remote Play.",
            {
                NEED_COMPUTER,
                NEED_ESP32S3,
                "A Brook Wingman XE (bought, about 40 dollars or euros; on a PS5 only PS4 games) or a Wingman P5 (about 70 to 80; PS5 games too, says Brook): it answers the console's check",
                "A PlayStation 4 or 5",
                NEED_CAPTURE,
            },
            {
                {"Computer", "USB (COM)", "ESP32-S3", "USB (OTG)", "Brook Wingman", "USB", "PS4 or PS5"},
                {"PS4 or PS5", "HDMI", "Capture card", "USB", "Computer"},
            },
            {
                STEP_FLASH,
                "Update the Brook Wingman to its latest firmware with Brook's updater. A PlayStation 5 takes the Wingman XE in PS4 games only; the Wingman P5 plays PS5 games too, says Brook.",
                "Plug the adapter into a USB port of the console, and the USB or OTG port of the ESP32-S3 into the adapter. The console's picture goes into the capture card over HDMI.",
                STEP_PORTS,
                STEP_VIDEO,
                STEP_TEST,
            },
            "Wired all the way: the adapter adds a few milliseconds, far less than the stream of Remote Play.",
            {
                "The list PS4 and PS5 games, direct of AI Plays.",
                GAMES_CLAUDE_PLAYS,
                GAMES_MACRO,
            },
            {
                LIMIT_UNTESTED,
                "The adapter has to be bought: these consoles check that a pad is licensed, and open firmware such as GP2040-CE can only pass that check on to a licensed device.",
                LIMIT_POSITION,
            },
            {
                "The console does not take the adapter: update it with Brook's updater and plug it straight into the console, without a hub.",
                "It works at first, then the console stops taking the pad (after about 8 minutes, or sooner): the console's check failed. Update the adapter, plug it in without a hub, then unplug it and plug it in again.",
                TROUBLE_WRONG_PORT,
                TROUBLE_TYPE,
            },
        },
        {
            "xboxdirect", "Xbox One and Series, direct", Status::EXPERIMENTAL, Speed::FAST,
            "ESP32-S3 and a Brook Wingman XB 3", "Capture card (HDMI)",
            "The ESP32-S3 plays a Switch pad into a bought Brook Wingman XB 3, which plays an Xbox controller and answers the console's check of a pad. No network and no stream: quicker than Remote Play.",
            {
                NEED_COMPUTER,
                NEED_ESP32S3,
                "A Brook Wingman XB 3 (bought; not the XB 2, which no longer works on these consoles, says Brook): it answers the console's check",
                "An Xbox One or Series",
                NEED_CAPTURE,
            },
            {
                {"Computer", "USB (COM)", "ESP32-S3", "USB (OTG)", "Brook Wingman XB 3", "USB", "Xbox"},
                {"Xbox", "HDMI", "Capture card", "USB", "Computer"},
            },
            {
                STEP_FLASH,
                "Update the Brook Wingman XB 3 to its latest firmware with Brook's updater. It plays an Xbox controller to an Xbox One or Series.",
                "Plug the adapter into a USB port of the console, and the USB or OTG port of the ESP32-S3 into the adapter. The console's picture goes into the capture card over HDMI.",
                STEP_PORTS,
                STEP_VIDEO,
                STEP_TEST,
            },
            "Wired all the way: the adapter adds a few milliseconds, far less than the stream of Remote Play.",
            {
                "The list Xbox One and Series games, direct of AI Plays.",
                GAMES_CLAUDE_PLAYS,
                GAMES_MACRO,
            },
            {
                LIMIT_UNTESTED,
                "The adapter has to be bought: these consoles check that a pad is licensed, and open firmware such as GP2040-CE can only pass that check on to a licensed device.",
                LIMIT_POSITION,
            },
            {
                "The console does not take the adapter: update it with Brook's updater and plug it straight into the console, without a hub.",
                TROUBLE_WRONG_PORT,
                TROUBLE_TYPE,
            },
        },
        {
            "steam", "Steam Deck and PC", Status::EXPERIMENTAL, Speed::FAST,
            "ESP32-S3", "Capture card (HDMI from the dock), or a window on this computer",
            "The ESP32-S3 is a plain USB gamepad of the Steam Deck or the PC, and Steam takes it like any other pad. The picture of a Steam Deck comes from its dock through a capture card; the picture of a game on this same computer comes from its own window.",
            {
                NEED_COMPUTER,
                NEED_ESP32S3,
                "A Steam Deck with a USB-C dock that has HDMI, or a PC with Steam",
                "A capture card for the Steam Deck. A game on this same PC needs none.",
            },
            {
                {"Computer", "USB (COM)", "ESP32-S3", "USB (OTG)", "Steam Deck dock or PC"},
                {"Steam Deck dock", "HDMI", "Capture card", "USB", "Computer"},
            },
            {
                STEP_FLASH,
                "Plug the USB or OTG port of the ESP32-S3 into a USB port of the Steam Deck's dock, or of the PC that runs the game (this same computer is fine). In Steam, under Settings and Controller, it shows up as a gamepad.",
                "Steam Deck: from the HDMI of its dock into the capture card. A game on this same computer: in the program, pick \"A window on this computer\" under Video Input, then the window of the game. Let the game run in a window or borderless: a game with the whole screen to itself may give no picture.",
                STEP_PORTS,
                STEP_TEST,
            },
            "Wired all the way, and Steam reads the pad at once. The picture of a game on this same computer comes straight from its window.",
            {
                "The list Steam Deck and PC games of AI Plays.",
                GAMES_CLAUDE_PLAYS,
                GAMES_MACRO,
            },
            {
                LIMIT_UNTESTED,
                "Steam passes the buttons on by their places, as an Xbox pad's. If A and B are swapped, turn off the Nintendo button layout in Steam's controller settings.",
                "A game outside Steam may not see the pad: add it to Steam as a game that is not from Steam, so that Steam Input passes the pad on.",
            },
            {
                "Steam does not show the pad: try another USB port of the dock, and check that the USB or OTG port of the ESP32-S3 is the one plugged in.",
                TROUBLE_WRONG_PORT,
                TROUBLE_TYPE,
            },
        },
        {
            "vita", "PlayStation Vita", Status::EXPERIMENTAL, Speed::SLOW,
            "None: vita-agent-bridge on the Vita", "Pictures of the screen, from the Vita over Wi-Fi",
            "A Vita with HENkaku runs vita-agent-bridge (MIT, a separate project): a plugin that presses its buttons, moves its sticks and touches its screen, and sends pictures of the screen. AIPlaysAll talks to it over the home network. There is no board and no capture card.",
            {
                NEED_COMPUTER,
                "A PlayStation Vita with HENkaku Enso and taiHEN (vita-agent-bridge was made on a Vita 2000 with 3.65).",
                "vita-agent-bridge, installed as its page says, with a token of 64 characters on the Vita and the same token in the file .vita-agent-token in your home folder.",
                "The Vita and the computer on the same home network.",
            },
            {
                {"Computer", "Network", "Vita with vita-agent-bridge"},
            },
            {
                "Install vita-agent-bridge on the Vita: its two files in ur0:data/vita-agent-bridge/, its token there, and its plugin under *KERNEL in ur0:tai/config.txt. Restart the Vita.",
                "Put the same token in the file .vita-agent-token in your home folder, and the Vita's address under PlayStation Vita, address in the settings.",
                "Run Connect the Vita: it saves a picture of the Vita's screen.",
            },
            "Every press is a short message over Wi-Fi, but a picture takes a moment: the bridge sends about 2 MB a second, so a small picture takes about a quarter of a second and a full one about a second. Fine for menus and games that wait.",
            {
                "The list PlayStation Vita: Connect the Vita, and AI Plays with the touch screen.",
            },
            {
                LIMIT_UNTESTED,
                "The Vita's own menus take only touches and the PS button; the buttons work in games.",
                "A stick and buttons are done one after the other, not at once. The rear touch pad is not used.",
                "The bridge has no encryption: keep it on your home network, and never open port 1348 to the internet.",
            },
            {
                "The Vita cannot be reached: check its address, that it is not asleep, and that the plugin is in ur0:tai/config.txt.",
                "The bridge refuses the token: the file .vita-agent-token must have the same 64 characters as the token on the Vita.",
            },
        },
        {
            "3ds", "Nintendo 2DS/3DS", Status::EXPERIMENTAL, Speed::SLOWER,
            "None: only programs on the 3DS", "Both screens, over Wi-Fi",
            "A 3DS with Luma3DS takes its buttons over the network (InputRedirection in the Rosalina menu), and a program on the 3DS sends both screens as pictures: NTR-HR on a New 3DS or New 2DS, ChirunoMod on an older one (both are separate projects). AIPlaysAll speaks all of them itself: there is no board and no capture card, and no other viewer is needed.",
            {
                NEED_COMPUTER,
                "A 3DS or 2DS with Luma3DS; a New 3DS or New 2DS is best (an older one sends only 1 to 2 pictures a second).",
                "A program for the picture, both free: NTR-HR with BootNTR Selector for a New 3DS or New 2DS, ChirunoMod for an older 3DS or 2DS.",
                "The 3DS and the computer on the same home network, and for NTR-HR UDP port 8001 open in the firewall of the computer.",
                "Or everything over USB, also for games of the DS: a 3DS or DS that was opened, with a control board (3DS Controller or Qingpi) and a capture board that cc3dsfs shows built in.",
            },
            {
                {"Computer", "Wi-Fi (InputRedirection)", "3DS with Luma3DS"},
                {"3DS with Luma3DS", "Wi-Fi (both screens)", "Computer"},
            },
            {
                "On the 3DS, open the Rosalina menu (L, DOWN and SELECT), choose Miscellaneous options, \"Start InputRedirection\", and note the address at the top right of the menu. Then close the menu with B: no picture comes while it is open.",
                "Start the program for the picture. On a New 3DS or New 2DS: NTR-HR with BootNTR Selector. On an older 3DS or 2DS: the loader of ChirunoMod, then the game, and then InputRedirection again.",
                "Type the address under Nintendo 3DS, address in the settings.",
                "Run Connect the 3DS: it saves a picture of both screens. Let Windows allow the program on the network when it asks.",
            },
            "A press is one small message over Wi-Fi, a few milliseconds, but it shows only in the next picture. An older 3DS or 2DS sends 1 to 2 pictures a second of each screen (measured on a 2DS with ChirunoMod), a New 3DS or New 2DS 40 to 60, says the maker of NTR-HR.",
            {
                "The list Nintendo 2DS/3DS: Connect the 3DS, and AI Plays with the touch screen.",
                "The list Pokémon DS games: the date and time for a shiny or strong gift, and beeps to press on the right moment. For every DS and 3DS, with nothing connected.",
            },
            {
                LIMIT_UNTESTED,
                "The AI sees both screens in one picture: the top one above, the lower one below it.",
                "ZL, ZR and the C-stick are on a New 3DS only.",
                "Only one program can take the picture of the 3DS: close other 3DS viewers first.",
            },
            {
                "No picture: start the program for the picture on the 3DS again, and check the address. For NTR-HR, let UDP port 8001 through the firewall of the computer.",
                "An older 3DS or 2DS can freeze when a game opens while its picture is being sent: open the game first, then press Start here.",
                "The picture works but the buttons do not: turn on InputRedirection in the Rosalina menu again (after a restart it can be off).",
                "The 3DS freezes when the Wi-Fi drops while InputRedirection is on: hold POWER to turn it off, and keep it near the router.",
            },
        },
    };
    return GUIDES;
}

const Guide* find_guide(const QString& code){
    for (const Guide& guide : guides()){
        if (code == guide.code){
            return &guide;
        }
    }
    return nullptr;
}

//  The quickest way on each console, recommended at the top of its page and
//  in the table of the overview: what to pick today, and what is being looked
//  at that would be quicker or new (nullptr: nothing found). From what the
//  projects say and measured themselves; nothing of it was tried on a console
//  here, and nobody measured a wired board against a wireless one: on the
//  Switch the wired one is recommended because it is the steadiest.
struct Quickest{
    const char* code;
    const char* today;
    const char* later;
};
const Quickest QUICKEST[] = {
    {"switch",
        "The ESP32-S3, wired in the dock, as NS1: Wired Pro Controller: the steadiest timing (it varies by less than 1 ms, a wireless board by 2 to 10 ms, says Pokemon Automation). Whether the game also reacts sooner was not measured yet.",
        "New, not tried on a console yet: a Raspberry Pi that you already have, as a Bluetooth pad (NXBT), under the boards of the setup. It is not expected to be quicker than a board. Being looked at: a Raspberry Pi as the wired pad (NS PC Control)."},
    {"switch2",
        "The ESP32-S3, wired in the dock. NS2: Wired Pro Controller could be the quickest: a Switch 2 asks its own controller for its buttons every 4 ms by cable. AIPlaysAll offers it without developer mode, as an experimental type not yet tested on a Switch 2, but it shows up only once the board's firmware offers it, and Pokemon Automation's firmware does not yet. Until then, pick NS1: Wired Pro Controller. Both are steadier than the wireless types; which reacts soonest was not measured yet.",
        "New, not tried on a console yet: an ESP32-S3 as a wireless pad of the Switch 2 itself, with the program Wireless Switch 2 Board in the list Nintendo Switch. Whether that reacts as soon as the cable was not measured yet."},
    {"mobile",
        "The phone straight on the computer's USB: the picture as video from scrcpy's server and the taps through its control, with no network in between.",
        "New, being looked at: a gamepad over UHID, for games with buttons."},
    {"ps3",
        "The ESP32-S3 straight into the PlayStation 3, as NS1: Wired Controller: wired, with nothing in between, the shortest way there is for it.",
        "OGX-Mini-2026 in its PS3 mode, only if the PS button is needed: one USB step more, so a little slower."},
    {"xbox",
        "The ESP32-S3 into a Pico with OGX-Mini: the only way in the setup today, with two USB steps.",
        "Quicker, being looked at: a Pico that takes the commands of the computer itself, one USB step less (needs firmware work)."},
    {"ps1",
        "A wireless board paired with BlueRetro, the only way in the setup today. BlueRetro's author measured about 12 ms with a Switch Pro pad.",
        nullptr},
    {"ps2",
        "A wireless board paired with BlueRetro, the only way in the setup today. BlueRetro's author measured about 12 ms with a Switch Pro pad.",
        nullptr},
    {"gamecube",
        "A wireless board paired with BlueRetro, the only way in the setup today. BlueRetro's author measured about 12 ms with a Switch Pro pad.",
        "Quicker, being looked at: wired, with Joypad OS."},
    {"n64",
        "A wireless board paired with BlueRetro, the only way in the setup today. BlueRetro's author measured about 12 ms with a Switch Pro pad.",
        "Quicker, being looked at: wired, with a TAStm32."},
    {"dreamcast",
        "A wireless board paired with BlueRetro, the only way in the setup today. BlueRetro's author measured about 12 ms with a Switch Pro pad.",
        "Quicker, being looked at: wired, with Joypad OS."},
    {"xbox360",
        "The ESP32-S3 into a Pico with OGX-Mini-2026: the only way in the setup today, with two USB steps.",
        "Quicker, being looked at: a Pico that takes the commands of the computer itself, one USB step less (needs firmware work)."},
    {"psremote",
        "Not this tile: PS4 and PS5, direct, with a Brook Wingman XE or P5, is quicker, because no stream sits in between. The stream of Remote Play adds 50 to 100 ms or more.",
        "Without a board: a virtual DualShock 4 on this computer (the free program VIIPER), which chiaki-ng takes as a gamepad. The setup shows how, on the page of the boards. Experimental."},
    {"xboxremote",
        "Not this tile: Xbox One and Series, direct, with a Brook Wingman XB 3, is quicker, because no stream sits in between. The stream of Remote Play adds 50 to 100 ms or more.",
        "Without a board and without the Pico: a virtual Xbox 360 controller on this computer (the free program VIIPER), which the browser takes. The setup shows how, on the page of the boards. Experimental."},
    {"iphone",
        "The ESP32-S3 as HID: Keyboard, wired: the only way that presses. The time goes into the presses of Tab, so put the buttons that are used most within a few presses.",
        "New, being looked at: iCTRL for real touches, over the network; expected to be slower."},
    {"psclassic",
        "The ESP32-S3 into a Pico with OGX-Mini: the only way in the setup today, with two USB steps.",
        "Quicker, being looked at: a Pico that takes the commands of the computer itself, one USB step less (needs firmware work)."},
    {"wiiu",
        "The Raspberry Pi as the GamePad, close to the Wii U and on a network cable to the computer. The picture sets the pace, not the presses.",
        "New, being looked at: OGX-Mini-2026 as a GameCube adapter, wired, for the games that take one."},
    {"psdirect",
        "This is the quickest way for a PS4 or PS5: wired all the way, through the Brook Wingman XE or P5, with the picture through the capture card.",
        "Being looked at: a Raspberry Pi Pico with the free firmware GP2040-CE and a licensed device for the check, instead of the Wingman. Probably not quicker: it takes as many USB steps."},
    {"xboxdirect",
        "This is the quickest way for an Xbox One or Series: wired all the way, through the Brook Wingman XB 3, with the picture through the capture card.",
        "New, being looked at: an Xbox Adaptive Controller pressed through its 3.5 mm jacks, or a Titan Two."},
    {"steam",
        "The ESP32-S3 as a USB gamepad. The picture of a Steam Deck comes through the capture card, that of a game on this same computer straight from its window.",
        "Quicker for a game on this same computer, and without a board: a virtual Xbox 360 controller (the free program VIIPER), with no USB step. The setup shows how, on the page of the boards. Experimental."},
    {"vita",
        "The only way, over Wi-Fi: keep the Vita close to the router. A half-size picture comes four times as fast as a full one.",
        nullptr},
    {"3ds",
        "Over the network: a New 3DS or New 2DS gives the most pictures a second.",
        "Also possible, and quicker: a control board and a capture board built into the 3DS or DS, over USB. They are expensive, hard to find and need soldering."},
};
const Quickest* find_quickest(const QString& code){
    for (const Quickest& quickest : QUICKEST){
        if (code == quickest.code){
            return &quickest;
        }
    }
    return nullptr;
}


//  The texts of the timing and the games of a console (from AI Plays'
//  own tables: ClaudePlays_Consoles.h, ClaudePlays_Games.h and
//  ClaudePlays_KnownGames.h).
const char* const PLAY_TEXTS[] = {
    "Timing on this console",
    "Press of a button",
    "Press of a direction",
    "Wait after a press",
    "Picture later than a capture card",
    "%1 ms",
    "none",
    "The game's picture",
    "Fills the capture",
    "4:3 games: the AI sees the game without the black bars at the sides",
    "Upright: the AI sees only the strip of the screen in the middle",
    "Japanese PlayStation games",
    "CIRCLE is usually yes and CROSS no or back, the other way round from elsewhere",
    "AI Plays plays with this timing. Measure the timing first measures it on your own setup, and the options of AI Plays change it for one game.",
    "Games on this console",
    "Game",
    "What runs",
    "Known games",
    "Programs of its own and AI Plays",
    "AI Plays, under Other Games",
    "AI Plays and Macro",
    "AI Plays and Macro, for any game",
    "Any game",
    "AI Plays, over Wi-Fi",
    "%1 frames a second: presses of %2 ms",
    "yes and no of its own",
    "For a known game, pick it under Which game in AI Plays: the presses and the yes and no buttons follow it.",
};

//  The texts of the headings and the table.
const char* const HEADINGS[] = {
    "Consoles",
    "All consoles",
    "Overview",
    "What you need",
    "How it connects",
    "Steps in short",
    "Reaction time",
    "Games",
    "Good to know",
    "If it does not work",
    "Console",
    "Board",
    "Video",
    "Status",
    "Supported",
    "Experimental",
    "Coming soon",
    "Fastest",
    "Fast",
    "Slower",
    "Slow",
    "Not known yet",
    "Open the setup",
    "Set up this console",
    "Show the tour",
    "Pick a console on the left. Each page says what you need, how it is connected, how quick it is and what to do when it does not work.",
    "Written for this console, not tried on one yet.",
    "The way of Pokemon Automation, used by many people.",
    "Not in the setup yet.",
    "The setup shows every step with pictures and flashes the board for you.",
    "For the quickest reactions",
    "A wired board (the ESP32-S3) where the console takes one: no Bluetooth in between.",
    "The capture card in a USB 3 port of the computer itself, not in a hub, at 1080p and 60 frames per second.",
    "Close other programs that show the capture card: each one adds work.",
    "For Remote Play and the phone: a network cable instead of Wi-Fi.",
    "In AI Plays, turn on Measure the timing first once, with a menu on the screen, and keep the numbers the log gives.",
    "One console, two ways",
    "The quickest way",
    "The quickest way on each console",
    "Quickest today",
    "Being looked at",
    "Nothing found yet.",
    "AIPlaysAll always recommends the quickest way: the fewest steps between the computer and the console, wired where the console takes it.",
    "PS4 and PS5: direct, through a Brook Wingman, is the quickest: wired, with an adapter to buy. The Wingman XE (about 40 dollars or euros) plays only PS4 games on a PS5; the Wingman P5 (about 70 to 80) plays PS5 games too, says Brook. Remote Play needs nothing to buy, but its stream makes it slow.",
    "Xbox One and Series: direct, through a Brook Wingman XB 3, is the quickest. Remote Play, through a Pico with OGX-Mini, needs no adapter to buy, but is slow.",
    "Nintendo Switch and Switch 2: the wired ESP32-S3 is the steadiest (it varies by less than 1 ms, says Pokemon Automation). A wireless board over Bluetooth needs no cable to the console, but varies by 2 to 10 ms and can drop out. Which of the two reacts sooner was not measured yet.",
    "On every console",
    "AI Plays: an AI plays any game; it looks at the video and presses the buttons.",
    "Macro: record what you press on the keyboard or a controller and play it back, as often and as fast as you want. In every list without programs of its own (not on the Wii U, the Vita and the 3DS).",
    "Measure the timing first, an option of AI Plays: with a menu on the screen, the program measures how late the picture is and how short a press can be, and plays with that.",
    "Reaction time in the log: every action of AI Plays says how long the AI took and how long the console took, so you see where the time goes.",
};

QString t(const char* english){
    return tr_ui(english).toHtmlEscaped();
}

QString status_text(Status status){
    switch (status){
    case Status::SUPPORTED:     return t("Supported");
    case Status::EXPERIMENTAL:  return t("Experimental");
    case Status::COMING:        return t("Coming soon");
    }
    return QString();
}
QString status_note(Status status){
    switch (status){
    case Status::SUPPORTED:     return t("The way of Pokemon Automation, used by many people.");
    case Status::EXPERIMENTAL:  return t("Written for this console, not tried on one yet.");
    case Status::COMING:        return t("Not in the setup yet.");
    }
    return QString();
}
QColor status_color(Status status){
    const ThemeColors& theme = theme_colors();
    switch (status){
    case Status::SUPPORTED:     return theme.ok;
    case Status::EXPERIMENTAL:  return theme.warning;
    case Status::COMING:        return theme.muted;
    }
    return theme.muted;
}
QString speed_text(Speed speed){
    switch (speed){
    case Speed::FASTEST:    return t("Fastest");
    case Speed::FAST:       return t("Fast");
    case Speed::SLOWER:     return t("Slower");
    case Speed::SLOW:       return t("Slow");
    case Speed::UNKNOWN:    return t("Not known yet");
    }
    return QString();
}
//  Five bars, as on a phone: how quick.
QString speed_bars(Speed speed, const ThemeColors& theme){
    int filled = 0;
    switch (speed){
    case Speed::FASTEST:    filled = 5; break;
    case Speed::FAST:       filled = 4; break;
    case Speed::SLOWER:     filled = 2; break;
    case Speed::SLOW:       filled = 1; break;
    case Speed::UNKNOWN:    filled = 0; break;
    }
    QString html = "<span style=\"font-family: monospace;\">";
    for (int c = 0; c < 5; c++){
        html += "<span style=\"color: " + (c < filled ? theme.accent : theme.line).name() + ";\">&#9646;</span>";
    }
    return html + "</span>";
}

QString badge(Status status){
    const QColor color = status_color(status);
    return "<span style=\"color: " + color.name() + "; font-weight: 600;\">&#9679; " + status_text(status) + "</span>";
}

QString list(const std::vector<const char*>& items, bool numbered){
    if (items.empty()){
        return QString();
    }
    QString html = numbered ? "<ol style=\"margin-top: 2px;\">" : "<ul style=\"margin-top: 2px;\">";
    for (const char* item : items){
        html += "<li style=\"margin-bottom: 3px;\">" + t(item) + "</li>";
    }
    return html + (numbered ? "</ol>" : "</ul>");
}

QString heading(const char* text, const ThemeColors& theme){
    return "<h3 style=\"color: " + theme.accent.name() + "; margin-top: 16px; margin-bottom: 4px;\">" + t(text) + "</h3>";
}

//  A line of boxes with arrows: the parts, with what joins them under each
//  arrow.
QString chain_html(const Chain& chain, const ThemeColors& theme){
    QString html = "<table cellspacing=\"0\" cellpadding=\"6\" style=\"margin-top: 4px; margin-bottom: 4px;\"><tr>";
    for (size_t c = 0; c < chain.size(); c++){
        if (c % 2 == 0){
            html += "<td align=\"center\" valign=\"middle\" style=\"background-color: " + theme.surface_alt.name()
                + "; border: 1px solid " + theme.line.name() + "; color: " + theme.text.name() + ";\"><b>"
                + t(chain[c]) + "</b></td>";
        }else{
            html += "<td align=\"center\" valign=\"middle\" style=\"color: " + theme.muted.name() + ";\">"
                "<span style=\"font-size: small;\">" + t(chain[c]) + "</span><br>"
                "<span style=\"color: " + theme.accent.name() + ";\">&#10230;</span></td>";
        }
    }
    return html + "</tr></table>";
}

QString page_style(const ThemeColors& theme){
    return "<body style=\"color: " + theme.text.name() + ";\">";
}

QString overview_html(){
    const ThemeColors& theme = theme_colors();
    QString html = page_style(theme);
    html += "<h2 style=\"margin-bottom: 2px;\">" + t("All consoles") + "</h2>";
    html += "<p style=\"color: " + theme.muted.name() + ";\">" + t("Pick a console on the left. Each page says what you need, how it is connected, how quick it is and what to do when it does not work.") + "</p>";
    html += "<table cellspacing=\"0\" cellpadding=\"6\" width=\"100%\" style=\"border: 1px solid " + theme.line.name() + ";\">";
    html += "<tr style=\"background-color: " + theme.surface_alt.name() + ";\">";
    for (const char* column : {"Console", "Board", "Video", "Reaction time", "Status"}){
        html += "<th align=\"left\">" + t(column) + "</th>";
    }
    html += "</tr>";
    for (const Guide& guide : guides()){
        html += "<tr>";
        html += "<td><a href=\"console:" + QString::fromLatin1(guide.code) + "\" style=\"color: " + theme.accent.name()
            + "; text-decoration: none;\"><b>" + t(guide.name) + "</b></a></td>";
        html += "<td>" + t(guide.board) + "</td>";
        html += "<td>" + t(guide.video) + "</td>";
        html += "<td>" + speed_bars(guide.speed, theme) + "&nbsp; " + speed_text(guide.speed) + "</td>";
        html += "<td>" + badge(guide.status) + "</td>";
        html += "</tr>";
    }
    html += "</table>";
    html += heading("The quickest way on each console", theme);
    html += "<p style=\"color: " + theme.muted.name() + ";\">" + t("AIPlaysAll always recommends the quickest way: the fewest steps between the computer and the console, wired where the console takes it.") + "</p>";
    html += "<table cellspacing=\"0\" cellpadding=\"6\" width=\"100%\" style=\"border: 1px solid " + theme.line.name() + ";\">";
    html += "<tr style=\"background-color: " + theme.surface_alt.name() + ";\">";
    for (const char* column : {"Console", "Quickest today", "Being looked at"}){
        html += "<th align=\"left\">" + t(column) + "</th>";
    }
    html += "</tr>";
    for (const Guide& guide : guides()){
        const Quickest* quickest = find_quickest(QString::fromLatin1(guide.code));
        if (quickest == nullptr){
            continue;
        }
        html += "<tr>";
        html += "<td valign=\"top\"><a href=\"console:" + QString::fromLatin1(guide.code) + "\" style=\"color: " + theme.accent.name()
            + "; text-decoration: none;\"><b>" + t(guide.name) + "</b></a></td>";
        html += "<td valign=\"top\">" + t(quickest->today) + "</td>";
        html += "<td valign=\"top\" style=\"color: " + theme.muted.name() + ";\">" + t(quickest->later != nullptr ? quickest->later : "Nothing found yet.") + "</td>";
        html += "</tr>";
    }
    html += "</table>";
    html += heading("For the quickest reactions", theme);
    html += list({
        "A wired board (the ESP32-S3) where the console takes one: no Bluetooth in between.",
        "The capture card in a USB 3 port of the computer itself, not in a hub, at 1080p and 60 frames per second.",
        "Close other programs that show the capture card: each one adds work.",
        "For Remote Play and the phone: a network cable instead of Wi-Fi.",
        "In AI Plays, turn on Measure the timing first once, with a menu on the screen, and keep the numbers the log gives.",
    }, false);
    html += heading("One console, two ways", theme);
    html += list({
        "PS4 and PS5: direct, through a Brook Wingman, is the quickest: wired, with an adapter to buy. The Wingman XE (about 40 dollars or euros) plays only PS4 games on a PS5; the Wingman P5 (about 70 to 80) plays PS5 games too, says Brook. Remote Play needs nothing to buy, but its stream makes it slow.",
        "Xbox One and Series: direct, through a Brook Wingman XB 3, is the quickest. Remote Play, through a Pico with OGX-Mini, needs no adapter to buy, but is slow.",
        "Nintendo Switch and Switch 2: the wired ESP32-S3 is the steadiest (it varies by less than 1 ms, says Pokemon Automation). A wireless board over Bluetooth needs no cable to the console, but varies by 2 to 10 ms and can drop out. Which of the two reacts sooner was not measured yet.",
    }, false);
    html += heading("On every console", theme);
    html += list({
        "AI Plays: an AI plays any game; it looks at the video and presses the buttons.",
        "Macro: record what you press on the keyboard or a controller and play it back, as often and as fast as you want. In every list without programs of its own (not on the Wii U, the Vita and the 3DS).",
        "Measure the timing first, an option of AI Plays: with a menu on the screen, the program measures how late the picture is and how short a press can be, and plays with that.",
        "Reaction time in the log: every action of AI Plays says how long the AI took and how long the console took, so you see where the time goes.",
    }, false);
    html += "<p>";
    for (Status status : {Status::SUPPORTED, Status::EXPERIMENTAL, Status::COMING}){
        html += badge(status) + " &nbsp; <span style=\"color: " + theme.muted.name() + ";\">" + status_note(status) + "</span><br>";
    }
    html += "</p>";
    return html + "</body>";
}

//  The code of AI Plays' tables for a page: the two Switches share one;
//  the phone has none (its programs are its own).
std::string play_code(const QString& code){
    if (code == "switch2"){
        return "switch";
    }
    const std::string text = code.toStdString();
    if (text == "mobile" || ClaudePlays::console_traits(text).code != text){
        return std::string();
    }
    return text;
}

QString key_value_row(const char* key, const QString& value){
    return "<tr><td style=\"padding-right: 18px;\">" + t(key) + "</td><td><b>" + value + "</b></td></tr>";
}

QString ms_text(int ms){
    return ms <= 0 ? t("none") : tr_ui("%1 ms").arg(ms).toHtmlEscaped();
}

//  How AI Plays presses on this console and what it sees of the picture.
QString timing_html(const std::string& code, const ThemeColors& theme){
    using namespace ClaudePlays;
    const ConsoleTraits& traits = console_traits(code);
    const InputTiming& timing = traits.timing;
    QString html = heading("Timing on this console", theme);
    html += "<table cellspacing=\"0\" cellpadding=\"3\">";
    html += key_value_row("Press of a button", ms_text(timing.press_ms));
    html += key_value_row("Press of a direction", ms_text(timing.direction_ms));
    html += key_value_row("Wait after a press", ms_text(timing.gap_ms));
    html += key_value_row("Picture later than a capture card", ms_text(timing.video_delay_ms));
    const char* picture = "Fills the capture";
    for (double aspect : traits.picture_aspects){
        picture = aspect < 1.0
            ? "Upright: the AI sees only the strip of the screen in the middle"
            : "4:3 games: the AI sees the game without the black bars at the sides";
    }
    html += key_value_row("The game's picture", t(picture));
    bool japanese = false;
    for (GameId id : all_games()){
        const GameProfile& profile = game_profile(id);
        if (profile.console == code && !japanese_yes_no(profile.pad).empty()){
            japanese = true;
        }
    }
    if (japanese){
        html += key_value_row("Japanese PlayStation games", t("CIRCLE is usually yes and CROSS no or back, the other way round from elsewhere"));
    }
    html += "</table>";
    html += "<p style=\"color: " + theme.muted.name() + ";\">"
        + t("AI Plays plays with this timing. Measure the timing first measures it on your own setup, and the options of AI Plays change it for one game.")
        + "</p>";
    return html;
}

//  The lists of games of this console: what runs in each, and the games the
//  program knows more of (their frames a second and their presses).
//  "guide_code" is the page's own console, "switch2" for the Switch 2; "code" is
//  "switch" for both.
QString games_html(const std::string& code, const std::string& guide_code, const ThemeColors& theme){
    using namespace ClaudePlays;
    struct Row{
        QString game;
        const char* runs;
        QStringList known;
    };
    std::vector<Row> rows;
    const InputTiming& base = console_traits(code).timing;
    bool any_known = false;
    auto add_known = [&](Row& row, const std::vector<const KnownGame*>& games){
        for (const KnownGame* game : games){
            QString text = QString::fromStdString(game->name).toHtmlEscaped();
            QStringList notes;
            if (game->frame_rate > 0){
                const InputTiming timing = timing_for_game(base, game->frame_rate);
                notes.append(tr_ui("%1 frames a second: presses of %2 ms").arg(game->frame_rate).arg(timing.press_ms).toHtmlEscaped());
            }
            if (!game->yes_no.empty()){
                notes.append(t("yes and no of its own"));
            }
            if (!notes.isEmpty()){
                text += " <span style=\"color: " + theme.muted.name() + ";\">(" + notes.join("; ") + ")</span>";
            }
            row.known.append(text);
            any_known = true;
        }
    };
    for (GameId id : all_games()){
        const GameProfile& profile = game_profile(id);
        //  (Pokemon XD is on more than one console.)
        const std::vector<std::string> consoles = consoles_of_list(profile.title);
        const bool here = consoles.size() > 1
            ? std::find(consoles.begin(), consoles.end(), guide_code) != consoles.end()
            : profile.console == code;
        if (!here || id == GameId::OTHER_GAMES){
            continue;
        }
        Row row;
        row.game = tr_ui(QString::fromStdString(profile.title));
        row.runs = !has_only_claude_plays(id)
            ? "Programs of its own and AI Plays"
            : is_other_games_choice(id) ? "AI Plays, under Other Games" : "AI Plays and Macro";
        add_known(row, known_games(id));
        rows.push_back(std::move(row));
    }
    //  A console over Wi-Fi with a program of its own: any game, and the
    //  games it knows.
    const std::vector<const KnownGame*> on_console = known_games_on(code);
    if (!on_console.empty()){
        Row row{tr_ui("Any game"), "AI Plays, over Wi-Fi", {}};
        add_known(row, on_console);
        rows.push_back(std::move(row));
    }
    if (code == "switch"){
        rows.push_back(Row{QString::fromUtf8(OTHER_GAMES_LIST), "AI Plays and Macro, for any game", {}});
    }
    if (rows.empty()){
        return QString();
    }
    QString html = heading("Games on this console", theme);
    html += "<table cellspacing=\"0\" cellpadding=\"5\" width=\"100%\" style=\"border: 1px solid " + theme.line.name() + ";\">";
    html += "<tr style=\"background-color: " + theme.surface_alt.name() + ";\">";
    html += "<th align=\"left\">" + t("Game") + "</th><th align=\"left\">" + t("What runs") + "</th>";
    if (any_known){
        html += "<th align=\"left\">" + t("Known games") + "</th>";
    }
    html += "</tr>";
    for (const Row& row : rows){
        html += "<tr><td><b>" + row.game.toHtmlEscaped() + "</b></td><td>" + t(row.runs) + "</td>";
        if (any_known){
            html += "<td>" + row.known.join("<br>") + "</td>";
        }
        html += "</tr>";
    }
    html += "</table>";
    if (any_known){
        html += "<p style=\"color: " + theme.muted.name() + ";\">"
            + t("For a known game, pick it under Which game in AI Plays: the presses and the yes and no buttons follow it.")
            + "</p>";
    }
    return html;
}

QString guide_html(const Guide& guide){
    const ThemeColors& theme = theme_colors();
    QString html = page_style(theme);
    html += "<h2 style=\"margin-bottom: 2px;\">" + t(guide.name) + "</h2>";
    html += "<p>" + badge(guide.status) + " &nbsp; <span style=\"color: " + theme.muted.name() + ";\">"
        + status_note(guide.status) + "</span></p>";
    html += "<p>" + t(guide.summary) + "</p>";

    //  The quickest way, before anything else.
    if (const Quickest* quickest = find_quickest(QString::fromLatin1(guide.code))){
        html += "<table cellspacing=\"0\" cellpadding=\"8\" width=\"100%\" style=\"margin-top: 6px; border: 1px solid " + theme.accent.name() + ";\"><tr><td>";
        html += "<b style=\"color: " + theme.accent.name() + ";\">" + t("The quickest way") + "</b><br>" + t(quickest->today);
        if (quickest->later != nullptr){
            html += "<br><span style=\"color: " + theme.muted.name() + ";\">" + t(quickest->later) + "</span>";
        }
        html += "</td></tr></table>";
    }

    html += heading("What you need", theme);
    html += list(guide.need, false);

    html += heading("How it connects", theme);
    for (const Chain& chain : guide.chains){
        html += chain_html(chain, theme);
    }

    if (!guide.steps.empty()){
        html += heading("Steps in short", theme);
        html += list(guide.steps, true);
        //  (Not for the consoles without a board.)
        if (QString(guide.code) != "mobile" && QString(guide.code) != "wiiu" && QString(guide.code) != "vita" && QString(guide.code) != "3ds"){
            html += "<p style=\"color: " + theme.muted.name() + ";\">" + t("The setup shows every step with pictures and flashes the board for you.") + "</p>";
        }
    }

    html += heading("Reaction time", theme);
    html += "<p>" + speed_bars(guide.speed, theme) + "&nbsp; <b>" + speed_text(guide.speed) + "</b><br>" + t(guide.speed_note) + "</p>";
    const std::string play = play_code(QString::fromLatin1(guide.code));
    if (!play.empty()){
        html += timing_html(play, theme);
    }

    if (!guide.games.empty()){
        html += heading("Games", theme);
        html += list(guide.games, false);
    }
    if (!play.empty()){
        html += games_html(play, guide.code, theme);
    }

    html += heading("Good to know", theme);
    html += list(guide.limits, false);

    if (!guide.trouble.empty()){
        html += heading("If it does not work", theme);
        html += list(guide.trouble, false);
    }
    return html + "</body>";
}


class ConsoleGuide : public QWidget{
public:
    ConsoleGuide(QWidget* parent, const QString& console_code, std::function<void(const QString&)> open_setup, std::function<void()> show_tour)
        : QWidget(parent)
        , m_open_setup(std::move(open_setup))
        , m_show_tour(std::move(show_tour))
    {
        setObjectName("ppConsoleGuide");
        QHBoxLayout* layout = new QHBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(14);

        QVBoxLayout* left = new QVBoxLayout();
        left->setSpacing(10);
        layout->addLayout(left);
        m_list = new QListWidget(this);
        m_list->setObjectName("ppConsoleGuideList");
        m_list->setMinimumWidth(220);
        m_list->setMaximumWidth(280);
        left->addWidget(m_list, 1);
        if (m_show_tour){
            m_tour = new QPushButton(this);
            m_tour->setObjectName("ppConsoleGuideTour");
            left->addWidget(m_tour);
            connect(m_tour, &QPushButton::clicked, this, [this]{
                m_show_tour();
            });
        }
        if (m_open_setup){
            m_setup = new QPushButton(this);
            m_setup->setObjectName("ppConsoleGuideSetup");
            left->addWidget(m_setup);
            connect(m_setup, &QPushButton::clicked, this, [this]{
                m_open_setup(setup_code());
            });
        }

        m_page = new QTextBrowser(this);
        m_page->setObjectName("ppConsoleGuidePage");
        m_page->setOpenExternalLinks(false);
        m_page->setOpenLinks(false);
        m_page->setMinimumWidth(560);
        layout->addWidget(m_page, 1);
        connect(m_page, &QTextBrowser::anchorClicked, this, [this](const QUrl& url){
            if (url.scheme() == "console"){
                select(url.path());
            }
        });
        connect(m_list, &QListWidget::currentRowChanged, this, [this](int){
            show_current();
        });

        fill();
        select(console_code);
        on_language_changed(this, [this]{
            const QString code = current_code();
            fill();
            select(code);
        });
    }

private:
    QString current_code() const{
        QListWidgetItem* item = m_list->currentItem();
        return item == nullptr ? QString() : item->data(Qt::UserRole).toString();
    }
    void fill(){
        //  The texts are set here, already translated: the filter of the
        //  language leaves them as they are.
        QSignalBlocker block(m_list);
        m_list->clear();
        QListWidgetItem* all = new QListWidgetItem(dot(Qt::transparent), tr_ui("All consoles"), m_list);
        all->setData(Qt::UserRole, QString());
        for (const Guide& guide : guides()){
            QListWidgetItem* item = new QListWidgetItem(dot(status_color(guide.status)), tr_ui(guide.name), m_list);
            item->setData(Qt::UserRole, QString::fromLatin1(guide.code));
            item->setForeground(guide.status == Status::COMING ? theme_colors().muted : theme_colors().text);
            item->setToolTip(tr_ui(guide.board));
        }
        if (m_tour != nullptr){
            m_tour->setText(tr_ui("Show the tour"));
        }
    }
    //  A dot in the color of the status, before the name.
    static QIcon dot(const QColor& color){
        QPixmap pixmap(24, 24);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(color);
        painter.drawEllipse(QRectF(6, 6, 12, 12));
        return QIcon(pixmap);
    }
    void select(const QString& code){
        int row = 0;
        for (int c = 0; c < m_list->count(); c++){
            if (m_list->item(c)->data(Qt::UserRole).toString() == code){
                row = c;
                break;
            }
        }
        if (m_list->currentRow() == row){
            show_current();
        }else{
            m_list->setCurrentRow(row);
        }
    }
    void show_current(){
        m_page->setHtml(console_guide_html(current_code()));
        //  On the page of a console that the setup has: straight to it.
        if (m_setup != nullptr){
            m_setup->setText(setup_code().isEmpty() ? tr_ui("Open the setup") : tr_ui("Set up this console"));
        }
    }
    //  The console that "Set up this console" picks: none on the overview or
    //  for a console that is not in the setup yet.
    QString setup_code() const{
        const QString code = current_code();
        const Guide* guide = find_guide(code);
        return guide == nullptr || guide->status == Status::COMING ? QString() : code;
    }

private:
    std::function<void(const QString&)> m_open_setup;
    std::function<void()> m_show_tour;
    QListWidget* m_list = nullptr;
    QPushButton* m_setup = nullptr;
    QPushButton* m_tour = nullptr;
    QTextBrowser* m_page = nullptr;
};


//  Every English text of the guide, once.
QStringList all_texts(){
    QStringList texts;
    auto add = [&](const char* text){
        if (text != nullptr && !texts.contains(QString::fromUtf8(text))){
            texts.append(QString::fromUtf8(text));
        }
    };
    for (const char* text : HEADINGS){
        add(text);
    }
    for (const char* text : PLAY_TEXTS){
        add(text);
    }
    for (const Quickest& quickest : QUICKEST){
        add(quickest.today);
        add(quickest.later);
    }
    for (const Guide& guide : guides()){
        add(guide.name);
        add(guide.board);
        add(guide.video);
        add(guide.summary);
        add(guide.speed_note);
        for (const auto* items : {&guide.need, &guide.steps, &guide.games, &guide.limits, &guide.trouble}){
            for (const char* item : *items){
                add(item);
            }
        }
        for (const Chain& chain : guide.chains){
            for (const char* part : chain){
                add(part);
            }
        }
    }
    return texts;
}


}   //  namespace



QWidget* make_console_guide(
    QWidget* parent, const QString& console_code,
    std::function<void(const QString&)> open_setup,
    std::function<void()> show_tour
){
    return new ConsoleGuide(parent, console_code, std::move(open_setup), std::move(show_tour));
}

QStringList console_guide_codes(){
    QStringList codes;
    for (const Guide& guide : guides()){
        codes.append(QString::fromLatin1(guide.code));
    }
    return codes;
}

QString console_guide_html(const QString& console_code){
    const Guide* guide = find_guide(console_code);
    return guide == nullptr ? overview_html() : guide_html(*guide);
}

QStringList console_guide_texts(){
    return all_texts();
}

int console_guide_self_test(){
    Logger& logger = global_logger_command_line();
    int failures = 0;
    auto check = [&](bool ok, const QString& what){
        if (!ok){
            failures++;
            logger.log("Console guide test: FAILED: " + what.toStdString(), COLOR_RED);
        }
    };
    //  Every console of the setup has a page.
    for (const char* code : {"switch", "switch2", "mobile", "ps3", "xbox", "ps1", "ps2", "gamecube", "n64", "dreamcast", "xbox360", "psremote", "xboxremote", "iphone", "psclassic", "wiiu", "psdirect", "xboxdirect", "steam", "vita", "3ds"}){
        const Guide* guide = find_guide(code);
        check(guide != nullptr, QString("no page for ") + code);
        check(find_quickest(code) != nullptr, QString("no quickest way for ") + code);
        if (guide == nullptr){
            continue;
        }
        check(!guide->need.empty(), QString(code) + ": what you need");
        check(!guide->chains.empty(), QString(code) + ": how it connects");
        check(!guide->limits.empty(), QString(code) + ": good to know");
        for (const Chain& chain : guide->chains){
            check(chain.size() >= 3 && chain.size() % 2 == 1, QString(code) + ": a line of the connection is part, link, part");
        }
        if (guide->status != Status::COMING){
            check(!guide->steps.empty(), QString(code) + ": the steps");
            check(!guide->trouble.empty(), QString(code) + ": if it does not work");
        }
        const QString html = console_guide_html(code);
        check(html.contains(t(guide->name)) && html.contains(t("What you need")), QString(code) + ": the page has its heading and parts");
    }
    check(console_guide_html(QString()).contains("console:psremote"), "the overview links to the pages");
    check(console_guide_html(QString()).contains(t("The quickest way on each console")), "the overview recommends the quickest way on each console");
    check(console_guide_html("switch2").contains(t("The quickest way")) && console_guide_html("switch2").contains("NS2: Wired Pro Controller"),
        "the page of the Switch 2 recommends its quickest type");
    //  The timing and the games come from the tables of AI Plays.
    check(console_guide_html("ps1").contains("Final Fantasy VII") && console_guide_html("ps1").contains(t("Timing on this console")),
        "the page of the PlayStation has its timing and its known games");
    check(!console_guide_html("gamecube").contains("Final Fantasy VII") && console_guide_html("gamecube").contains("Colosseum"),
        "and the GameCube has its own games, not those of the PlayStation");
    check(console_guide_html("switch2").contains(t("Games on this console")), "the Switch 2 has the games of the Switch");
    check(console_guide_html("steam").contains("Celeste") && console_guide_html("ps3").contains("Persona 5"),
        "the pages of the other consoles have their known games");
    check(console_guide_html("wiiu").contains("Mario Kart 8") && console_guide_html("vita").contains("Persona 4 Golden") &&
        console_guide_html("3ds").contains("Mario Kart 7"),
        "the pages of the consoles over Wi-Fi have their known games");
    check(!console_guide_html("mobile").contains(t("Timing on this console")), "the phone has no timing of AI Plays");
    check(all_texts().size() > 100, "the texts of the guide");
    logger.log(
        failures == 0 ? "Console guide test: passed." : "Console guide test: FAILED.",
        failures == 0 ? COLOR_BLUE : COLOR_RED
    );
    return failures;
}



}
}

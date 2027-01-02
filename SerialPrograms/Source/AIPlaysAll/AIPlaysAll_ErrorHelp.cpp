/*  AIPlaysAll Error Help
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <mutex>
#include <set>
#include <QCoreApplication>
#include <QRegularExpression>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "AIPlaysAll_ButtonWatch.h"
#include "AIPlaysAll_CaptureCards.h"
#include "AIPlaysAll_GraphicsWatch.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_Mobile.h"
#include "AIPlaysAll_ErrorHelp.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


const char* const HELP_FIELD = "What you can do:";


namespace{


//  A text that is translated where it is shown: the help is also given in
//  English. (.github/scripts/check_translations.py knows this name.)
constexpr const char* tr_later(const char* english){
    return english;
}

//  Steps that more than one help has. The first ones are left out when the
//  program starts again by itself.
const char* const START_AGAIN = tr_later("Press Start again.");
const char* const START_BOARD = tr_later("Press Start when the light Board is green again.");
const char* const START_PICTURE = tr_later("Press Start when you see the game in the picture.");
const char* const START_STORY = tr_later("Press Start again: a story goes on from its last save.");

const char* const JOYCONS = tr_later("Slide the Joy-Cons off the console and turn off all other controllers.");
const char* const REPLUG_CONSOLE = tr_later("Unplug the USB cable between the board and the console, wait 10 seconds and plug it in again.");
const char* const CONSOLE_ON = tr_later("Check that the console is on and awake.");
const char* const GRIP = tr_later("On the Switch, open Controllers, then \"Change Grip/Order\". Wait until the board shows up there.");
const char* const REPLUG_BOARD = tr_later("Unplug all USB cables of the board, also the one to the console, and plug them in again.");
const char* const LOOK_IN_THE_WAY = tr_later("Look at the picture: is something in the way, such as a person, a message or a menu?");
const char* const LOOK_MENU = tr_later("Look at the picture: is a menu, a message or a battle open? Close it.");
const char* const REPORT = tr_later("Does it happen again? Press Report on GitHub: the form is filled in already.");
const char* const OTHER_CARD = tr_later("Do you want to use another one? Click on the name of the card below the picture and pick it.");
const char* const CARD_PROGRAMS = tr_later("Close other programs that show its picture, such as OBS, Discord or the Camera app.");
const char* const USB_DEBUGGING = tr_later("Check that USB debugging is on in the developer options of the phone.");
const char* const DS3_LUMA_MENU = tr_later("Open the Rosalina menu on the 3DS: L, DOWN and SELECT. Turn on \"Start InputRedirection\" (Miscellaneous options) and \"Enable debugger\" (Debugger options), and close the menu with the B button.");
const char* const SAME_NETWORK = tr_later("Check that the console is on, and on the same network as this computer.");


bool is_start(const char* step){
    return step == START_AGAIN || step == START_BOARD || step == START_PICTURE || step == START_STORY;
}


struct Entry{
    const char* id;
    HelpPicture picture;
    //  What is in the error, in small letters. Empty: only found by find_special().
    const char* words;
    const char* title;
    std::vector<const char*> steps;
    //  Words of it, as the program writes them, for the tests.
    const char* example;
    //  False: an error of the setup with these words explains itself better.
    bool setup = true;
    bool in_game = false;
};

//  The first one that fits counts, so what is more exact stands above.
const std::vector<Entry>& entries(){
    static const std::vector<Entry> list{

        //  ---- The capture card

        {
            "card-missing", HelpPicture::CARD_CABLE, "the capture card of this installation, is not connected",
            tr_later("The capture card is not connected to this computer"),
            {tr_later("Plug the USB cable of the capture card into this computer."), OTHER_CARD, START_AGAIN},
            "HD60 X, the capture card of this installation, is not connected."
        },
        {
            "card-taken", HelpPicture::CARD_TAKEN, "the capture card is in use (by a program )?in",
            tr_later("Another program has the capture card"),
            {
                tr_later("Stop the program in the other installation, or close that installation."),
                CARD_PROGRAMS, OTHER_CARD, START_AGAIN,
            },
            "The capture card is in use by a program in installation 2."
        },

        //  ---- The phone

        {
            "phone-waits", HelpPicture::PHONE_ALLOW, "",
            tr_later("Look at your phone"),
            {
                tr_later("Unlock the phone, and look at what it asks."),
                tr_later("Does it ask for permission? Tick \"Always allow from this computer\" and tap Allow."),
                tr_later("Does it ask nothing? Unplug the phone and plug it in again."),
                USB_DEBUGGING, START_AGAIN,
            },
            ""
        },
        {
            "phone-touch", HelpPicture::PHONE_SETTING, "refuses touches from this computer|inject_events",
            tr_later("The phone does not accept taps from this computer"),
            {
                tr_later("On the phone, open Settings, then the developer options."),
                tr_later("Turn on \"USB debugging (Security settings)\". Phones of Xiaomi, Redmi and POCO have it."),
                tr_later("Unplug the phone, wait a moment and plug it in again."),
                START_AGAIN,
            },
            "the phone refuses touches from this computer (INJECT_EVENTS)"
        },
        {
            "phone-locked", HelpPicture::PHONE_LOCK, "the phone is locked",
            tr_later("The phone is locked"),
            {
                tr_later("Unlock the phone yourself: the program cannot type a PIN, a pattern or a fingerprint."),
                START_AGAIN,
            },
            "The phone is locked. Unlock it (the program cannot type a PIN, a pattern or a fingerprint) and press Start again."
        },
        {
            "phone-gone", HelpPicture::PHONE_CABLE, "cannot reach the (phone|agent)|the phone on usb has not answered|no phone (is )?(found|connected)",
            tr_later("The phone cannot be reached"),
            {
                tr_later("Plug the phone into this computer, with a USB cable that is not only for charging."),
                tr_later("Unlock the phone."),
                USB_DEBUGGING, START_AGAIN,
            },
            "Cannot reach the phone on this computer's USB (no devices)"
        },

        //  ---- The board and the controller

        {
            "buttons-refused", HelpPicture::WIRED_SETTING, "",
            tr_later("The Switch does not take the board as a controller"),
            {
                tr_later("On the Switch, open System Settings, then Controllers and Sensors. Turn on \"Pro Controller Wired Communication\"."),
                REPLUG_CONSOLE, JOYCONS, START_AGAIN,
            },
            ""
        },
        {
            "buttons-refused-wireless", HelpPicture::GRIP_ORDER, "",
            tr_later("The Switch does not take the board as a controller"),
            {GRIP, JOYCONS, START_AGAIN},
            ""
        },
        {
            "no-buttons", HelpPicture::BOARD_CONSOLE, "",
            tr_later("The console does not react to the board"),
            {
                CONSOLE_ON, REPLUG_CONSOLE,
                tr_later("On a Switch, \"Pro Controller Wired Communication\" has to be on: System Settings, Controllers and Sensors."),
                START_AGAIN,
            },
            ""
        },
        {
            "no-buttons-wireless", HelpPicture::GRIP_ORDER, "",
            tr_later("The console does not react to the board"),
            {CONSOLE_ON, GRIP, START_AGAIN},
            ""
        },
        {
            "board-lost", HelpPicture::BOARD_COMPUTER, "",
            tr_later("The board is not connected to this computer any more"),
            {
                tr_later("Check the USB cable between the board and this computer."),
                tr_later("Plug it straight into the computer: that is better than into a hub."),
                START_BOARD,
            },
            ""
        },
        {
            "board-power", HelpPicture::BOARD_COMPUTER, "brownout|too little power",
            tr_later("The board gets too little power"),
            {
                tr_later("Plug the board into another USB port of the computer, not into a hub."),
                tr_later("Use another USB cable, a short one."),
                START_BOARD,
            },
            "The board on COM4 restarted from too little power (brownout)."
        },
        {
            "no-board", HelpPicture::BOARD_COMPUTER, "no board is chosen|there is no board on",
            tr_later("No board is connected"),
            {
                tr_later("Plug the board into this computer."),
                tr_later("Choose it in the setup, or under \"Everything on one page\"."),
                START_BOARD,
            },
            "No board is chosen:\n\nPlug the board into this computer, choose it in the setup or under \"Everything on one page\", and press Start again."
        },
        {
            "port-taken", HelpPicture::BOARD_TAKEN, "port of the board does not open.*is in use",
            tr_later("Another program uses the board"),
            {
                tr_later("Close other programs that can use it: another AIPlaysAll, the Arduino IDE or a program for a 3D printer."),
                REPLUG_BOARD, START_BOARD,
            },
            "The port of the board does not open (COM4):\n\nThe port is in use by another program."
        },
        {
            "port-refused", HelpPicture::BOARD_COMPUTER, "port of the board does not open.*may not use",
            tr_later("This computer does not let you use the board yet"),
            {
                tr_later("On Linux, add yourself once to the group that may use it, often \"dialout\"."),
                tr_later("Log out of the computer and in again."),
                START_AGAIN,
            },
            "The port of the board does not open (ttyACM0):\n\nYour user may not use this port."
        },
        {
            "raspberry-pi", HelpPicture::GRIP_ORDER, "the raspberry pi cannot play yet",
            tr_later("The Raspberry Pi is not connected to the Switch yet"),
            {
                tr_later("Check that the Raspberry Pi is on, and on the same network as this computer."),
                tr_later("On the Switch, open Controllers, then \"Change Grip/Order\", and leave that screen open."),
                tr_later("Open \"Everything on one page\", and press Start when the line of the controller says that it is connected."),
            },
            "The Raspberry Pi cannot play yet (192.168.1.20):\n\nWaiting for the Switch."
        },
        {
            "board-silent", HelpPicture::BOARD_RESET, "the board does not answer|port of the board does not open",
            tr_later("The board does not answer"),
            {
                tr_later("Press the small reset button on the board (RST or EN)."),
                REPLUG_BOARD, START_BOARD,
                tr_later("Does it happen again? Put the firmware on the board again in the setup."),
                tr_later("A Pico on a USB-to-serial adapter: solder its pins, and check the wires: GP4 to RXD, GP5 to TXD, GND to GND."),
            },
            "The board does not answer (COM4):\n\nConnecting..."
        },
        {
            "other-player", HelpPicture::JOYCONS_OFF, "failed to connect controller after|connected as the wrong player",
            tr_later("Another controller is in the way"),
            {JOYCONS, CONSOLE_ON, START_AGAIN},
            "Failed to connect controller after 5 tries. Please disconnect all other controllers."
        },
        {
            "no-controller", HelpPicture::CONTROLLER, "no controller is chosen|controller is not ready|please connect your controller to the console",
            tr_later("The console has no controller now"),
            {
                tr_later("Turn on the console. When it sleeps, the board stops being a controller."),
                tr_later("Choose the controller again under \"Everything on one page\", and wait until it says that it is connected."),
                START_AGAIN,
            },
            "No controller is chosen:\n\nThis program needs a Pro Controller, but the board is not a controller now."
        },
        {
            "other-controller", HelpPicture::CONTROLLER, "incompatible controller: required: .* actual:",
            tr_later("This program needs another kind of controller"),
            {
                tr_later("Under \"Everything on one page\", choose this kind of controller: %1"),
                tr_later("Is it not in the list? Then this board cannot play this program."),
                START_AGAIN,
            },
            "Incompatible Controller:\n\nRequired:\n    Nintendo Switch: Pro Controller\nActual:\n    Nintendo Switch: Left Joy-Con"
        },
        {
            "console-type", HelpPicture::OPTIONS, "conflicting console types|console type (.*) must be specified|choose a console type|valid switch console type",
            tr_later("Console Type is not right for your Switch"),
            {
                tr_later("In the options of the program, set Console Type to your own Switch: Switch 1 or Switch 2."),
                START_AGAIN,
            },
            "Conflicting Console Types:\n    User Selected: Switch 2\n    Detected Type: Switch 1"
        },

        //  ---- The picture and the sound

        {
            "black-picture", HelpPicture::BLACK_PICTURE, "black all over",
            tr_later("The picture is black"),
            {
                tr_later("Turn on the console. A Switch has to be in its dock, with the power adapter of Nintendo itself."),
                tr_later("Check the HDMI cable: from HDMI OUT of the console or its dock to the input of the capture card."),
                tr_later("On a PlayStation 4 or 5, turn off HDCP in its settings."),
                START_PICTURE,
            },
            "The picture is black all over: the program cannot see the game."
        },
        {
            "screen-size", HelpPicture::SCREEN_SIZE, "black border",
            tr_later("The picture has a black edge"),
            {
                tr_later("On the Switch, open System Settings, then TV Settings, then \"Adjust Screen Size\"."),
                tr_later("Set it to 100%."),
                START_AGAIN,
            },
            "Black border detected! Please set your screen size to 100% in the TV Settings on your Nintendo Switch."
        },
        {
            "resolution", HelpPicture::RESOLUTION, "video resolution must be|video aspect ratio must be",
            tr_later("The picture has the wrong size"),
            {
                tr_later("On the Switch, open System Settings, then TV Settings. Set TV Resolution to 1080p."),
                tr_later("Under \"Everything on one page\", set the size of the picture to 1920 x 1080."),
                START_AGAIN,
            },
            "Video resolution must be at least 1080p."
        },
        {
            "emulator-sound", HelpPicture::EMULATOR, "built-in mgba gives no sound",
            tr_later("The built-in emulator gives no sound"),
            {
                tr_later("This program listens for the sound of a shiny. Play it on a console."),
                tr_later("Or play in the separate mGBA, and choose its sound at \"Audio Input\" under \"Everything on one page\"."),
            },
            "The built-in mGBA gives no sound, and this program listens for the shiny sound."
        },
        {
            "no-sound", HelpPicture::SOUND, "no sound comes in",
            tr_later("The program does not hear the game"),
            {
                tr_later("At \"Audio Input\" under \"Everything on one page\", choose the sound of your capture card. Is it chosen already? Press \"Reset Audio\"."),
                tr_later("Check that the console sends its sound over HDMI."),
                tr_later("In the settings of Windows or macOS, let programs use the microphone: the sound of a capture card counts as one."),
                START_AGAIN,
            },
            "This program listens to the game, but no sound comes in."
        },
        {
            "no-picture", HelpPicture::NO_PICTURE,
            "requires video feedback|no video detected|no capture card is chosen|no picture of the console|there is no picture|no frames",
            tr_later("There is no picture of the console"),
            {
                tr_later("Turn on the console. A Switch has to be in its dock."),
                tr_later("Check both cables: HDMI from the console to the capture card, and USB from the card to this computer."),
                CARD_PROGRAMS, START_PICTURE,
            },
            "This program requires video feedback. Please make sure the video is working."
        },

        //  ---- The console

        {
            "only-a-switch", HelpPicture::EMULATOR, "rng program only works on a nintendo switch",
            tr_later("This program only works on a real Switch"),
            {
                tr_later("Do you play in an emulator? Choose another program: this one counts in the times of a Switch."),
                tr_later("Do you play on a Switch? Set Device in the Game Settings to \"Nintendo Switch 1 and 2\"."),
                START_AGAIN,
            },
            "This RNG program only works on a Nintendo Switch."
        },
        {
            "home-menu-emulator", HelpPicture::EMULATOR, "home menu.*gba emulator",
            tr_later("The program does not see the HOME menu of the Switch"),
            {
                tr_later("Do you play in an emulator? Set Device in the Game Settings to \"GBA Emulator\"."),
                tr_later("Do you play on a Switch? Check that the picture shows it, and that the light Board is green."),
                START_AGAIN,
            },
            "Failed to detect the Home menu. In an emulator, set Device to GBA Emulator.",
            false, true
        },
        {
            "home-menu", HelpPicture::HOME_MENU, "home menu",
            tr_later("The program does not see the HOME menu of the Switch"),
            {
                tr_later("Check that the picture shows the Switch. Is there a message on its screen? Close it."),
                tr_later("Check that the light Board is green: the program presses HOME itself."),
                START_AGAIN,
            },
            "go_home(): Unable to find the Home menu.",
            false, true
        },
        {
            "clock", HelpPicture::CLOCK, "synchronize clock",
            tr_later("The program cannot change the clock of the Switch"),
            {
                tr_later("On the Switch, open System Settings, then System, then Date and Time."),
                tr_later("Turn off \"Synchronize Clock via Internet\"."),
                START_AGAIN,
            },
            "Could not open the Switch's date and time setting. Turn off \"Synchronize Clock via Internet\" in the system settings."
        },
        {
            "ds3-picture", HelpPicture::DS3_LIGHT,
            "no new picture of .* came from the (console|3ds)|no picture of both screens came in|chirunomod may hang|nothing for the picture answers",
            tr_later("The 3DS sends no picture"),
            {
                tr_later("Is the menu of Luma (Rosalina) open on the 3DS? Close it with the B button."),
                tr_later("Does its light keep flashing yellow and purple? Turn the 3DS off and on again."),
                tr_later("Check that the 3DS is on the same Wi-Fi as this computer, and that the program that sends its picture is started."),
                START_AGAIN,
            },
            "No new picture of both screens came from the console for 20 seconds (the connection with ChirunoMod on the 3DS ended)."
        },
        {
            //  (In the middle of a hunt: above the two below, whose words are in it too.)
            "ds3-lost", HelpPicture::NETWORK, "the connection with the 3ds was lost",
            tr_later("The connection with the 3DS broke off"),
            {
                tr_later("Do not close or reset the game yet: look at the 3DS. A new Pokémon on its screen can be the shiny."),
                DS3_LUMA_MENU,
                tr_later("Is the keyboard for the name open? Make the name empty."),
                START_AGAIN,
            },
            "The connection with the 3DS was lost, time after time. The debugger of Luma3DS did not answer."
        },
        {
            "ds3-silent", HelpPicture::NETWORK, "nothing answers at .* for the debugger of luma3ds",
            tr_later("The 3DS does not answer"),
            {
                tr_later("Open the game on the 3DS first: an older 3DS or 2DS restarts when a big game opens."),
                tr_later("Open the Rosalina menu on it: L, DOWN and SELECT. Turn on \"Start InputRedirection\" (Miscellaneous options) and \"Enable debugger\" (Debugger options)."),
                tr_later("Is the address at the top right of that menu the same as in the setup? Close the menu with the B button."),
                START_AGAIN,
            },
            "Nothing answers at 192.168.1.70 for the debugger of Luma3DS (port 4000: Socket operation timed out; port 4001: Socket operation "
            "timed out; port 4002: Socket operation timed out)."
        },
        {
            "ds3-debugger", HelpPicture::NETWORK, "luma3ds does not let the program in(to it)?\\b",
            tr_later("The debugger of the 3DS is off, or still busy"),
            {
                tr_later("Open the Rosalina menu on the 3DS: L, DOWN and SELECT. Then open Debugger options."),
                tr_later("Choose \"Enable debugger\". Is it on already? Choose \"Disable debugger\" first. Close the menu with the B button."),
                START_AGAIN,
            },
            "The debugger of Luma3DS does not let the program in at 192.168.1.70 (port 4000: Connection refused; port 4001: Connection refused; "
            "port 4002: Connection refused)."
        },
        {
            "usum-closed", HelpPicture::GAME, "ultra sun or ultra moon does not run on the 3ds",
            tr_later("The game is not open on the 3DS"),
            {
                tr_later("Open Ultra Sun or Ultra Moon on the 3DS."),
                DS3_LUMA_MENU, START_AGAIN,
            },
            "Ultra Sun or Ultra Moon does not run on the 3DS. Open the game, and start the program again.",
            true, true
        },
        {
            "usum-version", HelpPicture::GAME, "the memory of the game is not as expected",
            tr_later("The program does not know the game like this"),
            {
                tr_later("Is the game still starting? Go on to its title screen or further, and press Start again."),
                tr_later("Look at the number of the version on the title screen. Is it not 1.2, or is there no number? Install the update of the game from the Nintendo eShop on the 3DS."),
                DS3_LUMA_MENU, START_AGAIN,
                tr_later("Is it 1.2 already? Start \"Connect the 3DS\" and send us its report."),
            },
            "The memory of the game is not as expected: the seed does not belong to the random numbers. The program knows version 1.2 of Ultra "
            "Sun and Ultra Moon only.",
            true, true
        },
        {
            "usum-keyboard", HelpPicture::GAME, "the game is not at the keyboard for your name yet|the random numbers stand still: three rounds",
            tr_later("The game is not at the keyboard for your name"),
            {
                tr_later("Begin a new game on the 3DS, choose the language, and go on until you can type your name. Leave the name empty."),
                tr_later("Is \"Start InputRedirection\" on in the Rosalina menu (L, DOWN and SELECT, then Miscellaneous options)? It is when that line says \"Stop InputRedirection\"."),
                tr_later("Close the Rosalina menu with the B button: the game stands still while it is open."),
                START_AGAIN,
            },
            "The game is not at the keyboard for your name yet: it is at place 478 of its random numbers, and that keyboard comes at 1132. "
            "Nothing was pressed.",
            true, true
        },
        {
            "network-console", HelpPicture::NETWORK, "cannot reach the vita|cannot reach the bridge on the raspberry pi|no connection to sys-botbase|cannot reach the 3ds",
            tr_later("The console does not answer over the network"),
            {
                SAME_NETWORK,
                tr_later("Start the console again: its part of the connection starts with it."),
                tr_later("Check its address in the setup."),
                START_AGAIN,
            },
            "No connection to sys-botbase at 192.168.1.30:6000 (Connection refused)."
        },
        {
            "mgba", HelpPicture::EMULATOR, "mgbalink: (no connection|the connection)|the picture that mgba should have written",
            tr_later("The connection with mGBA is gone"),
            {
                tr_later("Open the game in mGBA."),
                tr_later("In mGBA, open Tools, then Scripting, then File, Load script. Choose bridge.lua from the folder mGBA of AIPlaysAll."),
                START_AGAIN,
            },
            "MgbaLink: the connection to mGBA was lost."
        },

        //  ---- This computer

        {
            "graphics-card", HelpPicture::GRAPHICS_CARD, "is gone from this computer",
            tr_later("The graphics card of this computer stopped"),
            {
                tr_later("Restart this computer."),
                START_AGAIN,
                tr_later("Does it happen more often? Install the newest driver of the graphics card, and check its fan and its power cable."),
            },
            "The graphics card NVIDIA GeForce RTX 3060 is gone from this computer."
        },
        {
            "disk", HelpPicture::DISK, "no space left|disk (is )?full|not enough (free )?(disk )?space on",
            tr_later("The disk of this computer is full"),
            {
                tr_later("Empty the recycle bin, and delete big files that you do not need."),
                START_AGAIN,
            },
            "No space left on device"
        },
        {
            "internet", HelpPicture::INTERNET,
            "network error|could not download|cannot be downloaded|could not be downloaded|download failed|host .*not found|connection refused|operation timed out",
            tr_later("Something could not be downloaded"),
            {
                tr_later("Check that this computer is on the internet: open a website."),
                tr_later("Does a virus scanner or a firewall block AIPlaysAll? Allow it there."),
                START_AGAIN,
            },
            "Network Error: Operation timed out"
        },
        {
            "ai-key", HelpPicture::AI_KEY, "api key",
            tr_later("The AI does not accept your key"),
            {
                tr_later("Open the settings of the AI Assistant and look at the API key. Paste it again, without spaces."),
                tr_later("Does it still not work? Make a new key on the website of the AI."),
                START_AGAIN,
            },
            "The Claude API did not accept the API key."
        },
        {
            "ai-credit", HelpPicture::AI_KEY, "spending limit|credit balance|your credit at|problem with the billing",
            tr_later("The credit for the AI is used up"),
            {
                tr_later("Log in on the website of the AI, and look at Billing: buy credit, or raise your own limit."),
                START_AGAIN,
            },
            "The spending limit of this API account is reached: monthly limit"
        },

        //  ---- The options and the save

        {
            "game-language", HelpPicture::LANGUAGE,
            "must set game language|(choose|set|select) (the|your) (game language|language of the game)",
            tr_later("The program has to know the language of your game"),
            {
                tr_later("In the options of the program, set Game Language to the language of your game."),
                START_AGAIN,
            },
            "Must set game language option to read ingredient lists."
        },
        {
            "save-there", HelpPicture::SAVE, "already has a save of it",
            tr_later("This user of the console already has a save of the game"),
            {
                tr_later("For a new game, choose another user of the console: one without a save of this game."),
                tr_later("To go on with the save, choose the place where it is as the start point in the options."),
                START_AGAIN,
            },
            "New game: the game did not ask for a language after its title, so this user of the console already has a save of it."
        },

        //  ---- In the game. An error of the setup with these words has its own advice.

        {
            "party-full", HelpPicture::BOX, "(party|box|boxes) (is|are) full",
            tr_later("There is no room for another Pokémon"),
            {
                tr_later("Make room in your team or your boxes, and save the game."),
                START_AGAIN,
            },
            "Box is full.",
            false, true
        },
        {
            "no-balls", HelpPicture::BAG, "no more of the chosen balls|(out of|no) (poke )?balls",
            tr_later("The balls are used up"),
            {
                tr_later("Buy new balls in the game, or choose another kind in the options."),
                tr_later("Save the game."),
                START_AGAIN,
            },
            "There are no more of the chosen balls.",
            false, true
        },
        {
            "team-lost", HelpPicture::TEAM, "fainted|wipeout|(battle|league|gym) was lost|lost the battle|whited out|blacked out",
            tr_later("Your team lost"),
            {
                tr_later("Heal your team, and buy potions when there are none left."),
                tr_later("Train your team more. An Auto Story does that by itself: set \"Extra levels\" in its options higher."),
                START_STORY,
            },
            "The party fainted (C4_02). Reloading the last save.",
            false, true
        },
        {
            "same-place", HelpPicture::IN_THE_WAY, "(failed|failure|error|failures) .*times in a row",
            tr_later("It goes wrong at the same place every time"),
            {
                LOOK_IN_THE_WAY,
                tr_later("Walk past that place yourself, and save the game there."),
                START_AGAIN, REPORT,
            },
            "Checkpoint failed 5 times in a row with the same error.",
            false, true
        },
        {
            "in-the-way", HelpPicture::IN_THE_WAY, "(does|did) not move|stuck",
            tr_later("The player did not get where the program wanted to go"),
            {
                LOOK_IN_THE_WAY, START_STORY,
                tr_later("Does it happen again? Walk past that place yourself, save the game and press Start."),
            },
            "walk_leg(): The player does not move.",
            false, true
        },
        {
            "elsewhere-in-the-game", HelpPicture::GAME, "overworld|no recognized state",
            tr_later("The game is not where the program expected it"),
            {
                LOOK_MENU,
                tr_later("Go back to walking around in the game, at the place where the program begins."),
                START_STORY,
            },
            "enter_menu_from_overworld(): No recognized state after 5 minutes.",
            false, true
        },

        //  ---- Only a word of it is known.

        {
            "board", HelpPicture::BOARD_COMPUTER, "\\bserial\\b|\\bboards?\\b|microcontroller",
            tr_later("The board stopped answering"),
            {REPLUG_BOARD, START_BOARD},
            "Serial connection was lost.",
            false
        },
        {
            "picture", HelpPicture::NO_PICTURE, "\\bvideo\\b|\\bcapture\\b|no picture",
            tr_later("The picture of the console stopped"),
            {
                tr_later("Check both cables: HDMI from the console to the capture card, and USB from the card to this computer."),
                CARD_PROGRAMS, START_PICTURE,
            },
            "The video feed has stopped.",
            false
        },
    };
    return list;
}

const Entry* entry_of(const char* id){
    for (const Entry& entry : entries()){
        if (QLatin1String(entry.id) == QLatin1String(id)){
            return &entry;
        }
    }
    return nullptr;
}

const std::vector<QRegularExpression>& patterns(){
    static const std::vector<QRegularExpression> list = []{
        std::vector<QRegularExpression> ret;
        for (const Entry& entry : entries()){
            ret.emplace_back(QString::fromUtf8(entry.words));
        }
        return ret;
    }();
    return list;
}


//  A text of the interface with a %1 in it, in whichever language: the parts
//  around it are there, in order.
bool made_from(const QString& error, const QString& text){
    static const QRegularExpression place("%\\d");
    qsizetype from = 0;
    bool any = false;
    for (const QString& part : text.split(place)){
        const QString words = part.simplified();
        if (words.size() < 2){
            continue;
        }
        const qsizetype at = error.indexOf(words, from);
        if (at < 0){
            return false;
        }
        from = at + words.size();
        any = true;
    }
    return any;
}

//  The errors that are written in the language of the interface, and those
//  with a constant of their own.
const char* find_special(const QString& error){
    if (phone_waits_for_person(error) || error.contains(phone_permission_advice().simplified())){
        return "phone-waits";
    }
    if (error.contains(missing_card_advice().simplified())){
        return "card-missing";
    }
    if (error.contains(NOT_TAKEN_TEXT)){
        return error.contains("paired") ? "buttons-refused-wireless" : "buttons-refused";
    }
    if (error.contains(NO_BUTTONS_TEXT)){
        return error.contains("paired") ? "no-buttons-wireless" : "no-buttons";
    }
    if (error.contains(BOARD_LOST_TEXT)){
        return "board-lost";
    }
    if (
        made_from(error, tr_ui("The capture card is in use by a program in %1. Windows gives a capture card to one program at a time: stop the program there, or choose another capture card for this installation.")) ||
        made_from(error, tr_ui("The capture card is in use in %1, which did not let go of it. Close that installation, or choose another capture card for this installation."))
    ){
        return "card-taken";
    }
    if (
        made_from(error, tr_ui("The Claude API did not accept the API key. Check the key in the settings of this panel. (%1)")) ||
        made_from(error, tr_ui("There is no API key yet. Add one in the settings of this panel."))
    ){
        return "ai-key";
    }
    if (
        made_from(error, tr_ui("The Claude API reports a problem with the billing of this account: %1")) ||
        made_from(error, tr_ui("The spending limit of this API account is reached: %1")) ||
        made_from(error, tr_ui("The spending limit that is set at OpenAI is reached. Change it there, or wait until it starts over. (%1)"))
    ){
        return "ai-credit";
    }
    return nullptr;
}


//  The last failures, and of which kind they are.
struct Noted{
    std::mutex lock;
    std::vector<std::pair<QString, FailureKind>> list;
};
Noted& noted(){
    static Noted instance;
    return instance;
}
FailureKind kind_of(const QString& error){
    Noted& all = noted();
    std::lock_guard<std::mutex> lg(all.lock);
    for (auto iter = all.list.rbegin(); iter != all.list.rend(); ++iter){
        if (iter->first == error){
            return iter->second;
        }
    }
    return FailureKind::UNKNOWN;
}


//  The help as it is written here, in English.
struct Found{
    const char* id;
    HelpPicture picture;
    const char* title;
    std::vector<const char*> steps;
    QString argument;       //  for the %1 in a step
    QString own_words;      //  a step that is the error itself, in front of the others
    bool in_game = false;
    bool known = false;
};
Found find_help(const QString& message){
    const QString error = message.simplified();
    const FailureKind kind = kind_of(error);
    const Entry* entry = nullptr;
    if (const char* special = find_special(error)){
        entry = entry_of(special);
    }else{
        const QString small = error.toLower();
        for (size_t c = 0; c < entries().size() && entry == nullptr; c++){
            const Entry& one = entries()[c];
            if (one.words[0] != '\0' && (one.setup || kind != FailureKind::SETUP) && patterns()[c].match(small).hasMatch()){
                entry = &one;
            }
        }
    }
    if (entry != nullptr){
        Found found{entry->id, entry->picture, entry->title, entry->steps, QString(), QString(), entry->in_game, true};
        if (found.picture == HelpPicture::CONTROLLER){
            static const QRegularExpression required("Required: (.+?) Actual:");
            found.argument = required.match(error).captured(1);
        }
        return found;
    }
    switch (kind){
    case FailureKind::SETUP:
        //  It says itself what to set or to do.
        return {"setup", HelpPicture::OPTIONS, tr_later("The program needs something from you first"), {START_AGAIN}, QString(), message.trimmed()};
    case FailureKind::GAME:
        return {
            "game", HelpPicture::GAME, tr_later("The program saw something in the game that it did not expect"),
            {LOOK_MENU, tr_later("Go back to the place in the game where the program begins."), START_STORY, REPORT},
            QString(), QString(), true
        };
    case FailureKind::PROGRAM:
        return {
            "program", HelpPicture::PROGRAM, tr_later("Something went wrong in AIPlaysAll itself"),
            {tr_later("Close AIPlaysAll, open it again and press Start."), tr_later("Is there an update? Install it: it may be solved there."), REPORT}
        };
    default:
        return {
            "unknown", HelpPicture::GAME, tr_later("The program stopped by something that it does not know"),
            {tr_later("Look at the picture: is the console on, and does it show the game?"), START_AGAIN, REPORT},
            QString(), QString(), true
        };
    }
}

ErrorHelp to_help(const Found& found, bool by_itself, bool english){
    const auto words = [&](const char* text){
        return english ? QString::fromUtf8(text) : tr_ui(text);
    };
    ErrorHelp help;
    help.id = found.id;
    help.title = words(found.title);
    help.picture = found.picture;
    help.in_game = found.in_game;
    help.known = found.known;
    if (!found.own_words.isEmpty()){
        help.steps << (english ? found.own_words : tr_ui(found.own_words));
        help.own_words = true;
    }
    for (const char* step : found.steps){
        if (by_itself && is_start(step)){
            continue;
        }
        const QString text = words(step);
        if (!text.contains("%1")){
            help.steps << text;
        }else if (!found.argument.isEmpty()){
            help.steps << text.arg(found.argument);
        }
    }
    return help;
}


}   //  namespace


void note_failure(const std::string& error, FailureKind kind){
    constexpr size_t MOST = 20;
    Noted& all = noted();
    std::lock_guard<std::mutex> lg(all.lock);
    all.list.emplace_back(QString::fromStdString(error).simplified(), kind);
    if (all.list.size() > MOST){
        all.list.erase(all.list.begin());
    }
}

ErrorHelp error_help(const QString& error, bool by_itself){
    return to_help(find_help(error), by_itself, false);
}
ErrorHelp error_help_english(const QString& error){
    return to_help(find_help(error), false, true);
}

QString report_step(){
    return tr_ui(REPORT);
}
QString help_steps_text(const ErrorHelp& help){
    QStringList lines;
    for (const QString& step : help.steps){
        lines << QString::number(lines.size() + 1) + ". " + step;
    }
    return lines.join('\n');
}
std::pair<std::string, std::string> help_field(const std::string& error){
    const ErrorHelp help = error.empty() ? ErrorHelp() : error_help_english(QString::fromStdString(error));
    return {HELP_FIELD, help.known ? (help.title + ".\n" + help_steps_text(help)).toStdString() : std::string()};
}

std::vector<std::pair<QString, QString>> error_help_examples(){
    std::vector<std::pair<QString, QString>> list;
    for (const Entry& entry : entries()){
        const QLatin1String id(entry.id);
        const bool wireless = id.endsWith(QLatin1String("-wireless"));
        QString error = QString::fromUtf8(entry.example);
        if (id.startsWith(QLatin1String("buttons-refused"))){
            error = QString::fromStdString(not_taken_error(
                wireless ? ControllerType::NintendoSwitch_WirelessProController : ControllerType::NintendoSwitch_WiredProController, ""
            ));
        }else if (id.startsWith(QLatin1String("no-buttons"))){
            error = QString::fromStdString(no_buttons_error("COM4", wireless));
        }else if (id == QLatin1String("board-lost")){
            error = QString::fromStdString(board_lost_error("COM4"));
        }else if (id == QLatin1String("graphics-card")){
            error = QString::fromStdString(graphics_gone_error("NVIDIA GeForce RTX 3060"));
        }else if (id == QLatin1String("phone-waits")){
            error = phone_permission_text("adb: device unauthorized.", true);
        }
        list.emplace_back(id, error);
    }
    return list;
}


namespace{

class Test_ErrorHelp : public UnitTest{
public:
    Test_ErrorHelp()
        : UnitTest("AIPlaysAll::ErrorHelp")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        const auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += (failures.empty() ? "" : ", ") + what;
            }
        };
        const auto id_of = [](const char* error){
            return error_help(QString::fromUtf8(error)).id;
        };

        //  Each one is found by its own words, and says something.
        std::set<QString> ids;
        for (const auto& [id, error] : error_help_examples()){
            const std::string name = id.toStdString();
            const ErrorHelp help = error_help(error);
            check(!error.isEmpty() && help.id == id && help.known, name + " is found as " + help.id.toStdString());
            check(error_help(error.simplified()).id == id, name + " on one line");
            check(ids.insert(id).second, name + " is there twice");
            check(!help.title.isEmpty() && help.steps.size() >= 1 && help.steps.size() <= 5, name + " has too few or too many steps");
            check(!help.steps.join(' ').contains("%1"), name + " has an open place");
            const ErrorHelp waits = error_help(error, true);
            check(!waits.steps.isEmpty() && waits.steps.size() <= help.steps.size(), name + " when it starts by itself");
            check(help_field(error.toStdString()).second.find(help_steps_text(error_help_english(error)).toStdString()) != std::string::npos, name + " for Discord");
        }

        //  What the program and the testers' logs write.
        check(id_of("Failed to connect controller after 5 tries.") == "other-player", "another controller");
        check(id_of("Controller is connected as the wrong player. Please disconnect all other controllers.") == "other-player", "the wrong player");
        check(id_of("The port of the board does not open (COM4):\n\nsomething else") == "board-silent", "a port that does not open");
        check(id_of("There is no picture from the board game") == "no-picture", "more exact goes first");
        check(
            id_of("Look at the 3DS before you reset the game: the Pokemon can be there, and it can be the shiny. The connection with the 3DS was "
                "lost. Nothing answers at 192.168.1.70 for the debugger of Luma3DS (port 4000: Socket operation timed out).") == "ds3-lost",
            "a hunt on the 3DS that lost the connection"
        );
        check(
            id_of("The game runs, but Luma3DS does not let the program into it. Another connection may still be in it.") == "ds3-debugger",
            "the debugger of the 3DS that is busy"
        );
        check(
            id_of("The random numbers stand still: three rounds of a letter, the key for \"done\" and B changed nothing. Is the Rosalina menu "
                "closed (B)?") == "usum-keyboard",
            "a game on the 3DS that does nothing with the touches"
        );
        check(id_of("to_signboard(): did not get there") == "unknown", "a signboard is no board");
        check(id_of("Detected keyboard instead") == "unknown", "a keyboard is no board");
        check(error_help("walk_leg(): The player does not move.").in_game, "of the game");
        check(!error_help("No board is chosen:").in_game, "not of the game");
        const ErrorHelp other = error_help("Incompatible Controller:\n\nRequired:\n    Nintendo Switch: Pro Controller\nActual:\n    (none)");
        check(other.steps.value(0).endsWith("Nintendo Switch: Pro Controller"), "which controller it needs");

        //  By its kind.
        const std::string ask = "Fill in the ball to throw, as the game writes it.";
        check(error_help(QString::fromStdString(ask)).id == "unknown", "nothing is known of it yet");
        note_failure(ask, FailureKind::SETUP);
        const ErrorHelp own = error_help(QString::fromStdString(ask));
        check(own.id == "setup" && own.own_words && own.steps.value(0) == QString::fromStdString(ask) && !own.known, "an error that says what to do");
        check(help_field(ask).second.empty(), "nothing to add to it");
        const std::string lost = "The League was lost 7 times in a row, started over each time. Train the team more.";
        check(error_help(QString::fromStdString(lost)).id == "team-lost", "a team that lost");
        note_failure(lost, FailureKind::SETUP);
        check(error_help(QString::fromStdString(lost)).id == "setup", "its own advice is better");
        note_failure("Black border detected! Please set your screen size to 100%.", FailureKind::SETUP);
        check(id_of("Black border detected! Please set your screen size to 100%.") == "screen-size", "an error of the setup that is known");
        note_failure("Unable to find the sandwich.", FailureKind::GAME);
        check(id_of("Unable to find the sandwich.") == "game", "the game");
        note_failure("vector::_M_range_check", FailureKind::PROGRAM);
        check(id_of("vector::_M_range_check") == "program", "the program itself");
        for (int c = 0; c < 30; c++){
            note_failure("fault " + std::to_string(c), FailureKind::GAME);
        }
        check(id_of("fault 29") == "game" && id_of("fault 2") == "unknown", "only the last ones are kept");
        check(help_field("").second.empty(), "no error, no help");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_ErrorHelp(UnitTestDatabase& database){
    database.add<Test_ErrorHelp>();
}


}
}

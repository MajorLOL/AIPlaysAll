# Switch 2 Wireless: an ESP32-S3 as a wireless Pro Controller 2

> Experimental: this builds and passes its tests, and was not tried on a board or a console yet.

Firmware for an ESP32-S3 that plays a Switch 2 over Bluetooth LE. The board needs the USB cable to the computer and nothing to the console. To AIPlaysAll it is a board like the others, with one controller: *NS2: Wireless Pro Controller*. So every program for a Pro Controller can use it. Programs that need a Joy-Con (Pokémon Let's Go) or a USB keyboard (*Typewriter*) cannot.

In AIPlaysAll: the list **Nintendo Switch**, program **Wireless Switch 2 Board**. It puts the firmware on the board and says what to do next, so you do not need anything from this folder.

The wired ESP32-S3 is the steadiest: no radio in between. Which of the two reacts sooner was not measured yet. This is for when a cable to the console is in the way, or to wake the console: press HOME in *Virtual Console* and wait for the picture. Start a program after that, because most programs look at the picture first and stop when it is black.

## What it does

- **Pairing.** On the Switch 2: *Controllers* on the HOME Menu, then *Change Grip/Order*. The board is found by itself and presses L + R. It keeps the console in its flash memory, also without power. Forget it with Shift + click on *Reset Ctrl.* (on **Everything on one page** of a program), or put the firmware on it again.
- **Buttons, sticks, GL, GR and C.** The report is that of a real Pro Controller 2, one for each time that the console asks: every 5 ms after pairing. Motion, NFC, sound and rumble are left out.
- **Colors of your own.** The program gives the board four colors: body, buttons, accent and grips. The console reads them from the memory of the controller when it connects, so a connected console is let go for that. The board keeps them, also without power. Nothing else in that memory can be changed.
- **Every press arrives.** A command of the program is over when its time is over *and* a report with it went out. The time of the next one counts from the moment that the last one had to end, so many short presses do not get later and later.
- **No console, no hurry.** The time of the commands runs only while the console reads the reports. A press that waits calls the console: 20 seconds, then 10 seconds of silence, and again. One short press is enough for the first 20 seconds. When the connection breaks, the board calls the console back by itself as long as a program has something to do. A press that was made at that moment is not made twice.
- **It leaves a console alone that goes to sleep.** For 5 seconds after that only HOME wakes it. After those, any new button does. What a program had already sent does not wake it: that waits until the console is back, or until you stop the program. A new press of a program that still runs does wake it, so press Stop before you put the console to sleep.

## How it is made

| File | What |
|---|---|
| `main/BoardCore.h` | What the board says to the computer and does with the commands. It knows nothing of the chip, and the tests of AIPlaysAll run this same file (`AIPlaysAll_Switch2Wireless_Tests.cpp`) |
| `main/main.cpp` | The radio, the cable (UART0 and the chip's own USB port, 921600 baud) and the loop |
| `../Common/PABotBase2`, `../Common/CRC32` | The protocol of Pokémon Automation's boards, from this repository. A change there does not start the workflow, so build the firmware after one |
| `get_espp.sh` | Gets [espp](https://github.com/esp-cpp/espp) (MIT), whose component `switch2_pro` does Bluetooth and pairing. Its authors tried it with a real Switch 2 and an ESP32-S3 |

Only the ESP32-S3: the plain ESP32 has an older Bluetooth without the 2 Mbit/s and the short interval that the console asks for, and the ESP32-C6 needs a changed library of Espressif.

## Build it yourself

With [ESP-IDF](https://github.com/espressif/esp-idf) 6.1.1:

```sh
./get_espp.sh
idf.py build
idf.py merge-bin -o switch2-wireless-esp32s3.bin
```

Not with a version before 6.1. After pairing, the console wants to talk to its controller every 5 ms, which is faster than Bluetooth allows. Most older versions refuse that on the ESP32-S3, and the connection stops after some seconds. The last ones of 5.4, 5.5 and 6.0 accept it, but the makers of espp only tried 6.1.

The file in `bin/` is made this way and goes into the program. The same source always gives the same file. After a change of the firmware, raise `FIRMWARE_VERSION` in `main/BoardCore.h` and `PROJECT_VER` in `CMakeLists.txt`, and put the new file there: the workflow *Switch 2 Wireless firmware* builds it too, and fails when the one in `bin/` is not made from the source next to it.

## Not known yet

- Whether the console shows the colors, and whether it reads them again from a controller that it knows already. Where they are comes from ndeadly's [design_info.md](https://github.com/ndeadly/switch2_controller_research/blob/master/design_info.md).
- Whether a Switch 2 that goes to sleep says so. If it only says "goodbye", the program shows *Disconnected by console* instead of *Console turned off*.
- How steady it is over hours, and with Wi-Fi and Bluetooth headphones near.
- Whether a later system version of the console asks for something that the library does not know.

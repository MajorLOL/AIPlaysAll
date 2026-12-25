# Switch Wake: wake a sleeping Switch 2

> Experimental: this builds, and was not tried on a board or a console yet.

A small firmware for a **second** ESP32 or ESP32-S3, next to the board that plays. A Switch 2 that sleeps only listens to its own controllers, which wake it with a small Bluetooth LE message. This board listens once to what your controller sends, keeps it, and sends the message that wakes when AIPlaysAll asks.

In AIPlaysAll: the list **Nintendo Switch**, program **Wake the Switch 2**. It puts the firmware on the board too, so you do not need anything from this folder.

It only wakes the console that your own controller was paired with, and it is not a controller itself: it presses no buttons.

## The messages

Lines of text over the USB cable, 115200 baud (the ESP32-S3 also listens on its own USB port):

| Send | Answer |
|---|---|
| `hello` | `switch-wake 1 esp32s3 learned AA:BB:CC:DD:EE:FF` or `switch-wake 1 esp32s3 empty` |
| `learn` | `listening`, then `learned AA:BB:CC:DD:EE:FF` (the board restarts) or `nothing` after 60 seconds. `seen AA:BB:CC:DD:EE:FF`: a controller that names no console, for example because its pairing button was pressed |
| `wake` | `sending` and 2 seconds later `sent`, or `empty`. AIPlaysAll asks this three times |
| `forget` | `forgotten` (the board restarts) |

A command that fails answers `error` and what went wrong. After `wake` the board then restarts too, so that it never keeps on sending.

The first firmware (22 December 2026) learned from HOME alone, and only answered `seen` to another button. The rest is the same, so AIPlaysAll works with both. To learn from any button, put the firmware on the board again.

## What is known about waking

From recordings of real controllers ([switch2_controller_research](https://github.com/ndeadly/switch2_controller_research)) and from others who woke a Switch 2 this way. Nothing of it was tried with this firmware yet.

- **The console looks at the sender.** The message must come from the address of a Switch 2 controller that is paired with it. The address of a controller of the first Switch, or of another maker's controller that acts as one, does not work. The maker's number must be right; the number of the kind of controller does not matter.
- **2 seconds, three times.** A controller sends for about 2 seconds after a press of HOME. Others wake the console with 1 to 2 seconds. In four recordings the console answered three times within about 2 seconds, and once not at all.
- **Never leave it on.** As long as the message is sent, the console wakes up again each time it goes to sleep. The board only sends when it is asked, and is silent after that.
- **Leave the controller alone** while the board sends: both have the same address.
- **After waking**, the board that plays may need some tries to connect. Allow it a minute.
- **The firmware put on again** has forgotten the controller: let it learn once more.

## Build it yourself

With [ESP-IDF](https://github.com/espressif/esp-idf) 5.4.2, for `esp32` or `esp32s3`:

```sh
idf.py set-target esp32s3
idf.py build
idf.py merge-bin -o switch-wake-esp32s3.bin
```

Stay on 5.4.2. After waking, the console wants to talk to its controller every 5 ms. This version refuses that on the ESP32-S3, and by what others report the console wakes up all the same. From 5.4.5, 5.5.5 and 6.0.2 on the ESP32-S3 accepts it, and the console would then talk to a board that never answers. With such a version, put `CONFIG_BT_CTRL_BLE_MIN_CONN_INTERVAL_ENABLE=n` in `sdkconfig.defaults`.

The two files in `bin/` are made this way and go into the program. The same source always gives the same file, whoever builds it. After a change of the firmware, raise `PROJECT_VER` in `CMakeLists.txt` and put new files there: the workflow *Switch Wake firmware* builds both, and fails when those in `bin/` are not made from the source next to them.

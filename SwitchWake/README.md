# Switch Wake: wake a sleeping Switch 2

> Experimental: this builds, and was not tried on a board or a console yet.

A small firmware for a **second** ESP32 or ESP32-S3, next to the board that plays. A Switch 2 that sleeps only listens to its own controllers, which wake it with a small Bluetooth LE message. This board listens to that message once, keeps it, and sends it again when AIPlaysAll asks.

In AIPlaysAll: the list **Nintendo Switch**, program **Wake the Switch 2**. It puts the firmware on the board too, so you do not need anything from this folder.

It only wakes the console that your own controller was paired with, and it is not a controller itself: it presses no buttons.

## The messages

Lines of text over the USB cable, 115200 baud (the ESP32-S3 also listens on its own USB port):

| Send | Answer |
|---|---|
| `hello` | `switch-wake 1 esp32s3 learned AA:BB:CC:DD:EE:FF` or `switch-wake 1 esp32s3 empty` |
| `learn` | `listening`, then `learned AA:BB:CC:DD:EE:FF` (the board restarts) or `nothing` after 60 seconds. `seen AA:BB:CC:DD:EE:FF`: a controller that does not ask to wake |
| `wake` | `sending` and 2 seconds later `sent`, or `empty` |
| `forget` | `forgotten` (the board restarts) |

A command that fails answers `error` and what went wrong.

## Build it yourself

With [ESP-IDF](https://github.com/espressif/esp-idf) 5.4.2, for `esp32` or `esp32s3`:

```sh
idf.py set-target esp32s3
idf.py build
idf.py merge-bin -o switch-wake-esp32s3.bin
```

The two files in `bin/` are made this way and go into the program. After a change of the firmware, put new ones there: the workflow *Switch Wake firmware* builds both.

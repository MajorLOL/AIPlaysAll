# Wii U GamePad bridge (experimental)

> **Testers wanted.** This has not been tried on any Wii U yet. Do you have a Wii U, a Raspberry Pi and a 5 GHz Wi-Fi adapter? Try it, and say in the issue [Wii U: testers wanted](https://github.com/MajorLOL/AIPlaysAll/issues/52) what works and what does not (which Pi, which adapter, which game).

`aiplaysall-wiiu-bridge` lets a Raspberry Pi (or another Linux machine) act as the Wii U GamePad. AIPlaysAll can then send buttons, sticks and touches over the network and get the GamePad's screen back. The console does not have to be modded.

```
AIPlaysAll (Windows) --TCP 51200: commands--------> bridge --> vanilla-pipe --5 GHz Wi-Fi--> Wii U
AIPlaysAll (Windows) <--HTTP 51202: JPEG pictures-- bridge <---------------------------------- Wii U
other programs <-------TCP 51201: raw H.264-------- bridge
```

The real work is done by [Vanilla](https://github.com/vanilla-wiiu/vanilla) by MattKC: `vanilla-pipe` makes the modified Wi-Fi connection, and the library `libvanilla` speaks the GamePad's protocol. This bridge is a small program around `libvanilla`. Vanilla itself is still alpha, and this bridge has not been tested on a real Wii U yet.

The TV picture does not come through the bridge, but over HDMI on the usual capture card.

## What you need

- A Raspberry Pi 4 or 5 with Raspberry Pi OS (64-bit), or a Linux PC.
- A USB Wi-Fi adapter that does 5 GHz 802.11n and is listed as working on [Vanilla's compatibility list](https://github.com/vanilla-wiiu/vanilla/wiki/Wireless-Compatibility). The Pi's built-in Wi-Fi does not work.
- A network connection between the Pi and the Windows PC (a cable, or the Pi's built-in Wi-Fi).
- The Wii U, close to the Pi.

Note: the Wii U pairs with one GamePad at a time. After the Pi is paired, the real GamePad only works again once you sync it again.

## Installing on the Pi

```sh
sudo apt install build-essential cmake git ffmpeg libssl-dev openssl libnl-genl-3-dev libnl-route-3-dev libglib2.0-dev libpolkit-agent-1-dev libxml2-dev

# 1. vanilla-pipe (the Wi-Fi side), without the graphical app, from the same
#    commit as the library in the bridge (CMakeLists.txt, VANILLA_COMMIT):
#    another version of vanilla-pipe may speak another protocol.
git clone https://github.com/vanilla-wiiu/vanilla.git
git -C vanilla checkout 9f205694e2f940278ae335adb370c8b660aa7195
cmake -S vanilla -B vanilla/build -DVANILLA_BUILD_GUI=OFF
cmake --build vanilla/build --parallel
sudo cmake --install vanilla/build

# 2. this bridge
git clone https://github.com/MajorLOL/AIPlaysAll.git
cmake -S AIPlaysAll/WiiU/vanilla-bridge -B bridge-build
cmake --build bridge-build --parallel
```

Look up the name of the USB Wi-Fi adapter with `ip link` (usually `wlan1`; `wlan0` is the built-in Wi-Fi).

Also set the Wi-Fi country of the Pi (`sudo raspi-config`, *Localisation Options*, *WLAN Country*, for example NL). Without a country the 5 GHz channels are often off, and Vanilla then gives error -206.

These steps were built on 28 December 2026 on Ubuntu 24.04 (x86, not a Pi): vanilla-pipe and the bridge build without warnings, and the bridge itself (commands, token, `STATUS`, JPEG pictures with `--test-h264`) works. It has not been tried with a real adapter and Wii U yet.

## Starting it

Two terminals on the Pi:

```sh
sudo vanilla-pipe -local wlan1 2>&1 | tee ~/vanilla-pipe.log
./bridge-build/aiplaysall-wiiu-bridge --bind 0.0.0.0 --no-token --verbose 2>&1 | tee ~/wiiu-bridge.log   # --region EUR is the default
```

`--bind 0.0.0.0 --no-token` lets AIPlaysAll on another computer reach the bridge. Anyone on the same network can then use the GamePad too, so do this only on a network that you trust. Without these two the bridge only listens to programs on the Pi itself, unless it has a token (below).

`--verbose` adds Vanilla's own log. With `tee` everything stays in a file too, so that you can send it. Every line of the bridge starts with the time, to lay it next to the log of AIPlaysAll. While the Wii U is connected, the bridge writes every 30 seconds how many pictures came from the Wii U and how many JPEG pictures went to AIPlaysAll.

Use `--region USA` or `--region JPN` when the Wii U is from another region: the console checks the region of the GamePad.

### Token

The bridge asks for a token when `~/.aiplaysall-agent/token` exists on the Pi (one line, 16 to 128 letters and digits). AIPlaysAll sends the token that it keeps for the phone; the setup has no field for the bridge's token yet, so without a token (below) is the usual way for now. Every port asks for it: `AUTH <token>` as the first line on the command port and the H.264 port, `Authorization: Bearer <token>` for `/v1/video`.

- Another file: `--token-file <file>` (one line, 16 to 128 letters and digits).
- No token on the Pi: the bridge only listens on `127.0.0.1` (only programs on the Pi itself), unless it is started with `--bind 0.0.0.0 --no-token` as above.
- `bridge_client.py` reads the token from the environment variable `AIPLAYSALL_TOKEN` (on the Pi itself from the file).

## The first time: pairing

1. Press the red SYNC button on the Wii U (or pick *Sync GamePad* in the menu). The TV shows four symbols.
2. Send those symbols to the bridge as letters: S = spades, H = hearts, D = diamonds, C = clubs. From a PC with Python:

   ```sh
   python bridge_client.py <ip-of-the-pi> SYNC SHDC --wait
   ```

3. At `EVENT SYNCED` the console is stored in `~/.config/aiplaysall-wiiu/console.bin` on the Pi. This is needed only once.

## Connecting and testing

```sh
python bridge_client.py <ip-of-the-pi> CONNECT --wait    # waits for EVENT CONNECTED
ffplay -f h264 tcp://<ip-of-the-pi>:51201                # watch the GamePad's screen live
python bridge_client.py <ip-of-the-pi> press A
python bridge_client.py <ip-of-the-pi> tap 427 240       # the middle of the touchscreen
python bridge_client.py <ip-of-the-pi> record gamepad.h264 10
```

`ffplay -f h264 tcp://<ip-of-the-pi>:51201` shows the GamePad's screen live only with a bridge without a token (ffplay cannot send an `AUTH` line). With a token: record with `record` and play the file with `ffplay -f h264 gamepad.h264`.

## Commands (port 51200)

One command per line. The bridge answers with `OK ...` or `ERR ...`. Events that come later start with `EVENT`.

| Command | Meaning |
| --- | --- |
| `PING` | Answers `OK PONG` |
| `STATUS` | `OK STATE idle\|syncing\|connecting\|connected CONSOLE yes\|no REGION <region> FRAMES <n> LAST_ERROR <code>`. `connecting`: CONNECT was sent, but no picture came from the Wii U yet. `FRAMES`: pictures from the Wii U since CONNECT. `LAST_ERROR`: the last error code of Vanilla (0: none yet). |
| `SYNC SHDC` | Pair with the four symbols; later `EVENT SYNCED` or `EVENT ERROR <code>`. `EVENT WARNING <code>` can come before it: the pairing goes on |
| `CONNECT` | Connect to the stored console; `EVENT CONNECTED` at the first picture |
| `DISCONNECT` | Close the connection |
| `BTN <button> <0\|1>` | Button released or pressed. Buttons: A B X Y L R ZL ZR MINUS PLUS HOME TV L3 R3 UP DOWN LEFT RIGHT |
| `AXIS <LX\|LY\|RX\|RY> <value>` | Stick, -32768 to 32767; a negative Y is up |
| `TOUCH <x> <y>` | Press the touchscreen, x 0-853 and y 0-479 |
| `TOUCH OFF` | Let go of the touchscreen |
| `RELEASE` | Let go of all buttons, the sticks and the touchscreen |
| `IDR` | Ask the Wii U for a whole picture (keyframe) |

When the connection with AIPlaysAll is lost (the program crashed, the PC is off, Wi-Fi or the cable is gone), the bridge itself lets go of all buttons, the sticks and the touchscreen as soon as no logged-in command client is left, like `RELEASE`. The bridge notices a PC that disappears without a word within about 11 seconds (TCP keepalive), so that the Wii U does not keep walking or hold a button.

Error codes come from Vanilla's `vanilla.h`. AIPlaysAll writes what each code means in its log. The main ones:

| Code | Meaning | What to do |
| --- | --- | --- |
| -4 | `vanilla-pipe` does not answer | Is `sudo vanilla-pipe -local wlan1` running on the same Pi? Start it again. |
| -11 | The Wii U closed the connection | The Wii U is off or asleep, too far away, or the real GamePad took over. |
| -14 | No data from the Wii U after 5 seconds | A firewall on the Pi blocks UDP 50110 and 50120-50123. |
| -15 | Only a warning (`EVENT WARNING -15`): the bridge has `--region USA`, but the Wi-Fi country of the Pi is another one | If the Wii U is not found: it may use a channel that is only allowed in the US. |
| -200 | The Wi-Fi adapter does not start | The wrong adapter, or the network of the Pi already uses it. |
| -201 | No address from the Wii U (DHCP) | A weak signal: put the adapter closer to the Wii U. |
| -202 | Pairing failed | Wrong or expired symbols: press SYNC again. |
| -203 | The adapter refuses to connect | This adapter probably does not work with Vanilla. |
| -204 | The Wii U refuses the Pi | Pair again. |
| -205 | No 5 GHz | Another adapter is needed. |
| -206 | 5 GHz is off | Set the Wi-Fi country of the Pi (see above). |
| -207 | Adapter not found | Check the name with `ip link`. |

## Video (port 51201)

Every connection gets the raw H.264 (Annex B, 854x480) of the GamePad's screen, starting at a keyframe. FFmpeg and OpenCV can open it directly with `tcp://<ip>:51201`. A client that cannot keep up is disconnected, because a half-sent picture breaks the stream.

## Encryption (TLS, bridge 3)

Every port has an encrypted twin 10 higher (51210, 51211, 51212; `--tls-offset`, 0 = off). At its first start the bridge makes a key and a certificate itself, next to the token (`~/.aiplaysall-agent/tls-key.pem` and `tls-cert.pem`, with `openssl`; the phone's agent uses the same files when it runs on the same Pi). AIPlaysAll pins that certificate with `GET /v1/pin?nonce=<hex>` as the first line on a plain port: the answer has the SHA-256 of the certificate and an HMAC of it with the token, so only the real bridge can give it. After that the commands, the token and the pictures only go encrypted. Without a token there is no TLS: with `--bind 0.0.0.0 --no-token` everything goes over the network unencrypted.

## Pictures for AIPlaysAll (port 51202)

`GET /v1/video` gives the GamePad's screen as JPEG pictures in a `multipart/x-mixed-replace` stream (boundary `frame`, each part with a `Content-Length`), the same form as the agent of `Mobile/`. The bridge lets `ffmpeg` convert the H.264, by default 10 pictures a second (`--fps`, `--quality`). While the Wii U is not connected, it answers with 503 and a JSON error. `GET /v1/ping` gives `{"ok": true}`.

Without a Wii U you can try this part with a test video:

```sh
ffmpeg -f lavfi -i testsrc=size=854x480:rate=60 -t 10 -c:v libx264 -g 30 -f h264 test.h264
./bridge-build/aiplaysall-wiiu-bridge --test-h264 test.h264
curl -s http://localhost:51202/v1/video --output - | head -c 200000 > pictures.bin
```

## In AIPlaysAll

Pick **Nintendo Wii U** as the console in the setup: it asks for the address of the Raspberry Pi and tests the connection (the same address is in the settings, as **Wii U, address of the Raspberry Pi**). The list **Nintendo Wii U** has two programs:

- **Connect the GamePad**: pairs with the four symbols (only the first time), connects, saves a picture of the GamePad's screen and, if you like, presses HOME once.
- **AI Plays**: an AI plays with the buttons, the sticks and the touchscreen of the GamePad, and sees the GamePad's screen.

## License

This bridge links `libvanilla`, which is under GPL-2.0. That is why this program is under GPL-2.0 too. AIPlaysAll itself only talks to it over sockets and stays MIT. The full text of the GPL-2.0 is in [COPYING](COPYING).

## Later

- The TV picture of the capture card next to the GamePad's screen, for games that show something else on the TV.
- Vanilla also has a `vanilla-pipe` for the cheap RTL8720DF board (`pipe/rtl8720df` in their repository). In time that can take the place of the Wi-Fi adapter.

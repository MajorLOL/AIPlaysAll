# SwitchPi: a Raspberry Pi as the controller of a Nintendo Switch (experimental)

> **Testers wanted.** This has not been tried with a Raspberry Pi and a Switch yet. If you try it, please say in an [issue](https://github.com/MajorLOL/AIPlaysAll/issues) which Pi, which Raspberry Pi OS and which system version of the Switch you used, and what happened.

With this program a Raspberry Pi becomes a wireless Pro Controller of a Nintendo Switch, with its own Bluetooth. AIPlaysAll on the PC tells it over the network what to press and for how long. No microcontroller board is needed, and the Switch does not have to be modded.

```
AIPlaysAll (the PC) --network, TCP 51220--> Raspberry Pi --Bluetooth--> Switch
AIPlaysAll (the PC) <------ USB ------ capture card <------ HDMI ------ Switch dock
```

The Bluetooth side is the work of [NUXBT](https://github.com/hannahbee91/nuxbt), the maintained successor of [NXBT](https://github.com/Brikwerk/nxbt). The picture still comes through a capture card.

## Is this the right way for you?

Only if you have a Raspberry Pi already.

- **An ESP32 or a Pico W costs less than a Raspberry Pi, and keeps better time.** A wired ESP32-S3 is the steadiest of all. The setup of AIPlaysAll helps you to choose one.
- **It is for the first Switch** (also the OLED model). NXBT was made for that one. With a Switch 2 people report that it works, that it works once, or that it does not work at all; AIPlaysAll does not offer it there. A Switch Lite has no picture for a capture card.
- **It is not for programs that need precise timing**, like RNG programs and everything that counts frames. The library sends a report 132 times a second, so every change of a button waits up to 8 ms for its turn, and then for Bluetooth. Programs that check their controller for this say so and do not start; the others start, and miss.

## What you need

- A Raspberry Pi with Bluetooth: a 3 or newer, or a Zero 2 W. Some people report that NXBT does not work on their Pi 5 or drops out on their Pi 4; a USB Bluetooth adapter helped some of them.
- Raspberry Pi OS 12 (Bookworm) or newer, because the library needs Python 3.11.
- The Pi and the PC on the same network at home. A cable to the Pi is better than Wi-Fi: on most Pis Wi-Fi and Bluetooth share one antenna.
- The Pi close to the Switch, within 1 m (3 ft), and not next to USB 3 cables or the capture card.

Do not use this Pi for a Bluetooth keyboard, mouse or loudspeaker at the same time: while the program runs, the Bluetooth service works without the parts that those need. That is undone when the program stops.

## Installing

On the Pi, in a terminal:

```sh
git clone --depth 1 https://github.com/MajorLOL/AIPlaysAll
sudo sh AIPlaysAll/SwitchPi/install.sh
```

The first line gets all of AIPlaysAll, about 140 MB. This gets only this folder and the pages next to it, 2 MB:

```sh
git clone --depth 1 --filter=blob:none --sparse https://github.com/MajorLOL/AIPlaysAll
git -C AIPlaysAll sparse-checkout set SwitchPi
```

[install.sh](install.sh) is short, so that you can read first what it does: a few packages of Raspberry Pi OS, NUXBT (exactly the version and the files named in [requirements.txt](requirements.txt)), this program, and [a service](aiplaysall-switch-pi.service) that starts with the Pi. It shows two lines that you need in AIPlaysAll:

```
Address: 192.168.1.90:51220
Token:   abcd-efgh-jkmn-pqrs-tuvw
```

A newer version: `git -C AIPlaysAll pull`, and install it again. The token stays the same.

## In AIPlaysAll

- **In the setup:** choose Nintendo Switch, and on the page with the boards *Use it as the controller (experimental)...* under *No board, but a Raspberry Pi?*. Fill in the address and the token, and test them. From then on every program without a controller takes the Raspberry Pi by itself.
- **In a program:** on **Everything on one page**, choose **TCP: Raspberry Pi (NXBT)** in the list of controllers, and **NS1: Wireless Pro Controller** behind it.

The address may be without the port (`192.168.1.90`). It has to be in numbers; it helps to give the Pi a fixed address in your router. AIPlaysAll keeps the token in its settings folder, not in the settings of a program that you may share.

## The first time: pairing

1. Open a program in AIPlaysAll with the Raspberry Pi as its controller. It says that the Raspberry Pi waits for the Switch.
2. On the Switch, open **Controllers** and then **Change Grip/Order**.
3. Wait until the controller shows up there and AIPlaysAll says *Raspberry Pi: connected to the Switch.*
4. Press A in AIPlaysAll to leave that screen (or HOME).

After this the Pi knows the Switch, and calls it by itself: at a new start, when the connection drops, and when AIPlaysAll connects. The Switch has to be on and awake, because the Pi does not wake it. Was it asleep for a while? Wake it, and press **Reset Ctrl.** in AIPlaysAll (on **Everything on one page** of the program): the Pi calls it once more. If it does not come back, open *Change Grip/Order* again.

## Stopping, and what if something goes wrong

- **Stop** in AIPlaysAll releases every button at once, also in the middle of a long press.
- **The PC, AIPlaysAll or the network is gone:** the Pi releases every button by itself, at once when the connection closes, and after 5 seconds when it only falls silent. AIPlaysAll connects again by itself.
- **One program at a time:** a second one is told that another program is playing.

| AIPlaysAll says | What to do |
| --- | --- |
| No answer from a Raspberry Pi | Is the Pi on, and on the same network? `hostname -I` on the Pi shows its address. `systemctl status aiplaysall-switch-pi` shows whether the program runs. |
| The Raspberry Pi has another token | `sudo /opt/aiplaysall-switch-pi/venv/bin/python /opt/aiplaysall-switch-pi/aiplaysall_switch_pi.py --show-token` shows it again. |
| Another program is playing on the Raspberry Pi | Close the other program that uses it, or the other AIPlaysAll. |
| The Raspberry Pi waits for the Switch | Open *Controllers*, *Change Grip/Order* on the Switch. |
| The Raspberry Pi calls the Switch... (and it stays that way) | The Switch is off, asleep or too far away: wake it and press *Reset Ctrl.* in AIPlaysAll. Or it forgot the Pi: open *Change Grip/Order*, and if that does not help either, `sudo systemctl restart aiplaysall-switch-pi`. |
| The Pi has a problem with Bluetooth | `journalctl -u aiplaysall-switch-pi -n 50` says why. Is Bluetooth on (`rfkill list`)? |

## Security

- **The token** is made on the Pi at the first start, and no button is accepted without it. It does not go over the network: the Pi sends a random number, and AIPlaysAll answers with an HMAC-SHA256 of it. A wrong token costs a second each time. A new one: the command above with `--new-token` in place of `--show-token`, and then `sudo systemctl restart aiplaysall-switch-pi`.
- **Only the network at home:** the program (and the service) refuses every address outside the private networks (10.x, 172.16-31.x, 192.168.x, 169.254.x). Do not forward its port in your router.
- **It is not encrypted.** Somebody on your network who can change its traffic could press buttons on your Switch. Nothing else goes over this connection.
- **It runs as root**, because the Bluetooth ports of a controller are for root only and because the Bluetooth service has to be restarted in another way. The service file takes away what root does not need here.

Emulated controllers are not something Nintendo supports. Use it at your own risk, and not to gain something over others online.

## Taking it away

```sh
sudo sh AIPlaysAll/SwitchPi/install.sh --uninstall
```

On the Switch: System Settings, Controllers and Sensors, Disconnect Controllers.

## The protocol (version 1)

TCP, port 51220, lines of ASCII text that end with a line feed, at most 200 characters. One AIPlaysAll at a time.

**Logging in**

| Line | From | Meaning |
| --- | --- | --- |
| `HELLO aiplaysall-switch-pi 1 <nonce> <version>` | Pi | At once after connecting: the version of the protocol, 32 random hexadecimal characters, the version of this program. |
| `AUTH 1 <proof>` | PC | Within 5 seconds. The proof is HMAC-SHA256 in hexadecimal characters: the key is the token in small letters without dashes and spaces, the message is `aiplaysall-switch-pi`, a space, and the nonce. |
| `OK` | Pi | Logged in. |
| `NO token`, `NO busy`, `NO version` | Pi | Not logged in, and the connection closes. `busy`: another AIPlaysAll plays. |

**Playing**

| Line | From | Meaning |
| --- | --- | --- |
| `STATE <seq> <ms> <buttons> <lx> <ly> <rx> <ry>` | PC | The whole controller, and how long to hold it. It joins the queue. |
| `NOW <seq> <ms> <buttons> <lx> <ly> <rx> <ry>` | PC | The same, but in place of everything that plays and waits, without a gap. |
| `CANCEL` | PC | Forget the queue and release everything, now. |
| `PING <n>` | PC | Answered with `PONG <n>`. The PC sends one every second; after 5 seconds of silence the Pi releases everything and closes the connection. |
| `BYE` | PC | The end. The Pi releases everything, and then closes the connection: the PC waits for that. |
| `DONE <seq>` | Pi | This state and all before it are over: played, or dropped by `NOW` or `CANCEL`. |
| `CONSOLE <state> <text>` | Pi | After `OK`, and at every change. `starting`, `looking` (waits for *Change Grip/Order*), `calling` (calls a Switch that it knows), `connected`, or `failed` with the reason. |
| `ERR <text>` | Pi | A line that the Pi does not understand; the connection closes. |

- `<seq>` counts from 1 in every connection, without gaps.
- `<ms>` is 1 to 3600000.
- `<buttons>` is a hexadecimal number, the sum of: Y 1, B 2, A 4, X 8, L 10, R 20, ZL 40, ZR 80, MINUS 100, PLUS 200, left stick 400, right stick 800, HOME 1000, CAPTURE 2000, up 10000, right 20000, down 40000, left 80000.
- The sticks go from -32767 to 32767; right and up are positive.

**The timing is the Pi's.** The first state of a sequence starts when it comes in. Every next one starts when the one before it was to end, on the clock of the Pi, so that neither the network nor a slow moment adds up. AIPlaysAll keeps the queue filled ahead (up to 64 states; the Pi takes 256). With an empty queue the controller releases everything.

## Trying it without a Switch

`--pretend` plays on a made-up Switch: no NUXBT, no Bluetooth, no root, on any computer with Python 3.11.

```sh
python3 aiplaysall_switch_pi.py --pretend --pretend-log states.txt
python3 -m unittest                 # the tests, in this folder
```

The log has one JSON line for each change: the time, the buttons and the sticks. `--pretend-states looking:0.5,connected:3,calling:2,connected` lets the connection come and go.

## What was tested

- The tests in this folder, and the unit tests in AIPlaysAll.
- AIPlaysAll and this program together on one computer, with `--pretend`: sequences through AIPlaysAll's real scheduler (the same states in the same order, their durations right to a fraction of a millisecond on average), a slow and a frozen network, a wrong token, two programs, the Pi gone and back, and Stop with buttons held.
- This program with the real code of NUXBT 3.3.8 and of NXBT 0.1.4, but with made-up Bluetooth and a made-up Switch: pairing, the buttons and sticks in the reports, a Switch that falls asleep and is called again, stopping with a button held, and processes of NUXBT that die.
- **Not tested:** everything with a real Raspberry Pi, Bluetooth and a Switch. That covers `install.sh`, the service, the pairing itself, and how quickly and how steadily the Switch really gets the buttons.

## Credits

- [NUXBT](https://github.com/hannahbee91/nuxbt) by Hannah Brown and [NXBT](https://github.com/Brikwerk/nxbt) by Reece Walsh, both under the MIT License. They are not part of this repository: the installer gets NUXBT from PyPI. The program also takes NXBT (the version on GitHub) when that is what is installed.
- The rest is part of AIPlaysAll and has [its license](../LICENSE).

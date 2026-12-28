# AIPlaysAll agent: the protocol to an Android phone

AIPlaysAll plays on an Android phone that is plugged into the computer's USB. For a console it looks through a
capture card and presses through a board; for the phone **an agent** gives the same two things over HTTP: **a
picture of the screen, and taps, swipes and keys** (with `adb` and scrcpy's server).

```
 AIPlaysAll (looks, decides) ──HTTP──► the agent ──USB (adb)──► Android phone (the game)
```

AIPlaysAll is that agent itself: `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PhoneUsb.cpp`
speaks this protocol on 127.0.0.1 (the host `usb`). This folder keeps the Python agent, `aiplaysall_agent.py` (standard
library only), as the reference of the protocol and for the program's own test: `AIPlaysAll.exe --mobile-test` starts
it with a phone that is not there (`fake_adb.py`, `fake_video.py`, `fake_h264.py`) and goes through the protocol with
the code that AIPlaysAll uses.

> **Automating Pokémon GO is against Niantic's Terms of Service.** Accounts that do it can be warned,
> suspended or banned. Use it at your own risk, on an account you can afford to lose. This is not affiliated
> with Niantic, Nintendo, The Pokémon Company or Google. The agent itself works for any app.

The phone: Settings → About phone → tap *Build number* seven times → Developer options → *USB debugging* on;
connect it to the computer and accept the question *Allow USB debugging?* on the phone (*Always allow*). The lock
screen must be *swipe* or *none* for a program that runs unattended.

## The protocol (version 1)

HTTP with JSON (AIPlaysAll's own agent listens on 127.0.0.1 only). Everything but `/v1/ping` and `/v1/pin` needs the header
`Authorization: Bearer <token>`. Since 0.7.0 the same endpoints are also on a TLS port (8768, `--tls-port`; -1: none), with a key and a self-signed certificate made the first time next to the token (`tls-key.pem`, `tls-cert.pem`, with `openssl`). AIPlaysAll pins that certificate through `GET /v1/pin?nonce=<hex>`, whose answer is proved with the token (HMAC-SHA256), and then uses only TLS. Plain HTTP stays on 8765 for older builds: use it on a network you trust, not over the internet.

| Request | What it does |
|---|---|
| `GET /v1/ping` | `{"ok": true, version, features}`: is it there (no token) |
| `GET /v1/info` | `{model, android, width, height, display, version, features}`: the phone (`Override size` of `wm size` when set). `features` is what the agent can do beyond version 0.1.0: `tap_kind` (the `kind` of `/v1/tap`), `app` (`/v1/app`), `touch` (`/v1/touch`, 0.2.2), `app_list` (`"list"` of `/v1/app`, 0.2.3), `heat` (`/v1/heat`, 0.2.4), `power` (`/v1/power` and `/v1/unlock`, 0.2.5), `display` (`/v1/display`, 0.2.6), `audio` (`/v1/audio`), `screen_jpeg` (a JPEG from `/v1/screen`), `finger` (`/v1/finger`), `video_h264` (`/v1/video.h264`), `scrcpy_touch` (touches through scrcpy's server), `tls` (the TLS port and `/v1/pin`), `app_games` (`"games"` of `/v1/app`) |
| `GET /v1/pin?nonce=<hex>` | `{ok, port, fingerprint, proof}`: the TLS port and the SHA-256 of its certificate, proved with the token (no token needed; the nonce is 32 to 128 hexadecimal digits). 404 without a TLS port |
| `GET /v1/heat` | (0.2.4) `{ok, phone}`: the temperature of the phone's battery in °C (`dumpsys battery`, which says it in tenths of a degree); `null` when it cannot be read (a phone that does not answer). AIPlaysAll pauses its play from 43 °C until it is below 39 °C, at most 45 minutes |
| `GET /v1/power` | (0.2.5) `{ok, awake, locked}`: is the screen of the phone on (`dumpsys power` says `mWakefulness=Awake`) and does it show the lock screen (`dumpsys window` has `mKeyguardShowing=true`, `isKeyguardShowing=true`, `mShowingLockscreen=true` or `KeyguardShowing=true`; these are the words that `keyguard_showing()` of the bot looks for; or `isStatusBarKeyguard=true`, the one of Android 10). The windows that Android 10 to 14 saved when an app last did not answer (`WINDOW MANAGER LAST ANR`) do not count. `?only=awake` or `?only=locked` asks for one of the two (the other is left out; `dumpsys window` is the slow one). `?only=front` says `{ok, focus, app}` instead: the windows that have the focus (`mCurrentFocus`) and the apps in front (`mFocusedApp`), as lists with one per display; the bot asks it to see whether Pokémon GO is in front. A phone that does not answer is a 502, not a yes or a no; another value of `only` is a 400 |
| `POST /v1/unlock` | (0.2.5) `wm dismiss-keyguard`: the swipe lock screen goes away (a PIN or a pattern does not; the bot swipes up once more and says when it stays). 502 for a phone that does not answer |
| `GET /v1/display` | (0.2.6) `{ok, wm, record, allow, no_adapt, paths}`: `wm` is what `wm size` says (`Physical size: 1080x2340`, and `Override size: ...` when the size was changed); `record` is the text of the record of a change that the bot made (`~/gamebot_wm_override.json`; `null` when there is none), `allow` and `no_adapt` say whether the two switch files `~/gamebot_allow_unsupported` (play on a screen of any shape) and `~/gamebot_no_display_change` (never change the display size) exist, `paths` where the three are. `?only=wm` or `?only=files` asks for one part (`files` does not ask the phone). A phone that does not answer is a 502 for `wm`; another value of `only` is a 400 |
| `POST /v1/display` | (0.2.6) `{action}`: `record` (`{set: "1080x1348", time, model, was: "1080x2340"}`) writes down what is going to be changed, `size` (`{size: "1080x1348"}`) runs `wm size` with it, `reset` runs `wm size reset`, `forget` removes the record. A size is only set when the record names exactly that size (409 otherwise: there must always be a way back) and not while `~/gamebot_no_display_change` exists (409); the size has to be two numbers of three to five digits (`WxH`), the record is checked as well (400). `reset` and `forget` are always allowed. If the bot stops without putting it back: `adb shell wm size reset` |
| `GET /v1/screen` | the screen as a PNG (`X-Screen-Width`, `X-Screen-Height`) |
| `GET /v1/video?fps=10&width=540` | the screen live, about ten pictures a second (a screenshot takes one to three seconds): JPEG pictures in a `multipart/x-mixed-replace` stream (boundary `frame`, each part with its `Content-Length`). `screenrecord` or scrcpy's server (H.264) goes through `ffmpeg`; one pipeline serves all who look, starts with the first and stops five seconds after the last, and is started again every 170 seconds (`screenrecord` ends after 180) without the viewer noticing. A screen that does not change gives the last picture again once a second. `fps` 1 to 30, `width` 100 to 2000 (a pipeline that is running keeps the values it started with) |
| `GET /v1/audio` | the sound of the phone live, for the program and the stream (agent 0.4.0, Android 11 or newer): raw PCM, 16-bit little-endian, 48000 Hz, two channels (header `X-Audio-Format`), from scrcpy's server with sound only. The server is given with `--scrcpy-server` and `--scrcpy-version`. One listener at a time: a new one ends the one before (AIPlaysAll listens and passes it on). 501 without scrcpy's server, 502 with what went wrong when the phone gives no sound |
| `GET /v1/video.h264?fps=60&size=1360` | the screen live as H.264, for AIPlaysAll to unpack itself (agent 0.6.0, experimental): scrcpy's server is started for the connection with its own framing and its bytes are passed on as they come, nothing is unpacked or made again by the agent. The framing is that of scrcpy 4.0 and newer: 4 bytes first, the codec (`h264`); then packets with 12 bytes in front. Is their first bit 1, then a new video starts (the first, or the phone was turned) and the last 8 of them are its width and height (big-endian 32-bit); else they are 8 bytes of PTS and flags (bit 62: SPS/PPS, bit 61: key frame) and 4 bytes of length, and the bytes of the packet come after them (header `X-Video-Format`). `fps` 1 to 60 (scrcpy's `max_fps`: a screen that changes gives up to that many, a still one about 10 a second), `size` 200 to 2400 (the longest side). Every connection has a server of its own on the phone. 501 without scrcpy's server |
| `POST /v1/tap` `{x, y, ms, kind}` | a press of `ms` milliseconds (120): a very short tap is missed by Unity games. `kind`: `"press"` (the default), `"tap"` (a plain `input tap`, finger down and up at once: some screens of a game take this and not a press) or `"motion"` (finger down, `ms`, finger up as separate touch events, Android 11 and newer) |
| `POST /v1/swipe` `{x1, y1, x2, y2, ms}` | a swipe (300 ms) |
| `POST /v1/swipes` `{strokes: [[x1, y1, x2, y2, ms], ...]}` | up to 50 swipes one after the other in ONE `adb` command: the phone starts the next the moment one is done |
| `POST /v1/touch` `{events: [[action, x, y], ...]}` | up to 64 touch events (`DOWN`, `MOVE`, `UP`; Android 11 and later) one after the other in ONE `adb` command: a finger that is held, moved and let go, as the throw of a ball needs. Answers `{out}`, what the phone wrote (an Android that does not know these events says so) |
| `POST /v1/finger` `{events: [...]}` | one finger that moves smoothly, through a touch screen that scrcpy's server makes on the phone: `["DOWN", x, y]`, `["MOVE", x, y, ms]` (glides there in `ms`), `["WAIT", ms]`, `["UP", x, y]`. 501 without scrcpy's server |
| `POST /v1/key` `{key}` or `{keycode}` | `BACK`, `HOME`, `APP_SWITCH`, `POWER`, `WAKEUP`, `ENTER`, ... or a number 0 to 300 |
| `POST /v1/text` `{text}` | letters, digits, spaces and `. , _ @ : / + - &`, up to 200 |
| `POST /v1/wake` | wakes the screen |
| `POST /v1/app` `{action, package}` | the Pokémon GO app of the phone (`package` is `com.nianticlabs.pokemongo` or another one that starts with that, such as the Galaxy Store one, or another game that AIPlaysAll has programs for; nothing else is closed or started). `"stop"`: `am force-stop`. `"start"`: `monkey -p <package> -c android.intent.category.LAUNCHER 1` as the bot starts the game; `monkey` does not come back while the game is starting (it waits for the app, up to half a minute), so the call does not wait for it: the answer is `{ok: true}` at once and the screen can be looked at meanwhile. `"state"`: how that start is going, `{ok, running, code, error}` (`code` and `error`, what `monkey` wrote on stderr, are only set when it has ended; 409 when the game was not started). `"end"`: lets go of the start command that still runs (the game itself goes on). A new `"start"` lets go of the one before. `"list"` (0.2.3, no package): `pm list packages pokemongo`, answers `{ok, packages}` with the apps that could be closed and started, the Play Store one first (what `game_packages()` of the bot does; the daily run of AIPlaysAll plays them one after the other). `"games"` (no package): `pm list packages`, answers `{ok, packages}` with every installed app that may be closed and started: Pokémon GO and the other games that AIPlaysAll has programs for (Arknights and Azur Lane, the English ones, Arknights: Endfield and Fate/Grand Order; `OTHER_GAMES` in the agent). This is what `restart_game()` of the bot does, in the pieces that a program on another computer needs |

Errors are `{"error": "..."}` with 400 (an argument is wrong), 401 (the token), 403 (the phone is there, but its Android refuses touches from a computer), 413, 502 (`adb` says no: the phone is
off, not authorised, or not there) or 504 (`adb` does not answer).

What it will not do: run a program of its caller or write a file on the phone. Every argument is checked
before a command is made: only numbers, the names of keys, and text of letters, digits and `. , _ @ : / + - &`
reach the phone. `adb` is called with a list of arguments, never a line for a shell.

## Speed

- The taps, swipes, keys and text go through one `adb shell` that stays open (since 0.2.1), and through scrcpy's
  server when it is there (0.6.0, experimental): a tap is then a few bytes on its socket, and `input` does not have
  to start on the phone for each one (about 70 ms on a Galaxy Z Fold3, 29 November 2026). `GET /v1/info` says what
  the touches go through now (`touch_source`); `--touch-source input` always uses `input`.
- The command `input` itself: on older Android it starts a small Java program for every tap (about half a second);
  newer Android asks the system directly (under 10 ms).
- A screenshot (`/v1/screen`, `screencap`) takes one to three seconds while the game runs. The live picture
  (`/v1/video`, `/v1/video.h264`) has a new picture about every 100 ms or faster; AIPlaysAll uses that one when it can.
- `aiplaysall_agent.py --measure` sends 20 times a key that does nothing and prints the middle and slowest time.

`aiplaysall_agent.py --help` lists the options (`--port`, `--serial` for more than one phone, `--display` for a
foldable's second screen, `--scrcpy-server` and `--scrcpy-version`).

## Tests

```bash
python3 -m unittest discover -s tests
```

`fake_adb.py` is a phone that is not there. AIPlaysAll's own test (`AIPlaysAll.exe --mobile-test`) starts this agent
with it and goes through the protocol with the code that AIPlaysAll uses.

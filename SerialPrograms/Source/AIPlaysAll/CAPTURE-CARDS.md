# Capture cards: which ones work, and what is best for each

**Experimental: AIPlaysAll is used with an Elgato HD60 X; the other cards have not been tried with it yet.** The facts come from the makers' pages listed at the end; where something is a guess, it says so.

## How a card reaches AIPlaysAll

AIPlaysAll (like Pokémon Automation) finds a capture card through Qt Multimedia, which on Windows uses Media Foundation. On Windows AIPlaysAll then reads the pictures of a card that gives NV12 or YUYV straight from Media Foundation (experimental): the card sends no more than the frames you chose, and the processor has less to do. Qt's camera takes over by itself for other formats and when no picture comes that way. Every card that Windows lists as a video input works, so no card needs code of its own. There are two kinds:

- **UVC cards** need no driver: Windows has one for them. Elgato HD60 X, HD60 S+, 4K X, 4K S, Neo, Cam Link and Cam Link 4K; AVerMedia Live Gamer Ultra, Mini, Portable 2 and Extreme; Magewell USB Capture; Razer Ripsaw; the cheap USB dongles.
- **Cards with a driver of the maker**: Windows shows no card until the driver is installed. Elgato HD60 S (the old one, not the S+), 4K60 S+, the old Game Capture HD and HD60, and the internal cards (HD60 Pro, 4K60 Pro, 4K Pro, Cam Link Pro); AVerMedia's internal cards (Live Gamer 4K, Live Gamer HD); Blackmagic. Elgato's driver comes with *4K Capture Utility*, AVerMedia's with *RECentral* or *Streaming Center*.

What `AIPlaysAll_CaptureCards.cpp` adds:

1. **It knows the cards by name.** When a program opens a card, the log says which card it is, whether it needs a driver, what is best for it and what the program takes without a choice under the video. For example: `Capture card: Game Capture HD60 X: Elgato HD60 X (USB 3, no driver needed). Best: 1080p at 60 fps. ...`
2. **The self-test says it too** (`--self-test`, and the AI's tool `run_self_test`): each card it sees, what it is, and what its formats say. It is *worth a look* when the default comes at less than 50 fps (a USB 3 card in a USB 2 port, or a USB 2 card), or when only a webcam is seen. When no card is seen, it names the cards that need a driver first.
3. **A better default format** (`QFormatAggregator.cpp`, the same rule as `default_capture_mode`):
   - Of 4K, 1080p and 1440p, the first that comes at 50 fps or more. Before, a card that gives 4K at 30 and 1080p at 60 (HD60 X, Neo, Cam Link 4K, Live Gamer Ultra) got 4K at 30: a new picture every 33 ms instead of every 17, and four times the pixels to read. A card that gives 4K at 60 keeps 4K, as in Pokémon Automation.
   - Of the formats of that resolution, the most frames a second; at the same rate NV12 or YUYV (no decoding), then MJPEG, then P010. P010 is the 10 bits of an HDR picture, whose colors are not the ones the readers of the programs expect; the HD60 X offers it next to NV12, and it came first before.
   - What you choose under the video still goes first, and is remembered.
4. **The sound of the card in the setup** is the audio input of the same USB device (Windows: the *container id* that the video and the sound of one card share), whatever its name; only when that is not known, the input whose name shares a word with the card's. The name alone did not find the sound of an Elgato HD60 X ("Audio: no input found for this card").
5. **The advice on the page of the programs** (4 December 2026): the button *i* after the name of the card under the live picture opens what the log says (the card, its best choice, its note, the format without a choice), plus two lines of its own: above 1080p (the programs read 1080p, a larger picture is only work) and above 60 fps (no console sends more; *At most 60 fps from the capture card* is on by default since 5 December 2026, so this shows only when it was turned off or 120 was chosen under the video), the same as the advice of the wait times. The button is amber when there is something to look at (under 50 fps, above 60 fps or 1080p, MJPEG, HDR). With no card at all it names the cards that need a driver. "Copy for AI" has the same advice in English.
6. **The live picture there takes the programs' format** (`build_format_set`, the same function as the programs, so also *At most 60 fps*). Before, the page took the largest picture up to 1080p by a rule of its own, which could differ from what the program then asked of the card: a card with 4K at 60 got 1080p on the page and 4K in the program, and at the same rate the page could take HDR (P010) or MJPEG where the program takes NV12. The formats in the advice and the self-test follow *At most 60 fps* too (`limit_to_60_fps`).

## The cards

| Card | Link | Driver | Best | Look out for |
| --- | --- | --- | --- | --- |
| Elgato HD60 X | USB 3 | no | 1080p at 60 fps | 4K only at 30. Turn HDR off on the console. |
| Elgato HD60 S+ | USB 3 | no | 1080p at 60 fps | Needs a USB 3 port. |
| Elgato HD60 S | USB 3 | 4K Capture Utility | 1080p at 60 fps | Without the driver Windows shows no card. |
| Elgato 4K60 S+ | USB 3 | 4K Capture Utility | 4K or 1080p at 60 fps | |
| Elgato 4K X | USB 3.2 | no | 4K or 1080p at 60 fps | 4K at 60 needs a 10 Gbit/s port. |
| Elgato 4K S, Game Capture Neo | USB 3 | no | 1080p at 60 fps | 4K only at 30. |
| Elgato Cam Link 4K, Cam Link | USB 3 | no | 1080p at 60 fps | No HDMI out to a TV: play on the computer's screen, or put a splitter before it. |
| Elgato HD60 Pro, 4K60 Pro (MK.2), 4K Pro, Cam Link Pro | inside | 4K Capture Utility | 1080p or 4K at 60 fps | |
| Elgato Game Capture HD, HD60 (the old ones) | USB 2 | yes | 1080p at 60 fps | Compress the picture in the card: it comes late. Not for exact timing or AI Plays. |
| AVerMedia Live Gamer Ultra (GC553) | USB 3 | no | 1080p at 60 fps | 4K only at 30. |
| AVerMedia Live Gamer Extreme, Bolt | USB 3 / Thunderbolt | no | 1080p (Bolt: 4K) at 60 fps | |
| AVerMedia StreamLine MINI+ (GC311G2) | USB 3 | no | 1080p at 60 fps | |
| AVerMedia Live Gamer Mini (GC311), Portable 2 (GC513) | USB 2 | no | 1080p at 60 fps | USB 2: 1080p comes compressed or with fewer frames; 720p at 60 reacts quicker. |
| AVerMedia Live Gamer 4K, HD (internal) | inside | RECentral | 1080p at 60 fps | |
| Magewell USB Capture HDMI (Gen 2, 4K Plus) | USB 3 | no | 1080p at 60 fps | Its own scaler: every resolution at the full rate, short and steady delay. |
| Razer Ripsaw HD, Ripsaw X | USB 3 | no | 1080p at 60 fps | The Ripsaw X gives 4K only at 30. |
| Genki ShadowCast | USB-C | no | 1080p at 60 fps | |
| Blackmagic (DeckLink, UltraStudio, Intensity) | inside / Thunderbolt | Desktop Video | 1080p at 60 fps | |
| Cheap USB 3 dongle ("USB3 Video", MS2130 chip) | USB 3 | no | 1080p at 60 fps, YUYV or NV12 | Takes up to 4K in, gives up to 1080p at 60; a few frames later than a branded card (6 to 11 frames reported). |
| Cheap USB 2 dongle ("USB Video", MS2109 chip) | USB 2 | no | 720p at 60 fps | 1080p comes compressed (MJPEG), often at 30 fps. |
| OBS Virtual Camera | — | — | 60 fps | Not a card: Remote Play or a game on this PC through OBS Studio. Set OBS's video to 60 fps. The video input *A window on this computer* does the same without OBS. |
| A webcam | — | — | — | Not a capture card. |

The names Windows gives a card are a guess for some of these (they can differ per firmware and per driver): the program looks for a piece of the name ("hd60 x", "live gamer ultra", "usb3 video", ...). A card that is not in the list works as well; the log and the self-test then say what its formats are. A card that is recognized wrongly or not at all: send the line `Capture card: ...` from the log, or the name in the self-test.

## Not done yet

- Only the Elgato HD60 X has run with AIPlaysAll. To try another card: plug it in, open a program, and check that the log names the card and the format in the table above, and that the bar under the video says 60 fps.

## Sources

- Elgato, *Elgato Hardware Drivers - Windows 10/11* (which cards are UVC and which need a driver): https://help.elgato.com/hc/en-us/articles/360027961152
- Elgato, *HD60 S+: the differences with the older HD60 S* (UVC, 1080p60, 4K30): https://help.elgato.com/hc/en-us/articles/360034171071
- MacroSilicon distributor, *MS2109 vs MS2130* (USB 2 up to 1080p60 in, USB 3 up to 4K30 in): https://macrosilicon-cf-pages.pages.dev/support/selection-guide-usb-capture.html
- CNX Software, *MS2130 based 4K HDMI to USB 3.0 dongle* (1080p60 out in YUV or MJPEG, 6 to 11 frames of delay reported): https://www.cnx-software.com/2022/11/07/ms2130-based-4k-hdmi-to-usb-3-0-video-capture-dongle-sells-for-19/
- EposVox, *Capture card documentation: latency, decode modes, formats* (YUY2 uncompressed, MJPEG adds decoding, NV12 Elgato's own; Magewell's hardware scaler): https://obsproject.com/forum/resources/capture-card-documentation-latency-decode-modes-formats-more.777/

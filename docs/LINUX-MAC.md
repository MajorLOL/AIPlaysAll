# AIPlaysAll on Linux and macOS (experimental)

AIPlaysAll is also built for **Linux** (x86-64, an AppImage) and **macOS** (Apple Silicon, M1 and newer). The program is the same as on Windows: the board (ESP32 or Pico) goes into a USB port, the capture card too, and the console plays the game.

**Experimental.** These builds are made and checked by GitHub Actions with the program's own tests, without a screen. Nobody has tried them yet on a real Linux PC or Mac with a board and a capture card. Please tell us what works and what does not (the issue form "Tester report" on GitHub).

## Where to get it

**Linux:** on the page of each build under *Releases* on GitHub, next to the Windows zip: `AIPlaysAll-Linux-x86_64.tar.gz` (and the same as a `.zip`, which the program uses to update itself), each with its SHA-256. It is added after the Windows zip, usually within half an hour (longer when GitHub has few machines free). Every build with a release gets them. The program on Linux only offers an update to a build that has the Linux files.

Also, experimental: `AIPlaysAll-Linux-aarch64.tar.gz` (Linux on ARM, such as a Raspberry Pi 5 with a 64-bit system or an ARM laptop). It is only built and tested on GitHub's machines, not tried on a real one, and a build where it failed simply does not have it.

**macOS:** only the **betas** and the **stable builds** have it (since 27 December 2026; [which build is which](../README.md#which-build-to-take)): `AIPlaysAll-macOS-arm64.dmg`, with its SHA-256, on the page of that release, added about an hour after the build was made a beta. The other builds have no macOS version. There is no build for an Intel Mac: Homebrew, where the Mac build gets OpenCV and Tesseract, no longer has ready-made packages for Intel Macs, and building them all took GitHub's Intel Mac more than 3 hours.

Every Linux build is also in the run of the workflow **AIPlaysAll - Linux and macOS build** on GitHub (Actions), under *Artifacts* (`AIPlaysAll-Linux`, also for pull requests; you need to be signed in to GitHub there).

## Linux

1. Unpack it where you can write: `tar -xzf AIPlaysAll-Linux-x86_64.tar.gz`. The folder `AIPlaysAll` has `AIPlaysAll.AppImage` and the folders `Resources`, `Firmware` and `Scripts`. Keep them together: the program reads them, and writes its settings and logs, next to the AppImage.
2. Install what the AppImage does not bring: Tesseract (the text reader) and FUSE for AppImages. On Ubuntu or Debian: `sudo apt install tesseract-ocr libtesseract5 libfuse2`.
3. Let your user use the board's serial port: `sudo usermod -aG dialout $USER` (on Arch: `uucp`), then log out and in again. Without it the program says which group the port needs.
4. Start it: `./AIPlaysAll/AIPlaysAll.AppImage`.

The capture card works through Video4Linux (V4L2), as in Pokémon Automation.

## macOS

The Mac version is **not signed by Apple** (that needs a paid Apple Developer account). macOS therefore says that it cannot check the program the first time.

1. Open the .dmg and drag the folder `AIPlaysAll` to your Applications folder or your home folder (not only the app: the folders `Resources`, `Firmware` and `Scripts` must stay next to it).
2. Right-click `AIPlaysAll.app` and choose **Open**, then **Open** again. On newer macOS: try to open it once, then go to *System Settings > Privacy & Security* and click **Open Anyway**.
3. macOS asks for the camera (the capture card) and the microphone (its sound): allow both.

Or, in Terminal, once: `xattr -dr com.apple.quarantine ~/Applications/AIPlaysAll`.

## What is different from Windows

| Part | Linux and macOS |
|---|---|
| Programs, capture card, board, AI Play, Pokémon GO with the phone on USB, the watch page | The same as on Windows (adb comes from Google's platform-tools for Linux or macOS). |
| Several installations | Each opens its own window (on Windows they open inside the main window). Two installations with the same capture card or board share it as on Windows: the second shows the picture of the first, and a program takes the card when it starts. |
| Gamepads of this computer (Co-op, or playing the console with one) | macOS: in the build, but not tried with a real gamepad on a Mac yet. Linux: not in this build yet (a player over the internet needs no gamepad on this computer). |
| Streaming to Twitch without OBS | Linux: the program picks the encoder itself. First the graphics chip: NVIDIA's encoder, then Intel's or AMD's through VAAPI (needs the VA driver: `intel-media-va-driver` or `mesa-va-drivers` on Ubuntu, and the user in the group `render`). Without one, the processor: first x264 of the system's own `ffmpeg` program (the package `ffmpeg`; it runs as a separate program, the pictures go to it through a pipe; x264 gives a sharper picture than OpenH264 for the same processor time), else Cisco's OpenH264: install the package `libopenh264-7` (Ubuntu, Debian) or `openh264` (Fedora, from Cisco's repository), or put Cisco's `libopenh264-*.so` next to the AppImage. Either takes about one or two cores at 720p30; on a weak PC pick the lower quality or stream with OBS. AIPlaysAll does not ship OpenH264 or x264 (the FFmpeg that came with Qt has no x264, for its licence). Without any of them the program says that there is no H.264 encoder and which ones it tried. On GitHub's Linux machines a two-second stream to a file is encoded with OpenH264 and with x264 of ffmpeg in every build; VAAPI and NVIDIA are not tried on a real PC yet. macOS: Apple's VideoToolbox. Not tried on a real stream on either yet. |
| Updates from inside the program | Linux: as on Windows (About, or the question at the start), when you run the AppImage of a release. macOS: the same, when `AIPlaysAll.app` runs from the folder of the .dmg copied somewhere you can write (for example your Applications or Documents folder; not straight from the .dmg). It downloads `AIPlaysAll-macOS-arm64.zip` (or `-x86_64.zip`), and replaces the whole `AIPlaysAll.app`. The old one goes to `Updates/<version>/backup/`. The update check offers the betas and the stable builds only, whatever About is set to: the other builds have no macOS version. The update is tested on GitHub's Macs (the signature still holds afterwards), not on a real Mac yet. |
| Crash report | Works: Debug/Crash-<time>/ with what happened, the stack (library + offset) and the end of the log, offered at the next start. There is no minidump. |

## Remote control in the browser

The watch page works on every system. In the settings, turn on *Watch page in the browser* (and *also on the home network* for a phone). Its address, with the token, is in the log: `http://<this computer>:8770/?t=<token>`. With *Watch page, password* set, open `http://<this computer>:8770/login` on the phone and sign in with the password instead.

On the page you see each console's picture and the log, open a program of a game's list, and start and stop it. Start, Stop and Open need a header that a page of another site cannot send, the sign-in takes JSON from this page only, and five wrong passwords lock that device out for a minute.

# Security of AIPlaysAll

Looked at on 25 November 2026, by reading the source (not by watching the network of a running program). What follows is what that found, and what was done about it.

## What leaves the program

There is no telemetry and no analytics. At its start, installation 1 asks GitHub once whether a newer build is out (the row on the list of releases below); that can be turned off in About. Everything else below happens only when you use that part.

| What | Where to | When |
| --- | --- | --- |
| The conversation with Claude: your messages, pictures of the screen, text read from it, lines of the log and the options of the open program (cleaned, see below) | `api.anthropic.com` | Only with a Claude API key entered, and while you use Claude or AI Plays |
| Source files and branches of this repository | `api.github.com`, `raw.githubusercontent.com` | Only with Claude; a commit only when you press **Commit** |
| The list of releases of this fork (the numbers of its builds), to say whether a newer build is out. No key, no token, nothing of yours; the request carries what any web request does: your address and the user agent `AIPlaysAll` | `api.github.com` | When you press **Check for updates** in the About window, and once a few seconds after the start (off with **Check for updates when AIPlaysAll starts**, in About) |
| A newer build: its `AIPlaysAll-Windows.zip`, the same request without anything of yours. It is installed only when its SHA-256 is the one GitHub lists for the file, and, in a build that has the public key of the releases, only when its Ed25519 signature (`<zip>.sig`, downloaded next to it) is right; another file is deleted unused. The new build replaces the program's files and leaves the settings, installations, languages, pictures and logs alone; when a file cannot be replaced, everything is put back | `github.com` and GitHub's server for the files of releases | Only when you press **Install** in the window of the update |
| The list of firmware, and a firmware file | GitHub, the repository `PokemonAutomation/Packages` | Only on the firmware step of the setup |
| The list of downloads, and the files (the OCR model) | `raw.githubusercontent.com` (Packages) | Only when you press the button to download in the settings, or start a program that needs a file that is not there (the zip has the OCR model) |
| The list of banned players and a stop switch of the Tera raid host | `raw.githubusercontent.com` (Pokémon Automation's `ServerConfigs-PA-SHA`) | Only when that program runs |
| The ideas of a Twitch chat that win a vote (a few words of a viewer, after the filter), with the pictures of the game while Claude plays them | `api.anthropic.com` | Only while a program streams with *Let the chat deviate* on (see [docs/STREAMING.md](docs/STREAMING.md#privacy-of-viewers)) |
| Messages, pictures and the clip of a shiny to a Discord channel | The webhook address that you enter | Only for the notifications that you switch on (the clip only with the notification for a shiny, and only a video of the console that the program looked at, under 8 MB) |

Error reports are not sent: the part that does it is in Pokémon Automation's official build only, and the setting is hidden. They are saved in `ErrorReportsLocal`, on your computer.

The program listens only for what you switch on, and by default only on this computer (`127.0.0.1`):

| What | Port | Who can reach it |
| --- | --- | --- |
| The picture of the capture card for another installation (CardFeed) | 8767 | Only this computer |
| The MCP server for Claude Code | the one you set | Only this computer |
| The page to watch along | the one you set | This computer; with the home network switched on, also the other computers of the network, with a key |
| The picture of a 3DS (UDP, from the 3DS itself) | the 3DS's stream port | The network, while that program runs |

Since 13 December 2026 AIPlaysAll no longer serves pages for OBS (the overlay on 8765 and the phone on 8766 are gone): it streams to Twitch itself. The Discord bot and the Discord Social SDK (a remote control, and a rich presence) are out of the Windows build.

## What is kept, and how

- **The Claude key and the GitHub token** are in `UserSettings/AIPlaysAll-Assistant-Keys.json`, encrypted with your Windows account. Claude never sees them.
- **The token of the Raspberry Pi of a phone** (the agent in [Mobile/agent](Mobile/agent)) is in `UserSettings/AIPlaysAll-Mobile-Token.json`, encrypted the same way. Since agent 0.7.0 AIPlaysAll talks to it over TLS with a pinned certificate (see "The Raspberry Pi" below); an older agent is reached with plain HTTP until it updates itself. Do not forward its ports to the internet. It opens no shell and only does what its README lists (taps, swipes, keys, text, a picture).
- **Discord webhook addresses, the Discord token and the developer token** are in the settings file, sealed in the same way (`dpapi1:...`). A settings file from before is read as it is and sealed at the next save. A file copied to another account or computer cannot be opened: the secret has to be entered again.
- This protects against another Windows account and against a copied folder. It does not protect against a program that runs as you (see the next part).
- **Text that leaves the program** (what Claude reads from the log and the options, "Copy for Claude", the saved report) is cleaned: the name of the account in a path (`C:\Users\<user>\...`), Discord webhook addresses and bot tokens, Claude keys, GitHub tokens, and the value after `token`, `password`, `secret`, `api key` or `authorization`. It goes by the form of the text, so a line of the log that holds one is cleaned too.

## Other programs that run as you

Windows ties the encryption to your account, not to AIPlaysAll. A program that runs as you can ask Windows to open the secrets as well. An extra secret that is mixed in ("entropy") does not change that when it is stored, because the program can read where that is kept too (a passphrase that only you know is the exception, see point 2 below); it only stops programs that do not look for AIPlaysAll. Browsers had the same problem: Chrome now lets a service that runs as SYSTEM check who asks, and stealers have found ways around that too. A separate protection for one program needs things this project does not have: an installer with administrator rights and a certificate for the service, or, for Windows' enclaves, Windows 11 24H2 and a signing account.

What does help, from the strongest:

1. **Do not keep the key on the disk.** In the Claude panel, under the box for the key and under Settings, switch off **Remember the key on this computer**. The Claude key and the GitHub token then stay in memory until you close the program, and the file of the keys has none of them (it only says that they are not remembered, and what was in it is removed when you switch it off). You enter the key again at each start. There is nothing left on the disk for another program to open; a program that reads the memory of AIPlaysAll while it runs is another matter, which only point 3 helps against. Removing the file's content is not a secure wipe of the disk: a key that was saved before can still be in free space until it is overwritten, so make a new key in the Claude Console if the old one mattered.
2. **Lock the keys with a passphrase** that Windows does not know (Claude panel, Settings, under **Remember the key**; off by default, Windows only). The Claude key and the GitHub token are then sealed with your Windows account and with the passphrase (it goes into Windows' encryption as its "entropy", derived with PBKDF2-SHA256, 310,000 rounds, a salt of its own). The passphrase is never written anywhere; a check value tells a wrong one apart. A program that runs as you then also needs the passphrase. At each start the panel asks for it (until then the keys are locked, and AI Plays and the chat have no key); each window of AIPlaysAll asks on its own. Forgotten: **Forgot it** removes the locked keys, and you enter them again. It does not help against a program that reads the memory of AIPlaysAll while it runs, or that records what you type.
3. **Run AIPlaysAll under its own Windows account.** Other programs of your main account cannot open what that account sealed. This works today and costs nothing.
4. **Make a stolen key cheap.** Give the Claude key its own workspace and a spend limit in the Claude Console, make the GitHub token a fine-grained one for this repository only, with an expiry date, and remember that a Discord webhook can be deleted in the channel settings.

## The Raspberry Pi

Looked at again on 2 December 2026, after a review of the code of the Pi. Since 12 December 2026 a phone goes on the computer's USB and the setup no longer prepares a Pi for it; the Pi is still used for the Wii U, and what follows about the agent of the phone holds for a Pi that was set up before.

- **The agent of the phone** (port 8765 on the Pi) asks for its token (128 bits, compared in constant time) on everything but `/v1/ping` and its status page. Since 0.7.0 it also serves the same endpoints over TLS (port 8768). The Pi makes its own key and self-signed certificate the first time (with `openssl`, nothing to do by hand), and AIPlaysAll pins that certificate without asking you: `GET /v1/pin?nonce=...` answers with the certificate's SHA-256 and an HMAC of it made with the token, which AIPlaysAll already has (it wrote it on the SD card). Only the real agent can make that proof, and the token is not sent for it. From then on the token, the pictures, the sound and the taps go only over TLS, to exactly that certificate (`UserSettings/AIPlaysAll-Pi-Pins.json`); a Pi that was set up again proves its new certificate the same way, and a pinned Pi is never reached over plain HTTP again. Plain HTTP on 8765 stays for `/v1/ping`, `/v1/pin` and older builds of AIPlaysAll. Still: use it on your own network, and never forward its ports to the internet.
- **Updates of the agent** (`POST /v1/update`): AIPlaysAll asks for the commit it was built from, and the Pi fetches exactly that commit from GitHub (git checks the files against it) before it runs the installer. An SD card that AIPlaysAll prepares downloads that commit too. An AIPlaysAll that is older, or built by hand, gets the newest `main`. Root runs only a commit of `main`: GitHub also hands out the commits of any fork through this repository, so the Pi asks GitHub's API whether `main` has the commit, and takes the newest `main` when it does not (4 December 2026).
- **sudo:** the user of the Pi has sudo without a password only for what the agent needs: start, stop and restart the bot, start the update (`aiplaysall-update`) and put back the USB rule for adb (`aiplaysall-usb`). Those two are services of root that run root's own clone in `/opt/aiplaysall`, which the user cannot change; the update reads only the 40 hex digits of a commit from the user. Any other sudo asks for the user's password. The installer turns off a line "sudo without a password for everything" (Raspberry Pi OS and older cards of AIPlaysAll have one) when the user has a password; `AIPLAYSALL_KEEP_SUDO=1` keeps it.
- **SSH** is on with the password you chose when the card was prepared; choose a good one.
- **The Wii U bridge** (`WiiU/vanilla-bridge`) asks for the token of the agent (`~/.aiplaysall-agent/token`) on every port. Without a token it listens only on the Pi itself. Since bridge 3 each of its ports has a TLS twin 10 higher (51210-51212) with the same kind of pinned certificate as the agent (`GET /v1/pin` as the first line on any plain port), and AIPlaysAll uses that when it is there.
- **Downloads on the Pi:** the networks of RegiBot are checked against their SHA-256, scrcpy's server against its SHA-256, and `ai-edge-litert` has a fixed version.

## What Claude may do

- Commits only go to branches named `claude/...`, never with force, never to `main`; only text files, never `.github/`, `3rdParty` or `Packages/`; at most 40 files; nothing without your press on **Commit**. Claude cannot merge and cannot make the pull request. This is checked in the code, not only told to Claude.
- In AI Plays, HOME and saving are off unless you allow them, and the session ends at the number of actions and the cost that you set.
- Read what Claude changes before you commit it: a change to a build file runs when the pull request is built.

## The build

- The build job can only read the repository. The job that publishes can write, runs only for a build that passed, and checks the zip against the SHA-256 that the build made of it before it goes on the release.
- The job that publishes signs the zip with an Ed25519 key that only the release workflows can read (the secret `AIPLAYSALL_SIGNING_KEY`): `AIPlaysAll-Windows.zip.sig` on the release, and the same for the Linux and macOS packages. The signed text names the release, the file and its SHA-256, so a signature fits one package of one release only. The program has the public key in it (`AIPlaysAll_UpdateKey.h`) and installs no update without a right signature; someone who could change the files of a release, but not the workflow's secret, cannot get the program to install a build of their own. Builds made before the key was in the program check the SHA-256 only.
- The job that publishes also signs where the zip comes from (a GitHub artifact attestation: SLSA build provenance, signed through Sigstore and kept in its public log): this repository, the workflow, and the commit it was built from.
- The binaries that are linked into the program (`3rdPartyBinaries`) are checked against `3rdPartyBinaries/SHA256SUMS.txt` before each build; where they come from is in `3rdPartyBinaries/SOURCES.md`.
- What comes from outside is pinned: the actions by their commit, the Packages repository by its commit, esptool by its version and the SHA-256 of its Windows zip. The firmware that goes in the zip has a list of hashes (`Firmware/SHA256SUMS.txt`), and the program does not flash a file that is not the one that was hashed.
- To move one of them on, change it in `.github/workflows/aiplaysall-windows.yml` on purpose.

## Checking a download

The notes of each release have the SHA-256 of the zip. In PowerShell:

    Get-FileHash .\AIPlaysAll-Windows.zip -Algorithm SHA256

It has to be the same. The program is not signed with a certificate, so Windows may warn when you start it.

The hash says the file is the one on the release; the attestation says who built it. With the [GitHub CLI](https://cli.github.com/), from the folder with the zip:

    gh attestation verify AIPlaysAll-Windows.zip --repo MajorLOL/AIPlaysAll

It ends with "Verification succeeded!" and names the workflow `aiplaysall-windows.yml` and the commit. A zip that was changed, or built anywhere else, fails. (Builds published before this check came have no attestation.)

The `.sig` next to each package is the signature the program checks itself before an update. To check it by hand (with OpenSSL 3, which Git for Windows brings; `<public key>` is the 64 digits in `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_UpdateKey.h`):

    printf 'AIPlaysAll update signature 1\nv0.3.10.4\nAIPlaysAll-Windows.zip\n%s\n' "$(sha256sum AIPlaysAll-Windows.zip | cut -d' ' -f1)" > text
    base64 -d AIPlaysAll-Windows.zip.sig > sig
    printf '302a300506032b6570032100%s' '<public key>' | xxd -r -p > public.der
    openssl pkeyutl -verify -pubin -inkey public.der -keyform DER -rawin -in text -sigfile sig

It says "Signature Verified Successfully".

## Known limits

- Not signed, so Windows SmartScreen may warn.
- AI Plays sends pictures of the game screen to Anthropic. Do not point it at a screen with something private on it.
- The API of Claude is billed by Anthropic on its own: the cost limit of AI Plays goes by the prices that this build knows.
- The code of Pokémon Automation that this is based on has its own history; its dependencies (Qt, OpenCV, ONNX Runtime, Tesseract) are the versions in the repository and in the workflow.

## Reporting

Open an issue at https://github.com/MajorLOL/AIPlaysAll/issues, or write to the owner of the repository. Do not put a key or a token in it.

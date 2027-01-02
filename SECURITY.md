# Security of AIPlaysAll

Looked at on 25 November 2026, and compared with the code again on 27 December 2026, by reading the source (not by watching the network of a running program). What follows is what that found, and what was done about it.

## What leaves the program

There is no telemetry and no analytics. Two things happen by themselves: at the first start the program downloads Pokémon Automation's resources, and at each start and every half hour after it, it asks GitHub whether a newer build is out (that can be turned off in Settings, *About AIPlaysAll*). Both are in the table. Everything else below happens only when you use that part.

| What | Where to | When |
| --- | --- | --- |
| The conversation with the AI: your messages, pictures of the screen, text read from it, lines of the log and the options of the open program (cleaned, see below) | `api.anthropic.com` | Only with a Claude API key entered, and while you use the AI Assistant or AI Plays (with another AI chosen under *AI services*: to `api.openai.com`, with a key of OpenAI or signed in with ChatGPT, to `openrouter.ai`, which passes it on to who runs that model, or to the address of your own model instead) |
| Signing in with ChatGPT or OpenRouter: the name AIPlaysAll and a number made up for this installation (ChatGPT only), a code that your browser brings back, and the tokens that ChatGPT's sign-in gives, which are renewed every hour of use | `auth.openai.com`, `openrouter.ai` | Only when you press the button for it under *AI services*, and for ChatGPT while you use it and when you sign out |
| Source files and branches of this repository | `api.github.com`, `raw.githubusercontent.com` | Only with the AI; a commit only when you press **Commit** |
| The list of releases of this fork (the numbers of its builds), to say whether a newer build is out. No key, no token, nothing of yours; the request carries what any web request does: your address and the user agent `AIPlaysAll` | `api.github.com` | When you press **Check for updates** in Settings or in the About window, a few seconds after the start and every half hour while the program is open (off with **Check for updates at the start and every half hour**, in About) |
| A newer build: its `AIPlaysAll-Windows.zip`, the same request without anything of yours. It is installed only when its SHA-256 is the one GitHub lists for the file, and, once the releases are signed (not yet), only when its Ed25519 signature (`<zip>.sig`, downloaded next to it) is right; another file is deleted unused. The new build replaces the program's files and leaves the settings, installations, languages, pictures and logs alone; when a file cannot be replaced, everything is put back | `github.com` and GitHub's server for the files of releases | Only when you press **Install** in the window of the update |
| Pokémon Automation's resources: the pictures that the programs read games with, models, and the firmware of the boards (about 120 MB). Each file is taken at one fixed commit and used only when its SHA-256 is the one that this build lists | `raw.githubusercontent.com` (the repository `PokemonAutomation/Packages`) | By itself at the first start, and again when a file is missing |
| More models for reading text (other languages) | `raw.githubusercontent.com` (Packages) | Only when you press the button to download in the settings, or start a program that needs a file that is not there |
| Repairs for the screens of a game: one small file ([docs/RECOGNITION.md](docs/RECOGNITION.md)) | `api.github.com`, `github.com` (this repository's release `recognition-1`) | While a Pokémon GO program runs (off in About) |
| What the programs for a phone need: adb, scrcpy's server, the Pokémon GO models (about 50 MB, the release `go-models-1`), the pictures of Fate/Grand Order's buttons | `dl.google.com`, `github.com`, `raw.githubusercontent.com` | The first time a program for the phone needs them |
| The battle data of Pokémon GO, its events and the line-ups of Team GO Rocket | `raw.githubusercontent.com` (PvPoke and ScrapedDuck) | Only with Pokémon GO Auto play and *Your Pokémon and teams* |
| The list of banned players and a stop switch of the Tera raid host | `raw.githubusercontent.com` (Pokémon Automation's `ServerConfigs-PA-SHA`) | Only when that program runs |
| The ideas of a Twitch chat that win a vote (a few words of a viewer, after the filter), with the pictures of the game while the AI plays them | `api.anthropic.com` | Only while a program streams with *Let the chat deviate* on (with another AI chosen: to that one instead; see [docs/STREAMING.md](docs/STREAMING.md#privacy-of-viewers)) |
| Co-op: the game's picture and sound to a player you invited, and the buttons from them | That player's browser, directly (WebRTC, encrypted; `stun.l.google.com` and `stun.cloudflare.com` find the way), with the page through a Cloudflare quick tunnel (`trycloudflare.com`); `cloudflared` itself once from GitHub, checked by its SHA-256 | Only while an invitation is open (see [docs/FEATURES.md](docs/FEATURES.md#co-op-players-2-3-and-4)) |
| The stream itself (the picture, the sound, the overlay and the chat column), and what goes with it: reading and answering the chat, the title, the category, markers and clips | Twitch, and the second server that you chose (YouTube, Kick or another) | Only between **Start stream** and Stop, and the chat also while *Let the chat deviate* is on |
| The commentary on a stream: what happened in the run, and what viewers write to it | The AI that you chose | Only with **Commentary** on, within its budget a day |
| Messages, pictures and the clip of a shiny to a Discord channel, to ntfy, or to an address of your own | The address that you enter | Only for the notifications that you switch on (the clip only with the notification for a shiny, and only a video of the console that the program looked at, under 8 MB) |

Error reports are not sent: the part that does it is in Pokémon Automation's official build only, and the setting is hidden. They are saved in `ErrorReportsLocal`, on your computer.

The program listens only for what you switch on, and by default only on this computer (`127.0.0.1`):

| What | Port | Who can reach it |
| --- | --- | --- |
| The picture of the capture card for another installation (CardFeed) | 8767, and 8772 and up for installations 2 and up | Only this computer |
| The MCP server of AI Plays, for an AI program of your own that plays (Claude Code, Codex) | 28417, or the one you set | Only this computer, and only with its token |
| Pokémon Automation's MCP server (*MCP server for AI agents*, off by default) | 20545, one higher for each next installation, or the one you set | Only this computer, but **without a password**: any program on it can then see the picture, save it as a file in the program's folder, read the log, start and stop the program of the open page, and press the console's buttons while no program runs or while one runs that allows it |
| The emulator that is built in (mGBA) | 47811 and up | Only this computer |
| The agent for the phone on USB | a free one | Only this computer, and only with its token |
| The address that your browser comes back to when you sign in with ChatGPT or OpenRouter | a free one, for at most 10 minutes | Only this computer, and only with the secret of that sign-in |
| The page to watch along (off by default). It can also open, start and stop programs | 8770, or the one you set | This computer; with the home network switched on, also the other computers of the network. It asks for its token, or for the password you set; five wrong passwords lock a device out for a minute |
| The picture of a 3DS (UDP, from the 3DS itself) | 8001 | The network, while that program runs |
| The page for co-op players 2, 3 and 4 | a free port | Only this computer; Cloudflare's quick tunnel brings the players you invited to it, and each needs their own code |

The Discord bot and the Discord Social SDK (a remote control, and a rich presence) are out of the Windows build.

## What is kept, and how

- **The Claude key, the keys and the sign-in of other AI services, and the GitHub token** are in `UserSettings/AIPlaysAll-Assistant-Keys.json`, encrypted with your Windows account. The AI never sees them.
- **The Twitch token and the stream keys** are in files of their own in `UserSettings`, encrypted the same way.
- **The token for an AI program of your own** (AI Plays with *Another AI program*) is in plain text in `UserSettings/AIPlaysAll-Mcp-Connect.txt`, because you copy it from there. It works only on this computer.
- **The token of the Raspberry Pi of the Wii U** is in `UserSettings/AIPlaysAll-Mobile-Token.json`, encrypted the same way. AIPlaysAll talks to the Pi over TLS with a pinned certificate (see "The Raspberry Pi of the Wii U" below).
- **Discord webhook addresses, the Discord token, the developer token, and the token and password of the watch page** are in the settings file, sealed in the same way (`dpapi1:...`). A settings file from before is read as it is and sealed at the next save. A file copied to another account or computer cannot be opened: the secret has to be entered again.
- This protects against another Windows account and against a copied folder. It does not protect against a program that runs as you (see the next part).
- **Text that leaves the program** (what the AI reads from the log and the options, "Copy for AI", the saved report) is cleaned: the name of the account in a path (`C:\Users\<user>\...`), Discord webhook addresses and bot tokens, the keys of Claude and other AI services, GitHub tokens, every key, token or password that the program keeps, and the value after `token`, `password`, `secret`, `api key` or `authorization`. It goes by the form of the text, so a line of the log that holds one is cleaned too.

## Other programs that run as you

Windows ties the encryption to your account, not to AIPlaysAll. A program that runs as you can ask Windows to open the secrets as well. An extra secret that is mixed in ("entropy") does not change that when it is stored, because the program can read where that is kept too (a passphrase that only you know is the exception, see point 2 below); it only stops programs that do not look for AIPlaysAll. Browsers had the same problem: Chrome now lets a service that runs as SYSTEM check who asks, and stealers have found ways around that too. A separate protection for one program needs things this project does not have: an installer with administrator rights and a certificate for the service, or, for Windows' enclaves, Windows 11 24H2 and a signing account.

What does help, from the strongest:

1. **Do not keep the key on the disk.** In the AI Assistant, under the box for the key and under Settings, switch off **Remember the key on this computer**. The Claude key and the GitHub token then stay in memory until you close the program, and the file of the keys has none of them (it only says that they are not remembered, and what was in it is removed when you switch it off). You enter the key again at each start. There is nothing left on the disk for another program to open; a program that reads the memory of AIPlaysAll while it runs is another matter, which only point 3 helps against. Removing the file's content is not a secure wipe of the disk: a key that was saved before can still be in free space until it is overwritten, so make a new key in the Claude Console if the old one mattered.
2. **Lock the keys with a passphrase** that Windows does not know (AI Assistant, Settings, under **Remember the key**; off by default, Windows only). The Claude key and the GitHub token are then sealed with your Windows account and with the passphrase (it goes into Windows' encryption as its "entropy", derived with PBKDF2-SHA256, 310,000 rounds, a salt of its own). The passphrase is never written anywhere; a check value tells a wrong one apart. A program that runs as you then also needs the passphrase. At each start the panel asks for it (until then the keys are locked, and AI Plays and the chat have no key); each window of AIPlaysAll asks on its own. Forgotten: **Forgot it** removes the locked keys, and you enter them again. It does not help against a program that reads the memory of AIPlaysAll while it runs, or that records what you type.
3. **Run AIPlaysAll under its own Windows account.** Other programs of your main account cannot open what that account sealed. This works today and costs nothing.
4. **Make a stolen key cheap.** Give the Claude key its own workspace and a spend limit in the Claude Console, make the GitHub token a fine-grained one for this repository only, with an expiry date, and remember that a Discord webhook can be deleted in the channel settings.

## The Raspberry Pi of the Wii U

A Raspberry Pi is used only for the Wii U, where it plays the GamePad (`WiiU/vanilla-bridge`).

- **The Wii U bridge** asks for its token (`~/.aiplaysall-agent/token`) on every port. Without a token it listens only on the Pi itself. Each of its ports has a TLS twin 10 higher (51210-51212) with a certificate that the Pi makes itself the first time; AIPlaysAll pins that certificate (`GET /v1/pin` as the first line on any plain port: the answer holds the certificate's SHA-256 and an HMAC of it made with the token, so only the real bridge can give it) and from then on talks to it only over TLS (`UserSettings/AIPlaysAll-Pi-Pins.json`).
- **SSH** on the Pi: choose a good password.
- Use it on your own network, and never forward its ports to the internet.

## What the AI may do

- Commits only go to branches named `claude/...`, never with force, never to `main`; only text files, never `.github/`, `3rdParty` or `Packages/`; at most 40 files; nothing without your press on **Commit**. The AI cannot merge and cannot make the pull request. This is checked in the code, not only told to the AI.
- In AI Plays, HOME and saving are off unless you allow them, and the session ends at the number of actions and the cost that you set.
- Read what the AI changes before you commit it: a change to a build file runs when the pull request is built.

## The build

- The build job can only read the repository. The job that publishes can write, runs only for a build that passed, and checks the zip against the SHA-256 that the build made of it before it goes on the release.
- **Signed updates are built, but not switched on yet:** there is no key, so the releases have no `.sig`, and the program checks an update by its SHA-256 only. Once the owner has made the key ([docs/DEVELOPING.md](docs/DEVELOPING.md#signing-the-updates)), the job that publishes signs every package with an Ed25519 key that only the release workflows can read (the secret `AIPLAYSALL_SIGNING_KEY`): `AIPlaysAll-Windows.zip.sig` on the release, and the same for the Linux and macOS packages. The signed text names the release, the file and its SHA-256, so a signature fits one package of one release only. A build with the public key in it (`AIPlaysAll_UpdateKey.h`) installs no update without a right signature; someone who could change the files of a release, but not the workflow's secret, then cannot get the program to install a build of their own.
- The job that publishes also signs where the zip comes from (a GitHub artifact attestation: SLSA build provenance, signed through Sigstore and kept in its public log): this repository, the workflow, and the commit it was built from.
- The binaries that are linked into the program (`3rdPartyBinaries`) are checked against `3rdPartyBinaries/SHA256SUMS.txt` before each build; where they come from is in `3rdPartyBinaries/SOURCES.md`.
- What comes from outside is pinned: the actions by their commit, the Packages repository by its commit, esptool by its version and the SHA-256 of its Windows zip. The zip has the list of hashes of the firmware (`Firmware/SHA256SUMS.txt`) and of the resources; the program downloads those files at its first start and does not use or flash one that is not the one that was hashed.
- To move one of them on, change it in `.github/workflows/aiplaysall-windows.yml` on purpose.
- GitHub's code scanning (CodeQL, `.github/workflows/codeql.yml`) looks for security holes in the Python scripts and the workflows when a pull request changes them, and in the C++ code once a week.

## Checking a download

The notes of each release have the SHA-256 of the zip. In PowerShell:

    Get-FileHash .\AIPlaysAll-Windows.zip -Algorithm SHA256

It has to be the same. The program is not signed with a certificate, so Windows may warn when you start it.

The hash says the file is the one on the release; the attestation says who built it. With the [GitHub CLI](https://cli.github.com/), from the folder with the zip:

    gh attestation verify AIPlaysAll-Windows.zip --repo MajorLOL/AIPlaysAll

It ends with "Verification succeeded!" and names the workflow `aiplaysall-windows.yml` and the commit. A zip that was changed, or built anywhere else, fails. (Builds published before this check came have no attestation.)

Once the updates are signed (not yet, see [The build](#the-build)), the `.sig` next to each package is the signature the program checks itself before an update. To check it by hand (with OpenSSL 3, which Git for Windows brings; `<public key>` is the 64 digits in `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_UpdateKey.h`):

    printf 'AIPlaysAll update signature 1\nv0.3.10.4\nAIPlaysAll-Windows.zip\n%s\n' "$(sha256sum AIPlaysAll-Windows.zip | cut -d' ' -f1)" > text
    base64 -d AIPlaysAll-Windows.zip.sig > sig
    printf '302a300506032b6570032100%s' '<public key>' | xxd -r -p > public.der
    openssl pkeyutl -verify -pubin -inkey public.der -keyform DER -rawin -in text -sigfile sig

It says "Signature Verified Successfully".

## Known limits

- Not signed, so Windows SmartScreen may warn.
- AI Plays sends pictures of the game screen to the AI service that you chose (not when that is a model on your own computer). Do not point it at a screen with something private on it.
- An AI service bills you on its own: the cost limit of AI Plays goes by the prices that this build knows (with OpenRouter by what it says a request cost).
- The code of Pokémon Automation that this is based on has its own history; its dependencies (Qt, OpenCV, ONNX Runtime, Tesseract) are the versions in the repository and in the workflow.

## Reporting

Open an issue at https://github.com/MajorLOL/AIPlaysAll/issues, or write to the owner of the repository. Do not put a key or a token in it.

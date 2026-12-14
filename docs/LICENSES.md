# AIPlaysAll: licenses

- The source code is under the MIT license: see [LICENSE](../LICENSE). Pokémon Automation's code is Copyright (c) 2021 Alexander J. Yee; AIPlaysAll's own changes and additions are Copyright (c) 2026 MajorLOL, under the same license. Folders with a license of their own keep it: the Wii U bridge [WiiU/vanilla-bridge](../WiiU/vanilla-bridge) is GPL-2.0, and the third-party code and files below keep their own licenses.
- The builds bring along precompiled libraries (the table below). Pokémon Automation's files (its repository [Packages](https://github.com/PokemonAutomation/Packages): the pictures and models its programs read the games with, and the firmware of the boards, which is for non-commercial use) are not in the builds: the program downloads them from Pokémon Automation's GitHub at its first start, at the commit the build lists, and checks each by its SHA-256.
- The Windows builds also bring along [esptool](https://github.com/espressif/esptool) of Espressif Systems (GPL-2.0-or-later) in the folder `Tools/esptool`, as a separate program that the setup starts to flash the ESP32 boards; its license and where its source is are in the `Licenses` folder of the build.
- The typeface of the name and the headings is Jersey 20 by Sarah Cadigan-Fried, under the [SIL Open Font License 1.1](../SerialPrograms/Source/AIPlaysAll/Resources/Jersey20-OFL.txt). The setup uses Newsreader and Fredoka, also under the SIL Open Font License 1.1: [Newsreader](../SerialPrograms/Source/AIPlaysAll/Resources/setup/Newsreader-OFL.txt), [Fredoka](../SerialPrograms/Source/AIPlaysAll/Resources/setup/Fredoka-OFL.txt).
- The folder [Mobile](../Mobile) is the repository pokemon-go-automation, under the MIT license (Copyright (c) 2026 MajorLOL: [Mobile/LICENSE](../Mobile/LICENSE)). It uses models and data of [RegiBot](https://github.com/Juancavr6/RegiBot) and [PvPoke](https://github.com/pvpoke/pvpoke), both MIT: see [Mobile/NOTICE.md](../Mobile/NOTICE.md). It is not part of the builds, except `Mobile/models/battle_data.json` (data of PvPoke, MIT), which the program carries for the GO battles.
- The intro shows AIPlaysAll's own logo and name (Jersey 20), in the blue of the logo; it uses no logo of Anthropic. "Claude" is the name of Anthropic's AI, which the program talks to; AIPlaysAll is not made or endorsed by Anthropic (see the notice in the [README](../README.md#at-your-own-risk)). The program AI Plays was called "Claude Plays" until December 2026; it was renamed so that it is not mistaken for Anthropic's own stream of Claude playing Pokémon. The names of the games belong to their owners and are used only to say which game a program is for.

Dependencies, as in Pokémon Automation:

| **Dependency** | **License** |
| --- | --- |
| Qt6 | LGPLv3 |
| [QDarkStyleSheet](https://github.com/ColinDuquesnoy/QDarkStyleSheet) | MIT (code), CC BY 4.0 (its pictures: QDarkStyle (c) 2013-2019 Colin Duquesnoy, (c) 2019 Daniel Cosmo Pizetta) |
| [Qt Wav Reader](https://code.qt.io/cgit/qt/qtmultimedia.git/tree/examples/multimedia/spectrum/app/wavfile.cpp?h=5.15) | BSD |
| [nlohmann json](https://github.com/nlohmann/json) | MIT |
| [D++](https://github.com/brainboxdotcc/DPP) (in the source; the Windows build leaves it out) | Apache 2.0 |
| [Tesseract](https://github.com/tesseract-ocr/tesseract) | Apache 2.0 |
| [Tesseract for Windows](https://github.com/peirick/Tesseract-OCR_for_Windows) | Apache 2.0 |
| [OpenCV](https://github.com/opencv/opencv) | Apache 2.0 |
| [ONNX](https://github.com/microsoft/onnxruntime) | MIT |
| [sdbus-c++](https://github.com/Kistler-Group/sdbus-cpp) | LGPLv2.1 |
| [SDL](https://github.com/libsdl-org/SDL) | zlib |
| [miniz](https://github.com/richgel999/miniz) | MIT |
| [Monocypher](https://monocypher.org/) 4.0.2 (Ed25519, to check the signature of an update; AIPlaysAll's own addition, in `3rdParty/Monocypher-4.0.2`, unmodified) | CC0 or BSD 2-Clause, at your choice |
| [mGBA](https://mgba.io/) 0.10 (libmgba, only its Game Boy Advance core, for the built-in mGBA; AIPlaysAll's own addition) | MPL 2.0; inside it blip_buf (LGPL 2.1 or later) and inih (New BSD) |
| [PaddleOCR](https://github.com/PaddlePaddle/PaddleOCR) (the OCR models of the Packages) | Apache 2.0 |
| [libdatachannel](https://github.com/paullouisageneau/libdatachannel) 0.25 (WebRTC data channels for player 2 over the internet; AIPlaysAll's own addition) | MPL 2.0; inside it libjuice (MPL 2.0), usrsctp (BSD 3-Clause) and plog (MIT) |
| [Mbed TLS](https://github.com/Mbed-TLS/mbedtls) 3.6 (the encryption (DTLS) of that connection) | Apache 2.0 |
| [cloudflared](https://github.com/cloudflare/cloudflared) (downloaded on the first invitation of player 2, checked by its SHA-256, not shipped) | Apache 2.0 |
| [OpenH264](https://github.com/cisco/openh264) 2.6 headers (`3rdParty/OpenH264-2.6`, AIPlaysAll's own addition: Linux loads the OpenH264 library that is on the computer for the stream without OBS; the library is not shipped) | BSD 2-Clause |

mGBA is not kept in this repository: the build downloads the release tag named in [SerialPrograms/cmake/Mgba.cmake](../SerialPrograms/cmake/Mgba.cmake) from [github.com/mgba-emu/mgba](https://github.com/mgba-emu/mgba) and links it, unmodified, into the program. That is also where its source is for whoever gets a build (MPL 2.0, section 3.2). libdatachannel and Mbed TLS are the same: the build downloads the tags named in [SerialPrograms/cmake/DataChannel.cmake](../SerialPrograms/cmake/DataChannel.cmake) and links them unmodified. The program loads only a game file you choose; no game, BIOS or picture of a game comes with it.

Each release also carries a software bill of materials, `AIPlaysAll-Windows.sbom.cdx.json` (CycloneDX 1.6): the components of the zip with their versions, licenses and the SHA-256 of the precompiled files, made by [.github/scripts/sbom.py](../.github/scripts/sbom.py) from the files that pin them.

The full text of each license goes with the builds, in the folder `Licenses` ([SerialPrograms/Source/AIPlaysAll/Licenses](../SerialPrograms/Source/AIPlaysAll/Licenses)).

A tiny part of Pokémon Automation is not open source: by its own README, "mostly related to telemetry and internal research experiments". That part is not in this repository, so a build of AIPlaysAll does not contain it.

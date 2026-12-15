AIPlaysAll: licenses
=====================

AIPlaysAll is a personal fork of Pokemon Automation's "SerialPrograms"
(https://github.com/PokemonAutomation/Arduino-Source). It is not made, endorsed
or supported by Nintendo, Game Freak, Creatures or The Pokemon Company, nor by
the Pokemon Automation project.

This folder holds:

  PokemonAutomation-MIT-License.txt
      The license of Pokemon Automation's source code, which AIPlaysAll is
      built on: MIT, Copyright (c) 2021 Alexander J. Yee. AIPlaysAll's own
      changes and additions are under the same license.

  Jersey20-OFL.txt
      The license of the typeface of AIPlaysAll's name and headings:
      Jersey 20, Copyright 2023 The Soft Type Project Authors, SIL Open Font
      License 1.1.

  Newsreader-OFL.txt, Fredoka-OFL.txt
      The licenses of the typefaces of the setup that follows the intro:
      Newsreader (the headings), Copyright 2020 The Newsreader Project
      Authors, and Fredoka (the other texts), Copyright 2016 The Fredoka
      Project Authors, both SIL Open Font License 1.1.

  dayfine-MIT-License.txt
      The license of the code taken from dayfine (Di Fan): the mGBA bridge
      (the folder mGBA) and the mGBA controller and video source, from
      https://github.com/dayfine/Arduino-Source, and ideas from GamePilot
      (https://github.com/dayfine/GamePilot). MIT, Copyright (c) 2026 dayfine.

Use
---

The source code is under the MIT license. The builds bring along precompiled
libraries and the resources of Pokemon Automation, which that project gives
for non-commercial use only. Use the builds for non-commercial purposes.

Libraries the builds use
------------------------

Each has its license text in this folder:

  Qt 6                  LGPL version 3    Qt-LGPL-3.0.txt (with Qt-GPL-3.0.txt,
                                          which the LGPL builds on)
                        https://www.qt.io/
                        Used unmodified, as separate libraries (the Qt6*.dll
                        files next to the program), which can be replaced by
                        other builds of the same version of Qt. Its source:
                        https://download.qt.io/official_releases/qt/
  FFmpeg 7.1            LGPL version 2.1  FFmpeg-LGPL-2.1.txt
                        or later          https://ffmpeg.org/
                        The avcodec, avformat, avutil, swscale and swresample
                        DLLs that come with Qt Multimedia (FFmpeg n7.1.2), used
                        unmodified and loaded as separate libraries; AIPlaysAll
                        also uses them itself for "Stream without OBS". Its
                        source: https://ffmpeg.org/releases/ and Qt's build
                        steps in https://code.qt.io/cgit/qt/qtmultimedia.git
  QDarkStyleSheet       MIT (code),       QDarkStyleSheet-MIT-CC-BY-4.0.txt
                        CC BY 4.0 (images)
                        https://github.com/ColinDuquesnoy/QDarkStyleSheet
                        The pictures of the dark style (arrows, check boxes and
                        the like) are QDarkStyle (c) 2013-2019 Colin Duquesnoy
                        and (c) 2019 Daniel Cosmo Pizetta, under the Creative
                        Commons Attribution 4.0 International license
                        (https://creativecommons.org/licenses/by/4.0/), with
                        small changes by Pokemon Automation.
  Qt Wav Reader         BSD               QtWavFile-BSD.txt (from the examples of Qt Multimedia)
  nlohmann json         MIT               nlohmann-json-MIT.txt       https://github.com/nlohmann/json
  D++                   Apache 2.0        https://github.com/brainboxdotcc/DPP (in the source; not in the Windows build)
  Tesseract             Apache 2.0        Tesseract-Apache-2.0.txt    https://github.com/tesseract-ocr/tesseract
                                          (the Windows library is built after
                                          https://github.com/peirick/Tesseract-OCR_for_Windows, Apache 2.0)
  OpenCV                Apache 2.0        OpenCV-Apache-2.0.txt       https://github.com/opencv/opencv
  ONNX Runtime          MIT               ONNXRuntime-MIT.txt, ONNXRuntime-ThirdPartyNotices.txt
                                          https://github.com/microsoft/onnxruntime
  SDL 3                 zlib              SDL3-zlib.txt               https://github.com/libsdl-org/SDL
  miniz                 MIT               miniz-MIT.txt               https://github.com/richgel999/miniz
  Monocypher 4.0.2      CC0 or BSD 2-Clause  Monocypher-BSD-2-Clause-CC0.txt
                        https://monocypher.org/ (Ed25519: the check of the
                        signature of an update), unmodified.
  mGBA 0.10 (libmgba)   MPL 2.0           mGBA-MPL-2.0.txt            https://mgba.io/
                        The Game Boy Advance core of mGBA (Jeffrey Pfau and
                        contributors), built into the program for the built-in
                        mGBA (experimental), unmodified: only the library, with
                        the GBA core. Its source, as the build used it:
                        https://github.com/mgba-emu/mgba/tree/0.10.5 (the tag in
                        SerialPrograms/cmake/Mgba.cmake of AIPlaysAll's source).
                        libmgba contains two small libraries of its own:
                          blip_buf (Shay Green), LGPL 2.1 or later:
                          mGBA-blip_buf-LGPL-2.1.txt. AIPlaysAll's whole source
                          is open, so it can be built again with a changed
                          blip_buf.
                          inih (Ben Hoyt), New BSD: mGBA-inih-BSD-3-Clause.txt

Models the builds bring along
-----------------------------

  PaddleOCR detection   Apache 2.0        PaddleOCR-Apache-2.0.txt    https://github.com/PaddlePaddle/PaddleOCR
                        The text detection model in DownloadedResources/
                        PaddleOCRDetection (and the recognition models the
                        program downloads when a program needs them), as
                        Pokemon Automation converted them for ONNX Runtime.

The FRLG RNG target search (Source/VideoGames/PokemonFRLG/Programs/RngManipulation:
PokemonFRLG_RngTargetSearch, PokemonFRLG_RngPlan, PokemonFRLG_RngPlanTracker and their
tests) was taken from https://github.com/dayfine/Arduino-Source, a fork of Pokemon
Automation under the same MIT license.

The FRLG screen readers PcScreenReader, ItemListReader, MoneyBoxReader,
NamingScreenDetector, OptionMenuReader, PartyMemberMenuReader, SaveCardReader,
SummaryMovesReader, TeachScreenReader, TeachTextReader, BattleFlashWatcher,
BattleHpBarReader, BattleScreenDetector, BattleTextBoxDetector and
PokemonCenterFloorReader (Source/VideoGames/PokemonFRLG/Inference and Overworld)
were taken from the same fork, branch frlg/mail-glitch-activation, and are
tested on pictures from https://github.com/dayfine/CommandLineTests.

The names of the games belong to their owners and are used only to say which
game a program is for.
